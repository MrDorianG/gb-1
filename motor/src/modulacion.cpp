#include "modulacion.h"
#include "cadena.h"
#include "voz.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mod
{
namespace
{
constexpr double Pi = 3.14159265358979;
float entre(float v, float a, float b, float roto) { return std::isfinite(v) ? std::clamp(v, a, b) : roto; }
bool esLfo(int s) { return s >= Lfo1 && s <= Lfo4; }
double resto(double x) { return x - std::floor(x); }
}

double hercios(const float rate) { return .05 * std::exp2(rate / 100 * 10.965784284662087); }	// 2000 veces entre punta y punta
static float hasta(const float maximo, const float v) { return v <= 0 ? 0 : .002f + maximo * (v / 100) * (v / 100) * (v / 100); }
float segundos(const float v) { return hasta(4, v); }
float segundosEnv(const float v) { return hasta(5, v); }

float doblar(float t, const float c)
{
	t = std::clamp(t, 0.f, 1.f);
	if(c == 0)
		return t;
	if(c == -1)
		return t * t;
	const float k = std::exp2(std::abs(c));
	return c > 0 ? 1 - std::pow(1 - t, k) : std::pow(t, k);
}

float doblezPor(const float y)
{
	const float h = std::clamp(std::max(y, 1 - y), .5f, .9999f), c = std::min(DoblezMaximo, std::log2(-std::log2(1 - h)));
	return y >= .5f ? c : -c;
}

float curva(const Forma& f, const float x)
{
	int i = 0;	// el último punto que no pasa de x, sin contar el del final
	for(int fin = f.n - 1; fin - i > 1;)
	{
		const int m = (i + fin) / 2;
		(x >= f.p[size_t(m)].x ? i : fin) = m;
	}
	const auto &a = f.p[size_t(i)], &b = f.p[size_t(i + 1)];
	float t = b.x > a.x ? std::clamp((x - a.x) / (b.x - a.x), 0.f, 1.f) : 1;
	if(std::abs(a.curva) > .05f)
		t = (std::exp(a.curva * t) - 1) / (std::exp(a.curva) - 1);
	if(f.redonda)
		t = .5f - .5f * std::cos(t * float(Pi));
	return a.y + (b.y - a.y) * t;
}

// Lo mismo que se ve con Round, pero sin Round: cada tramo pasa a ser varios, cada uno con su curva
static bool enderezar(Forma& f, const int partes)
{
	Forma r;
	r.p = {};
	r.n = 0;
	r.redonda = false;
	const auto suma = [&](const Punto& q) { if(r.n < Puntos) r.p[size_t(r.n)] = q; ++r.n; };
	for(int k = 0; k + 1 < f.n; ++k)
	{
		const auto &a = f.p[size_t(k)], &b = f.p[size_t(k + 1)];
		if(a.y == b.y || b.x <= a.x)
		{
			suma({a.x, a.y, 0});
			continue;
		}
		const auto lugar = [&](int j) {	// dónde va por la parte j
			const float u = float(j) / float(partes);
			return a.x + (b.x - a.x) * (j == partes ? 1 : std::abs(a.curva) > .05f ? std::log(1 + u * (std::exp(a.curva) - 1)) / a.curva : u);
		};
		for(int j = 0; j < partes; ++j)	// cada pedazo, con la curva que pasa por su medio
		{
			const float x0 = lugar(j), x1 = lugar(j + 1), y0 = curva(f, x0), y1 = j == partes - 1 ? b.y : curva(f, x1);
			const float t = std::clamp((curva(f, (x0 + x1) / 2) - y0) / (y1 - y0), .001f, .999f);
			suma({x0, y0, std::clamp(2 * std::log(1 / t - 1), -20.f, 20.f)});
		}
	}
	suma({f.p[size_t(f.n - 1)].x, f.p[size_t(f.n - 1)].y, 0});
	if(r.n > Puntos)
		return false;
	f = r;
	return true;
}

bool pintar(Forma& forma, const int i, const int n, const float y, const Figura fig)
{
	if(n < 1 || i < 0 || i >= n || forma.n < 2)
		return false;
	constexpr float Cerca = 1e-5f;
	Forma f = forma;
	const float a = float(i) / float(n), b = float(i + 1) / float(n);
	const auto corta = [&](float x) {	// si cae en medio de un tramo que se mueve
		for(int k = 0; k + 1 < f.n; ++k)
			if(const auto &p = f.p[size_t(k)], &q = f.p[size_t(k + 1)]; p.x < x - Cerca && q.x > x + Cerca)
				return p.y != q.y;
		return false;
	};
	if(f.redonda && (corta(a) || corta(b)) && !enderezar(f, 4))
		enderezar(f, 2);	// si tampoco entra, sigue con Round

	std::array<Punto, 2 * Puntos> r{};
	int c = 0;
	const auto suma = [&](Punto q) { r[size_t(c++)] = q; };
	if(i > 0)
	{
		int k = 0;
		while(f.p[size_t(k)].x < a - Cerca)
			suma(f.p[size_t(k++)]);
		if(f.p[size_t(k)].x <= a + Cerca)
			suma({a, f.p[size_t(k)].y, 0});
		else
		{
			const float x0 = r[size_t(c - 1)].x, corte = curva(f, a);
			r[size_t(c - 1)].curva *= (a - x0) / (f.p[size_t(k)].x - x0);
			suma({a, corte, 0});
		}
	}
	switch(fig)
	{
	case Sube: suma({a, 0, 0}); suma({b, y, 0}); break;
	case Baja: suma({a, y, 0}); suma({b, 0, 0}); break;
	case Triangulo: suma({a, 0, 0}); suma({(a + b) / 2, y, 0}); suma({b, 0, 0}); break;
	default: suma({a, y, 0}); suma({b, y, 0});
	}
	if(i < n - 1)
	{
		int k = f.n - 1;
		while(f.p[size_t(k)].x > b + Cerca)
			--k;
		const auto& p = f.p[size_t(k)];
		if(p.x >= b - Cerca)
			suma({b, p.y, p.curva});
		else
		{
			const float x1 = f.p[size_t(k + 1)].x;
			suma({b, curva(f, b), p.curva * (x1 - b) / (x1 - p.x)});
		}
		while(++k < f.n)
			suma(f.p[size_t(k)]);
	}

	// Fuera lo que no cambia nada: puntos repetidos y los del medio de una línea quieta
	int m = 0;
	for(int k = 0; k < c; ++k)
	{
		const auto q = r[size_t(k)];
		if(m && k < c - 1 && r[size_t(m - 1)].x == q.x && r[size_t(m - 1)].y == q.y)
		{
			r[size_t(m - 1)].curva = q.curva;
			continue;
		}
		if(m > 1 && r[size_t(m - 1)].y == q.y && r[size_t(m - 2)].y == q.y)
			--m;
		r[size_t(m++)] = q;
	}
	if(m > Puntos)
		return false;
	f.p = {};
	std::copy(r.begin(), r.begin() + m, f.p.begin());
	f.n = m;
	forma = f;
	return true;
}

// Las perillas de la modulación y los macros siguen a cualquiera, hasta a sí mismos: usan el valor del paso anterior
bool acepta(const Fuente s, const Destino& d)
{
	if(s < 0 || s >= Fuentes)
		return false;
	switch(d.que)
	{
	case Destino::DeVoz: return (d.lado == 0 || d.lado == 1) && modulable(d.cual);
	case Destino::Mezcla: return (d.lado == 0 || d.lado == 1) && d.cual >= 0 && d.cual < DeMezclas;
	case Destino::Efecto: return d.cual >= 0 && d.cual < fx::Lugares * fx::Perillas;
	case Destino::Perilla: return d.cual >= 0 && d.cual < Perillas;
	default: return false;
	}
}

void Lista::sumar(const Nota& q, float* suma) const
{
	std::fill(suma, suma + grupos, 0.f);
	for(int i = 0; i < n; ++i)
		suma[a[size_t(i)].grupo] += q.valor(a[size_t(i)].c);
}

// El mismo valor cada vez para el mismo paso
static double dado(const int64_t n, const uint32_t cual)
{
	uint64_t x = uint64_t(n) * 0x9e3779b97f4a7c15u + (uint64_t(0x9e3779b9u) << 32 | cual * 2654435761u);
	x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9u;
	x = (x ^ x >> 27) * 0x94d049bb133111ebu;
	return double((x ^ x >> 31) >> 11) / 9007199254740991.;
}

float azar(const int tipo, const double p, const float suave, const uint32_t cual)
{
	const double piso = std::floor(p), x = p - piso;
	const auto n = int64_t(piso);
	const auto s = [](double z) { return z * z * (3 - 2 * z); };
	switch(tipo)
	{
	case Steps:
	{
		const double a = dado(n - 1, cual), b = dado(n, cual);
		return float(a + (b - a) * (suave > 0 ? s(std::min(1., x * 100 / suave)) : 1));
	}
	case Waves: return float(.5 + .48 * std::sin(p * Pi) * (.35 + .65 * dado(n, cual)));
	case Chaos: return float(std::clamp(.5 + .3 * std::sin(p * 2.3) * std::cos(p * .9) + .2 * std::sin(p * 5.1 + 2 * std::sin(p * 1.7)), 0., 1.));
	default:
	{
		const double a = dado(n, cual), b = dado(n + 1, cual);
		return float(a + (b - a) * s(x));
	}
	}
}

// ---- Una nota --------------------------------------------------------------

void Nota::empezar(const int tecla, const int fuerza, const float azar)
{
	*this = {};
	m_edad = 0;
	m_apretada = true;
	m_v[Velocity] = std::clamp(float(fuerza) / 127, 0.f, 1.f);
	this->tecla(tecla);
	m_v[Random] = azar;
}

void Nota::tecla(const int n) { m_v[Keyboard] = std::clamp(float(n) / 120, 0.f, 1.f); }	// el medio, en C5

// p: Delay, Attack, Decay, Sustain y Release. Guarda por dónde va de cada tramo, así mover una perilla no la hace saltar.
void Nota::envolvente(Env& e, const float* p, const DoblezEnv& c, float dt) const
{
	enum { Espera, Sube, Baja, Queda, Suelta, Fin };
	if(!m_apretada && e.tramo < Suelta)
		e = {m_edad >= 1e9 ? Fin : Suelta, 0, e.v, e.v};
	const float s = p[3] / 100;
	while(e.tramo != Queda && e.tramo != Fin)
	{
		const float dura = segundosEnv(p[e.tramo == Suelta ? 4 : e.tramo]), falta = (1 - e.x) * dura;
		if(dt < falta)
		{
			e.x += dt / dura;
			break;
		}
		dt -= falta;
		e.x = 0;
		++e.tramo;
	}
	e.v = e.tramo == Sube ? doblar(e.x, c.a) : e.tramo == Baja ? s + (1 - s) * bajar(e.x, c.d) : e.tramo == Queda ? s : e.tramo == Suelta ? e.desde * bajar(e.x, c.r) : 0;
}

static float entrada(const float t, const float entra) { return t < 0 ? 0 : t >= entra ? 1 : t / entra; }

void Nota::tomar(const Comun& c)
{
	for(size_t i = 0; i < Macros; ++i)
		if(!c.m_macMovido[i])
			m_v[i] = c.m_v[i];
	for(size_t i = 0; i < Lfos; ++i)
		if(c.m.lfo[i].modo == Free)
			m_v[Lfo1 + i] = c.m_v[Lfo1 + i];
	for(const size_t s : {size_t(Rnd1), size_t(Rnd2), size_t(Wheel), size_t(Aftertouch)})
		m_v[s] = c.m_v[s];
}

void Nota::macros(const Comun& c, const float* p)
{
	for(int i = 0; i < Macros; ++i)
		if(c.m_macMovido[size_t(i)])
			m_v[size_t(i)] = p[perillaMac(i)] / 100;
}

void Nota::fuerzaLfo(const int i, const float* p, const float cantidad)
{
	const float* q = p + perillaLfo(i, 0);
	m_fuerza[size_t(Lfo1 + i)] = entrada(float(m_edad) - segundos(q[2]), segundos(q[3])) * (cantidad / 100);
}

void Nota::arrancar(const Comun& c)
{
	const float* p = c.m_p.data();
	tomar(c);
	macros(c, p);
	m_fuerza.fill(1);
	for(int i = 0; i < Lfos; ++i)
	{
		const float* q = p + perillaLfo(i, 0);
		fuerzaLfo(i, p, q[CantidadLfo]);
		if(c.m.lfo[size_t(i)].modo != Free)
			m_v[size_t(Lfo1 + i)] = curva(c.m.formas[size_t(i)], float(c.m.lfo[size_t(i)].modo == OneShot ? q[1] / 100 : resto(q[1] / 100)));
	}
	for(int i = 0; i < Rnds; ++i)
		m_fuerza[size_t(Rnd1 + i)] = entrada(float(m_edad) - segundos(p[perillaRnd(i, 2)]), segundos(p[perillaRnd(i, 3)]));
	float propias[Perillas];
	for(int k = 0; k < 2; ++k)	// dos veces: un macro que mueve otro, y después lo que mueve ese macro
	{
		c.ajustes(*this, propias);
		macros(c, propias);
		for(int i = 0; i < Lfos; ++i)
			fuerzaLfo(i, p, propias[perillaLfo(i, CantidadLfo)]);
	}
}

void Nota::avanzar(const Comun& c, const float dt)
{
	if(c.perillas.n && m_nueva)
		arrancar(c);
	tomar(c);
	float propias[Perillas];
	const float* p = c.m_p.data();
	if(c.perillas.n)	// lo que las mueve puede ser de esta nota
	{
		c.ajustes(*this, propias);
		p = propias;
		macros(c, p);
	}
	m_edad += dt;
	m_fuerza.fill(1);
	for(int i = 0; i < Lfos; ++i)
	{
		if(!c.m_usa[size_t(Lfo1 + i)] && this != &c.ultima)	// la última se calcula siempre, para el dibujo
			continue;
		const auto& a = c.m.lfo[size_t(i)];
		const float* q = p + perillaLfo(i, 0);
		fuerzaLfo(i, p, q[CantidadLfo]);
		if(a.modo == Free)
			continue;
		auto& fase = m_fase[size_t(i)];
		fase += dt * c.hercios(q[0], a.sync);
		const double x = fase + q[1] / 100;
		const float v = curva(c.m.formas[size_t(i)], float(a.modo == OneShot ? std::min(x, 1.) : resto(x)));
		auto& suave = m_suave[size_t(i)];
		suave = m_nueva || q[4] <= 0 ? v : suave + (v - suave) * float(1 - std::exp(-dt / (.001f + .6f * (q[4] / 100) * (q[4] / 100))));
		m_v[size_t(Lfo1 + i)] = suave;
	}
	for(int i = 0; i < Rnds; ++i)
		m_fuerza[size_t(Rnd1 + i)] = entrada(float(m_edad) - segundos(p[perillaRnd(i, 2)]), segundos(p[perillaRnd(i, 3)]));
	for(int i = 0; i < Envs; ++i)
		if(c.m_usa[size_t(Env1 + i)] || this == &c.ultima)
		{
			envolvente(m_env[size_t(i)], p + perillaEnv(i, 0), c.m.dobleces[size_t(i)], dt);
			m_v[size_t(Env1 + i)] = m_env[size_t(i)].v;
		}
	m_nueva = false;
}

// ---- Lo de todas -----------------------------------------------------------

void Comun::preparar(const double sr)
{
	m_dt = float(64 / sr);
	m_llega = 1 - std::exp(-m_dt / .01f);
	m_faseLfo = {};
	m_faseRnd = {};
	m_suave = {};
	m_rueda = m_presion = 0;
	m_nueva = true;
	semilla(0x9e3779b9u);
	ultima = {};
	int n = 0;
	for(int i = 0; i < m_hay; ++i)	// lo que estaba entrando o saliendo, ya está
		if(m_puestas[size_t(i)].meta != 0)
		{
			m_puestas[size_t(n)] = m_puestas[size_t(i)];
			m_puestas[size_t(n)].c.cantidad = m_puestas[size_t(n)].meta;
			++n;
		}
	m_hay = n;
	m_mueve = false;
	armar();
	empezar();
}

void Comun::poner(const Mapa& nuevo)
{
	m = nuevo;
	m.n = std::clamp(m.n, 0, Conexiones);
	const auto cien = [](float& v, float ini) { v = entre(v, 0, 100, ini); };
	for(int i = 0; i < Lfos; ++i)
	{
		auto& a = m.lfo[size_t(i)];
		const AjusteLfo ini;
		cien(a.rate, ini.rate); cien(a.fase, 0); cien(a.delay, 0); cien(a.fadeIn, 0); cien(a.smooth, 0); cien(a.cantidad, 100);
		a.div = std::clamp(a.div, 0, fx::Divisiones - 1);
		a.modo = std::clamp(a.modo, 0, int(OneShot));
		const float p[] = {a.sync ? 100 * fx::lugarDivision(fx::Chorus, a.div) : a.rate, a.fase, a.delay, a.fadeIn, a.smooth};	// con Sync, la modulación de Rate mueve la división
		std::copy(std::begin(p), std::end(p), m_p.begin() + perillaLfo(i, 0));	// Amount va de a poco, en avanzar
		auto& f = m.formas[size_t(i)];
		if(f.n < 2 || f.n > Puntos)
			f = {};
		float x = 0;
		for(int k = 0; k < f.n; ++k)
		{
			auto& q = f.p[size_t(k)];
			x = q.x = entre(q.x, x, 1, x);
			q.y = entre(q.y, 0, 1, 0);
			q.curva = entre(q.curva, -20, 20, 0);
		}
	}
	for(int i = 0; i < Envs; ++i)
	{
		auto& a = m.env[size_t(i)];
		const AjusteEnv ini;
		cien(a.delay, 0); cien(a.a, ini.a); cien(a.d, ini.d); cien(a.s, ini.s); cien(a.r, ini.r);
		const float p[] = {a.delay, a.a, a.d, a.s, a.r};
		std::copy(p, p + DeEnv, m_p.begin() + perillaEnv(i, 0));
		auto& c = m.dobleces[size_t(i)];
		const DoblezEnv viene;
		c = {entre(c.a, -DoblezMaximo, DoblezMaximo, viene.a), entre(c.d, -DoblezMaximo, DoblezMaximo, viene.d), entre(c.r, -DoblezMaximo, DoblezMaximo, viene.r)};
	}
	for(int i = 0; i < Rnds; ++i)
	{
		auto& a = m.rnd[size_t(i)];
		const AjusteRnd ini;
		cien(a.rate, ini.rate); cien(a.smooth, 0); cien(a.delay, 0); cien(a.fadeIn, 0);
		a.div = std::clamp(a.div, 0, fx::Divisiones - 1);
		a.tipo = std::clamp(a.tipo, 0, int(Chaos));
		const float p[] = {a.sync ? 100 * fx::lugarDivision(fx::Chorus, a.div) : a.rate, a.smooth, a.delay, a.fadeIn};
		std::copy(p, p + DeRnd, m_p.begin() + perillaRnd(i, 0));
	}
	for(float& v : m.mac)
		v = entre(v, 0, 1, 0);

	auto antes = m_puestas;
	const int habia = m_hay;
	m_hay = 0;
	for(int i = 0; i < Conexiones; ++i)
	{
		auto& c = m.c[size_t(i)];
		c.cantidad = entre(c.cantidad, -1, 1, 0);
		if(i >= m.n || c.muda || c.cantidad == 0 || !acepta(c.s, c.d))
		{
			m_vivo[size_t(i)].store(-1, std::memory_order_relaxed);
			continue;
		}
		auto& p = m_puestas[size_t(m_hay++)] = {c, c.cantidad, i};
		if(m_nueva)
			continue;
		p.c.cantidad = 0;
		for(int k = 0; k < habia; ++k)	// si ya estaba, sigue desde donde iba
		{
			auto& v = antes[size_t(k)].c;
			if(v.cantidad != 0 && v.s == c.s && v.bipolar == c.bipolar && v.d.que == c.d.que && v.d.lado == c.d.lado && v.d.cual == c.d.cual)
			{
				p.c.cantidad = std::exchange(v.cantidad, 0.f);
				break;
			}
		}
	}
	for(int k = 0; k < habia && !m_nueva && m_hay < Activas; ++k)
		if(antes[size_t(k)].c.cantidad != 0)
			m_puestas[size_t(m_hay++)] = {antes[size_t(k)].c, 0, -1};
	m_mueve = !m_nueva;
	armar();
	empezar();
}

void Comun::armar()
{
	for(auto* l : {&voz[0], &voz[1], &mezcla, &efectos, &perillas})
		l->n = l->grupos = 0;
	m_usa.fill(false);
	m_macMovido.fill(false);
	for(int i = 0; i < m_hay; ++i)
	{
		const auto& p = m_puestas[size_t(i)];
		const auto& c = p.c;
		m_usa[size_t(c.s)] = true;
		if(c.d.que == Destino::Perilla && c.d.cual >= perillaMac(0))
			m_macMovido[size_t(c.d.cual - perillaMac(0))] = true;
		int cual = c.d.cual;
		auto* l = &voz[c.d.lado & 1];
		if(c.d.que == Destino::Mezcla)
		{
			if(cual == Pan || cual == Vol) { l = &mezcla; cual += c.d.lado * 2; }
			else cual = cual == Cents ? DeVozCents : DeVozTranspose;
		}
		else if(c.d.que != Destino::DeVoz)
			l = c.d.que == Destino::Efecto ? &efectos : &perillas;
		int g = 0;
		while(g < l->grupos && l->cual[size_t(g)] != cual)
			++g;
		if(g == l->grupos)
		{
			l->cual[size_t(g)] = cual;
			l->sube[size_t(g)] = 0;
			++l->grupos;
		}
		l->sube[size_t(g)] += c.bipolar ? std::max(std::abs(c.cantidad), std::abs(p.meta)) / 2 : std::max({c.cantidad, p.meta, 0.f});
		l->a[size_t(l->n++)] = {c, p.indice, g};
	}
}

void Comun::vivo(const Lista& l, const int grupo, const float v) const
{
	for(int i = 0; i < l.n; ++i)
		if(l.a[size_t(i)].grupo == grupo && l.a[size_t(i)].indice >= 0)
			m_vivo[size_t(l.a[size_t(i)].indice)].store(v, std::memory_order_relaxed);
}

void Comun::ajustes(const Nota& q, float* p) const
{
	std::copy(m_p.begin(), m_p.end(), p);
	float suma[Activas];
	perillas.sumar(q, suma);
	for(int g = 0; g < perillas.grupos; ++g)
	{
		float& v = p[perillas.cual[size_t(g)]];
		v = std::clamp(v + suma[g] * 100, 0.f, 100.f);
	}
}

double Comun::hercios(const float rate, const bool sync) const
{
	return sync ? m_reloj.bpm / 60 / fx::pulsos(fx::divisionEn(fx::Chorus, rate / 100), m_reloj.compas) : mod::hercios(rate);
}

bool Comun::porNota(const Fuente s) const
{
	std::array<bool, Fuentes> suya{};
	for(const int k : {Env1, Env2, Random, Velocity, Keyboard})
		suya[size_t(k)] = true;
	const auto espera = [&](int demora) {	// en Free la onda es de todas, pero cada nota espera y entra por su cuenta
		const int entra = demora + 1;
		bool si = m_p[size_t(demora)] > 0 || m_p[size_t(entra)] > 0;
		for(int g = 0; g < perillas.grupos; ++g)
			si |= perillas.cual[size_t(g)] == demora || perillas.cual[size_t(g)] == entra;
		return si;
	};
	for(int i = 0; i < Lfos; ++i)
		suya[size_t(Lfo1 + i)] = m.lfo[size_t(i)].modo != Free || espera(perillaLfo(i, 2));
	for(int i = 0; i < Rnds; ++i)
		suya[size_t(Rnd1 + i)] = espera(perillaRnd(i, 2));
	for(bool cambia = true; cambia;)	// un macro, o la cantidad de un LFO, que mueve algo propio de cada nota también es de cada nota; y puede venir de otro
	{
		cambia = false;
		for(int i = 0; i < perillas.n; ++i)
		{
			const auto& c = perillas.a[size_t(i)];
			const int k = perillas.cual[size_t(c.grupo)];
			const int cual = k >= perillaMac(0) ? k - perillaMac(0) : k < perillaEnv(0, 0) && k % DeLfo == CantidadLfo ? Lfo1 + k / DeLfo : -1;
			if(cual >= 0 && suya[size_t(c.c.s)] && !suya[size_t(cual)])
				cambia = suya[size_t(cual)] = true;
		}
	}
	return suya[size_t(s)];
}

float Comun::dado()
{
	m_azar ^= m_azar << 13;
	m_azar ^= m_azar >> 17;
	m_azar ^= m_azar << 5;
	return float(m_azar >> 8) / 16777215;
}

bool Comun::avanzar(const Reloj& r)
{
	const bool cambia = std::exchange(m_mueve, false);
	if(cambia)
	{
		int n = 0;
		for(int i = 0; i < m_hay; ++i)
		{
			auto p = m_puestas[size_t(i)];
			const float falta = p.meta - p.c.cantidad;
			p.c.cantidad = std::abs(falta) < 1e-3f ? p.meta : p.c.cantidad + falta * m_llega;
			m_mueve |= p.c.cantidad != p.meta;
			if(p.c.cantidad != 0 || p.meta != 0)
				m_puestas[size_t(n++)] = p;
		}
		m_hay = n;
		armar();
	}
	m_reloj = r;
	const float dt = m_nueva ? 0 : m_dt, llega = m_nueva ? 1 : m_llega;
	for(size_t i = 0; i < Macros; ++i)	// FL los manda de a escalones
		m_v[i] += (m.mac[i] - m_v[i]) * llega;
	m_v[Wheel] += (m_rueda - m_v[Wheel]) * llega;
	m_v[Aftertouch] += (m_presion - m_v[Aftertouch]) * llega;
	for(int i = 0; i < Macros; ++i)
		m_p[size_t(perillaMac(i))] = m_v[size_t(i)] * 100;
	for(int i = 0; i < Lfos; ++i)
	{
		float& v = m_p[size_t(perillaLfo(i, CantidadLfo))];
		v += (m.lfo[size_t(i)].cantidad - v) * llega;
	}
	if(ultima.m_nueva)
		ultima.arrancar(*this);
	else
		ultima.tomar(*this);

	float p[Perillas];
	ajustes(ultima, p);
	const auto fase = [&](double& f, float rate, bool sync) {	// en Freeze queda donde estaba
		const int div = fx::divisionEn(fx::Chorus, rate / 100);
		f = sync && r.toca && div != fx::Congela ? r.posicion / fx::pulsos(div, r.compas) : f + dt * hercios(rate, sync);
	};
	for(int i = 0; i < Lfos; ++i)
	{
		const auto& a = m.lfo[size_t(i)];
		const float* q = p + perillaLfo(i, 0);
		fase(m_faseLfo[size_t(i)], q[0], a.sync);
		if(!m_usa[size_t(Lfo1 + i)])
			continue;
		const float v = curva(m.formas[size_t(i)], float(resto(m_faseLfo[size_t(i)] + q[1] / 100)));
		auto& suave = m_suave[size_t(i)];
		suave = m_nueva || q[4] <= 0 ? v : suave + (v - suave) * float(1 - std::exp(-m_dt / (.001f + .6f * (q[4] / 100) * (q[4] / 100))));
		m_v[size_t(Lfo1 + i)] = suave;
	}
	for(int i = 0; i < Rnds; ++i)
	{
		const auto& a = m.rnd[size_t(i)];
		const float* q = p + perillaRnd(i, 0);
		fase(m_faseRnd[size_t(i)], q[0], a.sync);
		if(m_usa[size_t(Rnd1 + i)])
			m_v[size_t(Rnd1 + i)] = azar(a.tipo, m_faseRnd[size_t(i)], q[1], uint32_t(i));
	}
	for(int g = 0; g < perillas.grupos; ++g)
		vivo(perillas, g, p[perillas.cual[size_t(g)]] / 100);
	ultima.avanzar(*this, ultima.m_nueva ? 0 : dt);
	for(int i = 0; i < Lfos; ++i)
	{
		const int modo = m.lfo[size_t(i)].modo;
		const double x = (modo == Free ? m_faseLfo[size_t(i)] : ultima.m_fase[size_t(i)]) + p[perillaLfo(i, 1)] / 100;
		const double va = modo == OneShot ? std::min(x, 1.) : resto(x);
		const double venia = m_donde[size_t(Lfo1 + i)].exchange(va, std::memory_order_relaxed);
		m_vueltas[size_t(i)].store(float(std::abs(va - venia - std::round(va - venia))) / m_dt, std::memory_order_relaxed);
	}
	for(int i = 0; i < Envs; ++i)
	{
		const auto& e = ultima.m_env[size_t(i)];
		m_donde[size_t(Env1 + i)].store(e.tramo >= 5 || ultima.m_edad >= 1e9 ? -1 : e.tramo + e.x, std::memory_order_relaxed);
	}
	for(int i = 0; i < Rnds; ++i)
		m_donde[size_t(Rnd1 + i)].store(m_faseRnd[size_t(i)], std::memory_order_relaxed);
	m_nueva = false;
	return cambia;
}
}
