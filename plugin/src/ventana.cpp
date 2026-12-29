#include "ventana.h"

#include <algorithm>

using namespace panel;

namespace
{
// Medidas de la maqueta
constexpr float Izq = 46, Arriba = 105, AltoLados = 405, AnchoLado = 464;
const Rect Medio(522, Arriba, 196, AltoLados), Vidrio(534, 162, 172, 236), VidrioCorte(568, 452, 104, 46);
const Rect Libre(Izq, 522, 1148, 128), LibreEdit(Izq, 646, 1148, 128);	// la placa de la modulación

juce::String conSigno(int v) { return v > 0 ? "+" + juce::String(v) : v < 0 ? juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) + juce::String(-v) : juce::String("0"); }
juce::String paneo(int v) { return v ? (v < 0 ? "L " : "R ") + juce::String(std::abs(v)) : juce::String("Center"); }
}

Ventana::Lado::Lado(Ventana& v, const int i)
	: letra(Boton::LetraLado, i ? "B" : "A", colorDe(i)), antes(Boton::Izquierda, "Previous preset"), presets(Boton::Comun, "Presets"), despues(Boton::Derecha, "Next preset"), mono(Boton::Lleno, "Mono", colorDe(i)),
	  visor(juce::String("Preset for ") + (i ? "B" : "A"), colorDe(i), tintaDe(i), true),
	  pan("Pan", colorDe(i), 126, 18, paneo),
	  vol("Volume", colorDe(i), 126, 18, [](int x) { return juce::String(x) + " %"; }),
	  cents("Detune", colorDe(i), 78, 16, [](int x) { return conSigno(x) + " c"; }),
	  transpose("Transpose", colorDe(i), 78, 16),
	  glide("Glide", colorDe(i), 54, 16, [](int x) { return x ? juce::String(x) : juce::String("Off"); })
{
	pan.ligar(*v.m_p.lado[i].pan);
	vol.ligar(*v.m_p.lado[i].vol);
	cents.ligar(*v.m_p.lado[i].cents);
	transpose.ligar(*v.m_p.lado[i].transpose);
	transpose.aPasos = [](float x, int pasos) { return (std::round(x * 12) + float(pasos)) / 12; };	// de a un semitono
	glide.ligar(*v.m_p.lado[i].glide);
	const int x = i ? 684 : 0;	// B es igual a A, corrido
	const auto en = [x](float l, float y, float w, float h) { return Rect(float(x) + l, y, w, h); };
	letra.poner(en(64, 119, 84, 148));
	visor.poner(en(162, 119, 330, 148));
	antes.poner(en(85, 281, 38, 32));	// los tres, centrados sobre Pan y Volume, y lejos del arco de la modulación
	presets.poner(en(131, 281, 124, 32));
	despues.poner(en(263, 281, 38, 32));
	mono.poner(en(324, 281, 82, 32));
	presets.alto = mono.alto = 16;
	pan.setBounds(x + 64, 339, 128, 165);
	vol.setBounds(x + 193, 339, 128, 165);
	cents.setBounds(x + 323, 390, 84, 114);
	transpose.setBounds(x + 408, 390, 84, 114);
	glide.setBounds(x + 408, 274, 84, 92);

	letra.setTooltip(juce::String("Turn ") + (i ? "B" : "A") + " on or off");
	letra.onClick = [&v, i] { auto& p = *v.m_p.lado[i].on; v.cambio([&] { v.poner(p, p.get() ? 0.f : 1.f); }); };
	mono.setTooltip("One note at a time");
	mono.onClick = [&v, i] { auto& p = *v.m_p.lado[i].mono; v.cambio([&] { v.poner(p, p.get() ? 0.f : 1.f); }); };
	visor.onClick = [&v, i] { v.m_ultimo = i; v.pestana(Edit); };
	visor.setTooltip("Edit this sound. Right-click to start it over");
	visor.alMenu = [&v, this, i] { v.menuInit(i, visor); };
	presets.setTooltip(juce::String("Voices for ") + (i ? "B" : "A") + " only");
	presets.onClick = [&v, i] { v.biblioteca(i ? Biblioteca::B : Biblioteca::A); };
	antes.onClick = [&v, i] { v.moverPreset(i, -1); };
	despues.onClick = [&v, i] { v.moverPreset(i, 1); };
	for(auto* p : {&pan, &vol, &cents, &transpose, &glide})
	{
		p->alEmpezar = [&v] { v.m_p.empezarCambio(); };
		p->alTerminar = [&v](const juce::String& g) { v.m_p.terminarCambio(g); };
	}
}

Ventana::Ventana(Procesador& p)
	: AudioProcessorEditor(p), m_p(p), m_ultimo(p.vista.lado), m_pestana(p.vista.pestana), a(*this, 0), b(*this, 1),
	  perfAntes(Boton::Izquierda, "Previous performance"), perfDespues(Boton::Derecha, "Next performance"), guarda(Boton::Comun, "Save"),
	  atras(Boton::Atras, "Undo"), adelante(Boton::Adelante, "Redo"), principal(Boton::Lleno, "Main"), edit(Boton::Lleno, "Edit"), matrix(Boton::Lleno, "Matrix"), efectos(Boton::Lleno, "Effects"),
	  perf("Performance", Crema, Colour(0xff2a231d), false), out({}, Claro, 42, 13),
	  dual(Boton::ConLuz, "Dual"), split(Boton::ConLuz, "Split"), separar(Boton::Comun, "A | B"), centrar(Boton::Comun, "Center"),
	  corteMenos(Boton::Izquierda, "Lower split point"), corteMas(Boton::Derecha, "Raise split point"), bend("Pitch", true), mod("Mod", false), editar(p), modulos(p), capa(p), placa(p, capa), grande(p), matriz(p, capa)
{
	// Sin atajos: las teclas son del DAW, salvo al escribir en la búsqueda o en un nombre
	setWantsKeyboardFocus(false);
	// Sin esto, un clic en cualquier parte le da el foco al primer campo de texto que haya a la vista
	for(juce::Component* c : std::initializer_list<juce::Component*>{this, &marco, &todo, &elegir, &presets})
		c->setMouseClickGrabsKeyboardFocus(false);
	addMouseListener(this, true);	// para mouseDown, que le devuelve el teclado al DAW
	addAndMakeVisible(marco);
	marco.setSize(Ancho, Alto);
	marco.addAndMakeVisible(todo);
	todo.setSize(Ancho, Alto);
	todo.setCachedComponentImage(new piezas::Guardado(todo));	// los puntos de la modulación se mueven encima, en la capa

	out.poner({159, 14});
	niveles.setBounds(194, 12, 112, 58);
	perfAntes.poner({322, 23, 38, 40});
	perf.poner({365, 18, 272, 50});
	perfDespues.poner({642, 23, 38, 40});
	guarda.poner({687, 26, 62, 34});
	atras.poner({755, 26, 38, 34});
	adelante.poner({797, 26, 38, 34});
	float x = 846;
	for(auto* t : {&principal, &edit, &matrix, &efectos})
	{
		t->poner({x, 23, 83, 40});
		x += 88.33f;
	}
	dual.poner({534, 117, 83, 36});
	split.poner({623, 117, 83, 36});
	campo.setBounds(Vidrio.reduced(4).toNearestInt());
	separar.poner({534, 407, 83, 36});
	centrar.poner({623, 407, 83, 36});
	corteMenos.poner({534, 454, 32, 42});
	corteMas.poner({674, 454, 32, 42});
	bend.setBounds(46, 662, 38, 88);
	mod.setBounds(88, 662, 38, 88);
	rango.setBounds(46, 752, 80, 22);
	rango.ligar(*m_p.rangoBend);
	rango.setTooltip("How far the Pitch wheel goes, in semitones");
	rango.alEmpezar = [this] { m_p.empezarCambio(); };
	rango.alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
	teclado.setBounds(138, 662, Teclado::Ancho, 112);
	elegir.setBounds(Rect(Izq, Arriba, 1148, Libre.getBottom() - Arriba).expanded(Aire).toNearestInt());
	presets.setBounds(elegir.getBounds());
	for(auto* c : deMain())
		todo.addAndMakeVisible(c);
	for(auto* c : std::initializer_list<juce::Component*>{&out, &niveles, &perfAntes, &perf, &perfDespues, &guarda, &atras, &adelante, &principal, &edit, &matrix, &efectos, &bend, &mod, &rango, &teclado})
		todo.addAndMakeVisible(c);
	todo.addChildComponent(elegir);
	todo.addChildComponent(presets);
	todo.addChildComponent(editar);
	todo.addChildComponent(modulos);
	todo.addAndMakeVisible(placa);
	todo.addChildComponent(matriz);
	todo.addChildComponent(grande);
	marco.addChildComponent(placa.estela);
	marco.addChildComponent(placa.cursor);
	marco.addChildComponent(grande.cursor);
	capa.panel = &todo;
	marco.addAndMakeVisible(capa);	// encima de todo
	marco.addChildComponent(menu);
	marco.addChildComponent(valor);
	menu.setBounds(0, 0, Ancho, Alto);
	menu.alElegir = [this](int id) {
		if(id == 0 && m_mando)	// después: este mismo clic le devuelve el teclado al DAW
			juce::MessageManager::callAsync([v = SafePointer<Ventana>(this), m = m_mando] { if(v && m) v->escribirValor(*m); });
		else if(id == 1 && m_menuDaw)
			juce::MessageManager::callAsync([v = SafePointer<Ventana>(this), m = m_menuDaw] { if(v) m->showNativeMenu(v->getMouseXYRelative()); });
		else if(id == 2)
			nuevaPerformance();
		else if(id == 6 || id == 7)
		{
			m_aviso[id - 6] = {};
			cambio([&] { m_p.iniciar(id - 6); });
		}
		else if(id == 3)
			m_p.copiarOperador(editar.lado(), m_operador);
		else if(id == 4 || id == 5)
		{
			cambio([&] { m_p.pegarOperador(editar.lado(), m_operador, id == 5); });
			editar.refrescar();
		}
		else if(id >= 10 && id < 10 + int(m_varios.size()))
			juce::MessageManager::callAsync([v = SafePointer<Ventana>(this), m = m_varios[size_t(id - 10)]] { if(v && m) v->escribirValor(*m); });
		else if(id >= 20 && id < 20 + int(m_varios.size()))	// lo que ofrece el DAW para ese valor, en otro menú
			juce::MessageManager::callAsync([v = SafePointer<Ventana>(this), m = m_varios[size_t(id - 20)]] { if(v && m) v->menuEn(*m, v->m_menuEn, false); });
		else if(id >= 100 && id - 100 < int(m_delDaw.size()))
			juce::MessageManager::callAsync([hacer = m_delDaw[size_t(id - 100)], m = m_menuDaw] { hacer(); });	// puede abrir una ventana del DAW
	};
	menu.alAfuera = [this](const juce::MouseEvent& e) {
		if(auto* m = dynamic_cast<Mando*>(todo.getComponentAt(e.getEventRelativeTo(&todo).getPosition())))
			menuDe(*m, e);
	};
	caja(valor, 16, Colour(0xff1b1714), Claro);
	valor.setTitle("Value");
	valor.setJustification(juce::Justification::centred);
	valor.setIndents(2, 0);
	valor.onEscapeKey = [this] { cerrarValor(); };
	valor.onFocusLost = [this] { cerrarValor(); };
	valor.onReturnKey = [this] {
		const auto v = m_mando ? m_mando->leer(valor.getText()) : std::optional<float>();
		if(v)
			m_mando->fijar(*v);
		else if(m_mando)	// no se entiende: queda abierto
		{
			valor.selectAll();
			return;
		}
		cerrarValor();
	};

	placa.alAbrirForma = [this] { forma(!m_forma); };
	placa.alElegir = [this] {	// con la forma abierta, muestra la de la otra; los azares no tienen
		if(m_forma && placa.cual() >= mod::Rnd1)
			forma(false);
		else if(m_forma)
			grande.mostrar(placa.cual());
	};
	placa.alSoltarTeclado = [this] { m_foco.devolver(*this); };
	grande.alCerrar = [this] { forma(false); };
	grande.alSoltarTeclado = [this] { m_foco.devolver(*this); };
	grande.alGuardar = [this] { placa.refrescar(); };
	capa.alEmpezar = [this] { forma(false); };
	modulos.alLlevar = [this](bool si) { capa.setVisible(!si); };	// los arcos, mientras tanto, no
	capa.blanco = &matriz.vista;	// soltar una fuente en Matrix crea su renglón
	capa.alBlanco = [this](int s) { matriz.crear(s); };
	capa.posadas = {{&principal, [this] { pestana(Main); }}, {&edit, [this] { pestana(Edit); }}, {&matrix, [this] { pestana(Matrix); }}, {&efectos, [this] { pestana(Effects); }},
		{&editar.editA, [this] { editar.alCambiarLado(0); }}, {&editar.editB, [this] { editar.alCambiarLado(1); }}};
	for(const bool derecha : {false, true})	// sobre una punta del deslizador de Effects, la fila va para ese lado
		capa.posadas.push_back({&modulos.riel, [this, derecha] { modulos.correr(derecha ? 2.f : 0.f); },
			[this, derecha](Punto q) { const auto r = modulos.riel.pastilla().expanded(8, 4); return r.contains(q) && (q.x > r.getCentreX()) == derecha; }});
	modulos.alMover = [this] { capa.tic(); };	// los arcos van con sus perillas
	for(auto& c : editar.cartas)
		capa.posadas.push_back({c.get(), [this, n = c->n] { editar.elegirOperador(n); }});

	out.ligar(*m_p.out);
	out.medio = true;	// la escala se llena desde 0 dB
	out.cero = m_p.out->convertTo0to1(0);
	out.aPasos = [](float v, int pasos) { return (std::round(v * 2) + float(pasos)) / 2; };	// de a medio dB
	out.alEmpezar = [this] { m_p.empezarCambio(); };
	out.alTerminar = [this](const juce::String& g) { m_p.terminarCambio(g); };
	m_p.pico(0);	// lo que sonó con la ventana cerrada
	m_p.pico(1);
	principal.setToggleState(true, juce::dontSendNotification);
	principal.onClick = [this] { pestana(Main); };
	edit.onClick = [this] { pestana(Edit); };
	matrix.onClick = [this] { pestana(Matrix); };
	efectos.onClick = [this] { pestana(Effects); };
	atras.setTooltip("Undo");
	adelante.setTooltip("Redo");
	atras.onClick = [this] { m_p.deshacer(); };
	adelante.onClick = [this] { m_p.rehacer(); };
	perf.onClick = [this] { biblioteca(Biblioteca::Performances); };
	perf.setTooltip("All the performances: complete sounds, with A, B and the effects");
	perf.alMenu = [this] {
		cerrarValor();
		menu.abrir({float(perf.getX() + Aire), float(perf.getBottom() - Aire + 4)}, {{2, "Init performance"}});
	};
	perfAntes.onClick = [this] { moverPerformance(-1); };
	perfDespues.onClick = [this] { moverPerformance(1); };
	guarda.onClick = [this] { guardar(); };

	dual.onClick = [this] { cambio([&] { poner(*m_p.modo, 0); }); };
	split.onClick = [this] { cambio([&] { poner(*m_p.modo, 1); }); };
	const auto paneos = [this](float x, float y) { cambio([&] { poner(*m_p.lado[0].pan, x); poner(*m_p.lado[1].pan, y); }); };
	separar.onClick = [paneos] { paneos(-100, 100); };
	centrar.onClick = [paneos] { paneos(0, 0); };
	separar.setTooltip("A to the left, B to the right");
	centrar.setTooltip("A and B in the middle");
	const auto mueveCorte = [this](int d) {
		cambio([&] { poner(*m_p.corte, float(juce::jlimit(Teclado::Primera + 1, Teclado::Ultima, m_p.corte->get() + d))); });
	};
	corteMenos.onClick = [mueveCorte] { mueveCorte(-1); };
	corteMas.onClick = [mueveCorte] { mueveCorte(1); };

	campo.alEmpezar = [this](int i) { m_ultimo = i; m_p.empezarCambio(); m_p.lado[i].pan->beginChangeGesture(); };
	campo.alMover = [this](int i, float v) { auto& x = *m_p.lado[i].pan; x.setValueNotifyingHost(x.convertTo0to1(v)); };
	campo.alTerminar = [this](int i) { m_p.lado[i].pan->endChangeGesture(); m_p.terminarCambio(); };
	campo.alRodar = [this](int i, float v) {
		auto& x = *m_p.lado[i].vol;
		m_p.empezarCambio();
		poner(x, v);
		m_p.terminarCambio("rueda " + x.paramID);
	};
	bend.alMover = [this](float v) { m_p.moverBend(8192 + juce::roundToInt(v * (v < 0 ? 8192 : 8191))); };
	mod.alMover = [this](float v) { m_p.moverRueda(juce::roundToInt(v * 127)); };
	bend.setTooltip("Pitch bend");
	mod.setTooltip("Mod wheel. Double-click for 0");
	teclado.alTocar = [this](int n, bool on) { m_p.tecla(n, on); };
	teclado.alEmpezar = [this] { m_p.empezarCambio(); m_p.corte->beginChangeGesture(); };
	teclado.alCortar = [this](int n) { m_p.corte->setValueNotifyingHost(m_p.corte->convertTo0to1(float(n))); };
	teclado.alTerminar = [this] { m_p.corte->endChangeGesture(); m_p.terminarCambio(); };

	elegir.alCerrar = [this] { cerrarBiblioteca(); };
	elegir.alCambiarLado = [this](Biblioteca::Que q) { m_ultimo = q == Biblioteca::B; elegir.cambiarLado(q); actualizar(); todo.repaint(); };
	elegir.alElegir = [this](const Cartucho& c, int n) {
		const int i = elegir.que() == Biblioteca::B;
		m_aviso[i] = {};
		cambio([&] { m_p.poner(i, c.archivo, c.banco, n); });
	};
	elegir.alElegirMia = [this](int n) {
		const int i = elegir.que() == Biblioteca::B;
		m_aviso[i] = {};
		const auto m = m_mias[size_t(n)];
		cambio([&] { m_p.poner(i, m); });
	};
	elegir.alListo = presets.alListo = [this] { elegido(); };
	elegir.busca.setText(p.vista.buscaVoz, false);
	presets.busca.setText(p.vista.buscaPerformance, false);
	editar.visor.alMenu = [this] { menuInit(editar.lado(), editar.visor); };
	editar.visor.alInicial = [this] { lado(editar.lado()).letra.onClick(); };
	editar.alCambiarLado = [this](int i) { m_ultimo = i; editar.mostrar(i); actualizar(); todo.repaint(); };
	for(auto& c : editar.cartas)
		c->alMenu = [this, n = c->n](Punto q) {
			cerrarValor();
			m_operador = n;
			const bool hay = m_p.operadorCopiado() > 0;
			menu.abrir(q, {{3, "Copy operator"}, {4, "Paste operator", false, !hay}, {5, "Paste envelope only", false, !hay}}, "Operator " + juce::String(n),
				hay ? "Copied: operator " + juce::String(m_p.operadorCopiado()) : juce::String("Nothing copied yet"));
		};
	editar.alBiblioteca = [this] { biblioteca(m_ultimo ? Biblioteca::B : Biblioteca::A); };
	editar.alElegirDestino = [this](const juce::String& n) {	// Save voice: la biblioteca, para elegir dónde
		const int i = editar.lado();
		m_ultimo = i;
		m_guardar = n;
		acomodar(true);
		m_mias = Procesador::leerMias();
		const auto x = m_p.info(i);
		elegir.apagados = m_p.voz(i).p[155] ^ 63;
		elegir.abrirParaGuardar(i ? Biblioteca::B : Biblioteca::A, n, x.mia.isEmpty() ? x.cartucho : juce::String(), Procesador::archivoVoz(n).existsAsFile());
		actualizar();
	};
	elegir.mios = [] { return Procesador::cartuchosMios(); };
	elegir.alSoltarTeclado = [this] { m_foco.devolver(*this); };
	elegir.alCrear = [this](const juce::String& n) {
		const auto f = m_p.crearCartucho(n);
		if(f == juce::File())
			return elegir.falla("Could not create it");
		cartuchos.leer(f.getParentDirectory());
		elegir.verCartucho(f.getFileNameWithoutExtension());
	};
	elegir.alRenombrar = [this](const juce::File& f, const juce::String& n) {
		const auto nuevo = m_p.renombrarCartucho(f, n);
		if(nuevo == juce::File())
			return elegir.falla("Could not rename it");
		cartuchos.leer(nuevo.getParentDirectory());
		elegir.verCartucho(nuevo.getFileNameWithoutExtension());
	};
	elegir.alBorrar = [this](const juce::File& f) {
		if(!Procesador::borrarCartucho(f))
			return elegir.falla("Could not delete it");
		cartuchos.leer(f.getParentDirectory());
		elegir.verCartucho(m_p.info(elegir.que() == Biblioteca::B).cartucho);	// si era ese, muestra el primero
	};
	const auto guardado = [this](const int i, const bool bien) {
		m_aviso[i] = bien ? juce::String() : "Could not save it";
		m_mias = Procesador::leerMias();
		cerrarBiblioteca();
		actualizar();
	};
	elegir.alGuardarEn = [this, guardado](const juce::File& f, const int n) {
		const int i = elegir.que() == Biblioteca::B;
		bool bien = false;
		cambio([&] { bien = m_p.guardarEnCartucho(i, f, n, m_guardar); });
		if(bien)
			cartuchos.leer(f.getParentDirectory());
		guardado(i, bien);
	};
	elegir.alGuardarMia = [this, guardado] {
		const int i = elegir.que() == Biblioteca::B;
		bool bien = false;
		cambio([&] { bien = m_p.guardarVoz(i, m_guardar); });
		guardado(i, bien);
	};
	editar.alSoltarTeclado = [this] { m_foco.devolver(*this); };
	presets.alCerrar = [this] { cerrarBiblioteca(); };
	presets.alSoltarTeclado = [this] { m_foco.devolver(*this); };
	presets.alFiltrar = [this] { actualizar(); };	// el filtro de arriba, y qué se puede apretar
	presets.alElegir = [this](int i) { abrirPerformance(i); };
	presets.alNueva = [this] { nuevaPerformance(); };
	presets.alOrdenar = [this] { Procesador::ponerNuevasPrimero(!Procesador::nuevasPrimero()); leerPerformances(); };
	presets.alFavorita = [this](int i) { const auto& p = m_performances[size_t(i)]; Procesador::ponerFavorita(p.nombre(), !p.favorita); leerPerformances(); };
	presets.alMostrar = [this](int i) { m_performances[size_t(i)].archivo.revealToUser(); };
	presets.alDuplicar = [this](int i) {
		const bool bien = Procesador::duplicarPerformance(m_performances[size_t(i)]) != juce::File();
		leerPerformances();
		if(!bien)
			presets.falla("Could not duplicate it");
	};
	presets.alBorrar = [this](int i) {
		const bool bien = Procesador::borrarPerformance(m_performances[size_t(i)]);
		leerPerformances();
		if(!bien)
			presets.falla("Could not delete it");
	};
	presets.alEditar = [this](int i, const juce::String& n, const juce::String& e, const juce::String& a) {
		const bool bien = m_p.editarPerformance(m_performances[size_t(i)], n, e, a);
		leerPerformances();
		if(!bien)
			presets.falla("Could not rename it");
	};
	presets.alGuardar = [this](const juce::String& n, const juce::String& e, const juce::String& a) {
		bool bien = false;
		cambio([&] { bien = m_p.guardarPerformance(n, e, a); });
		if(bien)
			cerrarBiblioteca();
		leerPerformances();
		if(!bien)
			presets.falla("Could not save it");
	};
	elegir.alAbrirArchivo = [this] {
		const int i = elegir.que() == Biblioteca::B;
		m_elige = std::make_unique<juce::FileChooser>("Open a DX7 cartridge", juce::File(juce::PropertiesFile(Procesador::opciones()).getValue("cartucho")).getParentDirectory(), "*.syx");
		m_elige->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, i](const juce::FileChooser& f) {
			if(f.getResult() != juce::File())
				abrirSyx(i, f.getResult());
			m_foco.devolver(*this);
		});
	};

	juce::PropertiesFile ajustes(Procesador::opciones());
	cartuchos.leer(Procesador::carpetaCartuchos());
	m_p.addChangeListener(this);
	cartuchos.addChangeListener(this);
	for(auto* q : std::initializer_list<juce::RangedAudioParameter*>{m_p.lado[0].on, m_p.lado[0].vol, m_p.lado[0].pan, m_p.lado[1].on, m_p.lado[1].vol, m_p.lado[1].pan, m_p.lado[0].mono, m_p.lado[1].mono, m_p.modo, m_p.corte})
		m_atas.push_back(std::make_unique<juce::ParameterAttachment>(*q, [this](float) { parametros(); }));
	m_mias = Procesador::leerMias();
	if(enEdit())
		editar.mostrar(m_ultimo);
	acomodar(false);
	leerPerformances();
	parametros();

	setResizable(true, true);
	medidas();
	setConstrainer(&m_medidas);
	int ancho = ajustes.getIntValue("ancho", Ancho);
	if(const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())	// que entre en la pantalla, con lugar para la barra de FL
		ancho = std::min({ancho, int(d->userArea.getWidth() * .95), int(d->userArea.getHeight() * .9 * Ancho / Alto)});
	ancho = juce::jlimit(Ancho * 6 / 10, Ancho * 2, ancho);
	setSize(ancho, juce::roundToInt(double(ancho) * Alto / Ancho));
	startTimerHz(30);
}

Ventana::~Ventana()
{
	stopTimer();
	m_p.vista.buscaVoz = elegir.busca.getText();
	m_p.vista.buscaPerformance = presets.busca.getText();
	cartuchos.removeChangeListener(this);
	m_p.removeChangeListener(this);
	juce::PropertiesFile ajustes(Procesador::opciones());
	if(const int ancho = juce::roundToInt(m_ancho); ajustes.getIntValue("ancho", Ancho) != ancho)
	{
		ajustes.setValue("ancho", ancho);
		ajustes.saveIfNeeded();
	}
}

std::vector<juce::Component*> Ventana::deMain()
{
	std::vector<juce::Component*> r{&dual, &split, &campo, &separar, &centrar, &corteMenos, &corteMas};
	for(auto* l : {&a, &b})
		for(auto* c : std::initializer_list<juce::Component*>{&l->letra, &l->visor, &l->antes, &l->presets, &l->despues, &l->pan, &l->vol, &l->cents, &l->transpose, &l->mono, &l->glide})
			r.push_back(c);
	return r;
}

void Ventana::resized()
{
	m_ancho = getWidth() / double(m_escala);
	float x = float(getWidth()) / Ancho, y = float(getHeight()) / Alto;
	const float k = std::min(x, y);
	if(std::abs(x - y) * Ancho > 3)	// otra proporción: entero y centrado. Por un píxel o dos se estira, y no queda una raya
		x = y = k;
	marco.setTransform(juce::AffineTransform::scale(x, y).translated((float(getWidth()) - Ancho * x) / 2, (float(getHeight()) - Alto * y) / 2));
}

void Ventana::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff14110f)); }

void Ventana::medidas()
{
	const auto de = [this](double n) { return juce::roundToInt(n * m_escala); };
	m_medidas.setSizeLimits(de(Ancho * .6), de(Alto * .6), de(Ancho * 2), de(Alto * 2));
}

// JUCE pondría una transformación, y con una escala como 106 % el tamaño que fija el DAW no se puede repetir justo:
// contesta uno o dos píxeles más. Acá la ventana mide lo mismo que la del DAW y la escala va en el dibujo.
void Ventana::setScaleFactor(const float escala)
{
	if(escala <= 0 || juce::approximatelyEqual(escala, m_escala))
		return;
	m_escala = escala;
	medidas();
	const auto poner = [this] { setSize(juce::roundToInt(m_ancho * m_escala), juce::roundToInt(m_ancho * m_escala * Alto / Ancho)); };
	if(!getParentComponent())
		poner();
	else	// JUCE repone el tamaño de antes apenas termina esto
		juce::MessageManager::callAsync([v = SafePointer<Ventana>(this), poner] { if(v) poner(); });
}

void Ventana::Medidas::checkBounds(juce::Rectangle<int>& r, const juce::Rectangle<int>& antes, const juce::Rectangle<int>& limites, bool arriba, bool izquierda, bool abajo, bool derecha)
{
	setFixedAspectRatio(double(Ancho) / Alto);
	ComponentBoundsConstrainer::checkBounds(r, antes, limites, arriba, izquierda, abajo, derecha);
	setFixedAspectRatio(0);
}

void Ventana::menuDe(Mando& m, const juce::MouseEvent& e) { menuEn(m, e.getEventRelativeTo(&todo).position, true); }

void Ventana::menuDe(std::vector<std::pair<juce::String, Mando*>> varios, const juce::MouseEvent& e)
{
	cerrarValor();
	m_menuEn = e.getEventRelativeTo(&todo).position;
	m_varios.clear();
	std::vector<Menu::Item> items;
	for(const auto& [n, m] : varios)
	{
		items.push_back({10 + int(m_varios.size()), "Enter " + n});
		m_varios.push_back(m);
	}
	if(auto* daw = getHostContext())
		for(size_t i = 0; i < varios.size(); ++i)
			if(daw->getContextMenuForParameter(&varios[i].second->parametro()))
				items.push_back({20 + int(i), varios[i].first.substring(0, 1).toUpperCase() + varios[i].first.substring(1) + " automation", i == 0});
	menu.abrir(m_menuEn, std::move(items));
}

void Ventana::menuEn(Mando& m, const Punto donde, const bool conValor)
{
	cerrarValor();
	m_mando = &m;
	m_menuDaw = nullptr;
	m_delDaw.clear();
	std::vector<Menu::Item> items;
	if(conValor && m.seEscribe())
		items.push_back({0, "Enter value"});
	if(auto* daw = getHostContext())
		if((m_menuDaw = daw->getContextMenuForParameter(&m.parametro())))
		{
			const auto suyo = m_menuDaw->getEquivalentPopupMenu();
			bool raya = !items.empty();
			const std::function<void(const juce::PopupMenu&, const juce::String&)> sumar = [&](const juce::PopupMenu& p, const juce::String& de) {
				for(juce::PopupMenu::MenuItemIterator i(p); i.next();)
				{
					const auto& x = i.getItem();
					if(x.isSeparator)
						raya = !items.empty();
					else if(x.subMenu)
						sumar(*x.subMenu, de + x.text + ": ");
					else if(x.text.isNotEmpty() && !x.isSectionHeader && items.size() < 18)	// los que entran en el panel
					{
						items.push_back({100 + int(m_delDaw.size()), de + x.text, raya, !x.isEnabled || !x.action, x.isTicked});
						m_delDaw.push_back(x.action);
						raya = false;
					}
				}
			};
			sumar(suyo, {});
			if(m_delDaw.empty())	// hay DAW que sólo muestran el suyo
				items.push_back({1, "Automation", raya});
		}
	if(!items.empty())
		menu.abrir(donde, std::move(items));
}

void Ventana::escribirValor(Mando& m)
{
	m_mando = &m;
	m_mandoEn = todo.getLocalArea(&m, m.getLocalBounds());
	valor.setBounds(juce::Rectangle<int>(std::max(88, m_mandoEn.getWidth()), 28).withCentre({m_mandoEn.getCentreX(), m_mandoEn.getBottom() - 11}).constrainedWithin(todo.getLocalBounds()));
	valor.setText(m.texto(), false);
	valor.setVisible(true);
	valor.toFront(false);
	valor.grabKeyboardFocus();
	valor.selectAll();
}

void Ventana::cerrarValor()
{
	if(!valor.isVisible())
		return;
	m_mando = nullptr;
	const bool suyo = valor.hasKeyboardFocus(true);
	valor.setVisible(false);
	if(suyo)
		m_foco.devolver(*this);
}

void Ventana::mouseDown(const juce::MouseEvent& e)
{
	auto* const c = e.eventComponent;
	if(c != &valor && !valor.isParentOf(c))
		cerrarValor();
	if(c != &placa.nombre && !placa.nombre.isParentOf(c))
		placa.dejarDeNombrar(true);
	matriz.tocado(c);
	if(!dynamic_cast<juce::TextEditor*>(c) && !c->findParentComponentOfClass<juce::TextEditor>())
		m_foco.devolver(*this);
	if(enCual() == Main && !enBiblioteca())
		for(int i = 0; i < 2; ++i)
			if(Rect(i ? 730 : Izq, Arriba, AnchoLado, AltoLados).contains(e.getEventRelativeTo(&todo).position))
				m_ultimo = i;
}

void Ventana::timerCallback()
{
	if(!isShowing())	// minimizada: al volver se pinta todo
		todo.repaint();
	m_foco.mirar(*this);
	niveles.mostrar(m_p.pico(0), m_p.pico(1));
	bend.mostrar(float(m_p.bend() - 8192) / (m_p.bend() < 8192 ? 8192.f : 8191.f));
	mod.mostrar(float(m_p.rueda()) / 127);
	teclado.sonando([this](int n) { return m_p.suena(n); });
	if(placa.isVisible())
		placa.tic();
	grande.tic();
	matriz.tic();
	modulos.tic();
	capa.tic();
	if(campo.isShowing())
		for(int i = 0; i < 2; ++i)
			campo.vivo(i, capa.vivo(i ? "b_pan" : "a_pan"));
	ladoMudo();	// el volumen también lo mueve el DAW
	if(valor.isVisible() && (!m_mando || todo.getLocalArea(m_mando, m_mando->getLocalBounds()) != m_mandoEn))	// la fila de efectos se corrió
		cerrarValor();
	if(m_p.voz(0) != m_vista[0] || m_p.voz(1) != m_vista[1])	// la automatización también edita
		actualizar();
}

// ---- Acciones --------------------------------------------------------------

void Ventana::poner(juce::RangedAudioParameter& p, const float v)
{
	const float n = p.convertTo0to1(v);
	if(n == p.getValue())
		return;
	p.beginChangeGesture();
	p.setValueNotifyingHost(n);
	p.endChangeGesture();
}

void Ventana::abrirSyx(const int i, const juce::File& f)
{
	bool bien = false;
	cambio([&] { bien = m_p.abrirCartucho(i, f); });
	m_aviso[i] = bien ? juce::String() : "Not a DX7 cartridge: " + f.getFileName();
	if(bien)
	{
		cartuchos.leer(f.getParentDirectory());
		elegir.busca.setText({}, false);	// que se vea el que se abrió
		if(elegir.isVisible())
			elegir.abrir(i ? Biblioteca::B : Biblioteca::A, f.getFileNameWithoutExtension());
	}
	else
		cerrarBiblioteca();	// el aviso está en la pantalla del lado
	actualizar();
}

void Ventana::acomodar(const bool conBiblioteca, const bool dePerformances)
{
	for(auto* c : deMain())
		c->setVisible(enCual() == Main && !conBiblioteca && !m_forma);
	editar.setVisible(enEdit() && !conBiblioteca && !m_forma);
	modulos.setVisible(enCual() == Effects && !conBiblioteca && !m_forma);
	matriz.cerrar();
	matriz.setBounds(Rect(Izq, Arriba, 1148, 529).expanded(Aire).toNearestInt());
	matriz.setVisible(enCual() == Matrix && !conBiblioteca && !m_forma);
	placa.dejarDeNombrar(true);
	grande.dejarDeNombrar();
	placa.setTopLeftPosition((enCual() == Main ? Libre : LibreEdit).getPosition().toInt());
	placa.setVisible(!conBiblioteca);
	placa.estela.cortar();
	placa.cursor.setVisible(false);
	if(placa.isVisible())
		placa.tic();
	grande.setBounds(Rect(Izq, Arriba, 1148, enCual() == Main ? AltoLados : 529).expanded(Aire).toNearestInt());
	grande.setVisible(m_forma && !conBiblioteca);
	grande.cursor.setVisible(false);
	if(grande.isVisible())
	{
		grande.mostrar(placa.cual());
		grande.tic();
	}
	modulos.cerrarListas();
	menu.cerrar();
	cerrarValor();
	for(auto* c : std::initializer_list<juce::Component*>{&bend, &mod, &rango, &teclado})
		c->setVisible(enCual() == Main || conBiblioteca);
	elegir.setVisible(conBiblioteca && !dePerformances);
	presets.setVisible(conBiblioteca && dePerformances);
	principal.setToggleState(enCual() == Main, juce::dontSendNotification);
	edit.setToggleState(enEdit(), juce::dontSendNotification);
	matrix.setToggleState(enCual() == Matrix, juce::dontSendNotification);
	efectos.setToggleState(enCual() == Effects, juce::dontSendNotification);
	todo.repaint();
}

void Ventana::pestana(const Pestana e)
{
	editar.dejarDeNombrar();
	m_pestana = e;
	m_forma = false;
	if(enEdit())
		editar.mostrar(m_ultimo);
	acomodar(false);
	actualizar();
	m_foco.devolver(*this);
}

void Ventana::forma(const bool abierta)
{
	if(abierta == m_forma || enBiblioteca())
		return;
	m_forma = abierta;
	acomodar(false);
}

void Ventana::biblioteca(const Biblioteca::Que q)
{
	m_forma = false;
	editar.dejarDeNombrar();
	if(q == Biblioteca::Performances)
	{
		acomodar(true, true);
		presets.abrir();
		m_foco.devolver(*this);	// si venía de escribir en la ficha
		return leerPerformances();
	}
	m_ultimo = q == Biblioteca::B;
	acomodar(true);
	m_mias = Procesador::leerMias();
	actualizar();
	const auto x = m_p.info(q == Biblioteca::B);
	elegir.abrir(q, x.cartucho, x.mia.isNotEmpty());
	actualizar();
}

void Ventana::cerrarBiblioteca()	// vuelve a la pestaña donde estaba
{
	if(enBiblioteca())
		pestana(enCual());
}

void Ventana::elegido()
{
	cerrarBiblioteca();
	// Otro clic seguido caería en la perilla que quedó abajo, y la volvería a su valor inicial
	const auto oir = [](Ventana& v, bool si) { for(juce::Component* c : {&v.marco, static_cast<juce::Component*>(&v.todo)}) c->setInterceptsMouseClicks(si, si); };
	oir(*this, false);
	juce::Timer::callAfterDelay(juce::MouseEvent::getDoubleClickTimeout(), [oir, v = SafePointer<Ventana>(this)] {
		if(v)
			oir(*v, true);
	});
}

// Al llegar al final de un cartucho sigue con el de al lado
void Ventana::moverPreset(const int i, const int cuanto)
{
	const auto x = m_p.info(i);
	const auto l = cartuchos.lista();
	m_aviso[i] = {};
	for(int c = 0; x.mia.isNotEmpty() && c < int(m_mias.size()); ++c)	// una de My voices sigue con las de al lado
		if(m_mias[size_t(c)].archivo.getFileNameWithoutExtension() == x.mia)
		{
			const int n = int(m_mias.size());
			return cambio([&] { m_p.poner(i, m_mias[size_t((c + cuanto + n) % n)]); });
		}
	for(int c = 0; c < int(l->size()); ++c)
		if((*l)[size_t(c)].nombre() == x.cartucho)
		{
			const int total = int(l->size()) * 32, n = (c * 32 + x.elegido + cuanto + total) % total;
			const auto& nuevo = (*l)[size_t(n / 32)];
			return cambio([&] { m_p.poner(i, nuevo.archivo, nuevo.banco, n % 32); });
		}
	if(x.cartucho.isEmpty() && !l->empty())	// la voz inicial: del primero al que sigue, o el último
	{
		const auto& nuevo = cuanto > 0 ? l->front() : l->back();
		return cambio([&] { m_p.poner(i, nuevo.archivo, nuevo.banco, cuanto > 0 ? 0 : 31); });
	}
	cambio([&] { m_p.elegir(i, (x.elegido + cuanto + 32) % 32); });
}

void Ventana::leerPerformances()
{
	m_performances = Procesador::leerPerformances();
	presets.orden(Procesador::nuevasPrimero());
	actualizar();
}

bool Ventana::abrirPerformance(const int i)
{
	const auto f = m_performances[size_t(i)].archivo;
	bool bien = false;
	cambio([&] { bien = m_p.abrirPerformance(f); });
	modulos.correr(0, false);	// otra performance se mira desde el primer efecto
	if(!bien)
	{
		leerPerformances();
		presets.falla("Could not open it");
	}
	return bien;
}

void Ventana::nuevaPerformance()
{
	m_aviso[0] = m_aviso[1] = {};
	cambio([this] { m_p.nuevaPerformance(); });
	modulos.correr(0, false);
	elegido();
}

void Ventana::menuInit(const int i, juce::Component& pantalla)
{
	cerrarValor();
	const auto r = todo.getLocalArea(&pantalla, pantalla.getLocalBounds()).toFloat().reduced(Aire);
	menu.abrir({r.getX(), r.getBottom() + 4}, {{6 + i, i ? "Init side B" : "Init side A"}});
}

void Ventana::moverPerformance(const int cuanto)	// recorre lo que deja pasar el filtro
{
	const auto v = presets.visibles();
	const int n = int(v.size());
	if(!n)
		return;
	int k = cuanto > 0 ? -1 : 0;	// si la que suena no está: la primera o la última
	for(int i = 0; i < n; ++i)
		if(m_performances[size_t(v[size_t(i)])].nombre() == m_p.performance())
			k = i;
	abrirPerformance(v[size_t((k + cuanto + n) % n)]);
}

void Ventana::guardar()
{
	if(presets.isVisible() && presets.guardando())
		return;
	m_forma = false;
	editar.dejarDeNombrar();
	leerPerformances();
	auto n = m_p.performance();
	juce::String etiqueta;
	bool fabrica = false;
	for(const auto& p : m_performances)
		if(p.nombre() == n)
		{
			etiqueta = p.etiqueta;
			fabrica = p.fabrica;
		}
	const auto hay = [this](const juce::String& x) { return std::any_of(m_performances.begin(), m_performances.end(), [&](const auto& p) { return p.nombre().equalsIgnoreCase(x); }); };
	if(fabrica)	// no se pisa: el nombre lo elegís vos
		n = {};
	else
		for(int i = 1; n.isEmpty(); ++i)
			if(const auto libre = "New performance" + (i > 1 ? " " + juce::String(i) : juce::String()); !hay(libre))
				n = libre;
	acomodar(true, true);
	presets.abrirParaGuardar(n, etiqueta, Procesador::ultimoAutor());
	actualizar();
}

// ---- Mostrar ---------------------------------------------------------------

void Ventana::actualizar()
{
	const auto p = m_p.performance();
	for(int i = 0; i < 2; ++i)
	{
		const auto x = m_p.info(i);
		const bool mia = x.mia.isNotEmpty(), sin = !mia && x.cartucho.isEmpty(), aviso = m_aviso[i].isNotEmpty();
		const auto voz = x.nombre.isEmpty() ? juce::String("(no name)") : x.nombre;
		const auto numero = "Preset " + juce::String(x.elegido + 1), editada = juce::String(x.editada ? ", edited" : "");
		const auto origen = aviso ? m_aviso[i] : mia ? juce::String("My voices") : sin ? juce::String(cartuchos.lista()->empty() ? "Click to open a .syx" : "Initial voice") : "Cartridge " + x.cartucho;
		m_vista[i] = m_p.voz(i);
		lado(i).visor.mostrar(voz, origen, (mia ? juce::String("Saved voice") : sin ? juce::String("No cartridge") : numero) + editada, m_p.lado[i].on->get());
		if(i == editar.lado())
			editar.pantalla(voz, origen + (mia || sin || aviso ? juce::String() : ", " + numero) + editada);
		if(elegir.isVisible() && i == (elegir.que() == Biblioteca::B))
		{
			std::vector<Biblioteca::Mia> mias;
			for(const auto& m : m_mias)
				mias.push_back({juce::String(m.voz.nombre()).trim(), m.archivo.getFileNameWithoutExtension() == x.mia});
			elegir.datos(cartuchos.lista(), cartuchos.leyendo(), std::move(mias), mia ? juce::String() : x.cartucho, x.elegido);
		}
	}
	modulado();
	editar.refrescar();
	presets.datos(m_performances, p);
	const auto v = presets.visibles();
	const int n = int(v.size());
	const auto deEsta = std::find_if(m_performances.begin(), m_performances.end(), [&](const auto& x) { return x.nombre() == p; });
	const bool retocada = deEsta != m_performances.end() && m_p.retocada(deEsta->archivo);
	const auto filtro = presets.filtro();	// por dónde pasan las flechas
	perf.mostrar(p.isEmpty() ? juce::String("New performance") : p, {}, p.isEmpty() ? juce::String("Not saved") : !retocada ? filtro : filtro.isEmpty() ? juce::String("Edited") : filtro + ", edited", true);
	const bool ficha = presets.isVisible() && presets.guardando();	// con la ficha abierta, lo que suena no cambia
	guarda.setEnabled(!ficha);
	perfAntes.setEnabled(n > 0 && !ficha);
	perfDespues.setEnabled(n > 0 && !ficha);
	atras.setEnabled(m_p.hayDeshacer());
	adelante.setEnabled(m_p.hayRehacer());
}

void Ventana::ladoMudo()
{
	const auto& l = m_p.lado[editar.lado()];
	const auto vol = l.vol->paramID;
	editar.visor.prenderInicial(l.on->get());
	editar.suena(l.on->get() && (l.vol->get() > 0 || capa.mueve([&](const juce::String& d) { return d == vol; })));	// en cero, una modulación lo puede subir
}

void Ventana::modulado()
{
	capa.refrescar();
	placa.refrescar();
	if(matriz.isVisible())
		matriz.refrescar();
	if(grande.isVisible())
		grande.refrescar();
	const auto deVoz = [this](const juce::String& lado) {	// lo de la voz; la mezcla está en Main
		return capa.mueve([&](const juce::String& d) { return d.startsWith(lado) && !(d.endsWith("_pan") || d.endsWith("_vol") || d.endsWith("_cents") || d.endsWith("_octava")); });
	};
	ladoMudo();
	const bool enA = deVoz("a_"), enB = deVoz("b_");
	edit.avisar(enA || enB);
	editar.editA.avisar(enA);
	editar.editB.avisar(enB);
	efectos.avisar(capa.mueve([](const juce::String& d) { return d.startsWith("fx"); }));
	for(auto& c : editar.cartas)
	{
		const auto id = juce::String(editar.lado() ? "b_op" : "a_op") + juce::String(c->n) + "_";
		if(const bool hay = capa.mueve([&](const juce::String& d) { return d.startsWith(id); }); hay != c->avisa)
		{
			c->avisa = hay;
			c->repaint();
		}
	}
}

void Ventana::parametros()
{
	const bool sp = m_p.modo->getIndex() == 1;
	bool cambioOn = false;
	for(int i = 0; i < 2; ++i)
	{
		const bool on = m_p.lado[i].on->get();
		auto& l = lado(i);
		cambioOn |= l.letra.getToggleState() != on;
		l.letra.setToggleState(on, juce::dontSendNotification);
		for(auto* c : std::initializer_list<juce::Component*>{&l.pan, &l.vol, &l.cents, &l.transpose, &l.antes, &l.presets, &l.despues, &l.mono, &l.glide})
			c->setAlpha(on ? 1.f : .45f);
		l.mono.setToggleState(m_p.lado[i].mono->get(), juce::dontSendNotification);
		campo.mostrar(i, {on, m_p.lado[i].pan->get(), m_p.lado[i].vol->get()});
	}
	if(cambioOn)
		actualizar();
	dual.setToggleState(!sp, juce::dontSendNotification);
	split.setToggleState(sp, juce::dontSendNotification);
	corteMenos.setEnabled(sp);
	corteMas.setEnabled(sp);
	teclado.mostrar(sp, m_p.corte->get(), m_p.lado[0].on->get(), m_p.lado[1].on->get());
	todo.repaint(VidrioCorte.getSmallestIntegerContainer());
}

void Ventana::Panel::paint(juce::Graphics& g)
{
	const auto cual = v.enBiblioteca() ? Main : v.enCual();
	fondos[cual].dibujar(g, Ancho, Alto, [this, cual](juce::Graphics& f) { v.fondo(f, cual); });
	if(v.enEdit())	// la cinta, del color del lado
	{
		const auto c = colorDe(v.m_ultimo);
		g.setGradientFill({c.brighter(.18f), 0, 84, c.darker(.1f), 0, 93, false});
		g.fillRect(30, 84, 1180, 9);
	}
	if(cual != Main || v.enBiblioteca())
		return;
	const bool sp = v.m_p.modo->getIndex() == 1;
	escribir(g, sp ? nombreNota(v.m_p.corte->get()) : juce::String("-"), VidrioCorte.withTrimmedBottom(18).translated(0, 3), Gruesa, 22, Claro.withAlpha(sp ? 1.f : .6f));
	escribir(g, "Split point", VidrioCorte.withTrimmedTop(26).withTrimmedBottom(3), Media, 12, Suave.withAlpha(sp ? 1.f : .7f));
}

void Ventana::fondo(juce::Graphics& g, const Pestana cual) const
{
	const auto e = estilo(Claro);
	juce::Path chapa;
	chapa.addRectangle(0.f, 0.f, float(Ancho), float(Alto));
	piezas::superficie(g, chapa, e.chapa, e.chapa2, piezas::Acabado::Pintura);
	for(const bool der : {false, true})
	{
		const Rect r(der ? Ancho - 30.f : 0.f, 0, 30, float(Alto));
		piezas::madera(g, r, Colour(0xff7a3f26), der ? 5 : 3);
		const float x = der ? r.getX() - 8 : r.getRight();	// la sombra del lateral sobre la chapa
		const auto s = juce::Colours::black.withAlpha(.45f), nada = juce::Colours::transparentBlack;
		g.setGradientFill({der ? nada : s, x, 0, der ? s : nada, x + 8, 0, false});
		g.fillRect(x, 0.f, 8.f, float(Alto));
	}
	const auto izq = juce::Justification::centredLeft;
	escribir(g, "Garyware", {46, 12, 160, 20}, Italica, 16, Claro, izq);
	escribir(g, "GB-1", {46, 33, 160, 44}, Gruesa, 43, juce::Colours::black.withAlpha(.5f), izq);
	escribir(g, "GB-1", {46, 31, 160, 44}, Gruesa, 43, Claro, izq);

	// La franja de los dos colores, con el corte inclinado
	for(int i = 0; i < 2; ++i)
	{
		juce::Path p;
		p.startNewSubPath(i ? 632.f : 30.f, 84);
		p.lineTo(i ? 1210.f : 626.f, 84);
		p.lineTo(i ? 1210.f : 610.f, 93);
		p.lineTo(i ? 616.f : 30.f, 93);
		p.closeSubPath();
		g.setColour(juce::Colours::black.withAlpha(.4f));
		g.fillPath(p, juce::AffineTransform::translation(0, 2));
		g.setGradientFill({colorDe(i).brighter(.18f), 0, 84, colorDe(i).darker(.1f), 0, 93, false});
		g.fillPath(p);
	}

	const auto libre = cual == Main ? Libre : LibreEdit;	// en las otras, abajo de todo
	piezas::placa(g, libre, 6, Placa);
	PlacaMod::fondo(g, libre.getPosition());
	if(cual == Matrix)
		return;	// su placa va aparte
	if(cual == Effects)
		return Efectos::fondo(g);
	if(cual == Edit)
		return Edicion::fondo(g);
	for(const auto& r : {Rect(Izq, Arriba, AnchoLado, AltoLados), Rect(730, Arriba, AnchoLado, AltoLados), Medio})
		piezas::placa(g, r, 6, Placa);
	for(const auto& r : {Vidrio, VidrioCorte})
	{
		piezas::hundido(g, r, 6, Colour(0xff0d0b0a));
		const auto v = r.reduced(4);
		g.setGradientFill({Colour(0xff241e1a), v.getCentreX(), v.getCentreY(), Colour(0xff100d0b), v.getX(), v.getY(), true});
		g.fillRoundedRectangle(v, 3);
	}
	piezas::hundido(g, {135, 670, Teclado::Ancho + 6, 107}, 3, Colour(0xff0b0908));
}
