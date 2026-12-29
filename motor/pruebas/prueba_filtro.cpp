// El Filter con uno por nota: igual que el de siempre con una sola nota, y cada una por su cuenta en un acorde
#include "motor.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>
#include <xmmintrin.h>

using namespace mod;
static int fallas = 0;
static void ver(bool bien, const char* que, double valor = 0)
{
	std::printf("%s %s (%g)\n", bien ? "OK   " : "FALLA", que, valor);
	fallas += !bien;
}
constexpr int SR = 48000, B = 64;
struct Audio { std::vector<float> l, r; };
struct Toque { double t; int nota, fuerza; int lado = -1; };	// fuerza 0: la suelta

static Voz rica()	// con armónicos de sobra, y que suelta rápido
{
	Voz v;
	for(int o = 1; o <= 6; ++o)
	{
		const int b = (6 - o) * 21;
		v.p[size_t(b + 3)] = 80;
		v.p[size_t(b + 16)] = o == 1 ? 99 : o == 2 ? 88 : 0;
	}
	return v;
}
static Conexion con(Fuente s, int lugar, int k, float q, bool bi = false) { return {s, {Destino::Efecto, 0, int16_t(lugar * fx::Perillas + k)}, q, bi, false}; }
static Mapa mapa(std::initializer_list<Conexion> l)
{
	Mapa m;
	for(const auto& c : l) m.c[size_t(m.n++)] = c;
	m.env[0] = {0, 25, 40, 20, 35};
	return m;
}
static fx::Ajuste filtro(int tipo, float corte = 45, float res = 40, int de = fx::Ambos)
{
	fx::Ajuste a;
	a.tipo = fx::Filter;
	a.de = de;
	a.p = {corte, res, fx::valorOpcion(tipo, fx::surge::Filtros), 100, 80};
	return a;
}
static fx::Ajuste plano(int de = fx::Ambos)	// un EQ que no toca nada: con esto adelante, el Filter es uno solo para todas
{
	fx::Ajuste a;
	a.tipo = fx::Eq;
	a.de = de;
	a.p = {50, 50, 50, 50, 50, fx::QUno};
	return a;
}
static void armar(Motor& m, bool a = true, bool b = false)
{
	m.ponerVoz(0, rica());
	m.ponerVoz(1, rica());
	AjusteLado x;
	x.on = a; m.ajustar(0, x);
	x.on = b; m.ajustar(1, x);
}
static Audio tocar(Motor& m, double seg, const std::vector<Toque>& t, const std::function<void(double)>& hacer = {})
{
	Audio s;
	const int n = int(seg * SR) / B * B;
	s.l.resize(size_t(n)); s.r.resize(size_t(n));
	size_t q = 0;
	for(int i = 0; i < n; i += B)
	{
		if(hacer) hacer(double(i) / SR);
		std::vector<Evento> e;
		for(; q < t.size() && t[q].t * SR <= i; ++q)
			e.push_back({0, {uint8_t(t[q].fuerza ? 0x90 : 0x80), uint8_t(t[q].nota), uint8_t(t[q].fuerza)}});
		m.procesar(&s.l[size_t(i)], &s.r[size_t(i)], B, e.data(), int(e.size()));
	}
	return s;
}
static double nivel(const std::vector<float>& a, double de = 0, double hasta = 1e9)
{
	double s = 0; int n = 0;
	for(size_t i = size_t(de * SR); i < a.size() && double(i) < hasta * SR; ++i, ++n) s += double(a[i]) * a[i];
	return 10 * std::log10(s / std::max(n, 1) + 1e-20);
}
static double dif(const Audio& a, const Audio& b)	// lo que las separa, en dB por debajo de la primera
{
	std::vector<float> d(a.l.size());
	for(size_t i = 0; i < d.size(); ++i) d[i] = a.l[i] - b.l[i];
	return nivel(d) - nivel(a.l);
}
static Audio mas(const Audio& a, const Audio& b)
{
	Audio s = a;
	for(size_t i = 0; i < s.l.size(); ++i) { s.l[i] += b.l[i]; s.r[i] += b.r[i]; }
	return s;
}
static double golpe(const std::vector<float>& a, double de, double hasta)	// el quiebre más fuerte
{
	double p = 0;
	for(size_t i = size_t(de * SR) + 2; i < size_t(hasta * SR); ++i) p = std::max(p, std::abs(double(a[i]) - 2 * a[i - 1] + a[i - 2]));
	return p;
}

int main()
{
	_mm_setcsr(_mm_getcsr() | 0x8040);	// como corre en el plugin (ScopedNoDenormals): los números diminutos valen cero
	const std::vector<Toque> una{{.05, 45, 100}, {.6, 45, 0}}, acorde{{.05, 45, 120}, {.05, 52, 25}, {.3, 57, 90}, {.6, 45, 0}, {.6, 52, 0}, {.6, 57, 0}};
	{
		std::printf("Una sola nota: igual que con un filtro para todas\n");
		for(int t = 0; t < fx::surge::Filtros; ++t)
		{
			Motor a, b;
			armar(a); armar(b);
			a.efecto(0, plano()); a.efecto(1, filtro(t)); a.modulacion(mapa({con(Env1, 1, 0, .4f), con(Env1, 1, 1, .3f)}));
			b.efecto(1, filtro(t)); b.modulacion(mapa({con(Env1, 1, 0, .4f), con(Env1, 1, 1, .3f)}));
			const auto x = tocar(a, 1, una), y = tocar(b, 1, una);
			const double d = dif(x, y);
			ver(!a.filtraNotas(1) && b.filtraNotas(1) && nivel(x.l) > -60 && d < -80, fx::surge::NombreFiltro[t], d);
		}
	}
	{
		std::printf("Un acorde: cada nota con su filtro\n");
		const auto solo = [&](Fuente s, const std::vector<Toque>& t, bool todas) {
			Motor m;
			armar(m);
			if(todas) m.efecto(0, plano());
			m.efecto(1, filtro(0, 25, 20)); m.modulacion(mapa({con(s, 1, 0, .5f)}));
			return tocar(m, 1, t);
		};
		for(const auto s : {Env1, Velocity, Keyboard})
		{
			const auto junto = solo(s, acorde, false), uno = solo(s, acorde, true);
			const auto suma = mas(mas(solo(s, {acorde[0], acorde[3]}, false), solo(s, {acorde[1], acorde[4]}, false)), solo(s, {acorde[2], acorde[5]}, false));
			const double d = dif(suma, junto), antes = dif(suma, uno);
			ver(d < -30, "el acorde es la suma de sus notas por separado", d);
			ver(antes > -20, "y con uno para todas no lo era", antes);
		}
	}
	{
		std::printf("Cuando se activa\n");
		const auto activa = [](const Mapa& mp, const std::vector<fx::Ajuste>& f) {
			Motor m;
			armar(m, true, true);
			for(size_t i = 0; i < f.size(); ++i) m.efecto(int(i), f[i]);
			m.modulacion(mp);
			tocar(m, .05, {{0, 60, 100}});
			for(int i = 0; i < fx::Lugares; ++i) if(m.filtraNotas(i)) return i;
			return -1;
		};
		bool bien = true;
		for(const auto s : {Env1, Env2, Random, Velocity, Keyboard}) bien &= activa(mapa({con(s, 0, 0, .3f)}), {filtro(0)}) == 0;
		for(const auto s : {Mac1, Wheel, Rnd1, Lfo1}) bien &= activa(mapa({con(s, 0, 0, .3f)}), {filtro(0)}) == -1;
		ver(bien, "con envolventes, Random, Velocity y Keyboard si; con macros, rueda, RND y LFO en Free no");
		auto l = mapa({con(Lfo1, 0, 0, .3f)});
		l.lfo[0].modo = Trigger; const bool trig = activa(l, {filtro(0)}) == 0;
		l.lfo[0].modo = Free; l.lfo[0].fadeIn = 30; const bool entra = activa(l, {filtro(0)}) == 0;
		ver(trig && entra, "con un LFO en Trigger, o en Free con Fade In, tambien");
		const auto e1 = mapa({con(Env1, 1, 0, .3f)});
		auto apagado = plano(); apagado.on = false;
		auto muda = e1; muda.c[0].muda = true;
		ver(activa(e1, {plano(), filtro(0)}) == -1 && activa(e1, {apagado, filtro(0)}) == 1 && activa(e1, {plano(fx::SoloB), filtro(0)}) == 1 && activa(muda, {{}, filtro(0)}) == -1 && activa(mapa({con(Env1, 0, 0, .3f)}), {plano(), filtro(0)}) == -1,
			"solo si es el primero de ese lado; uno apagado adelante no cuenta");
	}
	{
		std::printf("A por nota y B todas juntas, a la vez\n");
		const auto lado = [&](bool a, bool b) {
			Motor m;
			armar(m, a, b);
			m.efecto(0, plano(fx::SoloB)); m.efecto(1, filtro(0)); m.modulacion(mapa({con(Velocity, 1, 0, .4f)}));
			return tocar(m, 1, acorde);
		};
		const double d = dif(mas(lado(true, false), lado(false, true)), lado(true, true));
		ver(d < -30, "suenan como cada uno por su lado", d);
	}
	{
		std::printf("Cambios mientras suena\n");
		const std::vector<Toque> larga{{.05, 40, 110}, {.05, 47, 60}};
		const auto mp = mapa({con(Velocity, 1, 0, .3f)});
		const auto mide = [&](const Mapa& mp, const std::function<void(Motor&)>& f, bool entero = false) {
			Motor m;
			armar(m);
			m.efecto(1, filtro(0, 30, 10)); m.modulacion(mp);
			bool ya = false;
			const auto a = tocar(m, 1, larga, [&](double t) { if(t >= .5 && !ya) { ya = true; f(m); } });
			return golpe(a.l, .49, .6) / (entero ? 1. : std::max(golpe(a.l, .3, .48), golpe(a.l, .8, .99)));
		};
		const auto con2 = [&](const std::function<void(Motor&)>& f) { return mide(mp, f); };
		double g = con2([&](Motor& m) { m.modulacion(mapa({})); });
		ver(g < 1.6, "sacar la modulacion no hace clic", g);
		g = con2([&](Motor& m) { m.efecto(0, plano()); });
		ver(g < 1.6, "ponerle un efecto adelante no hace clic", g);
		g = con2([&](Motor& m) { auto f = filtro(0, 30, 10); f.on = false; m.efecto(1, f); });
		ver(g < 1.6, "apagarlo no hace clic", g);
		auto todas = mapa({con(Mac1, 1, 0, .3f)}); todas.mac[0] = .8f;
		const auto tipo = [&](Motor& m) { m.efecto(1, filtro(1, 30, 10)); };
		g = mide(mp, tipo, true) / mide(todas, tipo, true);
		ver(g < 1.2, "cambiar Type hace lo mismo que con uno para todas", g);
		g = con2([&](Motor& m) { m.efecto(1, filtro(0, 60, 10)); });
		ver(g < 1.6, "mover Cutoff no hace clic", g);
		g = con2([&](Motor& m) { AjusteLado a; a.vol = 0; m.ajustar(0, a); });
		ver(g < 1.6, "bajar el volumen no hace clic", g);
	}
	{
		std::printf("Paneo\n");
		Motor m;
		armar(m);
		AjusteLado a; a.pan = -1; m.ajustar(0, a);
		m.efecto(1, filtro(0)); m.modulacion(mapa({con(Velocity, 1, 0, .3f)}));
		const auto x = tocar(m, .5, una);
		ver(nivel(x.l) > -40 && nivel(x.r) < -150, "todo a la izquierda no deja nada a la derecha", nivel(x.r));
	}
	{
		std::printf("Resonance al maximo, 16 notas\n");
		std::vector<Toque> t;
		for(int i = 0; i < 16; ++i) t.push_back({.05 + i * .01, 36 + i * 3, 127});
		for(int i = 0; i < 16; ++i) t.push_back({.6, 36 + i * 3, 0});
		double pico = 0, queda = -200;
		for(int k = 0; k < fx::surge::Filtros; ++k)
		{
			Motor m;
			armar(m);
			m.efecto(0, filtro(k, 40, 100)); m.modulacion(mapa({con(Env1, 0, 0, .5f), con(Random, 0, 0, .3f, true)}));
			const auto x = tocar(m, 2.4, t);
			for(float v : x.l) pico = std::isfinite(v) ? std::max(pico, double(std::abs(v))) : 1e9;
			queda = std::max(queda, nivel(x.l, 2.2));
		}
		ver(pico < 40, "ninguno se dispara", pico);
		ver(queda < -90, "y despues de soltar, silencio", queda);
	}
	{
		std::printf("Consumo, A y B con 16 notas cada uno\n");
		std::vector<Toque> t;
		for(int i = 0; i < 16; ++i) t.push_back({0, 36 + i * 3, 100});
		const auto cuesta = [&](int k, Fuente s) {
			double mejor = 1e9;
			for(int v = 0; v < 3; ++v)
			{
				Motor m;
				armar(m, true, true);
				if(k >= 0) m.efecto(0, filtro(k));
				m.modulacion(mapa({con(s, 0, 0, .3f)}));
				const auto a = std::chrono::steady_clock::now();
				tocar(m, 1, t);
				mejor = std::min(mejor, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count() * 100);
			}
			return mejor;
		};
		const double nada = cuesta(-1, Velocity);
		std::printf("       sin filtro, %.1f %% de un nucleo\n", nada);
		double peor = 0;
		for(const int k : {0, 1, 2, 3, 4, 5, 6, 11})
		{
			const double uno = cuesta(k, Mac1) - nada, notas = cuesta(k, Env1) - nada;
			std::printf("       %-20s uno para todas %.1f %%, uno por nota %.1f %%\n", fx::surge::NombreFiltro[k], uno, notas);
			peor = std::max(peor, notas);
		}
		ver(peor < 15 * nada, "el mas caro, contra lo que cuestan las notas mismas", peor / nada);	// así no depende de qué más esté usando la PC
	}
	std::printf(fallas ? "\n%d FALLAS\n" : "\nTodo bien\n", fallas);
	return fallas != 0;
}
