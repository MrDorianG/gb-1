#pragma once
#include "cadena.h"
#include "modulacion.h"
#include "voz.h"
#include <memory>

struct Tablas;	// lo del motor que depende de la frecuencia

// El Filter cuando cada nota tiene el suyo. p: las perillas, sin la modulación.
struct FiltroNotas
{
	bool on = false;
	int lugar = 0, tipo = 0;
	std::array<float, fx::Perillas> p{};
};

// Un DX7: 16 voces, mono, con su propio LFO y sus propios controles.
// Es el reparto de voces de Dexed (PluginProcessor.cpp). Mono y Glide son nuestros; apagados, suena idéntico.
class Lado
{
public:
	static constexpr int Bloque = 64, Voces = 16;

	// Antes de usar cualquier lado, el hilo tiene que elegir la frecuencia.
	static const Tablas* frecuencia(double muestrasPorSegundo);	// la calcula si hace falta, y la usa
	static void usar(const Tablas*);	// sin espera, para el hilo de audio

	Lado();
	~Lado();
	void reiniciar();	// como recién creado; conserva la voz, Transpose y la afinación

	bool liga(int tecla) const;	// en Mono: si suena esa tecla y la próxima nota la sigue, sin arrancar de nuevo
	void notaOn(int nota, int fuerza, float azar = 0);	// azar: su Random, de 0 a 1
	void notaOff(int nota);
	void pedal(bool apretado);
	void rueda(int valor);	// 0 a 127
	void bend(int valor);	// 0 a 16383, centro en 8192
	void soltarTodo();		// suelta teclas y pedal; las notas terminan solas
	void callar();			// corta ya

	void ponerVoz(const Voz&);		// otro preset: corta lo que suena
	void cambiarVoz(const Voz&);	// otro preset: lo que suena termina con el anterior
	void editarVoz(const Voz&);		// cambia un control: sigue sonando
	void afinacion(float cents);
	void transpose(int semitonos);	// se toma al empezar la nota; su modulación, en el momento
	void rangoBend(int semitonos);	// para cada lado; en un DX7, 2
	void mono(bool);	// una nota por vez, la última tocada; al soltarla vuelve a la anterior que siga apretada. Suelta lo que suena.
	void glide(int valor, double muestrasPorSegundo);	// 0 apagado, 1 a 99: cada nota sale de la altura de la anterior. Las velocidades son las del portamento de Dexed.

	void modular(const mod::Comun*, int lado);	// de quién salen las modulaciones; nullptr: ninguna, y suena igual que antes

	void filtrar(const FiltroNotas&, const mod::Comun*);	// antes de cada tramo; entra y sale de a poco

	int lugarFiltro() const;

	void bloque(float* salida);		// 64 muestras
	// Y además lo filtrado, con ganancia (la del volumen) a la entrada de cada filtro: los que saturan suenan según cuánto les llega.
	// cuanto: de 0 a 1, cuánto de lo filtrado va en lugar de salida. Falso si no hay nada filtrado.
	bool bloque(float* salida, const float* ganancia, float* filtrado, float* cuanto);

private:
	struct Interno;
	std::unique_ptr<Interno> m;
};
