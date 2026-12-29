// La placa de abajo: los macros, los LFO, las envolventes y los azares. Y la forma en grande, para dibujarla.
#pragma once

#include "asignar.h"
#include "biblioteca.h"
#include "efectos.h"

namespace panel
{
// El punto blanco que recorre un dibujo. Aparte, para no repintar el dibujo.
class Cursor final : public juce::Component
{
public:
	Cursor(float radio, const juce::Component& de) : m_de(de), m_radio(radio) { setInterceptsMouseClicks(false, false); setSize(int(radio * 2) + 5, int(radio * 2) + 5); }
	void ir(Punto);		// en las coordenadas de su dueño; la ventana lo lleva arriba de todo, para no pintar de nuevo lo de abajo
	void paint(Graphics&) override;

private:
	const juce::Component& m_de;
	const float m_radio;
};

// El rastro que deja el punto sobre la onda de un LFO: lo que recorrió en los últimos 300 ms
class Estela final : public juce::Component
{
public:
	explicit Estela(const juce::Component& de) : m_de(de) { setInterceptsMouseClicks(false, false); }
	void ir(double x, float vueltas, Rect vidrio, Rect onda, const mod::Forma&, float cantidad);	// x: por dónde va, de 0 a 1; vueltas, por segundo; en las coordenadas de su dueño
	void cortar() { m_pasos.clear(); m_x = -1; setVisible(false); }
	void paint(Graphics&) override;

private:
	struct Paso { double cuando, avance; };
	const juce::Component& m_de;
	std::vector<Paso> m_pasos;
	double m_x = -1;
	float m_fuerza = 0;
	std::vector<juce::Path> m_trazos;	// uno, o dos si dio la vuelta; en sus coordenadas
	std::array<Rect, 2> m_tramos;		// de dónde a dónde va cada uno, y cuánta luz tiene en cada punta
	std::array<std::pair<float, float>, 2> m_luces;
	Rect m_vidrio;
};

// Las curvas de una envolvente, en fracción del ancho: dónde termina Delay, Attack, Decay, la nota apretada y Release
std::array<float, 5> tramosEnv(const mod::AjusteEnv&);
float alturaEnv(const mod::AjusteEnv&, const mod::DoblezEnv&, float x);	// de 0 a 1

class PlacaMod final : public juce::Component
{
public:
	static constexpr int Ancho = 1148, Alto = 128;
	PlacaMod(Procesador&, Capa&);
	static void fondo(Graphics&, Punto esquina);	// lo que no cambia
	void refrescar();
	void tic();				// 30 veces por segundo
	void elegir(int fuente);
	int cual() const { return m_cual; }
	void nombrar(int macro);
	void dejarDeNombrar(bool guarda);
	std::function<void()> alAbrirForma, alSoltarTeclado, alElegir;

	class Nombre final : public juce::Component, public juce::SettableTooltipClient
	{
	public:
		Nombre() { setMouseCursor(juce::MouseCursor::IBeamCursor); setTooltip("Click to rename"); }
		void mostrar(const juce::String& s) { if(s != texto) { texto = s; repaint(); } }
		void paint(Graphics&) override;
		void mouseUp(const juce::MouseEvent& e) override { if(alTocar && getLocalBounds().contains(e.getPosition())) alTocar(); }
		void mouseEnter(const juce::MouseEvent&) override { repaint(); }
		void mouseExit(const juce::MouseEvent&) override { repaint(); }
		juce::String texto;
		std::function<void()> alTocar;
	};
	struct Macro
	{
		explicit Macro(int);
		Perilla perilla;
		Nombre nombre;
		Dibujo valor;
		Fuente fuente;
	};
	std::array<std::unique_ptr<Macro>, mod::Macros> macros;
	std::array<std::unique_ptr<Fuente>, 8> fuentes;	// LFO 1 a 4, ENV 1 y 2, RND 1 y 2
	std::array<std::unique_ptr<Fuente>, 4> toque;	// Random, Velocity, Keyboard y Aftertouch, de a dos
	Dibujo dibujo, titulo;
	Estela estela;
	Cursor cursor;
	Boton antes, forma, despues, modo, sync;
	std::array<std::unique_ptr<Perilla>, 6> perillas;	// la sexta, sólo en los LFO
	Compas compas;
	juce::TextEditor nombre;

private:
	bool lfo() const { return m_cual >= mod::Lfo1 && m_cual <= mod::Lfo4; }
	bool env() const { return m_cual == mod::Env1 || m_cual == mod::Env2; }
	int indice() const { return m_cual - (lfo() ? mod::Lfo1 : env() ? mod::Env1 : mod::Rnd1); }
	void ligar();
	void girar(int);			// la forma, o el tipo de azar
	void cambiar(juce::RangedAudioParameter&, float);
	void dibujar(Graphics&, Rect) const;
	Procesador& m_p;
	Capa& m_capa;
	Modulacion m_mod;
	int& m_cual;				// queda en el procesador, para cuando se cierra y se abre la ventana
	int m_nombra = -1;
	double m_fase = 0;
	float m_cantidad = 1;		// Amount del LFO, con lo que lo mueve
};

// La forma en grande. En un LFO se dibujan los puntos y las curvas; en una envolvente, los puntos mueven las perillas.
class Lienzo final : public juce::Component
{
public:
	explicit Lienzo(Procesador&);
	void mostrar(int fuente, int grilla, int pincel);	// pincel: mod::Figura, o -1 para mover puntos
	void refrescar();
	Punto en(float x, float y) const;	// de 0 a 1, a píxeles
	Punto medio(int tramo) const;		// el puntito que curva; {-1, -1} si ese tramo no lo tiene. En una envolvente: Attack, Decay y Release
	std::array<Punto, 4> asas() const;	// de la envolvente: Delay, Attack, Decay con Sustain, y Release
	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent&) override;
	void mouseExit(const juce::MouseEvent&) override { sobre(-1); }
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseDoubleClick(const juce::MouseEvent&) override;

private:
	bool env() const { return m_cual == mod::Env1 || m_cual == mod::Env2; }
	struct Agarre { int punto = -1, medio = -1; bool hay() const { return punto >= 0 || medio >= 0; } };
	Agarre cual(Punto) const;
	mod::AjusteEnv ajuste() const;
	void poner(const mod::Forma&);
	void doblar(int tramo, float);
	Procesador& m_p;
	bool pinta() const { return m_pincel >= 0 && !env(); }
	void pasar(Punto);		// el pincel, hasta ahí: si el mouse saltó casillas, llena las del medio
	void sobre(int casilla);
	int casilla(Punto) const;
	int m_cual = mod::Lfo1, m_grilla = 8, m_pincel = -1, m_sobre = -1, m_ultima = -1;
	mod::Forma m_f;
	mod::AjusteEnv m_e;
	mod::DoblezEnv m_d;
	Agarre m_agarre;
	bool m_cambia = false;
	float m_c0 = 0, m_v0 = 0, m_s0 = 0;
};

class Grande final : public juce::Component
{
public:
	explicit Grande(Procesador&);
	void mostrar(int fuente);
	void refrescar();
	void tic();
	void resized() override;
	void paint(Graphics&) override;
	std::function<void()> alCerrar;

	std::function<void()> alSoltarTeclado, alGuardar;
	void dejarDeNombrar();

	Boton volver{Boton::Comun, "Back"}, listo{Boton::Comun, "Done"}, redonda{Boton::ConLuz, "Round", Ambar};
	Boton copiar{Boton::Comun, "Copy LFO"}, pegar{Boton::Comun, "Paste LFO"}, guardar{Boton::Comun, "Save shape"}, crear{Boton::Comun, "Save"}, cancelar{Boton::Comun, "Cancel"};
	juce::TextEditor nombre;
	std::array<std::unique_ptr<Boton>, mod::Figuras + 1> pinceles;	// el primero, los puntos
	juce::Viewport vista;		// las formas: las siete, las que trae GB-1 y las tuyas
	juce::Component lista;
	std::vector<std::unique_ptr<Boton>> fabrica, mias, borrar;	// las que trae GB-1, sin ×
	std::array<std::unique_ptr<Boton>, modula::Formas> formas;
	static constexpr std::array<int, 5> Grillas{0, 8, 12, 16, 32};
	std::array<std::unique_ptr<Boton>, Grillas.size()> grillas;
	Lienzo lienzo;
	Cursor cursor{6, *this};

private:
	bool lfo() const { return m_cual >= mod::Lfo1 && m_cual <= mod::Lfo4; }
	void poner(const mod::Forma&);
	void llenar();		// la lista de formas
	void nombrar(bool);
	Procesador& m_p;
	Modulacion m_mod;
	int m_cual = mod::Lfo1, m_grilla = 8, m_pincel = -1;
	Rect m_vidrio, m_lado, m_lista;
};
}
