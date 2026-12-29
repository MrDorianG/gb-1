// La pestaña Edit: la voz completa de un lado. Mide igual que el panel, así las medidas son las de la maqueta.
#pragma once

#include "biblioteca.h"
#include "procesador.h"

#include <map>

class Edicion final : public juce::Component
{
public:
	explicit Edicion(Procesador&);
	static void fondo(juce::Graphics&);	// lo que no cambia
	void mostrar(int lado);
	void elegirOperador(int);			// 1 a 6
	void refrescar();					// lee la voz y repinta lo que cambió
	void pantalla(const juce::String& n, const juce::String& origen) { visor.mostrar(n, {}, origen, visor.prendido()); }
	void suena(bool b) { visor.prender(b); }	// si no, la pantalla queda apagada
	void guardar();						// la primera vez pide el nombre; la segunda lleva a elegir dónde
	void dejarDeNombrar();
	int lado() const { return m_lado; }
	int operador() const { return m_op; }
	void paint(juce::Graphics&) override;
	void paintOverChildren(juce::Graphics&) override;	// el brillo de los vidrios

	std::function<void(int lado)> alCambiarLado;
	std::function<void()> alBiblioteca, alSoltarTeclado;
	std::function<void(const juce::String&)> alElegirDestino;	// con el nombre ya escrito

	panel::Boton editA, editB, copiar, guarda;
	panel::Visor visor;
	juce::TextEditor nombre;

	struct Carta final : juce::Component, juce::SettableTooltipClient	// un operador, resumido
	{
		explicit Carta(int n);
		void mouseDown(const juce::MouseEvent&) override;
		void paint(juce::Graphics&) override;
		const int n;
		bool sale = false, elegida = false, on = true, avisa = false;	// avisa: adentro hay algo modulado
		juce::Colour color;
		panel::Boton prende;
		panel::Perilla nivel;
		panel::Envolvente env;
		std::function<void()> alElegir;
		std::function<void(juce::Point<float>)> alMenu;	// clic derecho, y dónde en el panel
	};
	std::array<std::unique_ptr<Carta>, 6> cartas;	// del 1 al 6

	panel::Mando& del(int byte) { return *m_mandos.at(byte); }	// 0 a 20, del operador elegido; desde 126, los comunes
	panel::Envolvente env, tono;
	panel::Dibujo frecuencia, escala, algoritmo, onda;
	panel::Boton relacion, fija, curvaIzq, curvaDer, algMenos, algMas, sync, forma, lfoSync;

private:
	void poner(int byte, std::unique_ptr<panel::Mando>);
	void ligar();
	ControlVoz& control(int byte) { return m_p.control(m_lado, byte < 21 ? (6 - m_op) * 21 + byte : byte); }
	void cambiar(ControlVoz&, int valor);	// el valor guardado; es un paso para deshacer
	void girar(int byte);	// al siguiente, y del último al primero
	void conectar(panel::Envolvente&, int byte);

	Procesador& m_p;
	int m_lado = 0, m_op = 1;
	Voz m_voz;
	std::map<int, std::unique_ptr<panel::Mando>> m_mandos;
};
