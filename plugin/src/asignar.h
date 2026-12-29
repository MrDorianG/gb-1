// Arrastrar una fuente de modulación hasta una perilla, y lo que se ve en la perilla después: el arco, el punto que se mueve y el botón ámbar.
#pragma once

#include "controles.h"
#include "procesador.h"

namespace panel
{
const Colour Ambar(0xfff5c451);

// Un botón que además se arrastra. Los puntitos dicen que se puede agarrar; en ámbar, que ya mueve algo.
class Fuente final : public juce::Component, public juce::SettableTooltipClient
{
public:
	Fuente(int cual, const juce::String& texto, bool apilada = false);	// apilada: los puntitos arriba del texto
	void poner(Rect);
	Rect cara() const { return getLocalBounds().toFloat().reduced(Aire); }
	bool hitTest(int x, int y) override { return cara().contains(float(x), float(y)); }
	void mostrar(bool elegida, bool usada);
	bool usada() const { return m_usada; }
	bool elegida() const { return m_elegida; }
	void paint(Graphics&) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseEnter(const juce::MouseEvent&) override { repaint(); }
	void mouseExit(const juce::MouseEvent&) override { repaint(); }
	const int cual;	// mod::Fuente
	std::function<void()> alTocar;	// un clic, sin arrastrar
	std::function<void(const juce::MouseEvent&)> alEmpezar, alMover;
	std::function<void()> alSoltar;

private:
	const juce::String m_texto;
	const bool m_apilada;
	bool m_elegida = false, m_usada = false, m_apretada = false, m_arrastra = false;
};

// Va encima de todo el panel. Sólo atiende el mouse en los botones ámbar; lo demás pasa de largo.
class Capa final : public juce::Component, public juce::TooltipClient
{
public:
	explicit Capa(Procesador&);
	void refrescar();	// cambiaron las conexiones
	void tic();			// 30 veces por segundo: repinta sólo lo que se movió
	void conectar(Fuente&);	// que arrastrar desde ahí asigne

	void empezar(int fuente, Punto);
	void mover(Punto);
	void soltar(bool asigna);
	int arrastrando() const { return m_fuente; }	// -1, nada
	void enfocar(int fuente);	// la que se ve más fuerte y mueve el botón ámbar
	int foco() const { return m_foco; }
	bool mueve(const std::function<bool(const juce::String&)>& cuales) const;	// si alguna conexión llega a uno de esos parámetros
	float vivo(const juce::String& destino) const;	// dónde está ahora, de 0 a 1; -1 si nada lo mueve
	bool usada(int fuente) const;
	Punto asa(const Mando&) const;	// dónde está su botón ámbar; {-1, -1} si no tiene

	struct Posada { juce::Component* c; std::function<void()> f; std::function<bool(Punto)> aca = {}; };	// aca: sólo una parte, en las coordenadas de c
	std::vector<Posada> posadas;	// quedarse un momento encima mientras se arrastra: abre esa pestaña o elige ese operador
	std::function<void()> alEmpezar;
	juce::Component* blanco = nullptr;		// además de las perillas, se puede soltar acá
	std::function<void(int fuente)> alBlanco;

	juce::Component* panel = nullptr;		// donde van los arcos y los botones ámbar, que quedan ya dibujados: encima sólo se mueven los puntos
	void pintarFijo(Graphics&) const;
	void paint(Graphics&) override;
	void visibilityChanged() override { if(panel) panel->repaint(); }
	bool hitTest(int x, int y) override { return cual({float(x), float(y)}) >= 0; }
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseDoubleClick(const juce::MouseEvent&) override;
	juce::String getTooltip() override;

private:
	struct Aro
	{
		juce::Component::SafePointer<Mando> m;
		Rect r;					// el control, en el panel
		std::vector<int> filas;	// la que manda, al final
		float q = 0, vivo = -1;
		bool igual(const Aro& o) const { return m == o.m && r == o.r && filas == o.filas && q == o.q; }
	};
	void recorrer(const std::function<void(Mando&, Rect)>&) const;	// los que se ven
	std::vector<Aro> buscar() const;
	static Punto lugar(const Aro&, float v);	// del punto que se mueve
	static Punto asa(const Aro&);
	static Rect vidrio(const Aro&);
	static float radio(const Aro&);				// del botón ámbar
	static Rect zona(const Aro&);
	int cual(Punto) const;
	Rect cartel() const;
	Rect zonaBlanco() const;		// vacía si no está a la vista
	juce::String texto(int fila) const;
	void repintar(Rect r) { repaint(r.expanded(2).getSmallestIntegerContainer()); }
	void repintarFijo(const Aro& a) { repintar(zona(a)); if(panel) panel->repaint(zona(a).expanded(2).getSmallestIntegerContainer()); }
	void boton(Graphics&, const Aro&) const;

	Procesador& m_p;
	Modulacion m_mod;
	std::vector<Aro> m_aros;
	int m_foco = mod::Lfo1, m_fuente = -1, m_cable = -1;
	float m_inicio = 0;	// la cantidad sin redondear, mientras se arrastra
	Tirador m_tira;
	juce::String m_texto;
	Punto m_punto;
	Mando* m_sobre = nullptr;
	Rect m_rSobre;
	bool m_enBlanco = false;
	int m_posado = -1;			// de posadas
	juce::uint32 m_desde = 0;
};
}
