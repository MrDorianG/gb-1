// Los controles del panel, dibujados con piezas.h. Las medidas son unidades del panel de 1240 x 790.
// Cada control es más grande que lo que se ve, para que entren la sombra y el halo.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <functional>
#include <memory>
#include <optional>

#include "piezas.h"

namespace panel
{
using juce::Colour;
using juce::Graphics;
using piezas::Punto;
using piezas::Rect;

const Colour ColorA(0xff4dbfb0), ColorB(0xfff08463), Claro(0xfff2ede4), Suave(0xffcfc6ba), Oscuro(0xff171310), Crema(0xffe2dac8), Placa(0xff352e29);
inline Colour colorDe(int lado) { return lado ? ColorB : ColorA; }
inline Colour tintaDe(int lado) { return Colour(lado ? 0xff30110a : 0xff0c2522); }	// sobre la pantalla de ese lado
piezas::Estilo estilo(Colour acento);

enum Letra { Texto, Italica, Media, Gruesa };	// Barlow, Barlow itálica, Condensed 600 y Condensed 700
struct Letras	// la ventana tiene uno mientras vive
{
	Letras();
	juce::Typeface::Ptr t[4];
};
juce::Font letra(Letra, float alto);	// alto en píxeles, como en la maqueta
void escribir(Graphics&, const juce::String&, Rect, Letra, float alto, Colour, juce::Justification = juce::Justification::centred);

void caja(juce::TextEditor&, float alto, Colour fondo, Colour texto);	// los colores y la letra del panel (biblioteca.cpp)

void puntoAviso(Graphics&, Punto, Colour = Colour(0xfff5c451));	// el ámbar de «acá hay algo modulado»

constexpr int Aire = 7;	// lo que cada control ocupa de más

// ---- Botón -----------------------------------------------------------------

class Boton final : public juce::Button
{
public:
	enum Tipo { Comun, ConLuz, Izquierda, Derecha, Atras, Adelante, LetraLado, Lleno };	// Lleno: elegido, toma el color
	Boton(Tipo, const juce::String& texto, Colour luz = Claro);
	void poner(Rect);	// lo que se ve
	Rect cara() const { return getLocalBounds().toFloat().reduced(Aire); }
	bool hitTest(int x, int y) override { return cara().contains(float(x), float(y)); }
	void paintButton(Graphics&, bool encima, bool abajo) override;
	void color(Colour);	// de la luz
	void avisar(bool);	// un punto ámbar: adentro hay algo modulado
	bool avisa() const { return m_avisa; }
	float alto = 15;
	juce::Path icono;	// Lleno: en vez del texto, centrado en 0
	bool deLado = false;	// Lleno: elegido, con la letra más gruesa

private:
	const Tipo m_tipo;
	Colour m_color;
	bool m_avisa = false;
};

// ---- Perillas y sliders ----------------------------------------------------

// Tirar para arriba y para abajo. El puntero se esconde y al soltar vuelve adonde estaba. Con Control, diez veces más lento.
class Tirador
{
public:
	void empezar(const juce::MouseEvent&);
	float subio(const juce::MouseEvent&);	// píxeles para arriba desde la última vez, ya con Control: apretarlo en el camino no hace saltar nada
	void soltar(const juce::MouseEvent&);
	static bool lento(const juce::MouseEvent& e) { return e.mods.isCtrlDown(); }

private:
	float m_y = 0;
	Punto m_donde;	// en la pantalla
};

class Mando;
struct ConMenu	// la ventana: abre el menú del clic derecho
{
	virtual ~ConMenu() = default;
	virtual void menuDe(Mando&, const juce::MouseEvent&) = 0;
	virtual void menuDe(std::vector<std::pair<juce::String, Mando*>>, const juce::MouseEvent&) = 0;	// de un punto que mueve varios valores: cómo se llama cada uno
};

void pantallita(Graphics&, Rect);	// una pantalla chica, vacía

// Lo que se arrastra para arriba y para abajo. Mueve un parámetro, y puede pasar de uno a otro.
class Mando : public juce::Component
{
public:
	using Formato = std::function<juce::String(int)>;	// sin formato, el texto del parámetro
	Mando(const juce::String& rotulo, Colour, float recorrido, Formato);
	void ligar(juce::RangedAudioParameter&);
	void refrescar();	// si el valor pudo cambiar sin aviso, como al elegir otro preset
	void color(Colour);
	void rotulo(const juce::String& s) { if(s != m_rotulo) { m_rotulo = s; repaint(); } }
	juce::RangedAudioParameter& parametro() const { return *m_p; }
	juce::String texto() const;
	std::optional<float> leer(const juce::String&) const;	// el valor cuyo texto es el más parecido a lo escrito: "500", "1.2 kHz", "L 30", "-inf"
	void fijar(float);				// de una vez, sin redondear
	virtual bool seEscribe() const { return true; }
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseDoubleClick(const juce::MouseEvent&) override;
	void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
	void mouseEnter(const juce::MouseEvent&) override { repaint(); }
	void mouseExit(const juce::MouseEvent&) override { repaint(); }
	std::function<void()> alEmpezar, alMover;
	std::function<void(const juce::String&)> alTerminar;	// con un nombre si fue la rueda
	std::function<float(float valor, int pasos)> aPasos;	// si no va de a uno: el valor redondeado, más esos pasos. Con Shift, cada píxel es un paso
	std::function<float(float)> limite;	// hasta dónde llega un valor escrito, si depende de otro
	std::function<float()> original;	// adónde vuelve el doble clic; si no, al valor inicial

	float proporcion() const;	// de 0 a 1
	virtual float diametro() const { return 0; }	// 0 si no es redondo
	// Para la modulación: a quién mueve, desde dónde, y el visor si no es perilla ni deslizador
	virtual juce::String destino() const { return m_p->paramID; }
	virtual float lugar() const { return proporcion(); }
	virtual float hasta() const { return m_p->getNormalisableRange().end; }	// si no se usa el final del recorrido
	virtual juce::Rectangle<float> visor() const { return {}; }

protected:
	juce::String m_rotulo;
	Colour m_color;
	juce::RangedAudioParameter* m_p = nullptr;
	float m_valor = 0;

private:
	void mandar(float, bool fino = false);
	const float m_recorrido;	// píxeles de punta a punta
	const Formato m_formato;
	float m_va = 0, m_rueda = 0, m_pasos = 0;	// m_va: el valor sin redondear, mientras se arrastra
	Tirador m_tira;
	std::unique_ptr<juce::ParameterAttachment> m_ata;
};

class Perilla final : public Mando
{
public:
	Perilla(const juce::String& rotulo, Colour, float diametro, float letra, Formato = {});	// sin rótulo, sólo el valor
	void poner(Punto arribaAlMedio);
	void paint(Graphics&) override;
	float diametro() const override { return m_diametro; }
	bool sola = false;	// sin textos; antes de poner
	float ancho = 60;	// con los textos; antes de poner
	bool medio = false;	// el cero en el medio, aunque el parámetro empiece en 0
	float cero = .5f;	// con medio, dónde está el cero, de 0 a 1

private:
	const float m_diametro, m_letra;
};

class Deslizador final : public Mando
{
public:
	Deslizador(const juce::String& rotulo, Colour);
	void poner(Punto arribaAlMedio) ;	// 26 x 143
	void paint(Graphics&) override;
};

// ---- Vúmetros --------------------------------------------------------------

// L y R, de 15 barritas de 3 dB, de -42 a +3. Suben al instante y bajan de a poco. En rojo, lo que pasa de 0 dB.
class Vumetro final : public juce::Component
{
public:
	static constexpr int Barras = 15;
	Vumetro();
	void mostrar(float izq, float der);	// el pico de cada lado; llamarla seguido
	int prendidas(int canal) const { return m_barras[canal]; }
	void paint(Graphics&) override;

private:
	float m_db[2] = {-100, -100};
	int m_barras[2] = {};
	juce::uint32 m_antes = 0;
};

// ---- Pantalla --------------------------------------------------------------

// Cómo se conectan los operadores. De msfa: de qué bus lee y en cuál escribe cada uno.
struct Grafo
{
	explicit Grafo(const std::array<uint8_t, 6>&);
	std::vector<int> moduladores[7];	// de cada operador, del 1 al 6
	std::vector<int> salidas;			// los que se escuchan
	int vuelveDe = 0, vuelveA = 0;
	juce::Point<int> lugar[7];			// columna y fila; la 0 es la de abajo
	int columnas = 0, filas = 0;
};
struct Trazo { Colour linea, caja, salida, texto, textoSalida; float maximo = 27; int elegido = 0, prendidos = 63; };
void algoritmo(Graphics&, Rect, const Grafo&, const Trazo&);
int operadorEn(Punto, Rect, const Grafo&, float maximo);	// 0 si no hay ninguno

class Visor final : public juce::Button
{
public:
	Visor(const juce::String& titulo, Colour luz, Colour tinta, bool deLado);
	void poner(Rect);
	Rect vidrio() const { return getLocalBounds().toFloat().reduced(Aire + 5); }
	void paintButton(Graphics&, bool, bool) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseMove(const juce::MouseEvent& e) override { sobreInicial(enInicial(e.position)); Button::mouseMove(e); }
	void mouseExit(const juce::MouseEvent& e) override { sobreInicial(false); Button::mouseExit(e); }
	juce::String getTooltip() override { return m_sobreInicial ? "Turn " + inicial + " on or off" : Button::getTooltip(); }
	std::function<void()> alMenu;	// clic derecho
	void mostrar(const juce::String& nombre, const juce::String& origen, const juce::String& pie, bool prendido);
	void colores(Colour luz, Colour tinta);
	bool centrado = false;	// sólo el nombre, más grande
	juce::String inicial;	// A o B, grande, antes del nombre
	static constexpr float AnchoInicial = 46;
	std::function<void()> alInicial;	// un clic en la letra, que entonces no cuenta como clic en la pantalla
	void prenderInicial(bool b) { if(b != m_inicialOn) { m_inicialOn = b; repaint(); } }	// la pantalla también se apaga sin volumen; la letra, no
	bool inicialPrendida() const { return m_inicialOn; }
	void prender(bool b) { if(b != m_prendido) { m_prendido = b; repaint(); } }
	bool prendido() const { return m_prendido; }
	const juce::String& pie() const { return m_pie; }

private:
	Colour m_luz, m_tinta;
	const bool m_deLado;
	juce::String m_nombre, m_origen, m_pie;
	bool m_prendido = true, m_inicialOn = true, m_sobreInicial = false, m_apretada = false;
	bool enInicial(Punto p) const { return alInicial && inicial.isNotEmpty() && vidrio().withWidth(AnchoInicial).contains(p); }
	void sobreInicial(bool b) { if(b != m_sobreInicial) { m_sobreInicial = b; repaint(); } }
};

// Un dibujo que se rehace sólo si cambió su clave
class Dibujo final : public juce::Component, public juce::SettableTooltipClient
{
public:
	explicit Dibujo(const juce::String& titulo) { setTitle(titulo); }
	void mostrar(std::vector<int> clave) { if(clave != m_clave) { m_clave = std::move(clave); repaint(); } }
	void paint(Graphics& g) override { if(pintar) pintar(g, getLocalBounds().toFloat()); }
	void mouseDown(const juce::MouseEvent& e) override { if(alTocar && e.mods.isLeftButtonDown()) alTocar(e.position); }
	void mouseMove(const juce::MouseEvent& e) override
	{
		if(sobreAlgo)
			setMouseCursor(sobreAlgo(e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
	}
	std::function<bool(Punto)> sobreAlgo;	// si ahí hay algo para tocar
	std::function<void(Graphics&, Rect)> pintar;
	std::function<void(Punto)> alTocar;

private:
	std::vector<int> m_clave;
};

// La forma es orientativa: cada tramo mide más cuanto más lento es. Con puntos, se arrastra.
class Envolvente final : public juce::Component
{
public:
	struct Datos { std::array<int, 4> r{}, l{}; bool operator==(const Datos&) const = default; };
	Envolvente(const juce::String& titulo, bool conPuntos, bool tono);
	void mostrar(const Datos&, Colour);
	void paint(Graphics&) override;
	void mouseMove(const juce::MouseEvent&) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	Punto asa(int tramo) const { return puntos()[size_t(tramo == 3 ? 5 : tramo + 1)]; }	// 0 a 3
	std::function<void(int tramo)> alEmpezar, alTerminar;
	std::function<void(int tramo, int r, int l)> alMover;

private:
	std::array<Punto, 6> puntos() const;
	float porPaso() const;	// píxeles por cada punto de velocidad
	int cual(Punto) const;
	const bool m_conPuntos, m_tono;
	Datos m_d;
	Colour m_color;
	int m_agarrada = -1, m_r = 0, m_l = 0;
};

// ---- Campo estéreo ---------------------------------------------------------

class Campo final : public juce::Component
{
public:
	struct Lado { bool on = true; float pan = 0, vol = 0; bool operator==(const Lado&) const = default; };
	void mostrar(int lado, Lado);
	void resized() override;
	void vivo(int lado, float v);	// dónde está el paneo con la modulación, de 0 a 1; -1 si nada lo mueve
	void paint(Graphics&) override;
	bool hitTest(int x, int y) override { return cual({float(x), float(y)}) >= 0; }
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseDoubleClick(const juce::MouseEvent&) override;
	void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
	Punto bola(int lado) const;	// donde suena
	Punto perilla(int lado) const;	// donde está la perilla: si algo lo mueve, queda un aro
	float radio(int lado) const;	// crece con el volumen
	std::function<void(int lado)> alEmpezar, alTerminar;
	std::function<void(int lado, float pan)> alMover;
	std::function<void(int lado, float volumen)> alRodar;	// la rueda sobre una bolita

private:
	int cual(Punto) const;
	float ancho() const { return float(getWidth()) / 2 - 29; }
	Rect ocupa(int lado) const;	// la bolita con su halo y su línea
	juce::Path m_guia;		// punteada; se arma una vez
	Lado m_l[2];
	float m_vivo[2] = {-1, -1};
	int m_agarrada = -1;
	float m_inicio = 0, m_rueda = 0;
};

// ---- Ruedas ----------------------------------------------------------------

// Hasta dónde llega Pitch, en semitonos: un número que se arrastra
class Rango final : public Mando, public juce::SettableTooltipClient
{
public:
	Rango() : Mando("Bend", Claro, 150, [](int v) { return juce::String(juce::CharPointer_UTF8("\xc2\xb1")) + juce::String(v); }) {}
	void paint(Graphics&) override;	// 80 x 22
};

// Pitch bend, que al soltarla vuelve al medio, y Mod wheel, que se queda. No son parámetros: son para tocar.
class Rueda final : public juce::Component, public juce::SettableTooltipClient
{
public:
	Rueda(const juce::String& rotulo, bool vuelve);
	~Rueda() override { soltar(); }
	void mostrar(float);	// de -1 a 1 la que vuelve, de 0 a 1 la otra
	float valor() const { return m_v; }
	void paint(Graphics&) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override { soltar(); }
	void mouseDoubleClick(const juce::MouseEvent&) override;
	void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
	void mouseEnter(const juce::MouseEvent&) override { repaint(); }
	void mouseExit(const juce::MouseEvent&) override { repaint(); }
	void visibilityChanged() override { if(!isVisible()) soltar(); }
	std::function<void(float)> alMover;

private:
	float minimo() const { return m_vuelve ? -1.f : 0.f; }
	void mandar(float);
	void soltar();
	const juce::String m_rotulo;
	const bool m_vuelve;
	bool m_agarrada = false;
	float m_v = 0, m_inicio = 0, m_junto = 0;
};

// ---- Teclado ---------------------------------------------------------------

class Teclado final : public juce::Component
{
public:
	static constexpr int Primera = 28, Ultima = 100;	// 73 teclas
	static constexpr int Ancho = 1056;
	Teclado();
	~Teclado() override { soltar(); }
	void mostrar(bool split, int corte, bool aPrendido, bool bPrendido);
	void sonando(const std::function<bool(int)>&);	// repinta sólo las teclas que cambiaron
	void paint(Graphics&) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseMove(const juce::MouseEvent&) override;
	Rect tecla(int nota) const;
	float borde(int nota) const;	// dónde empieza esa nota
	std::function<void(int nota, bool)> alTocar;
	std::function<void()> alEmpezar, alTerminar;
	std::function<void(int)> alCortar;

private:
	bool enCorte(Punto) const;
	int notaEn(Punto) const;
	void tocar(int nota);	// -1 suelta
	void soltar() { tocar(-1); }
	float m_centro[128] = {};
	bool m_split = false, m_prendido[2] = {true, true}, m_mueve = false;
	int m_corte = 60, m_tocada = -1;
	std::array<bool, 128> m_suena{};
};

juce::String nombreNota(int nota);	// la 60 es C5, como en FL
}
