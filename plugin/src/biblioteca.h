// La biblioteca: los cartuchos de una carpeta y la pantalla para elegir presets. Las performances van en presets.h.
#pragma once

#include "controles.h"
#include "presets.h"
#include "voz.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

struct Cartucho
{
	juce::File archivo;
	Banco banco;
	bool fabrica = false;	// viene adentro del plugin: su archivo no existe
	bool simple = false;	// un banco y nada más: se le puede guardar una voz
	juce::String nombre() const { return archivo.getFileNameWithoutExtension(); }
};

// Lee los .syx de una carpeta en otro hilo y avisa al terminar. Primero van los que vienen con el plugin; si en la carpeta hay otro que se llama igual, se ve ése.
class Cartuchos final : public juce::ChangeBroadcaster, juce::Thread
{
public:
	static constexpr int Maximo = 500;
	static bool esDeFabrica(const juce::String& nombre);	// uno nuevo con ese nombre lo taparía
	using Lista = std::vector<Cartucho>;
	Cartuchos() : Thread("GB-1 cartuchos") {}
	~Cartuchos() override { stopThread(5000); }
	void leer(const juce::File& carpeta);
	std::shared_ptr<const Lista> lista() const;
	bool leyendo() const { return m_leyendo; }

private:
	void run() override;
	juce::File m_carpeta;
	std::atomic<bool> m_leyendo{false};
	mutable std::mutex m_mutex;
	std::shared_ptr<const Lista> m_lista = std::make_shared<Lista>();
};

namespace panel
{
// Una grilla de teclas. Dibuja sólo las que se ven.
class Grilla final : public juce::Component
{
public:
	struct Item { juce::String numero, texto; bool elegido = false; };
	void mostrar(std::vector<Item>, int columnas, int filasFijas, Colour luz, Colour tinta, juce::String vacia);	// con filasFijas se llena por columnas
	void medidas(float ancho, float alto, float hueco) { m_ancho = ancho; m_alto = alto; m_hueco = hueco; }
	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent& e) override { encima(cual(e.position)); }
	void mouseExit(const juce::MouseEvent&) override { encima(-1); }
	void mouseDown(const juce::MouseEvent&) override;
	Rect lugar(int) const;
	const std::vector<Item>& items() const { return m_items; }
	std::function<void(int)> alElegir;
	std::function<void(int, juce::Point<int>)> alMenu;	// clic derecho, y dónde, en la pantalla de la PC
	std::function<void()> alDoble;	// el segundo clic en la misma; si no está, es otro clic

private:
	int cual(Punto) const;
	void encima(int);
	int m_tocada = -1;
	std::vector<Item> m_items;
	juce::String m_vacia;
	int m_columnas = 1, m_filas = 0, m_encima = -1;
	float m_ancho = 100, m_alto = 45, m_hueco = 6;
	Colour m_luz, m_tinta;
};

class Biblioteca final : public juce::Component
{
public:
	enum Que { A, B, Performances };	// la última se ve en Presets, no acá
	Biblioteca();
	struct Mia { juce::String nombre; bool elegida; };	// de My voices
	void abrir(Que, const juce::String& cartucho, bool mias = false);	// qué mostrar primero
	int apagados = 0;	// los operadores de la voz que se guarda, de a bit: un cartucho no los recuerda, y se avisa
	void abrirParaGuardar(Que, const juce::String& voz, const juce::String& cartucho, bool yaEnMias);	// sólo tus cartuchos; yaEnMias: hay una con ese nombre
	void verCartucho(const juce::String&);	// el recién creado; sigue en el mismo modo
	void falla(const juce::String&);	// un aviso, hasta lo próximo que se toque
	bool guardando() const { return m_guardar; }
	void cambiarLado(Que);	// sigue en el mismo cartucho y con la misma búsqueda
	void datos(std::shared_ptr<const Cartuchos::Lista>, bool leyendo, std::vector<Mia>,
		const juce::String& cartucho, int preset);	// los dos últimos, lo que suena
	Que que() const { return m_que; }
	void paint(Graphics&) override;
	void resized() override;

	std::function<void(const Cartucho&, int preset)> alElegir;
	std::function<void(int)> alElegirMia;
	std::function<void()> alListo;	// doble clic: ese, y salir
	std::function<void()> alAbrirArchivo, alCerrar;
	std::function<void(Que)> alCambiarLado;
	std::function<void(const juce::String&)> alCrear;		// el nombre como se escribió; puede ser vacío
	std::function<void(const juce::File&, int lugar)> alGuardarEn;
	std::function<void(const juce::File&, const juce::String&)> alRenombrar;
	std::function<void(const juce::File&)> alBorrar;		// ya preguntó
	std::function<void()> alGuardarMia, alSoltarTeclado;
	std::function<juce::StringArray()> mios;	// las rutas de tus cartuchos

	Boton volver{Boton::Comun, "Back"}, listo{Boton::Comun, "Done"}, archivo{Boton::Comun, "Open .syx"}, mias{Boton::ConLuz, "My voices"}, ladoA{Boton::Lleno, "A", ColorA}, ladoB{Boton::Lleno, "B", ColorB};
	Boton nuevo{Boton::Comun, "+ New cartridge"}, crear{Boton::Comun, "Create"}, aMias{Boton::Comun, "Save to My voices"}, reemplazar{Boton::Comun, "Replace"}, cancelar{Boton::Comun, "Cancel"};
	juce::TextEditor busca, nuevoNombre;
	Grilla nombres, presets;
	juce::Viewport vistaNombres, vistaPresets;
	Menu menu;	// el de un cartucho

private:
	void armar();
	void nombrar(bool, const juce::File& cambia = {});	// cambia: a cuál le cambia el nombre; vacío, uno nuevo
	void menuDe(int, Punto);
	void elegido(int accion);
	void tocarLugar(int cartucho, int lugar);
	Rect m_vidrio, m_rotulo, m_nuevo, m_pregunta;
	Que m_que = A;
	std::shared_ptr<const Cartuchos::Lista> m_cartuchos = std::make_shared<Cartuchos::Lista>();
	std::vector<Mia> m_mias;
	std::vector<std::pair<int, int>> m_de;	// de dónde sale cada tecla: cartucho, o -1 si es de My voices, y preset
	std::vector<int> m_izq;	// qué cartucho es cada tecla de la izquierda
	juce::String m_abierto, m_cartucho, m_voz, m_falla;
	int m_preset = 0;
	bool m_leyendo = false, m_enMias = false, m_guardar = false, m_yaEnMias = false;
	struct Pisar { juce::File archivo; int lugar = -1; juce::String nombre; };	// lugar 32: My voices
	Pisar m_pisar;
	enum Accion { Renombrar, Mostrar, Borrar, BorrarSi, Dejar };
	juce::File m_menu, m_cambia;	// el del menú y el que cambia de nombre
};
}
