#include "modulador.h"

#include <BinaryData.h>

#include <algorithm>
#include <cstring>

namespace modula
{
juce::String nombre(const int f, const Modulacion& m)
{
	if(f >= mod::Mac1 && f <= mod::Mac4) return m.nombres[size_t(f)];
	if(f >= mod::Lfo1 && f <= mod::Lfo4) return "LFO " + juce::String(f - mod::Lfo1 + 1);
	if(f == mod::Env1 || f == mod::Env2) return "ENV " + juce::String(f - mod::Env1 + 1);
	if(f == mod::Rnd1 || f == mod::Rnd2) return "RND " + juce::String(f - mod::Rnd1 + 1);
	return f == mod::Random ? "Random" : f == mod::Velocity ? "Velocity" : f == mod::Keyboard ? "Keyboard" : f == mod::Wheel ? "Mod wheel" : f == mod::Aftertouch ? "Aftertouch" : "";
}


const char* nombreForma(const int i)
{
	constexpr const char* N[Formas] = {"Sine", "Triangle", "Saw up", "Saw down", "Square", "Pluck", "Steps"};
	return i < 0 || i >= Formas ? "Custom" : N[i];
}

mod::Forma forma(const int i)
{
	const auto hacer = [](std::initializer_list<mod::Punto> p) {
		mod::Forma f;
		f.p = {};
		f.n = 0;
		f.redonda = false;
		for(const auto& q : p)
			f.p[size_t(f.n++)] = q;
		return f;
	};
	switch(i)
	{
	case 1: return hacer({{0, 0, 0}, {.5f, 1, 0}, {1, 0, 0}});
	case 2: return hacer({{0, 0, 0}, {1, 1, 0}});
	case 3: return hacer({{0, 1, 0}, {1, 0, 0}});
	case 4: return hacer({{0, 1, 0}, {.5f, 1, 0}, {.5f, 0, 0}, {1, 0, 0}});
	case 5: return hacer({{0, 0, 0}, {.04f, 1, -5}, {1, 0, 0}});
	case 6:
	{
		mod::Forma f = hacer({});
		constexpr float Y[] = {.2f, .7f, .45f, 1, .1f, .6f, .35f, .85f};
		for(int k = 0; k < 8; ++k)
		{
			f.p[size_t(f.n++)] = {float(k) / 8, Y[k], 0};
			f.p[size_t(f.n++)] = {float(k + 1) / 8, Y[k], 0};
		}
		return f;
	}
	default: return {};
	}
}

int cual(const mod::Forma& f)
{
	for(int i = 0; i < Formas; ++i)
		if(f == forma(i))
			return i;
	return -1;
}

std::optional<mod::Forma> leerForma(const void* datos, const size_t largo)
{
	if(largo < 4 || largo > 4096 || std::memcmp(datos, MarcaForma, 4) != 0)
		return {};
	juce::MemoryInputStream s(datos, largo, false);
	s.skipNextBytes(4);
	mod::Forma f;
	f.n = 0;	// si no se pudo leer, queda en 0
	if(!leer(f, s) || !f.n)
		return {};
	return f;
}

const std::vector<FormaFabrica>& formasFabrica()
{
	static const auto todas = [] {
		std::vector<FormaFabrica> r;
		for(int i = 0; i < BinaryData::namedResourceListSize; ++i)
			if(const auto archivo = juce::String::fromUTF8(BinaryData::originalFilenames[i]); archivo.endsWith(".gbshape"))
			{
				int largo = 0;
				const auto* datos = BinaryData::getNamedResource(BinaryData::namedResourceList[i], largo);
				if(const auto f = leerForma(datos, size_t(largo)))
					r.push_back({archivo.dropLastCharacters(8), *f});
			}
		std::sort(r.begin(), r.end(), [](const auto& a, const auto& b) { return a.nombre.compareNatural(b.nombre) < 0; });
		return r;
	}();
	return todas;
}

const char* nombreAzar(const int t) { constexpr const char* N[] = {"Smooth", "Steps", "Waves", "Chaos"}; return N[juce::jlimit(0, 3, t)]; }
const char* nombreModo(const int m) { constexpr const char* N[] = {"Free", "Trigger", "One shot"}; return N[juce::jlimit(0, 2, m)]; }

static juce::String tiempo(const float t) { return t < 1 ? juce::String(juce::roundToInt(t * 1000)) + " ms" : juce::String(t, 1) + " s"; }

// ---- Parámetros ------------------------------------------------------------

// Los códigos quedan en los proyectos guardados: no se cambian. Tampoco el orden.
void Parametros::crear(juce::AudioProcessor& p)
{
	using Texto = juce::String (*)(float, int);
	const Texto por = [](float v, int) { return juce::String(juce::roundToInt(v)) + " %"; };
	const Texto grados = [](float v, int) { return juce::String(juce::roundToInt(v * 3.6f)) + juce::String(juce::CharPointer_UTF8("\xc2\xb0")); };
	const Texto hz = [](float v, int) { const double h = mod::hercios(v); return (h >= 99.95 ? juce::String(juce::roundToInt(h)) : juce::String(h, h < 1 ? 2 : 1)) + " Hz"; };
	const Texto s = [](float v, int) { return tiempo(mod::segundos(v)); }, sEnv = [](float v, int) { return tiempo(mod::segundosEnv(v)); };
	juce::StringArray divisiones;
	for(int d = 0; d < fx::Divisiones; ++d)
		divisiones.add(fx::division(d));
	const auto id = [](const juce::String& t) { return juce::ParameterID(t, 1); };
	const auto perilla = [&](const juce::String& i, const juce::String& n, float ini, Texto t) {
		auto* q = new PerillaConNombre(id(i), n, {0, 100}, ini, juce::AudioParameterFloatAttributes().withStringFromValueFunction(t));
		p.addParameter(q);
		return q;
	};
	const auto lista = [&](const juce::String& i, const juce::String& n, const juce::StringArray& l, int ini) {
		auto* q = new juce::AudioParameterChoice(id(i), n, l, ini);
		p.addParameter(q);
		return q;
	};
	const auto boton = [&](const juce::String& i, const juce::String& n) {
		auto* q = new juce::AudioParameterBool(id(i), n, false);
		p.addParameter(q);
		return q;
	};
	for(int i = 0; i < mod::Macros; ++i)
		mac[size_t(i)] = perilla("mac" + juce::String(i + 1), "Macro " + juce::String(i + 1), 0, por);
	const mod::AjusteLfo l;
	for(int i = 0; i < mod::Lfos; ++i)
	{
		const juce::String k = "lfo" + juce::String(i + 1), n = "Mod LFO " + juce::String(i + 1) + " ";
		auto& q = lfo[size_t(i)];
		q.rate = perilla(k + "_rate", n + "Rate", l.rate, hz);
		q.fase = perilla(k + "_fase", n + "Phase", l.fase, grados);
		q.dem = perilla(k + "_dem", n + "Delay", l.delay, s);
		q.ent = perilla(k + "_ent", n + "Fade In", l.fadeIn, s);
		q.sua = perilla(k + "_sua", n + "Smooth", l.smooth, por);
		q.sync = boton(k + "_sync", n + "Tempo Sync");
		q.div = lista(k + "_div", n + "Division", divisiones, l.div);
		q.modo = lista(k + "_modo", n + "Mode", {"Free", "Trigger", "One shot"}, l.modo);
	}
	const mod::AjusteEnv e;
	for(int i = 0; i < mod::Envs; ++i)
	{
		const juce::String k = "env" + juce::String(i + 1), n = "Mod Env " + juce::String(i + 1) + " ";
		env[size_t(i)].p = {perilla(k + "_dem", n + "Delay", e.delay, sEnv), perilla(k + "_a", n + "Attack", e.a, sEnv), perilla(k + "_d", n + "Decay", e.d, sEnv),
			perilla(k + "_s", n + "Sustain", e.s, por), perilla(k + "_r", n + "Release", e.r, sEnv)};
	}
	const mod::AjusteRnd r;
	for(int i = 0; i < mod::Rnds; ++i)
	{
		const juce::String k = "rnd" + juce::String(i + 1), n = "Mod Random " + juce::String(i + 1) + " ";
		auto& q = rnd[size_t(i)];
		q.rate = perilla(k + "_rate", n + "Rate", r.rate, hz);
		q.sua = perilla(k + "_sua", n + "Smooth", r.smooth, por);
		q.sync = boton(k + "_sync", n + "Tempo Sync");
		q.div = lista(k + "_div", n + "Division", divisiones, r.div);
		q.tipo = lista(k + "_tipo", n + "Type", {"Smooth", "Steps", "Waves", "Chaos"}, i);
	}
}

void Parametros::crearMas(juce::AudioProcessor& p)
{
	for(int i = 0; i < mod::Rnds; ++i)
	{
		const auto perilla = [&](const char* id, const char* n) {
			auto* q = new juce::AudioParameterFloat(juce::ParameterID("rnd" + juce::String(i + 1) + id, 1), "Mod Random " + juce::String(i + 1) + n, {0, 100}, 0,
				juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return tiempo(mod::segundos(v)); }));
			p.addParameter(q);
			return q;
		};
		rnd[size_t(i)].dem = perilla("_dem", " Delay");
		rnd[size_t(i)].ent = perilla("_ent", " Fade In");
	}
	for(int i = 0; i < mod::Lfos; ++i)	// en 100, un proyecto de antes suena igual
		p.addParameter(lfo[size_t(i)].cant = new juce::AudioParameterFloat(juce::ParameterID("lfo" + juce::String(i + 1) + "_cant", 1), "Mod LFO " + juce::String(i + 1) + " Amount", {0, 100}, mod::AjusteLfo().cantidad,
			juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(juce::roundToInt(v)) + " %"; })));
}

void Parametros::leer(mod::Mapa& m) const
{
	for(size_t i = 0; i < mac.size(); ++i)
		m.mac[i] = mac[i]->get() / 100;
	for(size_t i = 0; i < lfo.size(); ++i)
	{
		const auto& q = lfo[i];
		m.lfo[i] = {q.rate->get(), q.fase->get(), q.dem->get(), q.ent->get(), q.sua->get(), q.sync->get(), q.div->getIndex(), q.modo->getIndex(), q.cant->get()};
	}
	for(size_t i = 0; i < env.size(); ++i)
	{
		const auto& p = env[i].p;
		m.env[i] = {p[0]->get(), p[1]->get(), p[2]->get(), p[3]->get(), p[4]->get()};
	}
	for(size_t i = 0; i < rnd.size(); ++i)
		m.rnd[i] = {rnd[i].rate->get(), rnd[i].sua->get(), rnd[i].sync->get(), rnd[i].div->getIndex(), rnd[i].tipo->getIndex(), rnd[i].dem->get(), rnd[i].ent->get()};
}
}

// ---- Guardar y abrir -------------------------------------------------------

void modula::escribir(const mod::Forma& f, juce::OutputStream& s)
{
	s.writeByte(char(f.redonda));
	s.writeInt(f.n);
	for(int i = 0; i < f.n; ++i)
	{
		const auto& p = f.p[size_t(i)];
		for(const float v : {p.x, p.y, p.curva})
			s.writeFloat(v);
	}
}

bool modula::leer(mod::Forma& f, juce::InputStream& s)
{
	if(s.getNumBytesRemaining() < 5)
		return false;
	const bool redonda = s.readByte() != 0;
	const int n = s.readInt();
	if(n < 0 || n > 100000 || s.getNumBytesRemaining() < juce::int64(n) * 12)
		return false;
	mod::Forma g;
	g.p = {};
	g.n = n;
	g.redonda = redonda;
	bool sana = n >= 2 && n <= mod::Puntos;
	float x = 0;
	for(int i = 0; i < n; ++i)
	{
		const float a = s.readFloat(), y = s.readFloat(), c = s.readFloat();
		sana = sana && std::isfinite(a) && std::isfinite(y) && std::isfinite(c) && a >= x && a <= 1 && y >= 0 && y <= 1 && std::abs(c) <= 20;
		if(sana)
			g.p[size_t(i)] = {x = a, y, c};
	}
	if(sana && g.p[0].x == 0 && g.p[size_t(n - 1)].x == 1)
		f = g;
	return true;
}

static juce::String conSigno(const juce::String& s, const float v) { return (v > 0 ? "+" : v < 0 ? juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) : juce::String()) + s; }

juce::String modula::semitonos(const float v)
{
	const float n = std::abs(v);
	return conSigno(std::abs(n - std::round(n)) < .05f ? juce::String(juce::roundToInt(n)) : juce::String(n, 1), v) + " st";
}

float Fila::redondeada(const float v) const
{
	const float pasos = !enSemitonos() ? 100.f : bipolar ? float(mod::Semitonos) : 2.f * mod::Semitonos;	// bipolar: enteros para cada lado
	return std::round(v * pasos) / pasos;
}

juce::String Fila::texto() const
{
	if(!enSemitonos())
		return conSigno(juce::String(std::abs(juce::roundToInt(cantidad * 100))), float(juce::roundToInt(cantidad * 100))) + " %";
	const float todo = cantidad * 2 * mod::Semitonos;
	return bipolar ? juce::String(juce::CharPointer_UTF8("\xc2\xb1")) + modula::semitonos(todo / 2).trimCharactersAtStart("+") : modula::semitonos(todo);
}

void Modulacion::escribir(juce::OutputStream& s) const
{
	s.writeInt(int(filas.size()));
	for(const auto& f : filas)
	{
		s.writeInt(f.fuente);
		s.writeString(f.destino);
		s.writeFloat(f.cantidad);
		s.writeByte(char((f.bipolar ? 1 : 0) | (f.muda ? 2 : 0)));
	}
	for(const auto& n : nombres)
		s.writeString(n);
	for(const auto& f : formas)
		modula::escribir(f, s);
	for(const auto& d : dobleces)
		for(const float v : {d.a, d.d, d.r})
			s.writeFloat(v);
}

std::optional<Modulacion> Modulacion::leer(juce::InputStream& s)
{
	Modulacion m;
	const int cuantas = s.readInt();
	if(cuantas < 0 || cuantas > 100000)
		return {};
	for(int i = 0; i < cuantas; ++i)
	{
		Fila f;
		f.fuente = s.readInt();
		f.destino = s.readString();
		if(s.getNumBytesRemaining() < 5)
			return {};
		f.cantidad = s.readFloat();
		const int b = s.readByte();
		f.bipolar = b & 1;
		f.muda = b & 2;
		if(f.fuente >= -1 && f.fuente < mod::Fuentes && std::isfinite(f.cantidad) && std::abs(f.cantidad) <= 1 && m.filas.size() < size_t(mod::Conexiones))
			m.filas.push_back(std::move(f));
	}
	for(auto& n : m.nombres)
	{
		if(s.isExhausted())
			return {};
		if(const auto t = s.readString().trim().substring(0, modula::LargoNombre); t.isNotEmpty())
			n = t;
	}
	for(auto& f : m.formas)
		if(!modula::leer(f, s))
			return {};
	if(s.getNumBytesRemaining() < juce::int64(m.dobleces.size()) * 12)
		return {};
	for(auto& d : m.dobleces)
		for(float* const v : {&d.a, &d.d, &d.r})
			if(const float x = s.readFloat(); std::isfinite(x) && std::abs(x) <= mod::DoblezMaximo)
				*v = x;
	return m;
}
