#pragma once
#include <array>
#include <atomic>

#include "cadena.h"
#include "lado.h"
#include "modulacion.h"

struct AjusteLado
{
	bool on = true;
	float vol = .8f;	// 0 a 1
	float pan = 0;		// -1 izquierda, 1 derecha
	float cents = 0;
	int transpose = 0;	// semitonos
	bool mono = false;
	int glide = 0;	// 0 a 99
	bool operator==(const AjusteLado&) const = default;
};

struct Evento
{
	int muestra;	// dentro del bloque del DAW, en orden
	uint8_t d[3];	// mensaje MIDI
};

// Los dos lados, los efectos y la mezcla. Nunca dos llamadas a la vez.
class Motor
{
public:
	explicit Motor(double muestrasPorSegundo = 48000);
	void preparar(double muestrasPorSegundo);	// no llamarla mientras suena

	void ajustar(int lado, const AjusteLado&);
	void modo(bool split, int corte);	// en Split, A toca por debajo del corte
	void ponerVoz(int lado, const Voz&);	// corta lo que suena
	void cambiarVoz(int lado, const Voz&);	// lo que suena termina con el preset anterior
	void editarVoz(int lado, const Voz&);
	void rangoBend(int semitonos) { for(auto& c : m_c) c.lado.rangoBend(semitonos); }	// 1 a 24
	void soltarTodo();
	void efecto(int lugar, const fx::Ajuste& a) { m_fx[lugar] = a; m_cadena.ajustar(lugar, a); }
	void salida(float ganancia) { m_salMeta = ganancia; }	// lo último, después de los efectos; en 1 no toca nada
	void tempo(double bpm, double pulsosPorCompas, double posicion = 0, bool toca = false);	// posicion: en negras, al empezar el bloque
	void modulacion(const mod::Mapa&);
	float vivo(int conexion) const { return m_comun.vivo(conexion); }	// dónde está su destino, de 0 a 1; -1 si no mueve nada. De cualquier hilo
	bool filtraNotas(int lugar) const { return m_porNota[0].load(std::memory_order_relaxed) == lugar || m_porNota[1].load(std::memory_order_relaxed) == lugar; }	// si ese Filter es uno por nota; de cualquier hilo
	double cola() const { return m_cadena.cola(); }
	fx::comp::Medida mide(int lugar) const { return m_cadena.mide(lugar); }	// lo que hace el Compressor de ese lugar; de cualquier hilo
	float faseEfecto(int lugar) const { return m_cadena.fase(lugar); }	// de cualquier hilo

	float vueltas(int lfo) const { return m_comun.vueltas(lfo); }
	double donde(int fuente) const { return m_comun.donde(fuente); }	// para el dibujo; ver mod::Comun

	void procesar(float* izq, float* der, int muestras, const Evento* eventos = nullptr, int cantidad = 0);

private:
	struct Canal
	{
		Lado lado;
		AjusteLado a;
		float g[2] = {}, meta[2] = {};	// volumen a izquierda y a derecha
		float vol = 1, pan = 0, prendido = 1;	// si algo mueve la mezcla, las perillas llegan de a poco y la modulación se suma directa
		bool directo = false;
		float buf[Lado::Bloque] = {};
		float reparte[2] = {.70710678f, .70710678f};	// de lo filtrado por nota, cuánto a cada lado
		float grave = 0;	// lo que está por debajo de 10 Hz: se resta
	};
	void evento(const uint8_t*);
	void bloque();	// los 64 siguientes, en m_sal
	void mezcla(int lado, float vol, float pan, float prendido);
	void mover();	// la mezcla y los efectos, con la modulación
	int filtroDeNotas(int lado) const;	// el lugar del Filter que ese lado puede tener por nota, o -1
	void soltarUltima();
	void enlazar();	// cada lado, con lo que lo mueve

	static_assert(Lado::Bloque == fx::Tramo);
	Canal m_c[2];
	fx::Cadena m_cadena;
	fx::Ajuste m_fx[fx::Lugares];	// como están las perillas
	fx::Ajuste m_base[fx::Lugares];	// las de Filter, EQ y Phaser cuando algo los mueve: llegan de a poco a donde están las perillas
	float m_pasoBase = 1, m_pasoMezcla = 1, m_pasoGrave = 0;
	mod::Comun m_comun;
	mod::Reloj m_reloj;
	std::atomic<int> m_porNota[2] = {-1, -1};
	int m_tecla = -1;				// la de la última nota, o la que quedó apretada cuando se soltó
	struct Apretada { uint8_t tecla, lados; };
	std::array<Apretada, 128> m_apretadas{};	// en orden; lados: en cuáles entró, de a bit
	int m_cuantas = 0;
	int apretada(int tecla) const;
	void apretar(int tecla, int fuerza, int lados, float azar);
	void soltar(int tecla);
	bool m_pedal = false, m_debe = false;	// soltada con el pedal puesto
	double m_sr = 48000;
	fx::Estereo m_sal = {};
	bool m_split = false;
	int m_corte = 60;
	int m_pos = Lado::Bloque;	// por dónde va el bloque de 64 ya calculado
	float m_paso = 0, m_salG = 1, m_salMeta = 1;
	const Tablas* m_tablas = nullptr;
};
