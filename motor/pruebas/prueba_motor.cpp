#include "motor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>

static int fallas = 0;
static void ver(bool bien, const char* que, double valor = 0)
{
	std::printf("%s %s (%g)\n", bien ? "OK   " : "FALLA", que, valor);
	fallas += !bien;
}

using Audio = std::vector<float>;
static double pico(const Audio& x, size_t desde = 0)
{
	double m = 0;
	for(size_t i = desde; i < x.size(); ++i)
	{
		if(!std::isfinite(x[i])) return INFINITY;
		m = std::max(m, std::abs(double(x[i])));
	}
	return m;
}
static Audio tocar(Lado& l, int bloques)
{
	Audio x(bloques * 64);
	for(int i = 0; i < bloques; ++i) l.bloque(x.data() + i * 64);
	return x;
}
struct Estereo { Audio l, r; };
static Estereo tocar(Motor& m, int n, std::vector<Evento> e = {}, int tam = 512)
{
	Estereo s{Audio(n), Audio(n)};
	size_t k = 0;
	for(int i = 0; i < n; i += tam)
	{
		const int t = std::min(tam, n - i);
		std::vector<Evento> v;
		for(; k < e.size() && e[k].muestra < i + t; ++k) { v.push_back(e[k]); v.back().muestra -= i; }
		m.procesar(s.l.data() + i, s.r.data() + i, t, v.data(), int(v.size()));
	}
	return s;
}
static Evento on(int t, int n, int v = 100) { return {t, {0x90, uint8_t(n), uint8_t(v)}}; }
static Evento off(int t, int n) { return {t, {0x80, uint8_t(n), 0}}; }
static Evento cc(int t, int c, int v) { return {t, {0xb0, uint8_t(c), uint8_t(v)}}; }

static double hz(const Audio& x, double sr)
{
	double primero = -1, ultimo = 0; int n = -1;
	for(size_t i = x.size() / 10; i + 1 < x.size(); ++i)
		if(x[i] < 0 && x[i + 1] >= 0)
		{
			ultimo = i + x[i] / double(x[i] - x[i + 1]);
			if(primero < 0) primero = ultimo;
			++n;
		}
	return n * sr / (ultimo - primero);
}
static double cents(double a, double b) { return 1200 * std::log2(a / b); }

// Una voz con seis operadores que se oyen y relaciones distintas: revela cualquier diferencia
static Voz rica()
{
	Voz v;
	v.p[134] = 31; v.p[135] = 5; v.p[137] = 60; v.p[139] = 40; v.p[140] = 50;
	for(int op = 0; op < 6; ++op) { v.p[op * 21 + 16] = 80; v.p[op * 21 + 18] = uint8_t(op + 1); v.p[op * 21 + 14] = 2; v.p[op * 21 + 20] = uint8_t(4 + op); v.p[op * 21 + 3] = 60; }
	return v;
}

static void unaVoz()
{
	auto v = rica();
	v.p[155] = 0b101101; v.p[16] = 127;
	auto d = escribirVoz(v);
	int suma = 0;
	for(int i = 6; i < 6 + 156; ++i) suma += d[size_t(i)];
	ver(d.size() == 170 && d[162] == 0xf7 && suma % 128 == 0, "una voz sola: largo y suma del formato de DX7", double(d.size()));
	ver(leerVoz(d.data(), d.size()) == v, "una voz guardada vuelve igual, con los operadores apagados");
	auto sola = v; sola.p[155] = 63;
	ver(leerVoz(d.data(), 163) == sola, "y sin el agregado, con todos prendidos");
	bool nada = !leerBanco(d.data(), d.size());
	for(size_t n = 0; n < 161; ++n) nada &= !leerVoz(d.data(), n);
	ver(nada, "una voz cortada no se abre");
	d[20] = 255;
	ver(leerVoz(d.data(), d.size())->p[14] <= 3, "los valores fuera de rango se corrigen");
}

static void bancos()
{
	std::vector<uint8_t> d(4104);
	const uint8_t cab[6] = {0xf0, 0x43, 0, 9, 0x20, 0};
	std::copy_n(cab, 6, d.begin());
	uint8_t* b = d.data() + 6 + 128 * 3;	// la cuarta voz
	for(int i = 0; i < 11; ++i) b[17 + i] = uint8_t(i + 10);	// operador 5
	b[17 + 11] = 2 | 1 << 2; b[17 + 12] = 5 | 9 << 3; b[17 + 13] = 3 | 6 << 2; b[17 + 14] = 88; b[17 + 15] = 1 | 17 << 1; b[17 + 16] = 44;
	for(int i = 0; i < 8; ++i) b[102 + i] = uint8_t(50 + i);
	b[110] = 21; b[111] = 6 | 1 << 3; b[112] = 11; b[113] = 12; b[114] = 13; b[115] = 14; b[116] = 1 | 4 << 1 | 5 << 4; b[117] = 36;
	std::copy_n("GARYWARE 1", 10, b + 118);
	const auto r = leerBanco(d.data(), d.size());
	bool bien = r.has_value();
	if(r)
	{
		const auto& p = (*r)[3].p;
		const int op[21] = {10,11,12,13,14,15,16,17,18,19,20, 2,1,5,3,6,88,1,17,44,9}, comun[19] = {50,51,52,53,54,55,56,57,21,6,1,11,12,13,14,1,4,5,36};
		for(int i = 0; i < 21; ++i) bien &= p[21 + i] == op[i];
		for(int i = 0; i < 19; ++i) bien &= p[126 + i] == comun[i];
		bien &= (*r)[3].nombre() == "GARYWARE 1" && p[155] == 63;
	}
	ver(bien, "banco: cada dato en su lugar");

	bool corto = true;
	for(size_t n = 0; n < 4102; ++n)
		if(n != 4096) { std::vector<uint8_t> c(d.begin(), d.begin() + n); corto &= !leerBanco(c.data(), n); }
	ver(corto, "banco cortado: se rechaza");

	std::mt19937 az(1);
	bool rango = true; double maximo = 0;
	for(int vuelta = 0; vuelta < 20; ++vuelta)
	{
		for(size_t i = 6; i < d.size(); ++i) d[i] = uint8_t(az());
		const auto x = leerBanco(d.data(), d.size());
		for(const auto& v : *x)
		{
			Voz c = v; sanear(c); rango &= c == v && v.p[134] < 32 && v.p[137] < 100 && v.p[144] < 49;
			Lado l; l.ponerVoz(v); l.rueda(127); l.bend(16383); l.transpose(36);
			for(int n : {0, 60, 127}) l.notaOn(n, 127);
			maximo = std::max(maximo, pico(tocar(l, 40)));
		}
	}
	ver(rango && maximo <= 3, "banco con basura: valores en rango y sin sonidos invalidos", maximo);
}

// Escribir un cartucho: lo inverso de leerlo
static void escribir()
{
	const auto ida = [](const Banco& b) { const auto e = escribirBanco(b); return leerBanco(e.data(), e.size()); };
	Banco ini;
	ver(ida(ini) == ini, "un banco escrito se lee igual: 32 voces iniciales");
	std::mt19937 az(2);
	std::vector<uint8_t> d(4104);
	const uint8_t cab[6] = {0xf0, 0x43, 0, 9, 0x20, 0};
	std::copy_n(cab, 6, d.begin());
	bool igual = true;
	for(int vuelta = 0; vuelta < 20; ++vuelta)
	{
		for(size_t i = 6; i < d.size(); ++i) d[i] = uint8_t(az());
		const auto x = leerBanco(d.data(), d.size());
		igual &= ida(*x) == *x;
	}
	ver(igual, "un banco escrito se lee igual: 20 bancos con basura");

	const auto e = escribirBanco(ini);
	int suma = 0;
	for(size_t i = 6; i < 4102 && e.size() == 4104; ++i) suma += e[i];
	const bool forma = e.size() == 4104 && std::equal(cab, cab + 6, e.begin()) && e[4102] == uint8_t(-suma & 127) && e[4103] == 0xf7;
	ver(forma, "queda como un cartucho del DX7: largo, encabezado, suma de control y cierre", double(e.size()));

	if(FILE* f = std::fopen("bancos/Dexed_01.syx", "rb"))	// el de Dexed, si está la copia de referencia
	{
		std::vector<uint8_t> o(8192);
		o.resize(std::fread(o.data(), 1, o.size(), f));
		std::fclose(f);
		const auto b = leerBanco(o.data(), o.size());
		const auto w = b ? escribirBanco(*b) : std::vector<uint8_t>();
		ver(b && ida(*b) == *b, "Dexed_01 escrito se lee igual");
		int distintos = 0;
		for(size_t i = 0; i < 4096 && w.size() == 4104 && o.size() >= 4102; ++i) distintos += w[6 + i] != o[6 + i];
		std::printf("      Dexed_01: %d de 4096 bytes distintos del original (bits sin uso)\n", distintos);
	}
}

static void lado()
{
	for(double sr : {44100., 48000., 96000., 192000.})
	{
		Lado::frecuencia(sr);
		Lado l; l.notaOn(69, 100);
		const double c = cents(hz(tocar(l, int(sr * 2 / 64)), sr), 440);
		ver(std::abs(c) < 1, "la3 en 440 Hz, error en cents", c);
	}
	Lado::frecuencia(48000);
	{
		Lado l; l.afinacion(25); l.transpose(-12); l.notaOn(69, 100);
		const double c = cents(hz(tocar(l, 1500), 48000), 220);
		ver(std::abs(c - 25) < 1, "Transpose y afinacion", c);
		Lado arriba, abajo, igual[2];
		arriba.transpose(36); arriba.notaOn(60, 100); igual[0].notaOn(96, 100);
		abajo.transpose(-36); abajo.notaOn(60, 100); igual[1].notaOn(24, 100);
		ver(tocar(arriba, 100) == tocar(igual[0], 100) && tocar(abajo, 100) == tocar(igual[1], 100), "tres octavas para cada lado: igual que tocar esas teclas");
		l.bend(16383); const double b = cents(hz(tocar(l, 1500), 48000), 220);
		ver(std::abs(b - 225) < 1, "bend de 2 semitonos", b);
	}
	{
		Lado l; l.ponerVoz(rica());
		for(int i = 0; i < 40; ++i) { l.notaOn(30 + i * 2, 110); tocar(l, 3); }
		const double p = pico(tocar(l, 500)); ver(p > .01 && p <= 16, "40 notas seguidas", p);
		l.soltarTodo(); tocar(l, 4000);
		const double s = pico(tocar(l, 50)); ver(s < 1e-4, "soltar todo termina en silencio", s);
	}
	{
		Lado l; l.notaOn(60, 100); tocar(l, 50); l.transpose(12); l.notaOff(60); tocar(l, 2000);
		const double s = pico(tocar(l, 50)); ver(s < 1e-4, "cambiar Transpose no deja la nota pegada", s);
	}
	{
		Lado l; l.pedal(true); l.notaOn(60, 100); l.notaOff(60);
		const double p = pico(tocar(l, 300), 100 * 64); l.pedal(false); tocar(l, 2000);
		const double s = pico(tocar(l, 50)); ver(p > .1 && s < 1e-4, "pedal sostiene y suelta", p);
	}
	{
		Lado l; Voz v; l.ponerVoz(v); l.notaOn(60, 100); tocar(l, 100);
		v.p[5 * 21 + 18] = 2; l.editarVoz(v);
		const double c = cents(hz(tocar(l, 1500), 48000), 523.251);
		ver(std::abs(c) < 1, "editar cambia la nota que suena", c);
		l.ponerVoz(v); ver(pico(tocar(l, 20)) == 0, "otro preset corta lo anterior");
	}
	{
		Lado a, b; a.ponerVoz(rica()); b.ponerVoz(rica());
		a.notaOn(50, 90); const auto x = tocar(a, 800);
		b.notaOn(50, 90); ver(x == tocar(b, 800) && pico(x) > .01, "la misma nota suena siempre igual");
		Voz q = rica(); Lado c; c.ponerVoz(q); c.rueda(127); c.notaOn(50, 90);
		ver(x != tocar(c, 800), "la rueda agrega vibrato");
	}
}

static void cambios()
{
	// Una nota larga, otro preset en el medio y una nota nueva
	const Voz seno;	// sin LFO, así el del preset nuevo no la toca
	const auto corrida = [&](bool vieja, bool cambia, bool nueva) {
		Motor m(48000);
		m.ponerVoz(0, vieja ? seno : rica());
		m.ajustar(1, {false});
		auto a = tocar(m, 12800, vieja ? std::vector<Evento>{on(0, 60)} : std::vector<Evento>{});
		if(cambia) m.cambiarVoz(0, rica());
		std::vector<Evento> e;
		if(nueva) e.push_back(on(0, 67));
		e.push_back(off(6400, 60));
		const auto b = tocar(m, 25600, e);
		a.l.insert(a.l.end(), b.l.begin(), b.l.end());
		return a.l;
	};
	const auto sola = corrida(true, false, false), cambiada = corrida(true, true, false);
	ver(sola == cambiada && pico(sola) > .02, "cambiar de preset: la nota que suena termina con el anterior", pico(sola));
	const auto junta = corrida(true, true, true);
	double resto = 0;
	for(size_t i = 0; i < junta.size(); ++i) resto = std::max(resto, std::abs(double(junta[i] - sola[i])));
	ver(resto > .02, "y la nota nueva usa el preset nuevo", resto);
	Motor m(48000);
	m.cambiarVoz(0, seno); m.cambiarVoz(0, rica()); m.ajustar(1, {false});
	Motor k(48000);
	k.ponerVoz(0, rica()); k.ajustar(1, {false});
	const auto x = tocar(m, 24000, {on(100, 67)}), y = tocar(k, 24000, {on(100, 67)});
	ver(x.l == y.l, "sin notas viejas suena igual que cortando");
}

static void motor()
{
	const std::vector<Evento> frase = {on(5, 48), on(700, 64, 80), cc(1500, 64, 127), off(3000, 48), on(3001, 76), off(9000, 64), cc(12000, 64, 0), {15000, {0xe0, 0, 90}}, off(21000, 76)};
	auto armar = [](Motor& m, bool a, bool b) {
		Voz v = rica(); m.ponerVoz(0, v); v.p[134] = 4; v.p[144] = 12; m.ponerVoz(1, v);
		m.ajustar(0, {a, .8f, -1, 0, 0}); m.ajustar(1, {b, .6f, 1, 7, 0}); m.preparar(48000);
	};
	Motor juntos, soloA, soloB; armar(juntos, true, true); armar(soloA, true, false); armar(soloB, false, true);
	const auto j = tocar(juntos, 48000, frase), a = tocar(soloA, 48000, frase), b = tocar(soloB, 48000, frase);
	ver(j.l == a.l && j.r == b.r && pico(j.l) > .01 && pico(j.r) > .01, "los lados juntos suenan igual que separados");
	ver(pico(a.r) == 0 && pico(b.l) == 0, "paneo a fondo: el otro canal en cero");
	{	// 1: cada ciclo es igual al anterior. Cerca de 0: ruido. En el 32, el operador 6 solo; en los demás, los seis
		Lado::frecuencia(48000);
		const auto repite = [](int alg, int fb) {
			Voz v;
			for(int o = 0; o < 6; ++o) v.p[o * 21 + 16] = alg == 31 ? (o ? 0 : 99) : 99;
			v.p[134] = uint8_t(alg); v.p[135] = uint8_t(fb);
			Lado l; l.ponerVoz(v); l.notaOn(57, 127);
			const auto x = tocar(l, 600);
			double ab = 0, aa = 0, bb = 0;
			for(size_t i = 9600; i < 28800; ++i) { const double a = x[i], b = x[i + 4800]; ab += a * b; aa += a * a; bb += b * b; }	// 4800 muestras: 22 ciclos justos
			return ab / std::sqrt(aa * bb);
		};
		ver(repite(31, 0) > .99, "algoritmo 32 sin feedback: nota limpia", repite(31, 0));
		ver(repite(31, 7) < .6, "algoritmo 32 con todo el feedback: ruido", repite(31, 7));
		for(int a : {3, 5}) { const double q = repite(a, 0), r = repite(a, 7); ver(q > .99 && r < .95, "algoritmos 4 y 6: el feedback ensucia la nota", r); }
	}
	{	// el volumen va después del motor: al máximo no cambia nada, y más bajo sólo achica
		Lado solo; solo.ponerVoz(rica()); solo.notaOn(60, 100);
		auto x = tocar(solo, 400);
		double grave = 0;	// lo único que hay en el medio: el filtro de 10 Hz
		for(float& q : x) { grave += (1 - std::exp(-2 * 3.14159265358979 * 10 / 48000)) * (q - grave); q = float(q - grave); }
		double peor[2] = {};
		for(int k = 0; k < 2; ++k)
		{
			Motor m; m.ponerVoz(0, rica()); m.ajustar(0, {true, k ? .5f : 1.f, -1}); m.ajustar(1, {false}); m.preparar(48000);
			const auto y = tocar(m, 400 * 64, {on(0, 60)}).l;
			for(size_t i = 0; i < x.size(); ++i) peor[k] = std::max(peor[k], std::abs(double(y[i]) - x[i] * (k ? .25 : 1.)));
		}
		ver(pico(x) > .1 && peor[0] < 1e-6 && peor[1] < 1e-6, "el volumen de Main no toca la sintesis", std::max(peor[0], peor[1]));
	}

	bool iguales = true;
	for(int tam : {1, 7, 64, 441, 8192}) { Motor m; armar(m, true, true); const auto x = tocar(m, 48000, frase, tam); iguales &= x.l == j.l && x.r == j.r; }
	ver(iguales, "bloques de 1 a 8192 suenan identico");

	{
		Motor m; double potencia[3]; int i = 0;
		for(float pan : {-1.f, 0.f, .5f}) { m.ajustar(1, {false}); m.ajustar(0, {true, 1, pan}); m.preparar(48000); const auto x = tocar(m, 24000, {on(0, 69)}); double e = 0; for(int k = 0; k < 24000; ++k) e += x.l[k] * x.l[k] + x.r[k] * x.r[k]; potencia[i++] = e; }
		ver(std::abs(potencia[1] / potencia[0] - 1) < .01 && std::abs(potencia[2] / potencia[0] - 1) < .01, "el paneo no cambia el volumen", potencia[1] / potencia[0]);
	}
	{
		bool bien = true;
		for(int n : {59, 60}) { Motor m; m.ajustar(0, {true, 1, -1}); m.ajustar(1, {true, 1, 1}); m.modo(true, 60); m.preparar(48000); const auto x = tocar(m, 4800, {on(0, n)}); bien &= (pico(x.l) > .05) == (n < 60) && (pico(x.r) > .05) == (n >= 60); }
		ver(bien, "Split: 59 va a A y 60 va a B");
	}
	{
		Motor m; m.ponerVoz(0, rica());
		tocar(m, 4800, {cc(0, 64, 127), on(1, 50), on(2, 70)}); m.modo(true, 60);
		tocar(m, 4800, {off(0, 50), off(1, 70)}); m.modo(false, 60);
		const auto s = tocar(m, 480000, {cc(0, 64, 0)});
		ver(pico(s.l, 470000) < 1e-4, "cambiar de modo con el pedal no deja notas", pico(s.l, 470000));
	}
	{
		Motor m; m.ajustar(1, {false}); tocar(m, 9600, {on(0, 69)});
		auto salto = [](const Audio& x) { double d = 0; for(size_t i = 1; i < x.size(); ++i) d = std::max(d, std::abs(double(x[i]) - x[i - 1])); return d; };
		m.ajustar(0, {true, 1, 0}); tocar(m, 9600); const double quieto = salto(tocar(m, 9600).l);
		m.ajustar(0, {true, 1, -1}); const auto x = tocar(m, 9600); const double mueve = salto(x.l);
		ver(mueve < quieto * 1.5, "mover el paneo no da saltos", mueve / quieto);
		m.ajustar(0, {false}); ver(pico(tocar(m, 9600).l, 4800) == 0, "apagar un lado lo calla");
	}
}

// Dos copias a distinta frecuencia no se pisan
static void frecuencias()
{
	const std::vector<Evento> frase = {on(0, 50), on(900, 69), off(20000, 50)};
	const double sr[2] = {44100, 96000};
	Estereo solo[2];
	for(int i = 0; i < 2; ++i) { Motor m(sr[i]); m.ponerVoz(0, rica()); solo[i] = tocar(m, 40000, frase); }

	Motor a(sr[0]), b(sr[1]);
	a.ponerVoz(0, rica()); b.ponerVoz(0, rica());
	Estereo x{Audio(40000), Audio(40000)}, y = x;
	for(int i = 0; i < 40000; i += 400)
	{
		std::vector<Evento> v;
		for(auto e : frase) if(e.muestra >= i && e.muestra < i + 400) { e.muestra -= i; v.push_back(e); }
		a.procesar(&x.l[i], &x.r[i], 400, v.data(), int(v.size()));
		b.procesar(&y.l[i], &y.r[i], 400, v.data(), int(v.size()));
	}
	ver(x.l == solo[0].l && y.l == solo[1].l, "44,1 y 96 kHz alternados, igual que solos");

	bool bien = true;
	for(int vuelta = 0; vuelta < 10; ++vuelta)
	{
		Estereo s[2];
		std::thread t[2];
		for(int i = 0; i < 2; ++i) t[i] = std::thread([&, i] { Motor m(sr[i]); m.ponerVoz(0, rica()); s[i] = tocar(m, 40000, frase, 64); });
		for(auto& h : t) h.join();
		bien &= s[0].l == solo[0].l && s[1].l == solo[1].l;
	}
	ver(bien, "44,1 y 96 kHz en dos hilos, igual que solos");
}

// Editar con una nota sonando, como lo hace la automatización: en cada bloque
static void editar()
{
	constexpr int Op1 = 5 * 21;
	const auto corrida = [](const Voz& inicial, int bloques, auto cambio) {
		Lado l; l.ponerVoz(inicial); l.notaOn(60, 100);
		Audio x(size_t(bloques) * 64);
		Voz v = inicial;
		for(int i = 0; i < bloques; ++i)
		{
			if(cambio(v, i)) l.editarVoz(v);
			l.bloque(x.data() + i * 64);
		}
		return x;
	};
	const auto nada = [](Voz&, int) { return false; };
	const auto final = [](const Audio& x) { return pico(x, x.size() - 100 * 64); };

	Voz lenta = rica();	// ataque lento y un tercer tramo casi quieto
	for(int op = 0; op < 6; ++op) { lenta.p[op * 21] = 35; lenta.p[op * 21 + 2] = 0; lenta.p[op * 21 + 6] = 90; }
	ver(corrida(lenta, 1500, nada) == corrida(lenta, 1500, [](Voz&, int) { return true; }), "editar sin cambiar nada no toca la nota");

	Voz seno; seno.p[Op1] = 35; seno.p[Op1 + 2] = 0; seno.p[Op1 + 6] = 90;
	const auto quieto = corrida(seno, 1500, nada);
	ver(quieto == corrida(seno, 1500, [](Voz& v, int i) { v.p[135] = uint8_t(i % 8); return true; }), "automatizar otro control no corta el ataque", pico(quieto));

	const auto conNivel = [&](int n) { Voz v = seno; v.p[Op1 + 16] = uint8_t(n); return final(corrida(v, 1500, nada)); };
	const auto parecido = [](double a, double b) { return std::abs(a / b - 1) < .03; };	// el ataque dura distinto según el nivel
	for(const int cuando : {5, 100, 1000})	// en el ataque y después
	{
		const double a = final(corrida(seno, 1500, [=](Voz& v, int i) { v.p[Op1 + 16] = 70; return i == cuando; }));
		ver(parecido(a, conNivel(70)), "bajar un nivel se oye enseguida", a / conNivel(70));
	}
	const double b = final(corrida(seno, 1500, [](Voz& v, int i) { v.p[Op1 + 16] = uint8_t(i < 1200 ? i % 100 : 99); return i <= 1200; }));
	ver(parecido(b, conNivel(99)), "y al volver, vuelve al mismo lugar", b / conNivel(99));

	Voz mudo = seno; mudo.p[Op1 + 16] = 0;
	const double e = final(corrida(mudo, 1500, [](Voz& v, int i) { v.p[Op1 + 16] = 99; return i == 100; }));
	ver(parecido(e, conNivel(99)), "un operador que arranca en cero entra con su ataque", e / conNivel(99));
	Voz piano = seno; piano.p[Op1] = 99; piano.p[Op1 + 1] = 99; piano.p[Op1 + 2] = 25; piano.p[Op1 + 6] = 0;
	const double f = final(corrida(piano, 1000, nada));
	const double g = final(corrida(piano, 1000, [](Voz& v, int i) { v.p[Op1 + 16] = uint8_t(i < 800 ? i % 100 : 99); return i <= 800; }));
	ver(f > .001 && parecido(g, f), "un piano no se apaga porque el nivel pase por cero", g / f);
	{	// soltada y terminada: subir el nivel no la revive
		Lado l; Voz v = seno; v.p[Op1] = 99; v.p[Op1 + 3] = 90; v.p[Op1 + 16] = 50;
		l.ponerVoz(v); l.notaOn(60, 100); tocar(l, 200); l.notaOff(60); tocar(l, 1000);
		v.p[Op1 + 16] = 99; l.editarVoz(v);
		ver(pico(tocar(l, 500)) == 0, "subir un nivel no revive una nota terminada");
	}

	Voz otra = seno; otra.p[Op1 + 6] = 70; otra.p[Op1 + 2] = 99;
	const double c = final(corrida(seno, 1500, [&](Voz& v, int i) { v = otra; return i == 1000; }));
	ver(parecido(c, final(corrida(otra, 1500, nada))), "editar el sostenido mueve la nota sostenida", c);
	const double d = final(corrida(seno, 1500, [](Voz& v, int i) { v.p[Op1 + 1] = 98; return i == 5; }));
	ver(parecido(d, conNivel(99)), "editar la envolvente en el ataque no lo saltea", d / conNivel(99));
}

static void salida()
{
	const std::vector<Evento> e{on(0, 60), on(0, 67)};
	const auto hacer = [&](auto antes) { Motor m; m.ponerVoz(0, rica()); m.ponerVoz(1, rica()); antes(m); return tocar(m, 48000, e); };
	const auto base = hacer([](Motor&) {});
	const auto uno = hacer([](Motor& m) { m.salida(1); });
	ver(uno.l == base.l && uno.r == base.r && pico(base.l) > .01, "salida en 1 no cambia nada");

	Motor m; m.ponerVoz(0, rica()); m.ponerVoz(1, rica());
	tocar(m, 9600, e);
	m.salida(0);
	const auto baja = tocar(m, 19200);
	ver(pico(baja.l, 9600) == 0 && pico(baja.r, 9600) == 0 && pico(baja.l) > 0, "salida en 0 llega a silencio");
	m.salida(1);
	tocar(m, 9600);
	const auto vuelve = tocar(m, 19200);
	ver(pico(vuelve.l) > .01, "y al volver, suena", pico(vuelve.l));

	// Un seno: al mover la salida, el mayor escalón entre muestras no crece más que el volumen
	constexpr int Op1 = 5 * 21;
	Voz seno; seno.p[Op1] = 99; seno.p[Op1 + 6] = 99; seno.p[Op1 + 5] = 99; seno.p[Op1 + 4] = 99;
	const auto escalon = [](const Audio& x) { double q = 0; for(size_t i = 1; i < x.size(); ++i) q = std::max(q, std::abs(double(x[i]) - x[i - 1])); return q; };
	Motor s; s.ajustar(1, {false}); s.ponerVoz(0, seno);
	tocar(s, 9600, {on(0, 60)});
	const double quieto = escalon(tocar(s, 9600).l);
	double mueve = 0;
	for(int i = 0; i < 40; ++i) { s.salida(i % 2 ? 1.f : 0.f); mueve = std::max(mueve, escalon(tocar(s, 1280).l)); }
	ver(quieto > 0 && mueve < quieto * 1.2, "mover la salida no hace ruido", mueve / quieto);
}

// Dos operadores conectados y casi afinados igual dan, además de la nota, una onda de menos de 1 Hz que no se oye
static void continua()
{
	constexpr int Op1 = 5 * 21, Op2 = 4 * 21;
	const auto unLado = [](const Voz& v, int nota, double sr) { Motor m(sr); m.ajustar(1, {false}); m.ajustar(0, {true, 1, -1}); m.ponerVoz(0, v); m.preparar(sr); return tocar(m, int(sr * 4), {on(0, nota), off(int(sr * 3), nota)}); };
	const auto lento = [](const Audio& x, double sr) {	// lo que queda por debajo de 2 Hz, después de medio segundo
		const double k = 1 - std::exp(-2 * 3.14159265 * 2 / sr); double a = 0, b = 0, m = 0;
		for(size_t i = 0; i < size_t(sr * 3); ++i) { a += k * (x[i] - a); b += k * (a - b); if(i > sr / 2) m = std::max(m, std::abs(b)); }
		return m;
	};
	Voz bate;
	bate.p[Op2 + 16] = 88; bate.p[Op2 + 20] = 14; bate.p[Op1 + 20] = 0;
	for(double sr : {44100., 48000., 96000.})
	{
		const auto x = unLado(bate, 48, sr).l;
		ver(pico(x) > .01 && lento(x, sr) < pico(x) * .06, "sin onda inaudible", lento(x, sr) / pico(x));
		ver(pico(x, size_t(sr * 3.9)) < 1e-6, "y se calla al soltar", pico(x, size_t(sr * 3.9)));
	}
	const auto fuerza = [](const Audio& x) { double q = 0; for(size_t i = 48000; i < 96000; ++i) q += x[i] * double(x[i]); return std::sqrt(q); };
	Lado::frecuencia(48000);
	for(const auto& [nota, tope] : {std::pair{24, .5}, {36, .15}, {60, .02}})
	{
		Lado l; l.ponerVoz(Voz()); l.notaOn(nota, 100, 0);
		const double db = 20 * std::log10(fuerza(unLado(Voz(), nota, 48000).l) / fuerza(tocar(l, 2250)));
		ver(std::abs(db) < tope, "los graves quedan como estaban, en dB", db);
	}
	Lado::frecuencia(48000);
}

// Mono, Glide y el rango del pitch bend
struct Armado : Lado { Armado(bool m, int g, const Voz& v, double sr) { ponerVoz(v); mono(m); glide(g, sr); } };
static void unaPorVez()
{
	const double sr = 48000;
	Lado::frecuencia(sr);
	const auto nota = [](int n) { return 440 * std::exp2((n - 69) / 12.); };
	const auto lado = [&](bool mono, int glide, Voz v = Voz()) { return Armado(mono, glide, v, sr); };
	const auto cerca = [&](const Audio& x, int n) { return std::abs(cents(hz(x, sr), hz([&] { Lado l; l.notaOn(n, 100); tocar(l, 20); return tocar(l, 200); }(), sr))); };
	{
		auto l = lado(true, 0);
		l.notaOn(60, 100); tocar(l, 50);
		l.notaOn(67, 100); const double sube = cerca(tocar(l, 200), 67);
		l.notaOn(64, 100); const double otra = cerca(tocar(l, 200), 64);
		l.notaOff(64); const double vuelve = cerca(tocar(l, 200), 67);
		l.notaOff(60); const double sigue = cerca(tocar(l, 200), 67);
		l.notaOff(67); const auto fin = tocar(l, 3000);
		ver(sube < 1 && otra < 1, "mono: suena sólo la última", std::max(sube, otra));
		ver(vuelve < 1 && sigue < 1, "al soltarla vuelve a la que sigue apretada", std::max(vuelve, sigue));
		ver(pico(fin, fin.size() - 6400) < 1e-6, "y al soltar todas se calla", pico(fin, fin.size() - 6400));
	}
	{	// ataque lento: ligada no arranca de nuevo, suelta sí
		Voz v; for(int op = 0; op < 6; ++op) v.p[size_t(op * 21)] = 45;
		auto l = lado(true, 0, v);
		l.notaOn(60, 100); const double lleno = pico(tocar(l, 1500), 90000);
		l.notaOn(62, 100); const double ligada = pico(tocar(l, 4));
		l.notaOff(62); l.notaOff(60); tocar(l, 1500);
		l.notaOn(62, 100); const double suelta = pico(tocar(l, 4));
		ver(ligada > lleno * .8 && suelta < lleno * .2, "ligada sigue la envolvente; suelta, arranca de nuevo", ligada / lleno);
	}
	{	// la misma tecla dos veces, y más teclas de las que entran
		auto l = lado(true, 0);
		l.notaOn(60, 100); l.notaOn(60, 100); l.notaOff(60);
		const double queda = pico(tocar(l, 200), 6400);
		l.notaOff(60);
		for(int i = 0; i < 100; ++i) l.notaOn(20 + i, 100);
		tocar(l, 20);
		for(int i = 0; i < 100; ++i) l.notaOff(20 + i);
		const auto fin = tocar(l, 3000);
		ver(queda > .01 && pico(fin, fin.size() - 6400) < 1e-6, "teclas repetidas o de más: no queda ninguna pegada", queda);
	}
	{
		auto l = lado(true, 0);
		l.pedal(true); l.notaOn(60, 100); tocar(l, 20); l.notaOff(60);
		const double con = pico(tocar(l, 500), 25600);
		l.pedal(false); const auto fin = tocar(l, 3000);
		l.notaOn(60, 100); tocar(l, 20); l.mono(false);
		const auto cambio = tocar(l, 3000);
		ver(con > .01 && pico(fin, fin.size() - 6400) < 1e-6, "el pedal la sostiene", con);
		ver(pico(cambio, cambio.size() - 6400) < 1e-6, "cambiar de modo suelta lo que suena", pico(cambio, cambio.size() - 6400));
	}
	for(const bool mono : {false, true})
		for(const double f : {44100., 96000.})	// en 99 van 8,96 semitonos por segundo: una octava tarda 1,34 s
		{
			Lado::frecuencia(f);
			Lado l; l.mono(mono); l.glide(99, f);
			l.notaOn(60, 100); tocar(l, 50);
			if(!mono) { l.notaOff(60); }
			l.notaOn(72, 100);
			tocar(l, int(.6 * f / 64));
			if(!mono) tocar(l, 0);
			const auto x = tocar(l, int(.1 * f / 64));	// por el medio: de 5,4 a 6,3 semitonos
			const double esta = 1200 * std::log2(hz(x, f) / nota(60)) / 100;
			tocar(l, int(f / 64));
			const double llega = 1200 * std::log2(hz(tocar(l, int(.2 * f / 64)), f) / nota(72));
			ver(std::abs(esta - 5.9) < .35 && std::abs(llega) < 5, mono ? "glide en mono: a mitad de camino, y llega" : "glide sin mono: a mitad de camino, y llega", esta);
		}
	Lado::frecuencia(sr);
	{
		auto con = lado(false, 60), sin = lado(false, 0);
		con.notaOn(60, 100); sin.notaOn(60, 100);
		ver(tocar(con, 100) == tocar(sin, 100), "la primera nota no se desliza");
		con.soltarTodo(); sin.soltarTodo(); tocar(con, 2000); tocar(sin, 2000);
		con.notaOn(72, 100); sin.notaOn(72, 100);
		ver(cerca(tocar(con, 200), 72) < 1, "ni la primera después de parar");
		auto a = lado(true, 99);
		a.notaOn(60, 100); tocar(a, 20); a.notaOn(84, 100); tocar(a, 20); a.glide(0, sr); tocar(a, 1);
		const double salta = cerca(tocar(a, 200), 84);
		ver(salta < 1, "apagarlo a mitad de camino salta a la nota", salta);
	}
	for(const int rango : {1, 2, 12, 24})
	{
		Lado l; l.rangoBend(rango); l.notaOn(60, 100); l.bend(16383); tocar(l, 20);
		const double sube = cents(hz(tocar(l, 300), sr), nota(60)); l.bend(0); tocar(l, 5);
		const double baja = cents(hz(tocar(l, 600), sr), nota(60));
		ver(std::abs(sube - rango * 100) < 4 && std::abs(baja + rango * 100) < 4, "rango del pitch bend, en cents", sube);
	}
	{	// cualquier cosa, con las ruedas y los controles moviéndose
		std::mt19937 r(7); const auto azar = [&](int n) { return int(r() % unsigned(n)); };
		Motor m(sr); m.ponerVoz(0, rica()); m.ponerVoz(1, rica());
		double alto = 0;
		for(int i = 0; i < 1500; ++i)
		{
			if(!azar(12)) for(int s = 0; s < 2; ++s) m.ajustar(s, {true, .8f, 0, 0, azar(7) - 3, azar(2) == 1, azar(100)});
			if(!azar(20)) m.rangoBend(1 + azar(24));
			std::vector<Evento> e{azar(2) ? on(0, azar(128), 1 + azar(127)) : off(0, azar(128))};
			if(!azar(9)) e.push_back(cc(0, 64, azar(2) * 127));
			if(!azar(6)) e.push_back({0, {0xe0, uint8_t(azar(128)), uint8_t(azar(128))}});
			const auto s = tocar(m, 64 + azar(400), e);
			alto = std::max({alto, pico(s.l), pico(s.r)});
		}
		m.soltarTodo();
		const auto fin = tocar(m, int(sr * 20));
		ver(std::isfinite(alto) && alto > .01 && pico(fin.l, fin.l.size() - 4800) < 1e-5, "mil quinientos cambios al azar: ni ruidos raros ni notas pegadas", alto);
	}
}

// Con Osc Sync, cada golpe arranca la onda de cero aunque la voz todavía suene
static void golpes()
{
	Voz v = rica();
	v.p[135] = v.p[139] = v.p[140] = 0;
	v.p[136] = 1;
	for(const double sr : {44100., 48000., 96000., 192000.})
	{
		Lado::frecuencia(sr);
		const int paso = int(sr * .12 / 64), cola = int(sr * .012);
		for(const bool mono : {true, false})
			for(const int cuantos : {20, 40})	// sin Mono, desde el 17 se reusan las voces
			{
				Lado l; l.ponerVoz(v); l.mono(mono);
				Audio uno;
				double peor = 0, primero = 0, salto = 0;	// el salto más grande entre dos muestras, al empezar el golpe
				for(int k = 0; k < cuantos; ++k)
				{
					l.notaOn(36, 100);
					Audio x = tocar(l, paso * 2 / 3);
					if(mono)
					{
						if(!k) uno = x;
						for(size_t i = size_t(cola); i < x.size(); ++i) peor = std::max(peor, std::abs(double(x[i] - uno[i])));
					}
					auto& s = k ? salto : primero;
					for(size_t i = 1; i < size_t(cola); ++i) s = std::max(s, std::abs(double(x[i] - x[i - 1])));
					l.notaOff(36);
					tocar(l, paso / 3);
				}
				if(mono) ver(peor < 1e-4, "golpes iguales en Mono: suenan iguales", peor);
				ver(salto < primero * 1.3, "el golpe no hace chasquido: arranca como el primero", salto / primero);
			}
	}
	Lado::frecuencia(48000);

	v.p[136] = 0;	// sin Osc Sync, la onda sigue por donde iba
	Lado l; l.ponerVoz(v); l.mono(true);
	l.notaOn(36, 100); const auto a = tocar(l, 60); l.notaOff(36); tocar(l, 31);
	l.notaOn(36, 100); const auto b = tocar(l, 60);
	double distinto = 0;
	for(size_t i = 600; i < a.size(); ++i) distinto = std::max(distinto, std::abs(double(a[i] - b[i])));
	ver(distinto > .01, "sin Osc Sync, los golpes siguen libres", distinto);

	v.p[136] = 1;	// golpes más seguidos que la cola, y callar en el medio
	Lado r; r.ponerVoz(v); r.mono(true);
	Audio x;
	for(int k = 0; k < 200; ++k) { r.notaOn(36 + k % 5, 100); const auto t = tocar(r, 1 + k % 3); x.insert(x.end(), t.begin(), t.end()); r.notaOff(36 + k % 5); }
	ver(pico(x) < 1, "doscientos golpes pegados: no se suman sin fin", pico(x));
	r.notaOn(36, 100); r.callar();
	ver(pico(tocar(r, 40)) == 0, "callar también apaga la cola", 0);
}

int main()
{
	Lado::frecuencia(48000);
	unaVoz();
	bancos();
	escribir();
	lado();
	motor();
	salida();
	continua();
	cambios();
	editar();
	frecuencias();
	unaPorVez();
	golpes();
	std::printf("%d fallas\n", fallas);
	return fallas != 0;
}
