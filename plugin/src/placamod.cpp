#include "placamod.h"

#include <algorithm>
#include <cmath>

namespace panel
{
namespace
{
const Rect VDibujo(625, 9, 190, 110);
constexpr float Corto = .03f, Crece = .2f;	// ancho mínimo de un tramo de la envolvente y lo que crece, sobre el total

void vidrio(Graphics& g, const Rect r)
{
	piezas::hundido(g, r, 6, Colour(0xff0d0b0a));
	const auto v = r.reduced(4);
	g.setGradientFill({Colour(0xff241e1a), v.getCentreX(), v.getCentreY(), Colour(0xff100d0b), v.getX(), v.getY(), true});
	g.fillRoundedRectangle(v, 3);
}

juce::Path linea(const Rect r, const int pasos, const std::function<float(float)>& y)	// x e y de 0 a 1
{
	juce::Path p;
	for(int i = 0; i <= pasos; ++i)
	{
		const float x = float(i) / float(pasos);
		const Punto q(r.getX() + x * r.getWidth(), r.getBottom() - y(x) * r.getHeight());
		if(i)
			p.lineTo(q);
		else
			p.startNewSubPath(q);
	}
	return p;
}

void trazar(Graphics& g, const juce::Path& p, const Rect v, const float grosor, const bool relleno = true, const Colour c = Ambar)
{
	if(relleno)
	{
		auto q = p;
		const auto b = p.getBounds();
		q.lineTo(b.getRight(), v.getBottom());
		q.lineTo(b.getX(), v.getBottom());
		q.closeSubPath();
		const Graphics::ScopedSaveState guarda(g);
		g.reduceClipRegion(piezas::redondeado(v, 2.5f));
		g.setColour(Ambar.withAlpha(.13f));
		g.fillPath(q);
	}
	piezas::curva(g, p, v, c, true, grosor);
}

void sueltaLaTecla(Graphics& g, const float x, const Rect v)	// la raya cortada
{
	g.setColour(juce::Colours::white.withAlpha(.25f));
	for(float y = v.getY(); y < v.getBottom(); y += 6)
		g.fillRect(x, y, 1.f, std::min(3.f, v.getBottom() - y));
}

mod::AjusteEnv leerEnv(const Procesador& p, const int i)
{
	const auto& q = p.modulos.env[size_t(i)].p;
	return {q[0]->get(), q[1]->get(), q[2]->get(), q[3]->get(), q[4]->get()};
}

float lugarEnv(const mod::AjusteEnv& a, const double donde)	// por dónde va la nota, en el dibujo
{
	const auto t = tramosEnv(a);
	const int n = juce::jlimit(0, 4, int(donde));
	const float de = n ? t[size_t(n - 1)] : 0;
	return n == 3 ? de : de + (t[size_t(n)] - de) * float(donde - n);
}
}

std::array<float, 5> tramosEnv(const mod::AjusteEnv& a)
{
	std::array<float, 5> t;
	float x = 0;
	t[0] = x += Corto + Crece * a.delay / 100;
	t[1] = x += Corto + Crece * a.a / 100;
	t[2] = x += Corto + Crece * a.d / 100;
	t[3] = x += .06f;
	t[4] = x + Corto + Crece * a.r / 100;
	return t;
}

float alturaEnv(const mod::AjusteEnv& a, const mod::DoblezEnv& c, const float x)
{
	const auto t = tramosEnv(a);
	const float s = a.s / 100;
	return x < t[0] ? 0 : x < t[1] ? mod::doblar((x - t[0]) / (t[1] - t[0]), c.a) : x < t[2] ? s + (1 - s) * mod::bajar((x - t[1]) / (t[2] - t[1]), c.d) : x < t[3] ? s : s * mod::bajar((x - t[3]) / (t[4] - t[3]), c.r);
}

void Cursor::ir(const Punto p) { if(auto* q = getParentComponent()) setCentrePosition(q->getLocalPoint(&m_de, p).roundToInt()); }

void Cursor::paint(Graphics& g)
{
	const auto c = getLocalBounds().toFloat().getCentre();
	g.setColour(Oscuro);
	g.fillPath(piezas::circulo(c, m_radio + 1));
	g.setColour(juce::Colours::white);
	g.fillPath(piezas::circulo(c, m_radio));
}

void Estela::ir(const double x, const float vueltas, const Rect vidrio, const Rect onda, const mod::Forma& f, const float cantidad)
{
	const double ahora = juce::Time::getMillisecondCounterHiRes();
	const double avance = m_x < 0 ? 0 : x - m_x - std::floor(x - m_x);
	m_x = x;
	constexpr float Rapido = 6.5f;	// vueltas por segundo: ahí el ojo ya no la sigue
	if(vueltas >= Rapido || avance > .35)	// o la nota arrancó de nuevo
		m_pasos.clear();
	else
		m_pasos.push_back({ahora, avance});
	std::erase_if(m_pasos, [&](const Paso& p) { return p.cuando < ahora - 300; });
	double largo = 0;
	for(const auto& p : m_pasos)
		largo += p.avance;
	largo = std::min(largo, .35);
	m_fuerza = std::clamp((Rapido - vueltas) / 2.5f, 0.f, 1.f);
	auto* padre = getParentComponent();
	if(!padre || largo < .004 || m_fuerza <= 0)
		return setVisible(false);

	m_trazos.clear();
	const auto trazo = [&](const double a, const double b, const float luzA, const float luzB) {	// de a hasta b
		if(b - a < .001)
			return;
		juce::Path p;
		const int n = std::max(2, int(std::ceil((b - a) * onda.getWidth())));
		for(int i = 0; i <= n; ++i)
		{
			const float u = float(std::min(a + (b - a) * i / n, .99999));	// en 1 ya es la vuelta siguiente
			const Punto q(onda.getX() + u * onda.getWidth(), onda.getBottom() - mod::curva(f, u) * cantidad * onda.getHeight());
			i ? p.lineTo(q) : p.startNewSubPath(q);
		}
		const size_t k = m_trazos.size();
		m_tramos[k] = Rect::leftTopRightBottom(onda.getX() + float(a) * onda.getWidth(), 0, onda.getX() + float(b) * onda.getWidth(), 1);
		m_luces[k] = {luzA, luzB};
		m_trazos.push_back(std::move(p));
	};
	const double desde = x - largo;
	if(desde < 0)
	{
		const float corte = float(-desde / largo);
		trazo(1 + desde, 1, 0, corte);
		trazo(0, x, corte, 1);
	}
	else
		trazo(desde, x, 0, 1);
	if(m_trazos.empty())
		return setVisible(false);
	Rect todo = m_trazos.front().getBounds();
	for(const auto& p : m_trazos)
		todo = todo.getUnion(p.getBounds());
	const auto lugar = todo.expanded(5).getIntersection(vidrio).getSmallestIntegerContainer();
	const auto o = lugar.getPosition().toFloat();
	for(size_t i = 0; i < m_trazos.size(); ++i)
	{
		m_trazos[i].applyTransform(juce::AffineTransform::translation(-o));
		m_tramos[i] -= o;
	}
	m_vidrio = vidrio - o;
	setBounds(padre->getLocalArea(&m_de, lugar));
	setVisible(true);
	repaint();
}

void Estela::paint(Graphics& g)
{
	g.reduceClipRegion(piezas::redondeado(m_vidrio, 2.5f));
	for(size_t i = 0; i < m_trazos.size(); ++i)
		for(const auto [grosor, alfa] : {std::pair(6.f, .22f), std::pair(3.f, 1.f)})
		{
			const Colour c(0xffffecb4);
			const auto& t = m_tramos[i];
			g.setGradientFill({c.withAlpha(alfa * m_fuerza * m_luces[i].first), t.getX(), 0, c.withAlpha(alfa * m_fuerza * m_luces[i].second), t.getRight(), 0, false});
			g.strokePath(m_trazos[i], juce::PathStrokeType(grosor, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
		}
}

// ---- La placa --------------------------------------------------------------

void PlacaMod::Nombre::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat().reduced(.5f);
	if(isMouseOver())
	{
		g.setColour(juce::Colours::black.withAlpha(.25f));
		g.fillRoundedRectangle(r, 3);
		g.setColour(juce::Colours::white.withAlpha(.25f));
		g.drawRoundedRectangle(r, 3, 1);
	}
	escribir(g, texto, r.reduced(5, 0), Media, 16, Claro, juce::Justification::centredLeft);
}

PlacaMod::Macro::Macro(const int i) : perilla({}, Ambar, 46, 14), valor("Macro " + juce::String(i + 1) + " value"), fuente(mod::Mac1 + i, {}) { perilla.sola = true; }

PlacaMod::PlacaMod(Procesador& p, Capa& c)
	: dibujo("Modulation graph"), titulo("Modulation source"), estela(*this), cursor(4, *this), antes(Boton::Izquierda, "Previous shape"), forma(Boton::Comun, "Sine"), despues(Boton::Derecha, "Next shape"),
	  modo(Boton::Comun, "Free"), sync(Boton::ConLuz, "Sync", Ambar), m_p(p), m_capa(c), m_cual(p.vista.fuente)
{
	setSize(Ancho, Alto);
	setTitle("Modulation");
	setInterceptsMouseClicks(false, true);
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	const auto paso = [this](Mando& m) {
		m.alEmpezar = [this] { m_p.empezarCambio(); };
		m.alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
	};

	for(int i = 0; i < mod::Macros; ++i)
	{
		auto& m = *(macros[size_t(i)] = std::make_unique<Macro>(i));
		const float x = 10 + float(i % 2) * 146, y = 9 + float(i / 2) * 56;
		m.perilla.ligar(*m_p.modulos.mac[size_t(i)]);
		m.perilla.poner({x + 24, y + 4});
		paso(m.perilla);
		m.nombre.setBounds(Rect(x + 55, y + 4, 85, 24).toNearestInt());
		m.nombre.setTitle("Macro name " + juce::String(i + 1));
		m.nombre.alTocar = [this, i] { nombrar(i); };
		m.valor.setBounds(Rect(x + 60, y + 28, 47, 22).toNearestInt());
		m.valor.setInterceptsMouseClicks(false, false);
		m.valor.pintar = [this, i](Graphics& g, Rect r) { escribir(g, juce::String(juce::roundToInt(m_p.modulos.mac[size_t(i)]->get())) + " %", r, Gruesa, 14, Ambar, juce::Justification::centredLeft); };
		m.fuente.poner({x + 108, y + 28, 32, 22});
		m.fuente.setTooltip("Drag onto any knob to assign this macro. Hold Shift for Bipolar");
		m.fuente.alTocar = [this, i] { m_capa.enfocar(mod::Mac1 + i); };
		m_capa.conectar(m.fuente);
		for(auto* q : std::initializer_list<juce::Component*>{&m.perilla, &m.nombre, &m.valor, &m.fuente})
			addAndMakeVisible(q);
	}
	for(int i = 0; i < 8; ++i)
	{
		const int fila = i < 4 ? 0 : i < 6 ? 1 : 2, k = i < 4 ? i : i % 2;
		const float y = 9 + 38.4f * float(fila);
		auto& f = *(fuentes[size_t(i)] = std::make_unique<Fuente>(mod::Lfo1 + i, juce::String(k + 1)));
		f.poner(fila ? Rect(350 + float(k) * 61, y, 57, 33) : Rect(350 + float(k) * 30.5f, y, 26.5f, 33));
		f.setTitle(modula::nombre(f.cual, m_mod));
		f.setTooltip("Click to see it, drag it onto a knob to assign. Hold Shift for Bipolar");
		f.alTocar = [this, &f] { elegir(f.cual); };
		m_capa.conectar(f);
		addAndMakeVisible(f);
	}
	constexpr struct { int cual; const char *n, *t; } Toque[] = {{mod::Random, "Random", "A new random value for every note"}, {mod::Velocity, "Velocity", "How hard you play"}, {mod::Keyboard, "Keyboard", "Follows the pitch: C5 is the middle"},
		{mod::Aftertouch, "Aftertouch", "How hard you press after playing. Your keyboard has to send it"}};
	for(int i = 0; i < 4; ++i)
	{
		auto& f = *(toque[size_t(i)] = std::make_unique<Fuente>(Toque[i].cual, Toque[i].n, true));
		f.poner({480 + float(i % 2) * 63, 9 + float(i / 2) * 57.4f, 59, 52.4f});
		f.setTitle(Toque[i].n);
		f.setTooltip(Toque[i].t + juce::String(". Drag it onto a knob. Hold Shift for Bipolar"));
		f.alTocar = [this, &f] { m_capa.enfocar(f.cual); };
		m_capa.conectar(f);
		addAndMakeVisible(f);
	}

	dibujo.setBounds(VDibujo.reduced(4).toNearestInt());
	dibujo.pintar = [this](Graphics& g, Rect r) { dibujar(g, r); };
	dibujo.alTocar = [this](Punto) { if((lfo() || env()) && alAbrirForma) alAbrirForma(); };
	dibujo.sobreAlgo = [this](Punto) { return lfo() || env(); };
	titulo.setBounds(828, 9, 160, 30);
	titulo.setInterceptsMouseClicks(false, false);
	titulo.pintar = [this](Graphics& g, Rect r) { escribir(g, "Envelope " + juce::String(indice() + 1), r, Media, 17, Claro, juce::Justification::centredLeft); };
	antes.poner({828, 10, 26, 28});
	forma.poner({858, 10, 84, 28});
	despues.poner({946, 10, 26, 28});
	modo.poner({982, 10, 74, 28});
	sync.poner({1060, 10, 74, 28});
	antes.onClick = [this] { girar(-1); };
	despues.onClick = [this] { girar(1); };
	forma.onClick = [this] { if(!lfo()) girar(1); else if(alAbrirForma) alAbrirForma(); };
	modo.onClick = [this] { auto& q = *m_p.modulos.lfo[size_t(indice())].modo; cambiar(q, float((q.getIndex() + 1) % 3)); };
	modo.setTooltip("Free: never stops. Trigger: restarts with each note. One shot: runs once per note");
	sync.onClick = [this] {
		auto& q = lfo() ? *m_p.modulos.lfo[size_t(indice())].sync : *m_p.modulos.rnd[size_t(indice())].sync;
		cambiar(q, q.get() ? 0.f : 1.f);
	};
	sync.setTooltip("Follow the tempo of your project");
	for(int i = 0; i < 6; ++i)
	{
		auto& q = perillas[size_t(i)] = std::make_unique<Perilla>("-", Ambar, 42.f, 13.5f);
		q->ligar(*m_p.modulos.lfo[0].rate);
		paso(*q);
		addAndMakeVisible(*q);
	}
	compas.ancho = 42;
	compas.letra = 13.5f;
	compas.agranda = 1.3f;
	compas.rotulo = "Rate";
	compas.color(Ambar);
	compas.efecto = [] { return int(fx::Chorus); };	// como en los efectos de onda: más es más rápido
	compas.ligar(*m_p.modulos.lfo[0].div);
	paso(compas);

	caja(nombre, 15, Colour(0xff1b1714), Claro);
	nombre.setFont(letra(Media, 16));
	nombre.setIndents(4, 0);
	nombre.setTitle("Macro name");
	nombre.setInputRestrictions(modula::LargoNombre);
	nombre.onReturnKey = [this] { dejarDeNombrar(true); };
	nombre.onEscapeKey = [this] { dejarDeNombrar(false); };
	nombre.onFocusLost = [this] { dejarDeNombrar(true); };

	for(auto* q : std::initializer_list<juce::Component*>{&dibujo, &estela, &cursor, &titulo, &antes, &forma, &despues, &modo, &sync, &compas})
		addAndMakeVisible(q);
	addChildComponent(nombre);
	ligar();
}

void PlacaMod::fondo(Graphics& g, const Punto o)
{
	const char* N[] = {"LFO", "ENV", "RND"};
	for(int i = 0; i < 3; ++i)
		escribir(g, N[i], Rect(320, 9 + 38.4f * float(i), 36, 33) + o, Media, 15, Claro, juce::Justification::centredLeft);
	for(const float x : {308.f, 613.f})	// macros, fuentes y ajustes: un surco entre cada grupo
	{
		g.setColour(juce::Colours::black.withAlpha(.5f));
		g.fillRect(o.x + x - 1, o.y + 10, 1.5f, float(Alto) - 20);
		g.setColour(juce::Colours::white.withAlpha(.14f));
		g.fillRect(o.x + x + .5f, o.y + 10, 1.f, float(Alto) - 20);
	}
	vidrio(g, VDibujo + o);
}

void PlacaMod::cambiar(juce::RangedAudioParameter& q, const float v)
{
	m_p.empezarCambio();
	q.beginChangeGesture();
	q.setValueNotifyingHost(q.convertTo0to1(v));
	q.endChangeGesture();
	m_p.terminarCambio();
	tic();
}

void PlacaMod::elegir(const int f)
{
	m_cual = f;
	m_capa.enfocar(f);
	ligar();
	if(alElegir) alElegir();
}

void PlacaMod::ligar()
{
	const size_t i = size_t(indice());
	const auto poner = [&](std::initializer_list<std::pair<const char*, juce::RangedAudioParameter*>> l) {
		size_t k = 0;
		for(const auto& [rotulo, q] : l)
		{
			perillas[k]->rotulo(rotulo);
			perillas[k++]->ligar(*q);
		}
		for(size_t n = 0; n < perillas.size(); ++n)
			perillas[n]->setVisible(n < k);
		const float paso = k > 5 ? 51.f : 61.5f, desde = k > 5 ? 853.5f : 860.f;	// seis entran justas, a lo ancho de los botones de arriba
		for(size_t n = 0; n < k; ++n)
		{
			perillas[n]->ancho = std::min(paso, 60.f);
			perillas[n]->poner({desde + paso * float(n), 48});
		}
		compas.setBounds(perillas[0]->getBounds());
	};
	const auto& m = m_p.modulos;
	if(lfo())
		poner({{"Rate", m.lfo[i].rate}, {"Phase", m.lfo[i].fase}, {"Delay", m.lfo[i].dem}, {"Fade in", m.lfo[i].ent}, {"Smooth", m.lfo[i].sua}, {"Amount", m.lfo[i].cant}});
	else if(env())
		poner({{"Delay", m.env[i].p[0]}, {"Attack", m.env[i].p[1]}, {"Decay", m.env[i].p[2]}, {"Sustain", m.env[i].p[3]}, {"Release", m.env[i].p[4]}});
	else
		poner({{"Rate", m.rnd[i].rate}, {"Delay", m.rnd[i].dem}, {"Fade in", m.rnd[i].ent}, {"Smooth", m.rnd[i].sua}});
	if(!env())
	{
		compas.ligar(lfo() ? *m.lfo[i].div : *m.rnd[i].div);
		compas.mueve = (lfo() ? m.lfo[i].rate : m.rnd[i].rate)->paramID;
	}
	titulo.setVisible(env());
	modo.setVisible(lfo());
	for(auto* b : {&antes, &forma, &despues, &sync})
		b->setVisible(!env());
	forma.setTooltip(lfo() ? "Draw the shape" : "Next type");
	dibujo.setTooltip(lfo() || env() ? "Click to edit it in full size" : "");
	estela.cortar();
	cursor.setVisible(lfo() && isVisible());
	titulo.repaint();
	dibujo.repaint();
	refrescar();
}

void PlacaMod::girar(const int d)
{
	if(!lfo())
	{
		auto& q = *m_p.modulos.rnd[size_t(indice())].tipo;
		return cambiar(q, float((q.getIndex() + d + 4) % 4));
	}
	auto m = m_p.modulacion();
	auto& f = m.formas[size_t(indice())];
	std::vector<mod::Forma> todas;	// en el orden de la lista
	for(int i = 0; i < modula::Formas; ++i)
		todas.push_back(modula::forma(i));
	for(const auto& x : modula::formasFabrica())
		todas.push_back(x.forma);
	for(const auto& x : m_p.formasMias)
		todas.push_back(x.forma);
	const auto es = std::find(todas.begin(), todas.end(), f);
	const int n = int(todas.size()), va = ((es == todas.end() ? 0 : int(es - todas.begin())) + d + n) % n;
	f = todas[size_t(va)];
	m_p.empezarCambio();
	m_p.modulacion(std::move(m));
	m_p.terminarCambio();
	refrescar();
}

void PlacaMod::refrescar()
{
	m_mod = m_p.modulacion();
	for(int i = 0; i < mod::Macros; ++i)
	{
		auto& m = *macros[size_t(i)];
		m.nombre.mostrar(m_mod.nombres[size_t(i)]);
		m.fuente.setTitle("Assign " + m_mod.nombres[size_t(i)]);
		m.fuente.mostrar(false, m_capa.usada(mod::Mac1 + i));
	}
	for(auto& f : fuentes)
		f->mostrar(f->cual == m_cual, m_capa.usada(f->cual));
	for(auto& f : toque)
		f->mostrar(false, m_capa.usada(f->cual));
	tic();
}

void PlacaMod::tic()
{
	const size_t i = size_t(indice());
	const auto& m = m_p.modulos;
	for(size_t k = 0; k < macros.size(); ++k)
		macros[k]->valor.mostrar({juce::roundToInt(m.mac[k]->get())});
	std::vector<int> clave{m_cual};
	const auto anotar = [&](float v) { clave.push_back(juce::roundToInt(v * 1000)); };
	const Rect r = dibujo.getBounds().toFloat().reduced(0, 6);
	if(lfo())
	{
		const auto& f = m_mod.formas[i];
		clave.push_back(f.redonda);
		for(int k = 0; k < f.n; ++k)
			for(const float v : {f.p[size_t(k)].x, f.p[size_t(k)].y, f.p[size_t(k)].curva})
				anotar(v);
		forma.setButtonText(m_p.nombreForma(f));
		modo.setButtonText(modula::nombreModo(m.lfo[i].modo->getIndex()));
		const float x = float(m_p.donde(m_cual));
		const auto& cant = *m.lfo[i].cant;
		const float v = m_capa.vivo(cant.paramID);
		m_cantidad = v < 0 ? cant.get() / 100 : v;
		clave.push_back(juce::roundToInt(m_cantidad * 200));	// de a medio píxel: menos no se ve
		cursor.setVisible(isVisible());	// escondida también se refresca
		cursor.ir({r.getX() + x * r.getWidth(), r.getBottom() - mod::curva(f, x) * m_cantidad * r.getHeight()});
		if(isVisible())
			estela.ir(x, m_p.vueltas(int(i)), dibujo.getBounds().toFloat(), r, f, m_cantidad);
		else
			estela.cortar();
	}
	else if(env())
	{
		const auto a = leerEnv(m_p, int(i));
		const auto& dobla = m_mod.dobleces[i];
		for(const float v : {a.delay, a.a, a.d, a.s, a.r, dobla.a, dobla.d, dobla.r})
			anotar(v);
		const double d = m_p.donde(m_cual);
		cursor.setVisible(d >= 0 && isVisible());
		if(d >= 0)
		{
			const float x = lugarEnv(a, d);
			cursor.ir({r.getX() + x * r.getWidth(), r.getBottom() - alturaEnv(a, m_mod.dobleces[i], x) * r.getHeight()});
		}
	}
	else
	{
		forma.setButtonText(modula::nombreAzar(m.rnd[i].tipo->getIndex()));
		clave.push_back(m.rnd[i].tipo->getIndex());
		anotar(m.rnd[i].sua->get());
		if(const double d = m_p.donde(m_cual); d != m_fase)
		{
			m_fase = d;
			dibujo.repaint();
		}
	}
	dibujo.mostrar(std::move(clave));
	const bool conSync = !env() && (lfo() ? m.lfo[i].sync : m.rnd[i].sync)->get();
	sync.setToggleState(conSync, juce::dontSendNotification);
	compas.setVisible(conSync);
	perillas[0]->setVisible(!conSync);
}

void PlacaMod::dibujar(Graphics& g, const Rect v) const
{
	const auto r = v.reduced(0, 6);
	const int i = indice();
	if(lfo())
	{
		const auto onda = linea(r, 364, [&](float x) { return mod::curva(m_mod.formas[size_t(i)], x); });
		if(m_cantidad < .995f)	// la forma entera, apenas marcada
			piezas::curva(g, onda, v, Ambar.withAlpha(.25f), false, 1.5f);
		auto baja = onda;	// la onda, con la altura que le da Amount
		baja.applyTransform(juce::AffineTransform::scale(1, m_cantidad, 0, r.getBottom()));
		trazar(g, baja, v, 2, true, Ambar.withAlpha(.72f));	// un poco más apagada que la estela
	}
	else if(env())
	{
		const auto a = leerEnv(m_p, i);
		sueltaLaTecla(g, tramosEnv(a)[3] * v.getWidth(), v);
		trazar(g, linea(r, 364, [&](float x) { return alturaEnv(a, m_mod.dobleces[size_t(i)], x); }), v, 2);
	}
	else	// las últimas seis vueltas; el valor de ahora, a la derecha
	{
		const auto& q = m_p.modulos.rnd[size_t(i)];
		const auto valor = [&](float x) { return mod::azar(q.tipo->getIndex(), m_fase - 6 + 6 * double(x), q.sua->get(), uint32_t(i)); };
		const auto s = r.withTrimmedRight(10);
		trazar(g, linea(s, 240, valor), v, 2, false);
		g.setColour(juce::Colours::white);
		g.fillPath(piezas::circulo({s.getRight(), s.getBottom() - valor(1) * s.getHeight()}, 4));
	}
	piezas::reflejo(g, v, true);
}

// ---- El nombre de un macro -------------------------------------------------

void PlacaMod::nombrar(const int i)
{
	dejarDeNombrar(true);
	m_nombra = i;
	m_capa.enfocar(mod::Mac1 + i);
	nombre.setBounds(macros[size_t(i)]->nombre.getBounds());
	macros[size_t(i)]->nombre.setVisible(false);
	nombre.setText(m_mod.nombres[size_t(i)], false);
	nombre.setVisible(true);
	nombre.selectAll();
	nombre.grabKeyboardFocus();
}

void PlacaMod::dejarDeNombrar(const bool guarda)
{
	if(m_nombra < 0)
		return;
	const int i = std::exchange(m_nombra, -1);
	auto n = nombre.getText().trim().substring(0, modula::LargoNombre);
	if(n.isEmpty())	// sin nombre, vuelve al suyo
		n = Modulacion().nombres[size_t(i)];
	if(const auto c = n[0]; c >= 0xe0 && c <= 0xfe && c != 0xf7)	// ñ y acentos: JUCE sólo cambia de la a a la z
		n = juce::String::charToString(c - 32) + n.substring(1);
	else
		n = n.substring(0, 1).toUpperCase() + n.substring(1);
	macros[size_t(i)]->nombre.setVisible(true);
	nombre.setVisible(false);
	if(guarda && n != m_mod.nombres[size_t(i)])
	{
		auto m = m_p.modulacion();
		m.nombres[size_t(i)] = n;
		m_p.empezarCambio();
		m_p.modulacion(std::move(m));
		m_p.terminarCambio();
		refrescar();
	}
	if(alSoltarTeclado) alSoltarTeclado();
}

// ---- El lienzo -------------------------------------------------------------

Lienzo::Lienzo(Procesador& p) : m_p(p)
{
	setTitle("Shape editor");
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	setBufferedToImage(true);
}

mod::AjusteEnv Lienzo::ajuste() const { return leerEnv(m_p, m_cual == mod::Env2); }

void Lienzo::mostrar(const int fuente, const int grilla, const int pincel)
{
	m_cual = fuente;
	m_grilla = grilla;
	m_pincel = grilla ? pincel : -1;
	m_sobre = -1;
	refrescar();
	repaint();
}

void Lienzo::refrescar()
{
	if(env())
	{
		if(const auto d = m_p.modulacion().dobleces[size_t(m_cual - mod::Env1)]; !(d == m_d))
		{
			m_d = d;
			repaint();
		}
		if(const auto a = ajuste(); a.delay != m_e.delay || a.a != m_e.a || a.d != m_e.d || a.s != m_e.s || a.r != m_e.r)
		{
			m_e = a;
			repaint();
		}
	}
	else if(m_cual <= mod::Lfo4)
		if(const auto f = m_p.modulacion().formas[size_t(m_cual - mod::Lfo1)]; !(f == m_f))
		{
			m_f = f;
			repaint();
		}
}

Punto Lienzo::en(const float x, const float y) const { return {14 + x * float(getWidth() - 28), float(getHeight()) - 14 - y * float(getHeight() - 28)}; }

Punto Lienzo::medio(const int i) const
{
	if(env())
	{
		const auto t = tramosEnv(m_e);
		const float s = m_e.s / 100, x = i == 0 ? (t[0] + t[1]) / 2 : i == 1 ? (t[1] + t[2]) / 2 : (t[3] + t[4]) / 2;
		if((i == 1 ? 1 - s : i == 2 ? s : 1) < .04f)	// plano: no hay qué doblar
			return {-1, -1};
		return en(x, alturaEnv(m_e, m_d, x));
	}
	const auto &a = m_f.p[size_t(i)], &b = m_f.p[size_t(i + 1)];
	if(b.x - a.x < .03f || a.y == b.y)
		return {-1, -1};
	const float x = (a.x + b.x) / 2;
	return en(x, mod::curva(m_f, x));
}

std::array<Punto, 4> Lienzo::asas() const
{
	const auto t = tramosEnv(m_e);
	return {en(t[0], 0), en(t[1], 1), en(t[2], m_e.s / 100), en(t[4], 0)};
}

Lienzo::Agarre Lienzo::cual(const Punto p) const
{
	Agarre r;
	float cerca = 15;
	const auto mirar = [&](Punto q, int punto, int medio) {
		if(const float d = q.getDistanceFrom(p); d < cerca)
		{
			cerca = d;
			r = {punto, medio};
		}
	};
	if(env())
	{
		const auto a = asas();
		for(int i = 0; i < 4; ++i)
			mirar(a[size_t(i)], i, -1);
		cerca = r.hay() ? 0.f : 13.f;
		for(int i = 0; i < 3; ++i)
			if(const auto q = medio(i); q.x >= 0)
				mirar(q, -1, i);
		return r;
	}
	for(int i = m_f.n; i-- > 0;)	// de dos encimados, el de arriba es el último
		mirar(en(m_f.p[size_t(i)].x, m_f.p[size_t(i)].y), i, -1);
	if(r.hay())
		return r;
	cerca = 13;
	for(int i = 0; i + 1 < m_f.n; ++i)
		if(const auto q = medio(i); q.x >= 0)
			mirar(q, -1, i);
	return r;
}

void Lienzo::poner(const mod::Forma& f)
{
	auto m = m_p.modulacion();
	m.formas[size_t(m_cual - mod::Lfo1)] = f;
	m_p.modulacion(std::move(m));
	m_f = f;
	repaint();
}

void Lienzo::doblar(const int tramo, const float c)
{
	auto m = m_p.modulacion();
	auto& d = m.dobleces[size_t(m_cual - mod::Env1)];
	(tramo == 0 ? d.a : tramo == 1 ? d.d : d.r) = c;
	m_p.modulacion(std::move(m));
	refrescar();
}

int Lienzo::casilla(const Punto p) const { return juce::jlimit(0, m_grilla - 1, int(std::floor((p.x - 14) / float(getWidth() - 28) * float(m_grilla)))); }

void Lienzo::sobre(const int c)
{
	if(c == m_sobre)
		return;
	for(const int i : {std::exchange(m_sobre, c), c})
		if(i >= 0 && m_grilla)
		{
			const float w = float(getWidth() - 28) / float(m_grilla);
			repaint(Rect(14 + float(i) * w, 0, w, float(getHeight())).getSmallestIntegerContainer());
		}
}

void Lienzo::pasar(const Punto p)
{
	const int i = casilla(p);
	float y = juce::jlimit(0.f, 1.f, (float(getHeight()) - 14 - p.y) / float(getHeight() - 28));
	if(const float gy = std::round(y * 4) / 4; std::abs(gy - y) < .015f)
		y = gy;
	auto f = m_f;
	const int va = i > m_ultima ? 1 : -1;
	for(int k = m_ultima < 0 || m_ultima == i ? i : m_ultima + va; ; k += va)
	{
		mod::pintar(f, k, m_grilla, y, mod::Figura(m_pincel));
		if(k == i)
			break;
	}
	m_ultima = i;
	sobre(i);
	if(!(f == m_f))
		poner(f);
}

void Lienzo::mouseMove(const juce::MouseEvent& e)
{
	if(pinta())
	{
		setMouseCursor(juce::MouseCursor::CrosshairCursor);
		return sobre(casilla(e.position));
	}
	const auto a = cual(e.position);
	setMouseCursor(a.punto >= 0 ? juce::MouseCursor::UpDownLeftRightResizeCursor : a.medio >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void Lienzo::mouseDown(const juce::MouseEvent& e)
{
	refrescar();	// un deshacer pudo cambiarla recién
	m_cambia = e.mods.isLeftButtonDown();
	m_agarre = m_cambia && !pinta() ? cual(e.position) : Agarre{};
	if(!m_cambia)
		return;
	m_p.empezarCambio();
	if(pinta())
	{
		m_ultima = -1;
		return pasar(e.position);
	}
	if(env())
	{
		if(m_agarre.medio >= 0)
			m_c0 = mod::doblar(.5f, m_agarre.medio == 0 ? m_d.a : m_agarre.medio == 1 ? m_d.d : m_d.r);	// la altura de su mitad
		if(m_agarre.punto < 0)
			return;
		const auto& q = m_p.modulos.env[size_t(m_cual - mod::Env1)].p;
		const int k = m_agarre.punto == 3 ? 4 : m_agarre.punto;
		m_v0 = q[size_t(k)]->get();
		m_s0 = q[3]->get();
		q[size_t(k)]->beginChangeGesture();
		if(k == 2)
			q[3]->beginChangeGesture();
	}
	else if(m_agarre.medio >= 0)
		m_c0 = m_f.p[size_t(m_agarre.medio)].curva;
}

void Lienzo::mouseDrag(const juce::MouseEvent& e)
{
	if(m_cambia && pinta())
		return pasar(e.position);
	if(!m_cambia || !m_agarre.hay() || e.getNumberOfClicks() > 1)
		return;
	const float W = float(getWidth() - 28), H = float(getHeight() - 28);
	const auto d = e.position - e.mouseDownPosition;
	if(env() && m_agarre.medio >= 0)	// el puntito va con el mouse; cerca de la recta, se queda en la recta
	{
		const float s = m_e.s / 100, alto = m_agarre.medio == 0 ? 1 : m_agarre.medio == 1 ? 1 - s : s;
		const float c = mod::doblezPor(m_c0 - d.y / H / alto);
		return doblar(m_agarre.medio, std::abs(c) < .12f ? 0 : c);
	}
	if(env())
	{
		const auto& q = m_p.modulos.env[size_t(m_cual - mod::Env1)].p;
		const auto pone = [](juce::AudioParameterFloat& x, float v) {
			v = juce::jlimit(0.f, 100.f, std::round(v));
			if(v != x.get())
				x.setValueNotifyingHost(x.convertTo0to1(v));
		};
		const int k = m_agarre.punto == 3 ? 4 : m_agarre.punto;
		pone(*q[size_t(k)], m_v0 + d.x / W / Crece * 100);
		if(k == 2)
			pone(*q[3], m_s0 - d.y / H * 100);
		return refrescar();
	}
	auto f = m_f;
	if(m_agarre.medio >= 0)
	{
		auto& p = f.p[size_t(m_agarre.medio)];
		const float sube = f.p[size_t(m_agarre.medio + 1)].y > p.y ? -1.f : 1.f;
		p.curva = juce::jlimit(-12.f, 12.f, m_c0 - sube * d.y / 14);
		return poner(f);
	}
	const int i = m_agarre.punto;
	auto& p = f.p[size_t(i)];
	float x = juce::jlimit(0.f, 1.f, (e.position.x - 14) / W), y = juce::jlimit(0.f, 1.f, (float(getHeight()) - 14 - e.position.y) / H);
	if(m_grilla)
	{
		const float n = float(m_grilla), gx = std::round(x * n) / n, gy = std::round(y * 4) / 4;
		if(std::abs(gx - x) < .018f)
			x = gx;
		if(std::abs(gy - y) < .015f)
			y = gy;
	}
	if(i > 0 && i < f.n - 1)
		p.x = juce::jlimit(f.p[size_t(i - 1)].x, f.p[size_t(i + 1)].x, x);
	p.y = y;
	poner(f);
}

void Lienzo::mouseUp(const juce::MouseEvent&)
{
	if(!std::exchange(m_cambia, false))
		return;
	if(env() && m_agarre.punto >= 0)
	{
		const auto& q = m_p.modulos.env[size_t(m_cual - mod::Env1)].p;
		const int k = m_agarre.punto == 3 ? 4 : m_agarre.punto;
		q[size_t(k)]->endChangeGesture();
		if(k == 2)
			q[3]->endChangeGesture();
	}
	m_agarre = {};
	repaint();
	m_p.terminarCambio();
}

void Lienzo::mouseDoubleClick(const juce::MouseEvent& e)	// llega después de mouseUp: es otro cambio
{
	const auto agarre = cual(e.position);
	if(env() && agarre.medio >= 0 && e.mods.isLeftButtonDown())
	{
		m_p.empezarCambio();
		doblar(agarre.medio, 0);
		return m_p.terminarCambio();
	}
	if(env() || pinta() || !e.mods.isLeftButtonDown() || agarre.medio >= 0)
		return;
	auto f = m_f;
	if(const int i = agarre.punto; i >= 0)
	{
		if(i == 0 || i == f.n - 1)
			return;
		std::copy(f.p.begin() + i + 1, f.p.begin() + f.n, f.p.begin() + i);
		f.p[size_t(--f.n)] = {};
	}
	else
	{
		if(f.n >= mod::Puntos)
			return;
		float x = juce::jlimit(0.f, 1.f, (e.position.x - 14) / float(getWidth() - 28));
		const float y = juce::jlimit(0.f, 1.f, (float(getHeight()) - 14 - e.position.y) / float(getHeight() - 28));
		if(m_grilla)
			if(const float gx = std::round(x * float(m_grilla)) / float(m_grilla); std::abs(gx - x) < .018f)
				x = gx;
		int k = 1;
		while(k < f.n - 1 && f.p[size_t(k)].x <= x)
			++k;
		std::copy_backward(f.p.begin() + k, f.p.begin() + f.n, f.p.begin() + f.n + 1);
		f.p[size_t(k)] = {x, y, 0};
		++f.n;
	}
	m_p.empezarCambio();
	poner(f);
	m_p.terminarCambio();
}

void Lienzo::paint(Graphics& g)
{
	const auto v = getLocalBounds().toFloat();
	const float W = v.getWidth() - 28;
	if(pinta() && m_sobre >= 0)
	{
		g.setColour(Ambar.withAlpha(.1f));
		g.fillRect(14 + W * float(m_sobre) / float(m_grilla), 0.f, W / float(m_grilla), v.getHeight());
	}
	if(!env())
	{
		const int n = std::max(m_grilla, 4);
		for(int i = 1; i < n; ++i)
		{
			g.setColour(juce::Colours::white.withAlpha(i % (n / 4) ? .06f : .16f));
			g.fillRect(en(float(i) / float(n), 0).x, 0.f, 1.f, v.getHeight());
		}
	}
	for(int i = 0; i <= 4; ++i)
	{
		g.setColour(juce::Colours::white.withAlpha(i % 2 ? .06f : .14f));
		g.fillRect(0.f, en(0, float(i) / 4).y, v.getWidth(), 1.f);
	}
	const Rect r(14, 14, W, v.getHeight() - 28);
	const auto asa = [&](Punto p, bool agarrada) {
		g.setColour(agarrada ? Ambar : Oscuro);
		g.fillPath(piezas::circulo(p, 7));
		g.setColour(Ambar);
		g.strokePath(piezas::circulo(p, 7), juce::PathStrokeType(3));
	};
	if(env())
	{
		sueltaLaTecla(g, en(tramosEnv(m_e)[3], 0).x, v);
		trazar(g, linea(r, std::max(1, int(W)), [&](float x) { return alturaEnv(m_e, m_d, x); }), v, 3);
		g.setColour(Ambar);
		for(int i = 0; i < 3; ++i)
			if(const auto p = medio(i); p.x >= 0)
				g.fillPath(piezas::circulo(p, 4.5f));
		constexpr const char* N[] = {"Delay", "Attack", "Decay and sustain", "Release"};
		const auto a = asas();
		for(int i = 0; i < 4; ++i)
		{
			const auto p = a[size_t(i)];
			asa(p, i == m_agarre.punto);
			// donde no pasa la línea: Delay, a la izquierda; Attack, al costado; Decay, abajo si entra; Release, a la derecha
			const bool abajo = i == 2 && p.y < v.getBottom() - 50;
			const Rect donde = i == 0 ? Rect(p.x - 64, p.y - 30, 62, 18) : i == 1 ? Rect(p.x + 14, p.y - 8, 120, 18) : abajo ? Rect(p.x - 60, p.y + 12, 120, 18) : Rect(p.x - 4, p.y - 30, 120, 18);
			escribir(g, N[i], donde, Media, 15, Claro, i == 0 ? juce::Justification::centredRight : abajo ? juce::Justification::centred : juce::Justification::centredLeft);
		}
	}
	else
	{
		trazar(g, linea(r, std::max(1, int(W)), [&](float x) { return mod::curva(m_f, x); }), v, 3);
		g.setColour(Ambar);
		for(int i = 0; i + 1 < m_f.n && !pinta(); ++i)
			if(const auto p = medio(i); p.x >= 0)
				g.fillPath(piezas::circulo(p, 4.5f));
		for(int i = 0; i < m_f.n && !pinta(); ++i)
			asa(en(m_f.p[size_t(i)].x, m_f.p[size_t(i)].y), i == m_agarre.punto);
	}
	piezas::reflejo(g, v, true);
}

// ---- La forma en grande ----------------------------------------------------

static juce::Path dibujoPincel(const int i)	// 0, los puntos; después, cada mod::Figura
{
	juce::Path l, r;
	switch(i)
	{
	case 0: l.startNewSubPath(-7, 5); l.lineTo(7, -5); break;
	case 1 + mod::Escalon: l.startNewSubPath(-11, 6); l.lineTo(-11, -5); l.lineTo(11, -5); l.lineTo(11, 6); break;
	case 1 + mod::Sube: l.startNewSubPath(-11, 6); l.lineTo(11, -7); l.lineTo(11, 6); break;
	case 1 + mod::Baja: l.startNewSubPath(-11, 6); l.lineTo(-11, -7); l.lineTo(11, 6); break;
	default: l.startNewSubPath(-11, 6); l.lineTo(0, -7); l.lineTo(11, 6);
	}
	juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath(r, l);
	if(!i)
	{
		r.addEllipse(-10.5f, 1.5f, 7, 7);
		r.addEllipse(3.5f, -8.5f, 7, 7);
	}
	return r;
}

Grande::Grande(Procesador& p) : lienzo(p), m_p(p)
{
	setTitle("Shape");
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	volver.onClick = listo.onClick = [this] { if(alCerrar) alCerrar(); };
	for(int i = 0; i < modula::Formas; ++i)
	{
		auto& b = formas[size_t(i)] = std::make_unique<Boton>(Boton::Lleno, modula::nombreForma(i), Ambar);
		b->onClick = [this, i] { poner(modula::forma(i)); };
		lista.addAndMakeVisible(*b);
	}
	for(const auto& x : modula::formasFabrica())
	{
		fabrica.push_back(std::make_unique<Boton>(Boton::Lleno, x.nombre, Ambar));
		fabrica.back()->onClick = [this, &x] { poner(x.forma); };
		lista.addAndMakeVisible(*fabrica.back());
	}
	vista.setViewedComponent(&lista, false);
	vista.setScrollBarsShown(true, false);
	vista.setScrollBarThickness(12);
	vista.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, Colour(0xff8a7d70));
	for(auto* c : {static_cast<juce::Component*>(&vista), &lista})
	{
		c->setWantsKeyboardFocus(false);
		c->setMouseClickGrabsKeyboardFocus(false);
	}
	constexpr const char* N[] = {"Points", "Step", "Ramp up", "Ramp down", "Triangle"};
	for(int i = 0; i <= mod::Figuras; ++i)
	{
		auto& b = pinceles[size_t(i)] = std::make_unique<Boton>(Boton::Lleno, N[i], Ambar);
		b->icono = dibujoPincel(i);
		b->setTooltip(i ? juce::String("Brush: ") + N[i] : juce::String("Points: move and bend"));
		b->onClick = [this, i] {
			m_pincel = i - 1;
			if(i && !m_grilla)
				m_grilla = 16;
			mostrar(m_cual);
		};
		addAndMakeVisible(*b);
	}
	copiar.setTooltip("Copies the shape and all its settings");
	copiar.onClick = [this] { m_p.copiarLfo(m_cual - mod::Lfo1); refrescar(); };
	pegar.setTooltip("Replaces this LFO");
	pegar.onClick = [this] { m_p.pegarLfo(m_cual - mod::Lfo1); refrescar(); };
	guardar.setTooltip("Keeps this shape for any LFO and any project");
	guardar.onClick = [this] { nombrar(true); };
	caja(nombre, 15, Colour(0xff1b1714), Claro);
	nombre.setTextToShowWhenEmpty("My shape", Suave);
	nombre.setTitle("Shape name");
	nombre.setInputRestrictions(24);
	nombre.onReturnKey = [this] {
		const auto n = nombre.getText();
		nombrar(false);
		m_p.guardarForma(m_cual - mod::Lfo1, n);
		llenar();
		vista.setViewPosition(0, lista.getHeight());
		if(alGuardar) alGuardar();
	};
	nombre.onEscapeKey = cancelar.onClick = [this] { nombrar(false); };
	crear.onClick = [this] { nombre.onReturnKey(); };
	for(size_t i = 0; i < Grillas.size(); ++i)
	{
		const int n = Grillas[i];
		auto& b = grillas[i] = std::make_unique<Boton>(Boton::Lleno, n ? juce::String(n) : juce::String("Off"), Ambar);
		b->setTooltip("Grid");
		b->onClick = [this, n] {
			m_grilla = n;
			if(!n)
				m_pincel = -1;
			mostrar(m_cual);
		};
		addAndMakeVisible(*b);
	}
	redonda.setTooltip("Rounds every segment");
	redonda.onClick = [this] {
		auto f = m_mod.formas[size_t(m_cual - mod::Lfo1)];
		f.redonda = !f.redonda;
		poner(f);
	};
	for(auto* q : std::initializer_list<juce::Component*>{&volver, &listo, &redonda, &copiar, &pegar, &guardar, &vista, &lienzo, &cursor})
		addAndMakeVisible(q);
	for(auto* q : std::initializer_list<juce::Component*>{&nombre, &crear, &cancelar})
		addChildComponent(q);
	m_p.leerFormas();
	llenar();
}

void Grande::llenar()
{
	mias.clear();
	borrar.clear();
	for(size_t i = 0; i < m_p.formasMias.size(); ++i)
	{
		auto b = std::make_unique<Boton>(Boton::Lleno, m_p.formasMias[i].nombre(), Ambar);
		b->onClick = [this, i] { poner(m_p.formasMias[i].forma); };
		auto x = std::make_unique<Boton>(Boton::Lleno, juce::String(juce::CharPointer_UTF8("\xc3\x97")), Ambar);
		x->alto = 22;
		x->setTitle("Delete " + m_p.formasMias[i].nombre());
		x->setTooltip("Move this shape to the recycle bin");
		x->onClick = [this, i] {	// después: esto borra el propio botón
			juce::MessageManager::callAsync([este = juce::Component::SafePointer<Grande>(this), archivo = i < m_p.formasMias.size() ? m_p.formasMias[i].archivo : juce::File()] {
				if(!este)
					return;
				auto& l = este->m_p.formasMias;
				for(size_t k = 0; k < l.size(); ++k)
					if(l[k].archivo == archivo)
					{
						este->m_p.borrarForma(int(k));
						break;
					}
				este->llenar();
				if(este->alGuardar) este->alGuardar();
			});
		};
		lista.addAndMakeVisible(*b);
		lista.addAndMakeVisible(*x);
		mias.push_back(std::move(b));
		borrar.push_back(std::move(x));
	}
	resized();
	refrescar();
}

void Grande::nombrar(const bool si)
{
	const bool estaba = nombre.isVisible();
	for(auto* q : {&copiar, &pegar, &guardar})
		q->setVisible(!si && lfo());
	for(auto* q : std::initializer_list<juce::Component*>{&nombre, &crear, &cancelar})
		q->setVisible(si);
	if(si)
	{
		nombre.setText({}, false);
		nombre.grabKeyboardFocus();
	}
	else if(estaba && alSoltarTeclado)
		alSoltarTeclado();
}

void Grande::dejarDeNombrar() { nombrar(false); }

void Grande::poner(const mod::Forma& f)
{
	auto m = m_p.modulacion();
	m.formas[size_t(m_cual - mod::Lfo1)] = f;
	m_p.empezarCambio();
	m_p.modulacion(std::move(m));
	m_p.terminarCambio();
	refrescar();
}

void Grande::mostrar(const int f)
{
	const bool otra = f != m_cual;
	m_cual = f;
	if(otra || !lfo())
		nombrar(false);
	vista.setVisible(lfo());
	for(size_t i = 0; i < pinceles.size(); ++i)
	{
		pinceles[i]->setVisible(lfo());
		pinceles[i]->setToggleState(m_pincel == int(i) - 1, juce::dontSendNotification);
	}
	for(auto* q : {&copiar, &pegar, &guardar})
		q->setVisible(lfo() && !nombre.isVisible());
	for(size_t i = 0; i < grillas.size(); ++i)
	{
		grillas[i]->setVisible(lfo());
		grillas[i]->setToggleState(m_grilla == Grillas[i], juce::dontSendNotification);
	}
	redonda.setVisible(lfo());
	resized();
	lienzo.mostrar(f, m_grilla, m_pincel);
	refrescar();
	repaint();
}

void Grande::resized()
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	volver.poner({r.getX() + 18, r.getY() + 13, 84, 36});
	listo.poner({r.getRight() - 102, r.getY() + 13, 84, 36});
	m_lado = {r.getRight() - 228, r.getY() + 60, 210, r.getHeight() - 100};
	m_vidrio = Rect(r.getX() + 18, r.getY() + 60, r.getWidth() - 36 - (lfo() ? 228 : 0), r.getHeight() - 100);
	lienzo.setBounds(m_vidrio.reduced(4).toNearestInt());
	const float x = m_lado.getX(), y = m_lado.getY();
	guardar.poner({r.getRight() - 210, r.getY() + 13, 92, 36});
	pegar.poner({r.getRight() - 302, r.getY() + 13, 86, 36});
	copiar.poner({r.getRight() - 394, r.getY() + 13, 86, 36});
	cancelar.poner({r.getRight() - 190, r.getY() + 13, 72, 36});
	crear.poner({r.getRight() - 262, r.getY() + 13, 66, 36});
	nombre.setBounds(Rect(r.getRight() - 510, r.getY() + 13, 240, 36).toNearestInt());
	redonda.poner({x + 118, y - 2, 92, 28});
	for(int i = 0; i < 5; ++i)
	{
		pinceles[size_t(i)]->poner({x + float(i) * 42.5f, y + 32, 40, 32});
		grillas[size_t(i)]->poner({x + float(i) * 42.5f, y + 92, 40, 32});
	}
	m_lista = {x, y + 152, 210, m_lado.getHeight() - 152};
	vista.setBounds(m_lista.reduced(4).toNearestInt());
	const int deFabrica = (modula::Formas + 1) / 2, propias = deFabrica + (int(fabrica.size()) + 1) / 2, renglones = propias + int(mias.size());	// dónde empieza cada grupo
	const float alto = 8 + float(renglones) * 38, ancho = float(vista.getWidth()) - (alto > float(vista.getHeight()) ? 14.f : 0.f), mitad = (ancho - 14) / 2;
	lista.setSize(int(ancho), int(alto));
	for(int i = 0; i < modula::Formas; ++i)
		formas[size_t(i)]->poner({5 + float(i % 2) * (mitad + 4), 5 + float(i / 2) * 38, mitad, 34});
	for(int i = 0; i < int(fabrica.size()); ++i)
		fabrica[size_t(i)]->poner({5 + float(i % 2) * (mitad + 4), 5 + float(deFabrica + i / 2) * 38, mitad, 34});
	for(size_t i = 0; i < mias.size(); ++i)
	{
		const float a = 5 + float(size_t(propias) + i) * 38;
		mias[i]->poner({5, a, ancho - 48, 34});
		borrar[i]->poner({ancho - 39, a, 34, 34});
	}
}

void Grande::refrescar()
{
	m_mod = m_p.modulacion();
	lienzo.refrescar();
	if(!lfo())
		return;
	const auto& f = m_mod.formas[size_t(m_cual - mod::Lfo1)];
	for(int i = 0; i < modula::Formas; ++i)
		formas[size_t(i)]->setToggleState(modula::cual(f) == i, juce::dontSendNotification);
	for(size_t i = 0; i < fabrica.size(); ++i)
		fabrica[i]->setToggleState(modula::formasFabrica()[i].forma == f, juce::dontSendNotification);
	for(size_t i = 0; i < mias.size() && i < m_p.formasMias.size(); ++i)
		mias[i]->setToggleState(m_p.formasMias[i].forma == f, juce::dontSendNotification);
	pegar.setEnabled(m_p.hayLfoCopiado());
	redonda.setToggleState(f.redonda, juce::dontSendNotification);
}

void Grande::tic()
{
	if(!isVisible())
		return;
	lienzo.refrescar();
	const auto o = lienzo.getPosition().toFloat();
	const double d = m_p.donde(m_cual);
	cursor.setVisible(d >= 0);
	if(d < 0)
		return;
	if(lfo())
		return cursor.ir(o + lienzo.en(float(d), mod::curva(m_mod.formas[size_t(m_cual - mod::Lfo1)], float(d))));
	const auto a = leerEnv(m_p, m_cual - mod::Env1);
	const float x = lugarEnv(a, d);
	cursor.ir(o + lienzo.en(x, alturaEnv(a, m_mod.dobleces[size_t(m_cual - mod::Env1)], x)));
}

void Grande::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	const auto izq = juce::Justification::centredLeft;
	piezas::placa(g, r, 6, Placa);
	escribir(g, modula::nombre(m_cual, m_mod) + " shape", {r.getX() + 120, r.getY() + 13, 300, 36}, Gruesa, 28, Ambar, izq);
	vidrio(g, m_vidrio);
	if(lfo())
	{
		escribir(g, "Draw", m_lado.withHeight(24), Media, 16, Suave, izq);
		escribir(g, "Grid", m_lado.withHeight(20).translated(0, 69), Media, 16, Suave, izq);
		escribir(g, "Shapes", m_lado.withHeight(20).translated(0, 129), Media, 16, Suave, izq);
		vidrio(g, m_lista);
	}
	escribir(g, lfo() && m_pincel >= 0 ? "Click or drag across the grid to paint. The height sets the level." : lfo() ? "Double-click to add or remove a point. Drag the small dots to bend the line." : "Drag the points to set each stage. Drag the small dots to bend the line, double-click one to make it straight. The dashed line is where you let go of the key.",
		{r.getX() + 20, r.getBottom() - 32, r.getWidth() - 40, 22}, Texto, 15, Suave, izq);
}
}
