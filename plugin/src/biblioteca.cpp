#include "biblioteca.h"

#include <BinaryData.h>

#include <algorithm>

// ---- Cartuchos -------------------------------------------------------------

namespace
{
struct DeFabrica { const char* nombre; const char* datos; int largo; };
const DeFabrica Fabrica[]{	// en este orden se ven
	{"GB-1 Factory", BinaryData::GB1_Factory_syx, BinaryData::GB1_Factory_syxSize},
	{"GB-1 Digital 90", BinaryData::GB1_Digital_90_syx, BinaryData::GB1_Digital_90_syxSize},
	{"GB-1 Oddities", BinaryData::GB1_Oddities_syx, BinaryData::GB1_Oddities_syxSize}};
}

bool Cartuchos::esDeFabrica(const juce::String& nombre)
{
	return std::any_of(std::begin(Fabrica), std::end(Fabrica), [&](const auto& f) { return nombre.equalsIgnoreCase(f.nombre); });
}

void Cartuchos::leer(const juce::File& carpeta)
{
	stopThread(5000);
	m_carpeta = carpeta;
	m_leyendo = true;
	startThread();
}

std::shared_ptr<const Cartuchos::Lista> Cartuchos::lista() const
{
	const std::lock_guard traba(m_mutex);
	return m_lista;
}

void Cartuchos::run()
{
	auto nueva = std::make_shared<Lista>();
	if(m_carpeta.isDirectory())
	{
		std::vector<juce::File> archivos;
		for(const auto& e : juce::RangedDirectoryIterator(m_carpeta, false, "*.syx", juce::File::findFiles))
		{
			if(threadShouldExit())
				return;
			archivos.push_back(e.getFile());
		}
		std::sort(archivos.begin(), archivos.end(), [](const auto& a, const auto& b) { return a.getFileName().compareNatural(b.getFileName()) < 0; });
		for(const auto& f : archivos)
		{
			if(threadShouldExit())
				return;
			if(int(nueva->size()) == Maximo)
				break;
			juce::MemoryBlock d;
			if(f.getSize() <= 1 << 20 && f.loadFileAsData(d))
				if(const auto b = leerBanco(static_cast<const uint8_t*>(d.getData()), d.getSize()))
					nueva->push_back({f, *b, false, soloUnBanco(static_cast<const uint8_t*>(d.getData()), d.getSize())});
		}
	}
	Lista dentro;
	for(const auto& f : Fabrica)
		if(std::none_of(nueva->begin(), nueva->end(), [&](const auto& c) { return c.nombre().equalsIgnoreCase(f.nombre); }))
			if(const auto b = leerBanco(reinterpret_cast<const uint8_t*>(f.datos), size_t(f.largo)))
				dentro.push_back({m_carpeta.getChildFile(juce::String(f.nombre) + ".syx"), *b, true});
	nueva->insert(nueva->begin(), dentro.begin(), dentro.end());
	{
		const std::lock_guard traba(m_mutex);
		m_lista = nueva;
	}
	m_leyendo = false;
	sendChangeMessage();
}

namespace panel
{
// ---- Grilla ----------------------------------------------------------------

void Grilla::mostrar(std::vector<Item> items, const int columnas, const int filasFijas, const Colour luz, const Colour tinta, juce::String vacia)
{
	m_items = std::move(items);
	m_columnas = columnas; m_filas = filasFijas; m_luz = luz; m_tinta = tinta; m_vacia = std::move(vacia);
	m_encima = -1;
	const int n = int(m_items.size()), filas = filasFijas ? filasFijas : (n + columnas - 1) / columnas;
	setSize(int(m_ancho), m_items.empty() ? 80 : int(std::ceil(float(filas) * (m_alto + m_hueco) - m_hueco)) + 6);
	repaint();
}

Rect Grilla::lugar(const int i) const
{
	const float w = (m_ancho - 4 - m_hueco * float(m_columnas - 1)) / float(m_columnas);
	const int col = m_filas ? i / m_filas : i % m_columnas, fila = m_filas ? i % m_filas : i / m_columnas;
	return {2 + float(col) * (w + m_hueco), 2 + float(fila) * (m_alto + m_hueco), w, m_alto};
}

int Grilla::cual(const Punto p) const
{
	for(int i = 0; i < int(m_items.size()); ++i)
		if(lugar(i).contains(p))
			return i;
	return -1;
}

void Grilla::encima(const int i)
{
	if(i == m_encima)
		return;
	for(const int k : {m_encima, i})
		if(k >= 0 && k < int(m_items.size()))
			repaint(lugar(k).expanded(5).getSmallestIntegerContainer());
	m_encima = i;
	setMouseCursor(i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Grilla::mouseDown(const juce::MouseEvent& e)
{
	const int i = cual(e.position);
	if(i < 0)
		return;
	if(e.mods.isPopupMenu())
	{
		if(alMenu) alMenu(i, e.getScreenPosition());
	}
	else if(!e.mods.isLeftButtonDown())
		return;
	else if(const bool otra = std::exchange(m_tocada, i) != i; !otra && e.getNumberOfClicks() > 1 && alDoble)
		alDoble();
	else if(alElegir)
		alElegir(i);
}

void Grilla::paint(Graphics& g)
{
	if(m_items.empty())
		return escribir(g, m_vacia, getLocalBounds().toFloat().reduced(14), Texto, 16, Suave, juce::Justification::centredLeft);
	const auto e = estilo(m_luz);
	for(int i = 0; i < int(m_items.size()); ++i)
	{
		auto r = lugar(i);
		if(!g.clipRegionIntersects(r.expanded(5).getSmallestIntegerContainer()))
			continue;
		const auto& x = m_items[size_t(i)];
		piezas::tecla(g, piezas::redondeado(r, 4), e, i == m_encima, x.elegido);
		if(x.elegido)
		{
			g.setGradientFill({m_luz.brighter(.2f), 0, r.getY(), m_luz.darker(.1f), 0, r.getBottom(), false});
			g.fillRoundedRectangle(r.reduced(1).translated(0, 1), 3);
		}
		r = r.reduced(10, 0);
		if(x.numero.isNotEmpty())
			escribir(g, x.numero, r.removeFromLeft(24), Texto, 13, x.elegido ? m_tinta : Suave, juce::Justification::centredLeft);
		escribir(g, x.texto, r, Texto, m_alto > 40 ? 17.f : 16.f, x.elegido ? m_tinta : Claro, juce::Justification::centredLeft);
	}
}

// ---- Biblioteca ------------------------------------------------------------

void caja(juce::TextEditor& t, const float alto, const Colour fondo, const Colour texto)
{
	t.setFont(letra(Texto, alto));
	t.setColour(juce::TextEditor::backgroundColourId, fondo);
	t.setColour(juce::TextEditor::textColourId, texto);
	t.setColour(juce::TextEditor::highlightColourId, texto.withAlpha(.3f));
	t.setColour(juce::TextEditor::highlightedTextColourId, texto);
	t.setColour(juce::TextEditor::outlineColourId, Colour(0xff0d0b0a));
	t.setColour(juce::TextEditor::focusedOutlineColourId, Claro);
	t.setColour(juce::CaretComponent::caretColourId, texto);
	t.setJustification(juce::Justification::centredLeft);
	t.setSelectAllWhenFocused(true);
	t.setIndents(10, 0);
}

static juce::String entreComillas(const juce::String& s)
{
	return juce::String(juce::CharPointer_UTF8("\xe2\x80\x9c")) + s + juce::String(juce::CharPointer_UTF8("\xe2\x80\x9d"));
}

Biblioteca::Biblioteca()
{
	caja(nuevoNombre, 15, Colour(0xff1b1714), Claro);
	nuevoNombre.setTextToShowWhenEmpty("My cartridge", Suave);
	nuevoNombre.setTitle("New cartridge name");
	nuevoNombre.setInputRestrictions(40);
	nuevoNombre.onReturnKey = [this] {
		const auto n = nuevoNombre.getText();
		const auto cambia = m_cambia;
		nombrar(false);
		if(cambia == juce::File())
		{
			if(alCrear) alCrear(n);
		}
		else if(n.trim().isNotEmpty() && alRenombrar)
			alRenombrar(cambia, n);
	};
	nuevoNombre.onEscapeKey = [this] { nombrar(false); };
	crear.onClick = [this] { nuevoNombre.onReturnKey(); };
	nuevo.onClick = [this] { nombrar(true); };
	nuevo.setTooltip("Creates a .syx with 32 initial voices");
	aMias.onClick = [this] {
		if(m_yaEnMias)
		{
			m_pisar = {{}, 32, m_voz};
			return armar();
		}
		if(alGuardarMia) alGuardarMia();
	};
	reemplazar.onClick = [this] {
		const auto x = m_pisar;
		m_pisar = {};
		armar();
		if(x.lugar == 32) { if(alGuardarMia) alGuardarMia(); }
		else if(alGuardarEn) alGuardarEn(x.archivo, x.lugar);
	};
	cancelar.onClick = [this] { m_pisar = {}; armar(); };
	caja(busca, 16, Colour(0xff1b1714), Claro);
	busca.setTextToShowWhenEmpty("Search", Suave);
	busca.setTitle("Search by name");
	busca.onTextChange = [this] { armar(); vistaPresets.setViewPosition(0, 0); };
	busca.onEscapeKey = [this] { if(alCerrar) alCerrar(); };
	volver.onClick = listo.onClick = [this] { if(alCerrar) alCerrar(); };
	archivo.onClick = [this] { if(alAbrirArchivo) alAbrirArchivo(); };
	nombres.alElegir = [this](int i) {
		m_abierto = (*m_cartuchos)[size_t(m_izq[size_t(i)])].nombre();
		m_enMias = false;
		m_pisar = {};
		m_falla = {};
		busca.setText({}, false);
		vistaPresets.setViewPosition(0, 0);
		armar();
	};
	nombres.alMenu = [this](int i, juce::Point<int> p) { menuDe(i, getLocalPoint(nullptr, p.toFloat())); };
	menu.alElegir = [this](int a) { elegido(a); };
	menu.alAfuera = [this](const juce::MouseEvent& e) {	// pasa de un cartucho a otro sin cerrar primero
		if(vistaNombres.getBounds().toFloat().contains(e.getEventRelativeTo(this).position))
			nombres.mouseDown(e.getEventRelativeTo(&nombres));
	};
	mias.onClick = [this] { m_enMias = true; m_pisar = {}; m_falla = {}; busca.setText({}, false); vistaPresets.setViewPosition(0, 0); armar(); };
	presets.alElegir = [this](int i) {
		const auto [c, p] = m_de[size_t(i)];
		if(m_guardar && c >= 0)
			tocarLugar(c, p);
		else if(c < 0)
		{
			if(alElegirMia) alElegirMia(p);
		}
		else if(const auto l = m_cartuchos; alElegir)	// la lista sigue viva aunque llegue otra
			alElegir((*l)[size_t(c)], p);
	};
	presets.alDoble = [this] { if(!m_guardar && alListo) alListo(); };
	ladoA.onClick = [this] { if(alCambiarLado) alCambiarLado(A); };
	ladoB.onClick = [this] { if(alCambiarLado) alCambiarLado(B); };
	for(auto* b : {&ladoA, &ladoB})
	{
		b->alto = 20;
		b->deLado = true;
	}
	ladoA.setTooltip("Choose the preset for A");
	ladoB.setTooltip("Choose the preset for B");
	for(auto* b : {&volver, &listo, &archivo, &mias, &ladoA, &ladoB, &nuevo, &crear, &aMias, &reemplazar, &cancelar})
		addAndMakeVisible(b);
	addAndMakeVisible(busca);
	addChildComponent(nuevoNombre);
	for(auto* v : {&vistaNombres, &vistaPresets})
	{
		v->setViewedComponent(v == &vistaNombres ? &nombres : &presets, false);
		v->setScrollBarsShown(true, false);
		v->setScrollBarThickness(12);
		v->getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, Colour(0xff8a7d70));
		v->setWantsKeyboardFocus(false);
		addAndMakeVisible(v);
	}
	addChildComponent(menu);	// encima de todo
}

void Biblioteca::abrir(const Que q, const juce::String& cartucho, const bool enMias)
{
	m_enMias = enMias;
	m_abierto = cartucho;
	m_guardar = false;
	m_pisar = {};
	m_falla = {};
	m_cambia = juce::File();
	menu.cerrar();
	nuevoNombre.setVisible(false);	// la búsqueda queda como estaba
	cambiarLado(q);
	for(int i = 0; i < int(nombres.items().size()); ++i)	// el cartucho abierto, a la vista
		if(nombres.items()[size_t(i)].elegido)
			vistaNombres.setViewPosition(0, std::max(0, int(nombres.lugar(i).getY()) - 120));
	vistaPresets.setViewPosition(0, 0);
	repaint();
}

void Biblioteca::abrirParaGuardar(const Que q, const juce::String& voz, const juce::String& cartucho, const bool yaEnMias)
{
	m_guardar = true;
	m_voz = voz;
	m_yaEnMias = yaEnMias;
	m_pisar = {};
	m_falla = {};
	m_cambia = juce::File();
	menu.cerrar();
	nuevoNombre.setVisible(false);
	aMias.setButtonText("Save " + entreComillas(voz) + " to My voices");
	m_abierto = cartucho;	// si no es tuyo, armar muestra el primero tuyo; si no tenés, My voices
	m_enMias = false;
	cambiarLado(q);
	vistaPresets.setViewPosition(0, 0);
	repaint();
}

void Biblioteca::verCartucho(const juce::String& n)
{
	m_abierto = n;
	m_enMias = false;
	m_pisar = {};
	busca.setText({}, false);
	vistaPresets.setViewPosition(0, 0);
	armar();
}

void Biblioteca::falla(const juce::String& s)
{
	m_falla = s;
	repaint();
}

void Biblioteca::menuDe(const int i, const Punto p)
{
	const auto& x = (*m_cartuchos)[size_t(m_izq[size_t(i)])];
	m_menu = x.archivo;
	const bool ajeno = x.fabrica || !mios || !mios().contains(m_menu.getFullPathName(), true);	// los que no creó GB-1 no se tocan
	menu.abrir(p, {{Renombrar, "Rename", false, ajeno}, {Mostrar, "Show file", false, x.fabrica}, {Borrar, juce::String(juce::CharPointer_UTF8("Delete\xe2\x80\xa6")), true, ajeno}},
		m_menu.getFileNameWithoutExtension(), x.fabrica ? "Comes with GB-1" : ajeno ? "Not created in GB-1" : "Created in GB-1");
}

void Biblioteca::elegido(const int a)
{
	const auto f = m_menu;
	if(a == Renombrar)
		nombrar(true, f);
	else if(a == Mostrar)
		f.revealToUser();
	else if(a == Borrar)
		menu.abrir(menu.cara().getPosition(), {{BorrarSi, "Delete"}, {Dejar, "Keep"}}, "Delete " + entreComillas(f.getFileNameWithoutExtension()) + "?", "It goes to the recycle bin.");
	else if(a == BorrarSi)
	{
		if(nuevoNombre.isVisible())
			nombrar(false);
		m_pisar = {};
		if(alBorrar) alBorrar(f);
	}
}

void Biblioteca::nombrar(const bool si, const juce::File& cambia)
{
	m_falla = {};
	m_cambia = cambia;
	const bool otro = cambia != juce::File();
	crear.setButtonText(otro ? "Rename" : "Create");
	nuevoNombre.setTextToShowWhenEmpty(otro ? "" : "My cartridge", Suave);
	nuevoNombre.setText(otro ? cambia.getFileNameWithoutExtension() : juce::String(), false);
	nuevoNombre.setVisible(si);
	armar();
	if(si)
	{
		nuevoNombre.selectAll();
		nuevoNombre.grabKeyboardFocus();
	}
	else if(alSoltarTeclado)
		alSoltarTeclado();
}

void Biblioteca::tocarLugar(const int c, const int i)	// al guardar: pregunta antes de pisar una voz
{
	const auto& x = (*m_cartuchos)[size_t(c)];
	const auto n = juce::String(x.banco[size_t(i)].nombre()).trim();
	const bool mismo = x.nombre() == m_cartucho && i == m_preset;
	if(n != "INIT VOICE" && !mismo)
	{
		m_pisar = {x.archivo, i, n};
		return armar();
	}
	m_pisar = {};
	if(alGuardarEn) alGuardarEn(x.archivo, i);
}

void Biblioteca::cambiarLado(const Que q)
{
	m_que = q;
	ladoA.setToggleState(q == A, juce::dontSendNotification);
	ladoB.setToggleState(q == B, juce::dontSendNotification);
	armar();
	repaint();
}

void Biblioteca::datos(std::shared_ptr<const Cartuchos::Lista> l, const bool leyendo, std::vector<Mia> voces,
	const juce::String& cartucho, const int preset)
{
	m_cartuchos = std::move(l);
	m_leyendo = leyendo;
	m_mias = std::move(voces);
	m_cartucho = cartucho; m_preset = preset;
	armar();
}

void Biblioteca::armar()
{
	const int lado = m_que == B;
	const auto luz = colorDe(lado), tinta = tintaDe(lado);
	const auto q = m_guardar ? juce::String() : busca.getText().trim();	// al guardar no se busca, pero lo escrito queda para después
	const auto entra = [&](const juce::String& s) { return q.isEmpty() || s.containsIgnoreCase(q); };
	std::vector<Grilla::Item> izq, der;
	m_de.clear();
	m_izq.clear();

	// Al guardar, los creados en GB-1 van primero; no están el que viene adentro ni los que tienen algo más que un banco. La lista puede llegar después de abrir: por eso se decide acá.
	const int cuantos = int(m_cartuchos->size());
	const auto rutas = m_guardar && mios ? mios() : juce::StringArray();
	const auto entraIzq = [&](const Cartucho& c) { return !m_guardar || (!c.fabrica && c.simple); };
	const auto propio = [&](const Cartucho& c) { return !m_guardar || rutas.contains(c.archivo.getFullPathName(), true); };
	std::vector<int> orden;
	for(int c = 0; c < cuantos; ++c)
		if(entraIzq((*m_cartuchos)[size_t(c)]))
			orden.push_back(c);
	std::stable_partition(orden.begin(), orden.end(), [&](int c) { return propio((*m_cartuchos)[size_t(c)]); });
	bool esta = false;
	int primero = -1;
	for(const int c : orden)
	{
		const auto& x = (*m_cartuchos)[size_t(c)];
		esta |= x.nombre() == m_abierto;
		if(primero < 0 && propio(x))
			primero = c;
	}
	const bool enMias = m_enMias || (m_guardar && !esta && primero < 0);

	// Lo que se ve depende del modo
	const bool nombrando = nuevoNombre.isVisible(), enMiasGuardando = m_guardar && enMias;
	archivo.setVisible(!m_guardar);
	for(auto* b : {&ladoA, &ladoB})
		b->setVisible(!m_guardar);
	busca.setVisible(!m_guardar);
	nuevo.setVisible(!nombrando);
	crear.setVisible(nombrando);
	aMias.setVisible(enMiasGuardando);
	reemplazar.setVisible(m_pisar.lugar >= 0);
	cancelar.setVisible(m_pisar.lugar >= 0);
	auto v = m_vidrio.reduced(14, 9);
	m_pregunta = {};
	if(m_pisar.lugar >= 0)
	{
		auto f = v.removeFromTop(40);
		m_pregunta = f;
		cancelar.poner(f.removeFromRight(96));
		f.removeFromRight(8);
		reemplazar.poner(f.removeFromRight(110));
		v.removeFromTop(10);
	}
	aMias.poner({v.getX() + 10, v.getY() + 14, 380, 44});
	vistaPresets.setBounds(v.toNearestInt());
	vistaPresets.setVisible(!enMiasGuardando);
	repaint(m_vidrio.getSmallestIntegerContainer());
	const auto medir = [&](int filas) {	// el lugar de la barra, sólo si hace falta
		const float alto = m_guardar ? juce::jlimit(36.f, 48.f, std::floor((float(vistaPresets.getHeight()) - 8 * 6 - 2) / 8)) : 48.f;	// al guardar, las 32 a la vista aunque esté la pregunta
		const bool barra = float(filas) * (alto + 6) > float(vistaPresets.getHeight());
		presets.medidas(float(vistaPresets.getWidth() - (barra ? 14 : 0)), alto, 6);
	};
	{
		const auto abierto = esta || primero < 0 ? m_abierto : (*m_cartuchos)[size_t(primero)].nombre();
		for(const int c : orden)
		{
			const auto& x = (*m_cartuchos)[size_t(c)];
			m_izq.push_back(c);
			izq.push_back({{}, x.nombre(), q.isEmpty() && !enMias && x.nombre() == abierto});
			if(q.isEmpty() && (enMias || x.nombre() != abierto))
				continue;
			for(int i = 0; i < 32; ++i)
			{
				const auto n = juce::String(x.banco[size_t(i)].nombre()).trim();
				if(!entra(n))
					continue;
				const bool elegida = m_guardar ? m_pisar.lugar == i && m_pisar.archivo == x.archivo : x.nombre() == m_cartucho && i == m_preset;
				der.push_back({juce::String(i + 1), n.isEmpty() ? juce::String("(no name)") : n, elegida});
				m_de.push_back({c, i});
			}
		}
		if((enMias && !m_guardar) || q.isNotEmpty())	// buscar mira en los cartuchos y en las tuyas
			for(int i = 0; i < int(m_mias.size()); ++i)
				if(const auto& m = m_mias[size_t(i)]; entra(m.nombre))
				{
					der.push_back({juce::String(i + 1), m.nombre, m.elegida});
					m_de.push_back({-1, i});
				}
		const bool propias = enMias && q.isEmpty();
		mias.setButtonText("My voices (" + juce::String(int(m_mias.size())) + ")");
		mias.setToggleState(propias, juce::dontSendNotification);
		medir(int(der.size() + 3) / 4);
		presets.mostrar(std::move(der), 4, q.isEmpty() && !propias ? 8 : 0, luz, tinta,
			propias ? "No saved voices yet. Go to Edit, change something and press Save voice." :
			m_leyendo ? "Reading the folder..." : cuantos ? "No preset with that name." : "Open a .syx cartridge. The others in its folder will show up here.");
	}
	nombres.mostrar(std::move(izq), 1, 0, luz, tinta, {});
}

void Biblioteca::resized()
{
	menu.setBounds(getLocalBounds());
	auto r = getLocalBounds().toFloat().reduced(Aire).reduced(18, 12);
	auto cabeza = r.removeFromTop(42).reduced(0, 3);
	volver.poner(cabeza.removeFromLeft(72));
	listo.poner(cabeza.removeFromRight(64));
	cabeza.removeFromRight(14);
	ladoA.poner({r.getX() + 226, cabeza.getY(), 62, 36});
	ladoB.poner({r.getX() + 294, cabeza.getY(), 62, 36});
	busca.setBounds(cabeza.removeFromRight(270).toNearestInt());
	r.removeFromTop(8);
	auto izq = r.removeFromLeft(230);
	r.removeFromLeft(18);
	m_vidrio = r;
	mias.poner(izq.removeFromBottom(38));
	m_rotulo = izq.removeFromBottom(30).withTrimmedBottom(4);
	m_nuevo = izq.removeFromBottom(38);
	nuevo.poner(m_nuevo);
	{
		auto n = m_nuevo;
		crear.poner(n.removeFromRight(76));
		n.removeFromRight(4);
		nuevoNombre.setBounds(n.toNearestInt());
	}
	izq.removeFromBottom(4);
	archivo.poner(izq.removeFromBottom(38));
	izq.removeFromBottom(12);
	izq.removeFromTop(26);	// el rótulo
	vistaNombres.setBounds(izq.toNearestInt());
	nombres.medidas(float(vistaNombres.getWidth() - 14), 38, 6);
	armar();
}

void Biblioteca::paint(Graphics& g)
{
	const auto r = getLocalBounds().toFloat().reduced(Aire);
	piezas::placa(g, r, 6, Placa);
	piezas::hundido(g, m_vidrio, 6, Colour(0xff171310));
	escribir(g, m_guardar ? "Save " + entreComillas(m_voz) + " to" : juce::String("Preset for"), {r.getX() + 110, r.getY() + 12, m_guardar ? 700.f : 300.f, 42}, Gruesa, 30,
		colorDe(m_que == B), juce::Justification::centredLeft);
	if(m_guardar && apagados)
	{
		juce::StringArray cuales;
		for(int op = 1; op <= 6; ++op)
			if(apagados >> (6 - op) & 1)
				cuales.add(juce::String(op));
		const bool uno = cuales.size() == 1;
		escribir(g, juce::String(uno ? "Operator " : "Operators ") + cuales.joinIntoString(", ") + (uno ? " is" : " are") + " off: a cartridge saves " + (uno ? "it" : "them") + " with Level 0",
			{r.getX() + 480, r.getY() + 12, r.getWidth() - 480 - 100, 42}, Media, 16, Claro, juce::Justification::centredRight);
	}
	escribir(g, "DX7 cartridges", {r.getX() + 20, r.getY() + 60, 220, 22}, Media, 16, Suave, juce::Justification::centredLeft);
	escribir(g, m_falla.isNotEmpty() ? m_falla : juce::String("Saved on this computer"), m_rotulo.translated(2, 0), Media, 16, m_falla.isNotEmpty() ? Claro : Suave, juce::Justification::centredLeft);
	if(!m_pregunta.isEmpty())
	{
		g.setColour(Colour(0xff2a231d));
		g.fillRoundedRectangle(m_pregunta, 5);
		const auto t = m_pisar.lugar == 32 ? "Replace " + entreComillas(m_pisar.nombre) + " in My voices?"
										   : "Replace " + entreComillas(m_pisar.nombre) + " in slot " + juce::String(m_pisar.lugar + 1) + "?";
		escribir(g, t, m_pregunta.reduced(12, 0), Media, 16, Claro, juce::Justification::centredLeft);
	}
}
}
