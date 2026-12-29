#include "controles.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>
#include <limits>

#include "voz.h"

namespace panel
{
piezas::Estilo estilo(const Colour acento)
{
	piezas::Estilo e;
	e.chapa = Colour(0xff463e37);
	e.chapa2 = Colour(0xff2a2521);
	e.hueco = Colour(0xff100d0b);
	e.tecla = Colour(0xff5d534a);
	e.tecla2 = Colour(0xff38312b);
	e.tapa = Colour(0xff75695e);
	e.tapa2 = Colour(0xff2d2722);
	e.marca = e.luz = acento;
	e.texto = Claro;
	return e;
}

Letras::Letras()
{
	const auto abrir = [](const char* d, int n) { return juce::Typeface::createSystemTypefaceFor(d, size_t(n)); };
	t[Texto] = abrir(BinaryData::Barlow500_ttf, BinaryData::Barlow500_ttfSize);
	t[Italica] = abrir(BinaryData::BarlowItalic500_ttf, BinaryData::BarlowItalic500_ttfSize);
	t[Media] = abrir(BinaryData::BarlowCondensed600_ttf, BinaryData::BarlowCondensed600_ttfSize);
	t[Gruesa] = abrir(BinaryData::BarlowCondensed700_ttf, BinaryData::BarlowCondensed700_ttfSize);
}

juce::Font letra(const Letra l, const float alto)
{
	const juce::SharedResourcePointer<Letras> letras;
	return juce::Font(letras->t[l]).withPointHeight(alto);
}

void escribir(Graphics& g, const juce::String& s, const Rect r, const Letra l, const float alto, const Colour c, const juce::Justification j)
{
	g.setColour(c);
	g.setFont(letra(l, alto));
	g.drawFittedText(s, r.toNearestInt(), j, 1, .7f);
}

juce::String nombreNota(const int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 5); }

// ---- Botón -----------------------------------------------------------------

Boton::Boton(const Tipo t, const juce::String& texto, const Colour luz) : Button(texto), m_tipo(t), m_color(luz)
{
	setWantsKeyboardFocus(false);
	setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void Boton::poner(const Rect r) { setBounds(r.expanded(Aire).toNearestInt()); }

void Boton::color(const Colour c) { if(c != m_color) { m_color = c; repaint(); } }

void Boton::avisar(const bool b) { if(b != m_avisa) { m_avisa = b; repaint(); } }

void puntoAviso(Graphics& g, const Punto p, const Colour c)
{
	g.setColour(c.withAlpha(.25f));
	g.fillPath(piezas::circulo(p, 5.5f));
	g.setColour(c);
	g.fillPath(piezas::circulo(p, 3.3f));
}

void Boton::paintButton(Graphics& g, const bool encima, const bool apretado)
{
	const auto e = estilo(Claro);
	auto r = cara();
	const bool on = getToggleState(), abajo = apretado || on;
	if(!isEnabled())
		g.beginTransparencyLayer(.4f);

	if(m_tipo == Izquierda || m_tipo == Derecha)
	{
		const auto t = r.withSizeKeepingCentre(26, 24);
		const bool izq = m_tipo == Izquierda;
		juce::Path p;
		p.addTriangle(izq ? t.getRight() : t.getX(), t.getY(), izq ? t.getRight() : t.getX(), t.getBottom(), izq ? t.getX() : t.getRight(), t.getCentreY());
		piezas::tecla(g, p.createPathWithRoundedCorners(3), e, encima, apretado);
	}
	else
	{
		piezas::tecla(g, piezas::redondeado(r, 4), e, encima, abajo);
		if(abajo)
			r.translate(0, 1);
	}

	if(m_tipo == LetraLado)
	{
		const auto c = on ? m_color : m_color.interpolatedWith(Colour(0xff15110f), .62f);
		if(on)
		{
			const auto m = r.getCentre().translated(0, -18);
			juce::ColourGradient halo(m_color.withAlpha(.22f), m.x, m.y, m_color.withAlpha(0.f), m.x, m.y + 60, true);
			g.setGradientFill(halo);
			g.fillRect(r.reduced(2));
		}
		escribir(g, getButtonText(), r.withTrimmedBottom(38), Gruesa, 108, c);
		piezas::luz(g, {r.getCentreX(), r.getBottom() - 30}, 5, on, m_color);
	}
	else if(m_tipo == Atras || m_tipo == Adelante)
	{
		juce::Path p;
		p.startNewSubPath(9, 4); p.lineTo(4, 9); p.lineTo(9, 14);
		p.startNewSubPath(5, 9); p.lineTo(14, 9);
		p.addCentredArc(14, 14, 5, 5, 0, 0, piezas::Pi);
		p.lineTo(9, 19);
		auto t = juce::AffineTransform::translation(-12, -12).scaled(m_tipo == Adelante ? -.88f : .88f, .88f).translated(r.getCentreX(), r.getCentreY());
		g.setColour(Claro);
		g.strokePath(p, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
	}
	else if(m_tipo == Lleno)
	{
		if(on)
		{
			g.setGradientFill({m_color.brighter(.2f), 0, r.getY(), m_color.darker(.1f), 0, r.getBottom(), false});
			g.fillRoundedRectangle(r.reduced(1), 3);
		}
		if(icono.isEmpty())
			escribir(g, getButtonText(), r, on && deLado ? Gruesa : Media, alto, on ? Oscuro : Claro);
		else
		{
			g.setColour(on ? Oscuro : Claro);
			g.fillPath(icono, juce::AffineTransform::translation(r.getCentreX(), r.getCentreY()));
		}
	}
	else if(m_tipo == Comun || m_tipo == ConLuz)
	{
		const auto f = letra(Media, alto);
		if(m_tipo == ConLuz)
		{
			const float w = f.getStringWidthFloat(getButtonText()) + 20;
			const float x = r.getCentreX() - w / 2;
			piezas::luz(g, {x + 5, r.getCentreY()}, 5, on, m_color);
			r = r.withLeft(x + 18).withRight(r.getRight());
			escribir(g, getButtonText(), r, Media, alto, Claro, juce::Justification::centredLeft);
		}
		else
			escribir(g, getButtonText(), r, Media, alto, Claro);
	}
	if(m_avisa)
		puntoAviso(g, cara().getTopRight() + Punto(-8, 8), deLado && on ? Oscuro : Colour(0xfff5c451));
	if(!isEnabled())
		g.endTransparencyLayer();
}

// Un diente de la rueda es 0,23: 2 de cada 100 pasos, o de a uno si hay pocos
static float rodar(float& junto, const juce::MouseWheelDetails& w, const float rango)
{
	junto += (w.isReversed ? -w.deltaY : w.deltaY) / .23f * std::max(1.f, std::round(rango / 50));
	const float pasos = std::trunc(junto);
	junto -= pasos;
	return pasos;
}

// ---- Tirador ---------------------------------------------------------------

void Tirador::empezar(const juce::MouseEvent& e)
{
	m_y = e.position.y;
	m_donde = e.source.getScreenPosition();
	e.source.enableUnboundedMouseMovement(true);	// también deja seguir cuando se acaba la pantalla
}

float Tirador::subio(const juce::MouseEvent& e)
{
	const float d = std::exchange(m_y, e.position.y) - e.position.y;
	return lento(e) ? d / 10 : d;
}

void Tirador::soltar(const juce::MouseEvent& e)
{
	if(!e.source.isUnboundedMouseMovementEnabled())
		return;
	e.source.enableUnboundedMouseMovement(false);	// JUCE lo deja en el borde del control; se lo lleva adonde estaba
	auto s = e.source;
	s.setScreenPosition(m_donde);
}

void pantallita(Graphics& g, const Rect r)
{
	piezas::hundido(g, r, 6, Colour(0xff0d0b0a));
	const auto v = r.reduced(4);
	g.setGradientFill({Colour(0xff241e1a), v.getCentreX(), v.getCentreY(), Colour(0xff100d0b), v.getX(), v.getY(), true});
	g.fillRoundedRectangle(v, 3);
}

// ---- Perilla ---------------------------------------------------------------

Mando::Mando(const juce::String& rotulo, const Colour c, const float recorrido, Formato f) : m_rotulo(rotulo), m_color(c), m_recorrido(recorrido), m_formato(std::move(f))
{
	setWantsKeyboardFocus(false);
}

void Mando::ligar(juce::RangedAudioParameter& p)
{
	if(&p == m_p)
		return;
	m_p = &p;
	setTitle(p.getName(64));
	m_rueda = 0;
	m_ata = std::make_unique<juce::ParameterAttachment>(p, [this](float) { refrescar(); });
	refrescar();
	repaint();
}

void Mando::refrescar()
{
	if(const float v = m_p->convertFrom0to1(m_p->getValue()); v != m_valor)
	{
		m_valor = v;
		repaint();
	}
}

void Mando::color(const Colour c) { if(c != m_color) { m_color = c; repaint(); } }

juce::String Mando::texto() const { return m_formato ? m_formato(juce::roundToInt(m_valor)) : m_p->getText(m_p->convertTo0to1(m_valor), 16); }

float Mando::proporcion() const
{
	const auto& r = m_p->getNormalisableRange();
	return r.convertTo0to1(juce::jlimit(r.start, r.end, m_valor));
}

void Mando::mandar(const float v, const bool fino)	// fino: con decimales, si el parámetro los acepta
{
	const auto& r = m_p->getNormalisableRange();
	const float x = juce::jlimit(r.start, hasta(), v);
	const float paso = r.interval > 0 ? r.interval : .1f;
	m_ata->setValueAsPartOfGesture(fino && !(aPasos && r.interval == 0) ? juce::jlimit(r.start, r.end, std::round(x / paso) * paso) : aPasos ? aPasos(x, 0) : std::round(x));
	if(alMover) alMover();
}

void Mando::fijar(const float v)
{
	const auto& r = m_p->getNormalisableRange();
	if(alEmpezar) alEmpezar();
	m_ata->beginGesture();
	m_ata->setValueAsPartOfGesture(juce::jlimit(r.start, r.end, limite ? limite(v) : v));
	if(alMover) alMover();
	m_ata->endGesture();
	if(alTerminar) alTerminar({});
}

// Cada perilla ya sabe escribir su valor: para leerlo se busca en todo el recorrido el texto más parecido.
// Así sirve para todas, sin una cuenta al revés por cada una.
std::optional<float> Mando::leer(const juce::String& escrito) const
{
	const auto limpio = [](const juce::String& s) { return s.replace(juce::CharPointer_UTF8("\xe2\x88\x92"), "-").replace(juce::CharPointer_UTF8("\xe2\x88\x9e"), "inf").replaceCharacter(',', '.').toLowerCase().trim(); };
	struct Numero { bool hay = false; double n = 0; juce::String unidad; };
	const auto numero = [](const juce::String& s) -> Numero {
		int i = s.indexOfAnyOf("0123456789");
		if(i < 0)
			return s.contains("inf") ? Numero{true, -1e9, {}} : Numero{s == "center" || s == "off", 0, {}};
		if(i > 0 && s[i - 1] == '.')
			--i;
		const auto antes = s.substring(0, i).trim();
		auto unidad = s.substring(i).trimCharactersAtStart("0123456789.").trim();
		const bool menos = antes.endsWithChar('-') || antes == "l" || unidad == "l";	// L 30 es -30
		if(unidad == "l" || unidad == "r")
			unidad = {};
		return {true, (menos ? -1 : 1) * s.substring(i).getDoubleValue(), unidad};
	};
	const auto factor = [](const juce::String& u) { return u == "k" || u == "khz" || u == "s" ? 1000. : 1.; };	// en Hz o en ms

	const auto pide = limpio(escrito);
	if(pide.isEmpty())
		return {};
	if(pide == limpio(texto()))
		return m_valor;
	const auto& r = m_p->getNormalisableRange();
	const int pasos = r.interval > 0 ? std::max(1, juce::roundToInt((r.end - r.start) / r.interval)) : 20000;
	const auto valor = [&](int i) { return r.start + (r.end - r.start) * float(i) / float(pasos); };
	std::vector<std::pair<juce::String, int>> textos;	// cada texto distinto, y dónde empieza
	for(int i = 0; i <= pasos; ++i)
		if(auto t = limpio(m_formato ? m_formato(juce::roundToInt(valor(i))) : m_p->getText(m_p->convertTo0to1(valor(i)), 16)); textos.empty() || t != textos.back().first)
			textos.push_back({std::move(t), i});
	const auto medio = [&](size_t k) {	// el medio de los que se escriben igual; en las puntas, la punta
		const int a = textos[k].second, b = k + 1 < textos.size() ? textos[k + 1].second - 1 : pasos;
		return valor(a == 0 ? 0 : b == pasos ? pasos : (a + b) / 2);
	};
	const auto buscar = [&](auto&& sirve) -> std::optional<float> {
		for(size_t k = 0; k < textos.size(); ++k)
			if(sirve(textos[k].first))
				return medio(k);
		return {};
	};
	if(const auto v = buscar([&](const auto& t) { return t == pide; }))
		return v;
	if(pide == "inf")	// el tope de una razón, "inf:1"
		if(const auto v = buscar([](const auto& t) { return t.startsWith("inf"); }))
			return v;
	const auto n = numero(pide);
	if(!n.hay || (juce::CharacterFunctions::isLetter(pide[0]) && !pide.startsWith("inf") && n.unidad.isNotEmpty()) || (!pide.startsWith("inf") && pide.initialSectionContainingOnly("abcdefghijklmnopqrstuvwxyz").length() > 1))	// un nombre, como "lp 24"
	{
		if(const auto v = buscar([&](const auto& t) { return t.startsWith(pide); }))
			return v;
		return buscar([&](const auto& t) { return t.contains(pide); });
	}

	double menor = 1e18, mayor = -1e18;
	std::vector<double> cada;
	for(const auto& [t, i] : textos)
	{
		const auto x = numero(t);
		cada.push_back(x.hay ? x.n * factor(x.unidad) : std::numeric_limits<double>::quiet_NaN());
		if(x.hay)
		{
			menor = std::min(menor, cada.back());
			mayor = std::max(mayor, cada.back());
		}
	}
	// Sin unidad vale la que se está mostrando, si entra en el recorrido
	double meta = n.n * factor(n.unidad);
	if(n.unidad.isEmpty())
		for(const double f : {factor(numero(limpio(texto())).unidad), 1., 1000.})
			if(n.n * f >= menor && n.n * f <= mayor)
			{
				meta = n.n * f;
				break;
			}
	int mejor = -1;
	for(size_t k = 0; k < cada.size(); ++k)
		if(!std::isnan(cada[k]) && (mejor < 0 || std::abs(cada[k] - meta) < std::abs(cada[size_t(mejor)] - meta) - 1e-9))
			mejor = int(k);
	return mejor < 0 ? std::optional<float>() : medio(size_t(mejor));
}

void Mando::mouseDown(const juce::MouseEvent& e)
{
	if(e.mods.isPopupMenu())
	{
		if(auto* v = findParentComponentOfClass<ConMenu>())
			v->menuDe(*this, e);
		return;
	}
	if(!e.mods.isLeftButtonDown())
		return;
	m_va = m_valor;
	m_pasos = 0;
	m_tira.empezar(e);
	if(alEmpezar) alEmpezar();
	m_ata->beginGesture();
}

void Mando::mouseDrag(const juce::MouseEvent& e)
{
	if(!e.mods.isLeftButtonDown() || e.getNumberOfClicks() > 1)
		return;
	const auto& r = m_p->getNormalisableRange();
	const float sube = m_tira.subio(e);
	if(sube == 0)
		return;
	if(aPasos && e.mods.isShiftDown())	// cada píxel, un paso
	{
		m_pasos += sube;
		const float n = std::trunc(m_pasos);
		m_pasos -= n;
		m_va = juce::jlimit(r.start, r.end, aPasos(m_va, int(n)));
		return mandar(m_va);
	}
	m_va = juce::jlimit(r.start, hasta(), m_va + sube * (r.end - r.start) / m_recorrido);	// pasarse de la punta no se acumula: al volver, responde enseguida
	mandar(m_va, Tirador::lento(e));
}

void Mando::mouseUp(const juce::MouseEvent& e)
{
	if(!e.mods.isLeftButtonDown())
		return;
	m_tira.soltar(e);
	m_ata->endGesture();
	if(alTerminar) alTerminar({});
}

void Mando::mouseDoubleClick(const juce::MouseEvent& e)
{
	if(e.mods.isLeftButtonDown())
		mandar(original ? original() : m_p->convertFrom0to1(m_p->getDefaultValue()));
}

void Mando::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	if(e.mods.isAnyMouseButtonDown())
		return;
	const auto& r = m_p->getNormalisableRange();
	const float pasos = rodar(m_rueda, w, aPasos ? 1 : r.end - r.start);
	if(pasos == 0)
		return;
	if(alEmpezar) alEmpezar();
	m_ata->beginGesture();
	mandar(aPasos ? aPasos(m_valor, int(pasos)) : m_valor + pasos);
	m_ata->endGesture();
	if(alTerminar) alTerminar("rueda " + m_p->paramID);
}

Perilla::Perilla(const juce::String& rotulo, const Colour c, const float diametro, const float l, Formato f) : Mando(rotulo, c, 150, std::move(f)), m_diametro(diametro), m_letra(l) {}

void Perilla::poner(const Punto p)
{
	const float w = sola ? m_diametro + 2 : std::max(m_diametro + 2, ancho), h = sola ? m_diametro : m_diametro - 5 + m_letra * (m_rotulo.isEmpty() ? 1.2f : 2.35f) + 2;
	setBounds(Rect(p.x - w / 2, p.y, w, h).toNearestInt());
}

void Perilla::paint(Graphics& g)
{
	const Punto c(float(getWidth()) / 2, m_diametro / 2);
	const float u = m_diametro / 100, q = proporcion();
	const bool doble = medio || m_p->getNormalisableRange().start < 0;	// las que tienen el cero en el medio se llenan desde ahí
	for(int i = 0; i <= 20; ++i)
	{
		const float x = float(i) / 20, a = piezas::angulo(x);
		const float o = medio ? cero : .5f;
		const bool si = doble ? (q < o ? x >= q - .001f && x <= o + .001f : x <= q + .001f && x >= o - .001f) : x <= q + .001f;
		g.setColour(si ? m_color : Colour(0xff8a7d70));
		g.drawLine({c.getPointOnCircumference(41 * u, a), c.getPointOnCircumference((i % 10 ? 46.f : 49.f) * u, a)}, std::max(1.f, (si ? 3.f : 1.6f) * u));
	}
	piezas::perilla(g, c, 35 * u, q, estilo(m_color), piezas::Perilla::Plastico, isMouseOverOrDragging());
	if(sola)
		return;
	auto r = getLocalBounds().toFloat().withTrimmedTop(m_diametro - 5);
	if(m_rotulo.isNotEmpty())
		escribir(g, m_rotulo, r.removeFromTop(m_letra * 1.15f), Media, m_letra, Claro);
	escribir(g, texto(), r.removeFromTop(m_letra * 1.2f), Gruesa, m_letra, m_color);
}

Deslizador::Deslizador(const juce::String& rotulo, const Colour c) : Mando(rotulo, c, 97, {}) {}

void Deslizador::poner(const Punto p) { setBounds(Rect(p.x - 13, p.y, 26, 143).toNearestInt()); }

void Deslizador::paint(Graphics& g)
{
	auto r = getLocalBounds().toFloat();
	escribir(g, m_rotulo, r.removeFromTop(15), Media, 13, Claro);
	escribir(g, texto(), r.removeFromBottom(16), Gruesa, 13, m_color);
	const auto canal = r.withSizeKeepingCentre(18, r.getHeight() - 5);
	const auto e = estilo(m_color);
	piezas::hundido(g, canal, 2, e.hueco);
	g.setColour(e.hueco.brighter(.14f));
	g.fillRect(canal.withSizeKeepingCentre(3, canal.getHeight() - 8));
	piezas::tapaSlider(g, canal, proporcion(), e, isMouseOverOrDragging());
}

// ---- Vúmetros --------------------------------------------------------------

Vumetro::Vumetro()
{
	setTitle("Output level");
	setInterceptsMouseClicks(false, false);
}

void Vumetro::mostrar(const float izq, const float der)
{
	const auto ahora = juce::Time::getMillisecondCounter();
	const float baja = 20 * std::min(.25f, float(ahora - m_antes) / 1000);	// 20 dB por segundo
	m_antes = ahora;
	for(int c = 0; c < 2; ++c)
	{
		m_db[c] = std::max(juce::Decibels::gainToDecibels(c ? der : izq), m_db[c] - baja);
		const int n = juce::jlimit(0, Barras, int(std::ceil((m_db[c] + 42) / 3 - 1e-3f)));
		if(n != m_barras[c])
		{
			m_barras[c] = n;
			repaint();
		}
	}
}

void Vumetro::paint(Graphics& g)	// 112 x 58
{
	escribir(g, "Out", {17, 0, 60, 16}, Media, 14, Claro, juce::Justification::centredLeft);
	for(int c = 0; c < 2; ++c)
	{
		const Rect r(15, 21.f + float(c) * 18, 95, 13);
		escribir(g, c ? "R" : "L", {0, r.getY(), 11, r.getHeight()}, Media, 13, Suave);
		piezas::hundido(g, r, 2, Colour(0xff17120f));
		const auto v = r.reduced(3, 3);
		const float paso = (v.getWidth() + 1.5f) / Barras;
		for(int i = 0; i < Barras; ++i)
		{
			const auto color = i == Barras - 1 ? Colour(0xffff5a3c) : i >= 11 ? Claro : Colour(0xffd9e3c0);
			g.setColour(i < m_barras[c] ? color : color.withAlpha(.09f));
			g.fillRect(v.getX() + float(i) * paso, v.getY(), paso - 1.5f, v.getHeight());
		}
	}
}

// ---- Algoritmo -------------------------------------------------------------

Grafo::Grafo(const std::array<uint8_t, 6>& f)
{
	std::vector<int> bus[4];
	for(int i = 0; i < 6; ++i)
	{
		const int n = 6 - i, x = f[size_t(i)], entra = x >> 4 & 3, sale = x & 3;
		if(entra)
			moduladores[n] = bus[entra];
		if(x & 64) vuelveA = n;
		else if(x & 128) vuelveDe = n;
		if(!sale) salidas.push_back(n);
		else
		{
			if(!(x & 4)) bus[sale].clear();
			bus[sale].push_back(n);
		}
	}
	if(!vuelveDe) vuelveDe = vuelveA;
	std::sort(salidas.begin(), salidas.end());
	bool puesto[7] = {};
	const std::function<void(int, int, int)> poner = [&](int n, int fila, int columna) {
		puesto[n] = true;
		lugar[n] = {columna, fila};
		filas = std::max(filas, fila);
		auto m = moduladores[n];
		std::sort(m.begin(), m.end());
		bool primero = true;
		for(const int k : m)
			if(!puesto[k])
			{
				poner(k, fila + 1, primero ? columna : ++columnas);
				primero = false;
			}
	};
	for(size_t i = 0; i < salidas.size(); ++i)
	{
		if(i) ++columnas;
		poner(salidas[i], 0, columnas);
	}
}

namespace
{
struct Planta	// dónde va cada caja
{
	float L, dx, dy, x0, y0;
	const Grafo& a;
	Planta(const Rect r, const Grafo& grafo, const float maximo) : a(grafo)
	{
		const float W = r.getWidth(), H = r.getHeight(), cols = float(a.columnas), fil = float(a.filas);
		L = std::min({maximo, (W - 22) / (cols + 1) - 2, (H - 24) / (fil + 1) - 6});
		dx = std::min(L * 1.6f, (W - L - 20) / std::max(1.f, cols));
		dy = std::min(L * 1.7f, (H - L - 24) / std::max(1.f, fil));
		x0 = r.getX() + (W - cols * dx) / 2 - 2;
		y0 = r.getCentreY() + fil * dy / 2 - 1;
	}
	float X(int n) const { return x0 + float(a.lugar[n].x) * dx; }
	float Y(int n) const { return y0 - float(a.lugar[n].y) * dy; }
	Rect caja(int n) const { return Rect(L, L).withCentre({X(n), Y(n)}); }
};
}

int operadorEn(const Punto p, const Rect r, const Grafo& a, const float maximo)
{
	const Planta t(r, a, maximo);
	for(int n = 1; n <= 6; ++n)
		if(t.caja(n).expanded(3).contains(p))
			return n;
	return 0;
}

void algoritmo(Graphics& g, const Rect r, const Grafo& a, const Trazo& z)
{
	const Planta t(r, a, z.maximo);
	const float k = t.L / 2, y0 = t.y0;
	g.setColour(z.linea);
	for(int n = 1; n <= 6; ++n)
		for(const int m : a.moduladores[n])
			g.drawLine(t.X(m), t.Y(m), t.X(n), t.Y(n), 1.9f);
	juce::Path v;	// la realimentación
	v.startNewSubPath(t.X(a.vuelveDe) + k, t.Y(a.vuelveDe));
	v.lineTo(t.X(a.vuelveA) + k + 4, t.Y(a.vuelveDe));
	v.lineTo(t.X(a.vuelveA) + k + 4, t.Y(a.vuelveA) - k - 5);
	v.lineTo(t.X(a.vuelveA), t.Y(a.vuelveA) - k - 5);
	v.lineTo(t.X(a.vuelveA), t.Y(a.vuelveA) - k);
	g.strokePath(v, juce::PathStrokeType(1.5f));
	g.setColour(z.salida);
	for(const int n : a.salidas)
		g.drawLine(t.X(n), y0, t.X(n), y0 + k + 6, 1.9f);
	g.drawLine(t.X(a.salidas.front()), y0 + k + 6, t.X(a.salidas.back()), y0 + k + 6, 1.9f);
	for(int n = 1; n <= 6; ++n)
	{
		const bool sale = std::find(a.salidas.begin(), a.salidas.end(), n) != a.salidas.end(), on = z.prendidos >> (6 - n) & 1;
		const auto caja = t.caja(n);
		const auto c = sale ? z.salida : z.caja;
		g.setColour(on ? c : c.interpolatedWith(Oscuro, .65f));
		g.fillRoundedRectangle(caja, 3);
		if(n == z.elegido)
		{
			g.setColour(juce::Colours::white);
			g.drawRoundedRectangle(caja.expanded(1.5f), 4, 2);
		}
		escribir(g, juce::String(n), caja, Gruesa, t.L * .76f, on ? (sale ? z.textoSalida : z.texto) : Suave);
	}
}

// ---- Pantalla --------------------------------------------------------------

Visor::Visor(const juce::String& titulo, const Colour luz, const Colour tinta, const bool deLado) : Button(titulo), m_luz(luz), m_tinta(tinta), m_deLado(deLado)
{
	setWantsKeyboardFocus(false);
	setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void Visor::poner(const Rect r) { setBounds(r.expanded(Aire).toNearestInt()); }

void Visor::mostrar(const juce::String& nombre, const juce::String& origen, const juce::String& pie, const bool prendido)
{
	if(nombre == m_nombre && origen == m_origen && pie == m_pie && prendido == m_prendido)
		return;
	m_nombre = nombre; m_origen = origen; m_pie = pie; m_prendido = prendido;
	setTitle(getName() + ": " + nombre);
	repaint();
}

void Visor::colores(const Colour luz, const Colour tinta)
{
	if(luz == m_luz)
		return;
	m_luz = luz; m_tinta = tinta;
	repaint();
}

void Visor::mouseDown(const juce::MouseEvent& e)
{
	m_apretada = !e.mods.isPopupMenu() && enInicial(e.position);
	if(alMenu && e.mods.isPopupMenu())
		alMenu();
	else if(!m_apretada)
		Button::mouseDown(e);
}

void Visor::mouseUp(const juce::MouseEvent& e)
{
	if(!std::exchange(m_apretada, false))
		Button::mouseUp(e);
	else if(enInicial(e.position))
		alInicial();
}

void Visor::paintButton(Graphics& g, const bool encima, bool)
{
	auto r = vidrio();
	// Apagada, la pantalla pierde la luz de atrás y los textos pasan a ser claros
	auto luz = m_prendido ? m_luz.darker(.06f) : m_luz.withMultipliedSaturation(.25f).withMultipliedBrightness(.3f);
	auto tinta = m_prendido ? m_tinta : Suave;
	if((centrado || inicial.isNotEmpty()) && !m_prendido)	// el nombre de un efecto, o el de Edit: apagado sigue diciendo de qué lado es
	{
		luz = Colour(0xff1b1714).interpolatedWith(m_luz, .24f);
		tinta = Colour(0xffe6ded2).interpolatedWith(m_luz, .45f);
	}
	if(encima && !m_sobreInicial)
		luz = luz.brighter(.12f);
	piezas::pantalla(g, r, luz);
	if(m_deLado)
	{
		r = r.withTrimmedLeft(16).withTrimmedTop(11).withTrimmedBottom(10);
		const auto izq = juce::Justification::centredLeft;
		escribir(g, m_nombre, r.removeFromTop(40), Gruesa, 35, tinta, izq);
		escribir(g, m_origen, r.removeFromTop(22), Texto, 15, tinta, izq);
		escribir(g, m_pie, r.removeFromBottom(18), Texto, 14, tinta, izq);
	}
	else if(centrado)
		escribir(g, m_nombre, r.reduced(6, 0), Gruesa, 29, tinta);
	else
	{
		if(inicial.isNotEmpty())
		{
			const auto b = r.removeFromLeft(AnchoInicial);
			g.setColour(Colour(m_sobreInicial ? 0xff2a231d : 0xff171310));
			g.fillRect(b);
			escribir(g, inicial, b, Gruesa, 37, m_inicialOn ? m_luz : Colour(0xff15110f).interpolatedWith(m_luz, .38f));
		}
		r = r.reduced(12, 0);
		const float w = letra(Media, 14).getStringWidthFloat(m_pie);
		escribir(g, m_pie, r.removeFromRight(w + 4), Media, 14, tinta, juce::Justification::centredRight);
		escribir(g, m_nombre, r.withTrimmedRight(8), Gruesa, 23, tinta, juce::Justification::centredLeft);
	}
	piezas::reflejo(g, vidrio());
}

// ---- Envolvente ------------------------------------------------------------

Envolvente::Envolvente(const juce::String& titulo, const bool conPuntos, const bool tono) : m_conPuntos(conPuntos), m_tono(tono)
{
	setTitle(titulo);
	setInterceptsMouseClicks(conPuntos, false);
}

void Envolvente::mostrar(const Datos& d, const Colour c)
{
	if(d == m_d && c == m_color)
		return;
	m_d = d; m_color = c;
	repaint();
}

float Envolvente::porPaso() const { return (float(getWidth()) - (m_conPuntos ? 50.f : 30.f)) / 396; }

std::array<Punto, 6> Envolvente::puntos() const
{
	const float m = m_conPuntos ? 13.f : 6.f, sostiene = m_conPuntos ? 18.f : 10.f, alto = float(getHeight()) - 2 * m;
	const auto y = [&](int i) { return m + (1 - float(m_d.l[size_t(i)]) / 99) * alto; };
	const auto w = [&](int i) { return 2 + float(99 - m_d.r[size_t(i)]) * porPaso(); };
	std::array<Punto, 6> p;
	float x = m_conPuntos ? 8.f : 4.f;
	p[0] = {x, y(3)};
	for(int i = 0; i < 3; ++i)
		p[size_t(i + 1)] = {x += w(i), y(i)};
	p[4] = {x += sostiene, y(2)};
	p[5] = {x + w(3), y(3)};
	return p;
}

void Envolvente::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat();
	const auto p = puntos();
	juce::Path linea;
	linea.startNewSubPath(p[0]);
	for(size_t i = 1; i < 6; ++i)
		linea.lineTo(p[i]);
	if(m_conPuntos)
	{
		g.setColour(juce::Colours::white.withAlpha(.07f));
		for(int i = 1; i < 4; ++i)
			g.fillRect(0.f, r.getHeight() * float(i) / 4, r.getWidth(), 1.f);
	}
	if(m_tono)	// el medio es la altura normal
	{
		juce::Path medio, punteada;
		medio.startNewSubPath(0, 13 + (r.getHeight() - 26) * 49 / 99);
		medio.lineTo(r.getWidth(), 13 + (r.getHeight() - 26) * 49 / 99);
		const float trazos[] = {3, 4};
		juce::PathStrokeType(1).createDashedStroke(punteada, medio, trazos, 2);
		g.setColour(juce::Colours::white.withAlpha(.4f));
		g.fillPath(punteada);
	}
	else
	{
		auto relleno = linea;
		relleno.lineTo(p[5].x, r.getBottom());
		relleno.lineTo(p[0].x, r.getBottom());
		relleno.closeSubPath();
		g.setColour(m_color.withAlpha(.16f));
		g.fillPath(relleno);
	}
	piezas::curva(g, linea, r, m_color, true, m_conPuntos ? 2.f : 1.7f);
	if(!m_conPuntos)
		return;
	for(int i = 0; i < 4; ++i)
	{
		const auto c = asa(i);
		g.setColour(i == m_agarrada ? m_color : Oscuro);
		g.fillPath(piezas::circulo(c, 5));
		g.setColour(m_color);
		g.strokePath(piezas::circulo(c, 5), juce::PathStrokeType(2));
	}
	for(int i = 0; i < 4;)	// los que están encimados llevan un solo rótulo
	{
		const auto c = asa(i);
		juce::String t(i + 1);
		float x = c.x;
		for(++i; i < 4 && asa(i).getDistanceFrom(c) < 14; ++i)
		{
			t << " " << i + 1;
			x = asa(i).x;
		}
		const auto medio = Punto(juce::jlimit(20.f, r.getWidth() - 20, (c.x + x) / 2), c.y + (c.y > 30 ? -14.f : 15.f));
		escribir(g, t, Rect(44, 14).withCentre(medio), Gruesa, 13, Claro);
	}
}

int Envolvente::cual(const Punto p) const
{
	int mejor = -1;
	float cerca = 13;
	for(const int i : {3, 2, 1, 0})
		if(const float d = asa(i).getDistanceFrom(p); d < cerca)
		{
			mejor = i;
			cerca = d;
		}
	return mejor;
}

void Envolvente::mouseMove(const juce::MouseEvent& e)
{
	setMouseCursor(cual(e.position) < 0 ? juce::MouseCursor::NormalCursor : juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void Envolvente::mouseDown(const juce::MouseEvent& e)
{
	m_agarrada = e.mods.isLeftButtonDown() ? cual(e.position) : -1;
	if(m_agarrada < 0)
		return;
	m_r = m_d.r[size_t(m_agarrada)];
	m_l = m_d.l[size_t(m_agarrada)];
	if(alEmpezar) alEmpezar(m_agarrada);
	repaint();
}

void Envolvente::mouseDrag(const juce::MouseEvent& e)
{
	if(m_agarrada < 0 || !alMover)
		return;
	const auto d = e.position - e.mouseDownPosition;
	alMover(m_agarrada, juce::jlimit(0, 99, juce::roundToInt(float(m_r) - d.x / porPaso())), juce::jlimit(0, 99, juce::roundToInt(float(m_l) - d.y * 99 / (float(getHeight()) - 26))));
}

void Envolvente::mouseUp(const juce::MouseEvent&)
{
	const int i = std::exchange(m_agarrada, -1);
	if(i >= 0 && alTerminar)
		alTerminar(i);
	repaint();
}

// ---- Campo estéreo ---------------------------------------------------------

void Campo::mostrar(const int i, const Lado l)
{
	if(l == m_l[i])
		return;
	m_l[i] = l;
	repaint();
}

void Campo::vivo(const int i, const float v)
{
	if(v == m_vivo[i] || ((v < 0) == (m_vivo[i] < 0) && std::abs(v - m_vivo[i]) * 2 * ancho() < .3f))	// menos de un tercio de punto no se ve
		return;
	auto r = ocupa(i);
	if((v < 0) != (m_vivo[i] < 0))	// aparece o se va el aro
		r = r.getUnion(Rect(radio(i) * 2 + 4, radio(i) * 2 + 4).withCentre(perilla(i)));
	m_vivo[i] = v;
	if(m_l[i].on)
		repaint(r.getUnion(ocupa(i)).getSmallestIntegerContainer());
}

Rect Campo::ocupa(const int i) const
{
	const float R = radio(i) * 1.6f + 1;
	return Rect(R * 2, R * 2).withCentre(bola(i)).getUnion(Rect(12, 12).withCentre({float(getWidth()) / 2, float(getHeight()) - 12}));
}

Punto Campo::perilla(const int i) const
{
	return {float(getWidth()) / 2 + m_l[i].pan / 100 * ancho(), float(getHeight()) * (i ? .55f : .25f)};
}

Punto Campo::bola(const int i) const
{
	return m_vivo[i] < 0 ? perilla(i) : perilla(i).withX(float(getWidth()) / 2 + (m_vivo[i] * 2 - 1) * ancho());
}

float Campo::radio(const int i) const { return 9 + m_l[i].vol * .18f; }

int Campo::cual(const Punto p) const
{
	for(const int i : {1, 0})	// la de B está dibujada encima
		if(m_l[i].on && std::min(bola(i).getDistanceFrom(p), perilla(i).getDistanceFrom(p)) <= std::max(22.f, radio(i)))
			return i;
	return -1;
}

void Campo::resized()
{
	const auto r = getLocalBounds().toFloat();
	const Punto base(r.getCentreX(), r.getBottom() - 12);
	juce::Path guia;
	guia.startNewSubPath(base.x, 10);
	guia.lineTo(base);
	const float x = r.getWidth() / 2 - 8;
	guia.startNewSubPath(base.x - x, base.y);
	guia.cubicTo(base.x - x, r.getHeight() * .18f, base.x + x, r.getHeight() * .18f, base.x + x, base.y);
	const float trazos[] = {3, 4};
	m_guia.clear();
	juce::PathStrokeType(1).createDashedStroke(m_guia, guia, trazos, 2);
}

void Campo::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat();
	const Punto base(r.getCentreX(), r.getBottom() - 12);
	g.setColour(juce::Colours::white.withAlpha(.16f));
	g.fillPath(m_guia);
	escribir(g, "L", {6, r.getBottom() - 24, 20, 18}, Media, 15, Suave, juce::Justification::centredLeft);
	escribir(g, "R", {r.getRight() - 26, r.getBottom() - 24, 20, 18}, Media, 15, Suave, juce::Justification::centredRight);
	for(int i = 0; i < 2; ++i)
		if(m_l[i].on)
		{
			juce::Path p;
			p.startNewSubPath(base);
			p.lineTo(bola(i));
			piezas::curva(g, p, r, colorDe(i), true, 2);
			if(m_vivo[i] >= 0)
			{
				g.setColour(colorDe(i).withAlpha(.55f));
				g.drawEllipse(Rect(radio(i) * 2, radio(i) * 2).withCentre(perilla(i)), 1.4f);
			}
		}
	for(int i = 0; i < 2; ++i)
		if(m_l[i].on)
		{
			const auto c = bola(i);
			const float R = radio(i);
			const auto color = colorDe(i);
			juce::ColourGradient halo(color.withAlpha(.35f), c.x, c.y, color.withAlpha(0.f), c.x, c.y + R * 1.6f, true);
			g.setGradientFill(halo);
			g.fillPath(piezas::circulo(c, R * 1.6f));
			g.setGradientFill({color.brighter(.25f), c.x, c.y - R, color.darker(.12f), c.x, c.y + R, false});
			g.fillPath(piezas::circulo(c, R));
			escribir(g, i ? "B" : "A", Rect(40, 34).withCentre(c), Gruesa, 15 + m_l[i].vol * .11f, Oscuro);
		}
}

void Campo::mouseDown(const juce::MouseEvent& e)
{
	m_agarrada = e.mods.isLeftButtonDown() ? cual(e.position) : -1;
	if(m_agarrada < 0)
		return;
	m_inicio = m_l[m_agarrada].pan;
	if(alEmpezar) alEmpezar(m_agarrada);
}

void Campo::mouseDrag(const juce::MouseEvent& e)
{
	if(m_agarrada >= 0 && e.getNumberOfClicks() < 2 && alMover)
		alMover(m_agarrada, std::round(juce::jlimit(-100.f, 100.f, m_inicio + (e.position.x - e.mouseDownPosition.x) / ancho() * 100)));
}

void Campo::mouseDoubleClick(const juce::MouseEvent& e)	// llega después de mouseUp: es otro cambio
{
	const int i = e.mods.isLeftButtonDown() ? cual(e.position) : -1;
	if(i < 0)
		return;
	if(alEmpezar) alEmpezar(i);
	if(alMover) alMover(i, 0);
	if(alTerminar) alTerminar(i);
}

void Campo::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	const int i = cual(e.position);
	if(i < 0 || e.mods.isAnyMouseButtonDown())
		return;
	if(const float pasos = rodar(m_rueda, w, 100); pasos != 0 && alRodar)
		alRodar(i, juce::jlimit(0.f, 100.f, std::round(m_l[i].vol) + pasos));
}

void Campo::mouseUp(const juce::MouseEvent&)
{
	if(m_agarrada >= 0 && alTerminar)
		alTerminar(m_agarrada);
	m_agarrada = -1;
}

// ---- Ruedas ----------------------------------------------------------------

void Rango::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat().reduced(1);
	piezas::hundido(g, r, 4, Colour(0xff0d0b0a));
	if(isMouseOverOrDragging())
	{
		g.setColour(juce::Colours::white.withAlpha(.08f));
		g.fillRoundedRectangle(r.reduced(2), 3);
	}
	const auto t = r.reduced(7, 0);
	escribir(g, m_rotulo, t, Media, 13, Suave, juce::Justification::centredLeft);
	escribir(g, texto(), t, Gruesa, 15, Claro, juce::Justification::centredRight);
}

Rueda::Rueda(const juce::String& rotulo, const bool vuelve) : m_rotulo(rotulo), m_vuelve(vuelve)
{
	setTitle(rotulo + " wheel");
	setWantsKeyboardFocus(false);
}

void Rueda::mostrar(const float v)
{
	if(std::abs(v - m_v) < 1e-4f)
		return;
	m_v = v;
	repaint();
}

void Rueda::mandar(const float v)
{
	mostrar(juce::jlimit(minimo(), 1.f, v));
	if(alMover) alMover(m_v);
}

void Rueda::soltar()
{
	if(std::exchange(m_agarrada, false) && m_vuelve)
		mandar(0);
}

void Rueda::mouseDown(const juce::MouseEvent& e)
{
	if(!e.mods.isLeftButtonDown())
		return;
	m_agarrada = true;
	m_inicio = m_v;
}

void Rueda::mouseDrag(const juce::MouseEvent& e)
{
	if(m_agarrada && e.getNumberOfClicks() == 1)
		mandar(m_inicio - (e.position.y - e.mouseDownPosition.y) * (1 - minimo()) / 72);
}

void Rueda::mouseDoubleClick(const juce::MouseEvent&) { mandar(0); }

void Rueda::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	if(!m_vuelve && !e.mods.isAnyMouseButtonDown())
		mandar(m_v + rodar(m_junto, w, 100) / 50);
}

void Rueda::paint(Graphics& g)	// 38 x 88
{
	escribir(g, m_rotulo, {0, 2, float(getWidth()), 17}, Media, 14, Claro);
	const Rect hueco(2, 24, float(getWidth()) - 4, float(getHeight()) - 24);
	piezas::hundido(g, hueco, 5, Colour(0xff0d0b0a));
	const auto r = hueco.reduced(6, 4);
	const Graphics::ScopedSaveState guarda(g);
	g.reduceClipRegion(r.toNearestInt());
	// Un cilindro de costado: más luz arriba del medio, y las estrías se juntan en las puntas
	juce::ColourGradient c(Colour(0xff14110f), 0, r.getY(), Colour(0xff0f0d0b), 0, r.getBottom(), false);
	const float luz = isMouseOverOrDragging() ? .10f : 0;
	c.addColour(.36, Colour(0xff6a5f55).brighter(luz));
	c.addColour(.62, Colour(0xff463e37).brighter(luz));
	g.setGradientFill(c);
	g.fillRect(r);
	const float radio = r.getHeight() / 2, giro = m_vuelve ? m_v * .8f : (m_v * 2 - 1) * .8f;	// en radianes; para arriba, positivo
	const auto alto = [&](float a) { return r.getCentreY() - radio * std::sin(a); };
	constexpr float Entre = .17f;
	for(int i = -16; i <= 16; ++i)
	{
		const float a = giro + float(i) * Entre;
		if(std::abs(a) > 1.5f || std::abs(i) < 1)
			continue;
		const float cara = std::cos(a);
		g.setColour(juce::Colours::black.withAlpha(.65f * cara));
		g.fillRect(r.getX(), alto(a), r.getWidth(), 2.2f * cara);
		g.setColour(juce::Colours::white.withAlpha(.16f * cara));
		g.fillRect(r.getX(), alto(a) + 2.2f * cara, r.getWidth(), 1.f);
	}
	const float h = 5 * std::cos(giro);	// la marca
	g.setColour(juce::Colours::black.withAlpha(.6f));
	g.fillRect(r.getX(), alto(giro) - h / 2 - 1, r.getWidth(), h + 2);
	g.setColour(Claro);
	g.fillRect(r.getX() + 1, alto(giro) - h / 2, r.getWidth() - 2, h);
	for(const bool der : {false, true})	// los costados, en sombra
	{
		const float x = der ? r.getRight() - 4 : r.getX();
		const auto s = juce::Colours::black.withAlpha(.45f), nada = juce::Colours::transparentBlack;
		g.setGradientFill({der ? nada : s, x, 0, der ? s : nada, x + 4, 0, false});
		g.fillRect(x, r.getY(), 4.f, r.getHeight());
	}
}

// ---- Teclado ---------------------------------------------------------------

namespace
{
bool negra(const int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
constexpr float AnchoBlanca = Teclado::Ancho / 43.f;
}

Teclado::Teclado()
{
	float x = 0;
	for(int i = Primera; i <= Ultima; ++i)
		m_centro[i] = negra(i) ? x * AnchoBlanca : (x++ + .5f) * AnchoBlanca;
	setWantsKeyboardFocus(false);
}

Rect Teclado::tecla(const int n) const
{
	return negra(n) ? Rect(m_centro[n] - 7.5f, 28, 15, 52) : Rect(m_centro[n] - AnchoBlanca / 2 + .5f, 24, AnchoBlanca - 1, 88);
}

// En la parte de arriba, donde las negras tapan a las blancas: así cada nota tiene su lugar
float Teclado::borde(const int n) const
{
	if(negra(n))
		return tecla(n).getX();
	return n > Primera && negra(n - 1) ? tecla(n - 1).getRight() : m_centro[n] - AnchoBlanca / 2;
}

void Teclado::mostrar(const bool split, const int corte, const bool a, const bool b)
{
	const int c = juce::jlimit(Primera + 1, Ultima, corte);
	if(split == m_split && c == m_corte && a == m_prendido[0] && b == m_prendido[1])
		return;
	m_split = split; m_corte = c; m_prendido[0] = a; m_prendido[1] = b;
	repaint();
}

void Teclado::sonando(const std::function<bool(int)>& suena)
{
	for(int i = Primera; i <= Ultima; ++i)
		if(const bool s = suena(i); s != m_suena[size_t(i)])
		{
			m_suena[size_t(i)] = s;
			repaint(tecla(i).getSmallestIntegerContainer().expanded(1));
		}
}

void Teclado::paint(Graphics& g)
{
	const float ancho = float(getWidth());
	g.setColour(Colour(0xff0b0908));
	g.fillRect(0.f, 11.f, ancho, float(getHeight()) - 11);
	for(int i = Primera; i <= Ultima; ++i)
	{
		const auto r = tecla(i);
		if(negra(i) || !g.clipRegionIntersects(r.getSmallestIntegerContainer()))
			continue;
		if(m_suena[size_t(i)])	// hundida: en sombra, y sin el canto de abajo
		{
			g.setGradientFill({Colour(0xff6f675b), 0, r.getY(), Colour(0xffa1988a), 0, r.getBottom(), false});
			g.fillRoundedRectangle(r, 2);
			g.setGradientFill({juce::Colours::black.withAlpha(.4f), 0, r.getY(), juce::Colours::transparentBlack, 0, r.getY() + 22, false});
			g.fillRect(r.withHeight(22));
			g.setGradientFill({juce::Colours::black.withAlpha(.28f), r.getX(), 0, juce::Colours::transparentBlack, r.getX() + 5, 0, false});
			g.fillRect(r.withWidth(5));
		}
		else
		{
			juce::ColourGradient c(Colour(0xffd9d2c4), 0, r.getY(), Colour(0xffe5decf), 0, r.getBottom(), false);
			c.addColour(.14, Colour(0xfff7f3ea));
			g.setGradientFill(c);
			g.fillRoundedRectangle(r, 2);
			g.setColour(juce::Colours::black.withAlpha(.16f));	// el canto de abajo
			g.fillRect(r.withTop(r.getBottom() - 4));
		}
		if(i % 12 == 0)
			escribir(g, nombreNota(i), r.withTop(r.getBottom() - 20).withTrimmedBottom(4).expanded(2, 0), Media, 12, m_suena[size_t(i)] ? Oscuro : Colour(0xff5a5047));
	}
	for(int i = Primera; i <= Ultima; ++i)
	{
		const auto r = tecla(i);
		if(!negra(i) || !g.clipRegionIntersects(r.getSmallestIntegerContainer().expanded(4)))
			continue;
		if(m_suena[size_t(i)])
		{
			juce::ColourGradient c(Colour(0xff0d0b09), 0, r.getY(), Colour(0xff0b0908), 0, r.getBottom(), false);
			c.addColour(.90, Colour(0xff1d1916));
			c.addColour(.93, Colour(0xff3a332d));
			g.setGradientFill(c);
			g.fillRoundedRectangle(r, 2);
		}
		else
		{
			g.setColour(juce::Colours::black.withAlpha(.35f));
			g.fillRoundedRectangle(r.translated(1.5f, 2.5f), 2);
			juce::ColourGradient c(Colour(0xff4a423b), 0, r.getY(), Colour(0xff191512), 0, r.getBottom(), false);
			c.addColour(.82, Colour(0xff26211d));
			c.addColour(.86, Colour(0xff5f554b));
			g.setGradientFill(c);
			g.fillRoundedRectangle(r, 2);
		}
		g.setColour(Colour(0xff0b0908));
		g.drawRoundedRectangle(r, 2, 1);
	}
	// La franja dice qué lado toca cada zona
	const auto apagado = Colour(0xff6d6257);
	const auto ca = m_prendido[0] ? ColorA : apagado, cb = m_prendido[1] ? ColorB : apagado;
	g.setColour(Colour(0xff0b0908));
	g.fillRect(0.f, 11.f, ancho, 10.f);
	if(!m_split)
	{
		g.setColour(ca); g.fillRect(0.f, 12.f, ancho, 4.f);
		g.setColour(cb); g.fillRect(0.f, 16.f, ancho, 4.f);
		return;
	}
	const float x = borde(m_corte);
	g.setColour(ca); g.fillRect(0.f, 12.f, x, 8.f);
	g.setColour(cb); g.fillRect(x, 12.f, ancho - x, 8.f);
	g.setColour(juce::Colours::white);
	g.fillRect(x - 1, 20.f, 2.f, float(getHeight()) - 20);
	const float m = juce::jlimit(26.f, ancho - 26, x);
	juce::Path p;
	p.startNewSubPath(m - 26, 1); p.lineTo(m + 26, 1); p.lineTo(m + 26, 16); p.lineTo(x, 25); p.lineTo(m - 26, 16); p.closeSubPath();
	g.setGradientFill({Claro, 0, 1, Claro.darker(.15f), 0, 25, false});
	g.fillPath(p);
	g.setColour(Colour(0xff14100e));
	g.strokePath(p, juce::PathStrokeType(1));
	escribir(g, nombreNota(m_corte), {m - 26, 1, 52, 16}, Gruesa, 15, Colour(0xff2a231d));
}

bool Teclado::enCorte(const Punto p) const
{
	return m_split && p.y < 24;
}

int Teclado::notaEn(const Punto p) const
{
	if(p.y < 24 || p.y >= float(getHeight()))
		return -1;
	for(const bool n : {true, false})
		for(int i = Primera; i <= Ultima; ++i)
			if(negra(i) == n && (n ? tecla(i) : tecla(i).expanded(.5f, 0)).contains(p))
				return i;
	return -1;
}

void Teclado::tocar(const int n)
{
	if(n == m_tocada)
		return;
	if(alTocar && m_tocada >= 0) alTocar(m_tocada, false);
	if(alTocar && n >= 0) alTocar(n, true);
	m_tocada = n;
}

void Teclado::mouseMove(const juce::MouseEvent& e)
{
	setMouseCursor(enCorte(e.position) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void Teclado::mouseDown(const juce::MouseEvent& e)
{
	if(!e.mods.isLeftButtonDown())
		return;
	m_mueve = enCorte(e.position);
	if(m_mueve && alEmpezar)
		alEmpezar();
	mouseDrag(e);
}

void Teclado::mouseDrag(const juce::MouseEvent& e)
{
	if(!m_mueve)
		return tocar(e.mods.isLeftButtonDown() ? notaEn(e.position) : -1);
	int cerca = Primera + 1;
	for(int i = cerca; i <= Ultima; ++i)
		if(std::abs(borde(i) - e.position.x) < std::abs(borde(cerca) - e.position.x))
			cerca = i;
	if(cerca != m_corte && alCortar)
		alCortar(cerca);
}

void Teclado::mouseUp(const juce::MouseEvent&)
{
	soltar();
	if(std::exchange(m_mueve, false) && alTerminar)
		alTerminar();
}
}
