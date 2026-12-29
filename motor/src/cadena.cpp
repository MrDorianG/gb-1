// Los efectos. Licencia: GPL v3.
//
// Chorus y Reverb están adaptados de Mutable Instruments (github.com/pichenettes/eurorack):
// rings/dsp/fx/ensemble.h y clouds/dsp/fx/reverb.h. Cambios: decimales en vez de 12 y 16 bits, cualquier
// frecuencia de muestreo, Size, Pre-delay, y las voces del chorus corridas entre izquierda y derecha.
//
// Copyright 2014 Emilie Gillet (emilie.o.gillet@gmail.com)
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation
// the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and
// to permit persons to whom the Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of
// the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
// CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
// IN THE SOFTWARE.
//
// Compressor está adaptado de Vital (github.com/mtytel/vital, src/synthesis/effects/compressor.cpp),
// Copyright 2013-2019 Matt Tytel, GPL v3 o posterior: las tres bandas y sus cortes, cómo mide cada una, y
// subir lo flojo además de bajar lo fuerte, cada cosa con su medida, y los valores de inicio. Cambios: dos bandas, una sola, limitador, Attack y Release en milisegundos,
// y una sola medida para los dos canales y para A y B, así no se mueve la imagen.
#include "cadena.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <new>
#include <utility>

namespace fx
{
namespace
{
constexpr float Pi = 3.14159265f, Callado = 1e-7f;
constexpr double MaxDemora = 8;	// segundos: dos compases desde 60 BPM, cuatro desde 120
constexpr double MemoriaCorta = .5;	// la de los demás efectos
// Los largos de la reverb de Clouds, a 32 kHz: cuatro difusores, y dos mitades de dos difusores y una demora
constexpr int Largos[10] = {113, 162, 241, 399, 1653, 2038, 3411, 1913, 1663, 4782};
constexpr double VueltaReverb = (1653 + 2038 + 3411 + 1913 + 1663 + 4680) / 32000.;
constexpr float MinSize = .5f, MaxSize = 1.5f;

// ---- De la perilla al valor ----
float geo(float v, float a, float b) { return a * std::pow(b / a, v / 100); }
float ritmo(float v) { return geo(v, .05f, 10); }
float tono(float v) { return geo(v, 500, 18000); }
float tonoDrive(float v) { return geo(v, 300, 18000); }	// más grave: la distorsión da mucho agudo para sacar
float tiempo(float v) { return 10 + 1990 * v * v / 10000; }	// ms; la mitad de la perilla llega a 500, para afinar los cortos
float decae(float v) { return geo(v, .3f, 12); }	// segundos
float tamano(float v) { return MinSize + (MaxSize - MinSize) * v / 100; }

std::string escribir(const char* forma, float v)
{
	char s[32];
	std::snprintf(s, sizeof(s), forma, double(v));
	return s;
}
std::string tPor(float v) { return escribir("%.0f %%", v); }
std::string tVueltas(float v) { const float x = std::round(vueltas(v) * 100); return x == 0 ? "0 %" : escribir("%+.0f %%", x); }
std::string tHz(float x) { return x >= 999.5f ? escribir("%.1f kHz", x / 1000) : escribir(x >= 100 ? "%.0f Hz" : x >= 1 ? "%.1f Hz" : "%.2f Hz", x); }
std::string tRitmo(float v) { return tHz(ritmo(v)); }
std::string tTono(float v) { return tHz(tono(v)); }
std::string tTonoDrive(float v) { return tHz(tonoDrive(v)); }
std::string tTiempo(float v) { return escribir("%.0f ms", tiempo(v)); }
std::string tDecae(float v) { return escribir("%.1f s", decae(v)); }
std::string tMs(float v) { return escribir("%.0f ms", v); }
float centro(float v) { return geo(v, 100, 8000); }
float medio(float v) { return geo(v, 200, 6000); }
float db15(float v) { return v * .3f - 15; }
float db12(float v) { return v * .24f - 12; }
float dbDrive(float v) { return v * .4f - 24; }	// de -24 a +16 dB
// Hasta dónde llega Drive en cada forma, en dB. Las que se pliegan, más allá sólo dan siseo; Digital no recorta: agranda sus escalones
constexpr float TopeDrive[surge::Formas] = {48, 48, 48, 48, 48, 36, 48, 36, 36, 36, 36, 24};
float fuerzaDb(int forma, float v) { return v / 100 * TopeDrive[forma]; }
float fuerza(int forma, float v) { return std::pow(10.f, fuerzaDb(forma, v) / 20); }
float bits(float v) { return 4 + .12f * v; }
float muestreo(float v) { return geo(v, 30, 48000); }	// a 30 Hz el sonido se rompe: es a propósito
std::string tDb(float x) { return std::abs(x) < .05f ? std::string("0 dB") : escribir("%+.1f dB", x); }
std::string tCentro(float v) { return tHz(centro(v)); }
std::string tMedio(float v) { return tHz(medio(v)); }
float centroFlanger(float v) { return geo(v, 60, 4000); }
std::string tCentroFlanger(float v) { return tHz(centroFlanger(v)); }
std::string tQ(float v) { const float q = valorQ(v); return escribir(q < 9.95f ? "%.2f" : "%.1f", q); }
std::string tDb15(float v) { return tDb(db15(v)); }
std::string tDb12(float v) { return tDb(db12(v)); }
float corteGrave(float v) { return geo(v, 20, 8000); }
std::string tCorteGrave(float v) { return v <= 0 ? std::string("Off") : tHz(corteGrave(v)); }
std::string tDbFiltro(float v) { return tDb(fx::nivelFiltro(v)); }
std::string tDbDrive(float v) { return tDb(dbDrive(v)); }
std::string tBits(float v) { return escribir("%.0f", std::round(bits(v))); }
std::string tMuestreo(float v) { return tHz(muestreo(v)); }
float corte(float v) { return geo(v, 20, 20000); }
float db24(float v) { return v * .48f - 24; }
std::string tDb24(float v) { return tDb(db24(v)); }
std::string tMili(float x) { return escribir(x < .995f ? "%.2f ms" : x < 9.95f ? "%.1f ms" : "%.0f ms", x); }
float ataque(float v) { return geo(v, .1f, 100); }	// ms
float suelta(float v) { return geo(v, 1, 1000); }
std::string tAtaque(float v) { return tMili(ataque(v)); }
std::string tSuelta(float v) { return tMili(suelta(v)); }
float division2(float v) { return geo(v, 80, 5000); }
std::string tDivision(float v) { return tHz(division2(v)); }
std::string tTecho(float v) { return tDb(comp::techo(v)); }
std::string tCorte(float v) { return tHz(corte(v)); }
std::string tForma12(float v) { return surge::NombreForma[opcion(v, surge::Formas)]; }
std::string tFiltro12(float v) { return surge::NombreFiltro[opcion(v, surge::Filtros)]; }
// Las ondas del Tremolo, como una tabla: entre una y otra se mezclan
const char* const NombreOnda[5] = {"Sine", "Tri", "Saw", "Sqr", "Pulse"};
float ondaPura(int i, float x)	// x de 0 a 1
{
	switch(i)
	{
	case 0: return std::sin(x * 2 * Pi);
	case 1: return x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4;
	case 2: return 1 - 2 * x;
	case 3: return x < .5f ? 1.f : -1.f;
	default: return x < .2f ? 1.f : -1.f;
	}
}
std::string tForma(float v)
{
	const int i = std::min(3, int(v / 25));
	const float q = v / 25 - float(i);
	return q < .04f ? NombreOnda[i] : q > .96f ? NombreOnda[i + 1] : std::string(NombreOnda[i]) + " \xe2\x80\xba " + NombreOnda[i + 1];
}

const Ficha Fichas[Tipos] = {
	{"Empty", true, false, {}},
	{"Chorus", true, true, {{{"Rate", 57, tRitmo}, {"Mix", 40, tPor}, {"Depth", 36, tPor}, {"Width", 43, tPor}, {"Tone", 83, tTono}, {"Low Cut", 0, tCorteGrave}}}},
	{"Phaser", true, true, {{{"Rate", 38, tRitmo}, {"Mix", 100, tPor}, {"Depth", 60, tPor}, {"Feedback", 65, tVueltas, true}, {"Center", 50, tCentro}, {"Stereo", 50, tPor}}}},
	{"Tremolo", true, true, {{{"Rate", 86, tRitmo}, {"Depth", 50, tPor}, {"Shape", 0, tForma}, {"Stereo", 100, tPor}, {"Mix", 100, tPor}}}},
	{"Drive", true, false, {{{"Drive", 35, tPor}, {"Mix", 100, tPor}, {"Type", 0, tForma12, false, surge::Formas}, {"Tone", 82.5f, tTonoDrive}, {"Level", 60, tDbDrive, true, 0, 60}}}},
	{"EQ", true, false, {{{"Low", 50, tDb15, true}, {"High", 50, tDb15, true}, {"Mid", 50, tDb15, true}, {"Mid Freq", 45, tMedio}, {"Level", 50, tDb12, true}, {"Mid Q", QUno, tQ}}}},
	{"Filter", true, false, {{{"Cutoff", 67, tCorte}, {"Resonance", 35, tPor}, {"Type", 0, tFiltro12, false, surge::Filtros}, {"Mix", 100, tPor}, {"Level", 80, tDbFiltro, true, 0, 80}}}},
	{"Delay", true, true, {{{"Time", 42.5329f, tTiempo}, {"Mix", 30, tPor}, {"Feedback", 40, tPor}, {"Ping Pong", 100, tPor}, {"Tone", 65, tTono}, {"Low Cut", 0, tCorteGrave}}}},
	{"Reverb", true, false, {{{"Decay", 45, tDecae}, {"Mix", 30, tPor}, {"Size", 60, tPor}, {"Pre-delay", 20, tMs}, {"Damp", 65, tTono}, {"Low Cut", 0, tCorteGrave}}}},
	{"Crush", true, false, {{{"Bits", 100 * 8 / 12.f, tBits}, {"Mix", 100, tPor}, {"Rate", 89.5f, tMuestreo}, {"Level", 50, tDb12, true}, {}}}},
	{"Flanger", true, true, {{{"Rate", 30, tRitmo}, {"Mix", 80, tPor}, {"Depth", 80, tPor}, {"Feedback", 75, tVueltas, true}, {"Center", 34, tCentroFlanger}, {"Stereo", 25, tPor}}}},
	{"Compressor", true, false, {{{"High", 83.9583f, tDb24, true}, {"Mid", 74.375f, tDb24, true}, {"Low", 83.9583f, tDb24, true}, {"Attack", 38.2043f, tAtaque}, {"Release", 48.2386f, tSuelta}, {"Mix", 100, tPor}, {"Split", 38, tDivision}, {"Level", 50, tDb24, true}, {"Gain", 62.5f, tDb24, true}, {"Ceiling", 75, tTecho}}}},
};

// Los que dan lo mismo con la mezcla que con cada lado por separado. El Compressor también: mide la suma y mueve igual a los dos.
constexpr bool lineal(int t) { return t != Drive && t != Crush && t != Filter; }

struct TablaSeno
{
	float t[2049];
	TablaSeno() { for(int i = 0; i < 2049; ++i) t[i] = float(std::sin(i * 2 * 3.14159265358979 / 2048)); }
	float operator()(uint32_t fase) const
	{
		const uint32_t i = fase >> 21;
		return t[i] + (t[i + 1] - t[i]) * float(fase & 0x1fffff) * (1 / 2097152.f);
	}
};
const TablaSeno seno;
constexpr uint32_t Tercio = 1431655765u;
uint32_t vuelta(double x) { return uint32_t(int64_t(x * 4294967296.)); }

float pico(const Estereo& x)
{
	float m = 0;
	for(const auto& c : x)
		for(const float v : c)
			m = std::max(m, std::abs(v));
	return m;
}
}

namespace comp
{
const char* const Nombre[Modos] = {"3 Bands", "2 Bands", "1 Band", "Limiter"};
const DePuntos Iniciales = {{{-28, 90, -35, 80}, {-25, 85.7f, -36, 80}, {-30, 100, -35, 80}, {-24, 75, -50, 0}}};	// los de Vital, menos la de una banda
bool usa(const int modo, const int perilla)
{
	constexpr int Usa[Modos] = {
		1 << VolAlta | 1 << VolMedia | 1 << VolBaja | 1 << Ataque | 1 << Suelta | 1 << Mezcla,
		1 << VolAlta | 1 << VolBaja | 1 << Division | 1 << Ataque | 1 << Suelta | 1 << Mezcla,
		1 << Nivel | 1 << Ataque | 1 << Suelta | 1 << Mezcla,
		1 << Ganancia | 1 << Techo | 1 << Suelta};
	return Usa[std::clamp(modo, 0, Modos - 1)] >> perilla & 1;
}
float curva(const std::array<float, Puntos>& p, const float sube, const float baja)
{
	return std::clamp(std::max(0.f, p[UmbralSube] - sube) * p[RazonSube] / 100 - std::max(0.f, baja - p[UmbralBaja]) * p[RazonBaja] / 100, -60.f, 30.f);
}
float curva(const std::array<float, Puntos>& p, const float db) { return curva(p, db, db); }
float ganancia(const float v) { return db24(v); }
float techo(const float v) { return v * .24f - 24; }
float posicionTecho(const float db) { return std::clamp((db + 24) / .24f, 0.f, 100.f); }
float mezclar(const float mueve, const float volumen, const float mezcla) { return 20 * std::log10(std::max(1e-6f, 1 - mezcla + mezcla * std::pow(10.f, (mueve + volumen) / 20))); }
std::string razon(const float v) { return v > 95 ? "inf:1" : escribir("%.1f:1", 1 / (1 - v / 100)); }
std::string db(const float v) { return tDb(v); }
}

float valorQ(const float v) { return geo(v, .3f, 18); }

double demoraFlanger(const float center, const float depth, const float onda) { return (1 + double(depth) / 100 * onda) / centroFlanger(center); }
Peine peine(const float mix, const float feedback)
{
	// Con Mix al máximo, lo seco es lo justo para borrar del todo el medio entre dos crestas, con cualquier Feedback:
	// así el efecto crece hasta el final. Como en el Phaser. Y los dos bajan para que el volumen no cambie.
	// Negativo es lo mismo con las crestas y los huecos cambiados de lugar.
	const float fb = vueltas(feedback) * .95f, m = mix / 100, a = std::abs(fb), seco = std::sqrt((1 - a) / 2);
	return {1 - m * (1 - seco), m * (1 + a) * seco, fb};
}

float ondaTremolo(float forma, float x)
{
	const int i = std::min(3, int(std::clamp(forma, 0.f, 100.f) / 25));
	const float q = std::clamp(forma / 25 - float(i), 0.f, 1.f);
	x -= std::floor(x);
	return (1 - q) * ondaPura(i, x) + q * ondaPura(i + 1, x);
}

static_assert(surge::Tramo == Tramo);

void curvaDrive(int forma, float perilla, int n, float* y) { surge::curvaDrive(std::clamp(forma, 0, surge::Formas - 1), fuerza(forma, perilla), n, y); }

float nivelFiltro(const float v) { return v * .3f - 24; }
float nivelDrive(const float v) { return dbDrive(v); }
float compensaDrive(const int forma, const float v)
{
	constexpr int Puntos = 25;	// cada 2 dB
	// Cuánto sube cada forma con una nota a -12 dB, medido una vez con el Drive de verdad
	struct Tabla
	{
		float db[surge::Formas][Puntos];
		Tabla()
		{
			constexpr int Vueltas = 3;		// una onda de 250 Hz, a 48 kHz
			const std::unique_ptr<surge::Estado, void (*)(surge::Estado*)> e(surge::nuevoEstado(), surge::borrar);
			for(int f = 0; f < surge::Formas; ++f)
			{
				float primero = 0, mayor = 0;
				for(int d = 0; d < Puntos; ++d)
				{
					surge::limpiar(e.get());
					float g[Tramo];
					std::fill(g, g + Tramo, std::pow(10.f, float(2 * d) / 20));
					double medio = 0, suma = 0;
					for(int t = 0; t < 2 * Vueltas; ++t)
					{
						Estereo x, y;
						for(int k = 0; k < Tramo; ++k)
							x[0][k] = x[1][k] = .25f * std::sin(2 * Pi * float(t * Tramo + k) / (Vueltas * Tramo));
						surge::distorsionar(e.get(), f, x, g, y);
						for(int k = 0; t >= Vueltas && k < Tramo; ++k)	// la primera vuelta es para que arranque
						{
							medio += y[0][k];
							suma += double(y[0][k]) * y[0][k];
						}
					}
					constexpr double Cuantas = Vueltas * Tramo;
					const float r = float(10 * std::log10(std::max(suma / Cuantas - medio * medio / (Cuantas * Cuantas), 1e-9)));
					if(!d)
						primero = r;
					mayor = std::max(mayor, r - primero);
					db[f][d] = std::min(6.f, .35f * mayor - (r - primero));	// de cada 10 dB que subiría, quedan 3,5
				}
			}
		}
	};
	static const Tabla t;
	const float x = fuerzaDb(forma, std::clamp(v, 0.f, 100.f)) / 2;
	const int i = std::min(Puntos - 2, int(x));
	const auto* q = t.db[std::clamp(forma, 0, surge::Formas - 1)];
	return q[i] + (q[i + 1] - q[i]) * (x - float(i));
}
void respuestaFiltro(int filtro, float cutoff, float res, int n, float* db) { surge::respuestaFiltro(std::clamp(filtro, 0, surge::Filtros - 1), corte(cutoff), res / 100, 48000, n, db); }

double pulsos(int div, double compas)
{
	constexpr int Compas = 13;	// de menor a mayor, para que la perilla y la modulación siempre vayan para el mismo lado
	constexpr double P[Compas] = {.125, 1 / 6., .25, 1 / 3., .375, .5, 2 / 3., .75, 1, 4 / 3., 1.5, 2, 3};
	div = std::clamp(div, 0, Congela);
	return div == Congela ? std::numeric_limits<double>::infinity() : div >= Compas ? compas * double(1 << (div - Compas)) : P[div];
}
float lugarDivision(const int tipo, const int div)
{
	return tipo == Delay ? float(std::clamp(div, 0, Congela - 1)) / float(Congela - 1) : 1 - float(std::clamp(div, 0, Congela)) / float(Congela);
}
int divisionEn(const int tipo, const float q)
{
	const int ultima = tipo == Delay ? Congela - 1 : Congela, d = int(std::lround(std::clamp(q, 0.f, 1.f) * float(ultima)));
	return tipo == Delay ? d : ultima - d;
}
const Ficha& ficha(int t) { return Fichas[std::clamp(t, 0, Tipos - 1)]; }
const char* division(int d)
{
	constexpr const char* N[Divisiones] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/2.", "1 bar", "2 bars", "4 bars", "Freeze"};
	return N[std::clamp(d, 0, Divisiones - 1)];
}

// ---- Memoria ---------------------------------------------------------------

static uint32_t potencia(const int minimo)
{
	uint32_t n = 64;
	while(n < uint32_t(minimo) + 4)
		n *= 2;
	return n;
}

void Linea::crear(int minimo)
{
	const uint32_t n = potencia(minimo);
	if(n != m_tope + 1 || !m_d)
	{
		m_d.reset(static_cast<float*>(std::calloc(n, sizeof(float))));	// Windows la entrega a medida que se usa
		if(!m_d)
			throw std::bad_alloc();
		m_tope = n - 1;
	}
	usar(minimo);
}

void Linea::usar(const int minimo)
{
	m_masc = std::min(m_tope, potencia(minimo) - 1);
	m_w = m_llenas = 0;
}

float Linea::fina(const double n) const
{
	const int i = int(n);
	const float x = float(n - i), a = leer(std::max(i - 1, 0)), b = leer(i), c = leer(i + 1), d = leer(i + 2);
	const float p = .5f * (c - a), q = a - 2.5f * b + 2 * c - .5f * d, r = .5f * (d - a) + 1.5f * (b - c);
	return ((r * x + q) * x + p) * x + b;
}

// ---- Cadena ----------------------------------------------------------------

void Cadena::preparar(double sr)
{
	m_sr = sr;
	compensaDrive(0, 0);	// arma la tabla fuera del audio
	m_paso5 = float(1 - std::exp(-1 / (.005 * sr)));
	m_paso30 = float(1 - std::exp(-1 / (.03 * sr)));
	m_pasoG = float(1 / (.01 * sr));
	m_cinta = float(1 - std::exp(-1 / (.08 * sr)));	// la cinta llega en unos 80 ms
	for(auto& m : m_m)
	{
		if(!m.coefs)
			m.coefs.reset(surge::nuevosCoefs());
		for(auto& i : m.ins)
		{
			if(!i.s)
				i.s.reset(surge::nuevoEstado());
			for(auto& l : i.l)
				l.crear(int(MaxDemora * sr) + 8);	// la lectura cúbica mira dos más
			for(int k = 0; k < 10; ++k)
				i.tanque[k].crear(int(Largos[k] * sr / 32000 * MaxSize) + 8);
		}
		m.tipo = Vacio;
		m.hecho.vale = false;
		m.separa = 0;
		m.g[0] = m.g[1] = 0;
		m.fase[0] = m.fase[1] = 0;
	}
	m_nueva = true;
	callar();
}

void Cadena::tempo(double bpm, double compas)
{
	m_bpm = std::isfinite(bpm) && bpm > 1 ? std::min(bpm, 999.) : 120;
	m_compas = std::isfinite(compas) && compas > 0 ? std::min(compas, 32.) : 4;
}

void Cadena::limpiar(Instancia& i)
{
	for(auto& l : i.l)
		l.limpiar();
	for(auto& l : i.tanque)
		l.limpiar();
	i.lp[0] = i.lp[1] = 0;
	i.e = {};
	if(i.s)
		surge::limpiar(i.s.get());
	i.silencio = 0;
	i.limpia = true;
}

void Cadena::callar()
{
	for(auto& m : m_m)
		for(auto& i : m.ins)
			limpiar(i);
	for(auto& m : m_m)
		for(auto* v : {m.comp.mide, m.comp.alta, m.comp.baja})
			std::fill(v, v + 3, 0.f);
}

double Cadena::hercios(const Ajuste& a) const { return a.sync ? m_bpm / 60 / pulsos(a.div, m_compas) : ritmo(a.p[0]); }

int Cadena::demora(const Ajuste& a) const
{
	double s = a.sync ? pulsos(std::min(a.div, Congela - 1), m_compas) * 60 / m_bpm : tiempo(a.p[0]) / 1000.;
	while(s > MaxDemora)	// con un tempo muy lento no entra: la mitad sigue cayendo a tiempo
		s /= 2;
	return std::max(2, int(std::lround(s * m_sr)));
}

float posicionDelay(const float ms) { return 100 * std::sqrt((std::clamp(ms, 10.f, 2000.f) - 10) / 1990); }

float mover(const int tipo, const int perilla, const float v, const int pasos)
{
	return tipo == Delay && perilla == 0 ? posicionDelay(std::round(tiempo(v)) + float(pasos)) : std::clamp(std::round(v) + float(pasos), 0.f, 100.f);
}

double Cadena::cola() const
{
	double s = 0;
	for(const auto& m : m_m)
	{
		const auto& a = m.pedido;
		if(!a.on)
			continue;
		if(a.tipo == Chorus || a.tipo == Phaser)
			s += .05;
		else if(a.tipo == Eq)	// una campana angosta queda sonando
			s += .05 + 2.4 * valorQ(a.p[5]) * std::pow(10., std::max(0.f, db15(a.p[2])) / 40.) / medio(a.p[3]);
		else if(a.tipo == Flanger)	// las vueltas del feedback hasta bajar 60 dB
			s += .05 + 2 * demoraFlanger(a.p[4], a.p[2], 1) * (1 + std::log(.001) / std::log(std::clamp(std::abs(double(peine(0, a.p[3]).vuelve)), .001, .95)));
		else if(a.tipo == Filter || a.tipo == Drive)	// el del Drive es lo que tarda en volver al cero su quita-continua
			s += .3;
		else if(a.tipo == Crush)	// una muestra a 30 Hz
			s += .04;
		else if(a.tipo == Reverb)
			s += decae(a.p[0]) * 1.5 + .2;
		else if(a.tipo == Delay)
			s += demora(a) / m_sr * (1 + std::log(.001) / std::log(std::clamp(a.p[2] * .0097, .001, .97)));
	}
	for(const auto& m : m_m)	// lo que sube el volumen deja oír más de la cola de los demás
		if(const auto& a = m.pedido; a.on && a.tipo == Compressor)
		{
			float sube = 0;
			if(a.modo == comp::Limite)
				sube = comp::ganancia(a.p[comp::Ganancia]);
			else
				for(int b = 0; b < comp::CuantasBandas[a.modo]; ++b)
				{
					constexpr int Vol[comp::Bandas] = {comp::VolBaja, comp::VolMedia, comp::VolAlta, comp::Nivel};
					const int cual = comp::BandaDe[a.modo][b];
					sube = std::max(sube, (a.puntos[size_t(cual)][comp::RazonSube] > 0 ? 30.f : 0.f) + db24(a.p[size_t(Vol[cual])]));
				}
			s = s * (1 + std::max(0.f, sube) / 60.) + .1;
		}
	return std::min(s, 120.);
}

// Todo lo que cambia con el tiempo se calcula una vez, y lo usan las dos instancias: así se mueven igual
// Puesto sólo en un lado, o si no da lo mismo pasar A y B juntas o por separado: necesita separarlas
static bool obliga(int tipo, int de) { return tipo != Vacio && ficha(tipo).hecho && (de != Ambos || !lineal(tipo)); }

FiltroDe filtroDe(const std::array<float, Perillas>& p)
{
	const float mezcla = p[3] / 100 * Pi / 2;	// acá Mix es la cuarta
	return {corte(p[0]), p[1] / 100, p[3] >= 100 ? 0 : std::cos(mezcla), (p[3] <= 0 ? 0 : std::sin(mezcla)) * std::pow(10.f, nivelFiltro(p[4]) / 20)};
}

void Cadena::avanzar(Modulo& m, const bool separadas)
{
	const bool parado = m.g[0] == 0 && m.g[1] == 0;
	const float paso = m_nueva ? 1 : m_pasoG;
	// Lo que ya llegó a su lugar no se recorre: da lo mismo y es casi todo el gasto en silencio
	if(m.separa == (separadas ? 1.f : 0.f))
		std::fill(m.sr, m.sr + Tramo, m.separa);
	else for(float& x : m.sr)
		x = m.separa = separadas ? std::min(1.f, m.separa + paso) : std::max(0.f, m.separa - paso);
	const auto opcionDe = [](const Ajuste& a) { return a.tipo == Compressor ? std::clamp(a.modo, 0, comp::Modos - 1) : ficha(a.tipo).p[2].opciones ? opcion(a.p[2], ficha(a.tipo).p[2].opciones) : 0; };
	if((m.pedido.tipo != m.tipo || m.pedido.de != m.de || opcionDe(m.pedido) != m.opcion) && parado)	// recién cuando el anterior terminó de apagarse
	{
		m.tipo = m.pedido.tipo;
		m.de = m.pedido.de;
		m.opcion = opcionDe(m.pedido);
		for(auto& i : m.ins)
		{
			limpiar(i);
			for(auto& l : i.l)
				l.usar(int((m.tipo == Delay ? MaxDemora : MemoriaCorta) * m_sr) + 8);
		}
		m.comp = {};
		m.hecho.vale = false;
	}
	const auto& a = m.pedido;
	const bool mismo = a.tipo == m.tipo && a.de == m.de && opcionDe(a) == m.opcion, suena = mismo && a.on && ficha(m.tipo).hecho && m.tipo != Vacio && (m.separa == 1 || !obliga(m.tipo, m.de));	// si obliga, espera a que estén separadas
	for(int s = 0; s < 2; ++s)
	{
		m.va[s] = suena && a.de != (s ? SoloA : SoloB);
		const float meta = m.va[s] ? 1.f : 0.f;
		if(m.g[s] == meta)
			std::fill(m.gr[s], m.gr[s] + Tramo, meta);
		else for(float& x : m.gr[s])
			x = m.g[s] = meta > m.g[s] ? std::min(meta, m.g[s] + paso) : std::max(meta, m.g[s] - paso);
	}
	if(parado && !suena)
		return;

	float meta[Valores];
	std::copy(m.v, m.v + Valores, meta);
	int toma = m.toma.nueva;
	float escala = 0;
	auto& hecho = m.hecho;
	if(mismo && hecho.vale && hecho.de == a && hecho.bpm == m_bpm && hecho.compas == m_compas)
	{
		std::copy(hecho.meta, hecho.meta + Valores, meta);
		toma = hecho.toma;
		escala = hecho.escala;
	}
	else if(mismo)	// si está saliendo, termina con los valores que tenía
	{
		const float mezcla = a.p[1] / 100 * Pi / 2;
		const auto filtro = [&](float hz) { return float(1 - std::exp(-2 * Pi * std::min(double(hz), .45 * m_sr) / m_sr)); };
		meta[Seco] = a.p[1] >= 100 ? 0 : std::cos(mezcla);	// potencia pareja
		meta[Mojado] = a.p[1] <= 0 ? 0 : std::sin(mezcla);
		if(m.tipo == Chorus || m.tipo == Delay || m.tipo == Reverb)	// Low Cut; en 0, no está
		{
			meta[W] = std::log(corteGrave(a.p[5]));
			meta[V] = a.p[5] > 0;
		}
		switch(m.tipo)
		{
		case Chorus:
		{
			const double hz = hercios(a);
			m.paso[0] = vuelta(hz / m_sr);
			m.paso[1] = vuelta(std::min(hz * 8.73, 9.) / m_sr);	// la segunda onda, rápida y chica, como en el original
			meta[X] = a.p[2] / 100 * float(.00267 * m_sr);
			meta[Y] = a.p[3] / 600;	// hasta un sexto de vuelta: ahí las tres voces de cada lado quedan lo más lejos posible
			meta[Z] = filtro(tono(a.p[4]));
			break;
		}
		case Delay:
			toma = demora(a);
			meta[X] = a.p[2] * .0097f;
			meta[Y] = a.p[3] / 100;
			meta[Z] = filtro(tono(a.p[4]));
			break;
		case Reverb:
			m.paso[0] = vuelta(.5 / m_sr);
			m.paso[1] = vuelta(.3 / m_sr);
			escala = tamano(a.p[2]);
			meta[X] = float(std::pow(10., -1.5 * VueltaReverb * escala / decae(a.p[0])));
			// Con Decay corto, los difusores largos también tienen que apagarse antes
			meta[Y] = std::min(.625f, float(std::pow(10., -3.6 * Largos[5] / 32000 * escala / decae(a.p[0]))));
			toma = std::max(1, int(std::lround(a.p[3] / 1000 * m_sr)));
			meta[Z] = filtro(tono(a.p[4]));
			break;
		case Phaser:	// como el phaser de JUCE: seis pasos, y lo seco y lo corrido se suman para que haya huecos
		{
			// Los huecos son más hondos cuando los dos llegan parejos: con Mix al máximo, lo seco baja lo justo
			// para borrar del todo la frecuencia que da vuelta. Más allá, el efecto bajaría.
			const float fb = vueltas(a.p[3]) * .85f, r = std::abs(fb), cuanto = a.p[1] / 100;
			m.paso[0] = vuelta(hercios(a) / m_sr);
			meta[Seco] = 1 - cuanto * (1 - .5f * (1 - .5f * r) / (1 + r));
			meta[Mojado] = cuanto / 2;
			meta[X] = fb;							// feedback, hasta .85
			meta[V] = fb < 0;						// lo mojado, invertido
			meta[Y] = std::log10(centro(a.p[4]) / 20) / 3;		// el medio del recorrido, de 0 (20 Hz) a 1 (20 kHz)
			meta[Z] = a.p[2] / 200;							// cuánto se aleja: hasta década y media para cada lado
			meta[W] = a.p[5] / 200;							// Stereo adelanta la izquierda hasta media vuelta, como en el Tremolo
			break;
		}
		case Tremolo:
			m.paso[0] = vuelta(hercios(a) / m_sr);
			meta[Seco] = 0;
			meta[Mojado] = 1;
			meta[X] = a.p[1] * a.p[4] / 10000;	// Depth por Mix
			meta[Y] = a.p[3] / 200;			// Stereo adelanta la izquierda hasta media vuelta
			meta[Z] = a.p[2];
			break;
		case Eq:
			meta[Seco] = 0;
			meta[Mojado] = std::pow(10.f, db12(a.p[4]) / 20);
			meta[X] = db15(a.p[0]);
			meta[Y] = db15(a.p[1]);
			meta[Z] = db15(a.p[2]);
			meta[W] = std::log(medio(a.p[3]));
			meta[V] = std::log(valorQ(a.p[5]));
			break;
		case Flanger:
		{
			const auto p = peine(a.p[1], a.p[3]);
			m.paso[0] = vuelta(hercios(a) / m_sr);
			meta[Seco] = p.seco;
			meta[Mojado] = p.mojado;
			meta[X] = p.vuelve;
			meta[V] = p.vuelve < 0;		// lo mojado, invertido
			meta[Y] = std::log(centroFlanger(a.p[4]));
			meta[Z] = a.p[2] / 100;
			meta[W] = a.p[5] / 200;		// como en el Phaser: adelanta la izquierda hasta media vuelta
			break;
		}
		case Drive:
			meta[Mojado] *= std::pow(10.f, (dbDrive(a.p[4]) + compensaDrive(m.opcion, a.p[0])) / 20);
			meta[X] = fuerza(m.opcion, a.p[0]);
			meta[Z] = filtro(tonoDrive(a.p[3]));
			break;
		case Filter:
		{
			const auto f = filtroDe(a.p);
			meta[Seco] = f.seco;
			meta[Mojado] = f.mojado;
			meta[X] = std::log(f.hz);
			meta[Y] = f.resonancia;
			break;
		}
		case Compressor:
		{
			const auto lineal = [](float db) { return std::pow(10.f, db / 20); };
			meta[Seco] = 0;
			meta[Mojado] = a.p[comp::Mezcla] / 100;
			meta[W] = std::log(division2(a.p[comp::Division]));
			if(m.opcion == comp::Limite)
			{
				meta[X] = lineal(comp::ganancia(a.p[comp::Ganancia]));
				meta[Y] = lineal(comp::techo(a.p[comp::Techo]));
				break;
			}
			// X, Y y Z: el volumen de cada banda, de abajo para arriba
			meta[X] = lineal(db24(a.p[m.opcion == comp::Una ? comp::Nivel : comp::VolBaja]));
			meta[Y] = lineal(db24(a.p[m.opcion == comp::Tres ? comp::VolMedia : comp::VolAlta]));
			meta[Z] = lineal(db24(a.p[comp::VolAlta]));
			break;
		}
		case Crush:
			meta[Mojado] *= std::pow(10.f, db12(a.p[3]) / 20);
			meta[X] = bits(a.p[0]);
			meta[Y] = float(std::min(1., muestreo(a.p[2]) / m_sr));
			break;
		}
		std::copy(meta, meta + Valores, hecho.meta);
		hecho.vale = true;
		hecho.de = a;
		hecho.bpm = m_bpm;
		hecho.compas = m_compas;
		hecho.toma = toma;
		hecho.escala = escala;
	}
	if(parado)	// arranca ya en su lugar
	{
		std::copy(meta, meta + Valores, m.v);
		m.toma = {toma, toma, 1};
		m.lee = toma;
		m.vel = 0;
		m.largos.falta = 0;
	}
	if(m.tipo == Compressor)	// los puntos de la pantalla: llegan de a poco
	{
		const float cuanto = float(1 - std::exp(-Tramo / (.03 * m_sr)));
		m.comp.antes = m.comp.ahora;
		for(size_t b = 0; mismo && b < comp::Bandas; ++b)
			for(size_t k = 0; k < comp::Puntos; ++k)
			{
				float &v = m.comp.ahora[b][k];
				const float falta = a.puntos[b][k] - v;
				v = parado || std::abs(falta) < .001f ? a.puntos[b][k] : v + falta * cuanto;
			}
		if(parado)
		{
			m.comp.antes = m.comp.ahora;
			m.comp.nace = true;
		}
	}
	for(int k = 0; k < Valores; ++k)
	{
		if(k == V && m.tipo != Eq && m.tipo != Phaser && m.tipo != Flanger && m.tipo != Delay && m.tipo != Chorus && m.tipo != Reverb)
			continue;
		if(m.v[k] == meta[k])
		{
			std::fill(m.r[k], m.r[k] + Tramo, meta[k]);
			continue;
		}
		// El recorrido del Phaser y las ganancias del EQ, más lentos: cambiarlos rápido se oye como un golpe
		const bool lento = ((m.tipo == Phaser || m.tipo == Flanger) && (k == Y || k == Z || k == W)) || ((m.tipo == Eq || m.tipo == Compressor) && k != Seco) || (m.tipo == Filter && (k == X || k == Y));
		// Con modulación, todo menos el Delay, que sigue como una cinta, y los que son sólo sí o no (V, salvo en el EQ)
		if(a.directo && m.tipo != Delay && (k != V || m.tipo == Eq))	// en línea recta durante el tramo: un salto tarda poco más de 1 ms y un LFO suave no hace escalones
		{
			const float de = m.v[k];
			for(int n = 0; n < Tramo; ++n)
				m.r[k][n] = de + (meta[k] - de) * float(n + 1) / Tramo;
			m.v[k] = m.r[k][Tramo - 1] = meta[k];
			continue;
		}
		const float velocidad = lento ? m_paso30 : m_paso5;
		for(float& x : m.r[k])
		{
			const float falta = meta[k] - m.v[k];
			x = m.v[k] = std::abs(falta) < 1e-6f ? meta[k] : m.v[k] + falta * velocidad;
		}
	}
	if(m.tipo != Phaser)	// el suyo no recuerda nada: se calcula recién si hay algo que pasar
		ondas(m, parado);
	m.conOnda = false;
	if(m.tipo == Delay)
	{
		// Como una cinta: la lectura se desliza hacia el tiempo nuevo y las repeticiones cambian de tono, como el modo «tape»
		// del delay de Surge. Va como mucho al 80 % de la velocidad normal: así el tono no se da vuelta.
		if(m.lee == toma && m.vel == 0)
			std::fill(m.leeR, m.leeR + Tramo, m.lee);
		else for(double& x : m.leeR)	// doble: con demoras largas, un float no alcanza para los últimos pasos y no llegaría
		{
			const double falta = toma - m.lee;
			if(std::abs(falta) < 1e-3 && std::abs(m.vel) < 1e-5)
			{
				m.lee = toma;
				m.vel = 0;
			}
			else	// con inercia, como el motor de la cinta: el tono cambia rápido, pero sin salto
			{
				m.vel += (std::clamp(falta * m_cinta, -.8, .8) - m.vel) * m_pasoG * .5;
				m.lee = std::clamp(m.lee + m.vel, 2., MaxDemora * m_sr);
			}
			x = m.lee;
		}
		m.toma = {std::max(int(std::ceil(m.lee)), toma), toma, 1};	// hasta dónde hay que recordar
	}
	else if(m.toma.x >= 1 && toma != m.toma.nueva)
		m.toma = {m.toma.nueva, toma, 0};
	if(m.toma.x == 1)
		std::fill(m.fundido, m.fundido + Tramo, 1.f);
	else for(float& x : m.fundido)
		x = m.toma.x = std::min(1.f, m.toma.x + m_pasoG / 3);	// 30 ms
	// Size: cada línea se desliza hasta su largo, en muestras enteras para que ahí no pierda agudos. Se estira hasta un 15 %.
	if(escala > 0)
	{
		auto& l = m.largos;
		float mayor = 0, ahora[10], fin[10];
		for(int k = 0; k < 10; ++k)
		{
			ahora[k] = l.fin[k] - l.paso[k] * float(l.falta);
			fin[k] = float(std::round(Largos[k] * m_sr / 32000 * (k ? escala : 1))) - 1;	// el primero no cambia: lleva el movimiento
			mayor = std::max(mayor, std::abs(fin[k] - ahora[k]));
		}
		if(parado || !std::equal(fin, fin + 10, l.fin))
		{
			l.falta = parado ? 0 : int(mayor / .15f) + 1;
			for(int k = 0; k < 10; ++k)
				l.paso[k] = l.falta ? (fin[k] - ahora[k]) / float(l.falta) : 0;
			std::copy(fin, fin + 10, l.fin);
		}
	}
}

void Cadena::procesar(Estereo& a, Estereo& b, Estereo& sal, const YaFiltrado* ya)
{
	if(m_nueva && (pico(a) > 0 || pico(b) > 0 || (ya && (ya[0].lugar >= 0 || ya[1].lugar >= 0))))
		m_nueva = false;
	// De atrás para adelante: desde el último que las necesita separadas, va la mezcla
	bool separadas = !juntar;
	for(int i = Lugares; i--;)
	{
		auto& m = m_m[size_t(i)];
		separadas |= (obliga(m.tipo, m.de) && (m.g[0] > 0 || m.g[1] > 0)) || (m.pedido.on && obliga(m.pedido.tipo, m.pedido.de));
		avanzar(m, separadas);
	}
	for(auto& m : m_m)
	{
		for(int c = 0; c < 2; ++c)	// B se pasa a A en la parte que ya va junta
			for(int k = 0; k < Tramo; ++k)
			{
				a[c][k] += b[c][k] * (1 - m.sr[k]);
				b[c][k] *= m.sr[k];
			}
		if(m.tipo == Compressor)
			comprimir(m, a, b);
		else
		{
			correr(m, 0, a);
			correr(m, 1, b);
		}
		for(int s = 0; ya && s < 2; ++s)
			if(ya[s].lugar == int(&m - m_m.data()))
				for(int c = 0; c < 2; ++c)
					for(int k = 0; k < Tramo; ++k)
						(s ? b : a)[c][k] += ya[s].x[c][k];
		if(m.tipo == Filter)
			surge::terminar(m.coefs.get());
		for(int k = 0; k < 2; ++k)
			m.fase[k] += m.paso[k] * uint32_t(Tramo);
		m_vista[size_t(&m - m_m.data())].store(m.fase[0], std::memory_order_relaxed);
		m.largos.falta = std::max(0, m.largos.falta - Tramo);
	}
	for(int c = 0; c < 2; ++c)
		for(int k = 0; k < Tramo; ++k)
			sal[c][k] = a[c][k] + b[c][k];
}

void Cadena::correr(Modulo& m, int cual, Estereo& x)
{
	auto& i = m.ins[cual];
	const auto& g = m.gr[cual];
	if(m.g[cual] == 0 && g[0] == 0)
	{
		if(!i.limpia)
			limpiar(i);
		return;
	}
	const float entra = pico(x);
	if(i.limpia && entra < Callado)	// dormida: no hay nada que calcular
		return;
	i.limpia = false;
	if(m.tipo == Phaser && !std::exchange(m.conOnda, true))
		ondas(m, false);
	Estereo e, y;
	for(int c = 0; c < 2; ++c)	// también entra de a poco: si no, lo demorado empezaría de golpe
		for(int k = 0; k < Tramo; ++k)
			e[c][k] = x[c][k] * g[k];
	switch(m.tipo)
	{
	case Chorus: chorus(m, i, e, y); break;
	case Delay: delay(m, i, e, y); break;
	case Reverb: reverb(m, i, e, y); break;
	case Phaser: phaser(m, i, e, y); break;
	case Flanger: flanger(m, i, e, y); break;
	case Tremolo: tremolo(m, i, e, y); break;
	case Eq: eq(m, i, e, y); break;
	case Crush: crush(m, i, e, y); break;
	case Drive: drive(m, i, e, y); break;
	case Filter: filtro(m, i, e, y); break;
	default: return;
	}
	i.silencio = std::max(entra, pico(y)) < Callado ? i.silencio + 1 : 0;
	for(int c = 0; c < 2; ++c)	// el seco salió de la entrada fundida: se completa con la original
		for(int k = 0; k < Tramo; ++k)
			x[c][k] += (y[c][k] + x[c][k] * (1 - g[k]) * m.r[Seco][k] - x[c][k]) * g[k];
	const double memoria = m.tipo == Chorus || m.tipo == Phaser || m.tipo == Flanger || m.tipo == Eq ? .05 : m.tipo == Tremolo || m.tipo == Crush || m.tipo == Drive ? .01 : m.tipo == Filter ? .1 : m.tipo == Delay ? std::max(m.toma.vieja, m.toma.nueva) / m_sr : 1;
	if(i.silencio * double(Tramo) > memoria * m_sr + Tramo)
		limpiar(i);
}

// ---- Compressor -------------------------------------------------------------

comp::Medida Cadena::mide(const int lugar) const
{
	comp::Medida r;
	for(int b = 0; b < 3; ++b)
	{
		r.entra[b] = m_entra[lugar][b].load(std::memory_order_relaxed);
		r.mueve[b] = m_mueve[lugar][b].load(std::memory_order_relaxed);
	}
	return r;
}

// Un paso de segundo orden. Cada corte usa dos: lo grave pasa por los dos, y lo agudo es lo que falta para que la suma
// tenga todas las frecuencias parejas (Linkwitz-Riley de 24 dB por octava).
namespace
{
struct Corte { float a1, a2, a3; };
constexpr float Raiz2 = 1.41421356f;
Corte corteEn(const float g) { const float a1 = 1 / (1 + g * (g + Raiz2)); return {a1, g * a1, g * g * a1}; }
float pasar(float* z, const Corte& c, const float x, float& todo)	// da lo grave; en todo, lo mismo que entró con la fase corrida
{
	const float v3 = x - z[1], v1 = c.a1 * z[0] + c.a2 * v3, v2 = z[1] + c.a2 * z[0] + c.a3 * v3;
	z[0] = 2 * v1 - z[0];
	z[1] = 2 * v2 - z[1];
	todo = x - 2 * Raiz2 * v1;
	return v2;
}
float partir(float (*z)[2], const Corte& c, const float x, float& agudo)
{
	float todo, nada;
	const float grave = pasar(z[1], c, pasar(z[0], c, x, todo), nada);
	agudo = todo - grave;
	return grave;
}
float enDb(const float potencia) { return 3.01029996f * std::log2(std::max(potencia, 1e-12f)); }
}

// A y B se parten por separado, pero se miden juntas y se mueven igual: por eso da lo mismo que lleguen sumadas o no,
// y el Limiter respeta su techo con los dos lados sonando.
void Cadena::comprimir(Modulo& m, Estereo& a, Estereo& b)
{
	Estereo* const x[2] = {&a, &b};
	const int lugar = int(&m - m_m.data()), modo = m.opcion, bandas = comp::CuantasBandas[modo];
	const auto& ajuste = m.pedido;
	float suelta1[3], ataque1[3];	// en muestras, por banda
	for(int n = 0; n < bandas; ++n)
	{
		const int cual = comp::BandaDe[modo][n];
		suelta1[n] = float(suelta(ajuste.p[comp::Suelta]) / 1000 * m_sr) * comp::PorSuelta[cual];
		ataque1[n] = std::max(4.f, float(ataque(ajuste.p[comp::Ataque]) / 1000 * m_sr) * comp::PorAtaque[cual]);
	}
	bool va[2];
	float entra[2] = {};
	for(int s = 0; s < 2; ++s)
	{
		auto& i = m.ins[s];
		va[s] = m.g[s] > 0 || m.gr[s][0] > 0;
		if(!va[s])
		{
			if(!i.limpia)
				limpiar(i);
			continue;
		}
		entra[s] = pico(*x[s]);
		if(i.limpia && entra[s] < Callado)
			va[s] = false;
		else
			i.limpia = false;
	}
	const auto mostrar = [&] {
		const bool prendido = m.va[0] || m.va[1];
		for(int n = 0; n < 3; ++n)
		{
			m_entra[lugar][n].store(prendido && n < bandas ? enDb(m.comp.mide[n]) : -120, std::memory_order_relaxed);
			m_mueve[lugar][n].store(prendido && n < bandas ? m.comp.mueve[n] : 0, std::memory_order_relaxed);
		}
	};
	const bool nace = std::exchange(m.comp.nace, false);
	if(!va[0] && !va[1])	// en silencio, la medida sigue bajando
	{
		for(int n = 0; n < bandas; ++n)
		{
			const float baja = std::pow(suelta1[n] / (suelta1[n] + 1), float(Tramo));
			for(auto* v : {m.comp.mide, m.comp.alta, m.comp.baja})
				v[n] *= baja;
		}
		if(modo == comp::Limite)
			m.comp.mueve[0] = std::min(0.f, 20 * std::log10(m.v[Y]) - enDb(m.comp.mide[0]));
		else
			for(int n = 0; n < bandas; ++n)
				m.comp.mueve[n] = 0;
		return mostrar();
	}

	float de[2][3][2][Tramo];	// lado, banda, canal
	const auto g = [&](double hz) { return std::tan(Pi * float(std::min(hz, .45 * m_sr) / m_sr)); };
	if(bandas > 1)
	{
		const Corte grave = corteEn(g(120)), agudo = corteEn(g(2500));	// los de Vital
		const float g0 = g(std::exp(m.r[W][0])), g1 = g(std::exp(m.r[W][Tramo - 1]));
		for(int s = 0; s < 2; ++s)
			for(int c = 0; va[s] && c < 2; ++c)
			{
				auto* const z = m.ins[s].e.cruce[c];
				auto& d = de[s];
				for(int k = 0; k < Tramo; ++k)
				{
					const float v = (*x[s])[c][k];
					if(bandas == 2)
					{
						d[0][c][k] = partir(z, corteEn(g0 + (g1 - g0) * float(k) / (Tramo - 1)), v, d[1][c][k]);
						continue;
					}
					float arriba;
					const float abajo = partir(z, agudo, v, arriba);
					d[0][c][k] = partir(z + 2, grave, abajo, d[1][c][k]);
					pasar(z[4], grave, arriba, d[2][c][k]);	// la misma fase que las otras dos
				}
			}
	}
	else
		for(int s = 0; s < 2; ++s)
			for(int c = 0; va[s] && c < 2; ++c)
				std::copy((*x[s])[c], (*x[s])[c] + Tramo, de[s][0][c]);

	Estereo y[2] = {};
	for(int n = 0; n < bandas; ++n)
	{
		float mueve[Tramo], mide = m.comp.mide[n], db = 0;
		const auto potencia = [&](int k) {	// la del canal más fuerte
			float p = 0;
			for(int c = 0; c < 2; ++c)
			{
				const float v = (va[0] ? de[0][n][c][k] : 0) + (va[1] ? de[1][n][c][k] : 0);
				p = std::max(p, v * v);
			}
			return p;
		};
		if(nace)	// recién prendido: arranca midiendo lo que ya suena, o el primer instante saldría como si viniera de un silencio
		{
			float p = 0;
			for(int k = 0; k < Tramo; ++k)
				p = std::max(p, potencia(k) / 2);
			mide = m.comp.alta[n] = m.comp.baja[n] = p;
			m.comp.gana[n] = -1;
		}
		if(modo == comp::Limite)	// ataca en el acto: así no se pasa nunca y no hace falta demorar el sonido
		{
			const float baja = suelta1[n] / (suelta1[n] + 1);
			for(int k = 0; k < Tramo; ++k)
			{
				const float gana = m.r[X][k], tope = m.r[Y][k];
				mide = std::max(potencia(k) * gana * gana, mide * baja);
				const float limite = mide > tope * tope ? tope / std::sqrt(mide) : 1;
				mueve[k] = gana * limite;
				db = limite;
			}
			db = 20 * std::log10(db);
		}
		else
		{
			const size_t cual = size_t(comp::BandaDe[modo][n]);
			const auto &p0 = m.comp.antes[cual], &p1 = m.comp.ahora[cual];
			const float* const vol = m.r[X + n];
			constexpr int Paso = 4;	// mide todas las muestras y saca la ganancia cada cuatro: es menos que el Attack más corto
			const float sube = 1 / (ataque1[n] + 1), baja = 1 / (suelta1[n] + 1);
			const float sube4 = 1 - std::pow(1 - sube, float(Paso)), baja4 = 1 - std::pow(1 - baja, float(Paso));	// la de la pantalla va de a cuatro
			float antes = m.comp.gana[n];
			// Dos medidas, como en Vital: la de lo fuerte no baja de su umbral y la de lo flojo no sube del suyo. Así cada una
			// empieza a moverse apenas el sonido lo cruza, en vez de esperar a que la otra termine: de ahí sale el carácter.
			float alta = m.comp.alta[n], floja = m.comp.baja[n];
			for(int k = Paso - 1; k < Tramo; k += Paso)
			{
				const float t = float(k + 1) / Tramo;
				float suma = 0;
				std::array<float, comp::Puntos> q;
				for(size_t j = 0; j < comp::Puntos; ++j)
					q[j] = p0[j] + (p1[j] - p0[j]) * t;
				q[comp::UmbralSube] = std::min(q[comp::UmbralSube], q[comp::UmbralBaja]);
				const float piso = std::exp2(q[comp::UmbralBaja] / 3.01029996f), tope = std::exp2(q[comp::UmbralSube] / 3.01029996f);
				for(int j = k - Paso + 1; j <= k; ++j)
				{
					const float p = potencia(j);
					suma += p / Paso;
					alta = std::max(piso, alta + (p - alta) * (p > alta ? sube : baja));
					floja = std::min(tope, floja + (p - floja) * (p > floja ? sube : baja));
				}
				mide += (suma - mide) * (suma > mide ? sube4 : baja4);
				db = std::exp2(comp::curva(q, enDb(floja), enDb(alta)) / 6.02059991f);
				if(antes < 0)
					antes = db;
				for(int j = 0; j < Paso; ++j)	// Mix, entre lo que entró y lo comprimido con su volumen
				{
					const int i = k - Paso + 1 + j;
					mueve[i] = 1 + m.r[Mojado][i] * ((antes + (db - antes) * float(j + 1) / Paso) * vol[i] - 1);
				}
				antes = db;
			}
			m.comp.gana[n] = antes;
			m.comp.alta[n] = alta;
			m.comp.baja[n] = floja;
			db = 20 * std::log10(std::max(db, 1e-6f));
		}
		m.comp.mide[n] = mide;
		m.comp.mueve[n] = db;
		for(int s = 0; s < 2; ++s)
			for(int c = 0; va[s] && c < 2; ++c)
				for(int k = 0; k < Tramo; ++k)
					y[s][c][k] += de[s][n][c][k] * mueve[k];
	}
	for(int s = 0; s < 2; ++s)
	{
		if(!va[s])
			continue;
		auto& i = m.ins[s];
		i.silencio = std::max(entra[s], pico(y[s])) < Callado ? i.silencio + 1 : 0;
		for(int c = 0; c < 2; ++c)
			for(int k = 0; k < Tramo; ++k)
			{
				const float f = m.gr[s][k];	// entra y sale con las puntas redondeadas: puede traer 16 dB de más
				(*x[s])[c][k] += (y[s][c][k] - (*x[s])[c][k]) * f * f * (3 - 2 * f);
			}
		if(i.silencio * double(Tramo) > .05 * m_sr + Tramo)
			limpiar(i);
	}
	mostrar();
}

// ---- Chorus ----------------------------------------------------------------

// Low Cut de Chorus, Delay y Reverb: 12 dB por octava, sólo sobre lo mojado. cuanto y donde: Off a prendido, y el logaritmo de los Hz
struct SacaGraves
{
	const float* cuanto;
	bool va;
	float g0 = 0, g1 = 0;
	float (*z)[2];
	SacaGraves(const float* v, const float* donde, const double sr, float (*estado)[2]) : cuanto(v), va(v[0] > 0 || v[Tramo - 1] > 0), z(estado)
	{
		const auto g = [&](float w) { return std::tan(Pi * float(std::min(double(std::exp(w)), .45 * sr) / sr)); };
		if(va)
			g0 = g(donde[0]), g1 = g(donde[Tramo - 1]);
		else
			std::fill(&z[0][0], &z[0][0] + 4, 0.f);
	}
	Corte en(const int k) const { return va ? corteEn(g0 + (g1 - g0) * float(k) / (Tramo - 1)) : Corte{}; }
	void pasa(const int c, const int k, const Corte& corte, float& x) const
	{
		if(!va)
			return;
		float todo;
		const float bajo = pasar(z[c], corte, x, todo);
		x += cuanto[k] * ((x + todo) / 2 - bajo - x);
	}
};

void Cadena::chorus(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	const SacaGraves graves(m.r[V], m.r[W], m_sr, i.e.grave);
	// Cada copia a su distancia, no las tres a 21,3 ms como en el original: juntas borraban siempre las mismas notas
	const float lejos[3] = {float(.0079 * m_sr), float(.0117 * m_sr), float(.0153 * m_sr)};
	uint32_t lenta = m.fase[0], rapida = m.fase[1];
	for(int k = 0; k < Tramo; ++k, lenta += m.paso[0], rapida += m.paso[1])
	{
		const uint32_t corre = vuelta(m.r[Y][k]);
		const auto corte = graves.en(k);
		for(int c = 0; c < 2; ++c)
		{
			i.l[c].poner(x[c][k]);
			const uint32_t f = c ? corre : 0;
			float s = 0;
			for(uint32_t v = 0; v < 3; ++v)
				s += i.l[c].fina(lejos[v] + m.r[X][k] * (seno(lenta + f + v * Tercio) + .1f * seno(rapida + f + v * Tercio)));
			i.lp[c] += m.r[Z][k] * (s * .6f - i.lp[c]);
			float moja = i.lp[c];
			graves.pasa(c, k, corte, moja);
			y[c][k] = x[c][k] * m.r[Seco][k] + moja * m.r[Mojado][k];
		}
	}
}

// ---- Delay -----------------------------------------------------------------

void Cadena::delay(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	const SacaGraves graves(m.r[V], m.r[W], m_sr, i.e.grave);
	for(int k = 0; k < Tramo; ++k)
	{
		const float fb = m.r[X][k], q = m.r[Y][k];
		float eco[2];
		const auto corte = graves.en(k);
		for(int c = 0; c < 2; ++c)
		{
			const float s = i.l[c].fina(m.leeR[k] - 1);
			eco[c] = i.lp[c] += m.r[Z][k] * (s - i.lp[c]);	// cada repetición sale un poco más opaca
			graves.pasa(c, k, corte, eco[c]);	// y, con Low Cut, más fina
			y[c][k] = x[c][k] * m.r[Seco][k] + eco[c] * m.r[Mojado][k];
		}
		// Con Ping Pong todo entra por la izquierda y rebota de un lado al otro
		const float suma = (x[0][k] + x[1][k]) * .70710678f;
		i.l[0].poner(x[0][k] * (1 - q) + suma * q + fb * (eco[0] + (eco[1] - eco[0]) * q));
		i.l[1].poner(x[1][k] * (1 - q) + fb * (eco[1] + (eco[0] - eco[1]) * q));
	}
}

// ---- Reverb ----------------------------------------------------------------

void Cadena::reverb(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	constexpr float Kap = .625f, Entrada = .35f;
	const float deSr = float(m_sr / 32000);
	const SacaGraves graves(m.r[V], m.r[W], m_sr, i.e.grave);	// a la salida: al mover la perilla cambia también la cola que ya suena
	const auto& largo = m.largos;
	float n[10];
	std::copy(largo.fin, largo.fin + 10, n);
	auto* t = i.tanque;
	const auto difunde = [](Linea& l, float largo, float& a, float kap) {
		const float r = l.entre(largo);
		a += r * kap;
		l.poner(a);
		a = r - kap * a;
	};
	uint32_t f1 = m.fase[0], f2 = m.fase[1];
	for(int k = 0; k < Tramo; ++k, f1 += m.paso[0], f2 += m.paso[1])
	{
		if(k <= largo.falta)
			for(int d = 0; d < 10; ++d)
				n[d] = largo.fin[d] - largo.paso[d] * float(largo.falta - k);
		const auto corte = graves.en(k);
		const float rt = m.r[X][k], lp = m.r[Z][k], kap = m.r[Y][k], f = m.fundido[k];
		i.l[0].poner((x[0][k] + x[1][k]) * Entrada);
		float a = i.l[0].leer(m.toma.nueva - 1);
		if(f < 1)
			a = a * f + i.l[0].leer(m.toma.vieja - 1) * (1 - f);

		t[0].pisar(int(100 * deSr), t[0].entre(10 * deSr + 60 * deSr * (.5f + .5f * seno(f1))));
		for(int d = 0; d < 4; ++d)
			difunde(t[d], n[d], a, Kap);
		const float entra = a;

		a += t[9].entre(n[9] + deSr * (50 * seno(f2) - 51)) * rt;
		i.lp[0] += lp * (a - i.lp[0]);
		a = i.lp[0];
		difunde(t[4], n[4], a, -kap);
		difunde(t[5], n[5], a, kap);
		t[6].poner(a);
		graves.pasa(0, k, corte, a);
		y[0][k] = x[0][k] * m.r[Seco][k] + 2 * a * m.r[Mojado][k];

		a = entra + t[6].entre(n[6]) * rt;
		i.lp[1] += lp * (a - i.lp[1]);
		a = i.lp[1];
		difunde(t[7], n[7], a, kap);
		difunde(t[8], n[8], a, -kap);
		t[9].poner(a);
		graves.pasa(1, k, corte, a);
		y[1][k] = x[1][k] * m.r[Seco][k] + 2 * a * m.r[Mojado][k];
	}
}
// ---- Lo que se mueve: una vez por módulo ----------------------------------

// Filtro de estados variables de Andy Simper (Cytomic, "SvfLinearTrapOptimised2"): aguanta que lo muevan rápido.
// c: a1 a2 a3 m0 m1 m2. clase 0 estante de graves, 1 campana, 2 estante de agudos. q es sólo para la campana.
static void svf(float* c, int clase, double hz, double db, double sr, double q = 1)
{
	const double A = std::pow(10., db / 40), t = std::tan(3.14159265358979 * std::min(hz, .45 * sr) / sr);
	const double k = clase == 1 ? 1 / (q * A) : std::sqrt(2.), g = clase == 0 ? t / std::sqrt(A) : clase == 2 ? t * std::sqrt(A) : t;
	const double a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
	double m0 = 1, m1, m2;
	if(clase == 0) { m1 = k * (A - 1); m2 = A * A - 1; }
	else if(clase == 1) { m1 = k * (A * A - 1); m2 = 0; }
	else { m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; }
	c[0] = float(a1); c[1] = float(a2); c[2] = float(a3); c[3] = float(m0); c[4] = float(m1); c[5] = float(m2);
}

void Cadena::ondas(Modulo& m, const bool parado)
{
	switch(m.tipo)
	{
	case Phaser:	// el coeficiente de los seis pasos, muestra a muestra
	{
		uint32_t f = m.fase[0];
		for(int k = 0; k < Tramo; ++k, f += m.paso[0])
		{
			const auto coef = [&](uint32_t fase) {
				const float donde = std::clamp(m.r[Y][k] + m.r[Z][k] * seno(fase), 0.f, 1.f), hz = 20 * std::pow(1000.f, donde);
				const float t = std::tan(Pi * std::min(hz, float(.45 * m_sr)) / float(m_sr));
				return (t - 1) / (t + 1);
			};
			m.onda[1][k] = coef(f);
			m.onda[0][k] = m.r[W][k] == 0 ? m.onda[1][k] : coef(f + vuelta(m.r[W][k]));
		}
		break;
	}
	case Flanger:	// la demora de cada lado, en muestras
	{
		const float suave = m.pedido.directo ? float(1 - std::exp(-1 / (.0015 * m_sr))) : m_paso30;
		uint32_t f = m.fase[0];
		for(int k = 0; k < Tramo; ++k, f += m.paso[0])
		{
			// Otro suavizado, sobre la demora: así la lectura arranca y frena de a poco, sin golpe. Con modulación, corto
			const float meta = float(m_sr) * std::exp(-m.r[Y][k]);
			const float base = m.suave[0] = parado && k == 0 ? meta : m.suave[0] + (meta - m.suave[0]) * suave;
			for(int c = 0; c < 2; ++c)
				m.onda[c][k] = base * (1 + m.r[Z][k] * seno(c ? f : f + vuelta(m.r[W][k]))) + 1;
		}
		break;
	}
	case Tremolo:	// la ganancia de cada lado, suavizada para que la cuadrada no haga clic
	{
		const float suave = float(1 - std::exp(-1 / (.0015 * m_sr)));
		uint32_t f = m.fase[0];
		for(int k = 0; k < Tramo; ++k, f += m.paso[0])
		{
			const float forma = m.r[Z][k], q = forma / 25 - float(std::min(3, int(forma / 25)));
			const int i = std::min(3, int(forma / 25));
			for(int c = 0; c < 2; ++c)
			{
				float x = float(f * (1 / 4294967296.)) + (c ? 0 : m.r[Y][k]);
				x -= std::floor(x);
				const float o = (1 - q) * ondaPura(i, x) + q * ondaPura(i + 1, x), meta = 1 - m.r[X][k] * (.5f + .5f * o);
				m.suave[c] = parado && k == 0 ? meta : m.suave[c] + (meta - m.suave[c]) * suave;
				m.onda[c][k] = m.suave[c];
			}
		}
		break;
	}
	case Filter:	// los coeficientes los calcula Surge, una vez por tramo, y se deslizan solos
		surge::empezar(m.coefs.get(), m_sr, m.opcion, std::exp(m.v[X]), m.v[Y], parado, m.pedido.directo);
		break;
	case Eq:	// los coeficientes van de los de antes a los de ahora durante el tramo
	{
		std::copy(&m.bq[1][0][0], &m.bq[1][0][0] + 18, &m.bq[0][0][0]);
		svf(m.bq[1][0], 0, 150, m.v[X], m_sr);
		svf(m.bq[1][1], 1, std::exp(m.v[W]), m.v[Z], m_sr, std::exp(m.v[V]));
		svf(m.bq[1][2], 2, 5000, m.v[Y], m_sr);
		if(parado)
			std::copy(&m.bq[1][0][0], &m.bq[1][0][0] + 18, &m.bq[0][0][0]);
		break;
	}
	default: break;
	}
}

// ---- Phaser ----------------------------------------------------------------

void Cadena::phaser(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	auto& e = i.e;
	const float graves = float(1 - std::exp(-2 * Pi * GravesQuedan / m_sr)), t = std::tan(Pi * std::min(AgudosQuedan, float(.45 * m_sr)) / float(m_sr)), agudos = (t - 1) / (t + 1);
	for(int k = 0; k < Tramo; ++k)
	{
		const float fb = m.r[X][k];
		for(int c = 0; c < 2; ++c)
		{
			const float a = m.onda[c][k];
			float s = x[c][k] * (1 - .5f * std::abs(fb)) + fb * e.vuelve[c];	// así el feedback no sube tanto el volumen
			for(float& z : e.ap[c])	// paso que deja pasar todo y corre la fase
			{
				const float o = a * s + z;
				z = s - a * o;
				s = o;
			}
			e.vuelve[c] = s;
			e.graves[c] += graves * (s - e.graves[c]);
			s -= 2 * m.r[V][k] * (s - e.graves[c]);
			const float o = agudos * s + e.agudos[c];	// otro paso de fase
			e.agudos[c] = s - agudos * o;
			s += m.r[V][k] * (o - s);
			y[c][k] = x[c][k] * m.r[Seco][k] + s * m.r[Mojado][k];
		}
	}
}

// ---- Flanger ---------------------------------------------------------------

// Adaptado del Flanger de Surge (sst-effects, include/sst/effects/Flanger.h), Copyright 2018-2023, varios autores
// según el historial de Surge Synth Team, GPL v3 o posterior. https://github.com/surge-synthesizer/sst-effects
// De ahí salen el recorrido de la demora alrededor de una nota, la vuelta restada y sin graves, y una sola voz («Dry + Combs»).
// Cambia: sin la saturación, para que A y B se puedan juntar y la cola termine; lectura cúbica y volumen parejo.
void Cadena::flanger(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	const float graves = float(1 - std::exp(-2 * Pi * GravesQuedan / m_sr));	// el HF Damping de Surge como viene, a 48 kHz
	for(int k = 0; k < Tramo; ++k)
		for(int c = 0; c < 2; ++c)
		{
			const float s = i.l[c].fina(std::max(0.f, m.onda[c][k] - 1)), v = m.r[X][k] * s;	// 0 es la muestra anterior
			i.lp[c] += graves * (v - i.lp[c]);
			i.l[c].poner(x[c][k] + v - i.lp[c]);	// suma: las crestas de las vueltas caen donde lo seco y lo demorado se juntan
			auto& g = i.e.graves[c];
			g += graves * (s - g);
			y[c][k] = x[c][k] * m.r[Seco][k] + (s - 2 * m.r[V][k] * (s - g)) * m.r[Mojado][k];
		}
}

// ---- Tremolo ---------------------------------------------------------------

void Cadena::tremolo(Modulo& m, Instancia&, const Estereo& x, Estereo& y)
{
	for(int c = 0; c < 2; ++c)
		for(int k = 0; k < Tramo; ++k)
			y[c][k] = x[c][k] * m.onda[c][k];
}

// ---- EQ --------------------------------------------------------------------

void Cadena::eq(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	for(int k = 0; k < Tramo; ++k)
	{
		const float t = float(k + 1) / Tramo;
		float q[3][6];
		for(int b = 0; b < 3; ++b)
			for(int j = 0; j < 6; ++j)
				q[b][j] = m.bq[0][b][j] + (m.bq[1][b][j] - m.bq[0][b][j]) * t;
		for(int c = 0; c < 2; ++c)
		{
			float s = x[c][k];
			for(int b = 0; b < 3; ++b)
			{
				auto& z = i.e.eq[c][b];
				const float* p = q[b];
				const float v3 = s - z[1], v1 = p[0] * z[0] + p[1] * v3, v2 = z[1] + p[1] * z[0] + p[2] * v3;
				z[0] = 2 * v1 - z[0];
				z[1] = 2 * v2 - z[1];
				s = p[3] * s + p[4] * v1 + p[5] * v2;
			}
			y[c][k] = s * m.r[Mojado][k];
		}
	}
}

// ---- Crush -----------------------------------------------------------------

void Cadena::crush(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	auto& e = i.e;
	for(int k = 0; k < Tramo; ++k)
	{
		e.cuenta += m.r[Y][k];
		const bool toma = e.cuenta >= 1;	// menos muestras: se queda con una hasta la próxima
		if(toma)
			e.cuenta -= std::floor(e.cuenta);
		const float paso = std::exp2(1 - std::round(m.r[X][k]));
		for(int c = 0; c < 2; ++c)
		{
			if(toma)
				e.tiene[c] = std::round(x[c][k] / paso) * paso;
			y[c][k] = x[c][k] * m.r[Seco][k] + e.tiene[c] * m.r[Mojado][k];
		}
	}
}
// ---- Drive y Filter: con Surge ----------------------------------------------

void Cadena::drive(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	Estereo w;
	surge::distorsionar(i.s.get(), m.opcion, x, m.r[X], w);
	const float dc = float(1 - std::exp(-2 * Pi * 10 / m_sr));	// saca lo que algunas formas corren del cero
	for(int c = 0; c < 2; ++c)
		for(int k = 0; k < Tramo; ++k)
		{
			auto& d = i.e.dc[c];
			d[0] += dc * (w[c][k] - d[0]);
			const float sin = w[c][k] - d[0];
			i.lp[c] += m.r[Z][k] * (sin - i.lp[c]);	// Tone
			y[c][k] = x[c][k] * m.r[Seco][k] + i.lp[c] * m.r[Mojado][k];
		}
}

void Cadena::filtro(Modulo& m, Instancia& i, const Estereo& x, Estereo& y)
{
	Estereo w;
	surge::filtrar(m.coefs.get(), i.s.get(), m.opcion, x, w);
	for(int c = 0; c < 2; ++c)
		for(int k = 0; k < Tramo; ++k)
			y[c][k] = x[c][k] * m.r[Seco][k] + (std::isfinite(w[c][k]) ? w[c][k] : 0.f) * m.r[Mojado][k];
}
}
