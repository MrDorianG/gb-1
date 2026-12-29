// Un valor de la voz como parámetro del DAW. No guarda una copia: lee y escribe la voz que suena.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "voz.h"

struct VozViva	// la escriben la ventana y el DAW; el hilo de audio la toma cuando cambió
{
	std::array<std::atomic<uint8_t>, 156> p{};
	std::atomic<bool> tocada{false};
	Voz leer() const;
	void escribir(const Voz&);
};

class ControlVoz final : public juce::RangedAudioParameter
{
public:
	using Texto = juce::String (*)(int valor);	// el valor guardado, de 0 al máximo
	ControlVoz(VozViva&, const juce::String& id, const juce::String& nombre, int byte, int maximo, int suma, Texto, int bit = -1);

	int leer() const { return valorEn(m_v.p[size_t(m_byte)].load(std::memory_order_relaxed)); }
	int leer(const Voz& v) const { return valorEn(v.p[size_t(m_byte)]); }
	float mostrado(const Voz& v) const { return float(leer(v) + m_suma); }	// en la escala del control
	void tomar(const Voz&);	// sólo este valor, tal cual está en esa voz

	const juce::NormalisableRange<float>& getNormalisableRange() const override { return m_rango; }
	float getValue() const override { return float(leer()) / float(m_maximo); }
	void setValue(float) override;
	float getDefaultValue() const override { return float(leer(Voz())) / float(m_maximo); }
	int getNumSteps() const override { return m_maximo + 1; }
	juce::String getText(float, int) const override;
	float getValueForText(const juce::String&) const override;

private:
	int valorEn(uint8_t b) const { return m_bit < 0 ? std::min(int(b), m_maximo) : b >> m_bit & 1; }
	void escribir(uint8_t valor);
	VozViva& m_v;
	const int m_byte, m_maximo, m_suma, m_bit;
	const Texto m_texto;
	const juce::NormalisableRange<float> m_rango;
};

// Los 151 de un lado: 21 por operador, del 6 al 1; los 19 comunes; y el encendido de los operadores 1 a 6
constexpr int DeOperador = 21, Comunes = 19, PrimerEncendido = 6 * DeOperador + Comunes;
std::vector<std::unique_ptr<ControlVoz>> controlesDeVoz(VozViva&, int lado);
