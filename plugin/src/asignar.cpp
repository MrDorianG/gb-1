#include "asignar.h"

#include <algorithm>
#include <cmath>

namespace panel
{
// ---- Fuente ----------------------------------------------------------------

Fuente::Fuente(const int c, const juce::String& texto, const bool apilada) : cual(c), m_texto(texto), m_apilada(apilada)
{
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void Fuente::poner(const Rect r) { setBounds(r.expanded(Aire).toNearestInt()); }

void Fuente::mostrar(const bool elegida, const bool usada)
{
	if(elegida == m_elegida && usada == m_usada)
		return;
	m_elegida = elegida;
	m_usada = usada;
	repaint();
}

void Fuente::paint(Graphics& g)
{
	auto r = cara();
	piezas::tecla(g, piezas::redondeado(r, 4), estilo(Claro), isMouseOver(), m_apretada);
	if(m_elegida)
	{
		g.setGradientFill({Ambar.brighter(.2f), 0, r.getY(), Ambar, 0, r.getBottom(), false});
		g.fillRoundedRectangle(r.reduced(1), 3);
	}
	if(m_apretada)
		r.translate(0, 1);
	g.setColour(m_elegida ? Oscuro : m_usada ? Ambar : Colour(0xffb9afa3));
	if(m_apilada)
	{
		for(int i = 0; i < 3; ++i)
			for(int k = 0; k < 2; ++k)
				g.fillPath(piezas::circulo({r.getCentreX() - 5 + float(i) * 5, r.getY() + 14 + float(k) * 4}, 1.4f));
		return escribir(g, m_texto, r.withTrimmedTop(22).withTrimmedBottom(6), Media, 14, m_elegida ? Oscuro : Claro, juce::Justification::centred);
	}
	const float ancho = m_texto.isEmpty() ? 0 : letra(Media, 16).getStringWidthFloat(m_texto) + 6;
	const float x = r.getCentreX() - (8 + ancho) / 2, y = r.getCentreY();
	for(int i = 0; i < 3; ++i)
		for(int k = 0; k < 2; ++k)
			g.fillPath(piezas::circulo({x + 2 + float(k) * 4, y - 5 + float(i) * 5}, 1.4f));
	if(ancho > 0)
		escribir(g, m_texto, {x + 13, r.getY(), r.getRight() - x - 14, r.getHeight()}, Media, 16, m_elegida ? Oscuro : Claro, juce::Justification::centredLeft);
}

void Fuente::mouseDown(const juce::MouseEvent& e)
{
	m_apretada = e.mods.isLeftButtonDown();
	m_arrastra = false;
	repaint();
}

void Fuente::mouseDrag(const juce::MouseEvent& e)
{
	if(!m_apretada)
		return;
	if(!m_arrastra && e.getDistanceFromDragStart() >= 6)
	{
		m_arrastra = true;
		if(alEmpezar) alEmpezar(e);
	}
	if(m_arrastra && alMover)
		alMover(e);
}

void Fuente::mouseUp(const juce::MouseEvent&)
{
	if(!std::exchange(m_apretada, false))
		return;
	repaint();
	if(std::exchange(m_arrastra, false))
	{
		if(alSoltar) alSoltar();
	}
	else if(alTocar)
		alTocar();
}

// ---- Capa ------------------------------------------------------------------

Capa::Capa(Procesador& p) : m_p(p)
{
	setSize(1240, 790);
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	refrescar();
}

void Capa::conectar(Fuente& f)
{
	f.alEmpezar = [this, &f](const juce::MouseEvent& e) { empezar(f.cual, e.getEventRelativeTo(this).position); };
	f.alMover = [this](const juce::MouseEvent& e) { mover(e.getEventRelativeTo(this).position); };
	f.alSoltar = [this] { soltar(true); };
}

void Capa::recorrer(const std::function<void(Mando&, Rect)>& f) const
{
	const auto* todo = getParentComponent();
	if(!todo)
		return;
	const std::function<void(const juce::Component&, juce::Point<int>, Rect)> bajar = [&](const juce::Component& c, juce::Point<int> o, Rect ven) {
		for(auto* h : c.getChildren())
			if(h->isVisible() && h != this)
			{
				const auto r = (h->getBounds() + o).toFloat();
				if(auto* m = dynamic_cast<Mando*>(h))
				{
					if(ven.contains(r))
						f(*m, r);
				}
				else
					bajar(*h, o + h->getPosition(), h->getComponentID() == "recorta" ? ven.getIntersection(r) : ven);
			}
	};
	bajar(*todo, {}, Rect(-1e4f, -1e4f, 2e4f, 2e4f));
}

std::vector<Capa::Aro> Capa::buscar() const
{
	std::vector<Aro> r;
	if(m_mod.filas.empty())
		return r;
	recorrer([&](Mando& m, Rect donde) {
		const auto id = m.destino();
		Aro a;
		for(int i = 0; i < int(m_mod.filas.size()); ++i)
			if(const auto& f = m_mod.filas[size_t(i)]; f.fuente >= 0 && f.destino == id)
				a.filas.push_back(i);
		if(a.filas.empty())
			return;
		std::stable_partition(a.filas.begin(), a.filas.end(), [&](int i) { return m_mod.filas[size_t(i)].fuente != m_foco; });
		a.m = &m;
		a.r = donde;
		a.q = m.lugar();
		for(const int i : a.filas)
			if(const float v = m_p.vivo(i); v >= 0)
				a.vivo = v;
		r.push_back(std::move(a));
	});
	return r;
}

void Capa::refrescar()
{
	m_mod = m_p.modulacion();
	if(m_cable >= int(m_mod.filas.size()))
		m_cable = -1;
	for(const auto& a : m_aros)
		repintarFijo(a);
	m_aros = buscar();
	for(const auto& a : m_aros)
		repintarFijo(a);
}

void Capa::tic()
{
	if(!isShowing() && m_fuente < 0 && m_aros.empty() && m_mod.filas.empty())
		return;
	auto ahora = buscar();
	bool otros = ahora.size() != m_aros.size();
	for(size_t i = 0; i < ahora.size() && !otros; ++i)
		otros = !ahora[i].igual(m_aros[i]);
	if(otros)
	{
		for(const auto* l : {&m_aros, &ahora})
			for(const auto& a : *l)
				repintarFijo(a);
	}
	else
		for(size_t i = 0; i < ahora.size(); ++i)
			if(const float v = ahora[i].vivo, w = m_aros[i].vivo; std::abs(v - w) > .002f)
			{
				for(const float x : {v, w})
					if(x >= 0)
						repintar(Rect(9, 9).withCentre(lugar(ahora[i], x)));
			}
			else
				ahora[i].vivo = w;
	m_aros = std::move(ahora);

	if(m_fuente < 0)
		return;
	if(juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey))
		return soltar(false);
	if(m_posado >= 0 && juce::Time::getMillisecondCounter() - m_desde >= 350)
	{
		posadas[size_t(std::exchange(m_posado, -1))].f();
		m_sobre = nullptr;
		repaint();
	}
}

bool Capa::mueve(const std::function<bool(const juce::String&)>& cuales) const
{
	return std::any_of(m_mod.filas.begin(), m_mod.filas.end(), [&](const Fila& f) { return f.fuente >= 0 && f.destino.isNotEmpty() && cuales(f.destino); });
}

float Capa::vivo(const juce::String& destino) const
{
	float r = -1;
	for(int i = 0; i < int(m_mod.filas.size()); ++i)
		if(m_mod.filas[size_t(i)].destino == destino)
			r = std::max(r, m_p.vivo(i));	// las que mueven lo mismo dicen lo mismo; una muda, -1
	return r;
}

bool Capa::usada(const int s) const
{
	return std::any_of(m_mod.filas.begin(), m_mod.filas.end(), [&](const Fila& f) { return f.fuente == s && f.destino.isNotEmpty(); });
}

void Capa::enfocar(const int s)
{
	if(s == m_foco)
		return;
	m_foco = s;
	refrescar();
}

// ---- Arrastrar -------------------------------------------------------------

void Capa::empezar(const int s, const Punto p)
{
	if(alEmpezar) alEmpezar();
	m_fuente = s;
	m_sobre = nullptr;
	m_enBlanco = false;
	m_posado = -1;
	m_punto = p;
	m_texto = modula::nombre(s, m_mod);
	enfocar(s);
	repaint();
}

void Capa::mover(const Punto p)
{
	if(m_fuente < 0)
		return;
	repintar(cartel());
	m_punto = p;
	repintar(cartel());
	Mando* sobre = nullptr;
	Rect r;
	recorrer([&](Mando& m, Rect donde) {
		if(donde.contains(p) && m_p.acepta(m_fuente, m.destino()))
		{
			sobre = &m;
			r = donde;
		}
	});
	if(sobre != m_sobre)
	{
		repintar(m_rSobre.expanded(6));
		repintar(r.expanded(6));
		m_sobre = sobre;
		m_rSobre = r;
	}
	if(const bool en = !sobre && zonaBlanco().contains(p); en != m_enBlanco)
	{
		m_enBlanco = en;
		repintar(zonaBlanco().expanded(6));
	}
	int posado = -1;
	if(!sobre)
		for(int i = 0; i < int(posadas.size()); ++i)
			if(const auto& q = posadas[size_t(i)]; q.c->isShowing() || q.c->getParentComponent()->isVisible())
				if(q.c->isVisible() && (q.aca ? q.aca(q.c->getLocalPoint(this, p)) : getLocalArea(q.c, q.c->getLocalBounds()).reduced(Aire).toFloat().contains(p)))
					posado = i;
	if(posado != m_posado)
	{
		m_posado = posado;
		m_desde = juce::Time::getMillisecondCounter();
	}
}

void Capa::soltar(const bool asigna)
{
	if(m_fuente < 0)
		return;
	const int s = std::exchange(m_fuente, -1);
	auto* const sobre = std::exchange(m_sobre, nullptr);
	const bool enBlanco = std::exchange(m_enBlanco, false) && zonaBlanco().contains(m_punto);
	m_posado = -1;
	repaint();
	if(asigna && enBlanco && alBlanco)
		return alBlanco(s);
	if(!asigna || !sobre)
		return;
	const auto id = sobre->destino();
	auto m = m_p.modulacion();
	if(m.filas.size() >= size_t(mod::Conexiones) || std::any_of(m.filas.begin(), m.filas.end(), [&](const Fila& f) { return f.fuente == s && f.destino == id; }))
		return;
	Fila f{s, id, 0, juce::ModifierKeys::currentModifiers.isShiftDown(), false};
	f.cantidad = f.inicial();
	m.filas.push_back(f);
	m_p.empezarCambio();
	m_p.modulacion(std::move(m));
	m_p.terminarCambio();
	refrescar();
}

Rect Capa::zonaBlanco() const { return blanco && blanco->getParentComponent()->isVisible() ? getLocalArea(blanco, blanco->getLocalBounds()).toFloat() : Rect(); }

// ---- El botón ámbar --------------------------------------------------------

static bool parado(const Mando& m) { return m.diametro() <= 0; }	// un deslizador, o el visor de una división

// El vidrio de una división, en el panel; vacío si es otra cosa. Su recorrido va acostado, abajo.
Rect Capa::vidrio(const Aro& a) { const auto v = a.m->visor(); return v.isEmpty() ? v : v + a.r.getPosition(); }

static bool chico(const Rect& vidrio) { return vidrio.getHeight() < 40; }	// el de la placa: la barra va pegada, para no pisar el rótulo

float Capa::radio(const Aro& a) { return !vidrio(a).isEmpty() ? chico(vidrio(a)) ? 5.f : 7.f : parado(*a.m) ? 4.5f : std::max(4.f, a.m->diametro() * .08f); }

Punto Capa::asa(const Aro& a)
{
	if(const auto v = vidrio(a); !v.isEmpty())
		return v.getTopRight() + Punto(-3, 1);
	if(parado(*a.m))
		return a.r.getTopLeft() + Punto(23.5f, 7);
	const float d = a.m->diametro();
	return Punto(a.r.getCentreX(), a.r.getY() + d / 2) + Punto(.38f, -.38f) * d;
}

Punto Capa::asa(const Mando& m) const
{
	for(const auto& a : m_aros)
		if(a.m == &m)
			return asa(a);
	return {-1, -1};
}

Punto Capa::lugar(const Aro& a, const float v)
{
	if(const auto w = vidrio(a); !w.isEmpty())
		return {w.getX() + 4 + v * (w.getWidth() - 8), w.getBottom() + (chico(w) ? .5f : 6.f)};
	if(parado(*a.m))
	{
		const Rect c(a.r.getRight() - 1.5f, a.r.getY() + 17.5f + 11.2f, 0, 107 - 22.4f);
		return {c.getX(), c.getBottom() - v * c.getHeight()};
	}
	const float d = a.m->diametro();
	return Punto(a.r.getCentreX(), a.r.getY() + d / 2).getPointOnCircumference(.53f * d, piezas::angulo(v));
}

Rect Capa::zona(const Aro& a)
{
	if(!a.m)
		return a.r.expanded(8);
	if(const auto v = vidrio(a); !v.isEmpty())
		return v.expanded(12);
	if(parado(*a.m))
		return a.r.expanded(6, 2);
	const float d = a.m->diametro();
	return Rect(d, d).withCentre({a.r.getCentreX(), a.r.getY() + d / 2}).expanded(d * .09f + 3);
}

int Capa::cual(const Punto p) const
{
	for(size_t i = m_aros.size(); i-- > 0;)
		if(const auto& a = m_aros[i]; a.m && asa(a).getDistanceFrom(p) <= std::max(7.f, radio(a) * 1.5f))
			return a.filas.back();
	return -1;
}

juce::String Capa::texto(const int i) const
{
	const auto& f = m_mod.filas[size_t(i)];
	return modula::nombre(f.fuente, m_mod) + "  " + f.texto() + (f.muda ? ", muted" : "");
}

juce::String Capa::getTooltip()
{
	const int i = m_fuente < 0 && m_cable < 0 ? cual(getMouseXYRelative().toFloat()) : -1;
	return i < 0 ? juce::String() : texto(i) + ". Drag to change, double-click to remove";
}

void Capa::mouseDown(const juce::MouseEvent& e)
{
	m_cable = e.mods.isLeftButtonDown() ? cual(e.position) : -1;
	if(m_cable < 0)
		return;
	m_inicio = m_mod.filas[size_t(m_cable)].cantidad;
	m_tira.empezar(e);
	m_punto = e.position;
	m_texto = texto(m_cable);
	m_p.empezarCambio();
	repintar(cartel());
}

void Capa::mouseDrag(const juce::MouseEvent& e)
{
	if(m_cable < 0 || e.getNumberOfClicks() > 1)
		return;
	auto m = m_p.modulacion();
	if(m_cable >= int(m.filas.size()))
		return;
	m_inicio = juce::jlimit(-1.f, 1.f, m_inicio + m_tira.subio(e) / 120);
	auto& f = m.filas[size_t(m_cable)];
	f.cantidad = f.redondeada(m_inicio);
	m_p.modulacion(std::move(m));
	refrescar();
	repintar(cartel());
	m_texto = texto(m_cable);
	repintar(cartel());
}

void Capa::mouseUp(const juce::MouseEvent& e)
{
	if(m_cable < 0)
		return;
	m_tira.soltar(e);
	repintar(cartel());
	m_cable = -1;
	m_p.terminarCambio();
}

void Capa::mouseDoubleClick(const juce::MouseEvent& e)	// llega después de mouseUp, con la bolita ya soltada
{
	const int i = e.mods.isLeftButtonDown() ? cual(e.position) : -1;
	auto m = m_p.modulacion();
	if(i < 0 || i >= int(m.filas.size()))
		return;
	m.filas.erase(m.filas.begin() + i);
	m_p.empezarCambio();
	m_p.modulacion(std::move(m));
	m_p.terminarCambio();
	refrescar();
}

// ---- Dibujar ---------------------------------------------------------------

Rect Capa::cartel() const
{
	const float w = letra(Gruesa, 15).getStringWidthFloat(m_texto) + 20;
	const Rect r(m_punto.x + 14, m_punto.y + 14, w, 26);
	return r.withX(std::min(r.getX(), 1236 - w)).withY(std::min(r.getY(), 760.f));
}

static float radioVivo(const Rect& vidrio, const Mando& m) { return !vidrio.isEmpty() ? chico(vidrio) ? 2.6f : 4.f : parado(m) ? 3.f : std::min(4.f, std::max(2.6f, m.diametro() * .055f)); }

void Capa::boton(Graphics& g, const Aro& a) const
{
	const auto c = asa(a);
	g.setColour(Oscuro);
	g.fillPath(piezas::circulo(c, radio(a) + 1.2f));
	g.setColour(m_mod.filas[size_t(a.filas.back())].muda ? Ambar.darker(.6f) : Ambar);
	g.fillPath(piezas::circulo(c, radio(a)));
}

void Capa::pintarFijo(Graphics& g) const
{
	if(!isVisible())
		return;
	for(const auto& a : m_aros)
	{
		if(!a.m || !g.clipRegionIntersects(zona(a).getSmallestIntegerContainer()))
			continue;
		const bool acostado = !vidrio(a).isEmpty(), slider = !acostado && parado(*a.m);
		const float d = a.m->diametro(), grueso = std::max(2.2f, d * .05f);
		for(const int i : a.filas)
		{
			const auto& f = m_mod.filas[size_t(i)];
			const float k = f.cantidad, de = juce::jlimit(0.f, 1.f, f.bipolar ? a.q - std::abs(k) / 2 : std::min(a.q, a.q + k)), hasta = juce::jlimit(0.f, 1.f, f.bipolar ? a.q + std::abs(k) / 2 : std::max(a.q, a.q + k));
			if(hasta - de < .002f)
				continue;
			g.setColour(Ambar.withAlpha(f.muda ? .18f : f.fuente == m_foco ? 1.f : .45f));
			if(acostado)
			{
				const float e = chico(vidrio(a)) ? 1.6f : 2.2f;
				g.fillRoundedRectangle(Rect::leftTopRightBottom(lugar(a, de).x, lugar(a, 0).y - e, lugar(a, hasta).x, lugar(a, 0).y + e), e);
			}
			else if(slider)
				g.fillRoundedRectangle(Rect::leftTopRightBottom(lugar(a, 0).x - 1.8f, lugar(a, hasta).y, lugar(a, 0).x + 1.8f, lugar(a, de).y), 1.8f);
			else
			{
				juce::Path p;
				p.addCentredArc(a.r.getCentreX(), a.r.getY() + d / 2, .53f * d, .53f * d, 0, piezas::angulo(de), piezas::angulo(hasta), true);
				g.strokePath(p, juce::PathStrokeType(grueso));
			}
		}
		boton(g, a);
	}
}

void Capa::paint(Graphics& g)
{
	for(const auto& a : m_aros)
	{
		if(!a.m || a.vivo < 0)
			continue;
		const auto c = lugar(a, a.vivo);
		const float r = radioVivo(vidrio(a), *a.m);
		const auto donde = Rect(2 * r + 4, 2 * r + 4).withCentre(c).getSmallestIntegerContainer();
		if(!g.clipRegionIntersects(donde))
			continue;
		const Graphics::ScopedSaveState guarda(g);
		g.reduceClipRegion(donde);	// sin esto, cada círculo pasa por una máscara de toda la ventana
		g.setColour(Oscuro);
		g.fillPath(piezas::circulo(c, r + 1));
		g.setColour(juce::Colours::white);
		g.fillPath(piezas::circulo(c, r));
		if(c.getDistanceFrom(asa(a)) < r + radio(a) + 3)	// pasa por debajo del botón
			boton(g, a);
	}
	if(const auto r = zonaBlanco(); m_fuente >= 0 && !r.isEmpty())
	{
		g.setColour(Ambar.withAlpha(m_enBlanco ? .12f : .04f));
		g.fillRoundedRectangle(r, 5);
		g.setColour(Ambar.withAlpha(m_enBlanco ? 1.f : .6f));
		g.drawRoundedRectangle(r, 5, m_enBlanco ? 2.6f : 1.4f);
	}
	if(m_fuente >= 0)
		recorrer([&](Mando& m, Rect r) {
			if(!g.clipRegionIntersects(r.expanded(6).getSmallestIntegerContainer()) || !m_p.acepta(m_fuente, m.destino()))
				return;
			const bool aca = &m == m_sobre;
			r = r.reduced(aca ? 0.f : 1.f);
			g.setColour(Ambar.withAlpha(aca ? .24f : .08f));
			g.fillRoundedRectangle(r, 5);
			if(aca)
				for(const float e : {5.f, 2.5f})
				{
					g.setColour(Ambar.withAlpha(.16f));
					g.drawRoundedRectangle(r.expanded(e / 2), 6, 2 + e);
				}
			g.setColour(Ambar.withAlpha(aca ? 1.f : .6f));
			g.drawRoundedRectangle(r, 5, aca ? 2.6f : 1.4f);
		});
	if(m_fuente >= 0 || m_cable >= 0)
	{
		const auto r = cartel();
		piezas::sombra(g, piezas::redondeado(r, 4), 4);
		g.setColour(Ambar);
		g.fillRoundedRectangle(r, 4);
		escribir(g, m_texto, r, Gruesa, 15, Oscuro);
	}
}
}
