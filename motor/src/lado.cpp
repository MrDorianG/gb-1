#include "lado.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <utility>

#include "surge.h"

#include "engine/EngineMkI.h"
#include "msfa/dx7note.h"
#include "msfa/env.h"
#include "msfa/exp2.h"
#include "msfa/freqlut.h"
#include "msfa/lfo.h"
#include "msfa/pitchenv.h"
#include "msfa/porta.h"
#include "msfa/sin.h"

static_assert(Lado::Bloque == N && fx::surge::Tramo == N && fx::surge::Notas == Lado::Voces);

std::array<uint8_t, 6> conexiones(int algoritmo)
{
	struct Abre : FmCore { using FmCore::algorithms; };
	std::array<uint8_t, 6> r;
	for(int i = 0; i < 6; ++i)
		r[size_t(i)] = uint8_t(Abre::algorithms[algoritmo & 31].ops[i]);
	return r;
}

namespace
{
struct Temperada : TuningState
{
	int32_t midinote_to_logfreq(int nota) override { return 50857777 + (1 << 24) / 12 * nota; }
};

constexpr int TramosCola = 16;	// 5 ms, hasta a 200 kHz

struct Nota
{
	std::unique_ptr<Dx7Note> n;
	int tecla = -1;		// la que se apretó
	int altura = -1;	// la que suena, con Transpose y el transporte de la voz
	int fuerza = 0;
	int orden = -1;
	int preset = 0;		// con cuál arrancó
	bool apretada = false, sostenida = false, viva = false;
	Voz voz, puesta;	// la suya, y la que tiene el motor: con los valores enteros que puso la modulación
	mod::Nota mod;
	float cents = 0, semitonos = 0;	// lo que le mueve la modulación
	float feedback = -1;
	bool nueva = true;
	std::array<float, TramosCola * N> cola{};	// el final del golpe anterior, ya apagándose
	int colaVa = 0, colaFin = 0;
};

// El filtro de cada nota
struct Filtro
{
	std::unique_ptr<fx::surge::Coro, void (*)(fx::surge::Coro*)> coro{fx::surge::nuevoCoro(), fx::surge::borrar};
	FiltroNotas pedido, ahora;
	const mod::Comun* mod = nullptr;
	float cuanto = 0;
	struct Una { bool despierta = false; float grave = 0, seco = 0, mojado = 0, cola = 1; int silencio = 0; std::array<float, fx::Perillas> p{}; fx::FiltroDe f{}; } n[Lado::Voces];
	float x[Lado::Voces][N], y[Lado::Voces][N];

	void dormir(int i)
	{
		if(n[i].despierta)
			fx::surge::limpiar(coro.get(), i);
		n[i] = {};
	}
	bool corre() const { return mod && (pedido.on || cuanto > 0); }
};

// Feedback de 0 a 7, con decimales, en 1/65536. En los enteros da lo mismo que el DX7.
int32_t feedback(float v) { return v <= 0 ? 0 : int32_t(65536 * (v < 1 ? v / 256 : std::exp2(v - 9))); }
}

struct Lado::Interno
{
	std::shared_ptr<TuningState> tabla = std::make_shared<Temperada>();
	Voz voz;
	EngineMkI motor;
	int32_t lfoValor = 0, lfoDemora = 0;	// los del último tramo
	Controllers c;
	Lfo lfo;
	Nota notas[Voces];
	AlignedBuf<int32_t, N> buf;
	int siguiente = 0, orden = 0, transpose = 0, preset = 0;
	bool pedal = false;
	const mod::Comun* mod = nullptr;
	Filtro filtro;
	float cents = 0;
	Nota* ultima = nullptr;		// la última tocada: de ella salen los valores del LFO del DX7
	std::array<uint8_t, 6> lfoPuesto{};
	Nota* anterior = nullptr;	// de cuál sale el Glide
	int32_t paso = 0;			// cuánto se desliza en 64 muestras; 0, apagado
	bool mono = false;
	Nota* sola = nullptr;		// en Mono, la única que se usa
	std::array<int, 64> teclas{};	// en Mono, las apretadas, en orden
	size_t apretadas = 0;

	int cual = 0;
	Interno()
	{
		c.core = &motor;
		c.mpeEnabled = false;
		c.pitch_range_up = c.pitch_range_dn = 2;
		c.wheel.range = 50;
		c.wheel.pitch = true;
		for(auto& v : notas)
			v.n = std::make_unique<Dx7Note>(tabla, nullptr);
	}

	void vaciar()
	{
		for(auto& v : notas)
		{
			*v.n = Dx7Note(tabla, nullptr);
			v.tecla = v.altura = v.orden = -1;
			v.apretada = v.sostenida = v.viva = false;
			v.colaVa = v.colaFin = 0;
		}
		for(int i = 0; i < Voces; ++i)
			filtro.dormir(i);
		siguiente = orden = 0;
		ultima = anterior = sola = nullptr;
		apretadas = 0;
	}

	void tocar(Nota& v, int32_t* b)	// el próximo tramo de una nota, sin su cola
	{
		std::fill_n(b, N, 0);
		motor.fbFino = v.feedback < 0 ? -1 : feedback(v.feedback);
		v.n->compute(b, lfoValor, lfoDemora, &c);
	}

	static float nivel(int32_t x)
	{
		x >>= 4;
		return float(x < -(1 << 24) ? -0x8000 : x >= (1 << 24) ? 0x7fff : x >> 9) / 32768.f;
	}

	// La nota va a arrancar de cero: lo que sonaba se apaga en 5 ms, para que no haga ruido
	void despedir(Nota& v)
	{
		const double sr = 44100. * (1 << 24) / Env::sr_multiplier;
		const int largo = std::clamp(int(std::ceil(.005 * sr / N)), 1, TramosCola) * N;
		const auto antes = v.cola;	// la de otro golpe, de hace menos de 5 ms
		const int va = v.colaVa, fin = v.colaFin;
		for(int t = 0; t < largo; t += N)
		{
			tocar(v, buf.get());
			for(int i = 0; i < N; ++i)
				v.cola[size_t(t + i)] = nivel(buf.get()[i]) * (1 - float(t + i + 1) / float(largo)) + (va + t + i < fin ? antes[size_t(va + t + i)] : 0.f);
		}
		v.colaVa = 0;
		v.colaFin = largo;
	}

	void soltar(Nota& v)
	{
		v.n->keyup();
		v.mod.soltar();
	}

	void terminar(Nota& v)	// se soltó su tecla
	{
		v.apretada = false;
		if(pedal)
			v.sostenida = true;
		else
			soltar(v);
	}

	int32_t falta(int altura) const	// desde donde quedó la nota anterior hasta ésta
	{
		return paso && anterior ? tabla->midinote_to_logfreq(anterior->altura) + anterior->n->desliz - tabla->midinote_to_logfreq(altura) : 0;
	}

	void ligar(int tecla)	// en Mono: la nota sigue, en otra tecla
	{
		auto& v = *sola;
		v.tecla = tecla;
		v.mod.tecla(tecla);
		const int altura = alturaDe(tecla, v.mod);
		const int32_t d = falta(altura);
		v.altura = altura;
		v.n->ligar(v.puesta.p.data(), altura, v.fuerza, 1);
		v.n->desliz = d;
	}

	void ponerLfo(const Voz& de)
	{
		std::copy_n(de.p.data() + 137, 6, lfoPuesto.begin());
		lfo.reset(lfoPuesto.data());
	}

	// Lo que la modulación le hace a una nota. Lo que el motor sólo entiende de a enteros va en la voz; lo demás, aparte.
	Voz armar(Nota& v, float* x) const
	{
		const auto& l = mod->voz[cual];
		Voz q = v.voz;
		float suma[mod::Activas];
		l.sumar(v.mod, suma);
		for(int g = 0; g < l.grupos; ++g)
		{
			const int b = l.cual[size_t(g)];
			if(b > 144)
			{
				x[g] = suma[g];
				continue;
			}
			const float ini = v.voz.p[size_t(b)], fin = std::max(float(tope(b)), ini), todo = float(tope(b));
			x[g] = std::clamp(ini + suma[g] * todo, 0.f, fin);
			if(&v == ultima)
				mod->vivo(l, g, std::min(1.f, x[g] / todo));
			const int k = b < 126 ? b % 21 : -1;
			if(k == 16)
				q.p[size_t(b)] = uint8_t(std::min(fin, std::ceil(ini + l.sube[size_t(g)] * todo)));
			else if(k < 18 && b != 135)	// Coarse, Fine, Detune y Feedback no pasan por la voz
				q.p[size_t(b)] = uint8_t(std::lround(x[g]));
		}
		return q;
	}

	void mover(Nota& v)	// antes de cada tramo de 64
	{
		v.mod.avanzar(*mod, v.nueva ? 0 : mod->paso());
		v.nueva = false;
		float x[mod::Activas];
		const Voz q = armar(v, x);
		if(q.p != v.puesta.p)
		{
			v.puesta = q;
			v.n->update(v.puesta.p.data(), v.altura, v.fuerza, 1);
		}
		float tono[6][3];
		bool conTono[6] = {};
		v.cents = v.semitonos = 0;
		v.feedback = -1;
		std::fill(v.n->modNivel, v.n->modNivel + 6, 0);
		std::fill(v.n->modTono, v.n->modTono + 6, 0);
		const auto& l = mod->voz[cual];
		for(int g = 0; g < l.grupos; ++g)
		{
			const int b = l.cual[size_t(g)], op = b / 21, k = b % 21;
			if(b == mod::Comun::DeVozCents)
			{
				const float queda = std::clamp(cents + x[g] * 100, -50.f, 50.f);
				v.cents = queda - cents;
				if(&v == ultima)
					mod->vivo(l, g, queda / 100 + .5f);
			}
			else if(b == mod::Comun::DeVozTranspose)
			{
				constexpr float M = mod::Semitonos;
				const float queda = std::clamp(float(transpose) + x[g] * 2 * M, -M, M);
				v.semitonos = queda - float(transpose);
				if(&v == ultima)
					mod->vivo(l, g, queda / (2 * M) + .5f);
			}
			else if(b == 135)
				v.feedback = x[g];
			else if(b < 126 && k == 16)
				v.n->moverNivel(op, x[g]);
			else if(b < 126 && k >= 18)
			{
				if(!conTono[op])
					for(int i = 0; i < 3; ++i)
						tono[op][i] = v.voz.p[size_t(op * 21 + 18 + i)];
				conTono[op] = true;
				tono[op][k - 18] = x[g];
			}
		}
		for(int op = 0; op < 6; ++op)
		{
			if(conTono[op])
				v.n->moverTono(op, tono[op][0], tono[op][1], tono[op][2], v.voz.p.data());
			const bool fijo = v.puesta.p[size_t(op * 21 + 17)];	// en Fixed no sigue a la tecla: tampoco a Transpose
			v.n->modTono[op] += int(std::lround((v.cents + (fijo ? 0 : v.semitonos * 100)) * ((1 << 24) / 1200.0)));
		}
		if(&v == ultima && !std::equal(lfoPuesto.begin(), lfoPuesto.end(), deLfo(q).p.data() + 137))
			ponerLfo(deLfo(q));
	}

	// El LFO es uno por lado: es el del preset de ahora, con lo que la modulación le hace a la última nota
	const Voz& deLfo(const Voz& q) const { return ultima->preset == preset ? q : voz; }

	int alturaDe(int tecla, const mod::Nota& q) const
	{
		float transporte = voz.p[144];
		if(mod)	// la modulación lo elige al empezar la nota
		{
			const auto& l = mod->voz[cual];
			float suma[mod::Activas];
			l.sumar(q, suma);
			for(int g = 0; g < l.grupos; ++g)
				if(l.cual[size_t(g)] == 144)
					transporte = std::clamp(transporte + suma[g] * 48, 0.f, 48.f);
		}
		int n = tecla + int(std::lround(transporte)) - 24 + transpose;
		while(n < 0) n += 12;	// el motor no tiene más lugar: sigue en la octava de al lado
		while(n > 127) n -= 12;
		return n;
	}
};

struct Tablas
{
	int32_t altura[Freqlut::Largo];
	uint32_t lfoUnidad, lfoRelacion, envolvente;
	int tono;
};

const Tablas* Lado::frecuencia(double sr)
{
	static std::mutex traba;
	static std::map<double, Tablas> hechas;
	const std::lock_guard guarda(traba);
	if(hechas.empty())
	{
		Exp2::init();
		Tanh::init();
		Sin::init();
		Porta::rates[0] = 1 << 30;	// el de Dexed, apagado: al editar, la nota salta enseguida a su altura. El Glide va aparte (Dx7Note::desliz)
	}
	const auto [t, nueva] = hechas.try_emplace(sr);
	if(nueva)
	{
		Freqlut::calcular(sr, t->second.altura);
		Lfo::init(sr);
		PitchEnv::init(sr);
		Env::init_sr(sr);
		t->second.lfoUnidad = Lfo::unit_;
		t->second.lfoRelacion = Lfo::lforatio_;
		t->second.tono = PitchEnv::unit_;
		t->second.envolvente = Env::sr_multiplier;
	}
	usar(&t->second);
	return &t->second;
}

void Lado::usar(const Tablas* t)
{
	Freqlut::usar(t->altura);
	Lfo::unit_ = t->lfoUnidad;
	Lfo::lforatio_ = t->lfoRelacion;
	PitchEnv::unit_ = t->tono;
	Env::sr_multiplier = t->envolvente;
}

Lado::Lado() : m(std::make_unique<Interno>())
{
	reiniciar();
}

Lado::~Lado() = default;

void Lado::reiniciar()
{
	m->vaciar();
	m->pedal = false;
	m->c.pitch_cc = 0x2000;
	m->c.modwheel_cc = 0;
	m->c.refresh();
	m->lfo = {};
	m->ponerLfo(m->voz);
}

bool Lado::liga(int tecla) const { return m->mono && m->apretadas && m->sola && m->sola->apretada && m->sola->preset == m->preset && m->sola->tecla == tecla; }

void Lado::notaOn(int tecla, int fuerza, float azar)
{
	if(fuerza <= 0)
		return notaOff(tecla);

	if(m->mono)
	{
		const bool ligada = m->sola && liga(m->sola->tecla);
		if(m->apretadas == m->teclas.size())	// se olvida la más vieja
		{
			std::copy(m->teclas.begin() + 1, m->teclas.end(), m->teclas.begin());
			--m->apretadas;
		}
		m->teclas[m->apretadas++] = tecla;
		if(ligada)
			return m->ligar(tecla);
	}

	mod::Nota suya;
	suya.empezar(tecla, fuerza, azar);
	if(m->mod || m->filtro.corre())
		suya.avanzar(m->mod ? *m->mod : *m->filtro.mod, 0);
	const int altura = m->alturaDe(tecla, suya);

	// La voz que menos se nota al reemplazarla: primero las calladas, después las soltadas,
	// después la misma altura. Si empatan, la más vieja.
	bool primera = true;
	int mejor = m->siguiente, mejorPuntaje = -1;
	for(int i = 0; i < Voces; ++i)
	{
		const int k = (m->siguiente + i) % Voces;
		const auto& v = m->notas[k];
		if(v.apretada)
			primera = false;
		const int puntaje = (v.n->isPlaying() ? 0 : 4) + (v.apretada ? 0 : 2) + (v.altura == altura ? 1 : 0);
		if(puntaje > mejorPuntaje || (puntaje == mejorPuntaje && v.orden < m->notas[mejor].orden))
		{
			mejor = k;
			mejorPuntaje = puntaje;
		}
	}
	if(primera)
		m->lfo.keydown();
	if(m->mono && m->sola)
		mejor = int(m->sola - m->notas);
	const int32_t falta = m->falta(altura);

	m->siguiente = (mejor + 1) % Voces;
	auto& v = m->notas[mejor];
	const bool deCero = m->voz.p[136], reemplaza = v.n->isPlaying();	// Osc Sync
	if(deCero && reemplaza)
		m->despedir(v);
	v.tecla = tecla;
	v.altura = altura;
	v.fuerza = fuerza;
	v.sostenida = m->pedal;
	v.apretada = true;
	v.orden = m->orden++;
	v.preset = m->preset;
	v.voz = v.puesta = m->voz;
	v.mod = suya;
	v.nueva = true;
	v.feedback = -1;
	m->ultima = m->anterior = &v;
	if(m->mono)
		m->sola = &v;
	v.n->desliz = falta;
	std::fill(v.n->modNivel, v.n->modNivel + 6, 0);
	std::fill(v.n->modTono, v.n->modTono + 6, 0);
	if(m->mod)
	{
		float x[mod::Activas];
		v.puesta = m->armar(v, x);
	}

	v.n->init(v.puesta.p.data(), altura, fuerza, 1, &m->c);
	if(deCero)	// Dexed no lo hace si la voz todavía suena, aunque no se oiga: el grave cambiaba de un golpe a otro
		v.n->oscSync();
	else
	{
		// Dos notas iguales arrancan con la misma fase, o se cancelarían al azar
		for(const auto& o : m->notas)
		{
			if(&o != &v && o.altura == altura && o.n->isPlaying())
			{
				v.n->transferPhase(*o.n);
				break;
			}
		}
	}
	v.viva = true;
}

void Lado::notaOff(int tecla)
{
	if(m->mono)
	{
		const auto fin = m->teclas.begin() + std::ptrdiff_t(m->apretadas), cual = std::find(m->teclas.begin(), fin, tecla);
		if(cual == fin)
			return;
		std::copy(cual + 1, fin, cual);
		--m->apretadas;
		if(!m->sola || !m->sola->apretada)
			return;
		if(!m->apretadas)
			m->terminar(*m->sola);
		else if(const int queda = m->teclas[m->apretadas - 1]; queda != m->sola->tecla)
			m->ligar(queda);
		return;
	}
	for(auto& v : m->notas)
	{
		if(v.tecla != tecla || !v.apretada)
			continue;
		m->terminar(v);
		return;
	}
}

void Lado::pedal(bool apretado)
{
	m->pedal = apretado;
	if(apretado)
		return;
	for(auto& v : m->notas)
	{
		if(!v.sostenida || v.apretada)
			continue;
		m->soltar(v);
		v.sostenida = false;
	}
}

void Lado::rueda(int valor)
{
	m->c.modwheel_cc = valor;
	m->c.refresh();
}

void Lado::bend(int valor)
{
	m->c.pitch_cc = valor;
}

void Lado::soltarTodo()
{
	for(auto& v : m->notas)
		if(v.apretada)
			m->terminar(v);
	pedal(false);
	m->apretadas = 0;
	m->anterior = nullptr;	// al darle play, la primera nota no se desliza desde lo último que sonó
}

void Lado::callar()
{
	m->vaciar();
}

void Lado::ponerVoz(const Voz& voz)
{
	callar();
	editarVoz(voz);
}

// El LFO es uno por lado, como en el DX7: las notas viejas siguen con el del preset nuevo
void Lado::cambiarVoz(const Voz& voz)
{
	++m->preset;
	editarVoz(voz);
}

void Lado::editarVoz(const Voz& voz)
{
	m->voz = voz;
	sanear(m->voz);
	for(auto& v : m->notas)
		if(v.viva && v.preset == m->preset)
		{
			v.voz = m->voz;
			if(!m->mod)	// con modulación, se arma antes del próximo tramo
			{
				v.puesta = v.voz;
				v.n->update(v.puesta.p.data(), v.altura, v.fuerza, 1);
			}
		}
	if(!m->mod || !m->ultima)
		m->ponerLfo(m->voz);
}

void Lado::modular(const mod::Comun* c, int lado)
{
	m->cual = lado;
	if(std::exchange(m->mod, c) && !c)	// todo vuelve a donde están las perillas
	{
		for(auto& v : m->notas)
		{
			std::fill(v.n->modNivel, v.n->modNivel + 6, 0);
			std::fill(v.n->modTono, v.n->modTono + 6, 0);
			v.feedback = -1;
			if(v.viva && v.puesta.p != v.voz.p)
			{
				v.puesta = v.voz;
				v.n->update(v.puesta.p.data(), v.altura, v.fuerza, 1);
			}
		}
		m->ponerLfo(m->voz);
	}
}

void Lado::afinacion(float cents)
{
	m->cents = cents;
	m->c.masterTune = int(std::lround(cents * ((1 << 24) / 1200.0)));
}

void Lado::transpose(int semitonos)
{
	m->transpose = semitonos;
}

void Lado::rangoBend(int semitonos)
{
	m->c.pitch_range_up = m->c.pitch_range_dn = semitonos;
}

void Lado::mono(bool si)
{
	if(si == m->mono)
		return;
	for(auto& v : m->notas)
		if(v.apretada || v.sostenida)
		{
			v.apretada = v.sostenida = false;
			m->soltar(v);
		}
	m->mono = si;
	m->sola = nullptr;
	m->apretadas = 0;
}

void Lado::glide(int valor, double sr)
{
	// Porta::init_sr, con los 127 pasos de Dexed repartidos en 99
	m->paso = valor <= 0 ? 0 : std::max(1, int32_t(std::lround((1 << 24) / 12. * 2100 * std::exp2(-.062 * 127 / 99 * std::min(valor, 99)) * N / sr)));
	if(!m->paso)
		for(auto& v : m->notas)
			v.n->desliz = 0;
}

void Lado::filtrar(const FiltroNotas& f, const mod::Comun* c)
{
	auto& t = m->filtro;
	t.pedido = f;
	t.mod = c;
	if(f.on && (t.cuanto == 0 || f.tipo == t.ahora.tipo))	// otro tipo: recién cuando el anterior terminó de apagarse
		t.ahora = f;
}

int Lado::lugarFiltro() const { return m->filtro.ahora.lugar; }

void Lado::bloque(float* salida)
{
	bloque(salida, nullptr, nullptr, nullptr);
}

bool Lado::bloque(float* salida, const float* ganancia, float* filtrado, float* cuanto)
{
	for(int i = 0; i < N; ++i)
		salida[i] = 0;
	auto& t = m->filtro;
	const bool filtra = filtrado && t.corre();
	bool sonaba = false;
	for(int k = 0; k < Voces; ++k)
	{
		auto& v = m->notas[k];
		if(!v.viva)
			continue;
		if(m->mod)
			m->mover(v);
		else if(filtra && (v.n->isPlaying() || t.n[k].despierta))
		{
			v.mod.avanzar(*t.mod, v.nueva ? 0 : t.mod->paso());
			v.nueva = false;
		}
	}
	m->motor.fina = m->mod != nullptr;
	m->lfoValor = m->lfo.getsample();
	m->lfoDemora = m->lfo.getdelay();
	int32_t* b = m->buf.get();
	bool suena[Voces] = {};
	const float paso = filtra ? float(1 - std::exp(-2 * 3.14159265358979 * 10 / N * t.mod->paso())) : 0;	// lo de abajo de 10 Hz, como en Motor
	for(int k = 0; k < Voces; ++k)
	{
		auto& v = m->notas[k];
		auto& q = t.n[k];
		if(!v.viva)
			continue;
		const bool toca = v.n->isPlaying();
		m->tocar(v, b);
		if(auto& d = v.n->desliz; d)
			d = d > 0 ? std::max(0, d - m->paso) : std::min(0, d + m->paso);
		suena[k] = filtra && (toca || q.despierta);
		sonaba |= toca || q.despierta;
		for(int i = 0; i < N; ++i)
		{
			float s = Interno::nivel(b[i]);
			if(v.colaVa < v.colaFin)
				s += v.cola[size_t(v.colaVa++)];
			salida[i] += s;
			t.x[k][i] = s;
		}
		if(!suena[k])
			continue;
		float grave = q.grave;
		for(int i = 0; i < N; ++i)
		{
			grave += paso * (t.x[k][i] - grave);
			t.x[k][i] = (t.x[k][i] - grave) * ganancia[i];
		}
		q.grave = std::abs(grave) < 1e-9f ? 0 : grave;
		// Terminada la nota, su filtro se apaga en un segundo: los que silban solos no quedan sonando
		q.cola = toca ? 1 : std::max(0.f, q.cola - t.mod->paso());
	}
	if(!filtra)
		return false;

	float hz[Voces] = {}, resonancia[Voces] = {}, seco[Voces] = {}, mojado[Voces] = {};
	const auto& l = t.mod->efectos;
	for(int k = 0; k < Voces; ++k)
	{
		if(!suena[k])
			std::fill_n(t.y[k], N, 0.f);
		else
		{
			auto p = t.ahora.p;
			float suma[fx::Perillas] = {};
			for(int i = 0; i < l.n; ++i)
			{
				const auto& a = l.a[size_t(i)];
				const int c = l.cual[size_t(a.grupo)];
				if(c / fx::Perillas == t.ahora.lugar)
					suma[c % fx::Perillas] += m->notas[k].mod.valor(a.c);
			}
			for(size_t i = 0; i < fx::Perillas; ++i)
				if(suma[i] != 0)
					p[i] = std::clamp(p[i] + suma[i] * 100, 0.f, 100.f);
			auto& q = t.n[k];
			if(!q.despierta || p != q.p)
			{
				q.p = p;
				q.f = fx::filtroDe(p);
			}
			const auto& f = q.f;
			hz[k] = f.hz;
			resonancia[k] = f.resonancia;
			seco[k] = f.seco;
			mojado[k] = f.mojado;
			if(!q.despierta)
			{
				q.seco = f.seco;
				q.mojado = f.mojado;
				q.despierta = true;
			}
			std::copy_n(t.x[k], N, t.y[k]);
		}
	}
	fx::surge::filtrar(t.coro.get(), N / t.mod->paso(), t.ahora.tipo, suena, hz, resonancia, t.y);
	std::fill_n(filtrado, N, 0.f);
	for(int k = 0; k < Voces; ++k)
	{
		if(!suena[k])
			continue;
		auto& q = t.n[k];
		float pico = 0;
		const bool toca = m->notas[k].n->isPlaying();
		for(int i = 0; i < N; ++i)
		{
			const float u = float(i + 1) / N;
			filtrado[i] += t.y[k][i] = (t.x[k][i] * (q.seco + (seco[k] - q.seco) * u) + t.y[k][i] * (q.mojado + (mojado[k] - q.mojado) * u)) * q.cola;
		}
		if(!toca)
			for(int i = 0; i < N; ++i)
				pico = std::max(pico, std::abs(t.y[k][i]));
		q.seco = seco[k];
		q.mojado = mojado[k];
		q.silencio = toca || pico > 1e-6f ? 0 : q.silencio + 1;
		if(q.cola <= 0 || float(q.silencio) * t.mod->paso() > .1f)
			t.dormir(k);
	}

	const float meta = t.pedido.on && t.pedido.tipo == t.ahora.tipo ? 1.f : 0.f, sube = t.mod->paso() / N / .01f;	// 10 ms, como los efectos
	if(!sonaba)
		t.cuanto = meta;
	for(int i = 0; i < N; ++i)
		cuanto[i] = t.cuanto = meta > t.cuanto ? std::min(meta, t.cuanto + sube) : std::max(meta, t.cuanto - sube);
	if(t.cuanto == 0)	// apagado: que la próxima vez arranque de cero
		for(int k = 0; k < Voces; ++k)
			t.dormir(k);
	return true;
}
