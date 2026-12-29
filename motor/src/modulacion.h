// La modulación: LFO, envolventes, azar, macros y lo que trae cada nota, y a dónde va cada uno. Sin JUCE.
// Todo se calcula una vez cada 64 muestras.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace mod
{
constexpr int Conexiones = 64, Activas = 2 * Conexiones, Lfos = 4, Envs = 2, Rnds = 2, Macros = 4, Puntos = 128;	// 32 casillas del pincel con tres puntos cada una, y sobra

enum Fuente { Mac1, Mac2, Mac3, Mac4, Lfo1, Lfo2, Lfo3, Lfo4, Env1, Env2, Rnd1, Rnd2, Random, Velocity, Keyboard, Wheel, Aftertouch, Fuentes };	// el número queda en lo guardado: las nuevas, al final
enum Modo { Free, Trigger, OneShot };
enum Azar { Smooth, Steps, Waves, Chaos };

// Una vuelta del LFO: puntos de izquierda a derecha, de 0 a 1. La curva es del tramo que sigue.
struct Punto { float x, y, curva; bool operator==(const Punto&) const = default; };
struct Forma { std::array<Punto, Puntos> p{{{0, 0, 0}, {.5f, 1, 0}, {1, 0, 0}}}; int n = 3; bool redonda = true; bool operator==(const Forma&) const = default; };	// un seno
float curva(const Forma&, float x);

// El pincel llena la casilla i de n con una figura de altura y. Lo de afuera queda igual. Falso si no entra: no cambia nada.
enum Figura { Escalon, Sube, Baja, Triangulo, Figuras };
bool pintar(Forma&, int i, int n, float y, Figura);

// Las perillas van de 0 a 100. Sus valores iniciales son los del panel.
struct AjusteLfo { float rate = 38, fase = 0, delay = 0, fadeIn = 0, smooth = 0; bool sync = false; int div = 8, modo = Free; float cantidad = 100; };	// cantidad: cuánto actúa, sobre todo lo que mueve
struct AjusteEnv { float delay = 0, a = 42, d = 51, s = 50, r = 46; };
// Cuánto se dobla cada tramo de una envolvente, de -3 a 3: 0 es una recta, más va por arriba y menos por abajo. No son perillas.
struct DoblezEnv { float a = 0, d = -1, r = -1; bool operator==(const DoblezEnv&) const = default; };
constexpr float DoblezMaximo = 3;
float doblar(float t, float c);		// un tramo que sube, de 0 a 1
inline float bajar(float t, float c) { return doblar(1 - t, c); }
float doblezPor(float y);			// el del tramo que pasa por y en su mitad
struct AjusteRnd { float rate = 43.5f, smooth = 0; bool sync = false; int div = 8, tipo = Smooth; float delay = 0, fadeIn = 0; };
double hercios(float rate);		// de 0,05 a 100
float segundos(float perilla);	// Delay y Fade In del LFO y del RND: de 2 ms a 4 s; en 0, nada
float segundosEnv(float perilla);	// las envolventes: hasta 5 s
float azar(int tipo, double fase, float smooth, uint32_t cual);	// de 0 a 1; con la misma fase da siempre lo mismo

struct Destino
{
	enum Que : uint8_t { Nada, DeVoz, Mezcla, Efecto, Perilla } que = Nada;
	int8_t lado = 0;
	int16_t cual = 0;	// DeVoz: el byte de la voz. Efecto: lugar * 5 + perilla. Los demás, abajo.
};
enum DeMezcla { Pan, Vol, Cents, Transpose, DeMezclas };
constexpr int Semitonos = 36;	// Transpose, para cada lado
constexpr int DeLfo = 6, DeEnv = 5, DeRnd = 4, Perillas = Lfos * DeLfo + Envs * DeEnv + Rnds * DeRnd + Macros;	// LFO y ENV, en el orden de sus ajustes; RND: Rate, Smooth, Delay y Fade In
constexpr int CantidadLfo = 5;	// la última de cada LFO
constexpr int perillaLfo(int i, int k) { return i * DeLfo + k; }
constexpr int perillaEnv(int i, int k) { return Lfos * DeLfo + i * DeEnv + k; }
constexpr int perillaRnd(int i, int k) { return Lfos * DeLfo + Envs * DeEnv + i * DeRnd + k; }
constexpr int perillaMac(int i) { return perillaRnd(Rnds, 0) + i; }

// La cantidad va de -1 a 1, sobre todo el recorrido del destino. Bipolar mueve la mitad para cada lado.
struct Conexion { Fuente s = Mac1; Destino d; float cantidad = 0; bool bipolar = false, muda = false; };
bool acepta(Fuente, const Destino&);

struct Mapa
{
	std::array<Conexion, Conexiones> c{};
	int n = 0;
	std::array<Forma, Lfos> formas{};
	std::array<AjusteLfo, Lfos> lfo{};
	std::array<AjusteEnv, Envs> env{};
	std::array<DoblezEnv, Envs> dobleces{};
	std::array<AjusteRnd, Rnds> rnd{};
	std::array<float, Macros> mac{};	// de 0 a 1
};

struct Reloj { double bpm = 120, compas = 4, posicion = 0; bool toca = false; };	// posicion en negras, desde el principio de la canción

class Comun;

// Lo que trae una nota: su fuerza, su altura, su azar, sus envolventes y los LFO que arrancan con ella
class Nota
{
public:
	void empezar(int tecla, int fuerza, float azar);
	void tecla(int);	// la nota sigue, en otra
	void soltar() { m_apretada = false; }
	void avanzar(const Comun&, float dt);	// deja listos los valores de ahora
	float valor(const Conexion& c) const { return (m_v[c.s] - (c.bipolar ? .5f : 0.f)) * m_fuerza[c.s] * c.cantidad; }
	float fuente(Fuente s) const { return m_v[s]; }	// de 0 a 1

private:
	struct Env { int tramo = 0; float x = 0, v = 0, desde = 0; };
	void tomar(const Comun&);		// lo que es de todas
	void arrancar(const Comun&);	// lo primero: que las perillas ya encuentren lo que las mueve
	void macros(const Comun&, const float* p);
	void fuerzaLfo(int i, const float* p, float cantidad);	// Delay, Fade In y Amount
	void envolvente(Env&, const float* p, const DoblezEnv&, float dt) const;
	std::array<float, Fuentes> m_v{}, m_fuerza{};
	std::array<Env, Envs> m_env{};
	std::array<double, Lfos> m_fase{};
	std::array<float, Lfos> m_suave{};
	double m_edad = 1e9;	// como si hiciera mucho que empezó
	bool m_apretada = false, m_nueva = true;
	friend class Comun;
};

// Las conexiones que van a un mismo lugar, ya revisadas
struct Lista
{
	struct Activa { Conexion c; int indice, grupo; };
	std::array<Activa, Activas> a;
	std::array<int, Activas> cual;		// de cada grupo, a dónde va
	std::array<float, Activas> sube;		// y cuánto puede sumar como mucho, de 0 a 1
	int n = 0, grupos = 0;
	void sumar(const Nota&, float* suma) const;	// por grupo, en fracción del recorrido
};

// Lo que es uno solo para todas las notas
class Comun
{
public:
	Comun() { for(auto& v : m_vivo) v = -1; }
	void preparar(double muestrasPorSegundo);
	void semilla(uint32_t s) { m_azar = s ? s : 1; }
	void poner(const Mapa&);
	void rueda(int valor) { m_rueda = float(valor) / 127; }
	void presion(int valor) { m_presion = float(valor) / 127; }	// el aftertouch del canal
	bool avanzar(const Reloj&);				// los 64 siguientes; true si cambiaron las listas
	float dado();							// de 0 a 1, para una nota nueva
	bool porNota(Fuente) const;				// si puede valer distinto en cada nota
	float paso() const { return m_dt; }		// segundos

	Nota ultima;							// la última tocada: mueve la mezcla, los efectos y la modulación
	Lista voz[2], mezcla, efectos, perillas;	// en voz: los bytes, y DeVozCents y DeVozTranspose. En mezcla: lado * 2 + Pan o Vol
	static constexpr int DeVozCents = 200, DeVozTranspose = 201;

	void vivo(const Lista&, int grupo, float v) const;		// dónde quedó el destino, de 0 a 1
	float vivo(int conexion) const { return conexion >= 0 && conexion < Conexiones ? m_vivo[size_t(conexion)].load(std::memory_order_relaxed) : -1.f; }

	// Para el dibujo, de cualquier hilo. LFO: de 0 a 1. ENV: tramo + por dónde va, o -1 en silencio. RND: vueltas.
	float vueltas(int lfo) const { return m_vueltas[size_t(lfo)].load(std::memory_order_relaxed); }	// por segundo: mirado 30 veces por segundo, un LFO rápido parece lento
	double donde(int fuente) const { return m_donde[size_t(fuente)].load(std::memory_order_relaxed); }

private:
	friend class Nota;
	void ajustes(const Nota&, float* p) const;	// las perillas, con lo que las mueve
	double hercios(float rate, bool sync) const;	// con sync, rate es el lugar de la división
	void armar();								// las listas
	void empezar() { if(m_nueva) { avanzar(m_reloj); m_nueva = true; } }	// que la primera nota ya encuentre los valores

	// Una conexión entra y sale de a poco: ponerla, mutearla o cambiar la cantidad no hace ruido
	struct Puesta { Conexion c; float meta; int indice; };	// en c, la cantidad de ahora; indice -1: ya la sacaron
	std::array<Puesta, Activas> m_puestas;
	int m_hay = 0;
	bool m_mueve = false;

	Mapa m;
	Reloj m_reloj;
	std::array<float, Perillas> m_p{};
	std::array<bool, Fuentes> m_usa{};
	std::array<bool, Macros> m_macMovido{};		// los que mueve otro: valen distinto en cada nota
	std::array<float, Fuentes> m_v{};			// las que son de todas
	std::array<double, Lfos> m_faseLfo{};
	std::array<double, Rnds> m_faseRnd{};
	std::array<float, Lfos> m_suave{};
	float m_rueda = 0, m_presion = 0, m_dt = 64 / 48000.f, m_llega = 1;
	uint32_t m_azar = 0x9e3779b9u;
	bool m_nueva = true;
	mutable std::array<std::atomic<float>, Conexiones> m_vivo;
	std::array<std::atomic<double>, Fuentes> m_donde{};
	std::array<std::atomic<float>, Lfos> m_vueltas{};	// por segundo
};
}
