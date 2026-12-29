#include "compresor.h"

using namespace panel;
using namespace fx;

namespace
{
constexpr float Cuadro = 176, Borde = 6;	// las medidas de la maqueta, adentro del marco
constexpr float Marco = 4;
float aLoAncho(const float db) { return Borde + std::clamp((db + 70) / 70, 0.f, 1.f) * (Cuadro - 2 * Borde); }
float aLoAlto(const float db) { return Cuadro - Borde - std::clamp((db + 70) / 76, 0.f, 1.f) * (Cuadro - 30); }
juce::String corto(const float v)	// -28 dB, o -28.4 dB
{
	const float x = std::round(v * 10) / 10;
	return (x > 0 ? "+" : "") + (x == std::round(x) ? juce::String(juce::roundToInt(x)) : juce::String(x, 1)) + " dB";
}
struct Renglon { float arriba, a, z, alto; };	// el de una banda, contando desde la más aguda
Renglon renglon(const int k, const int n)
{
	const float h = Cuadro / float(n), y = h * float(k);
	return {y, y + 21, y + h - 15, h};
}
float altura(const Renglon& r, const float razon) { return r.z - 3 - razon / 100 * (r.z - r.a - 6); }
}

Dinamica::Dinamica(Procesador& p, const int lugar) : m_p(p), m_lugar(lugar), m_e(p.efecto[lugar])
{
	setTitle("Compressor screen " + juce::String(lugar + 1));
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	for(int b = 0; b < comp::Bandas; ++b)
		for(int k = 0; k < comp::Puntos; ++k)
		{
			auto& m = m_mandos[size_t(b)][size_t(k)];
			m = std::make_unique<Mando>("", Claro, 150.f, Mando::Formato());
			m->ligar(*m_e.puntos[size_t(b)][size_t(k)]);
			m->limite = [this, b, k](float v) { return limitar(b, k, v); };
			m->alEmpezar = [this] { if(alEmpezar) alEmpezar(); };
			m->alTerminar = [this](const juce::String& g) { if(alTerminar) alTerminar(g); };
			addChildComponent(*m);
		}
}

float Dinamica::limitar(const int banda, const int punto, const float v) const
{
	const auto l = comp::DeUmbral[punto / 2];
	switch(punto)
	{
	case comp::UmbralBaja: return std::clamp(v, std::max(l.desde, std::min(l.hasta, valor(banda, comp::UmbralSube) + comp::Aparte)), l.hasta);
	case comp::UmbralSube: return std::clamp(v, l.desde, std::max(l.desde, std::min(l.hasta, valor(banda, comp::UmbralBaja) - comp::Aparte)));
	default: return std::clamp(v, 0.f, 100.f);
	}
}

void Dinamica::tic()
{
	const auto m = m_p.mide(m_lugar);
	std::array<int, 6> v{};
	for(size_t b = 0; b < 3; ++b)
	{
		v[b] = juce::roundToInt(std::max(-71.f, m.entra[b]) * 3);
		v[b + 3] = juce::roundToInt(m.mueve[b] * 10);
	}
	if(v != m_visto)
	{
		m_visto = v;
		repaint();
	}
}

float Dinamica::sale(const float x) const
{
	if(modo() == comp::Limite)
		return std::min(comp::techo(m_e.p[comp::Techo]->get()), x + comp::ganancia(m_e.p[comp::Ganancia]->get()));
	std::array<float, comp::Puntos> q;
	for(int k = 0; k < comp::Puntos; ++k)
		q[size_t(k)] = valor(comp::Sola, k);
	return x + comp::mezclar(comp::curva(q, x), comp::ganancia(m_e.p[comp::Nivel]->get()), m_e.p[comp::Mezcla]->get() / 100);
}

Punto Dinamica::donde(const Cual c) const
{
	const Punto o(Marco, Marco);
	if(c.techo)
		return o + Punto(Cuadro / 2, aLoAlto(comp::techo(m_e.p[comp::Techo]->get())));
	const float umbral = valor(c.banda, c.sube * 2), razon = valor(c.banda, c.sube * 2 + 1);
	if(c.banda == comp::Sola)
		return o + Punto(aLoAncho(umbral), aLoAlto(sale(umbral)));
	const int n = comp::CuantasBandas[modo()];
	for(int k = 0; k < n; ++k)
		if(comp::BandaDe[modo()][n - 1 - k] == c.banda)
			return o + Punto(aLoAncho(umbral), altura(renglon(k, n), razon));
	return {};
}

Dinamica::Cual Dinamica::en(const Punto q) const
{
	if(modo() == comp::Limite)
		return std::abs(q.y - donde({comp::Sola, false, true}).y) <= 10 ? Cual{comp::Sola, false, true} : Cual{};
	Cual mejor;
	float lejos = 14;
	for(int b = 0; b < comp::CuantasBandas[modo()]; ++b)
		for(const bool sube : {false, true})
		{
			const Cual c{comp::BandaDe[modo()][b], sube};
			if(const float d = donde(c).getDistanceFrom(q); d < lejos)
			{
				lejos = d;
				mejor = c;
			}
		}
	return mejor;
}

juce::String Dinamica::lee(const Cual c) const
{
	if(c.techo)
		return "Ceiling " + corto(comp::techo(m_e.p[comp::Techo]->get()));
	return (c.sube ? "Up " : "Down ") + corto(valor(c.banda, c.sube * 2)) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "))
		+ juce::String(comp::razon(valor(c.banda, c.sube * 2 + 1))).replace("inf", juce::CharPointer_UTF8("\xe2\x88\x9e"));
}

// ---- El mouse --------------------------------------------------------------

std::vector<juce::RangedAudioParameter*> Dinamica::mueve(const Cual c) const
{
	if(c.techo)
		return {m_e.p[comp::Techo]};
	const auto& b = m_e.puntos[size_t(c.banda)];
	return {b[size_t(c.sube * 2)], b[size_t(c.sube * 2 + 1)]};
}

void Dinamica::mouseMove(const juce::MouseEvent& e)
{
	const auto c = en(e.position);
	if(c == m_sobre)
		return;
	m_sobre = c;
	setMouseCursor(c.banda < 0 ? juce::MouseCursor::NormalCursor : c.techo ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::UpDownLeftRightResizeCursor);
	setTooltip(c.banda < 0 ? juce::String() : c.techo ? "Nothing goes above this line. Drag it up or down"
		: juce::String(c.sube ? "Up: lifts what falls below." : "Down: tames what goes above.") + " Drag sideways for threshold, up and down or wheel for ratio. Right-click to type");
	repaint();
}

void Dinamica::mouseExit(const juce::MouseEvent&)
{
	if(m_toma.banda >= 0)
		return;
	m_sobre = {};
	repaint();
}

void Dinamica::mouseDown(const juce::MouseEvent& e)
{
	mouseMove(e);
	const auto c = m_sobre;
	if(c.banda < 0)
		return;
	if(e.mods.isPopupMenu())
	{
		auto* const v = findParentComponentOfClass<ConMenu>();
		if(!v)
			return;
		if(c.techo)
		{
			if(perillaTecho)
				v->menuDe(*perillaTecho, e);
			return;
		}
		for(const bool razon : {false, true})	// el cuadro para escribir aparece al lado del punto
			mando(c, razon).setBounds(juce::Rectangle<int>(88, 22).withCentre(donde(c).toInt()));
		v->menuDe({{"threshold", &mando(c, false)}, {"ratio", &mando(c, true)}}, e);
		return;
	}
	if(!e.mods.isLeftButtonDown())
		return;
	m_toma = c;
	m_antes = e.position;
	const auto l = mueve(c);
	m_va = c.techo ? Punto(0, comp::techo(m_e.p[comp::Techo]->get())) : Punto(valor(c.banda, c.sube * 2), valor(c.banda, c.sube * 2 + 1));
	if(alEmpezar) alEmpezar();
	for(auto* p : l)
		p->beginChangeGesture();
}

void Dinamica::mouseDrag(const juce::MouseEvent& e)
{
	if(m_toma.banda < 0 || e.getNumberOfClicks() > 1)
		return;
	const bool fino = Tirador::lento(e);
	const auto d = (e.position - m_antes) * (fino ? .1f : 1.f);
	m_antes = e.position;
	const auto redondo = [fino](float v) { return fino ? std::round(v * 10) / 10 : std::round(v); };
	const auto poner = [](juce::RangedAudioParameter& p, float v) { if(const float n = p.convertTo0to1(v); n != p.getValue()) p.setValueNotifyingHost(n); };
	const auto l = mueve(m_toma);
	if(m_toma.techo)
	{
		m_va.y = std::clamp(m_va.y - d.y / (Cuadro - 30) * 76, -24.f, 0.f);
		return poner(*l[0], comp::posicionTecho(redondo(m_va.y)));
	}
	const int punto = m_toma.sube * 2;
	const auto t = comp::DeUmbral[m_toma.sube];
	m_va.x = std::clamp(m_va.x + d.x / (Cuadro - 2 * Borde) * 70, t.desde, t.hasta);
	// Con una sola banda, el punto está sobre la curva: el de lo fuerte baja cuando la razón sube
	m_va.y = std::clamp(m_va.y - d.y * (m_toma.banda == comp::Sola && !m_toma.sube ? -2.f : 2.f), 0.f, 100.f);
	poner(*l[0], limitar(m_toma.banda, punto, redondo(m_va.x)));
	poner(*l[1], redondo(m_va.y));
}

void Dinamica::mouseUp(const juce::MouseEvent& e)
{
	if(m_toma.banda < 0)
		return;
	for(auto* p : mueve(m_toma))
		p->endChangeGesture();
	m_toma = {};
	if(alTerminar) alTerminar({});
	contains(e.getPosition()) ? mouseMove(e) : mouseExit(e);
}

void Dinamica::mouseDoubleClick(const juce::MouseEvent& e)	// JUCE lo avisa después de soltar
{
	const auto c = en(e.position);
	if(c.banda < 0 || !e.mods.isLeftButtonDown())
		return;
	if(alEmpezar) alEmpezar();
	const auto poner = [](juce::RangedAudioParameter& p, float v) {
		p.beginChangeGesture();
		p.setValueNotifyingHost(p.convertTo0to1(v));
		p.endChangeGesture();
	};
	const auto l = mueve(c);
	if(c.techo)
		poner(*l[0], ficha(Compressor).p[comp::Techo].inicial);
	else
	{
		const auto& i = comp::Iniciales[size_t(c.banda)];
		poner(*l[0], limitar(c.banda, c.sube * 2, i[size_t(c.sube * 2)]));
		poner(*l[1], i[size_t(c.sube * 2 + 1)]);
	}
	if(alTerminar) alTerminar({});
	mouseMove(e);
}

void Dinamica::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	if(m_toma.banda >= 0 || m_sobre.banda < 0 || std::abs(w.deltaX) > std::abs(w.deltaY) || e.mods.isShiftDown())	// de costado corre la fila de módulos
		return Component::mouseWheelMove(e, w);
	if(!m_sobre.techo)	// sigue con el mismo punto aunque se vaya de abajo del mouse
		mando(m_sobre, true).mouseWheelMove(e, w);
	else if(perillaTecho)
		perillaTecho->mouseWheelMove(e, w);
	repaint();
}

// ---- El dibujo -------------------------------------------------------------

void Dinamica::punto(Graphics& g, const Cual c) const
{
	const auto q = donde(c) - Punto(Marco, Marco);
	const float r = c == m_sobre ? 6.5f : 5.f;
	g.setColour(c.sube ? Oscuro : m_color);
	g.fillPath(piezas::circulo(q, r));
	g.setColour(c.sube ? m_color : Oscuro);
	g.drawEllipse(Rect(2 * r, 2 * r).withCentre(q), 2);
}

void Dinamica::bandas(Graphics& g) const	// un renglón por banda. Punto lleno: lo fuerte baja; hueco: lo flojo sube. Cuanto más alto, más razón
{
	static constexpr const char* Nombre[] = {"Low", "Mid", "High"};
	constexpr int Vol[] = {comp::VolBaja, comp::VolMedia, comp::VolAlta};
	const int n = comp::CuantasBandas[modo()];
	const auto m = m_p.mide(m_lugar);
	for(int k = 0; k < n; ++k)
	{
		const int i = n - 1 - k, b = comp::BandaDe[modo()][i];
		const auto r = renglon(k, n);
		const float W = Cuadro - 2 * Borde, td = aLoAncho(valor(b, comp::UmbralBaja)), tu = aLoAncho(valor(b, comp::UmbralSube)), yd = altura(r, valor(b, comp::RazonBaja)), yu = altura(r, valor(b, comp::RazonSube));
		const bool este = m_sobre.banda == b;
		g.setColour(juce::Colours::white.withAlpha(.14f));
		if(k)
			g.fillRect(0.f, r.arriba, Cuadro, 1.f);
		escribir(g, Nombre[b], {Borde, r.arriba + 1, 40, 20}, Gruesa, 17, m_color, juce::Justification::centredLeft);
		escribir(g, este ? lee(m_sobre) : corto(std::abs(m.mueve[i]) < .05f ? 0 : m.mueve[i]), {Borde + 34, r.arriba + 1, W - 34, 20}, este ? Gruesa : Media, 14, este ? juce::Colours::white : Suave, juce::Justification::centredRight);
		g.setColour(juce::Colours::white.withAlpha(.05f));
		g.fillRoundedRectangle(Borde, r.a, W, r.z - r.a, 2);
		g.setColour(m_color.withAlpha(.3f));
		g.fillRect(td, yd, Cuadro - Borde - td, r.z - yd);
		g.setColour(m_color.withAlpha(.14f));
		g.fillRect(Borde, yu, tu - Borde, r.z - yu);
		g.setColour(m_color);
		g.fillRect(td - .75f, r.a, 1.5f, r.z - r.a);
		for(float y = r.a; y < r.z; y += 5)
			g.fillRect(tu - .75f, y, 1.5f, std::min(3.f, r.z - y));
		// Abajo, lo que sale; la rayita blanca, lo que entra
		g.setColour(juce::Colours::white.withAlpha(.08f));
		g.fillRoundedRectangle(Borde, r.z + 3, W, 7, 2);
		const float entra = m.entra[i], sale = entra <= -70 ? -70 : entra + comp::mezclar(m.mueve[i], comp::ganancia(m_e.p[size_t(Vol[b])]->get()), m_e.p[comp::Mezcla]->get() / 100);
		if(sale > -70)
		{
			g.setColour(m_color);
			g.fillRoundedRectangle(Borde, r.z + 3, std::max(2.f, aLoAncho(sale) - Borde), 7, 2);
		}
		if(entra > -70)
		{
			g.setColour(juce::Colours::white);
			g.fillRect(aLoAncho(entra) - 1, r.z + 1, 2.f, 11.f);
		}
		punto(g, {b, true});
		punto(g, {b, false});
	}
}

void Dinamica::curva(Graphics& g) const	// a lo ancho lo que entra, a lo alto lo que sale
{
	const auto m = m_p.mide(m_lugar);
	const bool limita = modo() == comp::Limite, este = m_sobre.banda >= 0;
	g.setColour(juce::Colours::white.withAlpha(.19f));
	const float raya[] = {3, 4};
	g.drawDashedLine({aLoAncho(-70), aLoAlto(-70), aLoAncho(0), aLoAlto(0)}, raya, 2, 1);
	escribir(g, este ? lee(m_sobre) : corto(std::abs(m.mueve[0]) < .05f ? 0 : m.mueve[0]), {Borde, 1, Cuadro - 2 * Borde, 20}, este ? Gruesa : Media, 14, este ? juce::Colours::white : Suave, juce::Justification::centredRight);
	if(limita)
	{
		const float y = aLoAlto(comp::techo(m_e.p[comp::Techo]->get())), guion[] = {5, 3};
		g.setColour(m_color);
		g.drawDashedLine({Borde, y, Cuadro - Borde, y}, guion, 2, este ? 3.f : 1.5f);
	}
	else
		for(const int k : {comp::UmbralBaja, comp::UmbralSube})
		{
			g.setColour(juce::Colours::white.withAlpha(.13f));
			g.fillRect(aLoAncho(valor(comp::Sola, k)) - .5f, 22.f, 1.f, Cuadro - Borde - 22);
		}
	juce::Path p;
	for(int v = -70; v <= 0; ++v)
	{
		const Punto q(aLoAncho(float(v)), aLoAlto(sale(float(v))));
		v == -70 ? p.startNewSubPath(q) : p.lineTo(q);
	}
	piezas::curva(g, p, {0, 0, Cuadro, Cuadro}, m_color, true, 2);
	const float gana = limita ? comp::ganancia(m_e.p[comp::Ganancia]->get()) : 0, entra = m.entra[0] - gana;	// el Limiter mide después de Gain
	if(entra > -70)
	{
		const Punto q(aLoAncho(entra), aLoAlto(m.entra[0] + (limita ? m.mueve[0] : comp::mezclar(m.mueve[0], comp::ganancia(m_e.p[comp::Nivel]->get()), m_e.p[comp::Mezcla]->get() / 100))));
		g.setColour(juce::Colours::white.withAlpha(.31f));
		g.fillRect(q.x - .5f, q.y, 1.f, Cuadro - Borde - q.y);
		g.setColour(juce::Colours::white);
		g.fillPath(piezas::circulo(q, 3.5f));
	}
	if(!limita)
	{
		punto(g, {comp::Sola, true});
		punto(g, {comp::Sola, false});
	}
}

void Dinamica::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat();
	pantallita(g, r);
	{
		const Graphics::ScopedSaveState guarda(g);
		g.reduceClipRegion(r.reduced(Marco).toNearestInt());
		g.addTransform(juce::AffineTransform::translation(Marco, Marco));
		comp::CuantasBandas[modo()] > 1 ? bandas(g) : curva(g);
	}
	piezas::reflejo(g, r.reduced(Marco), true);
}
