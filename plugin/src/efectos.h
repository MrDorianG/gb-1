// La pestaña Effects: seis módulos en una fila que se desliza; se ven cuatro. Las medidas son las de la maqueta.
#pragma once

#include "biblioteca.h"
#include "compresor.h"
#include "procesador.h"

// Con Tempo sync, la perilla de velocidad o de tiempo pasa a elegir una división
class Compas final : public panel::Mando
{
public:
	Compas() : Mando("Division", panel::Claro, 150, {}) {}
	void paint(juce::Graphics&) override;
	juce::String rotulo;
	float ancho = 110, letra = 18;	// los de la perilla que reemplaza
	float agranda = 1;
	std::function<int()> efecto;	// de qué tipo es, si se puede modular
	juce::String mueve;				// la perilla que reemplaza
	bool seEscribe() const override { return false; }	// una división se elige arrastrando
	juce::String destino() const override { return efecto ? mueve : Mando::destino(); }
	float lugar() const override { return efecto ? fx::lugarDivision(efecto(), juce::roundToInt(m_valor)) : proporcion(); }
	float hasta() const override { return float(efecto && efecto() == fx::Delay ? fx::Congela - 1 : fx::Congela); }	// el Delay no tiene Freeze
	juce::Rectangle<float> visor() const override;
};

class Efectos final : public juce::Component, private juce::Timer
{
public:
	explicit Efectos(Procesador&);
	static void fondo(juce::Graphics&);	// lo que no cambia
	void cerrarListas();
	void tic();							// Escape cancela el arrastre, y en el borde corre la fila
	bool llevando() const { return m_lleva >= 0; }
	std::function<void(bool)> alLlevar;	// empieza y termina
	static constexpr int Ven = 4;
	void correr(float primero, bool suave = true);	// cuál queda a la izquierda, de 0 a 2
	int primero() const { return m_fin; }
	void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;	// de costado o con Shift, sobre los módulos
	std::function<void()> alMover;		// la fila se está deslizando

	// Los módulos se arrastran de su nombre o de los puntos al lado del número
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;

	struct Asa final : juce::Component, juce::SettableTooltipClient
	{
		void paint(juce::Graphics&) override;
		void mouseEnter(const juce::MouseEvent&) override { repaint(); }
		void mouseExit(const juce::MouseEvent&) override { repaint(); }
	};

	// Las seis placas, con sus tornillos y flechas. Se pintan una vez, a una imagen, y se corren enteras.
	struct Placas final : juce::Component
	{
		void paint(juce::Graphics&) override;
	};
	// El deslizador: un punto por efecto. Se arrastra, o con un clic en un punto de afuera va hasta ese efecto.
	struct Riel final : juce::Component, juce::SettableTooltipClient
	{
		explicit Riel(Efectos& e) : m_e(e) {}
		void paint(juce::Graphics&) override;
		void mouseDown(const juce::MouseEvent&) override;
		void mouseDrag(const juce::MouseEvent&) override;
		void mouseUp(const juce::MouseEvent&) override;
		void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
		juce::Rectangle<float> pastilla() const { return juce::Rectangle<float>(264, 26).withCentre(getLocalBounds().toFloat().getCentre()); }
		Efectos& m_e;
		float m_x0 = 0, m_v0 = 0;
		bool m_agarrado = false;
		juce::uint32 m_giro = 0;
	};

	struct Modulo final : juce::Component, private juce::Timer
	{
		Modulo(Procesador&, int lugar);
		void paint(juce::Graphics&) override;
		void refrescar();
		void abrir(bool);				// la lista de efectos
		int tipo() const { return m_e.tipo->getIndex(); }
		std::function<void()> alAbrir, alCambiar;
		std::function<bool()> llevando;	// soltar el nombre después de arrastrarlo no abre la lista
		Asa asa;

		panel::Boton on, antes, despues, sync, vacio, tipoAntes, tipoBoton, tipoDespues;	// tipo*: el Type de Drive y Filter
		panel::Visor nombre;
		panel::Dibujo grafico;
		std::array<std::unique_ptr<panel::Perilla>, 6> perillas;	// las dos primeras son las grandes
		std::array<std::unique_ptr<panel::Perilla>, fx::Perillas> compresor;	// las del Compressor: algunas van al costado de su pantalla
		Dinamica dinamica;
		Compas compas;
		std::array<std::unique_ptr<panel::Boton>, 3> lados;
		panel::Grilla lista;
		juce::Viewport vistaLista;		// los renglones no se achican: si no entran, se desliza

	private:
		void llenar(std::vector<panel::Grilla::Item>);
		void elegir(int tipo);
		void elegirOpcion(int);			// del Type
		int opciones() const { return tipo() == fx::Compressor ? int(fx::comp::Modos) : fx::ficha(tipo()).p[2].opciones; }
		int opcion() const { return tipo() == fx::Compressor ? m_e.modo->getIndex() : fx::opcion(m_e.p[2]->get(), opciones()); }
		juce::String nombreOpcion(int i) const { return tipo() == fx::Compressor ? juce::String(fx::comp::Nombre[i]) : juce::String(fx::ficha(tipo()).p[2].texto(fx::valorOpcion(i, opciones()))); }
		void refrescarCompresor(bool aLaVista, float alfa);
		void cambiar(juce::RangedAudioParameter&, float valor);	// un paso para deshacer
		void dibujar(juce::Graphics&, juce::Rectangle<float>) const;
		void timerCallback() override { tipo() == fx::Compressor ? dinamica.tic() : grafico.repaint(); }	// el Phaser se mueve solo
		Procesador& m_p;
		const int m_lugar;
		Procesador::ParametrosFx& m_e;
		juce::Colour m_color;
		bool m_abierta = false, m_formas = false;	// la lista de efectos, o la de tipos
		int m_visto = -1;
		std::vector<int> m_tipos;		// los de la lista
		std::vector<std::unique_ptr<juce::ParameterAttachment>> m_atas;
	};
	std::array<std::unique_ptr<Modulo>, fx::Lugares> modulos;
	Placas placas;
	juce::Component vista;			// la parte de la fila que se ve
	Riel riel{*this};
	panel::Boton todos;				// calla los seis sin tocar el On de cada uno

private:
	struct Llevado final : juce::Component	// el que se lleva, encima de todo
	{
		void paint(juce::Graphics&) override;
		juce::Image foto;
		juce::Rectangle<float> r, hueco;
	};
	void timerCallback() override;	// la fila llega de a poco
	juce::Rectangle<float> casa(int) const;	// el lugar de cada uno, con la fila corrida
	void llevar(juce::Point<float>);
	void acomodar();	// cada módulo en su lugar, o donde quedaría si se suelta ahora
	void soltar(bool mueve);
	Procesador& m_p;
	Llevado m_llevado;
	juce::Point<float> m_desde, m_punto;
	juce::Rectangle<float> m_salio;	// dónde estaba al levantarlo
	int m_toca = -1, m_lleva = -1, m_a = -1, m_fin = 0, m_borde = 0;
	float m_x = 0;					// cuántos módulos quedaron a la izquierda
	juce::uint32 m_cuando = 0;
	std::unique_ptr<juce::ParameterAttachment> m_ata;
};
