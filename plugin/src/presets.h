// La pantalla de las performances: los filtros, la lista, el menú del clic derecho y la ficha para guardar.
#pragma once

#include "controles.h"
#include "procesador.h"

namespace panel
{
// Los renglones, sobre el vidrio oscuro
class ListaPresets final : public juce::Component
{
public:
	struct Item { int cual; juce::String nombre, etiqueta, autor, fecha; bool favorita, elegido; };
	void mostrar(std::vector<Item>, juce::String vacia, int ancho, int alto);
	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent& e) override { encima(cual(e.position)); }
	void mouseExit(const juce::MouseEvent&) override { encima(-1); }
	void mouseDown(const juce::MouseEvent&) override;
	Rect lugar(int i) const { return {0, float(i) * Alto, float(getWidth()), Alto}; }
	Rect numero(int i) const { return lugar(i).withWidth(Numero).withTrimmedLeft(4); }	// la fila, contada en lo que se ve: el último es cuántas hay
	Rect estrella(int i) const { return lugar(i).withTrimmedLeft(Numero).withWidth(46); }
	const std::vector<Item>& items() const { return m_items; }
	std::function<void(int)> alElegir, alFavorita;		// qué performance
	std::function<void(int, juce::Point<int>)> alMenu;	// y dónde, en la pantalla de la PC
	std::function<void()> alDoble;	// el segundo clic en la misma

private:
	static constexpr float Alto = 46, Numero = 34;
	int cual(Punto) const;
	void encima(int);
	std::vector<Item> m_items;
	juce::String m_vacia;
	int m_encima = -1, m_tocada = -1;
};

// El menú. Tapa todo: un clic afuera lo cierra.
class Menu final : public juce::Component
{
public:
	struct Item { int id; juce::String texto; bool raya = false, apagado = false, marcado = false; };	// raya: separado de lo de arriba
	Menu() { setMouseClickGrabsKeyboardFocus(false); }
	void abrir(Punto, std::vector<Item>, juce::String titulo = {}, juce::String detalle = {});
	void cerrar() { setVisible(false); }
	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent& e) override { encima(cual(e.position)); }
	void mouseExit(const juce::MouseEvent&) override { encima(-1); }
	void mouseDown(const juce::MouseEvent&) override;
	Rect lugar(int) const;
	Rect cara() const { return m_cara; }
	const std::vector<Item>& items() const { return m_items; }
	std::function<void(int id)> alElegir;
	std::function<void(const juce::MouseEvent&)> alAfuera;	// clic derecho en otro renglón

private:
	int cual(Punto) const;
	void encima(int);
	Rect m_cara;
	std::vector<Item> m_items;
	juce::String m_titulo, m_detalle;
	int m_encima = -1;
};

class Presets final : public juce::Component
{
public:
	enum Que { Todas, Favoritas, Mias, Fabrica };
	enum Accion { Renombrar, Duplicar, Favorita, Mostrar, Borrar, BorrarSi, Dejar };
	Presets();
	void abrir();
	void abrirParaGuardar(const juce::String& nombre, const juce::String& etiqueta, const juce::String& autor);
	void datos(const std::vector<Procesador::Performance>&, const juce::String& suena);
	void orden(bool nuevas);	// lo que dice el botón; el orden ya viene en los datos
	bool guardando() const { return m_ficha; }	// la ficha: una nueva, o los datos de una que ya está
	std::vector<int> visibles() const;	// lo que deja pasar el filtro, sin la búsqueda: por acá van las flechas de arriba
	juce::String filtro() const;		// para la pantalla de arriba
	void falla(const juce::String&);	// un aviso, hasta lo próximo que se toque
	void paint(Graphics&) override;
	void resized() override;

	std::function<void(int)> alElegir, alFavorita, alDuplicar, alMostrar, alBorrar;
	std::function<void(const juce::String& nombre, const juce::String& etiqueta, const juce::String& autor)> alGuardar;
	std::function<void(int, const juce::String& nombre, const juce::String& etiqueta, const juce::String& autor)> alEditar;
	std::function<void()> alCerrar, alSoltarTeclado, alFiltrar, alNueva, alOrdenar, alListo;	// alListo: doble clic, ésa y salir

	Boton volver{Boton::Comun, "Back"}, nueva{Boton::Comun, "+ New"}, ordena{Boton::Comun, "Newest"}, listo{Boton::Comun, "Done"}, guarda{Boton::Comun, "Save"}, cancela{Boton::Comun, "Cancel"};
	std::vector<std::unique_ptr<Boton>> que, filtros, etiquetas;	// los de la izquierda, y los de la ficha
	juce::TextEditor busca, nombre, autor;
	ListaPresets lista;
	juce::Viewport vista;
	Menu menu;

private:
	void armar();
	void ficha(bool);
	void revisar();		// el botón de la ficha y su aviso
	void salir();
	void menuDe(int, Punto);
	void elegido(int accion);
	Rect m_vidrio, m_aviso;
	std::vector<Procesador::Performance> m_todas;
	juce::String m_suena, m_vista, m_etiqueta, m_texto, m_filtro, m_falla;
	int m_que = Todas, m_edita = -1, m_menu = -1;	// m_edita: cuál, si no es una nueva
	bool m_ficha = false;
	Punto m_donde;
};
}
