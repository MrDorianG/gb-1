#include "matriz.h"

#include <algorithm>
#include <cmath>

namespace panel
{
namespace
{
constexpr auto AlaIzq = juce::Justification::centredLeft;

juce::String nombreFuente(const int f, const Modulacion& m) { return f == mod::Random ? juce::String("Random (note)") : modula::nombre(f, m); }

bool repetida(const Modulacion& m, const int fila, const int fuente, const juce::String& destino)
{
	for(int i = 0; i < int(m.filas.size()); ++i)
		if(const auto& f = m.filas[size_t(i)]; i != fila && f.fuente >= 0 && f.fuente == fuente && f.destino.isNotEmpty() && f.destino == destino)
			return true;
	return false;
}

void boton(Graphics& g, Rect r, const juce::String& texto, const bool hundido, const bool encima, const bool conLuz = false)
{
	piezas::tecla(g, piezas::redondeado(r, 4), estilo(Claro), encima, hundido);
	if(hundido)
		r.translate(0, 1);
	if(conLuz)
	{
		const float x = r.getCentreX() - (letra(Media, 15).getStringWidthFloat(texto) + 20) / 2;
		piezas::luz(g, {x + 5, r.getCentreY()}, 5, hundido, Ambar);
		return escribir(g, texto, r.withLeft(x + 18), Media, 15, Claro, AlaIzq);
	}
	escribir(g, texto, r, Media, 15, Claro);
}

// El campo hundido que abre una lista
void campo(Graphics& g, const Rect r, const juce::String& texto, const Colour c, const bool activo)
{
	g.setColour(juce::Colours::white.withAlpha(.15f));
	g.fillRoundedRectangle(r.translated(0, 1), 4);
	g.setColour(Colour(activo ? 0xff2f2823 : 0xff1f1a17));
	g.fillRoundedRectangle(r, 4);
	g.setGradientFill({juce::Colours::black.withAlpha(.5f), 0, r.getY(), juce::Colours::transparentBlack, 0, r.getY() + 6, false});
	g.fillRoundedRectangle(r, 4);
	g.setColour(activo ? Ambar.withAlpha(.5f) : Colour(0xff14100e));
	g.drawRoundedRectangle(r.reduced(.5f), 4, 1);
	escribir(g, texto, r.withTrimmedLeft(11).withTrimmedRight(26), Media, 16, c, AlaIzq);
	const Punto p(r.getRight() - 15, r.getCentreY());
	juce::Path v;
	v.addTriangle(p + Punto(-4.5f, -2.5f), p + Punto(4.5f, -2.5f), p + Punto(0, 3));
	g.setColour(Suave);
	g.fillPath(v);
}
}

// ---- Renglones -------------------------------------------------------------

Renglones::Renglones(Procesador& p) : m_p(p)
{
	setTitle("Modulations");
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
}

void Renglones::refrescar()
{
	auto m = m_p.modulacion();
	std::map<juce::String, juce::String> nombres;
	for(const auto& g : m_p.destinos())
		for(const auto& u : g.uno)
			nombres[u.id] = g.largo + ": " + u.nombre;
	std::vector<juce::String> d;
	for(const auto& f : m.filas)
		d.push_back(nombres[f.destino]);
	if(m == m_mod && d == m_destinos)
		return;
	m_mod = std::move(m);
	m_destinos = std::move(d);
	if(m_agarrada.fila >= int(m_mod.filas.size()))
		m_agarrada = {};
	repaint();
}

Rect Renglones::lugar(const Celda c) const
{
	const float y = float(c.fila * Alto), w = float(getWidth());
	switch(c.parte)
	{
	case DeFuente: return {10, y + 5, 180, 34};
	case Cantidad: return {200, y + 2, 98, 40};
	case Bipolar: return {304, y + 6, 92, 32};
	case DeDestino: return {408, y + 5, 262, 34};
	case Muda: return {w - 188, y + 6, 84, 32};
	case Quita: return {w - 94, y + 6, 84, 32};
	case Nueva: return {10, float(m_mod.filas.size()) * Alto + 9, 180, 34};
	default: return {};
	}
}

Renglones::Celda Renglones::en(const Punto p) const
{
	const int n = int(m_mod.filas.size()), i = int(std::floor(p.y / Alto));
	if(i >= 0 && i < n)
		for(const auto q : {DeFuente, Cantidad, Bipolar, DeDestino, Muda, Quita})
			if(lugar({i, q}).contains(p))
				return {i, q};
	if(lugar({n, Nueva}).contains(p) && n < mod::Conexiones)
		return {n, Nueva};
	return {};
}

void Renglones::cambiar(const std::function<void(Modulacion&)>& f)
{
	auto m = m_p.modulacion();
	f(m);
	m_p.empezarCambio();
	m_p.modulacion(std::move(m));
	m_p.terminarCambio();
	if(alCambiar) alCambiar();
}

void Renglones::mouseMove(const juce::MouseEvent& e)
{
	const auto c = en(e.position);
	if(c == m_sobre)
		return;
	repintar(m_sobre.fila);
	m_sobre = c;
	repintar(c.fila);
}

void Renglones::mouseExit(const juce::MouseEvent&)
{
	repintar(std::exchange(m_sobre, {}).fila);
}

void Renglones::mouseDown(const juce::MouseEvent& e)
{
	m_agarrada = e.mods.isLeftButtonDown() ? en(e.position) : Celda{};
	m_estaba = m_abierta;	// el mismo clic la cierra; al soltar, no hay que abrirla de nuevo
	if(m_agarrada.parte == Cantidad)
	{
		m_inicio = m_mod.filas[size_t(m_agarrada.fila)].cantidad;
		m_tira.empezar(e);
		m_p.empezarCambio();
	}
	repintar(m_agarrada.fila);
}

void Renglones::mouseDrag(const juce::MouseEvent& e)
{
	if(m_agarrada.parte != Cantidad || e.getNumberOfClicks() > 1)
		return;
	auto m = m_p.modulacion();
	if(m_agarrada.fila >= int(m.filas.size()))
		return;
	m_inicio = juce::jlimit(-1.f, 1.f, m_inicio + m_tira.subio(e) / 120);
	auto& f = m.filas[size_t(m_agarrada.fila)];
	f.cantidad = f.redondeada(m_inicio);
	m_p.modulacion(std::move(m));
	refrescar();
}

void Renglones::mouseUp(const juce::MouseEvent& e)
{
	const auto c = std::exchange(m_agarrada, {});
	repintar(c.fila);
	if(c.parte == Cantidad)
	{
		m_tira.soltar(e);
		return m_p.terminarCambio();
	}
	if(c.parte == Nada || !(en(e.position) == c))
		return;
	const size_t i = size_t(c.fila);
	switch(c.parte)
	{
	case DeFuente:
	case DeDestino:
		if(alAbrir) alAbrir(c == m_estaba ? Celda{} : c);
		break;
	case Bipolar: cambiar([i](Modulacion& m) { m.filas[i].bipolar = !m.filas[i].bipolar; }); break;
	case Muda: cambiar([i](Modulacion& m) { m.filas[i].muda = !m.filas[i].muda; }); break;
	case Quita: cambiar([i](Modulacion& m) { m.filas.erase(m.filas.begin() + int(i)); }); break;
	case Nueva:
		if(alCrear) alCrear();
		break;
	default: break;
	}
}

void Renglones::mouseDoubleClick(const juce::MouseEvent& e)	// llega después de mouseUp
{
	if(const auto c = en(e.position); c.parte == Cantidad && e.mods.isLeftButtonDown())
		cambiar([&](Modulacion& m) { auto& f = m.filas[size_t(c.fila)]; f.cantidad = f.inicial(); });
}

juce::String Renglones::getTooltip()
{
	switch(en(getMouseXYRelative().toFloat()).parte)
	{
	case Cantidad: return "Amount. Double-click for the initial value";
	case Bipolar: return "On: moves to both sides of the knob. Off: only from the knob onwards";
	case Muda: return "Silences this modulation without losing it";
	default: return {};
	}
}

void Renglones::paint(Graphics& g)
{
	const auto clip = g.getClipBounds();
	const int n = int(m_mod.filas.size());
	const auto encima = [this](Celda c) { return c == m_sobre; };
	const auto apretada = [this](Celda c) { return c == m_agarrada; };
	for(int i = std::max(0, clip.getY() / Alto); i < n && i * Alto < clip.getBottom(); ++i)
	{
		const auto& f = m_mod.filas[size_t(i)];
		const Rect todo(0, float(i * Alto), float(getWidth()), float(Alto));
		if(m_abierta.fila == i)
		{
			g.setColour(Ambar.withAlpha(.11f));
			g.fillRect(todo);
		}
		g.setColour(juce::Colours::white.withAlpha(.11f));
		g.fillRect(todo.withTop(todo.getBottom() - 1));
		{
			const Graphics::ScopedSaveState guarda(g);
			if(f.muda)	// todo apagado, salvo Mute y Remove
			{
				g.reduceClipRegion(todo.withRight(lugar({i, Muda}).getX() - 8).getSmallestIntegerContainer());
				g.beginTransparencyLayer(.38f);
			}
			const Celda a{i, DeFuente}, d{i, DeDestino}, b{i, Bipolar}, q{i, Cantidad};
			campo(g, lugar(a), f.fuente < 0 ? "Choose source" : nombreFuente(f.fuente, m_mod), f.fuente < 0 ? Colour(0xffb9afa3) : Ambar, encima(a) || m_abierta == a);
			campo(g, lugar(d), f.destino.isEmpty() ? "Choose destination" : m_destinos[size_t(i)], f.destino.isEmpty() ? Colour(0xffb9afa3) : Claro, encima(d) || m_abierta == d);
			boton(g, lugar(b), "Bipolar", f.bipolar || apretada(b), encima(b), true);

			const auto r = lugar(q);
			const Punto c(r.getX() + 21, r.getCentreY());
			const float v = (f.cantidad + 1) / 2;
			for(int k = 0; k <= 20; ++k)
			{
				const float x = float(k) / 20, ang = piezas::angulo(x);
				const bool si = v < .5f ? x >= v - .001f && x <= .501f : x <= v + .001f && x >= .499f;
				g.setColour(si ? Ambar : Colour(0xff8a7d70));
				g.drawLine({c.getPointOnCircumference(15.6f, ang), c.getPointOnCircumference(k % 10 ? 17.5f : 18.6f, ang)}, si ? 1.3f : 1.f);
			}
			piezas::perilla(g, c, 13.3f, v, estilo(Ambar), piezas::Perilla::Plastico, encima(q) || apretada(q));
			escribir(g, f.texto(), r.withTrimmedLeft(44), Gruesa, 15, Ambar, AlaIzq);
			if(f.muda)
				g.endTransparencyLayer();
		}
		const Celda m{i, Muda}, x{i, Quita};
		boton(g, lugar(m), "Mute", f.muda || apretada(m), encima(m));
		boton(g, lugar(x), "Remove", apretada(x), encima(x));
	}
	const Celda nueva{n, Nueva};
	if(const auto r = lugar(nueva); g.clipRegionIntersects(r.expanded(8).getSmallestIntegerContainer()))
	{
		if(n >= mod::Conexiones)
			return escribir(g, "That is the maximum: " + juce::String(n), r.withWidth(300), Media, 15, Suave, AlaIzq);
		const bool abajo = apretada(nueva);
		piezas::tecla(g, piezas::redondeado(r, 4), estilo(Claro), encima(nueva), abajo);
		escribir(g, "+ New modulation", r.translated(0, abajo ? 1.f : 0.f), Media, 15, Ambar);
	}
}

// ---- Las listas ------------------------------------------------------------

Opciones::Opciones(Procesador& p) : m_p(p)
{
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
}

void Opciones::abrir(const int fila, const bool destino)
{
	m_fila = fila;
	m_destino = destino;
	m_grupo = m_sobre = -1;
	setTitle(destino ? "Destination" : "Source");
	refrescar();
}

void Opciones::refrescar()
{
	m_l.clear();
	m_titulos.clear();
	const auto m = m_p.modulacion();
	if(m_fila < 0 || m_fila >= int(m.filas.size()))
		return;
	const auto& f = m.filas[size_t(m_fila)];
	const float x0 = Sombra + 10, y0 = Sombra + 10;
	if(!m_destino)
	{
		constexpr struct { const char* n; int de, cuantas; } G[] = {{"Macros", mod::Mac1, 4}, {"LFO", mod::Lfo1, 4}, {"Envelopes", mod::Env1, 2}, {"Random", mod::Rnd1, 2}, {"Played", -1, 5}};
		constexpr int Tocadas[] = {mod::Random, mod::Velocity, mod::Keyboard, mod::Aftertouch, mod::Wheel};
		float y = y0;
		for(const auto& q : G)
		{
			m_titulos.push_back({{x0, y, 200, 17}, q.n});
			y += 21;
			for(int k = 0; k < q.cuantas; ++k)
			{
				const int s = q.de < 0 ? Tocadas[k] : q.de + k;
				m_l.push_back({{x0 + float(k % 2) * 123, y + float(k / 2) * 31, 119, 27}, nombreFuente(s, m), {}, s, -1, f.fuente == s, f.destino.isEmpty() || (m_p.acepta(s, f.destino) && !repetida(m, m_fila, s, f.destino))});
			}
			y += float((q.cuantas + 1) / 2) * 31 + 9;
		}
	}
	else
	{
		const auto G = m_p.destinos();
		if(m_grupo < 0 || m_grupo >= int(G.size()))	// el del destino que tiene; si no, el primero
		{
			m_grupo = 0;
			for(int k = 0; k < int(G.size()); ++k)
				for(const auto& u : G[size_t(k)].uno)
					if(u.id == f.destino)
						m_grupo = k;
		}
		const float paso = std::min(29.f, (cara().getHeight() - 20) / float((G.size() + 1) / 2));	// con los seis efectos puestos, un poco más juntos
		for(int k = 0; k < int(G.size()); ++k)
			m_l.push_back({{x0 + float(k % 2) * 90, y0 + float(k / 2) * paso, 87, paso - 3}, G[size_t(k)].corto, {}, -1, k, k == m_grupo, f.fuente < 0 || m_p.acepta(f.fuente, G[size_t(k)].uno.front().id)});
		const auto& u = G[size_t(m_grupo)].uno;
		const float x = x0 + 192, w = (cara().getRight() - 10 - x - 4) / 2;
		for(int k = 0; k < int(u.size()); ++k)
		{
			const auto& id = u[size_t(k)].id;
			m_l.push_back({{x + float(k % 2) * (w + 4), y0 + float(k / 2) * 31, w, 27}, u[size_t(k)].nombre, id, -1, -1, f.destino == id, f.fuente < 0 || (m_p.acepta(f.fuente, id) && !repetida(m, m_fila, f.fuente, id))});
		}
	}
	repaint();
}

int Opciones::cual(const Punto p) const
{
	for(int i = 0; i < int(m_l.size()); ++i)
		if(m_l[size_t(i)].puede && m_l[size_t(i)].r.contains(p))
			return i;
	return -1;
}

void Opciones::mouseMove(const juce::MouseEvent& e) { if(const int i = cual(e.position); i != m_sobre) { m_sobre = i; repaint(); } }
void Opciones::mouseExit(const juce::MouseEvent&) { m_sobre = -1; repaint(); }

void Opciones::mouseUp(const juce::MouseEvent& e)
{
	const int i = cual(e.position);
	if(i < 0 || i != cual(e.mouseDownPosition))
		return;
	const auto q = m_l[size_t(i)];	// una copia: elegir rehace la lista
	if(q.grupo >= 0)
	{
		m_grupo = q.grupo;
		refrescar();
	}
	else if(q.fuente >= 0)
	{
		if(alElegirFuente) alElegirFuente(q.fuente);
	}
	else if(alElegirDestino)
		alElegirDestino(q.id);
}

void Opciones::paint(Graphics& g)
{
	const auto r = cara();
	const auto forma = piezas::redondeado(r, 6);
	piezas::sombra(g, forma, 7, .7f);
	g.setGradientFill({Colour(0xff4a413a), 0, r.getY(), Colour(0xff352e29), 0, r.getBottom(), false});
	g.fillPath(forma);
	g.setColour(juce::Colours::white.withAlpha(.25f));
	g.fillRect(r.getX() + 5, r.getY() + 1, r.getWidth() - 10, 1.f);
	g.setColour(Colour(0xff14100e));
	g.drawRoundedRectangle(r, 6, 1);
	for(const auto& [donde, texto] : m_titulos)
		escribir(g, texto, donde, Media, 14, Suave, AlaIzq);
	for(int i = 0; i < int(m_l.size()); ++i)
	{
		const auto& q = m_l[size_t(i)];
		piezas::tecla(g, piezas::redondeado(q.r, 4), estilo(Claro), i == m_sobre, !q.puede);
		if(q.elegida)
		{
			g.setGradientFill({Ambar.brighter(.2f), 0, q.r.getY(), Ambar, 0, q.r.getBottom(), false});
			g.fillRoundedRectangle(q.r.reduced(1), 3);
		}
		escribir(g, q.texto, q.r.reduced(8, 0), Media, 15, q.elegida ? Oscuro : q.puede ? Claro : Claro.withAlpha(.32f), AlaIzq);
	}
}

// ---- Matrix ----------------------------------------------------------------

Matriz::Matriz(Procesador& p, Capa& c) : filas(p), lista(p), m_p(p), m_capa(c)
{
	setTitle("Modulation matrix");
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	limpiar.setTooltip("Removes every modulation. You can undo it");
	limpiar.onClick = [this] {
		auto m = m_p.modulacion();
		m.filas.clear();
		m_p.empezarCambio();
		m_p.modulacion(std::move(m));
		m_p.terminarCambio();
		refrescar();
	};
	mudas.onClick = [this] {	// si queda alguna sonando las calla a todas; si no, las prende a todas
		auto m = m_p.modulacion();
		const bool calla = std::any_of(m.filas.begin(), m.filas.end(), [](const Fila& f) { return !f.muda; });
		for(auto& f : m.filas)
			f.muda = calla;
		m_p.empezarCambio();
		m_p.modulacion(std::move(m));
		m_p.terminarCambio();
		refrescar();
	};
	filas.alAbrir = [this](Renglones::Celda q) { if(q.parte == Renglones::Nada) cerrar(); else abrir(q.fila, q.parte == Renglones::DeDestino); };
	filas.alCrear = [this] { crear(-1); };
	filas.alCambiar = [this] { refrescar(); };
	const auto poner = [this](const std::function<void(Fila&)>& f) {
		auto m = m_p.modulacion();
		if(lista.fila() >= int(m.filas.size()))
			return cerrar();
		f(m.filas[size_t(lista.fila())]);
		const auto q = m.filas[size_t(lista.fila())];
		m_p.empezarCambio();
		m_p.modulacion(std::move(m));
		m_p.terminarCambio();
		if(q.fuente >= 0 && q.destino.isNotEmpty())
			cerrar();
		else	// falta la otra mitad
			abrir(lista.fila(), q.fuente >= 0);
		refrescar();
	};
	lista.alElegirFuente = [this, poner](int s) {
		poner([s](Fila& f) { if(f.fuente < 0) f.bipolar = juce::ModifierKeys::currentModifiers.isShiftDown(); f.fuente = s; });
		m_capa.enfocar(s);
	};
	lista.alElegirDestino = [poner](const juce::String& id) { poner([&](Fila& f) {
		const bool sinTocar = f.cantidad == f.inicial();
		f.destino = id;
		f.cantidad = sinTocar ? f.inicial() : f.redondeada(f.cantidad);
	}); };
	vista.setViewedComponent(&filas, false);
	vista.setScrollBarsShown(true, false);
	vista.setScrollBarThickness(12);
	vista.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, Colour(0xff8a7d70));
	vista.setWantsKeyboardFocus(false);
	addAndMakeVisible(mudas);
	addAndMakeVisible(limpiar);
	addAndMakeVisible(vista);
	addChildComponent(lista);
}

void Matriz::resized()
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	limpiar.poner({r.getRight() - 118, r.getY() + 13, 100, 36});
	mudas.poner({r.getRight() - 226, r.getY() + 13, 100, 36});
	vista.setBounds(vidrio().reduced(4).withTrimmedTop(26).toNearestInt());
	refrescar();
}

void Matriz::refrescar()
{
	filas.refrescar();
	filas.setSize(vista.getWidth() - vista.getScrollBarThickness(), std::max(filas.alto(), vista.getHeight()));
	const auto m = m_p.modulacion();
	const int n = int(m.filas.size());
	const bool todas = n > 0 && std::all_of(m.filas.begin(), m.filas.end(), [](const Fila& f) { return f.muda; });
	limpiar.setEnabled(n > 0);
	mudas.setEnabled(n > 0);
	mudas.setButtonText(todas ? "Unmute all" : "Mute all");
	mudas.setTooltip(todas ? "Turns every modulation back on" : "Silences every modulation without removing it. You can undo it");
	if(lista.isVisible())
	{
		if(lista.fila() >= n)	// se deshizo
			cerrar();
		else
			lista.refrescar();
	}
}

void Matriz::abrir(const int fila, const bool destino)
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	const float arriba = r.getY() + 62, alto = r.getHeight() - 76;
	lista.setBounds((destino ? Rect(r.getX() + 700, arriba, r.getWidth() - 718, alto) : Rect(r.getX() + 224, arriba, 262, alto)).expanded(float(Opciones::Sombra)).toNearestInt());
	lista.abrir(fila, destino);
	lista.setVisible(true);
	lista.toFront(false);
	filas.abierta({fila, destino ? Renglones::DeDestino : Renglones::DeFuente});
	const int y = fila * Renglones::Alto, ve = vista.getViewPositionY();	// el renglón, a la vista
	if(y < ve || y + Renglones::Alto > ve + vista.getHeight())
		vista.setViewPosition(0, std::max(0, y + Renglones::Alto + 52 - vista.getHeight()));
}

void Matriz::cerrar()
{
	lista.setVisible(false);
	filas.abierta({});
}

void Matriz::tocado(const juce::Component* c)
{
	if(lista.isVisible() && c != &lista)
		cerrar();
}

void Matriz::tic()
{
	if(lista.isVisible() && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey))
		cerrar();
}

void Matriz::crear(const int fuente)
{
	auto m = m_p.modulacion();
	if(m.filas.size() >= size_t(mod::Conexiones))
		return;
	Fila f;
	f.fuente = fuente;
	f.bipolar = fuente >= 0 && juce::ModifierKeys::currentModifiers.isShiftDown();
	m.filas.push_back(f);
	const int i = int(m.filas.size()) - 1;
	m_p.empezarCambio();
	m_p.modulacion(std::move(m));
	m_p.terminarCambio();
	refrescar();
	abrir(i, fuente >= 0);
}

void Matriz::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	piezas::placa(g, r, 6, Placa);
	escribir(g, "Modulation matrix", {r.getX() + 20, r.getY() + 13, 400, 36}, Gruesa, 28, Claro, AlaIzq);
	const auto o = vidrio(), v = o.reduced(4);
	piezas::hundido(g, o, 6, Colour(0xff0d0b0a));
	g.setGradientFill({Colour(0xff241e1a), v.getCentreX(), v.getCentreY(), Colour(0xff100d0b), v.getX(), v.getY(), true});
	g.fillRoundedRectangle(v, 3);
	escribir(g, "Source", {v.getX() + 12, v.getY() + 3, 120, 20}, Media, 15, Suave, AlaIzq);
	escribir(g, "Amount", {v.getX() + 200, v.getY() + 3, 96, 20}, Media, 15, Suave, AlaIzq);
	escribir(g, "Destination", {v.getX() + 410, v.getY() + 3, 120, 20}, Media, 15, Suave, AlaIzq);
	g.setColour(juce::Colours::white.withAlpha(.16f));
	g.fillRect(v.getX(), v.getY() + 25, v.getWidth(), 1.f);
}
}
