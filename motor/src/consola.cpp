// Deja WAV de prueba, o mide nivel y carga:
//   gb1_consola BANCO PRESET_A PRESET_B CARPETA
//   gb1_consola BANCO medir
//   gb1_consola BANCO medirmod
//   gb1_consola BANCO modular CARPETA
#include "motor.h"
#include "wav.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>

namespace
{
constexpr int SR = 48000;
struct Audio { std::vector<float> l, r; };

Audio render(Motor& m, const std::vector<Evento>& e, int n)
{
	Audio s{std::vector<float>(n), std::vector<float>(n)};
	m.procesar(s.l.data(), s.r.data(), n, e.data(), int(e.size()));
	return s;
}
float pico(const Audio& a)
{
	float m = 0;
	for(const auto* c : {&a.l, &a.r}) for(float x : *c) m = std::max(m, std::abs(x));
	return m;
}

void medir(const Banco& b)
{
	std::vector<float> p;
	for(const auto& v : b)
	{
		Motor m(SR);
		m.ponerVoz(0, v);
		m.ajustar(1, {false});
		m.ajustar(0, {true, 1, -1});
		m.preparar(SR);
		std::vector<Evento> e;
		for(int n : {48, 55, 60, 64}) e.push_back({0, {0x90, uint8_t(n), 100}});
		p.push_back(pico(render(m, e, SR * 3)));
	}
	std::sort(p.begin(), p.end());
	std::printf("pico de un lado, acorde de 4: medio %.2f, 3 de 4 presets hasta %.2f, maximo %.2f\n", p[16], p[24], p[31]);

	for(int sr : {44100, 48000, 96000})
	{
		double suma = 0, peor = 0;
		for(int k = 0; k < 32; ++k)
		{
			Motor m(sr);
			m.ponerVoz(0, b[k]);
			m.ponerVoz(1, b[(k + 7) % 32]);
			std::vector<Evento> e;
			for(int i = 0; i < 16; ++i) e.push_back({0, {0x90, uint8_t(36 + i * 3), 100}});
			std::vector<float> l(512), r(512);
			const int vueltas = sr / 512;
			const auto t = std::chrono::steady_clock::now();
			for(int i = 0; i < vueltas; ++i) m.procesar(l.data(), r.data(), 512, e.data(), i ? 0 : 16);
			const double c = 100 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / (vueltas * 512. / sr);
			suma += c;
			peor = std::max(peor, c);
		}
		std::printf("%d Hz, 32 voces: %.1f %% de un nucleo, peor %.1f %%\n", sr, suma / 32, peor);
	}
}

// ---- Modulación

using namespace mod;
Destino deVoz(int lado, int byte) { return {Destino::DeVoz, int8_t(lado), int16_t(byte)}; }
void sumar(Mapa& m, Fuente s, Destino d, float q, bool bipolar = false) { m.c[size_t(m.n++)] = {s, d, q, bipolar, false}; }
bool modula(const Voz& v, int op) { return conexiones(v.p[134])[size_t(op)] & 3; }	// op: de 0 a 5, como en la voz
void brillo(Mapa& m, const Voz& v, Fuente s, float q, bool bipolar = false)	// todos los moduladores juntos
{
	for(int op = 0; op < 6; ++op)
		if(modula(v, op))
			sumar(m, s, deVoz(0, op * 21 + 16), q, bipolar);
}

// 32 notas, cuatro efectos y 16 conexiones, contra lo mismo sin conexiones. Alternadas, y vale la mejor de cada una.
void medirMod(const Banco& b)
{
	Mapa m;
	for(int i = 0; i < 6; ++i) sumar(m, Fuente(Lfo1 + i % 4), deVoz(i % 2, i * 21 + 16), -.3f);
	for(int i = 0; i < 3; ++i) sumar(m, Env1, deVoz(i % 2, i * 21 + 19), .2f);
	sumar(m, Random, deVoz(0, 135), .5f, true);
	sumar(m, Lfo2, deVoz(1, 16), .2f, true);
	sumar(m, Rnd1, {Destino::Mezcla, 0, Pan}, .8f, true);
	sumar(m, Lfo4, {Destino::Mezcla, 1, Vol}, -.4f);
	sumar(m, Mac1, {Destino::Efecto, 0, 1}, .3f);
	sumar(m, Rnd2, {Destino::Efecto, 0, fx::Perillas}, .3f, true);
	sumar(m, Velocity, {Destino::Perilla, 0, 0}, .3f);
	m.lfo[1].modo = m.lfo[3].modo = Trigger;
	const auto una = [&](bool con) {
		Motor x(SR);
		x.ponerVoz(0, b[0]); x.ponerVoz(1, b[7]);
		const int tipos[] = {fx::Chorus, fx::Filter, fx::Delay, fx::Reverb};
		for(int i = 0; i < 4; ++i) { fx::Ajuste f; f.tipo = tipos[i]; for(size_t k = 0; k < fx::Perillas; ++k) f.p[k] = fx::ficha(f.tipo).p[k].inicial; x.efecto(i, f); }
		if(con) x.modulacion(m);
		std::vector<Evento> e;
		for(int i = 0; i < 16; ++i) e.push_back({0, {0x90, uint8_t(36 + i * 3), 100}});
		render(x, e, SR / 10);
		const auto t = std::chrono::steady_clock::now();
		render(x, {}, SR * 2);
		return 50 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
	};
	double sin = 1e9, con = 1e9;
	for(int i = 0; i < 12; ++i) { sin = std::min(sin, una(false)); con = std::min(con, una(true)); }
	std::printf("32 notas y 4 efectos: %.2f %% de un nucleo; con 16 conexiones %.2f %% (%.0f %% mas)\n", sin, con, 100 * (con / sin - 1));
}

struct Toque { double t; int nota, fuerza; };	// fuerza 0: soltar
std::vector<Toque> acorde(double dura) { return {{0, 48, 95}, {0, 55, 90}, {0, 60, 90}, {0, 64, 90}, {dura, 48, 0}, {dura, 55, 0}, {dura, 60, 0}, {dura, 64, 0}}; }
std::vector<Toque> arpegio(double dura)
{
	std::vector<Toque> v;
	const int n[] = {48, 60, 55, 63, 67, 60, 58, 72};
	for(int i = 0; i * .25 < dura; ++i) { v.push_back({i * .25, n[i % 8], i % 4 ? 85 : 110}); v.push_back({i * .25 + .2, n[i % 8], 0}); }
	return v;
}

// Primero sin modular y después modulado, con las mismas notas
bool audio(const std::string& nombre, const Voz& v, const Mapa& m, const std::vector<Toque>& toques, double dura, const fx::Ajuste& f = {}, const std::function<void(Mapa&, Motor&, double)>& mano = {})
{
	Audio s;
	for(const bool con : {false, true})
	{
		Motor x(SR);
		x.ponerVoz(0, v); x.ajustar(0, {true, .8f, 0}); x.ajustar(1, {false});
		x.efecto(0, f);
		x.preparar(SR);
		x.tempo(120, 4);
		Mapa mapa = m;
		if(con) x.modulacion(mapa);
		size_t k = 0;
		for(int i = 0; i < int((dura + 1.5) * SR); i += 256)
		{
			std::vector<Evento> e;
			for(; k < toques.size() && toques[k].t * SR <= i; ++k) e.push_back({0, {uint8_t(toques[k].fuerza ? 0x90 : 0x80), uint8_t(toques[k].nota), uint8_t(toques[k].fuerza)}});
			if(con && mano) mano(mapa, x, double(i) / SR);
			const auto p = render(x, e, 256);
			s.l.insert(s.l.end(), p.l.begin(), p.l.end());
			s.r.insert(s.r.end(), p.r.begin(), p.r.end());
		}
	}
	const float g = .7f / std::max(pico(s), 1e-6f);
	for(auto* c : {&s.l, &s.r}) for(float& x : *c) x *= g;
	std::printf("%s: %s, %.0f s\n", nombre.c_str(), v.nombre().c_str(), double(s.l.size()) / SR);
	return guardarWav(nombre, s.l, s.r, SR);
}

bool audios(const Banco& b, const std::string& carpeta)
{
	const Voz &ob = b[8], &pad = b[30];
	bool bien = true;
	const auto nombre = [&](const char* n) { return carpeta + "/" + n + ".wav"; };
	{ Mapa m; brillo(m, ob, Lfo1, -.45f); m.lfo[0].rate = 38; bien &= audio(nombre("1-brillo-con-lfo"), ob, m, acorde(6), 6); }
	{ Mapa m; brillo(m, ob, Random, .6f, true); bien &= audio(nombre("2-brillo-al-azar-por-nota"), ob, m, arpegio(5), 5); }
	{ Mapa m; for(int i = 0; i < 4; ++i) sumar(m, Keyboard, {Destino::Mezcla, 0, Pan}, 1, true); bien &= audio(nombre("3-paneo-segun-la-tecla"), ob, m, arpegio(5), 5); }
	{ Mapa m; Voz v = ob; for(int op = 0; op < 6; ++op) if(modula(v, op)) v.p[size_t(op * 21 + 16)] = uint8_t(std::max(0, v.p[size_t(op * 21 + 16)] - 35)); brillo(m, v, Env1, .5f); m.env[0] = {0, 30, 45, 10, 40}; bien &= audio(nombre("4-envolvente-por-nota"), v, m, arpegio(5), 5); }
	{ Mapa m; fx::Ajuste f; f.tipo = fx::Delay; f.sync = true; f.div = 3; f.p = {42, 0, 65, 100, 70}; sumar(m, Mac1, {Destino::Efecto, 0, 1}, .5f);
		bien &= audio(nombre("5-macro-abre-el-delay"), ob, m, arpegio(5), 5, f, [](Mapa& q, Motor& x, double t) { q.mac[0] = float(std::clamp((t - 1) / 3, 0., 1.)); x.modulacion(q); }); }
	{ Mapa m; sumar(m, Rnd1, {Destino::Mezcla, 0, Cents}, .35f, true); m.rnd[0].rate = 62; bien &= audio(nombre("6-afinacion-al-azar"), pad, m, acorde(6), 6); }
	{ Mapa m; Voz v = ob; for(int op = 0; op < 6; ++op) if(modula(v, op)) v.p[size_t(op * 21 + 16)] = uint8_t(std::max(0, v.p[size_t(op * 21 + 16)] - 35)); brillo(m, v, Wheel, .5f);
		bien &= audio(nombre("7-mod-wheel-en-el-brillo"), v, m, acorde(6), 6, {}, [](Mapa&, Motor& x, double t) { const Evento e{0, {0xb0, 1, uint8_t(127 * (.5 - .5 * std::cos(t / 6 * 2 * 3.14159265)))}}; x.procesar(nullptr, nullptr, 0, &e, 1); }); }
	return bien;
}
}

int main(int c, char** a)
{
	std::vector<uint8_t> d;
	if(FILE* f = c > 2 ? std::fopen(a[1], "rb") : nullptr)
	{
		for(int x; (x = std::fgetc(f)) != EOF;) d.push_back(uint8_t(x));
		std::fclose(f);
	}
	const auto b = leerBanco(d.data(), d.size());
	if(!b) { std::puts("uso: gb1_consola BANCO PRESET_A PRESET_B CARPETA | gb1_consola BANCO medir"); return 1; }
	const std::string que = a[2];
	if(c == 3) { que == "medirmod" ? medirMod(*b) : medir(*b); return 0; }
	if(c == 4 && que == "modular") return audios(*b, a[3]) ? 0 : 1;
	if(c != 5) return 1;
	const int pa = std::atoi(a[2]) - 1, pb = std::atoi(a[3]) - 1;
	if(pa < 0 || pa > 31 || pb < 0 || pb > 31) return 1;

	// La menor, fa, do, sol: bajo, acorde y una melodía arriba
	const int acordes[4][4] = {{45, 57, 60, 64}, {41, 57, 60, 65}, {48, 55, 60, 64}, {43, 55, 59, 62}}, melodia[8] = {76, 72, 77, 69, 79, 76, 74, 71};
	constexpr int Compas = SR * 5 / 2;
	std::vector<Evento> e;
	for(int i = 0; i < 4; ++i)
	{
		for(int n : acordes[i]) e.push_back({i * Compas, {0x90, uint8_t(n), 90}});
		for(int k = 0; k < 2; ++k)
		{
			const int t = i * Compas + Compas / 4 + k * Compas / 2 * 3 / 4, n = melodia[i * 2 + k];
			e.push_back({t, {0x90, uint8_t(n), 100}});
			e.push_back({t + Compas / 4, {0x80, uint8_t(n), 0}});
		}
		for(int n : acordes[i]) e.push_back({(i + 1) * Compas - SR / 20, {0x80, uint8_t(n), 0}});
	}
	std::stable_sort(e.begin(), e.end(), [](const Evento& x, const Evento& y) { return x.muestra < y.muestra; });

	const struct { const char* nombre; bool on[2], split; } casos[] = {
		{"1-dual", {true, true}, false}, {"2-solo-a", {true, false}, false}, {"3-solo-b", {false, true}, false}, {"4-split", {true, true}, true}};
	std::printf("A: %s, izquierda\nB: %s, derecha\n", (*b)[pa].nombre().c_str(), (*b)[pb].nombre().c_str());
	for(const auto& k : casos)
	{
		Motor m(SR);
		m.ponerVoz(0, (*b)[pa]);
		m.ponerVoz(1, (*b)[pb]);
		m.ajustar(0, {k.on[0], .8f, -1});
		m.ajustar(1, {k.on[1], .8f, 1});
		m.modo(k.split, 66);
		m.preparar(SR);
		const auto s = render(m, e, Compas * 4 + SR * 2);
		if(!guardarWav(std::string(a[4]) + "/" + k.nombre + ".wav", s.l, s.r, SR)) { std::puts("no se pudo guardar"); return 1; }
		std::printf("%s.wav, pico %.2f\n", k.nombre, pico(s));
	}
	return 0;
}
