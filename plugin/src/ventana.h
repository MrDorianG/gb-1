// La ventana: la cabecera, las pestañas Main, Edit, Matrix y Effects, y la biblioteca.
#pragma once

#include "biblioteca.h"
#include "edicion.h"
#include "efectos.h"
#include "foco.h"
#include "matriz.h"
#include "placamod.h"
#include "presets.h"
#include "procesador.h"

class Ventana final : public juce::AudioProcessorEditor, public panel::ConMenu, juce::ChangeListener, juce::Timer
{
public:
	static constexpr int Ancho = 1240, Alto = 790;
	enum Pestana { Main, Edit, Effects, Matrix };	// Matrix se ve entre Edit y Effects
	explicit Ventana(Procesador&);
	~Ventana() override;
	void paint(juce::Graphics&) override;	// sólo se ve si el DAW da otra proporción
	void resized() override;
	void setScaleFactor(float) override;
	void mouseDown(const juce::MouseEvent&) override;

	void abrirSyx(int lado, const juce::File&);
	void biblioteca(panel::Biblioteca::Que);
	void cerrarBiblioteca();
	void guardar();				// abre la ficha: nombre, autor y etiqueta
	bool enBiblioteca() const { return elegir.isVisible() || presets.isVisible(); }
	void pestana(Pestana);	// cierra la biblioteca si está abierta
	Pestana enCual() const { return Pestana(m_pestana); }
	bool enEdit() const { return m_pestana == Edit; }
	void forma(bool);		// la forma del LFO o la envolvente, en grande, en lugar de la pestaña
	void menuDe(panel::Mando&, const juce::MouseEvent&) override;	// clic derecho en una perilla: escribir el valor y lo que ofrezca el DAW
	void menuDe(std::vector<std::pair<juce::String, panel::Mando*>>, const juce::MouseEvent&) override;	// de un punto del Compressor
	void escribirValor(panel::Mando&);
	void cerrarValor();
	bool enForma() const { return grande.isVisible(); }

private:
	struct Panel final : juce::Component	// 1240 x 790 siempre; la ventana lo escala
	{
		explicit Panel(Ventana& ventana) : v(ventana) { setOpaque(true); }
		void paint(juce::Graphics&) override;
		void paintOverChildren(juce::Graphics& g) override { v.capa.pintarFijo(g); }
		Ventana& v;
		piezas::Fondo fondos[4];	// uno por pestaña
	};
	void changeListenerCallback(juce::ChangeBroadcaster*) override { actualizar(); }
	void timerCallback() override;
	void fondo(juce::Graphics&, Pestana) const;
	void acomodar(bool conBiblioteca, bool dePerformances = false);	// qué se ve
	void parametros();		// lo que depende de más de un parámetro
	void actualizar();		// presets, performances, deshacer y modulación
	void ladoMudo();	// apagado o sin volumen: la pantalla de Edit queda apagada
	void modulado();		// lo que se ve de las conexiones
	void leerPerformances();
	bool abrirPerformance(int);
	void elegido();			// doble clic en la lista: vuelve a la pestaña
	void moverPreset(int lado, int cuanto);
	void nuevaPerformance();
	void menuInit(int lado, juce::Component& pantalla);
	void moverPerformance(int cuanto);
	void poner(juce::RangedAudioParameter&, float valor);
	std::vector<juce::Component*> deMain();	// lo que tapa la biblioteca
	template<class F> void cambio(F&& f) { m_p.empezarCambio(); f(); m_p.terminarCambio(); }

	// El DAW fija el tamaño que quiera y GB-1 lo respeta: si lo corrige, los dos discuten sin fin y FL se congela.
	// La proporción sólo se cuida al arrastrar la esquina, que es de GB-1.
	struct Medidas final : juce::ComponentBoundsConstrainer
	{
		void checkBounds(juce::Rectangle<int>&, const juce::Rectangle<int>&, const juce::Rectangle<int>&, bool, bool, bool, bool) override;
	};
	void medidas();

	Procesador& m_p;
	Foco m_foco;
	Medidas m_medidas;
	float m_escala = 1;		// la de Windows, que avisa el DAW
	double m_ancho = Ancho;	// sin la escala: el que se guarda
	juce::SharedResourcePointer<panel::Letras> m_letras;
	std::vector<Procesador::Performance> m_performances;
	std::vector<Procesador::Mia> m_mias;
	juce::String m_aviso[2];
	Voz m_vista[2];			// lo último que se mostró
	int& m_ultimo;			// el último lado tocado: Edit se abre en ese
	int& m_pestana;			// los dos quedan en el procesador, para cuando el DAW cierra y abre la ventana
	std::unique_ptr<juce::FileChooser> m_elige;
	bool m_forma = false;
	juce::Component::SafePointer<panel::Mando> m_mando;	// el del menú o el del valor que se escribe
	std::vector<juce::Component::SafePointer<panel::Mando>> m_varios;	// los del punto
	juce::Point<float> m_menuEn;
	void menuEn(panel::Mando&, juce::Point<float>, bool conValor);
	juce::Rectangle<int> m_mandoEn;
	std::shared_ptr<juce::HostProvidedContextMenu> m_menuDaw;
	std::vector<std::function<void()>> m_delDaw;		// lo que hace cada opción del DAW
	int m_operador = 1;		// el del menú
	juce::String m_guardar;	// el nombre de la voz que se está por guardar

public:
	struct Lado
	{
		Lado(Ventana&, int);
		panel::Boton letra, antes, presets, despues, mono;
		panel::Visor visor;
		panel::Perilla pan, vol, cents, transpose, glide;
	};

	juce::Component marco;	// todo, y encima la capa, el menú y el campo para escribir un valor
	Panel todo{*this};
	Cartuchos cartuchos;
	Lado a, b;
	Lado& lado(int i) { return i ? b : a; }
	panel::Boton perfAntes, perfDespues, guarda, atras, adelante, principal, edit, matrix, efectos;
	panel::Visor perf;
	panel::Perilla out;
	panel::Vumetro niveles;
	panel::Boton dual, split, separar, centrar, corteMenos, corteMas;
	panel::Campo campo;
	panel::Rueda bend, mod;
	panel::Rango rango;
	panel::Teclado teclado;
	panel::Biblioteca elegir;
	panel::Presets presets;
	Edicion editar;
	Efectos modulos;
	panel::Capa capa;
	panel::PlacaMod placa;
	panel::Grande grande;
	panel::Matriz matriz;
	panel::Menu menu;
	juce::TextEditor valor;

private:
	juce::TooltipWindow m_ayuda{&marco};
	std::vector<std::unique_ptr<juce::ParameterAttachment>> m_atas;
};
