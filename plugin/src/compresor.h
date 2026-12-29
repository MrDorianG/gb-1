// La pantalla del Compressor: los umbrales y las razones se arrastran ahí. El dibujo es el de la maqueta 24.
#pragma once

#include "controles.h"
#include "procesador.h"

class Dinamica final : public juce::Component, public juce::SettableTooltipClient
{
public:
	Dinamica(Procesador&, int lugar);
	void color(juce::Colour c) { if(c != m_color) { m_color = c; repaint(); } }
	void tic();									// si lo que mide cambió, se repinta
	void paint(juce::Graphics&) override;
	void mouseMove(const juce::MouseEvent&) override;
	void mouseExit(const juce::MouseEvent&) override;
	void mouseDown(const juce::MouseEvent&) override;
	void mouseDrag(const juce::MouseEvent&) override;
	void mouseUp(const juce::MouseEvent&) override;
	void mouseDoubleClick(const juce::MouseEvent&) override;
	void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;	// sobre un punto, la razón

	struct Cual { int banda = -1; bool sube = false, techo = false; bool operator==(const Cual&) const = default; };	// banda: de fx::comp
	juce::Point<float> donde(Cual) const;		// dónde está ese punto, en el componente
	juce::String lee(Cual) const;				// "Down -28 dB · 4.0:1"
	panel::Mando& mando(Cual c, bool razon) const { return *m_mandos[size_t(c.banda)][size_t(c.sube * 2 + razon)]; }
	std::function<void()> alEmpezar;
	std::function<void(const juce::String&)> alTerminar;	// un paso para deshacer; los del mismo grupo se juntan
	panel::Mando* perillaTecho = nullptr;		// el clic derecho en la raya del techo es el de Ceiling

private:
	int modo() const { return m_e.modo->getIndex(); }
	float valor(int banda, int punto) const { return m_e.puntos[size_t(banda)][size_t(punto)]->get(); }
	Cual en(juce::Point<float>) const;
	float limitar(int banda, int punto, float) const;	// el de abajo, siempre 2 dB por debajo del otro
	float sale(float entra) const;				// con una sola banda o el Limiter: la curva
	std::vector<juce::RangedAudioParameter*> mueve(Cual) const;
	void bandas(juce::Graphics&) const;
	void curva(juce::Graphics&) const;
	void punto(juce::Graphics&, Cual) const;

	Procesador& m_p;
	const int m_lugar;
	Procesador::ParametrosFx& m_e;
	juce::Colour m_color = panel::Claro;
	std::array<std::array<std::unique_ptr<panel::Mando>, fx::comp::Puntos>, fx::comp::Bandas> m_mandos;	// no se ven: dan el texto y el menú de cada valor
	Cual m_sobre, m_toma;
	juce::Point<float> m_antes, m_va;			// m_va: umbral y razón sin redondear, mientras se arrastra
	std::array<int, 6> m_visto{};
};
