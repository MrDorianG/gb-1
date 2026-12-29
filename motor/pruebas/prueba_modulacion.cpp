// Las fuentes de modulación y lo que mueven
#include "motor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

using namespace mod;
static int fallas = 0;
static void ver(bool bien, const char* que, double valor = 0)
{
	std::printf("%s %s (%g)\n", bien ? "OK   " : "FALLA", que, valor);
	fallas += !bien;
}
constexpr int SR = 48000, B = 64;
constexpr double Dt = double(B) / SR;
constexpr float Inf = INFINITY;
using Audio = std::vector<float>;

static Conexion con(Fuente s, Destino d, float q, bool bi = false) { return {s, d, q, bi, false}; }
static Destino voz(int lado, int byte) { return {Destino::DeVoz, int8_t(lado), int16_t(byte)}; }
constexpr float R = .78825717f;	// perilla de Rate: 50 * R es 1 Hz y 100 * R, 20
constexpr float E = .92831777f;	// perillas de las envolventes: 50 * E es medio segundo
static Destino mezcla(int lado, int k) { return {Destino::Mezcla, int8_t(lado), int16_t(k)}; }
static Destino efecto(int lugar, int k) { return {Destino::Efecto, 0, int16_t(lugar * fx::Perillas + k)}; }
static Destino perilla(int k) { return {Destino::Perilla, 0, int16_t(k)}; }
static void sumar(Mapa& m, Conexion c) { m.c[size_t(m.n++)] = c; }
constexpr int op(int n, int byte) { return (6 - n) * 21 + byte; }

static Forma recta(std::initializer_list<Punto> p)
{
	Forma f; f.n = 0; f.redonda = false;
	for(auto q : p) f.p[size_t(f.n++)] = q;
	return f;
}

// ---- El pincel

static void pincel()
{
	std::printf("Pincel\n");
	const auto afuera = [](const Forma& a, const Forma& b, int i, int n) {	// lo más que se corrió lo que no se pintó
		double p = 0;
		for(int k = 0; k < 2000; ++k)
			if(const float x = (float(k) + .5f) / 2000; x < float(i) / float(n) - .0006f || x > float(i + 1) / float(n) + .0006f)
				p = std::max(p, std::abs(double(curva(a, x)) - curva(b, x)));
		return p;
	};
	const auto sana = [](const Forma& f) {
		bool r = f.n >= 2 && f.n <= Puntos && f.p[0].x == 0 && f.p[size_t(f.n - 1)].x == 1;
		for(int k = 0; k < Puntos; ++k)
			r &= k < f.n ? (!k || f.p[size_t(k)].x >= f.p[size_t(k - 1)].x) && f.p[size_t(k)].y >= 0 && f.p[size_t(k)].y <= 1 && std::abs(f.p[size_t(k)].curva) <= 20 : f.p[size_t(k)] == Punto{};
		return r;
	};
	const auto pluck = recta({{0, 0, 0}, {.04f, 1, -5}, {1, 0, 0}});
	for(const int n : {8, 12, 16, 32})
	{
		double peor = 0, figura = 0;
		bool bien = true;
		for(int i = 0; i < n; ++i)
			for(int g = 0; g < Figuras; ++g)
			{
				auto f = pluck;
				bien &= pintar(f, i, n, .8f, Figura(g)) && sana(f);
				peor = std::max(peor, afuera(pluck, f, i, n));
				const float debe[] = {.8f, .2f, .6f, .4f};	// a un cuarto de la casilla
				figura = std::max(figura, std::abs(double(curva(f, (float(i) + .25f) / float(n))) - debe[g]));
			}
		ver(bien && peor < 1e-4 && figura < 1e-4, "cada casilla recibe su figura y el resto queda igual", peor);
	}
	{
		Forma f;	// el seno: Round se apaga, y lo de afuera casi no se mueve
		const Forma seno = f;
		const bool bien = pintar(f, 3, 16, 1, Sube) && sana(f);
		const double p = afuera(seno, f, 3, 16);
		ver(bien && !f.redonda && p < .01 && std::abs(curva(f, 3.5f / 16) - .5f) < 1e-4f, "sobre el seno la figura sale recta y el resto se conserva", p);
	}
	{
		auto f = recta({{0, 0, 0}, {1, 1, 0}});
		for(int i = 0; i < 16; ++i) pintar(f, i, 16, i % 2 ? .25f : 1, Escalon);
		const int pasos = f.n;
		f.redonda = true;
		pintar(f, 5, 16, .5f, Sube);
		const bool sigue = f.redonda;
		const auto antes = f;
		for(int v = 0; v < 200; ++v) pintar(f, 5, 16, .5f, Sube);
		ver(pasos == 32 && sigue && f == antes, "16 escalones son 32 puntos; Round queda, y repasar no junta puntos", pasos);
		for(int i = 0; i < 16; ++i) pintar(f, i, 16, .5f, Escalon);
		ver(f.n == 2, "todo a la misma altura es una linea", f.n);
	}
	{
		auto f = pluck;
		uint32_t a = 7;
		const auto dado = [&](uint32_t n) { a = a * 1664525 + 1013904223; return (a >> 8) % n; };
		bool bien = true; int mayor = 0;
		constexpr int N[] = {8, 12, 16, 32};
		for(int v = 0; v < 20000; ++v)
		{
			const int n = N[dado(4)];
			const auto antes = f;
			if(!pintar(f, int(dado(uint32_t(n))), n, float(dado(101)) / 100, Figura(dado(Figuras)))) bien &= f == antes;
			if(dado(50) == 0) f.redonda = !f.redonda;
			bien &= sana(f); mayor = std::max(mayor, f.n);
		}
		for(int i = 0; i < 32; ++i) bien &= pintar(f, i, 32, 1, Triangulo);
		ver(bien && f.n == 65, "20.000 pinceladas al azar: siempre sana, y 32 triangulos entran", mayor);
		ver(!pintar(f, 32, 32, 1, Sube) && !pintar(f, -1, 32, 1, Sube), "fuera de la grilla no pinta");
	}
}

// ---- Fuentes solas

struct Banco1	// una fuente suelta, sin el DX7
{
	Comun c;
	Nota q;
	Reloj r;
	explicit Banco1(const Mapa& m) { c.preparar(SR); c.poner(m); c.avanzar(r); }
	void tocar(int tecla = 60, int fuerza = 100) { q.empezar(tecla, fuerza, c.dado()); q.avanzar(c, 0); }
	void paso() { c.avanzar(r); q.avanzar(c, c.paso()); }
	float correr(double s, Fuente f) { for(int i = 0; i < std::lround(s / Dt); ++i) paso(); return q.fuente(f); }
};

static void fuentes()
{
	std::printf("Fuentes\n");
	const auto sierra = recta({{0, 0, 0}, {1, 1, 0}}), cuadrada = recta({{0, 1, 0}, {.5f, 1, 0}, {.5f, 0, 0}, {1, 0, 0}});
	Forma seno; Forma triangulo = seno; triangulo.redonda = false;
	const float x[] = {0, .25f, .5f, .75f}, debe[4][4] = {{0, .5f, 1, .5f}, {0, .5f, 1, .5f}, {0, .25f, .5f, .75f}, {1, 1, 0, 0}};
	const Forma* f[] = {&seno, &triangulo, &sierra, &cuadrada};
	double peor = 0;
	for(int i = 0; i < 4; ++i) for(int k = 0; k < 4; ++k) peor = std::max(peor, std::abs(double(curva(*f[i], x[k])) - debe[i][k]));
	ver(peor < 1e-5, "las formas dan lo que tienen que dar en 0, 1/4, 1/2 y 3/4", peor);
	ver(std::abs(curva(seno, .125f) - .146f) < .001f && curva(recta({{0, 0, -5}, {1, 0, 0}}), .5f) == 0 && curva(recta({{0, 0, 5}, {1, 1, 0}}), .5f) < .1f, "Round y la curva de un tramo", curva(seno, .125f));

	Mapa m;
	sumar(m, con(Lfo1, voz(0, op(1, 16)), 1));
	m.formas[0] = sierra; m.lfo[0].modo = OneShot;
	m.lfo[0].rate = 50 * R;	// 1 Hz
	{
		Banco1 b(m); b.tocar();
		const float medio = b.correr(.5, Lfo1), fin = b.correr(.6, Lfo1), despues = b.correr(3, Lfo1);
		ver(std::abs(medio - .5f) < .01f && fin == 1 && despues == 1, "One shot corre una vez y se queda en el final", medio);
		m.lfo[0].modo = Trigger;
		Banco1 t(m); t.correr(.3, Lfo1); t.tocar();
		const float cero = t.q.fuente(Lfo1), cuarto = t.correr(.25, Lfo1);
		ver(cero == 0 && std::abs(cuarto - .25f) < .01f && std::abs(t.correr(1, Lfo1) - .25f) < .01f, "Trigger arranca con la nota y da vueltas", cuarto);
	}
	{
		m.lfo[0].modo = Free; m.formas[0] = recta({{0, 1, 0}, {1, 1, 0}});
		m.lfo[0].delay = 50; m.lfo[0].fadeIn = 50;	// medio segundo cada uno
		Banco1 b(m); b.tocar();
		const auto& c = m.c[0];
		b.correr(.45, Lfo1); const float antes = b.q.valor(c);
		b.correr(.302, Lfo1); const float medio = b.q.valor(c);
		b.correr(.35, Lfo1); const float fin = b.q.valor(c);
		b.tocar();
		ver(antes == 0 && std::abs(medio - .5f) < .02f && fin == 1 && b.q.valor(c) == 0, "Delay y Fade in empiezan con cada nota", medio);
	}
	{	// Amount
		Mapa e; sumar(e, con(Lfo1, voz(0, op(1, 16)), -.8f)); sumar(e, con(Lfo1, voz(0, op(2, 16)), .6f, true)); e.formas[0] = recta({{0, 1, 0}, {1, 1, 0}});
		const auto da = [&](const Mapa& x, int fuerza = 100) { Banco1 b(x); b.tocar(60, fuerza); b.correr(.1, Lfo1); return std::pair{b.q.valor(e.c[0]), b.q.valor(e.c[1])}; };
		const auto todo = da(e);
		e.lfo[0].cantidad = 50; const auto medio = da(e);
		e.lfo[0].cantidad = 0; const auto nada = da(e);
		ver(AjusteLfo{}.cantidad == 100 && todo == std::pair{-.8f, .3f} && medio == std::pair{-.4f, .15f} && nada.first == 0 && nada.second == 0, "Amount del LFO: 100 deja todo igual, 50 la mitad y 0 nada", medio.first);
		sumar(e, con(Mac2, perilla(perillaLfo(0, CantidadLfo)), 1)); e.mac[1] = .25f;
		const auto cuarto = da(e);
		Banco1 b(e); b.tocar();
		ver(std::abs(cuarto.first + .2f) < 1e-5f && std::abs(b.q.valor(e.c[0]) + .2f) < 1e-5f && !b.c.porNota(Lfo1), "un macro la mueve, desde el primer momento de la nota", cuarto.first);
		e.c[size_t(e.n - 1)].s = Wheel;
		Banco1 r(e); r.tocar(); r.correr(.1, Lfo1); const float quieta = r.q.valor(e.c[0]);
		r.c.rueda(127); float salto = 0, va = quieta;
		for(int i = 0; i < 200; ++i) { r.paso(); salto = std::max(salto, std::abs(r.q.valor(e.c[0]) - va)); va = r.q.valor(e.c[0]); }
		ver(quieta == 0 && std::abs(va + .8f) < .001f && salto < .15f, "la rueda tambien, sin escalones", salto);
		e.c[size_t(e.n - 1)].s = Velocity;
		Banco1 n(e);
		ver(std::abs(da(e, 127).first + .8f) < 1e-4f && std::abs(da(e, 32).first + .8f * 32 / 127) < 1e-4f && n.c.porNota(Lfo1), "con Velocity, cada nota tiene la suya");
		Mapa x; sumar(x, con(Lfo1, perilla(perillaLfo(1, CantidadLfo)), .5f)); sumar(x, con(Lfo2, perilla(perillaLfo(0, CantidadLfo)), -.5f)); sumar(x, con(Lfo1, perilla(perillaMac(0)), .5f)); sumar(x, con(Mac1, perilla(perillaLfo(0, CantidadLfo)), .5f));
		Banco1 z(x); z.tocar(); const float v = z.correr(1, Lfo1);
		ver(!z.c.porNota(Lfo1) && !z.c.porNota(Mac1) && std::isfinite(v), "dos LFO y un macro en circulo no la cuelgan");
		Mapa s; sumar(s, con(Lfo1, voz(0, op(1, 16)), 1)); s.formas[0] = recta({{0, 1, 0}, {1, 1, 0}});
		Banco1 g(s); g.tocar(); g.correr(.1, Lfo1); s.lfo[0].cantidad = 0; g.c.poner(s); g.paso(); const float uno = g.q.valor(s.c[0]); g.correr(.2, Lfo1);
		ver(uno > .8f && uno < 1 && g.q.valor(s.c[0]) < .001f, "moverla de golpe llega de a poco", uno);
	}
	{
		Mapa e; sumar(e, con(Env1, voz(0, op(1, 16)), 1));
		constexpr float medio = 50 * E;	// 0,502 s cada tramo
		ver(segundosEnv(100) == 5.002f && segundosEnv(0) == 0 && std::abs(segundosEnv(medio) - segundos(50)) < 1e-5f && segundos(100) == 4.002f, "las envolventes llegan a 5 s", segundosEnv(100));
		e.env[0] = {0, medio, medio, 40, medio};
		Banco1 b(e); b.tocar();
		int n = 0; float pico = 0, antes = -1;
		for(; b.q.fuente(Env1) > antes; ++n) { antes = b.q.fuente(Env1); pico = std::max(pico, antes); b.paso(); }
		const double sube = (n - 1) * Dt;
		int baja = n; while(b.q.fuente(Env1) > .4f && n < 100000) { b.paso(); ++n; }
		const double cae = n * Dt;
		(void)baja;
		const float sosten = b.correr(1, Env1);
		b.q.soltar(); int s = 0; while(b.q.fuente(Env1) > 0 && s < 100000) { b.paso(); ++s; }
		ver(std::abs(sube - .502) < 2 * Dt && pico > .995f && std::abs(cae - 1.004) < 3 * Dt && std::abs(sosten - .4f) < 1e-6f && std::abs(s * Dt - .502) < 2 * Dt, "envolvente: ataque, caida, sosten y suelta en sus tiempos", cae);
		Banco1 a(e); a.tocar();
		const float iba = a.correr(.25, Env1);
		a.q.soltar(); a.paso(); const float sigue = a.q.fuente(Env1);
		bool para = true; float v = sigue; for(int i = 0; i < 500; ++i) { a.paso(); para &= a.q.fuente(Env1) <= v; v = a.q.fuente(Env1); }
		ver(std::abs(iba - .5f) < .01f && sigue < iba && sigue > iba - .02f && para && v == 0, "soltada en pleno ataque, baja desde donde estaba", iba);
	}
	{	// las curvas de cada tramo
		bool ida = true, sube = true;
		for(float c = -3; c <= 3; c += .25f)
		{
			ida &= std::abs(doblezPor(doblar(.5f, c)) - c) < .02f && doblar(0, c) == 0 && doblar(1, c) == 1;
			for(float t = 0; t < .985f; t += .01f)
				sube &= doblar(t + .01f, c) >= doblar(t, c) && (c == 0 || (c > 0) == (doblar(t + .005f, c) > t + .005f) || doblar(t + .005f, c) == t + .005f);
		}
		ver(ida && sube && doblezPor(0) == -3 && doblezPor(1) == 3 && doblar(.3f, 0) == .3f, "una curva va de punta a punta sin volver, y se la encuentra por su mitad");
		constexpr float medio = 50 * E;
		Mapa e; sumar(e, con(Env1, voz(0, op(1, 16)), 1)); sumar(e, con(Env2, voz(0, op(2, 16)), 1));
		for(auto& q : e.env) q = {0, medio, medio, 40, medio};
		e.dobleces[1] = {2, 0, 1};
		Banco1 b(e); b.tocar();
		const auto en = [&](double t, float a, float b2, const char* que) {
			b.correr(t, Env1);
			ver(std::abs(b.q.fuente(Env1) - a) < .012f && std::abs(b.q.fuente(Env2) - b2) < .012f, que, b.q.fuente(Env2));
		};
		en(.251, .5f, .9375f, "Attack doblado por arriba; la otra envolvente sigue recta");
		en(.502, .4f + .6f * .25f, .7f, "Decay recto; la otra, como siempre");
		b.correr(1, Env1); b.q.soltar();
		en(.251, .1f, .3f, "Release doblado por arriba; la otra, como siempre");
		b.correr(.3, Env1);
		ver(b.q.fuente(Env1) == 0 && b.q.fuente(Env2) == 0, "las dos terminan a tiempo");
	}
	{
		Mapa e; sumar(e, con(Random, voz(0, op(1, 16)), 1, true));
		Banco1 b(e); b.tocar();
		const float uno = b.q.fuente(Random); const bool quieto = b.correr(1, Random) == uno;
		Nota otra; otra.empezar(60, 100, b.c.dado());
		ver(quieto && otra.fuente(Random) != uno && b.q.fuente(Random) == uno, "Random: uno por nota, y no cambia mientras suena", uno);
		const auto tecla = [&](int n) { b.tocar(n); return b.q.fuente(Keyboard); };
		ver(tecla(0) == 0 && tecla(60) == .5f && tecla(120) == 1 && tecla(127) == 1, "Keyboard: el medio en C5");
		b.tocar(60, 127); const float fuerte = b.q.fuente(Velocity); b.tocar(60, 1);
		ver(fuerte == 1 && b.q.fuente(Velocity) < .01f, "Velocity");
	}
	{
		Mapa e; sumar(e, con(Wheel, voz(0, op(1, 16)), 1)); sumar(e, con(Mac2, voz(0, op(1, 16)), 1));
		Banco1 b(e); b.tocar();
		b.c.rueda(127); e.mac[1] = 1; b.c.poner(e);
		float antes = 0, salto = 0;
		for(int i = 0; i < 200; ++i) { b.paso(); salto = std::max(salto, b.q.fuente(Wheel) - antes); antes = b.q.fuente(Wheel); }
		ver(salto < .15f && antes > .999f && b.q.fuente(Mac2) > .999f, "Mod wheel y los macros llegan sin escalones", salto);
	}
	{
		Mapa e; sumar(e, con(Aftertouch, voz(0, op(1, 16)), 1));
		Banco1 b(e); b.tocar();
		b.c.presion(127);
		float antes = 0, salto = 0;
		for(int i = 0; i < 200; ++i) { b.paso(); salto = std::max(salto, b.q.fuente(Aftertouch) - antes); antes = b.q.fuente(Aftertouch); }
		ver(salto < .15f && antes > .999f && Aftertouch == 16, "Aftertouch llega sin escalones, y su numero en lo guardado es 16", salto);
	}
	{
		Mapa e; for(int i = 0; i < 4; ++i) sumar(e, con(Fuente(Lfo1 + i), voz(0, op(1, 16)), .1f));
		for(int i = 0; i < 2; ++i) sumar(e, con(Fuente(Rnd1 + i), voz(0, op(1, 16)), .1f));
		for(int i = 0; i < 4; ++i) e.lfo[size_t(i)] = {48, 10, 0, 0, 0, true, i * 4, Free};
		e.rnd[0] = {50, 0, true, 2, Steps}; e.rnd[1] = {50, 0, true, 4, Smooth};
		const auto compas = [&](double antes) {
			Banco1 b(e); b.tocar(); b.correr(antes, Lfo1);	// lo que haya pasado antes no importa
			std::vector<float> v;
			b.r = {133, 4, 32, true};
			for(int i = 0; i < 1000; ++i) { b.paso(); b.r.posicion += Dt * 133 / 60; for(int s : {Lfo1, Lfo2, Lfo3, Lfo4, Rnd1, Rnd2}) v.push_back(b.q.fuente(Fuente(s))); }
			return v;
		};
		ver(compas(.1) == compas(2.37), "con Sync y en Free, el mismo compas da siempre lo mismo");
	}
	{
		std::mt19937 g(5);
		std::uniform_real_distribution<float> u(0, 100);
		float menor = 1, mayor = 0; bool sano = true;
		Mapa e; for(int s = 0; s < Fuentes; ++s) sumar(e, con(Fuente(s), voz(0, op(1, 16)), .1f));
		for(int p = 0; p < Perillas; ++p) sumar(e, con(Fuente(p % Fuentes), perilla(p), 1, true));	// todo mueve a todo, y a sí mismo
		Banco1 b(e);
		for(int i = 0; i < 60 / Dt; ++i)
		{
			if(i % 500 == 0)
			{
				for(auto& a : e.lfo) a = {u(g), u(g), u(g) / 2, u(g) / 2, u(g), g() % 2 == 0, int(g() % fx::Divisiones), int(g() % 3)};
				for(auto& a : e.env) a = {u(g) / 3, u(g) / 2, u(g) / 2, u(g), u(g)};
				for(auto& a : e.rnd) a = {u(g), u(g), g() % 2 == 0, int(g() % fx::Divisiones), int(g() % 4), u(g) / 2, u(g) / 2};
				b.c.poner(e); b.c.rueda(int(g() % 128)); b.tocar(int(g() % 128), int(g() % 127) + 1);
			}
			if(i % 500 == 300) b.q.soltar();
			b.paso();
			for(int s = 0; s < Fuentes; ++s) { const float v = b.q.fuente(Fuente(s)); sano &= std::isfinite(v); menor = std::min(menor, v); mayor = std::max(mayor, v); }
		}
		ver(sano && menor >= 0 && mayor <= 1.000001f, "60 segundos con todo cambiando: siempre entre 0 y 1", mayor);
	}
	{
		bool bien = true;
		for(int s = 0; s < Fuentes; ++s) bien &= acepta(Fuente(s), perilla(0)) && acepta(Fuente(s), perilla(Perillas - 1)) && !acepta(Fuente(s), perilla(Perillas));
		bien &= !acepta(Mac1, voz(0, op(1, 17))) && !acepta(Mac1, voz(0, 134)) && !acepta(Mac1, voz(0, 155)) && !acepta(Mac1, voz(2, 16)) && acepta(Mac1, efecto(fx::Lugares - 1, 0)) && !acepta(Mac1, efecto(fx::Lugares, 0)) && !acepta(Mac1, {}) && acepta(Lfo1, voz(1, 144));
		ver(bien, "los botones y las listas no se aceptan; las perillas de la modulacion, de cualquiera");
	}
	const auto paraVer = [](Mapa& m, std::initializer_list<Fuente> l) { for(auto s : l) sumar(m, con(s, voz(0, op(1, 16)), .01f)); };	// para que se calcule
	{	// Freeze
		Mapa e; paraVer(e, {Lfo1, Lfo2, Rnd1}); e.rnd[0].tipo = Waves;
		for(auto* a : {&e.lfo[0], &e.lfo[1]}) { a->sync = true; a->div = 5; }
		e.lfo[1].modo = Trigger; e.rnd[0].sync = true;
		Banco1 b(e); b.tocar(); b.correr(.13, Lfo1);
		for(auto* d : {&e.lfo[0].div, &e.lfo[1].div, &e.rnd[0].div}) *d = fx::Congela;
		b.r = {120, 4, 1.3, true};
		b.c.poner(e); b.paso();
		const float x = b.q.fuente(Lfo1), y = b.q.fuente(Lfo2), z = b.q.fuente(Rnd1);
		for(int i = 0; i < 2000; ++i) { b.r.posicion += Dt * 2; b.paso(); }
		ver(x > .01f && b.q.fuente(Lfo1) == x && b.q.fuente(Lfo2) == y && b.q.fuente(Rnd1) == z, "Freeze: LFO y RND quedan quietos, tambien con la cancion corriendo", x);
	}
	{	// Delay y Fade In del RND, desde cada nota
		Mapa e; paraVer(e, {Rnd1, Rnd2}); e.rnd[0].delay = 50; e.rnd[0].fadeIn = 50;
		Banco1 b(e); b.correr(.3, Rnd1); b.tocar();
		const Conexion uno{Rnd1, {}, 1, false, false}, dos{Rnd2, {}, 1, false, false};
		const auto cuanto = [&] { return b.q.valor(uno) / b.q.fuente(Rnd1); };
		b.correr(.48, Rnd1); const float antes = cuanto();
		b.correr(.27, Rnd1); const float medio = cuanto();
		b.correr(.3, Rnd1);
		ver(antes == 0 && std::abs(medio - .5f) < .03f && cuanto() == 1 && b.q.valor(dos) == b.q.fuente(Rnd2) && b.c.porNota(Rnd1) && !b.c.porNota(Rnd2), "Delay y Fade In del RND: medio segundo y medio segundo", medio);
	}
	{	// un LFO mueve el Rate de otro, y una envolvente también
		const auto vueltas = [&](Fuente s, float q) {
			Mapa e; paraVer(e, {Lfo1}); e.formas[0] = recta({{0, 0, 0}, {1, 1, 0}}); e.lfo[0].rate = 40 * R; e.lfo[0].modo = Trigger;
			e.formas[1] = recta({{0, 1, 0}, {1, 1, 0}}); e.env[0] = {0, 0, 50, 100, 50}; e.rnd[0].tipo = Smooth;
			if(q != 0) sumar(e, con(s, perilla(perillaLfo(0, 0)), q));
			Banco1 b(e); b.tocar();
			double n = 0; float v = b.q.fuente(Lfo1);
			for(int i = 0; i < 4 / Dt; ++i) { b.paso(); const float w = b.q.fuente(Lfo1); n += w - v + (w < v); v = w; }
			return n;
		};
		const double sola = vueltas(Lfo2, 0), lfo = vueltas(Lfo2, .3f * R), env = vueltas(Env1, .3f * R), rnd = vueltas(Rnd1, .3f * R);
		ver(std::abs(sola - 4 * hercios(40 * R)) < .02 && std::abs(lfo - 4 * hercios(70 * R)) < .1 && std::abs(env - lfo) < .1 && rnd > sola * 1.1 && rnd < lfo, "LFO, ENV y RND mueven el Rate de un LFO", lfo);
		ver(vueltas(Lfo1, .3f) > sola * 1.1, "y uno puede moverse a si mismo");
	}
	{	// con Sync se mueve la división
		Mapa e; paraVer(e, {Lfo1}); e.formas[0] = recta({{0, 0, 0}, {1, 1, 0}}); e.lfo[0].sync = true; e.lfo[0].div = 8; e.mac[0] = 1;
		sumar(e, con(Mac1, perilla(perillaLfo(0, 0)), 3 / 16.f));
		Banco1 b(e); b.tocar(); b.correr(.125, Lfo1);
		ver(std::abs(b.q.fuente(Lfo1) - .5f) < .02f && std::abs(b.c.vivo(1) - fx::lugarDivision(fx::Chorus, 5)) < 1e-5f, "con Sync, mover Rate lleva de 1/4 a 1/8", b.q.fuente(Lfo1));
	}
	{	// un macro movido por la fuerza vale distinto en cada nota, y lo que mueve ese macro también
		Mapa e; e.mac[0] = .2f; e.env[0] = {0, 30, 30, 100, 30};
		sumar(e, con(Velocity, perilla(perillaMac(0)), .5f)); sumar(e, con(Mac1, perilla(perillaMac(1)), 1)); sumar(e, con(Mac2, perilla(perillaEnv(0, 0)), 1)); paraVer(e, {Mac1, Mac2, Mac3, Env1});
		Banco1 b(e); b.tocar(60, 127); Nota otra; otra.empezar(64, 0, 0); otra.avanzar(b.c, 0);
		ver(std::abs(b.q.fuente(Mac1) - .7f) < 1e-4f && std::abs(otra.fuente(Mac1) - .2f) < 1e-4f && std::abs(b.q.fuente(Mac2) - .7f) < 1e-4f && b.c.porNota(Mac1) && b.c.porNota(Mac2) && !b.c.porNota(Mac3), "un macro movido por Velocity vale distinto en cada nota, y pasa a otro macro", b.q.fuente(Mac1));
		const float espera = segundosEnv(70);
		b.correr(espera - .02, Env1); const float antes = b.q.fuente(Env1); b.correr(1, Env1);
		ver(antes == 0 && b.q.fuente(Env1) > .9f, "Delay de una envolvente, en 0 y movido: la nota lo espera", espera);
	}
}

// ---- El motor

static double pico(const Audio& x, size_t a = 0, size_t b = size_t(-1)) { double m = 0; for(size_t i = a; i < std::min(b, x.size()); ++i) { if(!std::isfinite(x[i])) return Inf; m = std::max(m, std::abs(double(x[i]))); } return m; }
static double rms(const Audio& x, size_t a = 0, size_t b = size_t(-1)) { double s = 0; b = std::min(b, x.size()); for(size_t i = a; i < b; ++i) s += double(x[i]) * x[i]; return std::sqrt(s / double(b - a)); }
static double db(double x) { return 20 * std::log10(std::max(x, 1e-9)); }
static Evento on(int n, int v = 100) { return {0, {0x90, uint8_t(n), uint8_t(v)}}; }
static Evento off(int n) { return {0, {0x80, uint8_t(n), 0}}; }
struct Est { Audio l, r; bool operator==(const Est&) const = default; };
static Est tocar(Motor& m, double s, std::vector<Evento> e = {}, const std::function<void(double)>& paso = {})
{
	const int n = int(std::lround(s * SR / 512)) * 512;
	Est x{Audio(size_t(n)), Audio(size_t(n))};
	for(int i = 0; i < n; i += 512)
	{
		if(paso) paso(double(i) / SR);
		m.procesar(x.l.data() + i, x.r.data() + i, 512, i ? nullptr : e.data(), i ? 0 : int(e.size()));
	}
	return x;
}
static Voz callada(int alg = 31) { Voz v; v.p[134] = uint8_t(alg); for(int i = 1; i <= 6; ++i) v.p[size_t(op(i, 16))] = 0; return v; }
static Voz seno() { Voz v = callada(); v.p[size_t(op(1, 16))] = 99; return v; }
static Voz dos() { Voz v = callada(0); v.p[size_t(op(1, 16))] = 99; v.p[size_t(op(2, 16))] = 80; return v; }
static Voz rica()
{
	Voz v; v.p[134] = 4; v.p[135] = 5; v.p[137] = 40; v.p[139] = 20; v.p[140] = 30; v.p[143] = 3;
	for(int i = 1; i <= 6; ++i) { v.p[size_t(op(i, 16))] = uint8_t(i % 2 ? 90 : 75); v.p[size_t(op(i, 18))] = uint8_t(i % 3 + 1); v.p[size_t(op(i, 15))] = 3; v.p[size_t(op(i, 14))] = 1; v.p[size_t(op(i, 3))] = 50; }
	return v;
}
struct Solo : Motor	// sólo el lado A, al medio y al máximo
{
	explicit Solo(const Voz& v, const Mapa& m = {}) : Motor(SR) { ponerVoz(0, v); ajustar(0, {true, 1, 0}); ajustar(1, {false}); preparar(SR); modulacion(m); }
};
// Lo que queda por encima de fc
static Audio agudos(Audio a, double fc)
{
	const double k = std::exp(-2 * 3.14159265358979 * fc / SR);
	for(int p = 0; p < 6; ++p) { double lp = 0; for(float& x : a) { lp = x + (lp - x) * k; x = float(x - lp); } }
	return a;
}
static double hz(const Audio& x, size_t desde)
{
	double primero = -1, ultimo = 0; int n = -1;
	for(size_t i = desde; i + 1 < x.size(); ++i)
		if(x[i] < 0 && x[i + 1] >= 0) { ultimo = double(i) + x[i] / double(x[i] - x[i + 1]); if(primero < 0) primero = ultimo; ++n; }
	return n * SR / (ultimo - primero);
}
static double cents(double a, double b) { return 1200 * std::log2(a / b); }

static void nadaPuesto()
{
	std::printf("\nEn la voz\n");
	Mapa muda, cero;
	for(int i = 0; i < 20; ++i)
	{
		auto c = con(Fuente(i % Fuentes), voz(i % 2, op(i % 6 + 1, 16)), .7f, i % 3 == 0);
		c.muda = true; sumar(muda, c);
		c.muda = false; c.cantidad = 0; sumar(cero, c);
	}
	const auto suena = [](const Mapa* m) {
		Motor x(SR); x.ponerVoz(0, rica()); x.ponerVoz(1, rica()); x.preparar(SR);
		if(m) x.modulacion(*m);
		auto s = tocar(x, 1, {on(60), on(48, 60), on(67, 127)});
		const auto t = tocar(x, 1, {off(60), off(48), off(67)});
		s.l.insert(s.l.end(), t.l.begin(), t.l.end());
		return s.l;
	};
	const auto base = suena(nullptr); const Mapa vacio;
	ver(pico(base) > .01 && suena(&vacio) == base && suena(&muda) == base && suena(&cero) == base, "sin nada, con todo mudo o en cero: identico");
}

// Un macro a fondo tiene que dar lo mismo que la perilla en ese valor
static void comoLaPerilla()
{
	double peor = 0; int cual = -1, vistos = 0;
	for(int b = 0; b <= 144; ++b)
	{
		const int k = b < 126 ? b % 21 : -1;
		if(!modulable(b) || (b < 126 && b / 21 != 5 && b / 21 != 4))
			continue;
		Voz v = rica(); v.p[134] = 0; v.p[135] = 3; v.p[size_t(op(1, 18))] = 1; v.p[size_t(op(1, 9))] = v.p[size_t(op(1, 10))] = 30; v.p[size_t(op(1, 8))] = 30;
		v.p[size_t(b)] = uint8_t(tope(b) / 3);
		Voz meta = v; meta.p[size_t(b)] = uint8_t(tope(b) * 2 / 3);
		Mapa m; sumar(m, con(Mac1, voz(0, b), float(meta.p[size_t(b)] - v.p[size_t(b)]) / float(tope(b)))); m.mac[0] = 1;
		Solo a(v, m), c(meta);
		const auto x = tocar(a, .6, {on(57)}).l, y = tocar(c, .6, {on(57)}).l;
		Audio d(x.size()); for(size_t i = 0; i < d.size(); ++i) d[i] = x[i] - y[i];
		const double q = rms(d) / rms(y);
		++vistos;
		if(q > peor) { peor = q; cual = b; }
		if(q > .02) std::printf("       byte %d (%d del operador): %.4f\n", b, k, q);
	}
	ver(peor < .02 && vistos == 2 * 18 + 15, "cada control: un macro da lo mismo que mover la perilla", peor); (void)cual;
	{
		Mapa m; sumar(m, con(Mac1, mezcla(0, Cents), .3f)); m.mac[0] = 1;
		Solo a(seno(), m), c(seno());
		const double q = cents(hz(tocar(a, 1, {on(69)}).l, 4800), hz(tocar(c, 1, {on(69)}).l, 4800));
		ver(std::abs(q - 30) < .5, "Detune del lado, en cents", q);
		Mapa o; sumar(o, con(Velocity, mezcla(0, Transpose), 1.f / 6)); sumar(o, con(Velocity, voz(0, 144), 7.f / 48));
		Solo b(seno(), o);
		const double t = cents(hz(tocar(b, 1, {on(57, 127)}).l, 4800), hz(tocar(c, 1, {off(69), on(57)}).l, 40000));
		(void)t;
		Solo d(seno()); const double r = cents(hz(tocar(b, 1, {off(57), on(45, 127)}).l, 24000), hz(tocar(d, 1, {on(45)}).l, 24000));
		ver(std::abs(r - 1900) < 60, "Transpose del lado y el de la voz se suman", r);
	}
	{	// Transpose con la nota sonando: justo en cada semitono, y sin correr los operadores en Fixed
		const auto altura = [](float cantidad, int perilla, bool fijo, int tecla = 57) {
			Mapa m; sumar(m, con(Mac1, mezcla(0, Transpose), cantidad / 72)); m.mac[0] = 0;
			Voz v = seno(); if(fijo) { v.p[size_t(op(1, 17))] = 1; v.p[size_t(op(1, 18))] = 2; v.p[size_t(op(1, 19))] = 50; }
			Solo a(v, m); a.ajustar(0, {true, 1, 0, 0, perilla});
			const double antes = hz(tocar(a, 1, {on(tecla)}).l, 4800);
			m.mac[0] = 1; a.modulacion(m);
			return cents(hz(tocar(a, 1).l, 9600), antes);
		};
		double peor = 0;
		for(const float s : {7.f, 12.f, -5.f, -12.f, .5f, 24.f}) peor = std::max(peor, std::abs(altura(s, 0, false) - s * 100));
		ver(peor < 1, "un macro sube y baja la nota que ya suena, en semitonos justos", peor);
		ver(std::abs(altura(24, 30, false, 45) - 600) < 1 && std::abs(altura(7, -12, false) - 700) < 1, "se suma a la perilla y para en 36");
		ver(std::abs(altura(12, 0, true)) < .1, "un operador en Fixed no se mueve");
		Solo x(seno()), y(seno()); x.ajustar(0, {true, 1, 0, 0, 7});
		ver(tocar(x, .5, {on(50)}).l == tocar(y, .5, {on(57)}).l, "la perilla en +7: igual que tocar siete teclas mas arriba");
		Mapa l; sumar(l, con(Lfo1, mezcla(0, Transpose), 1, true)); l.lfo[0].rate = 100;
		Solo z(seno(), l); z.ajustar(0, {true, 1, 0, 0, 36}); z.ajustar(1, {true, 1, 0, 0, -36});
		const auto s = tocar(z, 1, {on(127), on(0)}).l;
		ver(std::all_of(s.begin(), s.end(), [](float q) { return std::isfinite(q) && std::abs(q) < 4; }) && pico(s) > .01, "a fondo, rapido y en las puntas del teclado, aguanta");
	}
	{
		Mapa m; sumar(m, con(Lfo1, voz(0, op(1, 18)), 1.f / 31)); m.formas[0] = recta({{0, 1, 0}, {1, 1, 0}});
		Voz v = seno(); v.p[size_t(op(1, 18))] = 1;
		Solo a(v, m), c(v);
		ver(std::abs(cents(hz(tocar(a, 1, {on(57)}).l, 4800), hz(tocar(c, 1, {on(57)}).l, 4800)) - 1200) < 2, "Coarse de 1 a 2 sube una octava");
	}
}

static double dura(Motor& m)	// segundos hasta apagarse, después de soltar
{
	const auto x = tocar(m, 6, {off(60)}).l;
	size_t i = x.size(); while(i && std::abs(x[i - 1]) < 1e-4f) --i;
	return double(i) / SR;
}
static void sueltas()
{
	Voz baja = rica(); for(int i = 1; i <= 6; ++i) { baja.p[size_t(op(i, 16))] = 60; baja.p[size_t(op(i, 7))] = 0; baja.p[size_t(op(i, 3))] = 45; }
	Voz alta = baja; for(int i = 1; i <= 6; ++i) alta.p[size_t(op(i, 16))] = 90;
	Mapa m; for(int i = 1; i <= 6; ++i) sumar(m, con(Mac1, voz(0, op(i, 16)), 30 / 99.f)); m.mac[0] = 1;
	Solo a(baja, m), b(alta);
	tocar(a, .5, {on(60)}); tocar(b, .5, {on(60)});
	const double x = dura(a), y = dura(b);
	ver(x > .05 && x < 5.9 && std::abs(x / y - 1) < .1, "con los seis niveles hacia arriba, la nota soltada termina a tiempo", x / y);

	Mapa e; for(int i = 1; i <= 6; ++i) sumar(e, con(Lfo1, voz(0, op(i, 16)), 1, true));
	Solo c(baja, e); tocar(c, .5, {on(60)}); const double z = dura(c);
	ver(z < 5.9, "y con un LFO, tambien", z);

	Mapa n; sumar(n, con(Env1, voz(0, op(1, 16)), 1)); n.env[0] = {0, 55, 0, 100, 20};
	Solo una(callada(), n), dosN(callada(), n);
	const auto s1 = tocar(una, .5, {on(57)}).l; auto s2 = tocar(una, .5).l;
	tocar(dosN, .5, {on(57)}); const auto j = tocar(dosN, .5, {on(81)}).l;
	Audio segunda(j.size()); for(size_t i = 0; i < j.size(); ++i) segunda[i] = j[i] - s2[i];	// lo que agregó la otra nota
	const double p1 = pico(s1, 0, 4800), p2 = pico(segunda, 0, 4800), f1 = pico(s1, 19200), f2 = pico(segunda, 19200);
	ver(p2 < f2 * .2 && std::abs(db(p1 / f1) - db(p2 / f2)) < 3, "dos notas a destiempo tienen cada una su envolvente", db(p2 / f2));
}

static void ruido()
{
	const auto sucio = [](Motor& m) { auto x = tocar(m, 3, {on(57)}).l; auto a = agudos(x, 3000); return db(rms(a, 9600) / rms(x, 9600)); };
	Mapa m; sumar(m, con(Lfo1, voz(0, op(1, 16)), -39 / 99.f)); m.lfo[0].rate = 80 * R;	// 6 Hz
	Solo quieta(seno()), movida(seno(), m);
	const double q = sucio(quieta), v = sucio(movida);
	std::printf("       quieta %.1f dB, con LFO %.1f dB\n", q, v);
	ver(v < q + 2, "un LFO de 6 Hz en el nivel no agrega ruido", v - q);

	// Los de a enteros: el mayor salto, contra mover la perilla al mismo ritmo
	const auto salto = [](const Audio& x) { double p = 0; for(size_t i = 9600; i < x.size(); ++i) p = std::max(p, std::abs(double(x[i]) - x[i - 1])); return p; };
	double peor = 0; int cual = 0;
	for(int b = 0; b <= 144; ++b)
	{
		const int k = b < 126 ? b % 21 : -1;
		if(!modulable(b) || k == 16 || k >= 18 || b == 135 || b == 144 || (b < 126 && b / 21 != 5))
			continue;
		Voz base = dos(); base.p[size_t(op(1, 14))] = 2; base.p[139] = 30; base.p[140] = 30; base.p[143] = 3; base.p[size_t(op(1, 15))] = 3; base.p[size_t(op(1, 9))] = base.p[size_t(op(1, 10))] = 30;
		base.p[size_t(b)] = 0;
		Mapa l; sumar(l, con(Lfo1, voz(0, b), 1)); l.lfo[0].rate = 61.57f * R;	// 2 Hz
		Solo a(base, l), c(base);
		const double x = salto(agudos(tocar(a, 3, {on(50)}).l, 1500));
		Voz mano = base;
		const double y = salto(agudos(tocar(c, 3, {on(50)}, [&](double t) { const auto n = uint8_t(std::lround(tope(b) * (.5 - .5 * std::cos(2 * 3.14159265358979 * 2 * t)))); if(n != mano.p[size_t(b)]) { mano.p[size_t(b)] = n; c.editarVoz(0, mano); } }).l, 1500));
		if(x / y > peor) { peor = x / y; cual = b; }
		if(x > y * 1.3) std::printf("       byte %d: %.4f contra %.4f a mano\n", b, x, y);
	}
	std::printf("       el mayor, byte %d\n", cual);
	ver(peor < 1.3, "los de a enteros no hacen mas ruido que la perilla", peor);
}

static void feedbackYCuatro()
{
	for(const int alg : {3, 5, 31})
	{
		Voz v = callada(alg); for(int i = 1; i <= 6; ++i) v.p[size_t(op(i, 16))] = uint8_t(i == 1 ? 0 : i > 3 ? 85 : 0);
		v.p[135] = 0;
		Mapa m; sumar(m, con(Mac1, voz(0, 135), 6 / 7.f)); m.mac[0] = 1;
		Voz w = v; w.p[135] = 6;
		Solo a(v, m), b(w);
		const auto x = tocar(a, .5, {on(57)}).l, y = tocar(b, .5, {on(57)}).l;
		ver(pico(y) > .01 && std::abs(db(rms(agudos(x, 2000)) / rms(agudos(y, 2000)))) < .5, "el feedback modulado da el mismo brillo, en los algoritmos especiales", alg + 1);
	}
}

static void abuso()
{
	std::mt19937 g(9);
	Motor m(SR); m.ponerVoz(0, rica()); m.ponerVoz(1, rica()); m.preparar(SR);
	for(int i = 0; i < 4; ++i) { fx::Ajuste a; a.tipo = 1 + int(g() % 9); a.p = {50, 50, 50, 50, 50}; m.efecto(i, a); }
	double p = 0; bool vivos = true;
	for(int vuelta = 0; vuelta < 60; ++vuelta)
	{
		Mapa x; x.n = vuelta % 7 ? 64 : 5000;
		for(auto& c : x.c)
		{
			c.s = Fuente(int(g() % 18) - 1); c.d.que = Destino::Que(g() % 6); c.d.lado = int8_t(g() % 2); c.d.cual = int16_t(g() % (c.d.que == Destino::DeVoz ? 160 : c.d.que == Destino::Mezcla ? 5 : 36));
			c.cantidad = g() % 50 ? float(g() % 2001) / 1000 - 1 : g() % 2 ? NAN : Inf; c.bipolar = g() % 2;
		}
		for(auto& a : x.lfo) a = {float(g() % 101), float(g() % 101), float(g() % 60), float(g() % 60), float(g() % 101), g() % 2 == 0, int(g() % 9), int(g() % 4)};
		x.lfo[0].rate = NAN; x.formas[1].n = vuelta % 40; x.formas[2].p[1] = {NAN, Inf, NAN}; x.mac[0] = NAN; x.dobleces[0] = {NAN, Inf, -Inf}; x.dobleces[1] = {float(g() % 9) - 4, float(g() % 9) - 4, float(g() % 9) - 4};
		m.modulacion(x);
		std::vector<Evento> e; for(int i = 0; i < 6; ++i) e.push_back(g() % 2 ? on(int(g() % 128), int(g() % 127) + 1) : off(int(g() % 128)));
		if(vuelta % 5 == 0) e.push_back({0, {0xb0, uint8_t(vuelta % 2 ? 64 : 1), 127}});
		if(vuelta % 11 == 0) m.cambiarVoz(0, rica());
		if(vuelta % 9 == 0) m.tempo(vuelta % 2 ? NAN : 90, 4, vuelta % 4 ? -3 : Inf, true);
		const auto s = tocar(m, 1, e); p = std::max({p, pico(s.l), pico(s.r)});
		for(int i = -1; i <= 64; ++i) { const float v = m.vivo(i); vivos &= v == -1 || (v >= 0 && v <= 1); }
	}
	ver(std::isfinite(p) && p < 100, "60 segundos con 64 conexiones al azar y valores rotos", p);
	ver(vivos, "los puntos para dibujar, siempre dentro del recorrido");
}

// ---- Mezcla, efectos y la propia modulación

static void resto()
{
	std::printf("\nMezcla, efectos y modulacion\n");
	{
		Voz v = seno(); v.p[139] = 0; v.p[143] = 7; v.p[137] = 40;	// un preset que antes vibraba con la rueda
		const Evento sube{0, {0xb0, 1, 127}};
		Mapa m; sumar(m, con(Wheel, voz(0, 139), 1));
		Solo a(v), b(v), c(v, m), d(v, m);
		const auto quieta = tocar(b, 1, {on(57)}).l;
		ver(tocar(a, 1, {sube, on(57)}).l == quieta, "la rueda sola no cambia nada");
		const auto x = tocar(c, 1, {on(57)}).l, y = tocar(d, 1, {sube, on(57)}).l;
		double d1 = 0, d2 = 0; for(size_t i = 0; i < x.size(); ++i) { d1 = std::max(d1, std::abs(double(x[i]) - quieta[i])); d2 = std::max(d2, std::abs(double(y[i]) - quieta[i])); }
		ver(d1 < 1e-3, "asignada a LFO Pitch Mod, abajo no hace nada", d1);
		ver(d2 > .01, "y arriba da el vibrato", d2);
	}
	{
		const Evento aprieta{0, {0xd0, 127, 0}}, afloja{0, {0xb0, 121, 0}}, para{0, {0xb0, 123, 0}};
		Mapa m; sumar(m, con(Aftertouch, mezcla(0, Vol), -1));
		const auto queda = [&](std::initializer_list<Evento> l) { Solo a(seno(), m); return rms(tocar(a, 1, l).l, 24000); };
		const double suelto = queda({on(57)}), apretado = queda({on(57), aprieta});
		ver(suelto > .01 && apretado < suelto * .001, "apretar una tecla mueve lo asignado a Aftertouch", apretado / suelto);
		ver(std::abs(queda({aprieta, afloja, on(57)}) / suelto - 1) < .01 && std::abs(queda({aprieta, para, on(57)}) / suelto - 1) < .01, "y vuelve a cero con reset o al soltar todo");
		Solo b(seno()), c(seno());
		ver(tocar(b, 1, {on(57), aprieta}).l == tocar(c, 1, {on(57)}).l, "sin asignar no cambia nada");
	}
	{	// El LFO en escalones, en el Cutoff: la parte de arriba del sonido aparece de golpe
		Mapa m; sumar(m, con(Lfo1, efecto(0, 0), .6f)); m.lfo[0].rate = 50 * R; m.formas[0] = recta({{0, 0, 0}, {.5f, 0, 0}, {.5f, 1, 0}, {1, 1, 0}});
		Solo a(rica()); fx::Ajuste f; f.tipo = fx::Filter; f.p = {20, 10, 0, 100, 80}; a.efecto(0, f); a.modulacion(m);
		const auto g = agudos(tocar(a, 1.4, {on(69)}).l, 1500);
		constexpr size_t V = 240;	// 5 ms
		size_t k = 9600; const double bajo = rms(g, 4800, 9600), alto = rms(g, 33600, 40800);
		while(k + 4 * V < g.size() && rms(g, k, k + V) < bajo * 4) k += V / 4;
		const double falta = db(rms(g, k + V, k + 3 * V) / alto);
		ver(alto > bajo * 10 && falta > -2, "un escalon del LFO abre el filtro sin glide", falta);
	}
	{
		Mapa m; sumar(m, con(Lfo1, mezcla(0, Pan), 1, true)); m.lfo[0].rate = 50 * R; m.formas[0] = recta({{0, 1, 0}, {.5f, 1, 0}, {.5f, 0, 0}, {1, 0, 0}});
		Solo a(seno(), m); const auto x = tocar(a, 1, {on(57)});
		const double d1 = db(rms(x.r, 4800, 21600) / rms(x.l, 4800, 21600)), d2 = db(rms(x.r, 28800, 43200) / rms(x.l, 28800, 43200));
		ver(d1 > 40 && d2 < -40, "un LFO en el paneo pasa de un lado al otro", d1);
	}
	{	// a 100 Hz, el volumen y el paneo tienen que recorrer casi todo
		ver(std::abs(hercios(100) - 100) < 1e-4 && std::abs(hercios(0) - .05) < 1e-9 && std::abs(hercios(100 * R) - 20) < 1e-3, "Rate va de 0,05 a 100 Hz, y con 100 * R son 20", hercios(100));
		const auto hondo = [](int k, float q, bool bip, double& vueltas) {	// cuánto baja la ganancia, contra la nota quieta
			Mapa m; sumar(m, con(Lfo1, mezcla(0, k), q, bip)); m.lfo[0].rate = 100;
			Solo a(seno(), m), b(seno()); const auto x = tocar(a, 1.5, {on(93)}).l, y = tocar(b, 1.5, {on(93)}).l;
			double menor = 9, mayor = 0; bool arriba = false; vueltas = 0;
			for(size_t i = 24000; i + 24 < x.size(); i += 24)
			{
				double xy = 0, yy = 0; for(size_t j = i; j < i + 24; ++j) { xy += double(x[j]) * y[j]; yy += double(y[j]) * y[j]; }
				const double g = xy / yy; menor = std::min(menor, g); mayor = std::max(mayor, g);
				if(g > (arriba ? .5 : .75) != arriba) vueltas += arriba = !arriba;
			}
			return menor / mayor;
		};
		double v1, v2;
		const double vol = hondo(Vol, -.5f, false, v1), pan = hondo(Pan, 1, true, v2);
		std::printf("       a 100 Hz: volumen de 1 a %.3f (ideal .25), paneo %.3f\n", vol, pan);
		ver(vol < .32 && std::abs(v1 - 100) <= 2, "un LFO a 100 Hz recorre el volumen entero, 100 veces por segundo", v1);
		ver(pan < .15, "y el paneo", pan);
		const auto mano = [&](float q) {	// mover las perillas a mano mientras algo las modula
			Mapa m; if(q != 0) { sumar(m, con(Mac1, mezcla(0, Vol), q)); sumar(m, con(Mac1, mezcla(0, Pan), q)); m.mac[0] = 1; }
			Solo a(seno(), m); int k = 0; double p = 0;
			const auto x = tocar(a, 2, {on(57)}, [&](double) { if(++k % 9 == 0) a.ajustar(0, {k % 27 != 0, k % 2 ? 1.f : .4f, k % 2 ? 0.f : -.8f}); if(k % 27 == 0) { const uint8_t on1[3] = {0x90, 57, 100}; const Evento e{0, {on1[0], on1[1], on1[2]}}; float n[1]; a.ajustar(0, {true, .4f, 0}); a.procesar(n, n, 0, &e, 1); } });
			for(size_t i = 9600; i < x.l.size(); ++i) p = std::max(p, std::abs(double(x.l[i]) - x.l[i - 1]));
			return p;
		};
		const double sin = mano(0), conMod = mano(-.001f);
		ver(conMod < sin * 1.15, "mover Volume y Pan a mano, modulados, no hace ruido", conMod / sin);
	}
	const auto conFx = [](int tipo, std::array<float, fx::Perillas> p, const Mapa& m, const Voz& v, const std::function<void(Motor&, double)>& paso = {}) {
		Solo a(v); fx::Ajuste f; f.tipo = tipo; f.p = p; a.efecto(0, f); a.modulacion(m); tocar(a, .1);
		return tocar(a, 2, {on(57)}, [&](double t) { if(paso) paso(a, t); });
	};
	{
		Mapa m; sumar(m, con(Mac3, efecto(0, 1), .4f)); m.mac[2] = 1;
		ver(conFx(fx::Reverb, {45, 20, 60, 20, 65}, m, dos()) == conFx(fx::Reverb, {45, 60, 60, 20, 65}, {}, dos()), "un macro en el Mix de la reverb: igual que la perilla");
	}
	{
		Mapa m; sumar(m, con(Wheel, efecto(0, 0), .6f));
		const auto x = conFx(fx::Filter, {20, 10, 0, 100, 80}, m, rica(), [](Motor& a, double t) { if(t >= 1) { const Evento e{0, {0xb0, 1, 127}}; float n[1]; a.procesar(n, n, 0, &e, 1); } }).l;
		const auto g = agudos(x, 1500);
		ver(db(rms(g, 60000) / rms(g, 24000, 48000)) > 6, "la rueda en el Cutoff abre el filtro", db(rms(g, 60000) / rms(g, 24000, 48000)));
	}
	{
		Mapa m; sumar(m, con(Lfo1, efecto(0, 0), .1f, true)); m.lfo[0].rate = 50 * R;
		const auto a = conFx(fx::Delay, {42, 50, 40, 0, 100}, m, seno()).l, b = conFx(fx::Delay, {42, 50, 40, 0, 100}, {}, seno()).l;
		const double x = db(rms(agudos(a, 3000), 24000) / rms(a, 24000)), y = db(rms(agudos(b, 3000), 24000) / rms(b, 24000));
		ver(x < y + 3, "un LFO en Time del delay no hace ruido", x - y);
	}
	{
		Mapa m; sumar(m, con(Lfo1, mezcla(0, Pan), .5f, true)); Mapa n = m; sumar(n, con(Lfo2, perilla(perillaLfo(0, 0)), 1));
		Solo a(seno(), m), b(seno(), n);
		ver(!(tocar(a, 1, {on(57)}) == tocar(b, 1, {on(57)})), "un LFO sobre el Rate de otro se escucha");
		Mapa r = m; r.formas[0] = recta({{0, 1, 0}, {.5f, 1, 0}, {.5f, 0, 0}, {1, 0, 0}}); r.c[0].cantidad = 1; r.lfo[0].rate = 50 * R; sumar(r, con(Mac1, perilla(perillaLfo(0, 0)), .5f * R));
		const auto vueltas = [&](float mac) { r.mac[0] = mac; Solo c(seno(), r); const auto x = tocar(c, 4, {on(57)}); int k = 0; bool der = false; for(size_t i = 480; i + 480 < x.l.size(); i += 480) { const bool d = rms(x.r, i, i + 480) > rms(x.l, i, i + 480); k += d != der; der = d; } return k; };
		const int lento = vueltas(0), rapido = vueltas(.5f);	// 4 veces y media más rápido
		ver(rapido > lento * 3, "un macro acelera el LFO", double(rapido) / lento);
		Mapa e; sumar(e, con(Env1, voz(0, op(1, 16)), 1)); sumar(e, con(Velocity, perilla(perillaEnv(0, 1)), -1)); e.env[0] = {0, 80, 0, 100, 20};
		Solo f(callada(), e), s(callada(), e);
		ver(pico(tocar(f, .3, {on(57, 127)}).l) > 5 * pico(tocar(s, .3, {on(57, 20)}).l), "Velocity acorta el ataque de la envolvente de su nota");
	}
	{
		const auto salto = [](const Audio& x) { double p = 0; for(size_t i = 9600; i < x.size(); ++i) p = std::max(p, std::abs(double(x[i]) - x[i - 1])); return p; };
		Solo a(seno()), b(seno());
		const double quieta = salto(tocar(a, 2, {on(57)}).l);
		Mapa m; m.formas[0] = recta({{0, 1, 0}, {1, 1, 0}});
		int k = 0;
		const double x = salto(tocar(b, 2, {on(57)}, [&](double) { m.n = 0; if(++k / 9 % 2) { sumar(m, con(Lfo1, voz(0, op(1, 16)), -.3f)); sumar(m, con(Lfo1, mezcla(0, Vol), -.5f)); } b.modulacion(m); }).l);
		ver(x < quieta * 1.15, "poner y sacar conexiones mientras suena no hace ruido", x / quieta);
	}
	{
		Mapa m; sumar(m, con(Mac1, mezcla(1, Vol), -.3f)); sumar(m, con(Mac1, voz(0, op(1, 16)), 0)); sumar(m, con(Mac1, efecto(2, 1), .5f)); m.mac[0] = 1;
		Motor a(SR); fx::Ajuste f; f.tipo = fx::Delay; f.p = {40, 30, 0, 0, 50}; a.efecto(2, f); a.modulacion(m); tocar(a, .2);
		ver(std::abs(a.vivo(0) - .5f) < 1e-3f && a.vivo(1) == -1 && std::abs(a.vivo(2) - .8f) < 1e-3f, "dice donde quedo cada destino", a.vivo(0));
	}
	{	// con Tempo sync se mueve la división
		const auto suena = [](int div, float q) {
			Motor a(SR); a.ponerVoz(0, seno()); fx::Ajuste f; f.tipo = fx::Delay; f.sync = true; f.div = div; f.p = {40, 50, 30, 0, 100}; a.efecto(0, f);
			Mapa m; m.mac[0] = 1; if(q != 0) sumar(m, con(Mac1, efecto(0, 0), q)); a.modulacion(m);
			tocar(a, 3); return tocar(a, 1.5, {on(57), {4800, {0x80, 57, 0}}});
		};
		const auto cinco = suena(5, 0);
		ver(suena(3, 2 / 15.f) == cinco && !(suena(3, 0) == cinco) && suena(3, 1) == suena(15, 0) && suena(3, -1) == suena(0, 0), "con sync, mover Time da lo mismo que elegir esa division");
		bool bien = true;
		for(const int tipo : {fx::Chorus, fx::Phaser, fx::Tremolo})
		{
			Motor a(SR); fx::Ajuste f; f.tipo = tipo; f.sync = true; f.div = 8; f.p = {50, 50, 50, 50, 50}; a.efecto(1, f);
			Mapa m; m.mac[0] = 1; sumar(m, con(Mac1, efecto(1, 0), 3 / 16.f)); a.modulacion(m); tocar(a, .2);
			bien &= std::abs(a.vivo(0) - 11 / 16.f) < 1e-4f && fx::divisionEn(tipo, a.vivo(0)) == 5;	// de 1/4 a 1/8: más rápido
			f.sync = false; a.efecto(1, f); tocar(a, .2);
			bien &= std::abs(a.vivo(0) - (.5f + 3 / 16.f)) < 1e-3f;
		}
		ver(bien, "Rate con sync: mas es mas rapido; sin sync sigue moviendo la perilla");
		Motor a(SR); a.ponerVoz(0, rica()); fx::Ajuste f; f.tipo = fx::Delay; f.sync = true; f.p = {40, 50, 60, 100, 100}; a.efecto(0, f);
		Mapa m; m.lfo[0].rate = 80 * R; sumar(m, con(Lfo1, efecto(0, 0), 1, true)); a.modulacion(m);
		const double p = pico(tocar(a, 5, {on(57)}).l);
		ver(std::isfinite(p) && p < 4, "un LFO rapido en la division del Delay no se descontrola", p);
	}
	for(const float glide : {0.f, 60.f})	// en Mono la nota ligada sigue, y Keyboard pasa a la tecla nueva
	{
		Mapa m; sumar(m, con(Keyboard, voz(0, op(1, 16)), -.4f));
		const auto uno = [&](std::vector<int> teclas) {
			Solo a(seno(), m); a.ajustar(0, {true, 1, 0, 0, 0, true, int(glide)});
			for(const int n : teclas) tocar(a, .3, {on(n)});
			return db(rms(tocar(a, 2).l, SR));
		};
		const double sola = uno({96}), ligada = uno({36, 96}), grave = uno({36});
		ver(std::abs(sola - ligada) < .1 && grave > sola + 3, "Mono: Keyboard sigue a la nota ligada", ligada - sola);
	}
	{	// el pedal sostiene también la envolvente que mueve la mezcla
		Mapa m; sumar(m, con(Env1, mezcla(0, Vol), 1)); m.env[0] = {0, 0, 0, 100, 0};
		Solo a(seno(), m); a.ajustar(0, {true, 0, 0});
		tocar(a, .3, {on(57), {0, {0xb0, 64, 127}}}); const double con1 = pico(tocar(a, .3, {off(57)}).l, 4800), sin1 = pico(tocar(a, .3, {{0, {0xb0, 64, 0}}}).l, 9600);
		ver(con1 > .01 && sin1 < 1e-4, "el pedal sostiene la envolvente de la ultima nota", con1);
	}
}

static void variasTeclas()
{
	// La envolvente que mueve lo que es uno para todas, con más de una tecla. Sube y se queda; al soltar cae en el acto.
	for(const bool mono : {true, false})
	{
		Mapa m; sumar(m, con(Env1, mezcla(0, Vol), 1)); m.env[0] = {0, 0, 0, 100, 0};
		Solo a(seno(), m); a.ajustar(0, {true, 0, 0, 0, 0, mono});
		tocar(a, .3, {on(45)}); tocar(a, .3, {on(57)});
		const double sigue = pico(tocar(a, .3, {off(57)}).l, 9600), nada = pico(tocar(a, .3, {off(45)}).l, 9600);
		ver(sigue > .01 && nada < 1e-4, mono ? "Mono: soltar la nota de paso no suelta la envolvente" : "un acorde: soltar la ultima no suelta la envolvente de la que queda", sigue);
		tocar(a, .3, {on(45), on(57)}); tocar(a, .2, {{0, {0xb0, 123, 0}}});
		const double pan = pico(tocar(a, .3, {on(45)}).l, 9600), fin = pico(tocar(a, .3, {off(45)}).l, 9600);
		ver(pan > .01 && fin < 1e-4, "despues de soltar todo no quedan teclas de antes", fin);
		tocar(a, .1, {on(45), on(45)}); const double doble = pico(tocar(a, .3, {off(45)}).l, 9600);
		ver(doble < 1e-4, "la misma tecla dos veces se suelta una", doble);
	}
	{	// ataque de medio segundo: ligada sigue donde iba, separada arranca de nuevo
		const auto llega = [](const bool mono, const bool ligada) {
			Mapa m; sumar(m, con(Env1, mezcla(0, Vol), 1)); m.env[0] = {0, 60, 0, 100, 0};
			Solo a(seno(), m); a.ajustar(0, {true, 0, 0, 0, 0, mono});
			tocar(a, 3, {on(57)});
			if(!ligada) tocar(a, .1, {off(57)});
			const double r = pico(tocar(a, .05, {on(60)}).l, 1200);
			tocar(a, .1, {off(60)});
			return r;
		};
		const double sigue = llega(true, true), corta = llega(true, false), poli = llega(false, true);
		ver(sigue > 5 * corta && sigue > 5 * poli, "Mono: ligada no arranca de nuevo la envolvente; separada o sin Mono, si", sigue / std::max(corta, 1e-9));
	}
	{	// partido: cada lado con sus teclas
		Mapa m; sumar(m, con(Env1, mezcla(1, Vol), 1)); m.env[0] = {0, 0, 0, 100, 0};
		Solo a(callada(), m); a.ponerVoz(1, seno()); a.ajustar(1, {true, 0, 0}); a.modo(true, 60);
		tocar(a, .3, {on(40)}); tocar(a, .3, {on(72)});
		const double nada = pico(tocar(a, .3, {off(72)}).l, 9600);
		ver(nada < 1e-4, "partido: una tecla de A no sostiene la envolvente de B", nada);
	}
}

int main()
{
	Lado::frecuencia(SR);
	pincel();
	fuentes();
	nadaPuesto();
	comoLaPerilla();
	sueltas();
	ruido();
	feedbackYCuatro();
	abuso();
	resto();
	variasTeclas();
	std::printf("%d fallas\n", fallas);
	return fallas != 0;
}
