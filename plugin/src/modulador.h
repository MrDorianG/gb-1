// Lo de la modulación que no es un parámetro del DAW: las conexiones, los nombres de los macros y las formas.
// Va en el proyecto y en la performance.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <optional>

#include "motor.h"

struct Fila	// una modulación, como se ve en Matrix. Sin fuente o sin destino se guarda, pero no suena.
{
	int fuente = -1;		// mod::Fuente
	juce::String destino;	// el nombre de su parámetro: "a_op1_r1"
	float cantidad = .25f;	// de -1 a 1
	bool bipolar = false, muda = false;
	bool operator==(const Fila&) const = default;

	// En por ciento, o en semitonos si va a Transpose: así una quinta o una octava caen justas
	bool enSemitonos() const { return destino.endsWith("_octava"); }
	float redondeada(float) const;	// la cantidad, al paso que le toca
	float inicial() const { return enSemitonos() ? 12.f / (2 * mod::Semitonos) : .25f; }
	juce::String texto() const;		// "+25 %", "+12 st" o, si es bipolar, "±6 st"
};

struct Modulacion
{
	std::vector<Fila> filas;	// hasta mod::Conexiones
	std::array<juce::String, mod::Macros> nombres{"Macro 1", "Macro 2", "Macro 3", "Macro 4"};
	std::array<mod::Forma, mod::Lfos> formas{};
	std::array<mod::DoblezEnv, mod::Envs> dobleces{};	// las curvas de las envolventes
	bool operator==(const Modulacion&) const = default;

	void escribir(juce::OutputStream&) const;
	static std::optional<Modulacion> leer(juce::InputStream&);	// nada si está cortado; lo que no tiene sentido se descarta
};

// Una forma tuya. Va en un archivo aparte: sirve en cualquier LFO y proyecto.
struct FormaMia { juce::File archivo; mod::Forma forma; juce::String nombre() const { return archivo.getFileNameWithoutExtension(); } };

namespace modula
{
void escribir(const mod::Forma&, juce::OutputStream&);
bool leer(mod::Forma&, juce::InputStream&);	// falso si está cortado; si no tiene sentido, queda la que estaba
constexpr int LargoNombre = 14;
juce::String semitonos(float);	// "+7 st"
juce::String nombre(int fuente, const Modulacion&);		// "LFO 1", o el nombre del macro

// Las formas listas del LFO, en el orden del panel
constexpr int Formas = 7;
const char* nombreForma(int);
mod::Forma forma(int);
int cual(const mod::Forma&);	// -1 si está dibujada a mano
struct FormaFabrica { juce::String nombre; mod::Forma forma; };
const std::vector<FormaFabrica>& formasFabrica();	// las otras que vienen con el plugin, por nombre
constexpr const char* MarcaForma = "GB1F";
std::optional<mod::Forma> leerForma(const void*, size_t);	// lo que hay en un .gbshape
const char* nombreAzar(int tipo);
const char* nombreModo(int modo);

// Un parámetro que le dice al DAW qué mueve ahora: "FX1 Reverb Mix", "Macro 1: Brightness". Su código no cambia.
class PerillaConNombre final : public juce::AudioParameterFloat
{
public:
	using AudioParameterFloat::AudioParameterFloat;
	juce::String getName(int largo) const override { return (nombrar ? nombrar() : name).substring(0, largo); }
	std::function<juce::String()> nombrar;
};

struct Lfo { juce::AudioParameterFloat *rate, *fase, *dem, *ent, *sua, *cant; juce::AudioParameterBool* sync; juce::AudioParameterChoice *div, *modo; };
struct Env { std::array<juce::AudioParameterFloat*, mod::DeEnv> p; };	// Delay, Attack, Decay, Sustain y Release
struct Rnd { juce::AudioParameterFloat *rate, *sua, *dem, *ent; juce::AudioParameterBool* sync; juce::AudioParameterChoice *div, *tipo; };
struct Parametros
{
	std::array<PerillaConNombre*, mod::Macros> mac;
	std::array<Lfo, mod::Lfos> lfo;
	std::array<Env, mod::Envs> env;
	std::array<Rnd, mod::Rnds> rnd;
	static constexpr int Primeros = 56, Cuantos = Primeros + 2 * mod::Rnds + mod::Lfos;
	void crear(juce::AudioProcessor&);		// los agrega al final
	void crearMas(juce::AudioProcessor&);	// Delay y Fade In de los RND, y Amount de los LFO, que llegaron después
	void leer(mod::Mapa&) const;
};
}
