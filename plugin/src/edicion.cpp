#include "edicion.h"

#include <algorithm>
#include <cmath>

using namespace panel;

namespace
{
constexpr float X0 = 46, Y1 = 247, Y2 = 445, Alto1 = 190, Alto2 = 190, AnchoCarta = (1148.f - 5 * 8) / 6;
const Rect Sobre(X0, Y1, 462, Alto1), Frec(516, Y1, 202, Alto1), Esc(726, Y1, 312, Alto1), Sal(1046, Y1, 148, Alto1);
const Rect Alg(X0, Y2, 262, Alto2), Tono(316, Y2, 430, Alto2), Lfo(754, Y2, 440, Alto2);
const Rect VSobre(58, Y1 + 31, 194, 149), VFrec(528, Y1 + 30, 178, 38), VEsc(738, Y1 + 30, 288, 38), VAlg(58, Y2 + 30, 146, 150), VTono(328, Y2 + 30, 166, 150), VOnda(766, Y2 + 30, 204, 58);
Rect carta(int n) { return {X0 + float(n - 1) * (AnchoCarta + 8), 155, AnchoCarta, 84}; }
Rect vidrioDeCarta(int n) { const auto r = carta(n); return {r.getX() + 9, r.getY() + 35, r.getWidth() - 74, 42}; }

// La misma cuenta que ScaleLevel en motor/dexed/msfa/dx7note.cc
int escalado(const int nota, const uint8_t* o)
{
	static constexpr int Exp[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 14, 16, 19, 23, 27, 33, 39, 47, 56, 66, 80, 94, 110, 126, 142, 158, 174, 190, 206, 222, 238, 250};
	const int d = nota - o[8] - 17;
	const bool der = d >= 0;
	const int grupo = der ? (d + 1) / 3 : -(d - 1) / 3, prof = o[der ? 10 : 9], curva = o[der ? 12 : 11];
	const int s = curva == 0 || curva == 3 ? grupo * prof * 329 >> 12 : Exp[std::min(grupo, 32)] * prof * 329 >> 15;
	return curva < 2 ? -s : s;
}

juce::String leerFrecuencia(const uint8_t* o)
{
	if(o[17])
	{
		const double hz = std::pow(10., (o[18] & 3) + o[19] / 100.);
		return juce::String(hz, hz < 100 ? 2 : 1) + " Hz";
	}
	return "x " + juce::String((o[18] ? o[18] : .5) * (1 + o[19] / 100.), 2);
}

// Orientativo: más veloz, más vueltas; con Delay tarda en aparecer, y crece con Pitch Mod o Amp Mod
void dibujarOnda(Graphics& g, const Rect r, const uint8_t* lfo, const Colour c)	// desde Speed, como en la voz
{
	static constexpr float Azar[] = {.4f, -.7f, .9f, -.2f, .6f, -.9f};
	const int tipo = lfo[5];
	const auto de0a1 = [](int v) { return float(std::min(v, 99)) / 99; };
	const float vueltas = .75f * std::pow(2.f, 3.6f * de0a1(lfo[0])), espera = .45f * de0a1(lfo[1]), fuerza = .45f + .55f * de0a1(std::max(lfo[2], lfo[3]));
	const float W = r.getWidth() - 8, medio = r.getCentreY(), alto = r.getHeight() * .38f * fuerza;
	const int pasos = int(W * 2);
	juce::Path p;
	for(int i = 0; i <= pasos; ++i)
	{
		const float t = float(i) / float(pasos), x = t * vueltas, f = x - std::floor(x);
		const float y = tipo == 0 ? (f < .5f ? 4 * f - 1 : 3 - 4 * f) : tipo == 1 ? 1 - 2 * f : tipo == 2 ? 2 * f - 1 : tipo == 3 ? (f < .5f ? 1.f : -1.f)
			: tipo == 4 ? std::sin(f * 2 * piezas::Pi) : Azar[int(x * 3) % 6];
		const float entra = espera > 0 ? juce::jlimit(0.f, 1.f, (t - espera) / std::max(.12f, espera * .7f)) : 1.f;
		const Punto q(r.getX() + 4 + W * t, medio - alto * y * entra);
		if(i)
			p.lineTo(q);
		else
			p.startNewSubPath(q);
	}
	piezas::curva(g, p, r, c, true, 2);
}

Envolvente::Datos datos(const uint8_t* p)
{
	Envolvente::Datos d;
	for(size_t i = 0; i < 4; ++i)
	{
		d.r[i] = p[i];
		d.l[i] = p[i + 4];
	}
	return d;
}
}

// ---- Tarjeta ---------------------------------------------------------------

Edicion::Carta::Carta(const int numero) : n(numero), color(Claro), prende(Boton::ConLuz, "On"), nivel({}, Claro, 36, 14), env("Envelope " + juce::String(numero), false, false)
{
	setBounds(carta(n).expanded(Aire).getSmallestIntegerContainer());
	const auto o = -getPosition().toFloat();
	const auto c = carta(n) + o;
	prende.poner({c.getRight() - 60, c.getY() + 4, 54, 21});	// entre el botón y la perilla queda lugar para el arco de la modulación
	prende.setTitle("Operator " + juce::String(n) + " on");
	nivel.poner({c.getRight() - 33, c.getY() + 33});
	env.setBounds((vidrioDeCarta(n) + o).reduced(3).toNearestInt());
	for(auto* q : std::initializer_list<juce::Component*>{&prende, &nivel, &env})
		addAndMakeVisible(q);
	setMouseCursor(juce::MouseCursor::PointingHandCursor);
	setTooltip("Right-click to copy or paste this operator");
}

void Edicion::Carta::mouseDown(const juce::MouseEvent& e)
{
	if(e.mods.isPopupMenu())
	{
		if(alMenu) alMenu(e.getEventRelativeTo(getParentComponent()->getParentComponent()).position);
	}
	else if(e.mods.isLeftButtonDown() && alElegir)
		alElegir();
}

void Edicion::Carta::paint(Graphics& g)
{
	const auto c = carta(n) - getPosition().toFloat();
	if(elegida)
	{
		for(const float e : {5.f, 3.f, 1.f})
		{
			g.setColour(color.withAlpha(.10f));
			g.drawRoundedRectangle(c.expanded(e / 2), 6 + e / 2, 2 + e);
		}
		g.setColour(color);
		g.drawRoundedRectangle(c.reduced(1), 5, 2.4f);
	}
	const float a = on ? 1.f : .45f;
	const auto izq = juce::Justification::centredLeft;
	escribir(g, juce::String(n), {c.getX() + 10, c.getY() + 3, 20, 30}, Gruesa, 29, (sale ? color : Claro).withAlpha(a), izq);
	if(avisa)
		puntoAviso(g, {c.getX() + 93, c.getY() + 18});
	escribir(g, sale ? "Carrier" : "Modulator", {c.getX() + 31, c.getY() + 5, 72, 28}, Media, 14, Suave.withAlpha(a), izq);
}

// ---- Pestaña ---------------------------------------------------------------

Edicion::Edicion(Procesador& p)
	: editA(Boton::Lleno, "Edit A", ColorA), editB(Boton::Lleno, "Edit B", ColorB), copiar(Boton::Comun, "Copy to B"), guarda(Boton::Comun, "Save voice"),
	  visor("Preset", ColorA, tintaDe(0), false), env("Operator envelope", true, false), tono("Pitch envelope", true, true),
	  frecuencia("Frequency"), escala("Keyboard scaling"), algoritmo("Algorithm"), onda("LFO wave"),
	  relacion(Boton::ConLuz, "Ratio"), fija(Boton::ConLuz, "Fixed"), curvaIzq(Boton::Comun, "Left curve"), curvaDer(Boton::Comun, "Right curve"),
	  algMenos(Boton::Izquierda, "Previous algorithm"), algMas(Boton::Derecha, "Next algorithm"), sync(Boton::ConLuz, "Sync"), forma(Boton::Comun, "LFO wave"), lfoSync(Boton::ConLuz, "Key sync"), m_p(p)
{
	setSize(1240, 790);
	setInterceptsMouseClicks(false, true);
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false);

	// La barra
	editA.poner({46, 107, 86, 38});
	editB.poner({138, 107, 86, 38});
	visor.poner({236, 105, 734, 42});
	copiar.poner({982, 107, 100, 38});
	guarda.poner({1088, 107, 106, 38});
	for(auto* b : {&editA, &editB})
	{
		b->alto = 18;
		b->deLado = true;
	}
	visor.inicial = "A";
	editA.onClick = [this] { if(alCambiarLado) alCambiarLado(0); };
	editB.onClick = [this] { if(alCambiarLado) alCambiarLado(1); };
	visor.onClick = [this] { if(alBiblioteca) alBiblioteca(); };
	copiar.onClick = [this] { m_p.empezarCambio(); m_p.copiar(m_lado); m_p.terminarCambio(); };
	guarda.onClick = [this] { guardar(); };
	guarda.setTooltip("Keep this voice in My voices");
	caja(nombre, 20, Crema, Colour(0xff2a231d));
	nombre.setBounds((visor.vidrio() + visor.getPosition().toFloat()).withTrimmedLeft(Visor::AnchoInicial).withWidth(240).toNearestInt());
	nombre.setTitle("Voice name");
	juce::String letras;	// las del DX7
	for(int c = 32; c < 127; ++c)
		letras << juce::String::charToString(juce::juce_wchar(c));
	nombre.setInputRestrictions(10, letras);
	nombre.onReturnKey = [this] { guardar(); };
	nombre.onEscapeKey = [this] { dejarDeNombrar(); };
	nombre.onTextChange = [this] {	// sin un nombre que sirva no sigue; dónde va y si pisa otra se ve después
		guarda.setButtonText("Save");
		guarda.setEnabled(Procesador::archivoVoz(nombre.getText()) != juce::File());
	};

	// Las tarjetas
	for(int n = 1; n <= 6; ++n)
	{
		auto& c = *(cartas[size_t(n - 1)] = std::make_unique<Carta>(n));
		c.alElegir = [this, n] { elegirOperador(n); };
		c.prende.onClick = [this, n] { auto& q = m_p.encendido(m_lado, n); cambiar(q, !q.leer()); };
		c.nivel.alEmpezar = [this, n] { elegirOperador(n); m_p.empezarCambio(); };
		c.nivel.alMover = [this] { refrescar(); };
		c.nivel.alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
		c.nivel.original = [this, n] { return m_p.control(m_lado, (6 - n) * 21 + 16).mostrado(m_p.info(m_lado).original); };
		addAndMakeVisible(c);
	}

	// Los mandos
	const auto perilla = [this](int byte, const char* rotulo, float x, float y, float diametro = 54, float alto = 14) {
		auto q = std::make_unique<Perilla>(rotulo, Claro, diametro, alto);
		q->poner({x, y});
		poner(byte, std::move(q));
	};
	const auto sliders = [this](int byte, float x, float y) {
		for(int i = 0; i < 8; ++i)
		{
			auto q = std::make_unique<Deslizador>((i < 4 ? "R" : "L") + juce::String(i % 4 + 1), Claro);
			q->poner({x + float(i) * 27.5f + (i > 3 ? 11.f : 0.f) + 13, y});
			poner(byte + i, std::move(q));
		}
	};
	constexpr float Abajo = Y1 + Alto1 - 3 - 84;
	sliders(0, 265, Y1 + 36);
	perilla(18, "Coarse", 557, Abajo); perilla(19, "Fine", 617, Abajo); perilla(20, "Detune", 677, Abajo);
	perilla(9, "Left", 770, Abajo); perilla(8, "Break", 844, Abajo); perilla(10, "Right", 920, Abajo); perilla(13, "Rate Scale", 994, Abajo);
	perilla(16, "Level", 1131, Y1 + 14, 58, 16); perilla(15, "Velocity", 1086, Abajo + 5, 48); perilla(14, "LFO Amp", 1154, Abajo + 5, 48);
	perilla(135, "Feedback", 256, Y2 + 59, 60);
	sliders(126, 505, Y2 + 36);
	float x = 797;
	for(const auto& [byte, rotulo] : {std::pair(137, "Speed"), std::pair(138, "Delay"), std::pair(139, "Pitch Mod"), std::pair(143, "Pitch Sens"), std::pair(140, "Amp Mod"), std::pair(144, "Transpose")})
	{
		perilla(byte, rotulo, x, Y2 + 96, 60);
		x += 70.8f;
	}

	// Dibujos
	env.setBounds(VSobre.reduced(4).toNearestInt());
	tono.setBounds(VTono.reduced(4).toNearestInt());
	conectar(env, 0);
	conectar(tono, 126);
	frecuencia.setBounds(VFrec.reduced(4).toNearestInt());
	escala.setBounds(VEsc.reduced(4).toNearestInt());
	algoritmo.setBounds(VAlg.reduced(4).toNearestInt());
	onda.setBounds(VOnda.reduced(4).toNearestInt());
	const auto delOperador = [this] { return m_voz.p.data() + (6 - m_op) * 21; };
	frecuencia.pintar = [this, delOperador](Graphics& g, Rect r) { escribir(g, leerFrecuencia(delOperador()), r, Gruesa, 25, colorDe(m_lado)); };
	escala.pintar = [this, delOperador](Graphics& g, Rect r) {
		const auto* o = delOperador();
		const float W = r.getWidth(), medio = r.getCentreY();
		g.setColour(juce::Colours::white.withAlpha(.19f));
		g.fillRect(0.f, medio, W, 1.f);
		g.setColour(juce::Colours::white.withAlpha(.4f));
		const float corte = juce::jlimit(1.f, W - 2, float(o[8] + 17 - 21) / 87 * W);
		for(float y = 0; y < r.getHeight(); y += 6)
			g.fillRect(corte, y, 1.f, 3.f);
		juce::Path p;
		for(int n = 21; n <= 108; ++n)	// las 88 teclas de un piano
		{
			const Punto q(float(n - 21) / 87 * W, juce::jlimit(3.f, r.getHeight() - 3, medio - float(escalado(n, o)) * r.getHeight() * .0075f));
			if(n == 21)
				p.startNewSubPath(q);
			else
				p.lineTo(q);
		}
		piezas::curva(g, p, r, colorDe(m_lado), true, 2);
	};
	algoritmo.pintar = [this](Graphics& g, Rect r) {
		panel::algoritmo(g, r, Grafo(conexiones(m_voz.p[134])), {Colour(0xffb9afa3), Colour(0xff5b5047), colorDe(m_lado), Claro, Oscuro, 30, m_op, m_voz.p[155]});
	};
	algoritmo.alTocar = [this](Punto q) {
		if(const int n = operadorEn(q, algoritmo.getLocalBounds().toFloat(), Grafo(conexiones(m_voz.p[134])), 30))
			elegirOperador(n);
	};
	algoritmo.sobreAlgo = [this](Punto q) { return operadorEn(q, algoritmo.getLocalBounds().toFloat(), Grafo(conexiones(m_voz.p[134])), 30) != 0; };
	algoritmo.setTooltip("Click an operator to edit it");
	onda.pintar = [this](Graphics& g, Rect r) { dibujarOnda(g, r, m_voz.p.data() + 137, colorDe(m_lado)); };

	// Botones
	relacion.poner({528, Y1 + 72, 86, 27});
	fija.poner({620, Y1 + 72, 86, 27});
	curvaIzq.poner({738, Y1 + 72, 141, 27});
	curvaDer.poner({885, Y1 + 72, 141, 27});
	algMenos.poner({216, Y2 + 24, 38, 34});
	algMas.poner({258, Y2 + 24, 38, 34});
	sync.poner({214, Y2 + 151, 84, 29});
	forma.poner({980, Y2 + 40, 98, 38});
	lfoSync.poner({1084, Y2 + 40, 98, 38});
	relacion.onClick = [this] { cambiar(control(17), 0); };
	fija.onClick = [this] { cambiar(control(17), 1); };
	curvaIzq.onClick = [this] { girar(11); };
	curvaDer.onClick = [this] { girar(12); };
	algMenos.onClick = [this] { auto& q = control(134); cambiar(q, (q.leer() + 31) % 32); };
	algMas.onClick = [this] { girar(134); };
	sync.onClick = [this] { girar(136); };
	forma.onClick = [this] { girar(142); };
	lfoSync.onClick = [this] { girar(141); };
	relacion.setTooltip("The operator follows the keys");
	fija.setTooltip("Same frequency on every key");
	curvaIzq.setTooltip("Curve below the break point");
	curvaDer.setTooltip("Curve above the break point");
	sync.setTooltip("Every note starts at the same point of the wave");
	forma.setTooltip("Change the LFO wave");
	lfoSync.setTooltip("The LFO restarts with every note");

	for(auto* c : std::initializer_list<juce::Component*>{&editA, &editB, &visor, &copiar, &guarda, &env, &tono, &frecuencia, &escala, &algoritmo, &onda,
			&relacion, &fija, &curvaIzq, &curvaDer, &algMenos, &algMas, &sync, &forma, &lfoSync})
		addAndMakeVisible(c);
	addChildComponent(nombre);
	mostrar(0);
}

void Edicion::poner(const int byte, std::unique_ptr<Mando> q)
{
	q->alEmpezar = [this] { m_p.empezarCambio(); };
	q->alMover = [this] { refrescar(); };
	q->alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
	q->original = [this, byte] { return control(byte).mostrado(m_p.info(m_lado).original); };
	addAndMakeVisible(*q);
	m_mandos[byte] = std::move(q);
}

void Edicion::conectar(Envolvente& e, const int byte)
{
	e.alEmpezar = [this, byte](int i) {
		m_p.empezarCambio();
		control(byte + i).beginChangeGesture();
		control(byte + 4 + i).beginChangeGesture();
	};
	e.alTerminar = [this, byte](int i) {
		control(byte + i).endChangeGesture();
		control(byte + 4 + i).endChangeGesture();
		m_p.terminarCambio();
	};
	e.alMover = [this, byte](int i, int r, int l) {
		for(const auto& [k, v] : {std::pair(byte + i, r), std::pair(byte + 4 + i, l)})
			if(auto& c = control(k); c.leer() != v)
				c.setValueNotifyingHost(float(v) / 99);
		refrescar();
	};
}

void Edicion::cambiar(ControlVoz& c, const int valor)
{
	m_p.empezarCambio();
	c.beginChangeGesture();
	c.setValueNotifyingHost(float(valor) / float(c.getNumSteps() - 1));
	c.endChangeGesture();
	m_p.terminarCambio();
	refrescar();
}

void Edicion::girar(const int byte)
{
	auto& c = control(byte);
	cambiar(c, (c.leer() + 1) % c.getNumSteps());
}

// ---- Mostrar ---------------------------------------------------------------

void Edicion::mostrar(const int lado)
{
	dejarDeNombrar();
	m_lado = lado;
	ligar();
}

void Edicion::elegirOperador(const int n)
{
	if(n == m_op)
		return;
	m_op = n;
	ligar();
}

void Edicion::ligar()
{
	const auto c = colorDe(m_lado);
	for(auto& [byte, q] : m_mandos)
	{
		q->ligar(control(byte));
		q->color(c);
	}
	for(int n = 1; n <= 6; ++n)
		cartas[size_t(n - 1)]->nivel.ligar(m_p.control(m_lado, (6 - n) * 21 + 16));
	for(auto* b : {&relacion, &fija, &sync, &lfoSync})
		b->color(c);
	visor.inicial = m_lado ? "B" : "A";
	visor.colores(c, tintaDe(m_lado));
	editA.setToggleState(m_lado == 0, juce::dontSendNotification);
	editB.setToggleState(m_lado == 1, juce::dontSendNotification);
	copiar.setButtonText(m_lado ? "Copy to A" : "Copy to B");
	copiar.setTooltip(juce::String(m_lado ? "A" : "B") + " gets this whole voice. Its mix stays as it is.");
	refrescar();
	repaint();
}

void Edicion::refrescar()
{
	const auto v = m_p.voz(m_lado);
	const bool otroAlgoritmo = v.p[134] != m_voz.p[134];
	m_voz = v;
	const auto c = colorDe(m_lado);
	for(auto& [byte, q] : m_mandos)
		q->refrescar();

	const Grafo g(conexiones(v.p[134]));
	for(int n = 1; n <= 6; ++n)
	{
		auto& k = *cartas[size_t(n - 1)];
		const bool sale = std::find(g.salidas.begin(), g.salidas.end(), n) != g.salidas.end(), on = v.p[155] >> (6 - n) & 1, elegida = n == m_op;
		if(sale != k.sale || on != k.on || elegida != k.elegida || c != k.color)
		{
			k.sale = sale; k.on = on; k.elegida = elegida; k.color = c;
			k.repaint();
		}
		k.prende.color(c);
		k.prende.setToggleState(on, juce::dontSendNotification);
		k.nivel.color(sale ? c : Claro);
		k.nivel.refrescar();
		k.env.mostrar(datos(v.p.data() + (6 - n) * 21), sale ? c : Colour(0xffd5cbbe));
		k.env.setAlpha(on ? 1.f : .35f);
	}
	const auto* o = v.p.data() + (6 - m_op) * 21;
	env.mostrar(datos(o), c);
	tono.mostrar(datos(v.p.data() + 126), c);
	frecuencia.mostrar({m_lado, o[17], o[18], o[19]});
	escala.mostrar({m_lado, o[8], o[9], o[10], o[11], o[12]});
	algoritmo.mostrar({m_lado, v.p[134], v.p[155], m_op});
	onda.mostrar({m_lado, v.p[137], v.p[138], v.p[139], v.p[140], v.p[142]});
	relacion.setToggleState(!o[17], juce::dontSendNotification);
	fija.setToggleState(o[17] != 0, juce::dontSendNotification);
	const juce::String menos(juce::CharPointer_UTF8("\xe2\x88\x92"));
	const auto curva = [&](int byte) { return control(byte).getCurrentValueAsText().replace("-", menos).replace("Lin", " Lin").replace("Exp", " Exp"); };
	curvaIzq.setButtonText(curva(11));
	curvaDer.setButtonText(curva(12));
	sync.setToggleState(v.p[136] != 0, juce::dontSendNotification);
	lfoSync.setToggleState(v.p[141] != 0, juce::dontSendNotification);
	forma.setButtonText(control(142).getCurrentValueAsText());
	if(otroAlgoritmo)
		repaint(Alg.withHeight(34).toNearestInt());
}

// ---- Guardar la voz --------------------------------------------------------

void Edicion::guardar()
{
	if(!nombre.isVisible())
	{
		auto n = m_p.info(m_lado).nombre;
		if(Procesador::archivoVoz(n) == juce::File())
			n = "MY VOICE";
		nombre.setVisible(true);
		nombre.setText(n, false);
		nombre.onTextChange();
		nombre.selectAll();
		nombre.grabKeyboardFocus();
		return;
	}
	if(Procesador::archivoVoz(nombre.getText()) == juce::File())
		return;
	const auto n = nombre.getText();
	dejarDeNombrar();
	if(alElegirDestino) alElegirDestino(n);
}

void Edicion::dejarDeNombrar()
{
	if(!nombre.isVisible())
		return;
	nombre.setVisible(false);
	guarda.setButtonText("Save voice");
	guarda.setEnabled(true);
	if(alSoltarTeclado) alSoltarTeclado();
}

// ---- Dibujar ---------------------------------------------------------------

void Edicion::paint(Graphics& g)
{
	const auto c = colorDe(m_lado);
	for(const auto& r : {Sobre, Frec, Esc, Sal})	// lo del operador lleva arriba el color del lado
	{
		const Graphics::ScopedSaveState guardado(g);
		g.reduceClipRegion(r.withHeight(3).toNearestInt());
		g.setColour(c);
		g.fillRoundedRectangle(r, 6);
	}
	const auto izq = juce::Justification::centredLeft;
	escribir(g, "Operator " + juce::String(m_op) + " envelope", Rect(58, Y1 + 8, 300, 22), Media, 17, Claro, izq);
	escribir(g, "Algorithm " + juce::String(m_voz.p[134] + 1), Rect(58, Y2 + 7, 200, 22), Media, 17, Claro, izq);
}

void Edicion::paintOverChildren(Graphics& g)
{
	const auto brillo = [&g](const Rect r) { if(g.clipRegionIntersects(r.getSmallestIntegerContainer())) piezas::franja(g, r.reduced(4), true); };
	for(int n = 1; n <= 6; ++n)
		brillo(vidrioDeCarta(n));
	for(const auto& r : {VSobre, VFrec, VEsc, VAlg, VTono, VOnda})
		brillo(r);
}

void Edicion::fondo(Graphics& g)
{
	for(const auto& r : {Sobre, Frec, Esc, Sal, Alg, Tono, Lfo})
		piezas::placa(g, r, 6, Placa);
	const auto vidrio = [&g](const Rect r) {
		piezas::hundido(g, r, 5, Colour(0xff0d0b0a));
		const auto v = r.reduced(4);
		g.setGradientFill({Colour(0xff241e1a), v.getCentreX(), v.getCentreY(), Colour(0xff100d0b), v.getX(), v.getY(), true});
		g.fillRoundedRectangle(v, 3);
	};
	for(int n = 1; n <= 6; ++n)
	{
		piezas::placa(g, carta(n), 6, Placa);
		vidrio(vidrioDeCarta(n));
	}
	for(const auto& r : {VSobre, VFrec, VEsc, VAlg, VTono, VOnda})
		vidrio(r);
	const auto titulo = [&g](const char* t, const Rect r, float y) { escribir(g, t, Rect(r.getX() + 12, r.getY() + y, r.getWidth() - 20, 22), Media, 17, Claro, juce::Justification::centredLeft); };
	titulo("Frequency", Frec, 8);
	titulo("Keyboard scaling", Esc, 8);
	titulo("Output", Sal, 8);
	titulo("Pitch envelope", Tono, 7);
	titulo("LFO and transpose", Lfo, 7);
}
