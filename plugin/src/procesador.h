// El GB-1 como plugin. Licencia: GPL v3.
//
//   hilo del DAW   processBlock: lee los parámetros, toma las voces pedidas y toca
//   otros hilos    abren cartuchos, eligen presets y guardan; nunca tocan el motor
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "controlvoz.h"
#include "modulador.h"
#include "motor.h"

class Procesador final : public juce::AudioProcessor, public juce::ChangeBroadcaster, juce::AsyncUpdater, juce::AudioProcessorParameter::Listener
{
public:
	Procesador();
	~Procesador() override;
	void arrancar();	// un plugin nuevo empieza con la performance de fábrica que va adentro

	void prepareToPlay(double frecuencia, int bloque) override;
	void releaseResources() override {}
	void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
	void reset() override { m_soltar = true; }
	bool isBusesLayoutSupported(const BusesLayout& b) const override { return b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }

	void getStateInformation(juce::MemoryBlock&) override;
	void setStateInformation(const void*, int) override;

	const juce::String getName() const override { return JucePlugin_Name; }
	bool acceptsMidi() const override { return true; }
	bool producesMidi() const override { return false; }
	double getTailLengthSeconds() const override { return 10 + m_cola.load(std::memory_order_relaxed); }
	int getNumPrograms() override { return 1; }
	int getCurrentProgram() override { return 0; }
	void setCurrentProgram(int) override {}
	const juce::String getProgramName(int) override { return {}; }
	void changeProgramName(int, const juce::String&) override {}
	bool hasEditor() const override { return true; }
	juce::AudioProcessorEditor* createEditor() override;

	// --- Para la ventana. Avisa con ChangeBroadcaster cuando cambia un preset. ---
	struct Info
	{
		juce::String cartucho;		// vacío si todavía no se abrió ninguno
		int elegido = 0;			// 0 a 31
		juce::String nombre;		// el de la voz que suena
		int algoritmo = 0;			// 0 a 31
		juce::String mia;			// el archivo de My voices; vacío si es de un cartucho
		Voz original;				// como estaba antes de editarla
		bool editada = false;
	};
	Info info(int lado) const;
	bool abrirCartucho(int lado, const juce::File&);	// falso si no es un banco de DX7
	void elegir(int lado, int preset);
	void poner(int lado, const juce::File&, const Banco&, int preset);	// de un cartucho ya leído

	// La voz que suena. Cada valor es un control, que también es un parámetro del DAW.
	Voz voz(int i) const { return m_voz[i].leer(); }	// 0 es A; 1, B
	ControlVoz& control(int i, int byte) { return *m_controles[i][size_t(byte)]; }	// 0 a 144, como en Voz
	ControlVoz& encendido(int i, int operador) { return *m_controles[i][size_t(PrimerEncendido + operador - 1)]; }	// 1 a 6
	void iniciar(int lado);		// como en una performance nueva: un seno, su mezcla, y sin lo que modulaba ese lado. El On, el otro lado y los efectos quedan
	void copiar(int desde);		// al otro lado; la mezcla no cambia
	// Un operador, 1 a 6: sus 21 valores. El On y las modulaciones del que lo recibe quedan como estaban. Sirve también de un lado al otro
	void copiarOperador(int lado, int operador);
	void pegarOperador(int lado, int operador, bool soloEnvolvente);
	int operadorCopiado() const { return m_operador ? m_operador->first : 0; }	// cuál era; 0, ninguno

	// My voices: las que se guardan desde Edit. Un .syx cada una.
	struct Mia { juce::File archivo; Voz voz; };
	static juce::File carpetaVoces();
	static juce::File archivoVoz(const juce::String& nombre);	// vacío si el nombre no sirve
	static std::vector<Mia> leerMias();
	bool guardarVoz(int lado, const juce::String& nombre);	// reemplaza la que se llame igual
	void poner(int lado, const Mia&);

	// Tus cartuchos: los creados en GB-1, los únicos que se renombran y se borran. Se anotan en los ajustes (clave «mios»).
	static juce::File carpetaCartuchos();	// la del último cartucho abierto; si no hay, Documentos/GB-1 Cartridges
	static juce::File nombreLibre(const juce::File& carpeta, const juce::String& pedido);	// vacío: My cartridge; repetido: _1, _2…
	static bool esMio(const juce::File&);
	static juce::StringArray cartuchosMios();	// las rutas
	juce::File crearCartucho(const juce::String& pedido);	// 32 voces iniciales; vacío si falló
	juce::File renombrarCartucho(const juce::File&, const juce::String& pedido);	// sólo los tuyos; vacío si no pudo o el nombre ya está
	static bool borrarCartucho(const juce::File&);	// sólo los tuyos, a la papelera con su copia
	bool guardarEnCartucho(int lado, const juce::File&, int lugar, const juce::String& nombre);	// en cualquiera que sea sólo un banco. Deja una copia .syx.bak y, si no es tuyo, el original en .syx.original. Los operadores apagados van con Level 0: el cartucho no los recuerda

	// Performances: las dos voces, la mezcla, los efectos y la modulación. Un archivo cada una.
	// La etiqueta y el autor van al final del archivo, después del guardado: las de antes no los tienen y abren igual.
	static constexpr const char* Etiquetas[] = {"Bass", "Lead", "Keys", "Pad", "Percussion", "Sequence", "Experiment", "SFX"};
	struct Performance
	{
		juce::File archivo;
		juce::String etiqueta, autor;
		bool fabrica = false, favorita = false;
		juce::Time creada;	// la del archivo: retocarla o renombrarla no la cambia
		juce::String nombre() const { return archivo.getFileNameWithoutExtension(); }
		bool operator==(const Performance&) const = default;
	};
	static std::vector<Performance> leerPerformances();	// las tuyas y las de fábrica, en el orden elegido
	static bool nuevasPrimero();	// si no, por nombre. En los ajustes de la PC
	static void ponerNuevasPrimero(bool);
	static juce::File carpetaFabrica();	// adentro de la otra; lo de ahí no se escribe. Las que vienen en el plugin figuran acá, sin archivo
	static juce::String ultimoAutor();
	static void ponerFavorita(const juce::String& nombre, bool);	// en los ajustes de la PC, no en el archivo
	static juce::File duplicarPerformance(const Performance&);	// vacío si falló
	static bool borrarPerformance(const Performance&);	// a la papelera
	bool editarPerformance(const Performance&, const juce::String& nombre, const juce::String& etiqueta, const juce::String& autor);
	static juce::File carpetaPerformances();
	static juce::File archivoPerformance(const juce::String& nombre);	// vacío si el nombre no sirve
	bool guardarPerformance(const juce::String& nombre, const juce::String& etiqueta = {}, const juce::String& autor = {});	// reemplaza la que se llame igual, si no es de fábrica
	bool abrirPerformance(const juce::File&);
	void nuevaPerformance();	// un seno en A, B apagado, sin efectos ni modulación, y sin nombre hasta guardarla
	juce::String performance() const;
	bool retocada(const juce::File&);	// si lo que hay ahora no es lo de ese archivo. Out no cuenta: abrirla no lo mueve

	// Deshacer. Todo lo que cambie entre empezar y terminar es un paso.
	// Con el mismo grupo, dos pasos seguidos se juntan: para la rueda del mouse.
	void empezarCambio();
	void terminarCambio(const juce::String& grupo = {});
	void deshacer() { mover(m_atras, m_adelante, false); }
	void rehacer() { mover(m_adelante, m_atras, true); }
	bool hayDeshacer() const { return !m_atras.empty(); }
	bool hayRehacer() const { return !m_adelante.empty(); }

	// El teclado de la ventana
	void tecla(int nota, bool apretada);
	bool suena(int nota) const { return m_teclas[size_t(nota >> 5)].load(std::memory_order_relaxed) >> (nota & 31) & 1; }

	// Las ruedas. Dónde están de verdad, vengan de la ventana, del DAW o de un teclado MIDI. No se guardan.
	void moverRueda(int valor) { m_pideRueda = juce::jlimit(0, 127, valor); }
	void moverBend(int valor) { m_pideBend = juce::jlimit(0, 16383, valor); }	// el medio es 8192
	int rueda() const { const int p = m_pideRueda; return p >= 0 ? p : m_rueda.load(); }
	int bend() const { const int p = m_pideBend; return p >= 0 ? p : m_bend.load(); }

	struct Parametros	// los de un lado
	{
		juce::AudioParameterBool* on;
		juce::AudioParameterFloat *vol, *pan, *cents, *transpose;
		juce::AudioParameterBool* mono;
		juce::AudioParameterInt* glide;	// 0 apagado, a 99
	};
	Parametros lado[2];
	juce::AudioParameterChoice* modo;
	juce::AudioParameterInt* corte;
	juce::AudioParameterInt* rangoBend;	// en semitonos, 1 a 24; para los dos lados
	juce::AudioParameterFloat* out;	// en dB, después de los efectos; el extremo de abajo es silencio. Abrir una performance no lo mueve.
	float pico(int canal) { return m_pico[canal].exchange(0, std::memory_order_relaxed); }	// el mayor desde la última lectura, para los vúmetros

	struct ParametrosFx	// los de un módulo de efectos
	{
		juce::AudioParameterChoice *tipo, *de, *div;
		juce::AudioParameterBool *on, *sync;
		std::array<juce::AudioParameterFloat*, fx::Perillas> p;	// de 0 a 100: qué mueven depende del efecto
		juce::AudioParameterChoice* modo;	// del Compressor, como los puntos de su pantalla
		std::array<std::array<juce::AudioParameterFloat*, fx::comp::Puntos>, fx::comp::Bandas> puntos;
	};
	ParametrosFx efecto[fx::Lugares];
	juce::AudioParameterBool* efectos;	// apagado, calla los cuatro sin tocar el On de cada uno
	void ponerEfecto(int lugar, int tipo);	// con las perillas como vienen; el lado queda. Sus modulaciones se van.
	void moverEfecto(int de, int a);	// con sus perillas, su lado, su On y sus modulaciones; los del medio se corren un lugar
	bool filtraNotas(int lugar) const { return m_motor.filtraNotas(lugar); }	// si ese Filter es uno por nota
	fx::comp::Medida mide(int lugar) const { return m_motor.mide(lugar); }	// lo que hace ese Compressor, para dibujarlo
	float faseEfecto(int lugar) const { return m_motor.faseEfecto(lugar); }	// dónde va la onda del Phaser, para dibujarla

	// La modulación. Sus perillas son parámetros; las conexiones, los nombres y las formas, no.
	modula::Parametros modulos;
	Modulacion modulacion() const;
	void modulacion(Modulacion);	// entre empezarCambio y terminarCambio, es un paso para deshacer
	bool acepta(int fuente, const juce::String& destino) const;
	std::vector<FormaMia> formasMias;	// sólo el hilo de la ventana
	void leerFormas();					// de su carpeta: otra ventana pudo guardar una
	bool guardarForma(int lfo, const juce::String& nombre);		// vacío, "My shape"; repetido, con un número
	bool borrarForma(int);				// a la papelera
	juce::String nombreForma(const mod::Forma&) const;
	void copiarLfo(int);				// el dibujo y todas las perillas
	void pegarLfo(int);
	bool hayLfoCopiado() const { return m_copiado.has_value(); }
	static juce::File carpetaFormas();
	struct Grupo { juce::String corto, largo; struct Uno { juce::String id, nombre; }; std::vector<Uno> uno; };
	std::vector<Grupo> destinos() const;	// todo lo que se puede mover ahora
	juce::String nombreDestino(const juce::String& id) const;	// "A, operator 1: Level"
	float vivo(int fila) const { return m_motor.vivo(fila); }	// dónde está su destino, de 0 a 1; -1 si no mueve nada
	float vueltas(int lfo) const { return m_motor.vueltas(lfo); }	// por segundo
	double donde(int fuente) const { return m_motor.donde(fuente); }

	struct Vista { int pestana = 0, lado = 0, fuente = mod::Lfo1; juce::String buscaVoz, buscaPerformance; } vista;	// dónde estaba la ventana; dura lo que dura el plugin abierto

	static juce::PropertiesFile::Options opciones();	// recuerda el último cartucho

private:
	struct Origen	// de dónde salió la voz de un lado
	{
		std::shared_ptr<const Banco> banco = std::make_shared<Banco>();	// no cambia: los pasos para deshacer lo comparten
		juce::String cartucho;
		int preset = 0;
		juce::String mia;
		Voz original;
		bool operator==(const Origen&) const = default;
	};
	struct Sonido { Origen de; Voz voz; bool operator==(const Sonido&) const = default; };
	struct Foto
	{
		std::vector<float> valores;	// de 0 a 1, los de la mezcla
		Sonido sonido[2];
		juce::String performance;
		Modulacion modulacion;
		bool operator==(const Foto&) const = default;
	};
	struct Paso { Foto antes, despues; juce::String grupo; juce::uint32 cuando; };
	Foto foto() const;
	void mover(std::vector<Paso>& de, std::vector<Paso>& a, bool adelante);
	using Valores = std::vector<std::pair<juce::String, float>>;	// el nombre del parámetro y su valor real
	struct Leido { Valores valores; Sonido sonido[2]; Modulacion modulacion; juce::String performance; };
	static std::optional<Leido> descifrar(const void*, int);	// lo de un guardado; nada si le falta algo
	void quitarImposibles(Modulacion&) const;	// las conexiones a lo que los efectos de ahora no tienen
	bool leer(const void*, int, const juce::String* performance);
	void aplicar(const Valores&, Sonido (&)[2], Modulacion, const juce::String& performance, bool conOut);	// lo que no está en Valores vuelve al inicial
	void marcar(const uint8_t*);	// qué teclas están apretadas
	void sonar(int lado, const Voz&);	// otra voz entera; con m_mutex tomado
	mod::Destino destino(const juce::String& id) const;
	void conectar(Modulacion);	// con m_mutex tomado
	void handleAsyncUpdate() override { updateHostDisplay(ChangeDetails().withParameterInfoChanged(true)); }	// los nombres; JUCE sólo avisa si alguno cambió
	void parameterValueChanged(int, float) override { triggerAsyncUpdate(); }	// otro efecto en un lugar, desde cualquier hilo
	void parameterGestureChanged(int, bool) override {}
	void avisar();	// al DAW, para que relea los controles, y a la ventana

	VozViva m_voz[2];
	std::vector<ControlVoz*> m_controles[2];
	std::map<juce::String, mod::Destino> m_destinos;	// no cambia después de crearse
	std::array<juce::AudioProcessorParameter*, modula::Parametros::Cuantos> m_deModulacion{};
	std::vector<juce::RangedAudioParameter*> m_mezcla;	// los que no son de la voz

	mutable std::mutex m_mutex;		// lo de acá abajo; el hilo del DAW sólo lo intenta
	Origen m_origen[2];
	bool m_otra[2] = {};			// hay que pasar a otra voz
	juce::String m_performance;
	Modulacion m_modulacion;
	mod::Mapa m_mapa;				// las conexiones y las formas, listas para el motor
	bool m_otroMapa = true;

	// Sólo el hilo de la ventana
	std::vector<Paso> m_atras, m_adelante;
	struct { juce::File archivo; juce::Time cuando; std::optional<Leido> tiene; } m_guardada;	// la performance con la que se compara
	std::optional<Foto> m_antes;
	std::optional<std::pair<mod::Forma, std::array<float, 9>>> m_copiado;	// un LFO: la forma y sus parámetros, de 0 a 1
	std::optional<std::pair<int, std::array<int, DeOperador>>> m_operador;	// el copiado
	std::atomic<bool> m_olvidar{false};	// el DAW abrió otro estado

	std::atomic<bool> m_soltar{false};
	std::atomic<float> m_pico[2] = {};
	std::atomic<double> m_cola{0};		// segundos que suman los efectos
	juce::AbstractFifo m_fila{64};
	std::array<int, 64> m_notas{};		// nota, o -1 - nota al soltar
	std::array<std::atomic<juce::uint32>, 4> m_teclas{};
	std::atomic<int> m_pideRueda{-1}, m_pideBend{-1};	// lo último que pidió la ventana; -1, nada
	std::atomic<int> m_rueda{0}, m_bend{8192};

	// Sólo el hilo del DAW
	Motor m_motor;
	mod::Mapa m_suena;				// el que tiene el motor
	std::array<float, modula::Parametros::Cuantos> m_perillas{};
	std::vector<Evento> m_eventos;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Procesador)
};
