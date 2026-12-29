#include "efectos.h"

#include <cmath>
#include <complex>

using namespace panel;

namespace
{
// Abajo queda la placa de la modulación, en el mismo lugar que en Edit
constexpr float X0 = 46, Y0 = 147, Ancho = 275, Alto = 487, Paso = Ancho + 16, Grande = 90, Chica = 60;
const Rect Cara(0, 0, Ancho, Alto), VGrafico(43, 99, 189, 67), VLista(17, 99, 241, 366), Barra(X0, 105, 1148, 34),	// la barra, para todos juntos
	Ventanita(30, 139, 1180, 503);	// lo que se ve de la fila: de madera a madera
constexpr float Renglon = 41;	// de las listas
Rect modulo(int i) { return {X0 + Paso * float(i), Y0, Ancho, Alto}; }

// Lo mojado con Feedback negativo: al revés, menos los graves
std::complex<float> invertido(const float vuelve, const float hz, const float desde = fx::GravesQuedan)
{
	const std::complex<float> alto(0, hz / desde);
	return vuelve < 0 ? (1.f - alto) / (1.f + alto) : 1.f;
}
}

Rect Compas::visor() const
{
	const float u = ancho / 110 * agranda;
	return Rect(106 * u, 62 * u).withCentre({float(getWidth()) / 2, 53 * ancho / 110});
}

void Compas::paint(Graphics& g)
{
	auto r = getLocalBounds().toFloat();
	const float u = ancho / 110 * agranda;
	const auto v = visor();
	pantallita(g, v);
	if(isMouseOverOrDragging())
	{
		g.setColour(juce::Colours::white.withAlpha(.06f));
		g.fillRoundedRectangle(v.reduced(4), 3);
	}
	escribir(g, fx::division(std::min(juce::roundToInt(m_valor), int(hasta()))), v.reduced(6), Gruesa, 29 * u, m_color);
	piezas::reflejo(g, v.reduced(4), true);
	r.removeFromTop(ancho - 5);
	escribir(g, rotulo, r.removeFromTop(letra * 1.15f), Media, letra, Claro);
	escribir(g, "Synced", r.removeFromTop(letra * 1.2f), Gruesa, letra, m_color);
}

// ---- Módulo ----------------------------------------------------------------

Efectos::Modulo::Modulo(Procesador& p, const int lugar)
	: on(Boton::ConLuz, "On"), antes(Boton::Izquierda, "Previous effect"), despues(Boton::Derecha, "Next effect"), sync(Boton::ConLuz, "Tempo sync"),
	  vacio(Boton::Comun, "Choose effect"), tipoAntes(Boton::Izquierda, "Previous type"), tipoBoton(Boton::Comun, "-"), tipoDespues(Boton::Derecha, "Next type"), nombre("Effect name " + juce::String(lugar + 1), Crema, Colour(0xff2a231d), false), dinamica(p, lugar), grafico("Effect graph"),
	  m_p(p), m_lugar(lugar), m_e(p.efecto[lugar]), m_color(Claro)
{
	setTitle("Effect " + juce::String(lugar + 1));
	setBounds(modulo(lugar).toNearestInt());
	setInterceptsMouseClicks(false, true);
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);

	on.poner({180, 9, 66, 30});
	antes.poner({9, 50, 30, 34});
	nombre.poner({45, 43, 185, 48});
	nombre.centrado = true;
	despues.poner({236, 50, 30, 34});
	grafico.setBounds(VGrafico.expanded(2).toNearestInt());
	sync.poner({62, 172, 150, 30});
	tipoAntes.poner({26, 171, 32, 32});
	tipoBoton.poner({62, 172, 150, 30});
	tipoBoton.alto = 16;
	tipoBoton.setTooltip("Choose type");
	tipoDespues.poner({216, 171, 32, 32});
	vacio.poner({62, 222, 150, 42});
	vacio.alto = 17;
	const auto paso = [this](Mando& m) {
		m.alEmpezar = [this] { m_p.empezarCambio(); };
		m.alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
	};
	for(int k = 0; k < fx::Perillas; ++k)
	{
		const bool alCostado = k == fx::comp::VolAlta || k == fx::comp::VolMedia || k == fx::comp::VolBaja || k == fx::comp::Nivel || k == fx::comp::Ganancia;
		const auto& f = fx::ficha(fx::Compressor).p[size_t(k)];
		auto& q = compresor[size_t(k)] = std::make_unique<Perilla>(k <= fx::comp::VolBaja ? "" : f.rotulo, Claro, alCostado ? 42.f : Chica, 14.f);	// los volúmenes van al lado de su banda, sin rótulo
		q->ligar(*m_e.p[size_t(k)]);
		q->original = [i = f.inicial] { return i; };
		q->medio = f.medio;
		q->cero = f.cero / 100;
		paso(*q);
	}
	dinamica.setBounds(14, 99, 184, 184);
	dinamica.alEmpezar = [this] { m_p.empezarCambio(); };
	dinamica.alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
	dinamica.perillaTecho = compresor[fx::comp::Techo].get();
	for(int k = 0; k < int(perillas.size()); ++k)
	{
		auto& q = perillas[size_t(k)] = std::make_unique<Perilla>("-", Claro, k < 2 ? Grande : Chica, k < 2 ? 16.f : 14.f);
		q->ligar(*m_e.p[size_t(k)]);
		q->original = [this, k] { return fx::ficha(tipo()).p[size_t(k)].inicial; };
		paso(*q);
	}
	perillas[0]->poner({17 + 60.25f, 210});
	perillas[1]->poner({17 + 180.75f, 210});
	compas.ancho = Grande;
	compas.letra = 16;
	compas.setBounds(perillas[0]->getBounds());
	compas.ligar(*m_e.div);
	compas.efecto = [this] { return tipo(); };
	compas.mueve = m_e.p[0]->paramID;
	paso(compas);
	for(int k = 0; k < 3; ++k)
	{
		auto& b = lados[size_t(k)] = std::make_unique<Boton>(Boton::Lleno, k == 0 ? "A" : k == 1 ? "A + B" : "B");
		b->poner(k == 0 ? Rect(29, 441, 63, 34) : k == 1 ? Rect(96, 441, 83, 34) : Rect(183, 441, 63, 34));
		b->setTooltip(k == 0 ? "Only A goes through" : k == 1 ? "A and B go through" : "Only B goes through");
		b->alto = 16;
		b->onClick = [this, k] { cambiar(*m_e.de, float(k)); };
	}
	vistaLista.setBounds(VLista.reduced(10).toNearestInt());
	vistaLista.setViewedComponent(&lista, false);
	vistaLista.setScrollBarsShown(true, false);
	vistaLista.setScrollBarThickness(12);
	vistaLista.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, Colour(0xff8a7d70));
	vistaLista.setWantsKeyboardFocus(false);
	vistaLista.setMouseClickGrabsKeyboardFocus(false);

	on.onClick = [this] { cambiar(*m_e.on, m_e.on->get() ? 0.f : 1.f); };
	sync.onClick = [this] { cambiar(*m_e.sync, m_e.sync->get() ? 0.f : 1.f); };
	sync.setTooltip("Follow the tempo of your project");
	nombre.onClick = [this] { if(!llevando || !llevando()) abrir(!m_abierta); };
	vacio.onClick = [this] { abrir(!m_abierta); };
	nombre.setTooltip("Click to choose, drag to move");
	asa.setBounds(24, 8, 150, 33);
	asa.setTitle("Move effect " + juce::String(lugar + 1));
	asa.setTooltip("Drag to move this effect");
	asa.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
	addAndMakeVisible(asa);
	const auto mover = [this](int d) {	// salta los que todavía no están
		int i = int(std::find(std::begin(fx::Orden), std::end(fx::Orden), tipo()) - std::begin(fx::Orden));
		do
			i = (i + d + fx::Tipos) % fx::Tipos;
		while(!fx::ficha(fx::Orden[i]).hecho);
		elegir(fx::Orden[i]);
	};
	antes.onClick = [mover] { mover(-1); };
	despues.onClick = [mover] { mover(1); };
	lista.alElegir = [this](int i) {
		if(m_formas)
			elegirOpcion(i);
		else
			elegir(m_tipos[size_t(i)]);
	};
	tipoAntes.onClick = [this] { elegirOpcion((opcion() + opciones() - 1) % opciones()); };
	tipoDespues.onClick = [this] { elegirOpcion((opcion() + 1) % opciones()); };
	tipoBoton.onClick = [this] {
		if(m_formas)
			return abrir(false);
		if(alAbrir)
			alAbrir();
		m_formas = true;
		refrescar();
	};
	grafico.pintar = [this](Graphics& g, Rect r) { dibujar(g, r); };

	for(auto* c : std::initializer_list<juce::Component*>{&on, &antes, &nombre, &despues, &grafico, &sync, &vacio, &compas, &tipoAntes, &tipoBoton, &tipoDespues})
		addAndMakeVisible(c);
	for(auto& q : perillas)
		addAndMakeVisible(*q);
	for(auto& q : compresor)
		addChildComponent(*q);
	addChildComponent(dinamica);
	for(auto& b : lados)
		addAndMakeVisible(*b);
	addChildComponent(vistaLista);

	const auto atar = [this](juce::RangedAudioParameter& q) { m_atas.push_back(std::make_unique<juce::ParameterAttachment>(q, [this](float) { refrescar(); })); };
	for(auto* q : std::initializer_list<juce::RangedAudioParameter*>{m_e.tipo, m_e.on, m_e.de, m_e.sync, m_e.div, m_e.modo, m_p.efectos})
		atar(*q);
	for(auto* q : m_e.p)
		atar(*q);
	for(auto& b : m_e.puntos)	// la pantalla
		for(auto* q : b)
			m_atas.push_back(std::make_unique<juce::ParameterAttachment>(*q, [this](float) { dinamica.repaint(); }));
	refrescar();
}

void Efectos::Modulo::cambiar(juce::RangedAudioParameter& p, const float v)
{
	m_p.empezarCambio();
	p.beginChangeGesture();
	p.setValueNotifyingHost(p.convertTo0to1(v));
	p.endChangeGesture();
	m_p.terminarCambio();
}

void Efectos::Modulo::elegir(const int t)
{
	m_abierta = m_formas = false;
	if(t != tipo())
	{
		m_p.empezarCambio();
		m_p.ponerEfecto(m_lugar, t);
		m_p.terminarCambio();
	}
	refrescar();
}

void Efectos::Modulo::elegirOpcion(const int i)
{
	m_formas = false;
	if(const int n = opciones(); n && i != opcion())
		tipo() == fx::Compressor ? cambiar(*m_e.modo, float(i)) : cambiar(*m_e.p[2], fx::valorOpcion(i, n));
	refrescar();
}

void Efectos::Modulo::abrir(const bool a)
{
	if(!a && m_formas)
	{
		m_formas = false;
		refrescar();
	}
	if(a == m_abierta)
		return;
	if(a && alAbrir)
		alAbrir();	// una sola a la vez
	m_abierta = a;
	refrescar();
}

void Efectos::Modulo::llenar(std::vector<Grilla::Item> items)
{
	const int n = int(items.size()), alto = vistaLista.getHeight();
	int cual = 0;
	for(int i = 0; i < n; ++i)
		if(items[size_t(i)].elegido)
			cual = i;
	const bool barra = float(n) * (Renglon + 6) > float(alto);
	lista.medidas(float(vistaLista.getWidth() - (barra ? 16 : 0)), Renglon, 6);
	lista.mostrar(std::move(items), 1, 0, m_color, Oscuro, {});
	vistaLista.setViewPosition(0, std::max(0, int(lista.lugar(cual).getCentreY()) - alto / 2));	// el que suena, a la vista
}

void Efectos::Modulo::refrescar()
{
	const int t = tipo(), de = m_e.de->getIndex();
	const auto& f = fx::ficha(t);
	const int opc = opciones();
	const bool esComp = t == fx::Compressor;
	if(m_formas && !opc)
		m_formas = false;
	const bool hay = t != fx::Vacio, suyo = m_e.on->get(), prendido = suyo && m_p.efectos->get(), conSync = f.conTempo && m_e.sync->get(), aLaVista = hay && f.hecho && !m_abierta && !m_formas;
	const auto c = de == fx::Ambos ? Claro : colorDe(de == fx::SoloB);
	const int visto = t | de << 8 | int(prendido) << 10 | int(m_abierta) << 11 | int(conSync) << 12 | int(m_formas) << 13 | (opc ? opcion() : 0) << 14 | int(suyo) << 24;
	if(visto != m_visto)
	{
		m_visto = visto;
		m_color = c;
		if(hay && de != fx::Ambos)	// del color del lado; con los dos, crema
			nombre.colores(c, tintaDe(de == fx::SoloB));
		else
			nombre.colores(Crema, Colour(0xff2a231d));
		nombre.mostrar(f.nombre, {}, {}, hay && prendido);
		on.setVisible(hay);
		asa.setVisible(hay);
		on.setToggleState(suyo, juce::dontSendNotification);
		vacio.setVisible(!hay && !m_abierta);
		for(auto* b : {&tipoAntes, &tipoBoton, &tipoDespues})
		{
			b->setVisible(aLaVista && opc);
			b->color(c);
			b->setAlpha(prendido ? 1.f : .4f);
			b->poner(b == &tipoAntes ? Rect(26, esComp ? 295.f : 171.f, 32, 32) : b == &tipoBoton ? Rect(62, esComp ? 296.f : 172.f, 150, 30) : Rect(216, esComp ? 295.f : 171.f, 32, 32));
		}
		if(opc)
			tipoBoton.setButtonText(nombreOpcion(opcion()));
		tipoBoton.setTooltip(esComp ? "Choose mode" : "Choose type");
		grafico.setVisible(aLaVista && !esComp);
		sync.setVisible(aLaVista && f.conTempo);
		sync.setToggleState(conSync, juce::dontSendNotification);
		compas.setVisible(aLaVista && conSync);
		compas.rotulo = f.p[0].texto ? f.p[0].rotulo : "";
		const float alfa = prendido ? 1.f : .4f;
		int chicas = 0, cual = 0;
		refrescarCompresor(aLaVista && esComp, alfa);
		for(int k = 2; k < int(perillas.size()); ++k)
			chicas += f.p[size_t(k)].texto && !f.p[size_t(k)].opciones;
		for(const int k : t == fx::Eq ? std::array{0, 1, 2, 3, 5, 4} : std::array{0, 1, 2, 3, 4, 5})	// Mid Q, al lado de Mid Freq
		{
			auto& q = *perillas[size_t(k)];
			const bool va = f.p[size_t(k)].texto && !f.p[size_t(k)].opciones;
			q.setVisible(aLaVista && va && !esComp && !(k == 0 && conSync));
			if(!va)
				continue;
			q.rotulo(f.p[size_t(k)].rotulo);
			q.medio = f.p[size_t(k)].medio;
			q.aPasos = {};
			if(k == 0 && tipo() == fx::Delay)	// Time, de a 1 ms
				q.aPasos = [](float v, int n) { return fx::mover(fx::Delay, 0, v, n); };
			q.cero = f.p[size_t(k)].cero / 100;
			q.color(c);
			q.setAlpha(alfa);
			if(k >= 2)	// repartidas a lo ancho
			{
				const float ancho = chicas > 3 ? 265.f : 241.f, libre = (ancho - 66 * float(chicas)) / float(chicas + 1);	// cuatro entran justas
				q.poner({(Ancho - ancho) / 2 + libre + 33 + float(cual++) * (66 + libre), 343});
			}
			q.repaint();	// el mismo valor se lee distinto en cada efecto
		}
		for(int k = 0; k < 3; ++k)
		{
			auto& b = *lados[size_t(k)];
			b.setVisible(aLaVista);
			b.setToggleState(k == de, juce::dontSendNotification);
			b.color(c);
			b.setAlpha(alfa);
		}
		for(auto* b : {&on, &sync})
			b->color(c);
		compas.color(c);
		for(auto* q : std::initializer_list<juce::Component*>{&grafico, &sync, &compas})
			q->setAlpha(alfa);
		compas.repaint();
		if((esComp || ((t == fx::Phaser || t == fx::Flanger) && prendido)) && aLaVista)
			startTimerHz(30);
		else
			stopTimer();
		lista.setVisible(m_abierta || m_formas);
		vistaLista.setVisible(m_abierta || m_formas);
		if(m_formas)	// los tipos, con sus nombres
		{
			std::vector<Grilla::Item> items;
			for(int k = 0; k < opc; ++k)
				items.push_back({{}, nombreOpcion(k), k == opcion()});
			llenar(std::move(items));
		}
		else if(m_abierta)
		{
			std::vector<Grilla::Item> items;
			m_tipos.clear();
			for(const int x : fx::Orden)	// el vacío, al final
				if(fx::ficha(x).hecho)
				{
					m_tipos.push_back(x);
					items.push_back({{}, fx::ficha(x).nombre, x == t});
				}
			llenar(std::move(items));
			if(!hay)	// en un lugar vacío, desde el principio
				vistaLista.setViewPosition(0, 0);
		}
		repaint();
		if(alCambiar) alCambiar();
	}
	std::vector<int> clave{visto, m_e.div->getIndex(), tipo() == fx::Filter && m_p.filtraNotas(m_lugar)};
	for(const auto* q : m_e.p)
		clave.push_back(juce::roundToInt(q->get() * 10));
	if(esComp)
		dinamica.repaint();
	grafico.mostrar(std::move(clave));
}

void Efectos::Modulo::refrescarCompresor(const bool aLaVista, const float alfa)
{
	using namespace fx::comp;
	const int modo = m_e.modo->getIndex(), n = CuantasBandas[modo];
	dinamica.setVisible(aLaVista);
	dinamica.setAlpha(alfa);
	dinamica.color(m_color);
	const auto alCostado = [](int k) { return k <= VolBaja || k == Nivel || k == Ganancia; };
	int abajo = 0, cual = 0;
	for(int k = 0; k < fx::Perillas; ++k)
		abajo += usa(modo, k) && !alCostado(k);
	for(const int k : {VolAlta, VolMedia, VolBaja, Nivel, Ganancia, Division, Techo, Ataque, Suelta, Mezcla})
	{
		auto& q = *compresor[size_t(k)];
		q.setVisible(aLaVista && usa(modo, k));
		if(!q.isVisible())
			continue;
		q.color(m_color);
		q.setAlpha(alfa);
		if(alCostado(k))	// al lado de su banda, de la más aguda a la más grave
		{
			const float alto = 184 / float(n), y = 99 + alto * (float(k == VolMedia ? 1 : k == VolBaja ? n - 1 : 0) + .5f);
			q.poner({232, y - (k <= VolBaja ? 28.f : 36.f)});
		}
		else
		{
			const float ancho = abajo > 3 ? 265.f : 241.f, libre = (ancho - 66 * float(abajo)) / float(abajo + 1);
			q.poner({(Ancho - ancho) / 2 + libre + 33 + float(cual++) * (66 + libre), 343});
		}
	}
}

void Efectos::Modulo::paint(Graphics& g)
{
	const bool vive = tipo() != fx::Vacio && m_e.on->get() && m_p.efectos->get();
	{
		const Graphics::ScopedSaveState guarda(g);	// la franja de arriba, con las esquinas de la placa
		g.reduceClipRegion(0, 0, int(Ancho), 4);
		g.setColour(vive ? m_color : m_color.interpolatedWith(Oscuro, .65f));
		g.fillRoundedRectangle(Cara, 6);
	}
	const auto izq = juce::Justification::centredLeft;
	escribir(g, juce::String(m_lugar + 1), {29, 9, 40, 34}, Gruesa, 38, juce::Colours::black.withAlpha(.5f), izq);
	escribir(g, juce::String(m_lugar + 1), {29, 7, 40, 34}, Gruesa, 38, m_color, izq);
	if(m_abierta || m_formas)
		pantallita(g, VLista);
}

// Dibujos orientativos: cada perilla se tiene que notar. Las cuentas son las de la maqueta.
void Efectos::Modulo::dibujar(Graphics& g, const Rect r) const
{
	const auto v = r.reduced(6);
	pantallita(g, r.reduced(2));
	int porNota = 0;	// -1 y 1: el cartel va a la izquierda o a la derecha, donde la curva deja lugar
	{
		const Graphics::ScopedSaveState guarda(g);
		g.reduceClipRegion(v.toNearestInt());
		constexpr float W = 236, H = 112, M = H / 2;
		g.addTransform(juce::AffineTransform::scale(v.getWidth() / W, v.getHeight() / H).translated(v.getX(), v.getY()));
		const auto P = [this](int k) { return m_e.p[size_t(k)]->get() / 100; };
		const auto raya = [&](float x, float y0, float y1, float ancho, float alfa = 1) {
			g.setColour(m_color.withAlpha(alfa));
			g.fillRect(x - ancho / 2, y0, ancho, y1 - y0);
		};
		const auto linea = [&](const std::function<float(float)>& f) {	// a lo ancho, x de 0 a 1
			juce::Path p;
			for(int i = 0; i <= 240; ++i)
			{
				const float x = float(i) / 240;
				const juce::Point<float> q(8 + x * (W - 16), std::clamp(f(x), 4.f, H - 4));
				i ? p.lineTo(q) : p.startNewSubPath(q);
			}
			return p;
		};
		g.setColour(juce::Colours::white.withAlpha(.15f));
		if(tipo() == fx::Filter)	// el 0 dB
			g.fillRect(8.f, 29.5f, W - 16, 1.f);
		else if(tipo() != fx::Phaser && tipo() != fx::Flanger)
			g.fillRect(8.f, M - .5f, W - 16, 1.f);
		switch(tipo())
		{
		case fx::Chorus:
			for(const int lado : {-1, 1})
			{
				juce::Path p;
				for(int i = 0; i <= 240; ++i)
				{
					const float x = float(i) / 240, vueltas = 1 + 6 * (m_e.sync->get() ? fx::lugarDivision(tipo(), m_e.div->getIndex()) : P(0));
					const juce::Point<float> q(8 + x * (W - 16), M - (10 + 34 * P(2)) * std::sin((x * vueltas + float(lado) * .25f * P(3)) * 2 * piezas::Pi));
					i ? p.lineTo(q) : p.startNewSubPath(q);
				}
				g.setColour(m_color.withAlpha((.2f + .6f * P(1)) * (.45f + .55f * P(4))));
				g.strokePath(p, juce::PathStrokeType(2 - P(5)));	// con Low Cut, más fina
			}
			{
				juce::Path medio;
				medio.startNewSubPath(8, M);
				medio.lineTo(W - 8, M);
				piezas::curva(g, medio, {0, 0, W, H}, m_color, true, 2);
			}
			break;
		case fx::Delay:
		{
			const float paso = m_e.sync->get() ? .06f + .03f * float(m_e.div->getIndex()) : .05f + .28f * P(0), q = P(3);
			raya(16, M - 46, M + 46, 5);
			float a = 46 * (.25f + .75f * P(1));
			for(int i = 1; i < 18 && paso * float(i) < .96f && a > 1; ++i, a *= P(2))
				raya(16 + paso * float(i) * (W - 24), M - a * (i % 2 ? 1 : 1 - q), M + a * (i % 2 ? 1 - q : 1), 5 - 3 * P(5));	// con Low Cut, más finas
			break;
		}
		case fx::Reverb:
		{
			const float x0 = 20 + 50 * P(3), cae = 12 + 190 * P(0);
			raya(14, M - 46, M + 46, 4);
			int i = 0;
			for(float x = x0; x < W - 6; x += 3 + 4 * P(2), ++i)
				if(const float a = 46 * (.25f + .75f * P(1)) * std::exp(-(x - x0) / cae * 2.2f) * (.72f + .28f * std::sin(float(i) * 12.9f)); a > .7f)
					raya(x, M - a, M + a, 2.4f - 1.4f * P(5), .35f + .65f * std::exp(-(x - x0) / W * 3 * (1 - P(4))));
			break;
		}
		case fx::Phaser:	// la respuesta de los seis pasos, de 20 Hz a 20 kHz, en el punto donde va ahora
		{
			const float cen = std::log10(5 * std::pow(80.f, P(4))) / 3, d = P(2) / 2, r = .85f * fx::vueltas(m_e.p[3]->get()), a = std::abs(r), q = P(1);
			const auto X = [&](float x) { return 8 + std::clamp(x, 0.f, 1.f) * (W - 16); };
			g.setColour(m_color.withAlpha(.35f));
			g.drawLine(X(cen - d), H - 6, X(cen + d), H - 6, 3);
			for(const int izq : {0, 1})	// con Stereo, una curva por canal: la izquierda, adelantada y más tenue
			{
			if(izq && P(5) == 0)
				break;
			const auto tinta = m_color.withAlpha(izq ? .5f : 1.f);
			const float ahora = std::clamp(cen + d * std::sin((m_p.faseEfecto(m_lugar) + float(izq) * P(5) / 2) * 2 * piezas::Pi), 0.f, 1.f), fc = 20 * std::pow(1000.f, ahora);
			const auto db = [&](float x) {
				const auto ap = std::polar(1.f, -12 * std::atan(20 * std::pow(1000.f, x) / fc));
				const auto h = (1 - q * (1 - .5f * (1 - .5f * a) / (1 + a))) + q / 2 * (1 - .5f * a) * ap / (1.f - r * ap) * invertido(r, 20 * std::pow(1000.f, x)) * invertido(r, 20 * std::pow(1000.f, x), fx::AgudosQuedan);
				return 10 * std::log10(std::max(1e-5f, std::norm(h)));
			};
			piezas::curva(g, linea([&](float x) { return 36 - 2.1f * db(x); }), {0, 0, W, H}, tinta, true, 2);
			g.setColour(tinta);
			g.fillEllipse(juce::Rectangle<float>(8, 8).withCentre({X(ahora), H - 6}));
			}
			break;
		}
		case fx::Flanger:	// el peine: de 0 a 2,5 kHz, donde va ahora. Con más de 24 dientes no se vería nada.
		{
			const auto p = fx::peine(m_e.p[1]->get(), m_e.p[3]->get());
			for(const int izq : {1, 0})
			{
				if(izq && P(5) == 0)
					continue;
				const float onda = std::sin((m_p.faseEfecto(m_lugar) + float(izq) * P(5) / 2) * 2 * piezas::Pi);
				const float d = std::min(.0096f, float(fx::demoraFlanger(m_e.p[4]->get(), m_e.p[2]->get(), onda)) + 1 / 48000.f);
				piezas::curva(g, linea([&](float x) {
					const auto z = std::polar(1.f, -2 * piezas::Pi * 2500 * x * d);
					return 46 - 2.1f * 10 * std::log10(std::max(1e-5f, std::norm(p.seco + p.mojado * z / (1.f - p.vuelve * z) * invertido(p.vuelve, 2500 * x))));
				}), {0, 0, W, H}, m_color.withAlpha(izq ? .5f : 1.f), true, 2);
			}
			break;
		}
		case fx::Tremolo:	// arriba la izquierda, abajo la derecha: Stereo corre sólo la izquierda
		{
			const float vueltas = 1 + 6 * (m_e.sync->get() ? fx::lugarDivision(tipo(), m_e.div->getIndex()) : P(0));
			const auto env = [&](float x) { return 1 - P(4) * P(1) * (.5f + .5f * fx::ondaTremolo(m_e.p[2]->get(), x)); };
			piezas::curva(g, linea([&](float x) { return M - 6 - 42 * env(x * vueltas + P(3) * .5f); }), {0, 0, W, H}, m_color, true, 2);
			piezas::curva(g, linea([&](float x) { return M + 48 - 42 * env(x * vueltas); }), {0, 0, W, H}, m_color, true, 2);	// para el mismo lado que la de arriba
			escribir(g, "L", {8, M - 16, 14, 14}, Media, 12, Suave);
			escribir(g, "R", {8, M + 2, 14, 14}, Media, 12, Suave);
			break;
		}
		case fx::Eq:
		{
			const float bajo = m_e.p[0]->get() * .3f - 15, alto = m_e.p[1]->get() * .3f - 15, medio = m_e.p[2]->get() * .3f - 15, nivel = m_e.p[4]->get() * .24f - 12;
			const float A = std::pow(10.f, medio / 40), Q = fx::valorQ(m_e.p[5]->get());
			const auto campana = [&](float x) {	// la de verdad: 200 Hz a 6 kHz ocupan ,44 del ancho
				const float f = std::pow(30.f, (x - .28f - .44f * P(3)) / .44f), a = (1 - f * f) * (1 - f * f), n = f / Q;
				return 10 * std::log10((a + n * n * A * A) / (a + n * n / (A * A)));
			};
			const auto b = [](float x) { return 1 / (1 + std::exp(x)); };
			piezas::curva(g, linea([&](float x) {
				return M - 1.9f * (bajo * b((x - .22f) * 22) + alto * b((.78f - x) * 22) + campana(x) + nivel);
			}), {0, 0, W, H}, m_color, true, 2);
			break;
		}
		case fx::Crush:	// la onda original, y la escalonada
		{
			const float e = std::pow(2.f, std::round(4 + .12f * m_e.p[0]->get()) / 2.2f), z = 10 + 90 * P(2), a = 40 * std::pow(10.f, (m_e.p[3]->get() * .24f - 12) / 40);
			const auto S = [](float x) { return std::sin(x * 2 * piezas::Pi); };
			g.setColour(m_color.withAlpha(.3f));
			g.strokePath(linea([&](float x) { return M - a * S(x * 1.5f); }), juce::PathStrokeType(2));
			piezas::curva(g, linea([&](float x) { return M - a * std::round(S(std::floor(x * z) / z * 1.5f) * e) / e; }), {0, 0, W, H}, m_color, true, 2);
			break;
		}
		case fx::Drive:	// lo que sale según lo que entra, con la forma de verdad: de -1 a 1 a lo ancho
		{
			constexpr int N = 121;
			float y[N];
			fx::curvaDrive(opcion(), m_e.p[0]->get(), N, y);
			const float m = P(1), nivel = std::pow(10.f, (fx::nivelDrive(m_e.p[4]->get()) + fx::compensaDrive(opcion(), m_e.p[0]->get())) / 20);
			g.setColour(m_color.withAlpha(.3f));
			g.strokePath(linea([&](float x) { return M - 44 * (2 * x - 1); }), juce::PathStrokeType(1.5f));
			piezas::curva(g, linea([&](float x) {
				const float i = x * (N - 1), a = y[int(i)], b = y[std::min(int(i) + 1, N - 1)], s = a + (b - a) * (i - std::floor(i));
				return M - 44 * std::clamp((1 - m) * (2 * x - 1) + m * nivel * s, -1.2f, 1.2f);
			}), {0, 0, W, H}, m_color, true, 2);
			break;
		}
		case fx::Filter:	// la respuesta del filtro de verdad, de 20 Hz a 20 kHz; arriba +24 dB, abajo -60
		{
			constexpr int N = 60;
			float db[N];
			fx::respuestaFiltro(opcion(), m_e.p[0]->get(), m_e.p[1]->get(), N, db);
			const float m = P(3), nivel = fx::nivelFiltro(m_e.p[4]->get());
			piezas::curva(g, linea([&](float x) {
				const float i = x * (N - 1), a = db[int(i)], b = db[std::min(int(i) + 1, N - 1)], d = a + (b - a) * (i - std::floor(i));
				const float h = (1 - m) + m * std::pow(10.f, d / 20);
				return 30 - 1.3f * (20 * std::log10(std::max(h, 1e-4f)) + nivel);
			}), {0, 0, W, H}, m_color, true, 2);
			if(m_p.filtraNotas(m_lugar))
				porNota = db[0] > db[N - 1] - 1 ? -1 : 1;
			break;
		}
		default: break;
		}
	}
	if(porNota)
		escribir(g, "Per note", v.reduced(8, 3).removeFromBottom(16), Media, 13, m_color.withAlpha(.85f), porNota < 0 ? juce::Justification::centredLeft : juce::Justification::centredRight);
	piezas::reflejo(g, v, true);
}

// ---- Pestaña ---------------------------------------------------------------

Efectos::Efectos(Procesador& p) : todos(Boton::ConLuz, "All effects"), m_p(p)
{
	setSize(1240, 790);
	setInterceptsMouseClicks(false, true);
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);
	vista.setBounds(Ventanita.toNearestInt());
	vista.setInterceptsMouseClicks(false, true);
	vista.setComponentID("recorta");	// lo que queda afuera no lleva arcos: ver Capa::recorrer
	addAndMakeVisible(vista);
	placas.setSize(int(fx::Lugares * Paso) + 16, int(Ventanita.getHeight()));
	placas.setInterceptsMouseClicks(false, false);
	placas.setBufferedToImage(true);
	vista.addAndMakeVisible(placas);
	riel.setBounds(Barra.withTrimmedLeft(140).withTrimmedRight(140).toNearestInt());
	riel.setTitle("Scroll effects");
	riel.setTooltip("Drag to see the other effects");
	riel.setWantsKeyboardFocus(false);
	riel.setMouseClickGrabsKeyboardFocus(false);
	addAndMakeVisible(riel);
	for(int i = 0; i < fx::Lugares; ++i)
	{
		modulos[size_t(i)] = std::make_unique<Modulo>(p, i);
		modulos[size_t(i)]->alAbrir = [this] { cerrarListas(); };
		modulos[size_t(i)]->alCambiar = [this] { riel.repaint(); };
		modulos[size_t(i)]->llevando = [this] { return llevando(); };
		for(juce::Component* c : std::initializer_list<juce::Component*>{&modulos[size_t(i)]->asa, &modulos[size_t(i)]->nombre})
			c->addMouseListener(this, false);
		vista.addChildComponent(*modulos[size_t(i)]);
	}
	acomodar();
	todos.poner({Barra.getRight() - 131, Barra.getY() + 3, 118, 28});
	todos.setTooltip("Turn all effects off or on. Each one keeps its own switch");
	todos.onClick = [&p] {
		auto& q = *p.efectos;
		p.empezarCambio();
		q.beginChangeGesture();
		q.setValueNotifyingHost(q.get() ? 0.f : 1.f);
		q.endChangeGesture();
		p.terminarCambio();
	};
	m_ata = std::make_unique<juce::ParameterAttachment>(*p.efectos, [this](float v) { todos.setToggleState(v > .5f, juce::dontSendNotification); });
	m_ata->sendInitialUpdate();
	addAndMakeVisible(todos);
	m_llevado.setInterceptsMouseClicks(false, false);
	m_llevado.setBounds(getLocalBounds());
	addChildComponent(m_llevado);
}

// ---- La fila ---------------------------------------------------------------

Rect Efectos::casa(const int i) const { return modulo(i).translated(-m_x * Paso, 0); }

void Efectos::correr(const float a, const bool suave)
{
	constexpr float Tope = fx::Lugares - Ven;
	const float x = juce::jlimit(0.f, Tope, a);
	m_fin = juce::roundToInt(x);
	if(suave && isShowing())
	{
		startTimerHz(60);
		return;
	}
	stopTimer();
	m_x = suave ? float(m_fin) : x;
	acomodar();
	riel.repaint();
	if(alMover) alMover();
}

void Efectos::timerCallback()
{
	m_x += (float(m_fin) - m_x) * .28f;
	if(std::abs(float(m_fin) - m_x) < .004f)
	{
		m_x = float(m_fin);
		stopTimer();
	}
	acomodar();
	if(llevando())
		m_llevado.repaint();
	riel.repaint();
	if(alMover) alMover();
}

void Efectos::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	if(std::abs(w.deltaX) > std::abs(w.deltaY) || e.mods.isShiftDown())
		riel.mouseWheelMove(e, w);
}

void Efectos::Placas::paint(Graphics& g)
{
	for(int i = 0; i < fx::Lugares; ++i)
	{
		const Rect r(16 + float(i) * Paso, Y0 - Ventanita.getY(), Ancho, Alto);
		if(!g.clipRegionIntersects(r.expanded(16, 8).getSmallestIntegerContainer()))
			continue;
		piezas::placa(g, r, 6, Placa);
		for(const float x : {13.f, Ancho - 13})
			for(const float y : {16.f, Alto - 12})
				if(const Punto c(r.getX() + x, r.getY() + y); g.clipRegionIntersects(Rect(16, 16).withCentre(c).getSmallestIntegerContainer()))
					piezas::tornillo(g, c, 5, (x + float(i) * 97) * .7f + y);
		if(i)	// para dónde va el sonido
		{
			juce::Path f;
			const float y = r.getCentreY();
			f.addTriangle(r.getX() - 12, y - 9, r.getX() - 3.5f, y, r.getX() - 12, y + 9);
			g.setColour(juce::Colours::black.withAlpha(.6f));
			g.fillPath(f, juce::AffineTransform::translation(0, 1.5f));
			g.setColour(Colour(0xffb9afa3));
			g.fillPath(f);
		}
	}
}

void Efectos::Riel::paint(Graphics& g)
{
	const auto r = pastilla();
	const float parte = r.getWidth() / fx::Lugares;
	piezas::hundido(g, r, r.getHeight() / 2, Colour(0xff17120f));
	const auto tapa = Rect(r.getX() + m_e.m_x * parte, r.getY(), parte * Ven, r.getHeight()).reduced(3);
	piezas::tecla(g, piezas::redondeado(tapa, tapa.getHeight() / 2), estilo(Claro), isMouseOver() && !m_agarrado, false);
	for(int i = 0; i < fx::Lugares; ++i)
	{
		const auto& e = m_e.m_p.efecto[i];
		const Punto c(r.getX() + (float(i) + .5f) * parte, r.getCentreY());
		if(e.tipo->getIndex() == fx::Vacio)
		{
			g.setColour(Colour(0xff9c9186));
			g.drawEllipse(Rect(8, 8).withCentre(c), 1.5f);
			continue;
		}
		const int de = e.de->getIndex();
		const bool vive = e.on->get() && m_e.m_p.efectos->get();
		g.setColour(juce::Colours::black.withAlpha(.5f));
		g.fillPath(piezas::circulo(c.translated(0, 1), 4.7f));
		g.setColour((de == fx::Ambos ? Claro : colorDe(de == fx::SoloB)).interpolatedWith(Oscuro, vive ? 0.f : .6f));
		g.fillPath(piezas::circulo(c, 4.5f));
	}
}

void Efectos::Riel::mouseDown(const juce::MouseEvent& e)
{
	m_agarrado = false;
	const auto r = pastilla().expanded(8, 4);
	if(!e.mods.isLeftButtonDown() || !r.contains(e.position))
		return;
	const float parte = pastilla().getWidth() / fx::Lugares;
	const int i = juce::jlimit(0, fx::Lugares - 1, int((e.position.x - pastilla().getX()) / parte)), n = m_e.m_fin;
	if(i < n || i >= n + Ven)
		return m_e.correr(float(i < n ? i : i - Ven + 1));
	m_agarrado = true;
	m_x0 = e.position.x;
	m_v0 = m_e.m_x;
}

void Efectos::Riel::mouseDrag(const juce::MouseEvent& e)
{
	if(m_agarrado)
		m_e.correr(m_v0 + (e.position.x - m_x0) / (pastilla().getWidth() / fx::Lugares), false);
}

void Efectos::Riel::mouseUp(const juce::MouseEvent&)
{
	if(std::exchange(m_agarrado, false))
		m_e.correr(m_e.m_x);	// siempre en módulos enteros
}

void Efectos::Riel::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
	const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
	const auto ahora = juce::Time::getMillisecondCounter();
	if(d == 0 || ahora - m_giro < 120)	// un panel táctil manda muchos seguidos
		return;
	m_giro = ahora;
	m_e.correr(float(m_e.m_fin + ((d < 0) != w.isReversed ? 1 : -1)));
}

// ---- Arrastrar un módulo ---------------------------------------------------

void Efectos::Asa::paint(Graphics& g)
{
	g.setColour(isMouseOverOrDragging() ? Claro : Colour(0xff9c9186));
	for(int i = 0; i < 3; ++i)
		for(int k = 0; k < 2; ++k)
			g.fillPath(piezas::circulo({36 + float(k) * 6, 9.5f + float(i) * 6.5f}, 1.7f));
}

void Efectos::mouseDown(const juce::MouseEvent& e)
{
	m_toca = -1;
	if(!e.mods.isLeftButtonDown())
		return;
	for(int i = 0; i < fx::Lugares; ++i)
		if(auto& m = *modulos[size_t(i)]; (e.eventComponent == &m.asa || e.eventComponent == &m.nombre) && m.tipo() != fx::Vacio)
			m_toca = i;
	m_desde = e.getEventRelativeTo(this).position;
}

void Efectos::mouseDrag(const juce::MouseEvent& e)
{
	const auto p = e.getEventRelativeTo(this).position;
	if(m_toca >= 0 && !llevando() && p.getDistanceFrom(m_desde) >= 6)
	{
		cerrarListas();
		auto& m = *modulos[size_t(m_toca)];
		const float zoom = juce::Component::getApproximateScaleFactorForComponent(this) * 1.5f;
		m_llevado.foto = juce::Image(juce::Image::ARGB, juce::roundToInt((Ancho + 40) * zoom), juce::roundToInt((Alto + 40) * zoom), true);
		{
			Graphics g(m_llevado.foto);
			g.addTransform(juce::AffineTransform::translation(20, 20).scaled(zoom));
			piezas::sombra(g, piezas::redondeado(Cara, 6), 12, .75f);
			piezas::placa(g, Cara, 6, Placa);
			m.paintEntireComponent(g, true);
		}
		m_lleva = m_a = m_toca;
		m_salio = casa(m_lleva);
		m_borde = 0;
		m.setAlpha(0);
		m_llevado.setVisible(true);
		m_llevado.toFront(false);
		if(alLlevar) alLlevar(true);
	}
	if(llevando())
		llevar(p);
}

void Efectos::llevar(const Punto p)
{
	m_punto = p;
	const float x = juce::jlimit(X0 - 12, modulo(Ven - 1).getX() + 12, m_salio.getX() + p.x - m_desde.x);
	m_llevado.r = m_salio.withPosition(x, m_salio.getY() + juce::jlimit(-10.f, 14.f, p.y - m_desde.y));
	m_a = juce::jlimit(0, fx::Lugares - 1, juce::roundToInt((x - X0) / Paso) + m_fin);
	acomodar();
	m_llevado.repaint();
}

void Efectos::mouseUp(const juce::MouseEvent&)
{
	m_toca = -1;
	soltar(true);
}

void Efectos::acomodar()
{
	for(int i = 0; i < fx::Lugares; ++i)
	{
		int donde = i;
		if(i == m_lleva)
			donde = m_a;
		else if(llevando())
			donde += i > m_lleva && i <= m_a ? -1 : i < m_lleva && i >= m_a ? 1 : 0;
		const auto r = casa(donde);
		auto& m = *modulos[size_t(i)];
		m.setTopLeftPosition((r.getTopLeft() - Ventanita.getTopLeft()).roundToInt());
		m.setVisible(i == m_lleva || (r.getRight() > Ventanita.getX() + 1 && r.getX() < Ventanita.getRight() - 1));
	}
	placas.setTopLeftPosition(juce::roundToInt(-m_x * Paso), 0);
	if(llevando())
		m_llevado.hueco = casa(m_a);
}

void Efectos::soltar(const bool mueve)
{
	if(!llevando())
		return;
	const int de = std::exchange(m_lleva, -1), a = m_a;
	modulos[size_t(de)]->setAlpha(1);
	m_llevado.setVisible(false);
	m_llevado.foto = {};
	if(mueve && de != a)
	{
		m_p.empezarCambio();
		m_p.moverEfecto(de, a);
		m_p.terminarCambio();
	}
	acomodar();
	if(alLlevar) alLlevar(false);
}

void Efectos::tic()
{
	if(llevando() && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey))
	{
		m_toca = -1;
		soltar(false);
	}
	if(!llevando())
		return;
	// Un rato contra el borde: la fila se corre un lugar, y otro si sigue ahí
	const float x = m_llevado.r.getX();
	const int borde = x <= X0 - 5 && m_fin > 0 ? -1 : x >= modulo(Ven - 1).getX() + 5 && m_fin < fx::Lugares - Ven ? 1 : 0;
	const auto ahora = juce::Time::getMillisecondCounter();
	if(borde != m_borde)
	{
		m_borde = borde;
		m_cuando = ahora;
	}
	else if(borde && ahora - m_cuando >= 450)
	{
		m_cuando = ahora;
		correr(float(m_fin + borde));
		llevar(m_punto);
	}
}

void Efectos::Llevado::paint(Graphics& g)
{
	{
		const Graphics::ScopedSaveState guarda(g);
		g.reduceClipRegion(Ventanita.toNearestInt());
		const auto h = hueco.reduced(1);	// adónde va a caer
		g.setColour(juce::Colours::black.withAlpha(.35f));
		g.fillRoundedRectangle(h, 6);
		g.setColour(Claro.withAlpha(.8f));
		g.drawRoundedRectangle(h, 6, 2);
	}
	g.setOpacity(1);
	g.drawImage(foto, r.expanded(20));
}

void Efectos::cerrarListas()
{
	for(auto& m : modulos)
		m->abrir(false);
}

void Efectos::fondo(Graphics& g)
{
	piezas::placa(g, Barra, 6, Placa);
	escribir(g, "Effects", Barra.withTrimmedLeft(20), Gruesa, 22, Claro, juce::Justification::centredLeft);
}
