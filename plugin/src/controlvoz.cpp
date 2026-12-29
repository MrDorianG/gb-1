#include "controlvoz.h"

#include <cmath>

Voz VozViva::leer() const
{
	Voz v;
	for(size_t i = 0; i < p.size(); ++i)
		v.p[i] = p[i].load(std::memory_order_relaxed);
	return v;
}

void VozViva::escribir(const Voz& v)
{
	for(size_t i = 0; i < p.size(); ++i)
		p[i].store(v.p[i], std::memory_order_relaxed);
}

ControlVoz::ControlVoz(VozViva& v, const juce::String& id, const juce::String& nombre, const int byte, const int maximo, const int suma, const Texto t, const int bit)
	: RangedAudioParameter(juce::ParameterID(id, 1), nombre), m_v(v), m_byte(byte), m_maximo(maximo), m_suma(suma), m_bit(bit), m_texto(t), m_rango(float(suma), float(maximo + suma), 1)
{
}

void ControlVoz::escribir(const uint8_t valor)
{
	auto& b = m_v.p[size_t(m_byte)];
	if(m_bit < 0)
		b.store(valor, std::memory_order_relaxed);
	else if(valor)
		b.fetch_or(uint8_t(1 << m_bit), std::memory_order_relaxed);
	else
		b.fetch_and(uint8_t(~(1 << m_bit)), std::memory_order_relaxed);
	m_v.tocada.store(true, std::memory_order_release);
}

// Hay cartuchos que se pasan de 99. Si el DAW repite el valor que ya estaba, la voz no cambia.
void ControlVoz::setValue(const float v)
{
	if(const int n = juce::jlimit(0, m_maximo, juce::roundToInt(v * float(m_maximo))); n != leer())
		escribir(uint8_t(n));
}

void ControlVoz::tomar(const Voz& v)
{
	const auto b = v.p[size_t(m_byte)];
	escribir(m_bit < 0 ? b : uint8_t(b >> m_bit & 1));
}

juce::String ControlVoz::getText(const float v, const int largo) const
{
	const int n = juce::jlimit(0, m_maximo, juce::roundToInt(v * float(m_maximo)));
	const auto t = m_texto ? m_texto(n) : juce::String(n + m_suma);
	return largo > 0 ? t.substring(0, largo) : t;
}

float ControlVoz::getValueForText(const juce::String& s) const
{
	for(int i = 0; i <= m_maximo; ++i)
		if(getText(float(i) / float(m_maximo), 0).equalsIgnoreCase(s.trim()))
			return float(i) / float(m_maximo);
	return juce::jlimit(0.f, 1.f, (s.retainCharacters("0123456789.-").getFloatValue() - float(m_suma)) / float(m_maximo));
}

namespace
{
juce::String signo(int v) { return v > 0 ? "+" + juce::String(v) : juce::String(v); }
juce::String elegir(const juce::StringArray& a, int n) { return a[n]; }
juce::String curva(int n) { return elegir({"-Lin", "-Exp", "+Exp", "+Lin"}, n); }
juce::String modo(int n) { return elegir({"Ratio", "Fixed"}, n); }
juce::String onda(int n) { return elegir({"Triangle", "Saw down", "Saw up", "Square", "Sine", "S & hold"}, n); }
juce::String prendido(int n) { return elegir({"Off", "On"}, n); }
juce::String desafina(int n) { return signo(n - 7); }
juce::String transporte(int n) { return signo(n - 24); }
juce::String nota(int n) { return juce::MidiMessage::getMidiNoteName(n + 21, true, true, 5); }	// como en FL

struct Que { const char *id, *nombre; int maximo, suma; ControlVoz::Texto texto; };
// Los códigos quedan en los proyectos guardados: no se cambian
constexpr Que Operador[DeOperador] = {
	{"r1", "Rate 1", 99}, {"r2", "Rate 2", 99}, {"r3", "Rate 3", 99}, {"r4", "Rate 4", 99},
	{"l1", "Level 1", 99}, {"l2", "Level 2", 99}, {"l3", "Level 3", 99}, {"l4", "Level 4", 99},
	{"quiebre", "Break Point", 99, 0, nota}, {"prof_izq", "Left Depth", 99}, {"prof_der", "Right Depth", 99},
	{"curva_izq", "Left Curve", 3, 0, curva}, {"curva_der", "Right Curve", 3, 0, curva}, {"rapidez", "Rate Scaling", 7},
	{"lfo", "LFO Amp", 3}, {"fuerza", "Velocity", 7}, {"nivel", "Level", 99}, {"modo", "Mode", 1, 0, modo},
	{"gruesa", "Coarse", 31}, {"fina", "Fine", 99}, {"desafina", "Detune", 14, -7, desafina}};
constexpr Que Comun[Comunes] = {
	{"tono_r1", "Pitch Rate 1", 99}, {"tono_r2", "Pitch Rate 2", 99}, {"tono_r3", "Pitch Rate 3", 99}, {"tono_r4", "Pitch Rate 4", 99},
	{"tono_l1", "Pitch Level 1", 99}, {"tono_l2", "Pitch Level 2", 99}, {"tono_l3", "Pitch Level 3", 99}, {"tono_l4", "Pitch Level 4", 99},
	{"algoritmo", "Algorithm", 31, 1}, {"feedback", "Feedback", 7}, {"osc_sync", "Osc Sync", 1, 0, prendido},
	{"lfo_vel", "LFO Speed", 99}, {"lfo_demora", "LFO Delay", 99}, {"lfo_tono", "LFO Pitch Mod", 99}, {"lfo_amp", "LFO Amp Mod", 99},
	{"lfo_sync", "LFO Key Sync", 1, 0, prendido}, {"lfo_onda", "LFO Wave", 5, 0, onda}, {"lfo_sens", "LFO Pitch Sens", 7}, {"transporte", "Voice Transpose", 48, -24, transporte}};
}

std::vector<std::unique_ptr<ControlVoz>> controlesDeVoz(VozViva& v, const int lado)
{
	const juce::String id = lado ? "b_" : "a_", n = lado ? "B " : "A ";
	std::vector<std::unique_ptr<ControlVoz>> r;
	for(int i = 0; i < 6 * DeOperador; ++i)
	{
		const auto& q = Operador[i % DeOperador];
		const juce::String op(6 - i / DeOperador);
		r.push_back(std::make_unique<ControlVoz>(v, id + "op" + op + "_" + q.id, n + "Op" + op + " " + q.nombre, i, q.maximo, q.suma, q.texto));
	}
	for(int i = 0; i < Comunes; ++i)
		r.push_back(std::make_unique<ControlVoz>(v, id + Comun[i].id, n + Comun[i].nombre, 126 + i, Comun[i].maximo, Comun[i].suma, Comun[i].texto));
	for(int op = 1; op <= 6; ++op)
		r.push_back(std::make_unique<ControlVoz>(v, id + "op" + juce::String(op) + "_on", n + "Op" + juce::String(op) + " On", 155, 1, 0, prendido, 6 - op));
	return r;
}
