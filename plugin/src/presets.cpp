#include "presets.h"

#include <algorithm>

namespace panel
{
static const Colour Tinta(0xff2a231d);
static const char* const Que_[] = {"All", "Favorites", "Mine", "Factory"};
static juce::String entreComillas(const juce::String& s)
{
	return juce::String(juce::CharPointer_UTF8("\xe2\x80\x9c")) + s + juce::String(juce::CharPointer_UTF8("\xe2\x80\x9d"));
}
static juce::String oRaya(const juce::String& s) { return s.isEmpty() ? juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")) : s; }

// ---- Lista -------------------------------------------------------------

void ListaPresets::mostrar(std::vector<Item> items, juce::String vacia, const int ancho, const int alto)
{
	m_items = std::move(items);
	m_vacia = std::move(vacia);
	m_encima = -1;
	setSize(ancho, std::max(alto, int(std::ceil(float(m_items.size()) * Alto))));
	repaint();
}

int ListaPresets::cual(const Punto p) const
{
	const int i = p.y < 0 ? -1 : int(p.y / Alto);
	return i < int(m_items.size()) ? i : -1;
}

void ListaPresets::encima(const int i)
{
	if(i == m_encima)
		return;
	for(const int k : {m_encima, i})
		if(k >= 0)
			repaint(lugar(k).getSmallestIntegerContainer());
	m_encima = i;
}

void ListaPresets::mouseDown(const juce::MouseEvent& e)
{
	const int i = cual(e.position);
	if(i < 0)
		return;
	const int k = m_items[size_t(i)].cual;
	if(e.mods.isPopupMenu())
	{
		if(alMenu) alMenu(k, e.getScreenPosition());
	}
	else if(estrella(i).contains(e.position))
	{
		if(alFavorita) alFavorita(k);
	}
	else if(const bool otra = std::exchange(m_tocada, k) != k; !otra && e.getNumberOfClicks() > 1 && alDoble)
		alDoble();
	else if(alElegir)
		alElegir(k);
}

void ListaPresets::paint(Graphics& g)
{
	if(m_items.empty())
		return escribir(g, m_vacia, getLocalBounds().toFloat().reduced(14).withHeight(40), Texto, 16, Suave, juce::Justification::centredLeft);
	for(int i = 0; i < int(m_items.size()); ++i)
	{
		auto r = lugar(i);
		if(!g.clipRegionIntersects(r.getSmallestIntegerContainer()))
			continue;
		const auto& x = m_items[size_t(i)];
		if(x.elegido)
		{
			const auto c = r.reduced(1, 1);
			g.setColour(Claro.withAlpha(.16f));
			g.fillRoundedRectangle(r, 5);
			g.setGradientFill({Colour(0xfff7f2e9), 0, c.getY(), Colour(0xffddd5c6), 0, c.getBottom(), false});
			g.fillRoundedRectangle(c, 4);
		}
		else
		{
			if(i == m_encima)
			{
				g.setColour(Claro.withAlpha(.07f));
				g.fillRoundedRectangle(r.reduced(1), 4);
			}
			if(i && !m_items[size_t(i - 1)].elegido)
			{
				g.setColour(Claro.withAlpha(.11f));
				g.fillRect(r.withHeight(1));
			}
		}
		juce::Path p;
		p.addStar(estrella(i).getCentre(), 5, 4.2f, 9.6f);
		p = p.createPathWithRoundedCorners(1.2f);
		g.setColour(x.elegido ? Tinta : x.favorita ? Claro : Colour(0xffb9afa3));
		if(x.favorita)
			g.fillPath(p);
		g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved));
		escribir(g, juce::String(i + 1), numero(i), Texto, 16, Colour(x.elegido ? 0xff5f554b : 0xff968b7d), juce::Justification::centredRight);
		r.removeFromLeft(Numero + 58);
		r.removeFromRight(12);
		const auto izq = juce::Justification::centredLeft;
		escribir(g, x.fecha, r.removeFromRight(92), Texto, 16, x.elegido ? Tinta : Suave, izq);
		r.removeFromRight(12);
		escribir(g, oRaya(x.autor), r.removeFromRight(140), Texto, 16, x.elegido ? Tinta : Suave, izq);
		r.removeFromRight(12);
		escribir(g, oRaya(x.etiqueta), r.removeFromRight(96), Texto, 16, x.elegido ? Tinta : Suave, izq);
		r.removeFromRight(12);
		escribir(g, x.nombre, r, Texto, 18, x.elegido ? Tinta : Claro, izq);
	}
}

// ---- Menú ------------------------------------------------------------------

void Menu::abrir(const Punto p, std::vector<Item> items, juce::String titulo, juce::String detalle)
{
	m_items = std::move(items);
	m_titulo = std::move(titulo);
	m_detalle = std::move(detalle);
	m_encima = -1;
	float alto = 12 + (m_titulo.isEmpty() ? 0.f : 54.f), ancho = 220;
	for(const auto& x : m_items)
		alto += x.raya ? 47.f : 36.f;
	if(m_titulo.isNotEmpty())
		ancho = juce::jlimit(220.f, 420.f, letra(Texto, 16).getStringWidthFloat(m_titulo) + 40);
	for(const auto& x : m_items)
		ancho = juce::jlimit(ancho, 420.f, letra(Texto, 16).getStringWidthFloat(x.texto) + (x.marcado ? 64.f : 40.f));
	const auto r = getLocalBounds().toFloat().reduced(10);
	m_cara = Rect(p.x, p.y, ancho, alto).constrainedWithin(r);
	setVisible(true);
	toFront(false);
	repaint();
}

Rect Menu::lugar(const int i) const
{
	float y = m_cara.getY() + 6 + (m_titulo.isEmpty() ? 0.f : 54.f);
	for(int k = 0; k < i; ++k)
		y += m_items[size_t(k)].raya ? 47.f : 36.f;
	return {m_cara.getX() + 6, y + (m_items[size_t(i)].raya ? 11.f : 0.f), m_cara.getWidth() - 12, 36};
}

int Menu::cual(const Punto p) const
{
	for(int i = 0; i < int(m_items.size()); ++i)
		if(!m_items[size_t(i)].apagado && lugar(i).contains(p))
			return i;
	return -1;
}

void Menu::encima(const int i)
{
	if(i != m_encima)
	{
		m_encima = i;
		repaint();
	}
}

void Menu::mouseDown(const juce::MouseEvent& e)
{
	const int i = cual(e.position);
	if(i < 0)
	{
		if(m_cara.contains(e.position))
			return;
		cerrar();
		if(e.mods.isPopupMenu() && alAfuera)
			alAfuera(e);
		return;
	}
	const int id = m_items[size_t(i)].id;
	cerrar();
	if(alElegir) alElegir(id);
}

void Menu::paint(Graphics& g)
{
	piezas::sombra(g, piezas::redondeado(m_cara, 6), 8, .8f);
	g.setGradientFill({Colour(0xff4a4039), 0, m_cara.getY(), Colour(0xff352e29), 0, m_cara.getBottom(), false});
	g.fillRoundedRectangle(m_cara, 6);
	g.setColour(Colour(0xff0d0b0a));
	g.drawRoundedRectangle(m_cara, 6, 1);
	g.setColour(Claro.withAlpha(.22f));
	g.fillRect(m_cara.reduced(6, 1).withHeight(1));
	const auto izq = juce::Justification::centredLeft;
	if(m_titulo.isNotEmpty())
	{
		auto t = m_cara.reduced(18, 8).withHeight(46);
		escribir(g, m_titulo, t.removeFromTop(24), Texto, 16, Claro, izq);
		escribir(g, m_detalle, t.withHeight(20), Texto, 14, Suave, izq);
	}
	for(int i = 0; i < int(m_items.size()); ++i)
	{
		const auto r = lugar(i);
		if(m_items[size_t(i)].raya)
		{
			g.setColour(Claro.withAlpha(.19f));
			g.fillRect(r.reduced(4, 0).withY(r.getY() - 6).withHeight(1));
		}
		if(i == m_encima)
		{
			g.setColour(Claro);
			g.fillRoundedRectangle(r, 4);
		}
		const auto tinta = i == m_encima ? Tinta : m_items[size_t(i)].apagado ? Suave.withAlpha(.5f) : Claro;
		escribir(g, m_items[size_t(i)].texto, r.reduced(12, 0), Texto, 16, tinta, izq);
		if(m_items[size_t(i)].marcado)
		{
			g.setColour(tinta);
			g.fillEllipse(Rect(7, 7).withCentre({r.getRight() - 16, r.getCentreY()}));
		}
	}
}

// ---- Presets ---------------------------------------------------------------

Presets::Presets()
{
	setMouseClickGrabsKeyboardFocus(false);
	const auto boton = [this](std::vector<std::unique_ptr<Boton>>& a, const juce::String& n, std::function<void()> f) {
		a.push_back(std::make_unique<Boton>(Boton::Lleno, n));
		a.back()->alto = 16;
		a.back()->onClick = std::move(f);
		addAndMakeVisible(*a.back());
	};
	const auto filtrar = [this] {
		m_falla = {};
		armar();
		vista.setViewPosition(0, 0);
		if(alFiltrar) alFiltrar();
	};
	for(int i = 0; i < 4; ++i)
		boton(que, Que_[i], [this, i, filtrar] { m_que = i; filtrar(); });
	for(const juce::String n : Procesador::Etiquetas)
	{
		boton(filtros, n, [this, n, filtrar] { m_filtro = m_filtro == n ? juce::String() : n; filtrar(); });
		boton(etiquetas, n, [this, n] { m_etiqueta = m_etiqueta == n ? juce::String() : n; revisar(); });
	}
	caja(busca, 16, Colour(0xff1b1714), Claro);
	busca.setTextToShowWhenEmpty("Search name or author", Suave);
	busca.setTitle("Search by name or author");
	busca.onTextChange = [this] { m_falla = {}; menu.cerrar(); armar(); vista.setViewPosition(0, 0); };
	busca.onEscapeKey = [this] { if(alCerrar) alCerrar(); };
	for(auto* t : {&nombre, &autor})
	{
		caja(*t, 20, Colour(0xff1b1714), Claro);
		t->setInputRestrictions(t == &nombre ? 60 : 40);
		t->onTextChange = [this] { revisar(); };
		t->onReturnKey = [this] { if(guarda.isEnabled()) guarda.onClick(); };
		t->onEscapeKey = [this] { salir(); };
		addChildComponent(t);
	}
	nombre.setTitle("Performance name");
	autor.setTitle("Author");
	autor.setTextToShowWhenEmpty("Your name", Suave);
	guarda.onClick = [this] {
		revisar();
		if(!guarda.isEnabled())
			return;
		const auto n = nombre.getText().trim(), a = autor.getText().trim(), e = m_etiqueta;	// copias: guardar vuelve a armar esto
		const int i = m_edita;
		if(i < 0)
		{
			if(alGuardar) alGuardar(n, e, a);
			return;
		}
		ficha(false);
		if(alSoltarTeclado) alSoltarTeclado();
		if(alEditar) alEditar(i, n, e, a);
	};
	cancela.onClick = [this] { salir(); };
	volver.onClick = [this] { salir(); };
	nueva.setTooltip("Starts from an empty performance. You can undo it");
	nueva.onClick = [this] { if(alNueva) alNueva(); };
	ordena.onClick = [this] { m_falla = {}; menu.cerrar(); if(alOrdenar) alOrdenar(); vista.setViewPosition(0, 0); };
	orden(false);
	listo.onClick = [this] { if(alCerrar) alCerrar(); };
	lista.setMouseClickGrabsKeyboardFocus(false);
	lista.alElegir = [this](int i) { m_falla = {}; if(alElegir) alElegir(i); };
	lista.alDoble = [this] { if(alListo) alListo(); };
	lista.alFavorita = [this](int i) { if(alFavorita) alFavorita(i); };
	lista.alMenu = [this](int i, juce::Point<int> p) { menuDe(i, getLocalPoint(nullptr, p.toFloat())); };
	menu.alElegir = [this](int a) { elegido(a); };
	menu.alAfuera = [this](const juce::MouseEvent& e) {	// pasa de un renglón a otro sin cerrar primero
		if(vista.getBounds().toFloat().contains(e.getEventRelativeTo(this).position))
			lista.mouseDown(e.getEventRelativeTo(&lista));
	};
	for(auto* b : {&volver, &nueva, &ordena, &listo, &guarda, &cancela})
		addAndMakeVisible(b);
	addAndMakeVisible(busca);
	vista.setViewedComponent(&lista, false);
	vista.setScrollBarsShown(true, false);
	vista.setScrollBarThickness(12);
	vista.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, Colour(0xff8a7d70));
	vista.setWantsKeyboardFocus(false);
	addAndMakeVisible(vista);
	addChildComponent(menu);
}

void Presets::ficha(const bool si)
{
	m_ficha = si;
	menu.cerrar();
	for(auto* a : {&que, &filtros})
		for(auto& b : *a)
			b->setVisible(!si);
	for(auto& b : etiquetas)
		b->setVisible(si);
	for(juce::Component* c : std::initializer_list<juce::Component*>{&busca, &nueva, &ordena, &listo, &vista})
		c->setVisible(!si);
	for(juce::Component* c : std::initializer_list<juce::Component*>{&nombre, &autor, &guarda, &cancela})
		c->setVisible(si);
	m_falla = {};
	resized();
	repaint();
}

void Presets::abrir()
{
	m_vista = {};	// la que suena, a la vista
	ficha(false);
}

void Presets::abrirParaGuardar(const juce::String& n, const juce::String& e, const juce::String& a)
{
	m_edita = -1;
	m_etiqueta = e;
	nombre.setText(n, false);
	autor.setText(a, false);
	ficha(true);
	revisar();
	nombre.selectAll();
	nombre.grabKeyboardFocus();
}

void Presets::salir()	// de los datos de una, a la lista; lo demás se cierra
{
	if(m_ficha && m_edita >= 0)
	{
		ficha(false);
		if(alSoltarTeclado) alSoltarTeclado();
		if(alFiltrar) alFiltrar();
	}
	else if(alCerrar)
		alCerrar();
}

void Presets::falla(const juce::String& s)
{
	m_falla = s;
	repaint();
}

void Presets::revisar()
{
	for(auto& b : etiquetas)
		b->setToggleState(b->getButtonText() == m_etiqueta, juce::dontSendNotification);
	const auto f = Procesador::archivoPerformance(nombre.getText());
	const auto n = f.getFileNameWithoutExtension();
	int otra = -1;
	for(int i = 0; i < int(m_todas.size()) && f != juce::File(); ++i)
		if(i != m_edita && m_todas[size_t(i)].nombre().equalsIgnoreCase(n))
			otra = i;
	const bool fabrica = otra >= 0 && m_todas[size_t(otra)].fabrica, pisa = otra >= 0 && !fabrica && m_edita < 0;
	guarda.setEnabled(f != juce::File() && (otra < 0 || pisa));
	guarda.setButtonText(pisa ? "Replace" : "Save");
	m_texto = otra < 0 ? juce::String() : fabrica ? "A factory performance has that name. Choose another one." :
		pisa ? "You already have one with that name. Replace overwrites it." : "You already have one with that name. Choose another one.";
	repaint();
}

void Presets::datos(const std::vector<Procesador::Performance>& todas, const juce::String& suena)
{
	if(todas != m_todas)
	{
		menu.cerrar();	// los números pueden ser de otras
		if(m_ficha && m_edita >= 0)
			ficha(false);
	}
	m_todas = todas;
	m_suena = suena;
	if(m_ficha)
		revisar();
	armar();
}

std::vector<int> Presets::visibles() const
{
	std::vector<int> r;
	for(int i = 0; i < int(m_todas.size()); ++i)
	{
		const auto& p = m_todas[size_t(i)];
		const bool entra = m_que == Todas || (m_que == Favoritas && p.favorita) || (m_que == Mias && !p.fabrica) || (m_que == Fabrica && p.fabrica);
		if(entra && (m_filtro.isEmpty() || p.etiqueta == m_filtro))
			r.push_back(i);
	}
	return r;
}

juce::String Presets::filtro() const { return m_filtro.isNotEmpty() ? m_filtro : m_que == Todas ? juce::String() : juce::String(Que_[m_que]); }

static juce::String fechaDe(const juce::Time t) { return juce::String(t.getDayOfMonth()) + " " + juce::Time::getMonthName(t.getMonth(), true) + " " + juce::String(t.getYear()); }

void Presets::orden(const bool nuevas)
{
	ordena.setButtonText(nuevas ? juce::String("Newest") : juce::String(juce::CharPointer_UTF8("A\xe2\x80\x93Z")));
	ordena.setTooltip(nuevas ? "Newest first. Click to sort by name" : "Sorted by name. Click to see the newest first");
}

void Presets::armar()
{
	for(int i = 0; i < 4; ++i)
		que[size_t(i)]->setToggleState(i == m_que, juce::dontSendNotification);
	for(auto& b : filtros)
		b->setToggleState(b->getButtonText() == m_filtro, juce::dontSendNotification);
	const auto q = busca.getText().trim();
	std::vector<ListaPresets::Item> v;
	int elegida = -1;
	for(const int i : visibles())
	{
		const auto& p = m_todas[size_t(i)];
		if(q.isNotEmpty() && !p.nombre().containsIgnoreCase(q) && !p.autor.containsIgnoreCase(q))
			continue;
		if(p.nombre() == m_suena)
			elegida = int(v.size());
		v.push_back({i, p.nombre(), p.etiqueta, p.autor, fechaDe(p.creada), p.favorita, p.nombre() == m_suena});
	}
	const bool barra = float(v.size()) * 46 > float(vista.getHeight());
	const auto vacia = m_todas.empty() ? "No performances yet. Press Save to keep this combination." : q.isNotEmpty() ? "No performance with that name or author." :
		m_que == Favoritas ? "No favorites here yet. Click the star next to a name." : "No performances here yet.";
	lista.mostrar(std::move(v), vacia, vista.getWidth() - (barra ? 16 : 0), vista.getHeight());
	if(elegida >= 0 && m_vista != m_suena && vista.getHeight() > 0)	// otra: que se vea. Si no, la lista queda donde estaba
	{
		const auto r = lista.lugar(elegida);
		const int y = vista.getViewPositionY();
		vista.setViewPosition(0, juce::jlimit(int(r.getBottom()) - vista.getHeight(), int(r.getY()), y));
		m_vista = m_suena;
	}
}

void Presets::menuDe(const int i, const Punto p)
{
	m_menu = i;
	m_donde = p;
	const auto& x = m_todas[size_t(i)];
	std::vector<Menu::Item> v;
	if(!x.fabrica)	// una de fábrica se duplica, y la copia es tuya
		v.push_back({Renombrar, "Rename"});
	v.push_back({Duplicar, "Duplicate"});
	v.push_back({Favorita, x.favorita ? "Remove from favorites" : "Add to favorites"});
	if(!x.fabrica || x.archivo.existsAsFile())	// las que vienen adentro del plugin no tienen archivo
		v.push_back({Mostrar, "Show file"});
	if(!x.fabrica)
		v.push_back({Borrar, juce::String(juce::CharPointer_UTF8("Delete\xe2\x80\xa6")), true});
	menu.abrir(p, std::move(v));
}

void Presets::elegido(const int a)
{
	const int i = m_menu;
	if(i < 0 || i >= int(m_todas.size()))
		return;
	m_falla = {};
	repaint();
	const auto x = m_todas[size_t(i)];
	if(a == Renombrar)
	{
		m_edita = i;
		m_etiqueta = x.etiqueta;
		nombre.setText(x.nombre(), false);
		autor.setText(x.autor, false);
		ficha(true);
		revisar();
		nombre.selectAll();
		nombre.grabKeyboardFocus();
		if(alFiltrar) alFiltrar();
	}
	else if(a == Borrar)
		menu.abrir(menu.cara().getPosition(), {{BorrarSi, "Delete"}, {Dejar, "Keep"}}, "Delete " + entreComillas(x.nombre()) + "?", "It goes to the recycle bin.");
	else if(const auto& f = a == Duplicar ? alDuplicar : a == Favorita ? alFavorita : a == Mostrar ? alMostrar : alBorrar; a != Dejar && f)
		f(i);
}

void Presets::resized()
{
	menu.setBounds(getLocalBounds());
	auto r = getLocalBounds().toFloat().reduced(Aire).reduced(18, 12);
	auto cabeza = r.removeFromTop(42).reduced(0, 3);
	volver.poner(cabeza.removeFromLeft(72));
	listo.poner(cabeza.removeFromRight(64));
	cabeza.removeFromRight(14);
	busca.setBounds(cabeza.removeFromRight(270).toNearestInt());
	cabeza.removeFromRight(14);
	nueva.poner(cabeza.removeFromRight(72));
	cabeza.removeFromRight(8);
	ordena.poner(cabeza.removeFromRight(76));
	r.removeFromTop(8);
	const auto entero = r;
	auto izq = r.removeFromLeft(230);
	r.removeFromLeft(18);
	m_vidrio = m_ficha ? entero : r;
	const auto grilla = [](std::vector<std::unique_ptr<Boton>>& v, Punto p, int columnas, float ancho, float alto, float hueco) {
		for(int i = 0; i < int(v.size()); ++i)
			v[size_t(i)]->poner({p.x + float(i % columnas) * (ancho + hueco), p.y + float(i / columnas) * (alto + hueco), ancho, alto});
	};
	grilla(que, {izq.getX(), izq.getY() + 26}, 2, 112, 38, 6);
	grilla(filtros, {izq.getX(), izq.getY() + 26 + 82 + 12 + 26}, 2, 112, 38, 6);
	vista.setBounds(r.reduced(14, 9).toNearestInt());

	auto f = entero.withSizeKeepingCentre(760, entero.getHeight()).withTrimmedTop(24);
	auto campos = f.removeFromTop(76).withTrimmedTop(26);
	nombre.setBounds(campos.removeFromLeft(368).toNearestInt());
	autor.setBounds(campos.removeFromRight(368).toNearestInt());
	f.removeFromTop(18);
	f.removeFromTop(26);
	grilla(etiquetas, f.getPosition(), 4, 184.75f, 42, 7);
	f.removeFromTop(91 + 14);
	m_aviso = f.removeFromTop(26);
	f.removeFromTop(12);
	guarda.poner(f.withSize(120, 46));
	cancela.poner(f.withSize(120, 46).translated(130, 0));
	armar();
}

void Presets::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	const auto izq = juce::Justification::centredLeft;
	piezas::placa(g, r, 6, Placa);
	piezas::hundido(g, m_vidrio, 6, Colour(0xff171310));
	escribir(g, !m_ficha ? "Performances" : m_edita < 0 ? "Save performance" : "Rename performance", {r.getX() + 110, r.getY() + 12, 420, 42}, Gruesa, 30, Crema, izq);
	const auto rotulo = [&](const juce::String& s, float x, float y) { escribir(g, s, {x, y, 200, 24}, Media, 17, Suave, izq); };
	if(!m_ficha)
	{
		const auto y = m_vidrio.getY();
		rotulo("Show", r.getX() + 20, y - 1);
		rotulo("Tag", r.getX() + 20, y + 119);
		if(m_falla.isNotEmpty())
			escribir(g, m_falla, {r.getX() + 20, m_vidrio.getBottom() - 40, 226, 40}, Media, 16, Claro, izq);
		return;
	}
	rotulo("Name", float(nombre.getX()), float(nombre.getY()) - 26);
	rotulo("Author", float(autor.getX()), float(autor.getY()) - 26);
	rotulo("Tag", float(nombre.getX()), float(nombre.getBottom()) + 18);
	escribir(g, m_falla.isNotEmpty() ? m_falla : m_texto, m_aviso, Texto, 16, Claro, izq);
}
}
