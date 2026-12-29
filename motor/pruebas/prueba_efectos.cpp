// Los cuatro módulos: que cada efecto haga lo que dice su perilla, sin clics y sin escaparse.
#include "cadena.h"
#include "wav.h"

#include <xmmintrin.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <complex>
#include <functional>
#include <random>
#include <vector>

using namespace fx;

static int fallas = 0;
static void probar(const char* n, bool b)
{
	std::printf("%s  %s\n", b ? "bien " : "FALLA", n);
	fallas += !b;
}

struct Sonido { std::vector<float> c[2]; };
using Fuente = std::function<float(int lado, int canal, int muestra)>;
using Mueve = std::function<void(int tramo)>;

static Sonido correr(Cadena& k, int muestras, const Fuente& f, const Mueve& mueve = {})
{
	Sonido s;
	for(int t = 0; t * Tramo < muestras; ++t)
	{
		if(mueve)
			mueve(t);
		Estereo a, b, sal;
		for(int c = 0; c < 2; ++c)
			for(int i = 0; i < Tramo; ++i)
			{
				a[c][i] = f(0, c, t * Tramo + i);
				b[c][i] = f(1, c, t * Tramo + i);
			}
		k.procesar(a, b, sal);
		for(int c = 0; c < 2; ++c)
			s.c[c].insert(s.c[c].end(), sal[c], sal[c] + Tramo);
	}
	return s;
}
static Ajuste de(int tipo, std::initializer_list<std::pair<int, float>> cambios = {})
{
	Ajuste a;
	a.tipo = tipo;
	for(int i = 0; i < Perillas; ++i)
		a.p[size_t(i)] = ficha(tipo).p[size_t(i)].inicial;
	for(const auto& [i, v] : cambios)
		a.p[size_t(i)] = v;
	return a;
}
static float pico(const std::vector<float>& v, size_t de = 0, size_t a = ~size_t(0))
{
	float m = 0;
	for(size_t i = de; i < std::min(a, v.size()); ++i)
		m = std::max(m, std::isfinite(v[i]) ? std::abs(v[i]) : 1e9f);
	return m;
}
static double energia(const std::vector<float>& v, size_t de, size_t a)
{
	double s = 0;
	for(size_t i = de; i < std::min(a, v.size()); ++i)
		s += double(v[i]) * v[i];
	return s;
}
static float distancia(const std::vector<float>& a, const std::vector<float>& b)
{
	float m = 0;
	for(size_t i = 0; i < a.size(); ++i)
		m = std::max(m, std::abs(a[i] - b[i]));
	return m;
}
// Un clic es un quiebre: se ve en la tercera diferencia, que en un sonido grave casi no existe. Un corte de golpe da 0,5 o más.
static float quiebre(const std::vector<float>& v, size_t de, size_t a)
{
	float m = 0;
	for(size_t i = de + 3; i < std::min(a, v.size()); ++i)
		m = std::max(m, std::abs(v[i] - 3 * v[i - 1] + 3 * v[i - 2] - v[i - 3]));
	return m;
}

static const Fuente impulso = [](int l, int, int n) { return l == 0 && n == 4800 ? 1.f : 0.f; };	// en A, al centro
static float seno220(int l, int, int n) { return .25f * std::sin(float((n % 48000) * (l ? 330 : 220)) * 6.2831853f / 48000); }

static void vacia()
{
	std::mt19937 r(1);
	std::uniform_real_distribution<float> d(-1, 1);
	std::vector<float> x(4 * 9600);
	for(auto& v : x) v = d(r);
	Cadena k;
	k.preparar(48000);
	const Fuente f = [&](int l, int c, int n) { return x[size_t((l * 2 + c) * 9600 + n % 9600)]; };
	const auto s = correr(k, 9600, f);
	bool igual = true;
	for(int n = 0; n < 9600; ++n)
		igual &= s.c[0][size_t(n)] == f(0, 0, n) + f(1, 0, n) && s.c[1][size_t(n)] == f(0, 1, n) + f(1, 1, n);
	probar("sin efectos, sale exactamente A + B", igual);
	for(int i = 0; i < Lugares; ++i)
	{
		auto a = de(i % 2 ? Reverb : Delay);
		a.on = false;
		k.ajustar(i, a);
	}
	const auto t = correr(k, 9600, f);
	probar("con los seis apagados, tambien", t.c[0] == s.c[0] && t.c[1] == s.c[1]);
}

static void juntas()
{
	// Con A y B distintos, y cambios en el medio: de efecto, de perillas y de prendido.
	// El segundo módulo, sólo en A y con Mix en 0, no suena: se prende y se apaga para juntar y separar a cada rato.
	const auto correrla = [](bool juntar) {
		Cadena k;
		k.juntar = juntar;
		k.preparar(48000);
		std::mt19937 r(7);
		// El primero, un Drive fijo: no se puede juntar, y los demás arman y desarman la unión detrás de él.
		// Los que cambian son de los que se juntan: uno que no, al prenderse espera que A y B se separen, y así empieza 10 ms más tarde.
		const int lado[4] = {Ambos, SoloA, Ambos, Ambos};
		k.ajustar(0, de(Drive, {{0, 60}}));
		return correr(k, 48000 * 12, [](int l, int c, int n) { return n % 24000 < 9000 ? seno220(l, c, n) * (c ? .4f : 1.f) : 0; }, [&](int t) {
			if(t % 150)
				return;
			constexpr int T[] = {Vacio, Chorus, Delay, Reverb, Flanger, Phaser, Tremolo, Eq};
			const int i = 1 + int(r() % 3);
			auto a = de(T[r() % 8], {{0, float(r() % 60)}, {1, float(r() % 101)}, {2, float(r() % 80)}, {3, float(r() % 101)}});
			a.de = lado[i];
			if(i == 1)
			{
				a = de(Delay, {{1, 0}});
				a.de = SoloA;
			}
			a.on = r() % 5 != 0;
			if(std::getenv("DIAG") && juntar)
				std::printf("       tramo %d: lugar %d tipo %d on %d de %d\n", t, i, a.tipo, int(a.on), a.de);
			k.ajustar(i, a);
		});
	};
	const auto x = correrla(true), y = correrla(false);
	if(std::getenv("DIAG"))
		for(size_t i = 0, ultimo = 0; i < x.c[0].size(); ++i)
			if(std::abs(x.c[0][i] - y.c[0][i]) > 1e-4f && i > ultimo + 9600)
			{
				std::printf("       difiere en %.3f s (tramo %zu): %g\n", double(i) / 48000, i / 64, x.c[0][i] - y.c[0][i]);
				ultimo = i;
			}
	const float d = std::max(distancia(x.c[0], y.c[0]), distancia(x.c[1], y.c[1]));
	std::printf("       diferencia entre juntar A y B o no: %.1f dB, con pico %.2f\n", 20 * std::log10(d + 1e-12f), pico(x.c[0]));
	probar("juntar A y B no se escucha", d < 1e-4f && pico(x.c[0]) > .1f);
}

static void lados()
{
	for(const int t : {Chorus, Delay, Reverb, Phaser, Tremolo, Eq, Crush, Drive, Filter, Flanger})
	{
		Cadena k;
		k.preparar(48000);
		auto a = de(t, {{1, 100}});
		a.de = SoloB;
		k.ajustar(0, a);
		const auto s = correr(k, 48000, impulso);	// suena sólo A
		bool limpio = true;
		for(size_t i = 0; i < 48000; ++i)
			limpio &= s.c[0][i] == (i == 4800 ? 1.f : 0.f);
		probar((std::string(ficha(t).nombre) + " solo en B no toca A").c_str(), limpio);
	}
}

static void ecos()
{
	for(const double sr : {44100., 48000., 96000., 192000.})
	{
		Cadena k;
		k.preparar(sr);
		k.ajustar(0, de(Delay, {{0, posicionDelay(250)}, {1, 100}, {2, 50}, {3, 0}, {4, 100}}));
		const auto s = correr(k, int(sr * 1.2), impulso);
		bool bien = true;
		double antes = 1;
		for(int n = 1; n <= 4; ++n)
		{
			const size_t c = size_t(4800 + std::lround(.25 * sr) * n);
			const double e = std::sqrt(energia(s.c[0], c - 2, c + 200));
			bien &= pico(s.c[0], c - size_t(.2 * sr), c - 2) < .002f && s.c[0][c] > 0 && (n == 1 || (e / antes < .5 && e / antes > .3));
			antes = e;
		}
		probar(("los ecos caen cada 250 ms, a " + std::to_string(int(sr))).c_str(), bien && s.c[0] == s.c[1]);
	}
	Cadena k;
	k.preparar(48000);
	k.ajustar(0, de(Delay, {{0, posicionDelay(250)}, {1, 100}, {2, 50}, {3, 100}}));
	const auto s = correr(k, 48000, impulso);
	const auto en = [&](int c, int n) { return energia(s.c[c], size_t(4800 + 12000 * n - 2), size_t(4800 + 12000 * n + 300)); };
	probar("Ping Pong empieza a la izquierda y rebota", en(0, 1) > .01 && en(1, 1) < 1e-12 && en(1, 2) > .001 && en(0, 2) < 1e-12 && en(0, 3) > 1e-5 && en(1, 3) < 1e-12);

	{
		// Como una cinta: al acortar Time las repeticiones suben de tono, al alargarlo bajan, y después vuelven
		Cadena c;
		c.preparar(48000);
		auto a = de(Delay, {{0, posicionDelay(600)}, {1, 100}, {2, 0}, {3, 0}, {4, 100}});
		c.ajustar(0, a);
		const auto s = correr(c, 48000 * 6, [](int l, int, int n) { return l ? 0 : .3f * std::sin(float(n % 48000) * 1000 * 6.2831853f / 48000); }, [&](int t) {
			if(t == 1500 || t == 3000)
			{
				a.p[0] = posicionDelay(t == 1500 ? 300.f : 600.f);
				c.ajustar(0, a);
			}
		});
		const auto hz = [&](int de, int a) {
			int cruces = 0;
			for(int i = de + 1; i < a; ++i)
				cruces += (s.c[0][size_t(i - 1)] < 0) != (s.c[0][size_t(i)] < 0);
			return cruces / 2. / ((a - de) / 48000.);
		};
		const double antes = hz(80000, 96000), sube = hz(96000 + 480, 96000 + 4800), queda = hz(140000, 190000), baja = hz(192000 + 480, 192000 + 4800), vuelve = hz(260000, 280000);
		std::printf("       1000 Hz por el delay: %.0f, al acortar Time %.0f, quieto %.0f, al alargarlo %.0f, quieto %.0f\n", antes, sube, queda, baja, vuelve);
		probar("mover Time cambia el tono de las repeticiones, como una cinta", std::abs(antes - 1000) < 5 && sube > 1300 && std::abs(queda - 1000) < 5 && baja < 700 && baja > 150 && std::abs(vuelve - 1000) < 5);
	}
	{	// Time: de a 1 ms, de 10 a 2000, y el eco cae donde dice
		bool todos = true;
		float v = 0;
		for(int ms = 10; ms <= 2000; ++ms, v = mover(Delay, 0, v, 1))
			todos &= ficha(Delay).p[0].texto(v) == std::to_string(ms) + " ms";
		bool cae = true;
		for(const float ms : {10.f, 371.f, 1999.f, 2000.f})
		{
			Cadena c;
			c.preparar(48000);
			c.ajustar(0, de(Delay, {{0, posicionDelay(ms)}, {1, 100}, {2, 0}, {3, 0}, {4, 100}}));
			const auto x = correr(c, 48000 * 5 / 2, impulso);
			const size_t donde = size_t(4800 + ms * 48);
			cae &= x.c[0][donde] > .3f && pico(x.c[0], 4801, donde) == 0;
		}
		probar("Time va de 10 a 2000 ms, de a 1, y el eco cae justo", todos && v == 100 && cae);
		probar("Time arranca en 370 ms, y las perillas van de a uno", ficha(Delay).p[0].texto(ficha(Delay).p[0].inicial) == "370 ms" && mover(Reverb, 0, 45.4f, 1) == 46);
	}
	bool tempo = true;
	for(int d = 0; d < Divisiones; ++d)
		for(const double bpm : {20., 90., 133.7, 300.})
		{
			Cadena c;
			c.preparar(48000);
			c.tempo(bpm, 3);
			auto a = de(Delay, {{1, 100}, {3, 0}, {4, 100}});
			a.sync = true;
			a.div = d;
			c.ajustar(0, a);
			constexpr double P[] = {.125, 1 / 6., .25, 1 / 3., .375, .5, 2 / 3., .75, 1, 4 / 3., 1.5, 2, 3, 3, 6, 12, 12};	// Freeze, en el Delay, es la más larga
			double seg = P[d] * 60 / bpm;
			while(seg > 8) seg /= 2;
			const auto x = correr(c, int(48000 * (seg + .5)), impulso);
			const size_t caida = size_t(4800 + std::lround(seg * 48000));
			tempo &= x.c[0][caida] > .3f && pico(x.c[0], 4801, caida) == 0;
		}
	probar("Tempo sync: todas las divisiones, de 20 a 300 BPM y en 3/4", tempo);
	{	// las largas en 4/4, y que al cambiar de división mientras suena termine llegando justo
		bool largas = true, justo = true;
		for(const double bpm : {60., 90., 120.})
			for(const int d : {14, 15})
			{
				Cadena c;
				c.preparar(48000);
				c.tempo(bpm, 4);
				auto a = de(Delay, {{1, 100}, {2, 0}, {3, 0}, {4, 100}});
				a.sync = true;
				a.div = d;
				c.ajustar(0, a);
				double seg = (d == 14 ? 8 : 16) * 60 / bpm;
				if(seg > 8) seg /= 2;	// cuatro compases a 60 y 90 no entran: suenan dos
				const auto x = correr(c, int(48000 * (seg + .5)), impulso);
				const size_t caida = size_t(4800 + std::lround(seg * 48000));
				largas &= x.c[0][caida] > .3f && pico(x.c[0], 4801, caida) == 0;
			}
		probar("dos compases enteros a 60, 90 y 120 BPM; cuatro, a 120, y mas lento la mitad", largas);
		for(const double sr : {48000., 192000.})
		{
			Cadena c;
			c.preparar(sr);
			c.tempo(60, 4);
			auto a = de(Delay, {{1, 100}, {2, 0}, {3, 0}, {4, 100}});
			a.sync = true;
			a.div = 12;	// 3 segundos
			c.ajustar(0, a);
			const auto suena = [&](int l, int, int n) { return l ? 0.f : .1f * std::sin(float(n % 4800) * .13089969f); };
			correr(c, int(sr / 4), suena);
			a.div = 13;	// 4
			c.ajustar(0, a);
			correr(c, int(sr * 3), suena);
			c.callar();
			const auto x = correr(c, int(sr * 4.5), impulso);
			const size_t caida = size_t(4800 + std::lround(4 * sr));
			justo &= x.c[0][caida] > .3f && pico(x.c[0], 4801, caida) == 0;
		}
		probar("cambiar de division mientras suena: el eco nuevo cae justo", justo);
		Cadena c;
		c.preparar(48000);
		c.tempo(60, 4);
		auto a = de(Delay, {{1, 100}, {2, 10}, {3, 0}, {4, 100}});
		a.sync = true;
		a.div = 14;
		c.ajustar(0, a);
		const double dura = c.cola();
		const auto x = correr(c, int(48000 * (dura + 1)), impulso);
		std::printf("       cola de un Delay de 8 s con Feedback 10: avisa %.0f s\n", dura);
		probar("la cola avisada alcanza para un Delay de 8 segundos", dura > 16 && dura < 60 && pico(x.c[0], size_t(4800 + 48000 * dura)) < 1e-3f && pico(x.c[0], 48000 * 15, 48000 * 17) > 1e-3f);
	}
	{
		bool queda = true;
		for(const int t : {Chorus, Phaser, Flanger, Tremolo})
		{
			Cadena c;
			c.preparar(48000);
			auto a = de(t, {{0, 60}});
			a.sync = true; a.div = 5;
			c.ajustar(0, a);
			correr(c, 20000, impulso);
			const float f = c.fase(0);
			a.div = Congela;
			c.ajustar(0, a);
			correr(c, 20000, impulso);
			const float g = c.fase(0);
			a.div = 5;
			c.ajustar(0, a);
			correr(c, 20000, impulso);
			queda &= f > 0 && f == g && c.fase(0) != g;
		}
		probar("Freeze deja la onda quieta donde estaba, y al sacarlo sigue", queda);
		bool orden = true;
		for(int d = 1; d < Congela; ++d)
			orden &= pulsos(d, 4) > pulsos(d - 1, 4);
		probar("las divisiones van de la mas corta a la mas larga", orden);
	}
}

static void cola()
{
	std::printf("       reverb, segundos hasta bajar 60 dB:\n");
	bool bien = true;
	double largoAntes = 0;
	for(const float d : {0.f, 25.f, 45.f, 75.f, 100.f})
	{
		std::printf("       pide %s:", ficha(Reverb).p[0].texto(d).c_str());
		const double pide = .3 * std::pow(40., d / 100);
		double mide[4] = {};
		int m = 0;
		for(const double sr : {44100., 48000., 96000., 192000.})
		{
			Cadena k;
			k.preparar(sr);
			k.ajustar(0, de(Reverb, {{0, d}, {1, 100}, {3, 0}, {4, 100}}));
			const auto s = correr(k, int(sr * std::max(1.2, pide * 1.3)), impulso);
			// Schroeder: la energía que falta por sonar. De -5 a -35 dB, y se duplica.
			std::vector<double> falta(s.c[0].size() / 256);
			double suma = 0;
			for(size_t i = falta.size(); i--;)
				falta[i] = suma += energia(s.c[0], i * 256, i * 256 + 256);
			const auto cae = [&](double db) { return double(std::find_if(falta.begin(), falta.end(), [&](double x) { return x < falta[0] * std::pow(10., db / 10); }) - falta.begin()) * 256 / sr; };
			mide[m] = 2 * (cae(-35) - cae(-5));
			std::printf(" %.2f", mide[m++]);
		}
		std::printf("\n");
		for(const double x : mide)
			bien &= std::abs(x / mide[1] - 1) < .12 && std::abs(x / pide - 1) < .25;
		bien &= mide[1] > largoAntes;
		largoAntes = mide[1];
	}
	probar("Decay dura lo que dice, igual en cualquier frecuencia", bien);

	// El volumen del efecto, con ruido: ni se pierde ni tapa
	std::mt19937 r(3);
	std::normal_distribution<float> azar(0, .1f);
	std::vector<float> ruido(48000 * 8);
	for(auto& v : ruido) v = azar(r);
	for(const int t : {Chorus, Delay, Reverb, Phaser, Flanger})
	{
		const auto nivel = [&](std::initializer_list<std::pair<int, float>> c) {
			Cadena k;
			k.preparar(48000);
			k.ajustar(0, de(t, c));
			const auto s = correr(k, 48000 * 8, [&](int l, int, int n) { return l ? 0 : ruido[size_t(n)]; });
			const double e = energia(s.c[0], 48000 * 4, 48000 * 8) + energia(s.c[1], 48000 * 4, 48000 * 8), x = 2 * energia(ruido, 48000 * 4, 48000 * 8);
			return 10 * std::log10(e / x);
		};
		const double normal = nivel({}), todo = nivel({{1, 100}}), nada = nivel({{1, 0}});
		std::printf("       %s, contra el sonido sin efecto: como viene %+.1f dB, Mix 100 %+.1f dB, Mix 0 %+.1f dB\n", ficha(t).nombre, normal, todo, nada);
		// El Phaser al máximo pierde 3 dB con ruido: es lo que se lleva el hueco cuando lo seco y lo corrido llegan parejos
		if(t == Phaser || t == Flanger)
		{
			double peor = 0;
			const auto enGraves = [&](float fb) {	// un seno de 60 Hz, quieto
				Cadena k;
				k.preparar(48000);
				k.ajustar(0, de(t, {{1, 100}, {2, 0}, {3, fb}}));
				const auto seno = [](int n) { return float(.2 * std::sin(n * 2 * 3.14159265358979 * 60 / 48000)); };
				const auto s = correr(k, 48000 * 3, [&](int l, int, int n) { return l ? 0 : seno(n); });
				double x = 0;
				for(int n = 48000; n < 48000 * 3; ++n) x += double(seno(n)) * seno(n);
				return 10 * std::log10(energia(s.c[1], 48000, 48000 * 3) / x);
			};
			for(const float fb : {0.f, 25.f, 49.f, 50.f, 75.f, 100.f})
			{
				const double n = nivel({{1, 100}, {3, fb}}), graves = enGraves(fb);
				std::printf("       Feedback %+.0f: %+.1f dB; en 60 Hz %+.1f\n", vueltas(fb) * 100, n, graves);
				if(fb < 50)
					peor = std::max(peor, std::max(std::abs(n - nivel({{1, 100}, {3, 100 - fb}})), std::abs(graves - enGraves(100 - fb))));
			}
			probar("Feedback negativo suena parecido de fuerte que el positivo, y no se lleva los graves", peor < 6);
		}
		probar("no cambia mucho el volumen, y con Mix en 0 no se nota", std::abs(normal) < (t == Phaser ? 3.5 : 3) && std::abs(todo) < 8 && std::abs(nada) < .01);
	}
}

static void coro()
{
	const auto hace = [](float ancho, float mezcla, float prof) {
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Chorus, {{1, mezcla}, {2, prof}, {3, ancho}, {4, 100}}));
		return correr(k, 48000 * 3, [](int l, int, int n) { return l ? 0 : .5f * std::sin(float(n % 48000) * 440 * 6.2831853f / 48000); });
	};
	const auto mono = hace(0, 50, 40), abierto = hace(100, 50, 40), quieto = hace(100, 100, 0);
	probar("Width en 0 es mono, y en 100 abre", mono.c[0] == mono.c[1] && distancia(abierto.c[0], abierto.c[1]) > .05f);
	probar("con Depth en 0 no se mueve", std::abs(pico(quieto.c[0], 48000, 96000) - pico(quieto.c[0], 96000, 144000)) < .001f);
	float alto = 0, bajo = 9;
	for(size_t i = 48000; i < 144000; i += 480)
	{
		const float p = pico(abierto.c[0], i, i + 480);
		alto = std::max(alto, p);
		bajo = std::min(bajo, p);
	}
	probar("y con Depth el sonido respira", alto > bajo * 1.3f);

	// Ninguna nota queda hundida: con las tres copias a la misma distancia se borraban siempre A#3, E4, G#4 y C5
	for(const float sr : {44100.f, 48000.f, 96000.f})
	{
		std::vector<double> nivel;
		for(int nota = 36; nota <= 84; ++nota)
		{
			const double paso = 440 * std::pow(2, (nota - 69) / 12.) / sr * 2 * 3.14159265358979;
			Cadena k;
			k.preparar(sr);
			k.ajustar(0, de(Chorus));
			const auto s = correr(k, int(sr) * 3, [&](int l, int, int n) { return l ? 0.f : float(.3 * std::sin(n * paso)); });
			nivel.push_back(10 * std::log10(energia(s.c[0], size_t(sr), size_t(sr) * 3) + energia(s.c[1], size_t(sr), size_t(sr) * 3)));
		}
		auto orden = nivel;
		std::sort(orden.begin(), orden.end());
		const double cae = orden[orden.size() / 2] - orden[0];
		const auto peor = std::min_element(nivel.begin(), nivel.end()) - nivel.begin() + 36;
		std::printf("       a %.0f Hz, la nota mas baja es la %d: %.1f dB bajo la del medio\n", sr, int(peor), cae);
		probar("no hunde siempre las mismas notas", cae < 6);
	}
}

static void nuevos()
{
	const auto seno = [](float hz, float nivel = .3f) { return [=](int l, int, int n) { return l ? 0.f : nivel * std::sin(float(n % 48000) * hz * 6.2831853f / 48000); }; };
	const auto rms = [](const std::vector<float>& v, size_t de, size_t a) { return std::sqrt(energia(v, de, a) / double(a - de)); };
	const auto ganancia = [&](int tipo, std::initializer_list<std::pair<int, float>> c, float hz) {
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(tipo, c));
		const auto s = correr(k, 48000, seno(hz));
		return 20 * std::log10(rms(s.c[0], 24000, 48000) / (.3 / std::sqrt(2.)));
	};
	// Phaser quieto: con Mix al máximo, los seis pasos dejan un hueco justo en Center, con y sin feedback
	const float c1k = float(100 * std::log(10.) / std::log(80.));	// Center en 1 kHz
	const double hueco = ganancia(Phaser, {{2, 0}, {3, 50}, {4, c1k}}, 1000), lejos = ganancia(Phaser, {{2, 0}, {3, 50}, {4, c1k}}, 2500), seco = ganancia(Phaser, {{1, 0}}, 1000);
	std::printf("       Phaser en 1 kHz: %.1f dB; en 2,5 kHz: %.1f dB; con Mix 0: %.2f dB\n", hueco, lejos, seco);
	const double conFb = ganancia(Phaser, {{2, 0}, {3, 90}, {4, c1k}}, 1000), medio = ganancia(Phaser, {{1, 50}, {2, 0}, {3, 50}, {4, c1k}}, 1000);
	std::printf("       con Feedback 80: %.1f dB; con Mix 50: %.1f dB\n", conFb, medio);
	probar("Phaser: hace un hueco en Center, y con Mix 0 no toca nada", hueco < -30 && conFb < -30 && medio > hueco + 6 && medio < -3 && lejos > -6 && std::abs(seco) < .01);
	{
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Phaser, {{0, 60}, {3, 100}}));	// feedback al máximo
		const auto s = correr(k, 48000 * 10, [](int, int c, int n) { return float((n * 7919 + c * 13) % 1000) / 1000 - .5f; });
		probar("Phaser: con feedback al maximo no se escapa", pico(s.c[0]) < 20);
	}
	// Stereo del Phaser: en 0 es el de antes, los dos canales iguales; al abrirlo se corre sólo el izquierdo
	{
		const auto con = [](float stereo, int donde) {
			Cadena k;
			k.preparar(48000);
			auto a = de(Phaser, {{0, 60}, {2, 80}, {5, stereo}});
			a.de = donde;
			k.ajustar(0, a);
			return correr(k, 48000 * 2, [](int, int, int n) { return float((n * 7919) % 1000) / 2000 - .25f; });
		};
		const auto parecido = [](const auto& s) {	// 1: iguales; menos, más abierto
			double lr = 0;
			for(size_t i = 9600; i < s.c[0].size(); ++i)
				lr += double(s.c[0][i]) * s.c[1][i];
			return lr / std::sqrt(energia(s.c[0], 9600, s.c[0].size()) * energia(s.c[1], 9600, s.c[1].size()));
		};
		const auto cero = con(0, Ambos), medio = con(50, Ambos), todo = con(100, Ambos), solo = con(100, SoloA);
		std::printf("       Phaser, parecido entre L y R: Stereo 0 %.3f, 50 %.3f, 100 %.3f\n", parecido(cero), parecido(medio), parecido(todo));
		probar("Phaser: Stereo en 0 deja los dos canales iguales, y al subirlo se abren", cero.c[0] == cero.c[1] && parecido(medio) < .97 && parecido(todo) < parecido(medio));
		probar("Phaser: el canal derecho no cambia con Stereo, y anda tambien en un solo lado", medio.c[1] == cero.c[1] && todo.c[1] == cero.c[1] && parecido(solo) < .99);
		const double dif = 10 * std::log10((energia(todo.c[0], 9600, 96000) + energia(todo.c[1], 9600, 96000)) / (energia(cero.c[0], 9600, 96000) + energia(cero.c[1], 9600, 96000)));
		probar("Phaser: abrirlo no cambia el volumen", std::abs(dif) < .5);
	}
	probar("Chorus: arranca como lo dejo Gary", ficha(Chorus).p[0].texto(ficha(Chorus).p[0].inicial) == "1.0 Hz" && ficha(Chorus).p[1].inicial == 40 && ficha(Chorus).p[2].inicial == 36
		&& ficha(Chorus).p[3].inicial == 43 && ficha(Chorus).p[4].texto(ficha(Chorus).p[4].inicial) == "9.8 kHz");
	// Tremolo: cuánto baja, a qué velocidad y Stereo
	{
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Tremolo, {{0, 0}, {1, 100}, {3, 0}}));	// 0,05 Hz: una vuelta en 20 s
		const auto s = correr(k, 48000 * 20, [](int l, int, int) { return l ? 0.f : .5f; });
		const float alto = pico(s.c[0], 0, 48000 * 20), bajo = *std::min_element(s.c[0].begin(), s.c[0].end());
		probar("Tremolo con Depth al maximo va de todo a nada", alto > .499f && bajo < .001f && s.c[0] == s.c[1]);
	}
	{
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Tremolo, {{1, 100}}));
		const auto s = correr(k, 48000 * 4, [](int l, int, int) { return l ? 0.f : .5f; });
		int vueltas = 0;
		for(size_t i = 48001; i < s.c[1].size(); ++i)
			vueltas += s.c[1][i - 1] > .25f && s.c[1][i] <= .25f;
		double contra = 0;
		for(size_t i = 48000; i < s.c[1].size(); ++i)
			contra += (s.c[0][i] - .25) * (s.c[1][i] - .25);
		const double hz = .05 * std::pow(200., .86);	// Rate como viene
		std::printf("       Tremolo: pide %.2f Hz, mide %.2f; con Stereo los lados van %s\n", hz, vueltas / 3., contra < 0 ? "al reves" : "juntos");
		probar("Tremolo: la velocidad de Rate, y Stereo pone la izquierda al reves", std::abs(vueltas / 3. - hz) < .4 && contra < 0);
	}
	// EQ
	const double plano = ganancia(Eq, {{0, 50}, {1, 50}, {2, 50}}, 1000), graves = ganancia(Eq, {{0, 100}, {1, 50}, {2, 50}}, 40),
		 agudos = ganancia(Eq, {{0, 50}, {1, 100}, {2, 50}}, 15000), medios = ganancia(Eq, {{0, 50}, {1, 50}, {2, 0}, {3, 50}}, float(std::sqrt(200 * 6000.))),
		 nivel = ganancia(Eq, {{0, 50}, {1, 50}, {2, 50}, {4, 100}}, 1000);
	std::printf("       EQ: plano %.2f dB; Low +15 en 40 Hz: %.1f; High +15 en 15 kHz: %.1f; Mid -15 en su frecuencia: %.1f; Level +12: %.1f\n", plano, graves, agudos, medios, nivel);
	probar("EQ: cada banda sube o baja lo que dice", std::abs(plano) < .05 && std::abs(graves - 15) < 1.5 && std::abs(agudos - 15) < 1.5 && std::abs(medios + 15) < 1 && std::abs(nivel - 12) < .05);
	{	// recién puesto no cambia el sonido
		double peor = 0;
		for(const float hz : {40.f, 200.f, 1000.f, 5000.f, 15000.f})
			peor = std::max(peor, std::abs(ganancia(Eq, {}, hz)));
		std::printf("       EQ recien puesto: %.4f dB\n", peor);
		probar("EQ: empieza en cero, sin cambiar nada", peor < .01);
	}
	// Mid Q: la altura no cambia, el ancho sí. A los costados de la campana, contra la cuenta analógica
	{
		const float c = float(std::sqrt(200 * 6000.));
		const auto q = [](double x) { return float(100 * std::log(x / .3) / std::log(60.)); };
		bool bien = ficha(Eq).p[5].texto(ficha(Eq).p[5].inicial) == "1.00" && ficha(Eq).p[5].texto(100) == "18.0" && ficha(Eq).p[5].texto(0) == "0.30";
		for(const double Q : {.3, 1., 5., 18.})
		{
			const double medio = ganancia(Eq, {{0, 50}, {1, 50}, {2, 100}, {3, 50}, {5, q(Q)}}, c), lado = ganancia(Eq, {{0, 50}, {1, 50}, {2, 100}, {3, 50}, {5, q(Q)}}, c * 1.25f);
			const double A = std::pow(10., 15 / 40.), f = 1.25, a = std::pow(1 - f * f, 2), debe = 10 * std::log10((a + std::pow(f * A / Q, 2)) / (a + std::pow(f / A / Q, 2)));
			std::printf("       Mid Q %.1f: en el centro %.1f dB; un cuarto mas arriba %.1f, tiene que dar %.1f\n", Q, medio, lado, debe);
			bien &= std::abs(medio - 15) < .3 && std::abs(lado - debe) < .3;
		}
		probar("EQ: Mid Q angosta la campana sin cambiar su altura", bien);
		// Con la modulación: Q, frecuencia y ganancia de punta a punta en cada tramo
		float p = 0;
		for(const int mueve : {1, 2, 4, 7})
		{
			Cadena k; k.preparar(48000);
			auto a = de(Eq, {{0, 50}, {1, 50}, {2, 100}, {5, 100}});
			a.directo = true;
			std::mt19937 r(9);
			const auto s = correr(k, 48000 * 4, seno(c, .25f), [&](int) {
				if(mueve & 1) a.p[5] = float(r() % 101);
				if(mueve & 2) a.p[3] = float(r() % 101);
				if(mueve & 4) a.p[2] = float(r() % 101);
				k.ajustar(0, a);
			});
			std::printf("       moviendo %d: pico %.2f\n", mueve, pico(s.c[0]));
			p = std::max(p, pico(s.c[0]));
		}
		probar("EQ: modular Q, frecuencia y ganancia a fondo no lo dispara", p < 4);
	}
	// Flanger quieto: con 500 Hz en Center lo demorado llega 2 ms y una muestra después
	{
		const float c500 = float(100 * std::log(500 / 60.) / std::log(4000 / 60.));
		const double vuelta = 48000 / 97.;
		const auto g = [&](float fb, double hz) { return ganancia(Flanger, {{1, 100}, {2, 0}, {3, 50 + fb / 2}, {4, c500}}, float(std::lround(hz))); };
		const double hueco = g(0, vuelta * 2.5), pico0 = g(0, vuelta * 3), pico80 = g(80, vuelta * 3), seco = ganancia(Flanger, {{1, 0}}, 1000);
		std::printf("       Flanger: hueco %.1f dB, cresta %.1f; con Feedback 80, cresta %.1f; con Mix 0 %.2f\n", hueco, pico0, pico80, seco);
		probar("Flanger: hace un peine en Center, y con Mix 0 no toca nada", hueco < -25 && std::abs(pico0 - 3) < .3 && pico80 > pico0 + 3 && std::abs(seco) < .01);
		bool crece = true;	// de la cresta al hueco, cada vez más: el máximo está en 100
		for(const float fb : {0.f, 25.f, 50.f, 80.f, 100.f, -2.f, -25.f, -50.f, -80.f, -100.f})
		{
			double antes = -1;
			std::printf("       Feedback %3.0f, de la cresta al hueco con Mix 25, 50, 75 y 100:", fb);
			for(const float mix : {25.f, 50.f, 75.f, 100.f})
			{
				const auto h = [&](double hz) { return ganancia(Flanger, {{1, mix}, {2, 0}, {3, 50 + fb / 2}, {4, c500}}, float(std::lround(hz))); };
				const double d = (h(vuelta * 6) - h(vuelta * 5.5)) * (fb < 0 ? -1 : 1);	// negativo: las crestas, donde estaban los huecos
				crece &= d > antes + 1;
				antes = d;
				std::printf(" %.1f", d);
			}
			std::printf(" dB\n");
			crece &= antes > (fb < 0 ? 15 : 20);
		}
		probar("Flanger: el efecto crece con Mix hasta 100, con cualquier Feedback", crece);
		const auto con = [](float stereo, float fb, float centro, float rate) {
			Cadena k; k.preparar(48000);
			k.ajustar(0, de(Flanger, {{0, rate}, {1, 100}, {2, 100}, {3, 50 + fb / 2}, {4, centro}, {5, stereo}}));
			return correr(k, 48000 * 6, [](int, int, int n) { return float((n * 7919) % 1000) / 2000 - .25f; });
		};
		const auto cero = con(0, 50, 34, 60), todo = con(100, 50, 34, 60);
		probar("Flanger: Stereo en 0 deja los dos canales iguales, y mueve solo el izquierdo", cero.c[0] == cero.c[1] && todo.c[1] == cero.c[1] && distancia(todo.c[0], todo.c[1]) > .1f);
		float p = 0;
		for(const float centro : {0.f, 34.f, 100.f}) for(const float rate : {0.f, 60.f, 100.f}) for(const float fb : {100.f, -100.f}) p = std::max(p, pico(con(50, fb, centro, rate).c[0]));
		std::printf("       Flanger con feedback al maximo: pico %.2f\n", p);
		probar("Flanger: con feedback al maximo no se escapa", p < 6);
	}
	// Crush
	const auto error = [&](float b, float r) {
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Crush, {{0, b}, {2, r}}));
		const auto s = correr(k, 48000, seno(441));
		std::vector<float> d(s.c[0].size());
		for(size_t i = 0; i < d.size(); ++i)
			d[i] = s.c[0][i] - seno(441)(0, 0, int(i));
		return rms(d, 24000, 48000);
	};
	const double e16 = error(100, 100), e4 = error(0, 100);
	const auto cambiosCon = [&](float rate) {
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Crush, {{0, 100}, {2, rate}}));
		const auto s = correr(k, 48000, seno(441));
		int n = 0;
		for(size_t i = 24001; i < 48000; ++i)
			n += std::abs(s.c[0][i] - s.c[0][i - 1]) > 1e-6f;	// sin contar el redondeo
		return n;
	};
	const int cambios = cambiosCon(float(100 * std::log(1000 / 30.) / std::log(1600.))), lento = cambiosCon(0);	// 1 kHz y 30 Hz
	std::printf("       Crush: error con 16 bits %.6f, con 4 bits %.3f; en medio segundo cambia %d veces a 1 kHz y %d a 30 Hz\n", e16, e4, cambios, lento);
	probar("Crush: Bits y Rate hacen lo que dicen, desde 30 Hz", e16 < 3e-5 && e4 > .02 && std::abs(cambios - 500) < 3 && std::abs(lento - 15) < 2);
	probar("los rangos: Tone de Drive desde 300 Hz, Rate de Crush desde 30 Hz, y los demas Tone como estaban", ficha(Drive).p[3].texto(0) == "300 Hz" && ficha(Drive).p[3].texto(100) == "18.0 kHz"
		&& ficha(Crush).p[2].texto(0) == "30.0 Hz" && ficha(Crush).p[2].texto(100) == "48.0 kHz" && ficha(Chorus).p[4].texto(0) == "500 Hz");
}

static void deSurge()
{
	const auto seno = [](float hz, float nivel = .3f) { return [=](int l, int, int n) { return l ? 0.f : nivel * std::sin(float(n % 48000) * hz * 6.2831853f / 48000); }; };
	const auto rms = [](const std::vector<float>& v, size_t de, size_t a) { return std::sqrt(energia(v, de, a) / double(a - de)); };
	const auto ganancia = [&](int tipo, std::initializer_list<std::pair<int, float>> c, float hz) {
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(tipo, c));
		const auto s = correr(k, 48000, seno(hz));
		return 20 * std::log10(rms(s.c[0], 24000, 48000) / (.3 / std::sqrt(2.)));
	};
	const float c1k = float(100 * std::log(50.) / std::log(1000.));	// Cutoff en 1 kHz
	const auto tipo = [](int i) { return valorOpcion(i, surge::Filtros); };
	const double lpBajo = ganancia(Filter, {{0, c1k}, {1, 0}, {2, tipo(0)}}, 100), lpAlto = ganancia(Filter, {{0, c1k}, {1, 0}, {2, tipo(0)}}, 8000),
		 hpBajo = ganancia(Filter, {{0, c1k}, {1, 0}, {2, tipo(7)}}, 100), hpAlto = ganancia(Filter, {{0, c1k}, {1, 0}, {2, tipo(7)}}, 8000);
	std::printf("       Filter en 1 kHz: LP 12 deja 100 Hz a %.1f dB y 8 kHz a %.1f; HP 24, 100 Hz a %.1f y 8 kHz a %.1f\n", lpBajo, lpAlto, hpBajo, hpAlto);
	probar("Filter: el pasabajos y el pasaaltos cortan donde dice Cutoff", std::abs(lpBajo) < 1.5 && lpAlto < -25 && hpBajo < -40 && std::abs(hpAlto) < 1.5);
	{
		const auto l = [&](float v) { return ganancia(Filter, {{0, c1k}, {1, 0}, {2, tipo(0)}, {4, v}}, 100) - lpBajo; };
		probar("Level del Filter va de -24 a +6 dB, y arranca en 0", std::abs(l(0) + 24) < .05 && std::abs(l(100) - 6) < .05 && std::abs(l(ficha(Filter).p[4].inicial)) < .01 && ficha(Filter).p[4].texto(80) == "0 dB");
	}
	float db[60];
	respuestaFiltro(0, c1k, 0, 60, db);
	std::printf("       dibujo del LP 12 en 1 kHz: %.1f dB en 20 Hz, %.1f en 1 kHz, %.1f en 20 kHz\n", db[0], db[34], db[59]);
	probar("el dibujo del filtro sale del filtro de verdad", std::abs(db[0]) < 1 && db[59] < -40);

	// El BP de 24 dB: deja pasar el medio y corta el doble que el de 12 a cada lado
	{
		const auto bp = [&](int t, float hz) { return ganancia(Filter, {{0, c1k}, {1, 0}, {2, tipo(t)}}, hz); };
		const double m12 = bp(8, 1000), m24 = bp(9, 1000), b12 = bp(8, 100) - m12, b24 = bp(9, 100) - m24, a12 = bp(8, 8000) - m12, a24 = bp(9, 8000) - m24;
		std::printf("       BP 12 en 1 kHz: %.1f dB; 100 Hz %.1f abajo y 8 kHz %.1f. BP 24: %.1f dB; %.1f y %.1f\n", m12, b12, a12, m24, b24, a24);
		probar("Filter: el BP de 24 dB corta el doble que el de 12", std::string(surge::NombreFiltro[9]) == "BP 24 dB" && m24 > -12 && std::abs(b24 / b12 - 2) < .25 && std::abs(a24 / a12 - 2) < .25);
	}

	// Los trece, con Resonance al máximo, en las puntas de Cutoff y a cualquier frecuencia: nada se dispara
	bool calmos = true;
	float peor = 0;
	for(const double sr : {44100., 48000., 96000., 192000.})
		for(int t = 0; t < surge::Filtros; ++t)
			for(const float c : {0.f, 50.f, 100.f})
			{
				Cadena k;
				k.preparar(sr);
				k.ajustar(0, de(Filter, {{0, c}, {1, 100}, {2, tipo(t)}}));
				const auto s = correr(k, int(sr), [](int l, int ch, int n) { return l ? 0.f : float(((n * 7919 + ch * 31) % 2001) - 1000) / 2000; });
				const float p = std::max(pico(s.c[0]), pico(s.c[1]));
				peor = std::max(peor, p);
				if(!(p < 30))
				{
					std::printf("       %s, Cutoff %.0f, a %.0f: pico %.1f\n", surge::NombreFiltro[t], c, sr, p);
					calmos = false;
				}
			}
	std::printf("       el pico mas alto de los trece filtros con Resonance al maximo: %.1f\n", peor);
	probar("Filter: ninguno de los trece se dispara con Resonance al maximo", calmos);

	// Drive
	const double seco = ganancia(Drive, {{1, 0}}, 441), suave = ganancia(Drive, {{0, 0}, {2, 0}}, 441), nivel = ganancia(Drive, {{0, 0}, {2, 0}, {4, 100}}, 441), bajo = ganancia(Drive, {{0, 0}, {2, 0}, {4, 0}}, 441);
	std::printf("       Drive: con Mix 0 %.2f dB; Soft sin Drive %.2f dB; con Level +16, %.2f dB; con Level -24, %.2f dB\n", seco, suave, nivel, bajo);
	probar("Drive: con Mix 0 no toca nada, y Level suma lo que dice", std::abs(seco) < .01 && std::abs(nivel - suave - 16) < .1 && std::abs(bajo - suave + 24) < .1);
	bool formas = true;
	for(int f = 0; f < surge::Formas; ++f)
	{
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(Drive, {{0, 100}, {2, valorOpcion(f, surge::Formas)}}));
		const auto s = correr(k, 48000, seno(441, .9f));
		const float p = pico(s.c[0], 24000);
		formas &= p > .05f && p < 3;
		float y[64];
		curvaDrive(f, 100, 64, y);
		float mayor = 0;
		for(const float v : y)
			mayor = std::isfinite(v) ? std::max(mayor, std::abs(v)) : 99;
		formas &= mayor < 2.5f;
		if(!(p > .05f && p < 3 && mayor < 2.5f))
			std::printf("       %s: pico %.2f, curva hasta %.2f\n", surge::NombreForma[f], p, mayor);
	}
	probar("Drive: las doce formas suenan, y con Drive al maximo no se van de nivel", formas);
	// El volumen, al subir Drive: crece, pero menos.
	bool suave2 = true;
	for(int f = 0; f < surge::Formas; ++f)
	{
		const float t = valorOpcion(f, surge::Formas);
		const auto g = [&](float d) { return ganancia(Drive, {{0, d}, {2, t}, {3, 100}}, 220) ; };
		const double g0 = g(0), g25 = g(25), g50 = g(50), g75 = g(75), g100 = g(100);
		std::printf("       %-12s con Drive 0, 25, 50, 75 y 100: %+.1f %+.1f %+.1f %+.1f %+.1f dB; compensa %.1f, %.1f y %.1f\n", surge::NombreForma[f], g0, g25, g50, g75, g100, compensaDrive(f, 25), compensaDrive(f, 50), compensaDrive(f, 100));
		suave2 &= std::max({g25, g50, g75, g100}) - g0 < 9 && std::min({g25, g50, g75, g100}) - g0 > -4;
	}
	probar("Drive: subirlo no dispara el volumen, con ninguna forma", suave2);
	// Low Cut del Delay: saca graves de las repeticiones y no de lo seco
	{
		const auto eco = [&](float corte, float hz, float mix = 100) { return ganancia(Delay, {{0, posicionDelay(50)}, {1, mix}, {2, 0}, {3, 0}, {4, 100}, {5, corte}}, hz); };
		const float c1 = float(100 * std::log(50.) / std::log(400.));	// 1 kHz
		const double off = eco(0, 100), b = eco(c1, 100), m = eco(c1, 1000), a = eco(c1, 8000) - eco(0, 8000), s = eco(100, 100, 0);
		std::printf("       Low Cut en %s: 100 Hz %.1f dB, 1 kHz %.1f, 8 kHz %.1f; en Off, 100 Hz %.2f; lo seco %.2f\n", ficha(Delay).p[5].texto(c1).c_str(), b, m, a, off, s);
		probar("Low Cut corta 12 dB por octava lo repetido, y en Off no toca nada", std::abs(b + 40) < 1 && std::abs(m + 3) < .5 && std::abs(a) < .3 && std::abs(off) < .1 && std::abs(s) < .01 && ficha(Delay).p[5].texto(0) == "Off");
	}
	// El mismo en Chorus y Reverb: con ruido, cuánto queda de cada banda contra Off. Lo seco no se toca, y nada se dispara al moverla
	for(const int t : {Chorus, Reverb})
	{
		std::mt19937 r(4);
		std::vector<float> ruido(48000 * 4);
		for(auto& v : ruido) v = float(r() % 20001) / 1e5f - .1f;
		const auto con = [&](float corte, float mix) {
			Cadena k; k.preparar(48000);
			k.ajustar(0, de(t, {{1, mix}, {4, 100}, {5, corte}}));
			return correr(k, 48000 * 4, [&](int l, int, int n) { return l ? 0.f : ruido[size_t(n) % ruido.size()]; });
		};
		const auto banda = [](const Sonido& s, double hz) {	// energía alrededor de hz
			double e = 0;
			for(int d = -20; d <= 20; ++d)
			{
				std::complex<double> z = 0, w = std::polar(1., -2 * 3.14159265358979 * hz * (1 + d * .004) / 48000), p = 1;
				for(size_t i = 48000; i < 48000 * 4; ++i, p *= w) z += double(s.c[0][i]) * (.5 - .5 * std::cos(2 * 3.14159265358979 * double(i - 48000) / 144000)) * p;	// con ventana: si no, lo agudo se cuela en lo grave
				e += std::norm(z);
			}
			return 10 * std::log10(e);
		};
		const float c1 = float(100 * std::log(50.) / std::log(400.));	// 1 kHz
		const auto off = con(0, 100), x = con(c1, 100), seco0 = con(0, 0), seco1 = con(100, 0);
		const double b = banda(x, 100) - banda(off, 100), m = banda(x, 1000) - banda(off, 1000), a = banda(x, 8000) - banda(off, 8000);
		std::printf("       Low Cut de %s en 1 kHz: 100 Hz %.1f dB, 1 kHz %.1f, 8 kHz %.1f\n", ficha(t).nombre, b, m, a);
		Cadena k; k.preparar(48000);
		auto aj = de(t, {{1, 100}, {4, 100}});
		const auto movida = correr(k, 48000 * 4, [&](int l, int, int n) { return l ? 0.f : ruido[size_t(n) % ruido.size()]; }, [&](int) { aj.p[5] = float(r() % 101); k.ajustar(0, aj); });
		probar("su Low Cut corta 12 dB por octava, no toca lo seco y aguanta que lo muevan", std::abs(b + 40) < 1.5 && std::abs(m + 3) < 1 && std::abs(a) < .3 && distancia(seco0.c[0], seco1.c[0]) == 0 && pico(movida.c[0]) < 1.5f * pico(off.c[0]) && ficha(t).p[5].texto(0) == "Off");
	}
	// Modulación directa: a 100 Hz, los volúmenes llegan casi enteros
	for(const auto& [t, p] : {std::pair{int(Drive), 4}, {int(Crush), 3}, {int(Eq), 4}, {int(Compressor), int(comp::Nivel)}, {int(Tremolo), 1}})
	{
		const auto vaiven = [&](bool directo, int quieta) {	// dB entre lo más fuerte y lo más suave; quieta: 1 y 2, parada en cada punta
			Cadena k; k.preparar(48000);
			auto a = t == Drive ? de(t, {{0, 0}}) : t == Tremolo ? de(t, {{0, 100}, {2, 75}, {3, 0}}) : de(t);
			a.modo = comp::Una;
			a.directo = directo;
			int n = 0;
			const auto s = correr(k, 48000, seno(4000, .02f), [&](int) {
				a.p[size_t(p)] = 50 + 30 * (quieta ? (quieta == 1 ? 1.f : -1.f) : float(std::sin(2 * 3.14159265358979 * 100 * n * Tramo / 48000.)));
				++n;
				k.ajustar(0, a);
			});
			float hay = 0, menos = 9;
			for(size_t i = 24000; i + 12 < 48000; i += 6)
			{
				const float x = pico(s.c[0], i, i + 12);
				hay = std::max(hay, x);
				menos = std::min(menos, x);
			}
			return std::pair{20 * std::log10(hay), 20 * std::log10(menos)};
		};
		const auto si = vaiven(true, 0), no = vaiven(false, 0), arriba = vaiven(true, 1), abajo = vaiven(true, 2);
		const float ideal = t == Tremolo ? std::max(arriba.first, abajo.first) - std::min(arriba.second, abajo.second) : std::abs(arriba.first - abajo.first);
		const float da = si.first - si.second, antes = no.first - no.second;
		std::printf("       %s, %s a 100 Hz: se mueve %.1f dB, ideal %.1f; antes %.1f\n", ficha(t).nombre, ficha(t).p[size_t(p)].rotulo, da, ideal, antes);
		probar("la modulacion a 100 Hz llega casi entera", t == Tremolo ? da > antes : da > .85f * ideal && da < 1.15f * ideal);
	}
	// Cada perilla de cada efecto a saltos en cada tramo, lo peor que puede hacer un RND: nada se rompe ni se dispara
	{
		bool bien = true, igual = true;
		for(int t = 1; t < Tipos; ++t)
			for(int p = 0; p < Perillas; ++p)
			{
				if(!ficha(t).p[size_t(p)].rotulo || ficha(t).p[size_t(p)].opciones)
					continue;
				const auto corre = [&](bool directo, float quieta = -1) {
					Cadena k; k.preparar(48000);
					auto a = de(t);
					a.directo = directo;
					std::mt19937 r(7);
					return correr(k, 48000, seno(300, .2f), [&](int) { a.p[size_t(p)] = quieta < 0 ? float(r() % 101) : quieta; k.ajustar(0, a); });
				};
				const auto si = corre(true), no = corre(false);
				const float x = pico(si.c[0]);
				float y = pico(no.c[0]);	// contra la misma perilla suavizada y quieta en cada punta
				for(const float q : {0.f, 50.f, 100.f})
					y = t == Delay ? y : std::max(y, pico(corre(false, q).c[0]));
				if(t == Delay)
					igual &= distancia(si.c[0], no.c[0]) == 0;
				else if(!(x < 2 * y))
				{
					bien = false;
					std::printf("       %s, %s: pico %.2f; quieta o suavizada %.2f\n", ficha(t).nombre, ficha(t).p[size_t(p)].rotulo, x, y);
				}
			}
		probar("todas las perillas a saltos: nada se dispara", bien);
		probar("el Delay no cambia con la modulacion directa", igual);
	}
	// Lo que dobla el sobremuestreo: 15 kHz recortado fuerte deja armónicas que, sin él, volverían por debajo
	Cadena k;
	k.preparar(48000);
	k.ajustar(0, de(Drive, {{0, 100}, {2, valorOpcion(2, surge::Formas)}, {3, 100}}));
	const auto s = correr(k, 48000, seno(15000, .5f));
	double abajo = 0, todo = energia(s.c[0], 24000, 48000);
	for(int hz = 100; hz < 12000; hz += 100)	// lo que cae debajo de 12 kHz no estaba
	{
		std::complex<double> z = 0;
		for(size_t i = 24000; i < 48000; ++i)
			z += double(s.c[0][i]) * std::polar(1., -2 * 3.14159265358979 * hz * double(i) / 48000);
		abajo += std::norm(z) * 2 / 24000;
	}
	std::printf("       Drive Hard al maximo con 15 kHz: lo doblado por debajo de 12 kHz queda a %.0f dB\n", 10 * std::log10(abajo / todo + 1e-12));
}

static void clics()
{
	constexpr float Clic = .004f;	// 42 dB por debajo de un corte
	// Dos segundos de una nota grave y, a partir del primero, un movimiento
	const auto peor = [](const Ajuste& a, const Mueve& m, Cadena& k) {
		k.preparar(48000);
		k.ajustar(0, a);
		const auto s = correr(k, 48000 * 4, seno220, [&](int t) { if(t > 1125) m(t - 1125); });
		return std::max(quiebre(s.c[0], 72000, 192000), quiebre(s.c[1], 72000, 192000));
	};
	for(const int t : {Chorus, Delay, Reverb, Phaser, Flanger, Tremolo, Eq, Filter})
	{
		const std::string n = ficha(t).nombre;
		for(int p = 0; p < Perillas; ++p)
		{
			if(!ficha(t).p[size_t(p)].rotulo)
				continue;
			Cadena k;
			auto a = de(t);
			const float x = peor(a, [&](int i) {
				// 8 veces por segundo, de una punta a la otra. Con la Resonance del Filter, hasta donde todavía
				// no silba solo: más arriba oscila, y ese silbido agudo se mediría como clic aunque nadie la mueva.
				const float alto = t == Filter && p == 1 ? 75.f : 95.f;
				if(i % 94 == 1)
					a.p[size_t(p)] = i / 94 % 2 ? 5.f : alto;
				k.ajustar(0, a);
			}, k);
			std::printf("       quiebre %.5f\n", x);
			probar((n + ": mover " + ficha(t).p[size_t(p)].rotulo + " de golpe no hace clic").c_str(), x < Clic);
		}
		Cadena k;
		auto a = de(t);
		float x = peor(a, [&](int i) { a.on = i / 94 % 2; k.ajustar(0, a); }, k);
		x = std::max(x, peor(a = de(t), [&](int i) { a.de = i / 94 % 3; k.ajustar(0, a); }, k));
		x = std::max(x, peor(a = de(t), [&](int i) { constexpr int T[] = {Delay, Vacio, Reverb, Chorus}; k.ajustar(0, de(T[i / 94 % 4])); }, k));
		std::printf("       quiebre %.5f\n", x);
		probar((n + ": prender, cambiar de lado y de efecto no hacen clic").c_str(), x < Clic);
	}
}

static void silencio()
{
	for(const int t : {Chorus, Delay, Reverb, Phaser, Tremolo, Eq, Crush, Drive, Filter, Flanger, Compressor})
	{
		Cadena k;
		k.preparar(48000);
		k.ajustar(0, de(t, {{0, 30}}));
		const double cola = k.cola();
		const auto s = correr(k, 48000 * 40, impulso);
		size_t ultima = 0;
		for(size_t i = 0; i < s.c[0].size(); ++i)
			if(s.c[0][i] != 0)
				ultima = i;
		const double baja = std::sqrt(energia(s.c[0], size_t(4801 + cola * 48000), size_t(4801 + cola * 48000) + 4800) / 4800);	// después del impulso
		std::printf("       %s: avisa %.1f s de cola; silencio exacto a los %.1f s\n", ficha(t).nombre, cola, double(ultima) / 48000);
		probar("termina en silencio exacto, y la cola avisada alcanza", pico(s.c[0], 48000 * 38) == 0 && baja < .0005);
	}
	// Lo que sonó antes no vuelve: ni al prender, ni al alargar Time, ni después de callar
	Cadena k;
	k.preparar(48000);
	auto a = de(Delay, {{0, posicionDelay(50)}, {1, 100}, {2, 0}});
	k.ajustar(0, a);
	correr(k, 48000, impulso);
	a.p[0] = 100;
	k.ajustar(0, a);
	const bool uno = pico(correr(k, 144000, [](int, int, int) { return 0.f; }).c[0]) == 0;
	k.ajustar(0, de(Delay, {{0, 100}, {1, 100}}));
	correr(k, 9600, seno220);
	a.on = false;
	k.ajustar(0, a);
	correr(k, 4800, [](int, int, int) { return 0.f; });
	a.on = true;
	k.ajustar(0, a);
	const bool dos = pico(correr(k, 144000, [](int, int, int) { return 0.f; }).c[0]) == 0;
	correr(k, 9600, seno220);
	k.callar();
	probar("los ecos viejos no reaparecen", uno && dos && pico(correr(k, 96000, [](int, int, int) { return 0.f; }).c[0]) == 0);
}

static void aguante()
{
	std::mt19937 r(5);
	std::uniform_real_distribution<float> d(-1, 1);
	float peor = 0;
	for(const double sr : {44100., 192000., 8000.})
	{
		Cadena k;
		k.preparar(sr);
		const auto s = correr(k, 64 * 12000, [&](int, int, int) { return d(r); }, [&](int t) {
			if(t % 20)
				return;
			constexpr int T[] = {Chorus, Delay, Reverb, Phaser, Tremolo, Eq, Crush, Drive, Filter, Flanger};
			auto a = de(T[r() % 10]);
			for(auto& v : a.p)
				v = r() % 4 ? float(r() % 101) : float(r() % 2 * 100);
			a.on = r() % 8 != 0; a.de = int(r() % 3); a.sync = r() % 2; a.div = int(r() % Divisiones);
			k.ajustar(int(r() % Lugares), a);
			k.tempo(10 + double(r() % 400), 1 + double(r() % 7));
		});
		peor = std::max({peor, pico(s.c[0]), pico(s.c[1])});
	}
	Cadena k;
	k.preparar(48000);
	for(int i = 0; i < Lugares; ++i)
		k.ajustar(i, de(i % 2 ? Delay : Reverb, {{0, 100}, {1, 100}, {2, 100}}));
	const auto s = correr(k, 48000 * 480, [](int l, int c, int n) { return n < 480000 ? seno220(l, c, n) : 0; });
	const auto en = [&](int seg) { return pico({s.c[0].begin() + 48000 * seg, s.c[0].begin() + 48000 * (seg + 2)}); };
	std::printf("       pico con todo al azar: %.1f; todo al maximo, 10 s de nota: %.1f, y a los 2, 4, 6 y 8 minutos %.1f, %.1f, %.1f y %.1f\n", peor, pico(s.c[0]), en(118), en(238), en(358), en(478));
	probar("con cualquier combinacion no se escapa", peor < 500 && en(478) < en(358) * .7f && en(478) < pico(s.c[0]) * .25f);	// seis colas en serie tardan más que cuatro en empezar a bajar
	k.tempo(0, 0);
	k.tempo(NAN, INFINITY);
	probar("un tempo imposible no lo rompe", std::isfinite(k.cola()) && pico(correr(k, 4800, seno220).c[0]) < 1e6f);
}

static void costo()
{
	const auto medir = [](const char* n, std::initializer_list<int> t, bool juntar) {
		Cadena k;
		k.juntar = juntar;
		k.preparar(48000);
		int i = 0;
		for(const int x : t)
			k.ajustar(i++, de(x));
		Estereo a, b, sal;
		const auto t0 = std::chrono::steady_clock::now();
		for(int v = 0; v < 7500; ++v)
		{
			for(int c = 0; c < 2; ++c)
				for(int m = 0; m < Tramo; ++m)
					a[c][m] = b[c][m] = seno220(c, 0, v * Tramo + m);
			k.procesar(a, b, sal);
		}
		std::printf("       %s: %.2f %% de un nucleo\n", n, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 10);
	};
	medir("Chorus", {Chorus}, true);
	medir("Phaser, en estereo", {Phaser}, true);
	medir("Flanger", {Flanger}, true);
	medir("EQ", {Eq}, true);
	medir("Compressor, tres bandas", {Compressor}, true);
	medir("seis Compressor", {Compressor, Compressor, Compressor, Compressor, Compressor, Compressor}, true);
	medir("Delay", {Delay}, true);
	medir("Reverb", {Reverb}, true);
	medir("Drive (A y B por separado)", {Drive}, true);
	medir("Filter (A y B por separado)", {Filter}, true);
	medir("Drive, Filter, Drive, Filter", {Drive, Filter, Drive, Filter}, true);
	medir("tres Drive y tres Filter", {Drive, Filter, Drive, Filter, Drive, Filter}, true);
	medir("seis Reverb, con A y B juntas", {Reverb, Reverb, Reverb, Reverb, Reverb, Reverb}, true);
	medir("seis Reverb, por separado", {Reverb, Reverb, Reverb, Reverb, Reverb, Reverb}, false);
	medir("cuatro Reverb, con A y B juntas", {Reverb, Reverb, Reverb, Reverb}, true);
	medir("cuatro Reverb, por separado", {Reverb, Reverb, Reverb, Reverb}, false);
}

// Con la modulación, un salto en Filter, EQ y Phaser llega enseguida; con la perilla, de a poco
static void saltos()
{
	std::mt19937 g(3);
	std::uniform_real_distribution<float> d(-.25f, .25f);
	std::vector<float> x(48000);
	for(auto& v : x) v = d(g);
	const Fuente ruido = [&](int l, int, int n) { return l ? 0 : x[size_t(n % 48000)]; };
	constexpr int T = 200, En = T * Tramo;
	const struct { const char* n; int tipo; std::initializer_list<std::pair<int, float>> antes, despues; } Casos[] = {
		{"Filter", Filter, {{0, 25}, {1, 20}, {3, 100}}, {{0, 75}, {1, 20}, {3, 100}}},
		{"EQ", Eq, {{0, 20}, {1, 10}}, {{0, 20}, {1, 90}}},
		{"Phaser", Phaser, {{0, 0}, {1, 100}, {2, 0}, {3, 50}, {4, 20}}, {{0, 0}, {1, 100}, {2, 0}, {3, 50}, {4, 80}}}};
	for(const auto& q : Casos)
	{
		double queda[2];
		for(int directo = 0; directo < 2; ++directo)
		{
			Cadena a, b;
			auto uno = de(q.tipo, q.antes), dos = de(q.tipo, q.despues);
			uno.directo = dos.directo = directo;
			for(auto* k : {&a, &b}) k->preparar(48000);
			a.ajustar(0, uno); b.ajustar(0, dos);
			const auto sa = correr(a, 24000, ruido, [&](int t) { if(t == T) a.ajustar(0, dos); }), sb = correr(b, 24000, ruido);
			double dif = 0, todo = 0;	// cuánto le falta entre los 6 y los 12 ms del salto
			for(int n = En + 288; n < En + 576; ++n)
			{
				dif += std::pow(double(sa.c[0][size_t(n)]) - sb.c[0][size_t(n)], 2);
				todo += std::pow(double(sb.c[0][size_t(n)]), 2);
			}
			queda[directo] = 10 * std::log10(dif / todo + 1e-12);
		}
		std::printf("       %s, a los 6 ms del salto falta: con la perilla %.1f dB, con la modulacion %.1f dB\n", q.n, queda[0], queda[1]);
		probar("un salto de la modulacion llega sin glide; la perilla sigue suave", queda[1] < -30 && queda[0] > -20);
	}
	// Todos los filtros, de punta a punta y con la resonancia al máximo, unas 47 veces por segundo
	const int n = ficha(Filter).p[2].opciones;
	bool sanos = true;
	for(int f = 0; f < n; ++f)
	{
		float p[2];
		for(int directo = 0; directo < 2; ++directo)
		{
			Cadena k;
			k.preparar(48000);
			auto a = de(Filter, {{0, 0}, {1, 100}, {2, valorOpcion(f, n)}, {3, 100}});
			a.directo = directo;
			const auto s = correr(k, 48000, ruido, [&](int t) { a.p[0] = t / 8 % 2 ? 100.f : 0.f; k.ajustar(0, a); });
			p[directo] = std::max(pico(s.c[0]), pico(s.c[1]));
		}
		std::printf("       filtro %s: pico %.2f suave, %.2f a saltos\n", ficha(Filter).p[2].texto(valorOpcion(f, n)).c_str(), p[0], p[1]);
		sanos &= p[1] < 8 && p[1] < std::max(2.f, 4 * p[0]);
	}
	probar("ningun filtro se dispara con saltos de punta a punta", sanos);
}

// Todas las razones en 0 y los volúmenes en 0 dB: no toca nada
static Ajuste quieto(int modo)
{
	auto a = de(Compressor);
	a.modo = modo;
	for(auto& b : a.puntos)
		b[comp::RazonBaja] = b[comp::RazonSube] = 0;
	for(const int k : {comp::VolBaja, comp::VolMedia, comp::VolAlta})
		a.p[size_t(k)] = 50;	// 0 dB
	return a;
}
static float dbDe(const std::vector<float>& v, size_t d, size_t h) { return float(10 * std::log10(2 * energia(v, d, h) / double(h - d) + 1e-20)); }

static void compresor()
{
	using namespace comp;
	const auto tono = [](double hz, float amp, double sr = 48000) { return Fuente([=](int l, int, int n) { return l ? 0.f : amp * float(std::sin(2 * 3.14159265358979 * hz * n / sr)); }); };

	// Sin tocar nada, parejo en todas las frecuencias
	float peor = 0;
	for(const int modo : {Tres, Dos, Una})
		for(const double hz : {30., 60., 120., 200., 385., 700., 1500., 2500., 4000., 9000., 16000.})
			for(const double sr : {44100., 48000., 96000., 192000.})
			{
				Cadena k;
				k.preparar(sr);
				k.ajustar(0, quieto(modo));
				const auto s = correr(k, int(sr), tono(hz, .5f, sr));
				peor = std::max(peor, std::abs(dbDe(s.c[0], size_t(sr / 2), size_t(sr)) + 6.0206f));
			}
	std::printf("       Compressor con todo en 0: se aparta %.3f dB como mucho\n", peor);
	probar("Compressor con las razones en 0 deja el volumen igual en todas las frecuencias", peor < .05f);
	{
		Cadena k;
		k.preparar(48000);
		auto a = de(Compressor, {{Mezcla, 0}});
		k.ajustar(0, a);
		probar("Compressor con Mix en 0 tampoco lo toca", std::abs(dbDe(correr(k, 48000, tono(1000, .5f)).c[0], 24000, 48000) + 6.0206f) < .05f);
	}

	// Como viene, con tres bandas: el volumen no se dispara. Un golpe que se apaga de a poco, como una nota
	{
		const Fuente golpe = [](int l, int c, int n) { return l ? 0.f : seno220(0, c, n) * std::exp(-float(n % 48000) / 12000); };
		const auto mide = [&](bool con) {
			Cadena k;
			k.preparar(48000);
			if(con)
				k.ajustar(0, de(Compressor));
			const auto s = correr(k, 48000 * 4, golpe);
			return std::array{dbDe(s.c[0], 96000, 192000), 20 * std::log10(pico(s.c[0], 96000)), dbDe(s.c[0], 96000 + 36000, 96000 + 47000)};
		};
		const auto a = mide(false), b = mide(true);
		std::printf("       golpe: sin nada %.1f dB, pico %.1f, final %.1f; con Compressor %.1f, %.1f y %.1f\n", a[0], a[1], a[2], b[0], b[1], b[2]);
		probar("Compressor como viene levanta el final y no dispara el pico", b[2] - a[2] > 10 && b[1] - a[1] < 12);
	}

	// Cada punto hace lo que dice: lo fuerte baja y lo flojo sube
	bool cumple = true;
	for(const float db : {-60.f, -48.f, -36.f, -24.f, -12.f, 0.f})
	{
		Cadena k;
		k.preparar(48000);
		auto a = quieto(Una);
		a.p[Ataque] = 0;
		a.p[Suelta] = 100;
		a.puntos[Sola] = {-24, 75, -40, 50};
		k.ajustar(0, a);
		const auto s = correr(k, 96000, tono(1000, std::pow(10.f, db / 20)));
		const float sale = dbDe(s.c[0], 72000, 96000), espera = db + std::max(0.f, -40 - db) * .5f - std::max(0.f, db + 24) * .75f;
		std::printf("       entra %.0f dB, sale %.1f y se espera %.1f\n", db, sale, espera);
		cumple &= std::abs(sale - espera) < .6f && std::abs(k.mide(0).mueve[0] - (sale - db)) < .3f;
	}
	probar("4:1 arriba de -24 dB y 2:1 debajo de -40 dan lo que dicen, y la pantalla muestra eso", cumple);

	// Cada banda mueve lo suyo
	const double Hz[2][3] = {{40, 700, 9000}, {60, 5000, 5000}};
	bool aparte = true;
	for(const int modo : {Tres, Dos})
		for(int b = 0; b < CuantasBandas[modo]; ++b)
			for(int t = 0; t < CuantasBandas[modo]; ++t)
			{
				Cadena k;
				k.preparar(48000);
				auto a = quieto(modo);
				constexpr int Vol[] = {VolBaja, VolMedia, VolAlta};
				const int cual = BandaDe[modo][b];
				a.puntos[size_t(cual)] = {-30, 100, -70, 0};
				a.p[Ataque] = 0;
				a.p[size_t(Vol[cual])] = 75;	// +12 dB
				k.ajustar(0, a);
				const auto s = correr(k, 96000, tono(Hz[modo][t], .5f));
				const float mueve = dbDe(s.c[0], 72000, 96000) + 6.02f;
				std::printf("       %s, banda %d con un tono de la %d: %+.1f dB\n", Nombre[modo], b, t, mueve);
				aparte &= b == t ? std::abs(mueve + 12) < 1.2f : std::abs(mueve) < .6f;
			}
	probar("cada banda comprime y sube de volumen sólo lo suyo", aparte);

	// Attack y Release: con una potencia pareja, en ese tiempo mide 2 dB menos que al final, y baja 4,3 dB
	bool tiempos = true;
	for(const float ms : {5.f, 50.f, 100.f})
	{
		Cadena k;
		k.preparar(48000);
		auto a = quieto(Una);
		a.p[Ataque] = 100 * std::log10(ms / .1f) / 3;
		a.p[Suelta] = 100 * std::log10(ms) / 3;
		k.ajustar(0, a);
		const int nace = 10, sube = nace + int(ms * 48 / Tramo), baja = 750 + sube;	// empieza un poco después: el que se prende con el sonido ya puesto no arranca de cero
		float x = 0, y = 0;
		correr(k, 48000 * 2, [](int l, int, int n) { return l || n < 640 || n >= 48640 ? 0.f : n % 2 ? .5f : -.5f; }, [&](int t) {
			if(t == sube) x = k.mide(0).entra[0];
			if(t == baja) y = k.mide(0).entra[0];
		});
		const float cuanto = float((sube - nace) * Tramo) / (ms * 48), subio = 10 * std::log10(.25f * (1 - std::exp(-cuanto))), bajo = 10 * std::log10(.25f) - 4.343f * cuanto;
		std::printf("       %.0f ms: al subir mide %.1f dB y se espera %.1f; al bajar %.1f y %.1f\n", ms, x, subio, y, bajo);
		tiempos &= std::abs(x - subio) < .1f && std::abs(y - bajo) < .1f;
	}
	probar("Attack y Release tardan lo que dicen", tiempos);

	// El Limiter no se pasa, ni con los dos lados a la vez ni con Gain al máximo, y no demora
	float pasa = -99;
	std::mt19937 r(5);
	std::normal_distribution<float> ruido(0, .3f);
	for(const float suelta : {0.f, 66.f, 100.f})
		for(const float techo : {-24.f, -6.f, 0.f})
			for(const float gana : {0.f, 50.f, 100.f})
			{
				Cadena k;
				k.preparar(48000);
				auto a = de(Compressor, {{Suelta, suelta}, {Techo, posicionTecho(techo)}, {Ganancia, gana}});
				a.modo = Limite;
				k.ajustar(0, a);
				const auto s = correr(k, 48000, [&](int l, int c, int n) { return n % 7000 < 3000 ? ruido(r) + seno220(l, c, n) : .001f * ruido(r); });
				pasa = std::max(pasa, 20 * std::log10(std::max(pico(s.c[0], 960), pico(s.c[1], 960))) - techo);
			}
	std::printf("       Limiter: lo mas alto queda a %+.4f dB del techo\n", pasa);
	probar("el Limiter respeta el techo con A y B juntas", pasa < .001f && pasa > -.1f);
	{
		Cadena k;
		k.preparar(48000);
		auto a = de(Compressor, {{Ganancia, 0}, {Techo, 100}});
		a.modo = Limite;
		k.ajustar(0, a);
		const auto s = correr(k, 9600, impulso);
		probar("el Limiter no demora, y Gain baja hasta 24 dB", pico(s.c[0], 0, 4800) == 0 && std::abs(20 * std::log10(s.c[0][4800]) + 24) < .01f);
	}

	// A y B: juntas o separadas da lo mismo; sólo en A no toca B; el paneo no se mueve
	const Fuente dos = [](int l, int c, int n) { return n % 24000 < 15000 ? seno220(l, c, n) * (c ? .4f : 1.6f) : 0; };
	float junta = 0;
	for(int modo = 0; modo < Modos; ++modo)
	{
		Sonido s[2];
		for(int i = 0; i < 2; ++i)
		{
			Cadena k;
			k.juntar = i;
			k.preparar(48000);
			auto a = de(Compressor);
			a.modo = modo;
			k.ajustar(0, a);
			s[i] = correr(k, 96000, dos);
		}
		junta = std::max({junta, distancia(s[0].c[0], s[1].c[0]), distancia(s[0].c[1], s[1].c[1])});
	}
	std::printf("       Compressor con A y B juntas o no: difiere %.1f dB\n", 20 * std::log10(junta + 1e-12f));
	probar("Compressor da lo mismo con A y B juntas o por separado", junta < 3e-4f);	// lo flojo sube hasta 46 dB: también lo que cada una redondea
	{
		Cadena k;
		k.preparar(48000);
		auto a = de(Compressor);
		a.de = SoloA;
		k.ajustar(0, a);
		const auto s = correr(k, 48000, [](int l, int c, int n) { return l && n >= 4800 ? seno220(1, c, n) : 0.f; });	// si no arranca en silencio, A y B se separan en 10 ms
		float d = 0;
		for(int n = 4800; n < 48000; ++n)
			d = std::max(d, std::abs(s.c[0][size_t(n)] - seno220(1, 0, n)));
		probar("solo en A, B pasa intacta", d < 1e-6f);
		a.de = Ambos;
		k.preparar(48000);
		k.ajustar(0, a);
		const auto p = correr(k, 96000, [](int l, int c, int n) { return l ? 0 : seno220(0, c, n) * (c ? .25f : 1.f); });
		probar("el paneo queda igual", std::abs(dbDe(p.c[0], 48000, 96000) - dbDe(p.c[1], 48000, 96000) - 12.04f) < .01f);
	}

	// Mover cualquier cosa no hace clic. La medida, lenta: rápida y con un grave, la compresión misma deforma.
	// El Limiter ataca en el acto: al topar el techo aplana la punta de la onda. Es un quiebre chico, y es lo que tiene que hacer.
	const Fuente limpio = [](int l, int, int n) { return .25f * float(std::sin(2 * 3.14159265358979 * (l ? 330. : 220.) * n / 48000)); };	// seno220 trae un siseo que con 50 dB de ganancia se nota
	for(int modo = 0; modo < Modos; ++modo)
	{
		const float Clic = modo == Limite ? .03f : .004f;
		const auto peorAl = [&](const std::function<void(Ajuste&, bool)>& mover) {
			Cadena k;
			k.preparar(48000);
			auto a = de(Compressor, {{Suelta, 100}, {Ataque, 80}});
			a.modo = modo;
			k.ajustar(0, a);
			const auto s = correr(k, 48000 * 4, limpio, [&](int t) { if(t > 1125 && t % 94 == 1) { mover(a, t / 94 % 2); k.ajustar(0, a); } });
			const float sube = std::max(1.f, pico(s.c[0], 72000) / .5f);	// un quiebre crece con el volumen: como viene, lo sube bastante
			return std::max(quiebre(s.c[0], 72000, 192000), quiebre(s.c[1], 72000, 192000)) / sube;
		};
		float x = 0;
		for(int p = 0; p < Perillas; ++p)
			if(usa(modo, p) && p != Suelta && p != Ataque)
			{
				const float q = peorAl([&](Ajuste& a, bool b) { a.p[size_t(p)] = b ? 90.f : 20.f; });
				std::printf("       %s, %s: quiebre %.5f\n", Nombre[modo], ficha(Compressor).p[size_t(p)].rotulo, q);
				x = std::max(x, q);
			}
		const float q = peorAl([&](Ajuste& a, bool b) { for(auto& z : a.puntos) z = b ? DePuntos()[0] : std::array<float, Puntos>{-50, 90, -60, 60}; });
		const float o = peorAl([&](Ajuste& a, bool b) { a.modo = b ? modo : modo == Limite ? Una : (modo + 1) % Limite; }), e = peorAl([](Ajuste& a, bool b) { a.on = b; });
		std::printf("       %s: puntos %.5f, modo %.5f, prender %.5f\n", Nombre[modo], q, o, e);
		probar((std::string(Nombre[modo]) + ": mover perillas y puntos, cambiar de modo y prender no hacen clic").c_str(), std::max({x, q, o, e}) < Clic);
	}
}

int main()
{
	_mm_setcsr(_mm_getcsr() | 0x8040);	// como en el plugin: los números minúsculos valen cero
	vacia();
	juntas();
	lados();
	ecos();
	cola();
	coro();
	nuevos();
	deSurge();
	compresor();
	clics();
	saltos();
	silencio();
	aguante();
	costo();
	std::printf(fallas ? "\n%d FALLAS\n" : "\nTodo bien\n", fallas);
	return fallas != 0;
}
