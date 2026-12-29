// La pestaña Matrix: todas las modulaciones, una por renglón.
#pragma once

#include "asignar.h"

namespace panel
{
// Los renglones. Van adentro de una vista que se desplaza.
class Renglones final : public juce::Component, public juce::TooltipClient
{
public:
	enum Parte { Nada, DeFuente, Cantidad, Bipolar, DeDestino, Muda, Quita, Nueva };
	struct Celda { int fila = -1; Parte parte = Nada; bool operator==(const Celda&) const = default; };
	static constexpr int Alto = 44;
	explicit Renglones(Procesador&);
	void refrescar();
	void abierta(Celda c) { if(!(c == m_abierta)) { m_abierta = c; repaint(); } }	// la que tiene su lista a la vista
	Rect lugar(Celda) const;
	Celda en(Punto) const;
	int alto() const { return int(m_mod.filas.size()) * Alto + 52; }
	std::function<void(Celda)> alAbrir;		// un clic en la fuente o en el destino; sin parte: cerrarla
	std::function<void()> alCrear, alCambiar;

	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent&) override;
	void mouseExit(const juce::MouseEvent&) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseDoubleClick(const juce::MouseEvent&) override;
	juce::String getTooltip() override;

private:
	void cambiar(const std::function<void(Modulacion&)>&);
	void repintar(int fila) { if(fila >= 0) repaint(0, fila * Alto, getWidth(), Alto + 10); }
	Procesador& m_p;
	Modulacion m_mod;
	std::vector<juce::String> m_destinos;	// el nombre de cada uno
	Celda m_abierta, m_sobre, m_agarrada, m_estaba;
	float m_inicio = 0;	// la cantidad sin redondear, mientras se arrastra
	Tirador m_tira;
};

// La lista que se abre para elegir una fuente o un destino. Lo que no se puede sale apagado.
class Opciones final : public juce::Component
{
public:
	explicit Opciones(Procesador&);
	void abrir(int fila, bool destino);
	void refrescar();
	int fila() const { return m_fila; }
	bool deDestino() const { return m_destino; }
	struct Una { Rect r; juce::String texto, id; int fuente = -1, grupo = -1; bool elegida = false, puede = true; };
	const std::vector<Una>& todas() const { return m_l; }
	std::function<void(int fuente)> alElegirFuente;
	std::function<void(const juce::String& id)> alElegirDestino;

	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent&) override;
	void mouseExit(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;

private:
	int cual(Punto) const;
	Rect cara() const { return getLocalBounds().toFloat().reduced(Sombra); }
	static constexpr int Sombra = 10;
	Procesador& m_p;
	std::vector<Una> m_l;
	std::vector<std::pair<Rect, juce::String>> m_titulos;
	int m_fila = -1, m_grupo = 0, m_sobre = -1;
	bool m_destino = false;
	friend class Matriz;
};

class Matriz final : public juce::Component
{
public:
	Matriz(Procesador&, Capa&);
	void refrescar();
	void tic();				// Escape cierra la lista
	void abrir(int fila, bool destino);
	void cerrar();
	void tocado(const juce::Component*);	// un clic en cualquier parte: si fue afuera, cierra la lista
	void crear(int fuente);	// un renglón nuevo; -1, sin fuente
	void resized() override;
	void paint(Graphics&) override;

	Boton mudas{Boton::Comun, "Mute all"}, limpiar{Boton::Comun, "Clear all"};
	juce::Viewport vista;
	Renglones filas;
	Opciones lista;

private:
	Rect vidrio() const { const auto r = getLocalBounds().toFloat().reduced(Aire); return {r.getX() + 18, r.getY() + 60, r.getWidth() - 36, r.getHeight() - 78}; }
	Procesador& m_p;
	Capa& m_capa;
};
}
