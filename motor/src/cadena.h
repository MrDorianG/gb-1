// Los seis módulos de efectos, en fila. Sin JUCE.
// A y B son dos cadenas. Se suman apenas lo que sigue da lo mismo con la mezcla que por separado, así cada efecto corre una sola vez.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>

#include "surge.h"

namespace fx
{
// El orden es el que queda en los proyectos guardados: no se cambia
enum Tipo { Vacio, Chorus, Phaser, Tremolo, Drive, Eq, Filter, Delay, Reverb, Crush, Flanger, Compressor, Tipos };
constexpr int Orden[Tipos] = {Chorus, Phaser, Flanger, Tremolo, Drive, Eq, Compressor, Filter, Delay, Reverb, Crush, Vacio};	// el de la lista y las flechas
enum De { SoloA, Ambos, SoloB };
constexpr int Lugares = 6, Perillas = 10, Divisiones = 17, Tramo = 64;
constexpr int DivisionInicial = 7;	// 1/8 con puntillo
constexpr int Congela = Divisiones - 1;	// Freeze: la onda queda quieta. El Delay no la tiene
using Estereo = float[2][Tramo];

struct Perilla
{
	const char* rotulo;
	float inicial;						// todas van de 0 a 100
	std::string (*texto)(float);
	bool medio = false;					// el cero está en el medio: la escala se llena desde ahí
	int opciones = 0;					// si no es 0, no es perilla: elige de una lista (el Type de Drive y Filter)
	float cero = 50;					// con medio: dónde está el cero, de 0 a 100
};
// De una lista de n, guardada de 0 a 100
inline int opcion(float v, int n) { const int i = int(v * float(n - 1) / 100 + .5f); return i < 0 ? 0 : i >= n ? n - 1 : i; }
inline float valorOpcion(int i, int n) { return n > 1 ? float(i) * 100 / float(n - 1) : 0; }
struct Ficha
{
	const char* nombre;
	bool hecho;							// los que faltan dejan pasar el sonido
	bool conTempo;						// la primera perilla puede seguir el tempo
	std::array<Perilla, Perillas> p;	// las dos primeras son las grandes; sin rótulo, no hay. La sexta llegó con el Stereo del Phaser; en el EQ es Mid Q y en Chorus, Delay y Reverb, Low Cut. De la séptima en adelante, sólo las usa el Compressor
};
const Ficha& ficha(int tipo);
// Drive: la perilla va de 0 a 48 dB; en las formas que se pliegan, a 36, y en Digital, a 24. Al subirla, la salida baja sola una parte de lo que esa forma sube: crece, pero no se dispara.
float compensaDrive(int forma, float v);	// cuántos dB mueve la salida
float nivelDrive(float v);					// Level, en dB
float nivelFiltro(float v);				// Level del Filter, en dB: de -24 a +6
// Las perillas van de a 1 %; Time del Delay, de a 1 ms. Da el valor redondeado, más esos pasos.
float mover(int tipo, int perilla, float v, int pasos);
float posicionDelay(float ms);
// Feedback del Phaser y del Flanger: de -100 a 100 %, con el 0 en el medio de la perilla
inline float vueltas(float v) { return (v - 50) / 50; }			// de -1 a 1
constexpr float QUno = 29.40575f;	// la perilla de Mid Q en 1
float valorQ(float v);				// de 0,3 a 18
const char* division(int);				// "1/8."
// Dónde cae una división en el recorrido de Rate o Time, de 0 a 1, y al revés: más Rate es más rápido, más Time es más largo
float lugarDivision(int tipo, int div);
int divisionEn(int tipo, float lugar);
double pulsos(int div, double compas);	// cuánto dura, en negras; Freeze, infinito
float ondaTremolo(float forma, float x);	// forma de 0 a 100, x de 0 a 1: da de -1 a 1
// El peine del Flanger: cuánto demora, en segundos, con la onda de -1 a 1; y cuánto pasa de lo seco y de lo demorado
double demoraFlanger(float center, float depth, float onda);
struct Peine { float seco, mojado, vuelve; };
Peine peine(float mix, float feedback);
constexpr float GravesQuedan = 312;	// Hz. Con Feedback negativo lo mojado se invierte, menos los graves: así no se pierden
constexpr float AgudosQuedan = 8000;	// y en el Phaser, menos los agudos: arriba de todo sus pasos vuelven a estar en fase
// El Compressor. Cada perilla y cada punto quieren decir siempre lo mismo: el modo sólo elige cuáles se usan.
namespace comp
{
enum Modo { Tres, Dos, Una, Limite, Modos };
enum Cual { VolAlta, VolMedia, VolBaja, Ataque, Suelta, Mezcla, Division, Nivel, Ganancia, Techo };	// las perillas
enum Banda { Baja, Media, Alta, Sola, Bandas };
enum Punto { UmbralBaja, RazonBaja, UmbralSube, RazonSube, Puntos };	// lo fuerte baja, lo flojo sube
using DePuntos = std::array<std::array<float, Puntos>, Bandas>;	// umbrales en dB; razones de 0 (nada) a 100 (pega el volumen al umbral)
extern const char* const Nombre[Modos];
extern const DePuntos Iniciales;
struct Limites { float desde, hasta; };
constexpr Limites DeUmbral[2] = {{-60, 0}, {-70, -10}};		// baja y sube
constexpr float Aparte = 2;									// el de abajo queda siempre 2 dB por debajo del otro
constexpr int CuantasBandas[Modos] = {3, 2, 1, 1};
constexpr int BandaDe[Modos][3] = {{Baja, Media, Alta}, {Baja, Alta, Alta}, {Sola, Sola, Sola}, {Sola, Sola, Sola}};
bool usa(int modo, int perilla);
float curva(const std::array<float, Puntos>&, float db);	// cuántos dB mueve a lo que mide db
float curva(const std::array<float, Puntos>&, float dbSube, float dbBaja);	// con una medida para cada punto
constexpr float PorAtaque[Bandas] = {2, 1, .5f, 1}, PorSuelta[Bandas] = {40 / 28.f, 1, 15 / 28.f, 1};	// los agudos, más rápido que los graves. Las perillas muestran los de Mid
float ganancia(float v);			// Gain, en dB
float techo(float v);				// Ceiling, en dB
float posicionTecho(float db);
float mezclar(float mueve, float volumen, float mezcla);	// lo que cambia al final, en dB: Mix de 0 a 1, con el volumen de la banda sólo en lo comprimido
std::string razon(float);			// "4.0:1", "inf:1"
std::string db(float);
struct Medida { float entra[3], mueve[3]; };	// por banda, de abajo para arriba: lo que mide y lo que la mueve, en dB
}
// Lo que hacen de verdad Drive y Filter, para dibujarlo
struct FiltroDe { float hz, resonancia, seco, mojado; };
FiltroDe filtroDe(const std::array<float, Perillas>&);	// lo que hacen sus perillas
void curvaDrive(int forma, float perillaDrive, int n, float* y);	// con la entrada de -1 a 1
void respuestaFiltro(int filtro, float perillaCutoff, float perillaResonance, int n, float* db);	// de 20 Hz a 20 kHz

struct Ajuste
{
	int tipo = Vacio;
	bool on = true;
	int de = Ambos;
	bool sync = false;
	int div = DivisionInicial;
	std::array<float, Perillas> p{};
	int modo = 0;			// del Compressor
	comp::DePuntos puntos = comp::Iniciales;
	bool directo = false;	// los valores llegan en un tramo, sin glide: los mueve la modulación. El Delay no lo usa
	bool operator==(const Ajuste&) const = default;
};

// Memoria que se vacía sin recorrerla: lo anterior a limpiar() se lee como silencio
class Linea
{
public:
	void crear(int minimo);
	void usar(int minimo);				// de lo creado, sólo esto: así un efecto corto no recorre la memoria del Delay
	void limpiar() { m_llenas = 0; }
	void poner(float x) { m_w = (m_w + 1) & m_masc; m_d[m_w] = x; m_llenas += m_llenas <= m_masc; }
	void pisar(int n, float x) { m_d[(m_w - uint32_t(n)) & m_masc] = x; }
	float leer(int n) const { return uint32_t(n) < m_llenas ? m_d[(m_w - uint32_t(n)) & m_masc] : 0; }	// 0 es la última que entró
	float entre(float n) const { const int i = int(n); const float a = leer(i); return a + (leer(i + 1) - a) * (n - float(i)); }
	float fina(double n) const;			// cúbica: no apaga los agudos al mover la lectura
	int largo() const { return int(m_masc) + 1; }

private:
	struct Suelta { void operator()(float* p) const { std::free(p); } };
	std::unique_ptr<float[], Suelta> m_d;
	uint32_t m_tope = 0, m_masc = 0, m_w = 0, m_llenas = 0;
};

class Cadena
{
public:
	void preparar(double muestrasPorSegundo);
	void ajustar(int lugar, const Ajuste& a) { m_m[lugar].pedido = a; }
	void tempo(double bpm, double pulsosPorCompas);
	void callar();						// corta las colas
	// a y b se pierden. ya: de cada lado, lo que las notas traen filtrado; se suma después de ese lugar, que es el de su Filter.
	struct YaFiltrado { int lugar = -1; Estereo x; };
	void procesar(Estereo& a, Estereo& b, Estereo& salida, const YaFiltrado* ya = nullptr);
	double cola() const;				// segundos que sigue sonando al parar
	float fase(int lugar) const { return float(m_vista[lugar].load(std::memory_order_relaxed) * (1 / 4294967296.)); }	// para dibujar el Phaser; de cualquier hilo
	comp::Medida mide(int lugar) const;	// para dibujar el Compressor; de cualquier hilo
	bool juntar = true;					// sólo para comparar en las pruebas

private:
	enum { Seco, Mojado, X, Y, Z, W, V, Valores };	// qué es cada uno depende del efecto
	struct Toma { int vieja = 1, nueva = 1; float x = 1; };	// una demora que cambia con fundido, sin chasquido
	struct Instancia
	{
		Linea l[2], tanque[10];
		float lp[2] = {};
		struct { float ap[2][6], vuelve[2], graves[2], agudos[2], eq[2][3][2], tiene[2], cuenta, dc[2][2], cruce[2][5][2], grave[2][2]; } e{};	// Phaser, EQ, Crush, Drive, Compressor y Low Cut
		std::unique_ptr<surge::Estado, void (*)(surge::Estado*)> s{nullptr, surge::borrar};	// Drive y Filter
		int silencio = 0;				// tramos seguidos sin entrada ni salida
		bool limpia = true;
	};
	struct Modulo
	{
		Ajuste pedido;
		struct { bool vale = false; Ajuste de; double bpm = 0, compas = 0; float meta[Valores] = {}, escala = 0; int toma = 1; } hecho;	// a dónde van los valores: si nada cambió, no se vuelve a calcular
		int tipo = Vacio;
		float g[2] = {}, gr[2][Tramo] = {};		// cuánto pasa por el efecto cada lado
		bool va[2] = {};
		float v[Valores] = {}, r[Valores][Tramo] = {};
		int de = Ambos, opcion = 0;		// como tipo: cambian con el efecto apagado
		std::unique_ptr<surge::Coefs, void (*)(surge::Coefs*)> coefs{nullptr, surge::borrar};	// del Filter
		float separa = 0, sr[Tramo] = {};	// 0: acá A y B ya van juntas
		struct { float fin[10] = {}, paso[10] = {}; int falta = 0; } largos;	// los de la reverb, que se deslizan
		Toma toma;
		double lee = 2, vel = 0, leeR[Tramo] = {};	// la lectura del Delay, que se desliza como una cinta
		bool conOnda = false;
		float onda[2][Tramo] = {}, suave[2] = {};	// del Phaser, el Flanger y el Tremolo, calculadas una vez
		float bq[2][3][6] = {};				// del EQ: los coeficientes de antes y los de ahora
		struct { comp::DePuntos antes{}, ahora{}; float mide[3] = {}, alta[3] = {}, baja[3] = {}, mueve[3] = {}, gana[3] = {-1, -1, -1}; bool nace = true; } comp;	// del Compressor: lo que mide cada banda, de A y B juntas
		float fundido[Tramo] = {};
		uint32_t fase[2] = {}, paso[2] = {};
		Instancia ins[2];
	};
	void avanzar(Modulo&, bool separadas);
	void correr(Modulo&, int cual, Estereo& x);
	void limpiar(Instancia&);
	void comprimir(Modulo&, Estereo& a, Estereo& b);
	void chorus(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void delay(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void reverb(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void phaser(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void flanger(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void tremolo(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void eq(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void crush(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void drive(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void filtro(Modulo&, Instancia&, const Estereo& x, Estereo& y);
	void ondas(Modulo&, bool parado);
	double hercios(const Ajuste&) const;
	int demora(const Ajuste&) const;	// de Delay, en muestras

	double m_sr = 48000, m_bpm = 120, m_compas = 4;
	float m_paso5 = 0, m_paso30 = 0, m_pasoG = 0, m_cinta = 0;
	bool m_nueva = true;				// todavía no sonó nada: los cambios no necesitan fundido
	std::array<Modulo, Lugares> m_m;
	std::atomic<uint32_t> m_vista[Lugares] = {};
	std::atomic<float> m_entra[Lugares][3] = {}, m_mueve[Lugares][3] = {};
};
}
