// La modulación en el plugin: que se guarde, se deshaga y mueva; la placa de abajo y arrastrar para asignar.
// Licencia: GPL v3.
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

bool sinPisarse(juce::Component& c);	// prueba_ventana.cpp

static juce::MemoryBlock estado(Procesador& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }
static void abrir(Procesador& p, const juce::MemoryBlock& m) { p.setStateInformation(m.getData(), int(m.getSize())); }
static void pone(juce::RangedAudioParameter& q, const float x) { q.setValueNotifyingHost(q.convertTo0to1(x)); }

static Modulacion ejemplo()
{
	Modulacion m;
	m.filas = {{mod::Lfo1, "a_pan", .35f, true, false}, {mod::Mac1, "b_op2_nivel", -.4f, false, true}, {-1, "a_vol", .25f, false, false}, {mod::Env1, "", 1, false, false},
		{mod::Mac2, "fx1_p2", .5f, false, false}, {mod::Velocity, "lfo1_rate", .2f, false, false}};
	m.nombres[0] = "Brillo";
	m.formas[2] = modula::forma(6);
	m.dobleces[1] = {1.5f, 0, -2.5f};
	return m;
}

static void guardadoMod()
{
	Procesador p;
	bool lugar = p.getParameters().size() == 577 && p.getParameters()[354] == p.out;
	const auto id = [&](int i) { return static_cast<juce::RangedAudioParameter*>(p.getParameters()[i])->paramID; };
	lugar &= id(355) == "mac1" && id(359) == "lfo1_rate" && id(391) == "env1_dem" && id(401) == "rnd1_rate" && id(410) == "rnd2_tipo" && id(411) == "fx_on" && id(412) == "fx5_tipo" && id(421) == "fx5_p5" && id(422) == "fx6_tipo" && id(431) == "fx6_p5" && id(432) == "fx1_p6" && id(437) == "fx6_p6" && id(438) == "a_mono" && id(439) == "a_glide" && id(440) == "b_mono" && id(441) == "b_glide" && id(442) == "bend" && id(443) == "fx1_p7" && id(446) == "fx1_p10" && id(447) == "fx1_comp" && id(448) == "fx1_low_dt" && id(463) == "fx1_one_ur" && id(464) == "fx2_p7" && id(568) == "fx6_one_ur" && id(569) == "rnd1_dem" && id(570) == "rnd1_ent" && id(572) == "rnd2_ent" && id(573) == "lfo1_cant" && id(576) == "lfo4_cant" && id(314) == "fx1_tipo";
	probar("los 355 de antes siguen en su lugar y los nuevos van al final", lugar);

	pone(*p.efecto[0].tipo, fx::Drive);
	const auto m = ejemplo();
	p.modulacion(m);
	pone(*p.modulos.mac[0], 70);
	pone(*p.modulos.lfo[1].div, 2);
	const auto e = estado(p);
	{
		Procesador q;
		abrir(q, e);
		probar("el proyecto guarda la modulacion entera", q.modulacion() == m && estado(q) == e && q.modulos.mac[0]->get() == 70 && q.modulos.lfo[1].div->getIndex() == 2);
		q.modulacion({});
		pone(*q.modulos.mac[0], 0);
		p.guardarPerformance("Con modulacion");
		probar("y la performance tambien", q.abrirPerformance(Procesador::archivoPerformance("Con modulacion")) && q.modulacion() == m && q.modulos.mac[0]->get() == 70);
	}
	juce::MemoryOutputStream bloque;
	m.escribir(bloque);
	const size_t largo = 4 + bloque.getDataSize();
	{
		Procesador a;
		pone(*a.modulos.env[0].p[1], 100);
		probar("el maximo dice 5 s: " + a.modulos.env[0].p[1]->getCurrentValueAsText(), a.modulos.env[0].p[1]->getCurrentValueAsText() == "5.0 s");
	}
	{
		Procesador q;
		const auto limpio = estado(q);
		bool igual = true;
		for(size_t n = e.getSize() - largo; n < e.getSize(); ++n)
			q.setStateInformation(e.getData(), int(n));
		igual &= estado(q) == limpio;
		probar("cortado en cualquier punto del bloque nuevo: no cambia nada", igual);
		juce::Random azar(7);
		for(int i = 0; i < 1500; ++i)
		{
			auto roto = e;
			for(int k = 0; k < 4; ++k)
				roto[e.getSize() - largo + size_t(azar.nextInt(int(largo)))] = char(azar.nextInt(256));
			abrir(q, roto);
			for(const auto& f : q.modulacion().filas)
				igual &= std::isfinite(f.cantidad) && std::abs(f.cantidad) <= 1 && f.fuente < mod::Fuentes && (f.destino.isEmpty() || f.fuente < 0 || q.acepta(f.fuente, f.destino));
			for(const auto& f : q.modulacion().formas)
				igual &= f.n >= 2 && f.n <= mod::Puntos && f.p[0].x == 0;
			for(const auto& d : q.modulacion().dobleces)
				igual &= std::abs(d.a) <= 3 && std::abs(d.d) <= 3 && std::abs(d.r) <= 3;
		}
		juce::AudioBuffer<float> b(2, 512);
		juce::MidiBuffer midi;
		q.prepareToPlay(48000, 512);
		q.processBlock(b, midi);
		probar("con datos rotos no se cuelga y descarta lo que no tiene sentido", igual);
	}
	{
		auto malo = m;
		malo.filas = {{mod::Lfo1, "nada", .5f, false, false}, {mod::Lfo1, "lfo2_sync", .5f, false, false}, {mod::Mac1, "fx3_p1", .5f, false, false}, {mod::Mac1, "a_pan", .5f, false, false}};
		malo.nombres[1] = "Un nombre larguisimo";
		Procesador q;
		q.modulacion(malo);
		const auto s = estado(q);
		abrir(q, s);
		const auto r = q.modulacion();
		probar("un destino que no existe se descarta; el nombre queda en 14 letras", r.filas.size() == 1 && r.filas[0].destino == "a_pan" && r.nombres[1].length() == 14);
	}
}

static void deshacerMod()
{
	Procesador p;
	const auto paso = [&](auto f) { p.empezarCambio(); f(); p.terminarCambio(); };
	std::vector<Modulacion> v{p.modulacion()};
	const auto cambia = [&](auto f) { auto m = p.modulacion(); f(m); paso([&] { p.modulacion(m); }); v.push_back(m); };
	cambia([](Modulacion& m) { m.filas.push_back({mod::Lfo1, "a_pan", .25f, true, false}); });
	cambia([](Modulacion& m) { m.filas[0].cantidad = -.6f; });
	cambia([](Modulacion& m) { m.nombres[3] = "Aire"; });
	cambia([](Modulacion& m) { m.formas[0] = modula::forma(4); });
	cambia([](Modulacion& m) { m.filas.clear(); });
	bool bien = true;
	for(size_t i = v.size() - 1; i-- > 0;) { p.deshacer(); bien &= p.modulacion() == v[i]; }
	for(size_t i = 1; i < v.size(); ++i) { p.rehacer(); bien &= p.modulacion() == v[i]; }
	probar("deshacer y rehacer: conexion, cantidad, nombre, forma y borrar", bien);

	paso([&] { p.ponerEfecto(1, fx::Delay); });
	cambia([](Modulacion& m) { m.filas = {{mod::Mac1, "fx2_p1", .5f, false, false}, {mod::Mac1, "a_vol", .5f, false, false}}; });
	const auto con = p.modulacion();
	paso([&] { p.ponerEfecto(1, fx::Reverb); });
	const auto sin = p.modulacion();
	p.deshacer();
	probar("cambiar un efecto quita sus modulaciones y deshacer las trae", sin.filas.size() == 1 && sin.filas[0].destino == "a_vol" && p.modulacion() == con && p.efecto[1].tipo->getIndex() == fx::Delay);

	bool nombres = true;
	int total = 0;
	for(const auto& g : p.destinos())
		for(const auto& u : g.uno)
		{
			++total;
			nombres &= p.acepta(mod::Mac1, u.id);
		}
	std::printf("       %d destinos; %s\n", total, p.nombreDestino("a_op2_nivel").toRawUTF8());
	probar("todos los destinos de la lista se pueden mover", nombres && total > 250 && p.nombreDestino("a_op2_nivel") == "A, operator 2: Level" && p.acepta(mod::Lfo1, "lfo2_rate") && p.acepta(mod::Env1, "mac2") && p.acepta(mod::Rnd1, "rnd2_ent") && p.nombreDestino("mac1") == "Macros: Macro 1" && !p.acepta(mod::Mac1, "out") && !p.acepta(mod::Mac1, "modo"));
}

static void suenaMod(const juce::File& syx)
{
	Procesador p;
	p.abrirCartucho(0, syx);
	pone(*p.lado[1].on, 0);
	p.prepareToPlay(48000, 512);
	const auto tocar = [&](bool nota) {
		juce::AudioBuffer<float> b(2, 512);
		float m = 0;
		for(int i = 0; i < 20; ++i)
		{
			juce::MidiBuffer midi;
			if(nota && !i)
				midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(110)), 0);
			p.processBlock(b, midi);
			if(i > 9)
				m = std::max(m, b.getMagnitude(0, 512));
		}
		return m;
	};
	const float antes = tocar(true);
	Modulacion m;
	m.filas = {{mod::Mac1, "a_vol", -1, false, false}};
	p.modulacion(m);
	const float quieto = tocar(false);
	pone(*p.modulos.mac[0], 100);
	const float callado = tocar(false);
	const float vivo = p.vivo(0);
	m.filas[0].muda = true;
	p.modulacion(m);
	probar("un macro baja el volumen de verdad, y al silenciarlo vuelve", antes > .01f && quieto > .005f && callado < 1e-4f && vivo == 0 && tocar(false) > .005f);
}

// ---- La ventana ------------------------------------------------------------

using panel::Punto;

static Punto centro(const juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); }

static void llevar(Ventana& v, panel::Fuente& f, const Punto adonde, const bool suelta = true)	// adonde: en el panel
{
	const auto a = centro(f), b = f.getLocalPoint(&v.capa, adonde);
	f.mouseDown(mouse(f, a, a));
	for(int i = 1; i <= 6; ++i)
		f.mouseDrag(mouse(f, a + (b - a) * (float(i) / 6), a));
	if(suelta)
	{
		f.mouseUp(mouse(f, b, a));
		esperar();
	}
}
static Punto enPanel(Ventana& v, juce::Component& c) { return v.capa.getLocalPoint(&c, centro(c)); }

static void deLaPlaca(const juce::File& syx, const juce::File& fotos)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.abrirCartucho(1, syx);
	p.ponerEfecto(0, fx::Drive);
	p.ponerEfecto(3, fx::Reverb);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	auto& q = v.placa;
	v.setSize(1240, 790);
	esperar();

	bool bien = true, lugar = true;
	for(const auto pestana : {Ventana::Main, Ventana::Edit, Ventana::Matrix, Ventana::Effects})
	{
		v.pestana(pestana);
		lugar &= q.isVisible() && q.getY() == (pestana == Ventana::Main ? 522 : 646) && v.todo.getLocalBounds().contains(q.getBounds());
		for(auto& f : q.fuentes)
		{
			clic(*f, centro(*f));
			bien &= q.cual() == f->cual && f->elegida() && sinPisarse(q);
			int perillas = 0;
			for(auto& k : q.perillas)
				perillas += k->isVisible();
			bien &= perillas == (f->cual >= mod::Rnd1 ? 4 : f->cual >= mod::Env1 ? 5 : 6) && q.sync.isVisible() == (f->cual < mod::Env1 || f->cual > mod::Env2);
		}
	}
	probar("la placa esta en las cuatro pestanas y nada se pisa", lugar && bien);
	v.pestana(Ventana::Main);
	probar("Main, con la placa: nada se pisa", sinPisarse(v.todo));

	// Los botones de cada fuente
	clic(*q.fuentes[1], centro(*q.fuentes[1]));
	clic(q.despues);
	const bool triangulo = p.modulacion().formas[1] == modula::forma(1) && q.forma.getButtonText() == "Triangle";
	clic(q.antes); clic(q.antes);
	const bool pasos = q.forma.getButtonText() == "Wind";	// para atrás de la primera, la última de las que trae
	clic(q.modo); clic(q.sync);
	probar("LFO: forma, modo y tempo", triangulo && pasos && p.modulos.lfo[1].modo->getIndex() == mod::Trigger && p.modulos.lfo[1].sync->get() && q.compas.isVisible() && !q.perillas[0]->isVisible() && sinPisarse(q));
	{	// Amount
		auto& cant = *p.modulos.lfo[1].cant;
		auto& k = *q.perillas[5];
		const auto antes = p.modulacion();
		const bool entera = cant.get() == 100 && k.isVisible() && p.nombreDestino("lfo2_cant") == "LFO 2: Amount";
		arrastrar(k, {20, 20}, {20, 60});
		const bool baja = cant.get() < 100;
		k.mouseDoubleClick(mouse(k, {20, 20}, {20, 20}, 2));
		const bool vuelve = cant.get() == 100;
		pone(cant, 0);
		llevar(v, q.macros[2]->fuente, enPanel(v, k));
		const auto f = p.modulacion().filas;
		foto(v, fotos.getChildFile("mod-amount.png"), 1.5f);
		probar("Amount: arranca en 100, se mueve y recibe un macro", entera && baja && vuelve && f.size() == antes.filas.size() + 1 && f.back().fuente == mod::Mac3 && f.back().destino == "lfo2_cant" && v.capa.asa(k).x > 0);
		{	// la pantallita: la onda y el punto siguen a Amount, y el punto deja estela
			const std::array<float, 3> era{float(p.modulos.lfo[1].sync->get()), float(p.modulos.lfo[1].modo->getIndex()), p.modulos.lfo[1].rate->get()};
			const auto altura = [&] { return float(v.placa.cursor.getBounds().getCentreY()) - float(enPanel(v, q.dibujo).y); };	// desde el medio, para abajo
			const auto andar = [&](int n, float hz) {
				pone(*p.modulos.lfo[1].sync, 0);
				pone(*p.modulos.lfo[1].modo, mod::Free);
				pone(*p.modulos.lfo[1].rate, hz);
				juce::AudioBuffer<float> b(2, 512);
				float alto = 1000, bajo = -1000;
				int conEstela = 0;
				for(int k = 0; k < n; ++k)	// un cuadro cada vez
				{
					juce::MidiBuffer mm;
					for(int t = 0; t < 3; ++t) p.processBlock(b, mm);
					juce::Thread::sleep(12);
					q.tic();
					alto = std::min(alto, altura()); bajo = std::max(bajo, altura());
					conEstela += v.placa.estela.isVisible();
				}
				return std::tuple(alto, bajo, conEstela);
			};
			const auto [a0, b0, e0] = andar(40, 38);
			foto(v, fotos.getChildFile("mod-lfo-cero.png"), 1.5f);
			p.modulacion(antes);
			pone(cant, 50);
			const auto [a5, b5, e5] = andar(40, 38);
			foto(v, fotos.getChildFile("mod-lfo-media.png"), 1.5f);
			pone(cant, 100);
			const auto [a1, b1, e1] = andar(40, 38);
			foto(v, fotos.getChildFile("mod-lfo-entera.png"), 1.5f);
			const auto [a9, b9, e9] = andar(20, 100);
			pone(*p.modulos.lfo[1].sync, era[0]); pone(*p.modulos.lfo[1].modo, era[1]); pone(*p.modulos.lfo[1].rate, era[2]);
			std::printf("       recorrido del punto: Amount 0, %g; 50, %g; 100, %g. Con estela %d, %d, %d de 40; a 100 Hz, %d de 20\n", b0 - a0, b5 - a5, b1 - a1, e0, e5, e1, e9);
			probar("la pantallita sigue a Amount", b0 - a0 <= 1 && b1 - a1 > 40 && std::abs((b5 - a5) / (b1 - a1) - .5f) < .1f);
			probar("el punto deja estela, y a 100 Hz no", e5 > 30 && e1 > 30 && e9 < 6);
		}
		p.modulacion(antes);
		pone(cant, 100);
		esperar();
	}
	arrastrar(q.compas, {20, 20}, {20, -40});
	const bool div = p.modulos.lfo[1].div->getIndex() != 8;
	{
		const auto antes = p.modulacion();
		llevar(v, q.macros[1]->fuente, enPanel(v, q.compas));
		llevar(v, *q.fuentes[5], enPanel(v, q.macros[0]->perilla));
		const auto f = p.modulacion().filas;
		pone(*p.modulos.lfo[1].div, 10);
		esperar();
		foto(v, fotos.getChildFile("mod-sync-lfo.png"), 1.5f);
		pone(*p.modulos.lfo[1].div, fx::Congela);
		esperar();
		foto(v, fotos.getChildFile("mod-freeze.png"), 1.5f);
		probar("la division de un LFO y un macro reciben modulacion", f.size() == antes.filas.size() + 2 && f[f.size() - 2].destino == "lfo2_rate" && f.back().destino == "mac1" && f.back().fuente == mod::Env2 && v.capa.asa(q.compas).x > 0 && v.capa.asa(q.macros[0]->perilla).x > 0);
		p.modulacion(antes);
		clic(*q.fuentes[1], centro(*q.fuentes[1]));
	}
	clic(q.sync);
	clic(*q.fuentes[7], centro(*q.fuentes[7]));
	clic(q.forma);
	probar("RND: el boton pasa al tipo siguiente", div && p.modulos.rnd[1].tipo->getIndex() == mod::Waves && !v.enForma());

	// Los nombres
	const auto nombre = [&](int i) { return p.modulacion().nombres[size_t(i)]; };
	auto& n0 = q.macros[0]->nombre;
	clic(n0, centro(n0));
	const bool abre = q.nombre.isVisible() && q.nombre.getText() == "Macro 1";
	q.nombre.setText("brightness");
	q.nombre.onReturnKey();
	const bool enter = nombre(0) == "Brightness" && !q.nombre.isVisible();
	clic(n0, centro(n0));
	q.nombre.setText("Otro");
	q.nombre.onEscapeKey();
	const bool escape = nombre(0) == "Brightness";
	clic(q.macros[1]->nombre, centro(q.macros[1]->nombre));
	q.nombre.setText(juce::String(juce::CharPointer_UTF8("\xc3\xb1" "and\xc3\xba Fm")));
	q.nombre.onReturnKey();
	const bool enie = nombre(1) == juce::String(juce::CharPointer_UTF8("\xc3\x91" "and\xc3\xba Fm"));
	p.deshacer();
	clic(q.macros[1]->nombre, centro(q.macros[1]->nombre));
	q.nombre.setText("Space");
	v.mouseDown(mouse(v.todo, {5, 5}, {5, 5}));
	const bool afuera = nombre(1) == "Space" && !q.nombre.isVisible();
	clic(q.macros[2]->nombre, centro(q.macros[2]->nombre));
	q.nombre.setText("  ");
	q.nombre.onReturnKey();
	probar("el nombre de un macro: Enter y un clic afuera lo guardan; Escape, no; empieza en mayuscula", enie && abre && enter && escape && afuera && nombre(2) == "Macro 3");
	clic(q.macros[1]->nombre, centro(q.macros[1]->nombre));
	q.nombre.setText("");
	q.nombre.onEscapeKey();
	const bool sigue = nombre(1) == "Space";
	clic(q.macros[1]->nombre, centro(q.macros[1]->nombre));
	q.nombre.setText(" ");
	q.nombre.onReturnKey();
	const bool suyo = nombre(1) == "Macro 2";
	p.deshacer();
	probar("vacio y Enter: vuelve a su nombre original, y se deshace", sigue && suyo && nombre(1) == "Space");
	p.deshacer();
	probar("y se deshace", nombre(1) == "Macro 2" && nombre(0) == "Brightness");
	p.rehacer();

	{	// Lo que ve el DAW
		struct Oye final : juce::AudioProcessorListener
		{
			void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
			void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& d) override { veces += d.parameterInfoChanged; }
			int veces = 0;
		} oye;
		esperar();
		p.addListener(&oye);
		const auto dice = [](juce::AudioProcessorParameter* x) { return x->getName(128); };
		auto& fx1 = p.efecto[0];
		const int tenia = fx1.tipo->getIndex();
		p.deshacer(); p.rehacer(); esperar();
		const bool macro = dice(p.modulos.mac[0]) == "Macro 1: Brightness" && dice(p.modulos.mac[2]) == "Macro 3" && p.modulos.mac[0]->paramID == "mac1";
		oye.veces = 0;
		p.ponerEfecto(0, fx::Reverb); esperar();
		const auto conReverb = dice(fx1.p[1]);
		const int aviso = oye.veces;
		p.ponerEfecto(0, fx::Vacio); esperar();
		probar("el DAW ve que mueve cada perilla: " + conReverb, macro && conReverb == "FX1 Reverb Mix" && dice(fx1.p[1]) == "FX1 Knob 2" && fx1.p[1]->paramID == "fx1_p2" && aviso > 0 && oye.veces > aviso);
		oye.veces = 0;
		fx1.p[1]->setValueNotifyingHost(.4f); esperar();
		probar("mover una perilla no le avisa nombres", oye.veces == 0);
		p.ponerEfecto(0, tenia); esperar();
		p.removeListener(&oye);
	}

	// La forma en grande
	auto& g = v.grande;
	auto& l = g.lienzo;
	clic(*q.fuentes[0], centro(*q.fuentes[0]));
	clic(q.dibujo, centro(q.dibujo));
	const bool abierta = v.enForma() && !v.campo.isVisible() && v.teclado.isVisible() && sinPisarse(g) && sinPisarse(v.todo);
	clic(*g.formas[1]);
	const auto forma = [&] { return p.modulacion().formas[0]; };
	const auto base = forma();
	dobleClic(l, l.en(.25f, .1f));
	const bool puso = forma().n == 4 && forma().p[1].x == .25f && std::abs(forma().p[1].y - .1f) < .02f;
	arrastrar(l, l.en(.25f, forma().p[1].y), l.en(.38f, .75f));
	const bool movio = forma().n == 4 && std::abs(forma().p[1].x - .375f) < .001f && forma().p[1].y == .75f;
	const auto m = l.medio(2);
	arrastrar(l, m, m + Punto(0, -56));
	const bool curvo = std::abs(forma().p[2].curva) > 3 && mod::curva(forma(), .75f) > .5f;
	arrastrar(l, l.en(.375f, .75f), l.en(.9f, .75f));
	const bool tope = forma().p[1].x == .5f;	// no pasa al de al lado
	p.deshacer();
	dobleClic(l, l.en(.375f, .75f));
	const bool saco = forma().n == 3;
	dobleClic(l, l.en(0, 0));
	const bool punta = forma().n == 3;
	for(int i = 0; i < 4; ++i)
		p.deshacer();
	esperar();
	probar("dibujar un LFO: agregar, mover, curvar y sacar puntos; todo se deshace", abierta && puso && movio && curvo && tope && saco && punta && forma() == base);
	for(int i = 0; i < 4; ++i)
		p.rehacer();
	clic(*g.grillas[0]);
	arrastrar(l, l.en(0, 0), l.en(.3f, .43f));
	probar("sin grilla el punto queda donde se lo suelta, y las puntas no se corren", std::abs(forma().p[0].y - .43f) < .01f && forma().p[0].x == 0);
	clic(g.redonda);
	const bool redonda = forma().redonda;
	{
		auto lleno = p.modulacion();
		auto& f = lleno.formas[0];
		f.n = mod::Puntos;
		for(int i = 0; i < f.n; ++i)
			f.p[size_t(i)] = {float(i) / float(f.n - 1), i % 2 ? .4f : .6f, 0};
		p.modulacion(lleno);
		esperar();
		dobleClic(l, l.en(.503f, .05f));
		probar("Round, y con todos los puntos no entra uno mas", redonda && forma() == f);
		clic(*g.formas[1]);
	}
	clic(*q.fuentes[4], centro(*q.fuentes[4]));
	const auto& env = p.modulos.env[0].p;
	const float d0 = env[2]->get(), s0 = env[3]->get(), a0 = env[1]->get();
	arrastrar(l, l.asas()[2], l.asas()[2] + Punto(40, -40));
	const bool dos = env[2]->get() > d0 && env[3]->get() > s0 && env[1]->get() == a0;
	p.deshacer();
	probar("dibujar una envolvente mueve sus perillas y se deshace de una vez", v.enForma() && dos && env[2]->get() == d0 && env[3]->get() == s0 && sinPisarse(g));
	bool cada = true;
	for(const int k : {0, 1, 3})	// Delay, Attack y Release
	{
		const int suya = k == 3 ? 4 : k;
		std::array<float, 5> antes;
		for(size_t i = 0; i < 5; ++i)
			antes[i] = env[i]->get();
		arrastrar(l, l.asas()[size_t(k)], l.asas()[size_t(k)] + Punto(30, 0));
		for(int i = 0; i < 5; ++i)
			cada &= i == suya ? env[size_t(i)]->get() > antes[size_t(i)] : env[size_t(i)]->get() == antes[size_t(i)];
	}
	probar("cada punto de la envolvente mueve su perilla y ninguna otra", cada);
	{	// los puntitos doblan
		const auto dob = [&] { return p.modulacion().dobleces[0]; };
		const mod::DoblezEnv viene;
		std::array<float, 5> perillas;
		for(size_t i = 0; i < 5; ++i)
			perillas[i] = env[i]->get();
		bool sigue = dob() == viene, vuelve = true, recta = true;
		for(int i = 0; i < 3; ++i)
		{
			const auto de = l.medio(i);
			const float dy = i == 0 ? -60.f : 14.f;
			arrastrar(l, de, de + Punto(0, dy));
			const auto d = dob();
			sigue &= std::abs(l.medio(i).y - de.y - dy) < 2 && (d.a != viene.a) == (i == 0) && (d.d != viene.d) == (i == 1) && (d.r != viene.r) == (i == 2);
			dobleClic(l, l.medio(i));
			const auto r = dob();
			recta &= (i == 0 ? r.a : i == 1 ? r.d : r.r) == 0;
			p.deshacer();
			esperar();
			recta &= dob() == d;
			p.deshacer();
			esperar();
			vuelve &= dob() == viene;
		}
		for(size_t i = 0; i < 5; ++i)
			sigue &= env[i]->get() == perillas[i];
		probar("cada puntito dobla su tramo, va con el mouse y no mueve perillas", sigue);
		probar("doble clic en un puntito deja el tramo recto", recta);
		probar("doblar se deshace de a un paso", vuelve);
		arrastrar(l, l.medio(0), l.medio(0) + Punto(0, 900));
		const bool tope = dob().a == -mod::DoblezMaximo;
		p.deshacer();
		const float s = env[3]->get();
		pone(*env[3], 100);
		const bool sinDecay = esperarA([&] { return l.medio(1).x < 0 && l.medio(2).x > 0; });	// el dibujo se renueva 30 veces por segundo
		pone(*env[3], 0);
		const bool sinRelease = esperarA([&] { return l.medio(2).x < 0 && l.medio(1).x > 0; });
		pone(*env[3], s);
		esperar();
		probar("hay un tope, y un tramo plano no tiene puntito", tope && sinDecay && sinRelease);
	}
	clic(*q.fuentes[6], centro(*q.fuentes[6]));
	probar("los azares no tienen forma: vuelve a la pestana", !v.enForma() && v.campo.isVisible());
	v.pestana(Ventana::Edit);
	clic(*q.fuentes[0], centro(*q.fuentes[0]));
	clic(q.forma);
	const bool enEdit = v.enForma() && !v.editar.isVisible() && sinPisarse(g) && g.getBottom() - panel::Aire <= q.getY();
	clic(g.listo);
	probar("en Edit entra entera arriba de la placa, y Done vuelve", enEdit && !v.enForma() && v.editar.isVisible());

}

static void pincel(const juce::File& fotos)
{
	Procesador p;
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	auto &q = v.placa;
	auto& g = v.grande;
	auto& l = g.lienzo;
	v.setSize(1240, 790);
	esperar();
	clic(*q.fuentes[0], centro(*q.fuentes[0]));
	clic(q.dibujo, centro(q.dibujo));
	const auto forma = [&](int i = 0) { return p.modulacion().formas[size_t(i)]; };
	const auto en = [&](int i, float x, int n = 16) { return mod::curva(forma(), (float(i) + x) / float(n)); };
	const auto casi = [](float a, float b) { return std::abs(a - b) < .006f; };
	const auto lugar = [&](int i, float y, int n = 16) { return l.en((float(i) + .5f) / float(n), y); };
	clic(*g.grillas[0]);
	clic(*g.pinceles[1]);
	probar("elegir un pincel sin grilla pone 16", g.grillas[3]->getToggleState() && g.pinceles[1]->getToggleState() && !g.pinceles[0]->getToggleState() && sinPisarse(g) && sinPisarse(g.lista));
	const auto antes = forma();
	arrastrar(l, lugar(0, .75f), lugar(15, .75f), 2);	// el mouse salta casillas
	const bool plana = forma().n == 2 && en(7, .5f) == .75f;
	p.deshacer();
	probar("una pasada rapida no deja huecos y se deshace de una vez", plana && forma() == antes);
	arrastrar(l, lugar(3, 1), lugar(5, 1));
	clic(l, lugar(0, .5f));
	const bool pasos = casi(en(3, .5f), 1) && casi(en(5, .9f), 1) && casi(en(0, .1f), .5f) && std::abs(en(10, .5f) - mod::curva(antes, 10.5f / 16)) < .01f;
	clic(*g.pinceles[2]);
	clic(l, lugar(8, 1));
	clic(*g.pinceles[3]);
	clic(l, lugar(9, 1));
	clic(*g.pinceles[4]);
	clic(l, lugar(10, .5f));
	probar("escalon, rampas y triangulo, cada uno en su casilla", pasos && casi(en(8, .25f), .25f) && casi(en(9, .25f), .75f) && casi(en(10, .5f), .5f) && casi(en(10, .25f), .25f) && casi(en(3, .5f), 1));
	const auto dibujada = forma();
	dobleClic(l, lugar(10, .5f));
	probar("con el pincel, el doble clic no saca puntos", forma() == dibujada);
	arrastrar(l, lugar(13, 1), {5000, -5000});
	arrastrar(l, lugar(2, 0), {-5000, 5000});
	const auto borde = forma();
	probar("salirse del vidrio llega a la ultima casilla y no mas", casi(en(15, .5f), 1) && casi(en(0, .5f), 0) && borde.p[0].x == 0 && borde.p[size_t(borde.n - 1)].x == 1);
	clic(*g.grillas[4]);
	arrastrar(l, lugar(0, 1, 32), lugar(31, 1, 32), 40);
	const bool todos = forma().n == 65;
	juce::MemoryBlock est = estado(p);
	{
		Procesador o;
		abrir(o, est);
		probar("32 triangulos entran, y el proyecto los guarda", todos && o.modulacion() == p.modulacion());
	}
	clic(*g.grillas[0]);
	probar("Off vuelve a los puntos", g.pinceles[0]->getToggleState());

	// Las que trae GB-1
	{
		const juce::StringArray doce{"Beat Answer", "Beat Clay", "Beat Dotted", "Beat Gallop", "Beat Night", "Beat Ritual", "Beat Shaker", "Riff Ritual", "Riff Runner", "Steps Glass", "Swell Double", "Wind"};
		bool todas = g.fabrica.size() == 12 && g.mias.empty() && g.borrar.empty() && sinPisarse(g.lista);
		std::vector<mod::Forma> vistas;
		for(size_t i = 0; todas && i < 12; ++i)
		{
			clic(*g.fabrica[i]);
			todas &= g.fabrica[i]->getButtonText() == doce[int(i)] && g.fabrica[i]->getToggleState() && q.forma.getButtonText() == doce[int(i)] && std::find(vistas.begin(), vistas.end(), forma()) == vistas.end();
			vistas.push_back(forma());
		}
		g.vista.setViewPosition(0, 4 * 38);
		foto(v, fotos.getChildFile("mod-formas-fabrica.png"), 1.5f);
		probar("GB-1 trae 12 formas, distintas, con su nombre y sin x para borrarlas", todas);
		const auto carpeta = Procesador::carpetaFormas();
		carpeta.createDirectory();
		const auto wind = carpeta.getChildFile("Wind.gbshape");
		juce::MemoryOutputStream s;
		s.write("GB1F", 4);
		modula::escribir(forma(), s);
		wind.replaceWithData(s.getData(), s.getDataSize());
		p.leerFormas();
		const bool repetida = p.formasMias.empty() && wind.existsAsFile();
		wind.deleteFile();
		p.guardarForma(0, "beat clay");
		const bool reservado = p.formasMias.size() == 1 && p.formasMias[0].nombre() == "beat clay_1";
		carpeta.deleteRecursively();
		p.leerFormas();
		probar("la misma en la carpeta no sale dos veces ni se borra, y ninguna tuya toma esos nombres", repetida && reservado);
	}

	// Guardar formas
	clic(*g.grillas[3]);
	clic(*g.pinceles[1]);
	for(int i = 0; i < 16; ++i)
		clic(l, lugar(i, i % 2 ? 0.f : i % 4 ? .5f : 1.f));
	clic(g.guardar);
	const bool abre = g.nombre.isVisible() && !g.guardar.isVisible() && !g.copiar.isVisible() && sinPisarse(g);
	g.nombre.setText("Trance gate");
	clic(g.crear);
	probar("Save shape: aparece en la lista, elegida, y con su nombre abajo", abre && !g.nombre.isVisible() && g.mias.size() == 1 && g.mias[0]->getToggleState() && q.forma.getButtonText() == "Trance gate" && sinPisarse(g.lista));
	const auto guardada = forma();
	for(const auto* n : {"trance GATE", "", "Sine", "a/b:c"})
	{
		clic(g.guardar);
		g.nombre.setText(n);
		g.nombre.onReturnKey();
	}
	clic(g.guardar);
	g.nombre.setText("No");
	g.nombre.onEscapeKey();
	juce::StringArray nombres;
	for(const auto& m : p.formasMias)
		nombres.add(m.nombre());
	std::printf("       %s\n", nombres.joinIntoString(", ").toRawUTF8());
	probar("repetido lleva numero, vacio es My shape, y Escape no guarda", nombres.size() == 5 && nombres.contains("trance GATE_1") && nombres.contains("My shape") && nombres.contains("Sine_1") && nombres.contains("abc") && g.vista.isVerticalScrollBarShown() && sinPisarse(g.lista));
	clic(*q.fuentes[1], centro(*q.fuentes[1]));
	clic(*g.mias[size_t(nombres.indexOf("Trance gate"))]);
	const bool otro = forma(1) == guardada;
	clic(*g.pinceles[1]);
	clic(l, lugar(1, 1));
	probar("sirve en otro LFO, y tocarla despues no cambia la guardada", otro && !(forma(1) == guardada) && forma(0) == guardada && p.formasMias[size_t(nombres.indexOf("Trance gate"))].forma == guardada);
	{
		Procesador::carpetaFormas().getChildFile("rota.gbshape").replaceWithText("GB1F no");
		Procesador::carpetaFormas().getChildFile("ajena.gbshape").replaceWithText("nada");
		Procesador o;
		std::unique_ptr<juce::AudioProcessorEditor> e2(o.createEditor());
		auto& v2 = dynamic_cast<Ventana&>(*e2);
		probar("otra ventana las encuentra, y salta las rotas", v2.grande.mias.size() == 5 && o.formasMias[size_t(nombres.indexOf("Trance gate"))].forma == guardada);
	}
	clic(q.despues);	// la dibujada a mano pasa a la segunda; hacia atras, la ultima
	const bool gira = forma(1) == modula::forma(1);
	clic(q.antes);
	clic(q.antes);
	probar("las flechas pasan tambien por las tuyas", gira && forma(1) == p.formasMias.back().forma);
	const auto borrada = p.formasMias[0].archivo;
	clic(*g.borrar[0]);
	esperar();
	probar("la x la saca de la lista", g.mias.size() == 4 && !borrada.exists());

	// Copiar un LFO
	pone(*p.modulos.lfo[0].rate, 70);
	pone(*p.modulos.lfo[0].sua, 12);
	pone(*p.modulos.lfo[0].cant, 35);
	pone(*p.modulos.lfo[0].sync, 1);
	pone(*p.modulos.lfo[0].div, 2);
	pone(*p.modulos.lfo[0].modo, mod::Trigger);
	clic(*q.fuentes[0], centro(*q.fuentes[0]));
	const bool vacio = !g.pegar.isEnabled();
	clic(g.copiar);
	clic(*q.fuentes[2], centro(*q.fuentes[2]));
	const auto previo = estado(p);
	clic(g.pegar);
	const auto& a = p.modulos.lfo[2];
	const bool pego = forma(2) == forma(0) && a.rate->get() == 70 && a.sua->get() == 12 && a.cant->get() == 35 && a.sync->get() && a.div->getIndex() == 2 && a.modo->getIndex() == mod::Trigger;
	p.deshacer();
	probar("Copy y Paste LFO llevan el dibujo y las perillas; se deshace de una vez", vacio && pego && estado(p) == previo);

	clic(*q.fuentes[4], centro(*q.fuentes[4]));
	probar("en una envolvente no hay pincel ni formas", !g.vista.isVisible() && !g.pinceles[1]->isVisible() && !g.copiar.isVisible() && !g.guardar.isVisible() && sinPisarse(g));
	clic(*q.fuentes[0], centro(*q.fuentes[0]));
	for(const auto& [y0, cual] : {std::pair{8, 3}, {12, 4}})
	{
		clic(*g.pinceles[size_t(cual)]);
		arrastrar(l, lugar(y0, 1), lugar(y0 + 3, .5f));
	}
	foto(v, fotos.getChildFile("mod-pincel.png"), 1.5f);
	v.pestana(Ventana::Edit);
	clic(*q.fuentes[0], centro(*q.fuentes[0]));
	clic(q.dibujo, centro(q.dibujo));
	clic(g.guardar);
	probar("en Edit tambien entra todo", v.enForma() && sinPisarse(g) && sinPisarse(g.lista));
	foto(v, fotos.getChildFile("mod-pincel-edit.png"), 1.5f);
	v.pestana(Ventana::Main);
	probar("cambiar de pestana deja de nombrar", !g.nombre.isVisible());
	Procesador::carpetaFormas().deleteRecursively();	// la de las pruebas
}

static void asignar(const juce::File& syx, const juce::File& fotos)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 8); p.abrirCartucho(1, syx); p.elegir(1, 16);
	p.ponerEfecto(0, fx::Drive);
	p.ponerEfecto(1, fx::Chorus);
	p.ponerEfecto(3, fx::Reverb);
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	auto& q = v.placa;
	v.setSize(1240, 790);
	esperar();
	const auto filas = [&] { return p.modulacion().filas; };
	{	// la grilla de dos por dos
		const auto r = [&](int i) { return q.toque[size_t(i)]->getBounds().toFloat().reduced(panel::Aire); };
		probar("Random, Velocity, Keyboard y Aftertouch, de a dos", r(0).getY() == r(1).getY() && r(2).getY() == r(3).getY() && r(0).getX() == r(2).getX() && r(1).getX() == r(3).getX() && r(0).getRight() < r(1).getX() && r(0).getBottom() < r(2).getY() && q.toque[3]->cual == mod::Aftertouch);
	}
	const auto fuente = [&](int f) -> panel::Fuente& { return f <= mod::Mac4 ? q.macros[size_t(f)]->fuente : f >= mod::Random ? *q.toque[f == mod::Aftertouch ? 3 : size_t(f - mod::Random)] : *q.fuentes[size_t(f - mod::Lfo1)]; };

	llevar(v, fuente(mod::Aftertouch), enPanel(v, v.b.pan));
	{
		const auto s = [&] { juce::MemoryBlock b; p.getStateInformation(b); return b; }();
		Procesador otro;
		otro.setStateInformation(s.getData(), int(s.getSize()));
		probar("Aftertouch se arrastra a una perilla y se guarda", filas().size() == 1 && filas()[0] == Fila{mod::Aftertouch, "b_pan", .25f, false, false} && fuente(mod::Aftertouch).usada() && otro.modulacion() == p.modulacion());
	}
	p.deshacer();
	esperar();
	llevar(v, fuente(mod::Lfo1), enPanel(v, v.a.pan));
	probar("LFO 1 a Pan: 25 % y para un solo lado", filas().size() == 1 && filas()[0] == Fila{mod::Lfo1, "a_pan", .25f, false, false} && fuente(mod::Lfo1).usada() && v.capa.asa(v.a.pan).x > 0);
	llevar(v, fuente(mod::Lfo1), enPanel(v, v.a.pan));
	llevar(v, fuente(mod::Lfo2), {620, 300});
	llevar(v, fuente(mod::Lfo2), enPanel(v, v.out));
	llevar(v, fuente(mod::Lfo2), enPanel(v, q.dibujo));
	probar("repetida, afuera, en Out o en un dibujo: no asigna", filas().size() == 1 && v.capa.arrastrando() < 0);
	llevar(v, fuente(mod::Lfo2), enPanel(v, v.b.vol), false);
	foto(v, fotos.getChildFile("mod-arrastrando.png"), 1.5f);
	v.capa.soltar(false);
	fuente(mod::Lfo2).mouseUp(mouse(fuente(mod::Lfo2), {0, 0}, {0, 0}));
	probar("cancelar a mitad de camino no asigna", filas().size() == 1);
	llevar(v, fuente(mod::Mac1), enPanel(v, *q.perillas[0]));
	llevar(v, fuente(mod::Velocity), enPanel(v, v.b.vol));
	probar("un macro si mueve a un LFO; Velocity va para un lado", filas().size() == 3 && filas()[1].destino == "lfo1_rate" && !filas()[1].bipolar && filas()[2] == Fila{mod::Velocity, "b_vol", .25f, false, false});

	{
		auto& mods = juce::ModifierKeys::currentModifiers;
		mods = juce::ModifierKeys::shiftModifier;
		llevar(v, fuente(mod::Mac2), enPanel(v, v.b.pan));
		mods = {};
		probar("con Shift entra en Bipolar", filas().size() == 4 && filas()[3] == Fila{mod::Mac2, "b_pan", .25f, true, false});
		p.deshacer();
		esperar();
	}

	// Quedarse un momento sobre una pestaña la abre, y sobre un operador lo elige
	auto& env = fuente(mod::Env1);
	llevar(v, env, enPanel(v, v.edit), false);
	esperar(500);
	const bool abrio = v.enEdit() && v.capa.arrastrando() == mod::Env1;
	const auto ir = [&](Punto a) { const auto b = env.getLocalPoint(&v.capa, a); env.mouseDrag(mouse(env, b, {0, 0})); };
	ir(enPanel(v, *v.editar.cartas[2]) + Punto(-40, 20));
	esperar(500);
	const bool operador = v.editar.operador() == 3;
	ir(enPanel(v, v.editar.del(5)));
	env.mouseUp(mouse(env, {0, 0}, {0, 0}));
	esperar();
	probar("arrastrando, Edit se abre, el operador se elige y se asigna ahi", abrio && operador && filas().size() == 4 && filas()[3].destino == "a_op3_l2");
	llevar(v, fuente(mod::Mac2), enPanel(v, v.efectos), false);
	esperar(500);
	auto& mac = fuente(mod::Mac2);
	mac.mouseDrag(mouse(mac, mac.getLocalPoint(&v.capa, enPanel(v, *v.modulos.modulos[3]->perillas[1])), {0, 0}));
	mac.mouseUp(mouse(mac, {0, 0}, {0, 0}));
	esperar();
	probar("y en Effects", v.enCual() == Ventana::Effects && filas().size() == 5 && filas()[4].destino == "fx4_p2");
	probar("puntos ambar en Edit, Effects, Edit A y el operador 3", v.edit.avisa() && v.efectos.avisa() && v.editar.editA.avisa() && !v.editar.editB.avisa() && v.editar.cartas[2]->avisa && !v.editar.cartas[0]->avisa);

	const auto guardada = p.modulacion();
	p.modulacion({});
	esperar();
	probar("sin conexiones, los puntos se van", !v.edit.avisa() && !v.efectos.avisa() && !v.editar.editA.avisa() && !v.editar.cartas[2]->avisa);
	p.modulacion(guardada);
	esperar();

	// El botón ámbar
	v.pestana(Ventana::Main);
	esperar();
	auto& c = v.capa;
	auto asa = c.asa(v.a.pan);
	arrastrar(c, asa, asa + Punto(0, -60));
	const bool sube = std::abs(filas()[0].cantidad - .75f) < .011f;
	arrastrar(c, asa, asa + Punto(0, 400));
	const bool baja = filas()[0].cantidad == -1;
	p.deshacer(); p.deshacer();
	const bool atras = filas()[0].cantidad == .25f;
	const bool atiende = c.hitTest(int(asa.x), int(asa.y)) && !c.hitTest(int(asa.x), int(asa.y) + 40);
	const float antes = p.lado[0].pan->get();
	arrastrar(v.a.pan, {60, 60}, {60, 30});
	const bool perilla = p.lado[0].pan->get() > antes && filas()[0].cantidad == .25f;
	p.deshacer();
	probar("el boton ambar cambia la cantidad, se deshace, y la perilla anda como siempre", sube && baja && atras && atiende && perilla);
	asa = c.asa(v.b.vol);
	dobleClic(c, asa);
	const bool quito = filas().size() == 4 && c.asa(v.b.vol).x < 0;
	p.deshacer();
	esperar();
	probar("doble clic lo quita, y se deshace", quito && filas().size() == 5 && c.asa(v.b.vol).x > 0);

	{	// Con Tempo sync se asigna al visor de la división, y es la misma conexión que la de la perilla
		auto& ch = *v.modulos.modulos[1];
		const auto antes = p.modulacion();
		v.pestana(Ventana::Effects);
		clic(ch.sync);
		esperar();
		llevar(v, fuente(mod::Lfo3), enPanel(v, ch.compas));
		const auto f = filas().back();
		const auto bola = c.asa(ch.compas);
		const bool puso = ch.compas.isVisible() && f == Fila{mod::Lfo3, "fx2_p1", .25f, false, false} && bola.x > 0;
		arrastrar(c, bola, bola + Punto(0, -60));
		const bool cambia = std::abs(filas().back().cantidad - .75f) < .011f;
		foto(v, fotos.getChildFile("mod-sync.png"), 1.5f);
		const int div = p.efecto[1].div->getIndex();
		arrastrar(ch.compas, centro(ch.compas), centro(ch.compas) + Punto(0, -60));
		const bool sigue = p.efecto[1].div->getIndex() != div;
		clic(ch.sync);
		esperar();
		const bool perilla = !ch.compas.isVisible() && c.asa(*ch.perillas[0]).x > 0;
		clic(ch.sync);
		esperar();
		dobleClic(c, c.asa(ch.compas));
		probar("con Tempo sync se modula la division, y pasa a la perilla al sacarlo", puso && cambia && sigue && perilla && filas().size() == antes.filas.size() && c.asa(ch.compas).x < 0);
		clic(ch.sync);
		p.modulacion(antes);
		v.pestana(Ventana::Main);
		esperar();
	}

	// Con sonido, los puntos se mueven
	const auto tocar = [&](int bloques, bool nota) {
		juce::AudioBuffer<float> b(2, 512);
		for(int i = 0; i < bloques; ++i)
		{
			juce::MidiBuffer midi;
			if(nota && !i)
				midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(110)), 0);
			p.processBlock(b, midi);
		}
	};
	tocar(20, true);
	const float uno = p.vivo(0);
	tocar(25, false);
	probar("con sonido, el punto blanco se mueve", uno >= 0 && p.vivo(0) >= 0 && uno != p.vivo(0) && p.donde(mod::Env1) >= 0);

	// Fotos
	auto m = p.modulacion();
	m.nombres = {"Brightness", "Space", "Macro 3", "Macro 4"};
	m.filas.push_back({mod::Mac1, "a_op2_nivel", -.4f, false, false});
	m.filas.push_back({mod::Lfo2, "a_op3_nivel", .5f, true, false});
	m.filas.push_back({mod::Mac1, "fx1_p2", -.35f, false, false});
	m.filas.push_back({mod::Mac2, "fx4_p1", .5f, false, true});
	m.formas[2] = modula::forma(5);
	p.modulacion(m);
	pone(*p.modulos.mac[1], 30);
	esperar(80);
	v.pestana(Ventana::Main);
	esperar(80);
	foto(v, fotos.getChildFile("mod-main.png"), 1.5f);
	foto(v, fotos.getChildFile("mod-main-chica.png"), .62f);
	q.elegir(mod::Env1);
	v.pestana(Ventana::Edit);
	esperar(80);
	foto(v, fotos.getChildFile("mod-edit.png"), 1.5f);
	q.elegir(mod::Rnd1);
	v.pestana(Ventana::Effects);
	esperar(80);
	foto(v, fotos.getChildFile("mod-effects.png"), 1.5f);
	q.elegir(mod::Lfo3);
	v.forma(true);
	esperar(80);
	foto(v, fotos.getChildFile("mod-forma.png"), 1.5f);
	v.pestana(Ventana::Main);
	q.elegir(mod::Env1);
	v.forma(true);
	esperar(80);
	foto(v, fotos.getChildFile("mod-env.png"), 1.5f);
	auto dobladas = p.modulacion();
	dobladas.dobleces[0] = {1.6f, -2.2f, 1.2f};
	p.modulacion(dobladas);
	esperar(80);
	foto(v, fotos.getChildFile("mod-env-curvas.png"), 1.5f);
	v.forma(false);
	v.biblioteca(panel::Biblioteca::A);
	probar("con la biblioteca abierta no queda nada de la modulacion encima", !q.isVisible() && c.asa(v.a.pan).x < 0);

	// Cerrar la ventana en medio de un arrastre y abrirla de nuevo
	v.pestana(Ventana::Main);
	llevar(v, fuente(mod::Lfo1), {600, 300}, false);
	e.reset();
	e.reset(p.createEditor());
	probar("al reabrir la ventana sigue elegida la misma fuente", dynamic_cast<Ventana&>(*e).placa.cual() == mod::Env1);
}

// Cada destino de la lista mueve algo de verdad
// Transpose reemplaza a Octave: se guarda en octavas, así lo de antes abre igual
static void transpose(const juce::File& fotos)
{
	std::printf("\nTranspose\n");
	Procesador p;
	bool igual = true;
	for(int o = -3; o <= 3; ++o)	// como lo guardaba Octave: el entero justo
	{
		auto d = estado(p);
		auto* const c = static_cast<char*>(d.getData());
		const juce::String id("a_octava");
		const auto* const en = std::search(c, c + d.getSize(), id.toRawUTF8(), id.toRawUTF8() + 9);
		const float v = float(o);
		std::memcpy(c + (en - c) + 9, &v, 4);
		abrir(p, d);
		igual &= juce::roundToInt(p.lado[0].transpose->get() * 12) == o * 12 && std::abs(static_cast<juce::RangedAudioParameter&>(*p.lado[0].transpose).getValue() - float(o + 3) / 6) < 1e-6f;	// también la automatización
	}
	probar("cada Octave guardado abre en sus semitonos, y su automatizacion vale lo mismo", igual);
	bool ida = true;
	for(int s = -36; s <= 36; ++s)
	{
		pone(*p.lado[0].transpose, float(s) / 12);
		Procesador q; abrir(q, estado(p));
		ida &= juce::roundToInt(q.lado[0].transpose->get() * 12) == s && estado(q) == estado(p);
	}
	probar("los 73 semitonos se guardan y vuelven", ida);

	const std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setSize(1240, 790);
	esperar();
	const auto siete = v.a.transpose.leer("7"), menos = v.a.transpose.leer("-5");
	if(siete) v.a.transpose.fijar(*siete);
	esperar();
	probar("se escribe: " + v.a.transpose.texto(), v.a.transpose.texto() == "+7 st" && menos && juce::roundToInt(*menos * 12) == -5);
	const auto filas = [&] { return p.modulacion().filas; };
	llevar(v, *v.placa.fuentes[0], enPanel(v, v.a.transpose));
	esperar();
	const bool doce = filas().size() == 1 && filas()[0].destino == "a_octava" && filas()[0].texto() == "+12 st";
	foto(v, fotos.getChildFile("main-transpose.png"), 1.5f);
	probar("un LFO llevado a Transpose empieza en +12 st", doce);
	const auto texto = [](float x, bool bi) { Fila f{mod::Lfo1, "b_octava", 0, bi, false}; f.cantidad = f.redondeada(x); return f.texto(); };
	const auto mm = juce::String(juce::CharPointer_UTF8("\xc2\xb1"));
	probar("la cantidad va en semitonos enteros", texto(.1f, false) == "+7 st" && texto(1, false) == "+72 st" && texto(.34f, true) == mm + "12 st" && Fila{mod::Lfo1, "a_vol", .25f}.texto() == "+25 %");
	v.pestana(Ventana::Matrix); esperar();
	foto(v, fotos.getChildFile("matrix-transpose.png"), 1.5f);

	// El arco del nivel de cada operador no pisa su botón On
	Modulacion m;
	for(int i = 1; i <= 6; ++i)
		m.filas.push_back({mod::Lfo1, "a_op" + juce::String(i) + "_nivel", i % 2 ? .8f : -.6f, i % 3 == 0});
	p.modulacion(m);
	v.pestana(Ventana::Edit); esperar();
	bool libre = true;
	for(const auto& c : v.editar.cartas)
	{
		const auto n = v.todo.getLocalArea(c.get(), c->nivel.getBounds()).toFloat(), on = v.todo.getLocalArea(c.get(), c->prende.getBounds().reduced(panel::Aire)).toFloat();
		const float d = c->nivel.diametro(), centro = n.getY() + d / 2;
		const auto asa = v.capa.asa(c->nivel);
		libre &= asa.x > 0 && centro - .53f * d - 3 > on.getBottom() + 1 && asa.y - 5.2f > on.getBottom() + 1;
	}
	foto(v, fotos.getChildFile("edit-niveles.png"), 2);
	probar("la modulacion del nivel no pisa el boton On", libre);
}

static void todosLosDestinos(const juce::File& syx)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.abrirCartucho(1, syx);
	const int tipos[] = {fx::Chorus, fx::Delay, fx::Reverb, fx::Phaser, fx::Tremolo, fx::Eq, fx::Crush, fx::Drive, fx::Filter, fx::Flanger};
	p.prepareToPlay(48000, 512);
	int cuantos = 0, mal = 0;
	for(int vuelta = 0; vuelta < 3; ++vuelta)
	{
		for(int i = 0; i < fx::Lugares; ++i)
			p.ponerEfecto(i, tipos[(vuelta * fx::Lugares + i) % 10]);
		std::vector<juce::String> ids;
		for(const auto& g : p.destinos())
			for(const auto& u : g.uno)
				if(!vuelta || g.corto.getLastCharacter() == u.id[2])	// después de la primera, sólo los efectos
					if(!vuelta || u.id.startsWith("fx"))
						ids.push_back(u.id);
		for(size_t n = 0; n < ids.size(); n += size_t(mod::Conexiones))
		{
			const auto probarCon = [&](float macro) {
				pone(*p.modulos.mac[0], macro);
				Modulacion m;
				for(size_t k = n; k < std::min(ids.size(), n + size_t(mod::Conexiones)); ++k)
					m.filas.push_back({mod::Mac1, ids[k], 1, true, false});	// bipolar: con el macro en 0 baja medio recorrido y en 100 lo sube
				p.modulacion(m);
				juce::AudioBuffer<float> b(2, 512);
				for(int i = 0; i < 16; ++i)	// el Transpose de la voz se toma al empezar la nota: primero se conecta, después se toca
				{
					juce::MidiBuffer midi;
					if(i == 5)
						midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), 0);
					p.processBlock(b, midi);
				}
				std::vector<float> r;
				for(size_t k = 0; k < m.filas.size(); ++k)
					r.push_back(p.vivo(int(k)));
				return r;
			};
			const auto abajo = probarCon(0), arriba = probarCon(100);
			for(size_t k = 0; k < abajo.size(); ++k, ++cuantos)
				if(!(abajo[k] >= 0 && arriba[k] > abajo[k] + .1f))
				{
					++mal;
					std::printf("       no se mueve: %s (%g a %g)\n", ids[n + k].toRawUTF8(), abajo[k], arriba[k]);
				}
		}
	}
	probar("todos los destinos se mueven: " + juce::String(cuantos), !mal && cuantos > 280);
}

// Los detalles del 22 de diciembre: las pantallas llevan a Edit y un botón apaga los cuatro efectos
static void detalles(const juce::File& syx, const juce::File& fotos)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 8); p.abrirCartucho(1, syx); p.elegir(1, 16);
	p.ponerEfecto(0, fx::Chorus);
	p.ponerEfecto(1, fx::Delay);
	pone(*p.efecto[1].on, 0);
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setSize(1240, 790);
	v.pestana(Ventana::Main);
	clic(v.b.visor);
	const bool b = v.enCual() == Ventana::Edit && v.editar.lado() == 1 && !v.enBiblioteca();
	v.pestana(Ventana::Main);
	clic(v.a.visor);
	const bool a = v.enCual() == Ventana::Edit && v.editar.lado() == 0;
	v.pestana(Ventana::Main);
	clic(v.b.presets);
	const bool presets = v.enBiblioteca();
	v.cerrarBiblioteca();
	probar("la pantalla de A y la de B abren Edit de su lado; Presets sigue abriendo los cartuchos", a && b && presets && v.enCual() == Ventana::Main);

	const auto suena = [&](bool todos, bool uno) {
		Procesador q;
		juce::MemoryBlock m; p.getStateInformation(m); abrir(q, m);
		pone(*q.efectos, todos); pone(*q.efecto[0].on, uno);
		q.prepareToPlay(48000, 512);
		juce::AudioBuffer<float> x(2, 512);
		std::vector<float> s;
		for(int i = 0; i < 40; ++i)
		{
			juce::MidiBuffer midi;
			if(!i) midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), 0);
			q.processBlock(x, midi);
			s.insert(s.end(), x.getReadPointer(0), x.getReadPointer(0) + 512);
		}
		return s;
	};
	const auto seco = suena(true, false);
	probar("apagar todos suena igual que apagarlos uno por uno", suena(false, true) == seco && suena(true, true) != seco);
	v.pestana(Ventana::Effects);
	const auto prendidos = [&] { return p.efecto[0].on->get() && !p.efecto[1].on->get(); };
	const bool antes = v.modulos.todos.getToggleState() && prendidos();
	clic(v.modulos.todos);
	esperar();
	const bool apagados = !p.efectos->get() && !v.modulos.todos.getToggleState() && prendidos();
	foto(v, fotos.getChildFile("effects-apagados.png"), 1.5f);
	juce::MemoryBlock m; p.getStateInformation(m);
	Procesador o; abrir(o, m);
	const bool guarda = !o.efectos->get();
	p.deshacer();
	esperar();
	const bool deshace = p.efectos->get() && v.modulos.todos.getToggleState();
	clic(v.modulos.todos); clic(v.modulos.todos);
	esperar();
	probar("un boton apaga todos los efectos; al volver, cada uno queda como estaba", antes && apagados && guarda && deshace && p.efectos->get() && prendidos());
}

// Arrastrar un efecto a otro lugar: se lleva todo lo suyo
static void moverEfectos(const juce::File& syx, const juce::File& fotos)
{
	using P = juce::Point<float>;
	struct Uno { int tipo; float p0, p1, on, de, sync, div; };
	const Uno U[] = {{fx::Drive, 80, 60, 1, fx::SoloA, 0, 3}, {fx::Delay, 20, 45, 1, fx::Ambos, 1, 5}, {fx::Filter, 40, 70, 0, fx::SoloB, 0, 3}, {fx::Reverb, 55, 35, 1, fx::Ambos, 0, 3}};
	const auto armar = [&](Procesador& p, std::array<int, 4> orden) {	// a mano, en ese orden
		p.abrirCartucho(0, syx); p.elegir(0, 8); p.abrirCartucho(1, syx); p.elegir(1, 16);
		Modulacion m;
		m.filas = {{mod::Lfo1, "a_pan", .3f, true, false}};
		for(int i = 0; i < 4; ++i)
		{
			const auto& u = U[orden[size_t(i)]];
			p.ponerEfecto(i, u.tipo);
			auto& e = p.efecto[i];
			pone(*e.p[0], u.p0); pone(*e.p[1], u.p1); pone(*e.on, u.on); pone(*e.de, u.de); pone(*e.sync, u.sync); pone(*e.div, u.div);
		}
		for(int cual = 0; cual < 4; ++cual)	// siempre en el mismo orden de renglones
			for(int i = 0; i < 4; ++i)
				if(orden[size_t(i)] == cual && cual != 1)
					m.filas.push_back({mod::Lfo1 + cual, "fx" + juce::String(i + 1) + "_p2", .2f + .1f * float(cual), cual == 0, cual == 3});
		p.modulacion(m);
	};
	const auto suena = [](Procesador& p) {
		p.prepareToPlay(48000, 512);
		juce::AudioBuffer<float> x(2, 512);
		std::vector<float> s;
		for(int i = 0; i < 60; ++i)
		{
			juce::MidiBuffer midi;
			if(!i) midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), 0);
			p.processBlock(x, midi);
			s.insert(s.end(), x.getReadPointer(0), x.getReadPointer(0) + 512);
		}
		return s;
	};
	const auto igual = [](Procesador& a, Procesador& b) {
		bool bien = a.modulacion() == b.modulacion();
		for(int i = 0; i < a.getParameters().size(); ++i)
			bien &= a.getParameters()[i]->getValue() == b.getParameters()[i]->getValue();
		return bien;
	};
	bool todos = true;
	for(int de = 0; de < 4; ++de)
		for(int a = 0; a < 4; ++a)
		{
			std::vector<int> o{0, 1, 2, 3};
			o.erase(o.begin() + de);
			o.insert(o.begin() + a, de);
			Procesador p, q;
			armar(p, {0, 1, 2, 3}); armar(q, {o[0], o[1], o[2], o[3]});
			p.moverEfecto(de, a);
			todos &= igual(p, q);
			if(de == 0 && a == 2)
				probar("mover un efecto suena igual que armarlos en ese orden", suena(p) == suena(q));
		}
	probar("de cualquier lugar a cualquier otro, con perillas, lado, On, Sync y modulaciones", todos);

	Procesador p;
	armar(p, {0, 1, 2, 3});
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setSize(1240, 790);
	v.pestana(Ventana::Effects);
	esperar();
	auto& f = v.modulos;
	const auto casa = [&](int i) { return f.modulos[size_t(i)]->getPosition(); };
	const std::array<juce::Point<int>, 4> casas{casa(0), casa(1), casa(2), casa(3)};
	const auto evento = [&](juce::Component& c, P d, P h) { return mouse(c, c.getLocalPoint(&f, h), c.getLocalPoint(&f, d)); };	// en coordenadas de la pestaña
	const auto tomar = [&](juce::Component& c) { const P d = f.getLocalPoint(&c, c.getLocalBounds().getCentre()).toFloat(); f.mouseDown(evento(c, d, d)); return d; };
	const auto tipos = [&] { std::vector<int> r; for(int i = 0; i < 4; ++i) r.push_back(p.efecto[i].tipo->getIndex()); return r; };
	const std::vector<int> antes{fx::Drive, fx::Delay, fx::Filter, fx::Reverb}, despues{fx::Delay, fx::Filter, fx::Drive, fx::Reverb};

	auto& nombre = f.modulos[0]->nombre;
	const P d = tomar(nombre);
	f.mouseDrag(evento(nombre, d, d + P(3, 2)));
	const bool quieto = !f.llevando();
	for(int i = 1; i <= 10; ++i)
		f.mouseDrag(evento(nombre, d, d + P(56.f * float(i), 4)));
	const bool corridos = f.llevando() && casa(1) == casas[0] && casa(2) == casas[1] && casa(0) == casas[2] && casa(3) == casas[3] && tipos() == antes && !v.capa.isVisible();
	foto(v, fotos.getChildFile("effects-arrastrando.png"), 1.5f);
	f.mouseUp(evento(nombre, d, d + P(560, 4)));
	esperar();
	const auto enCasa = [&] { bool b = true; for(int i = 0; i < 4; ++i) b &= casa(i) == casas[size_t(i)] && f.modulos[size_t(i)]->getAlpha() == 1; return b; };
	probar("al arrastrarlo los demas se corren; al soltarlo queda ahi y todos vuelven a su casa", quieto && corridos && !f.llevando() && tipos() == despues && enCasa() && v.capa.isVisible() && sinPisarse(f));
	foto(v, fotos.getChildFile("effects-movido.png"), 1.5f);
	p.deshacer();
	esperar();
	Procesador q;
	armar(q, {0, 1, 2, 3});
	const bool vuelve = igual(p, q);
	p.rehacer();
	esperar();
	probar("se deshace de una vez, con sus modulaciones, y se rehace", vuelve && tipos() == despues);

	auto& asa = f.modulos[3]->asa;	// de los puntos, bien a la izquierda
	const P t = tomar(asa);
	f.mouseDrag(evento(asa, t, t - P(2000, 0)));
	f.mouseUp(evento(asa, t, t - P(2000, 0)));
	const bool primero = tipos() == std::vector<int>{fx::Reverb, fx::Delay, fx::Filter, fx::Drive};
	const auto hay = p.modulacion();
	const P u = tomar(asa);
	f.mouseDrag(evento(asa, u, u + P(60, 0)));
	f.mouseDrag(evento(asa, u, u + P(8, 0)));
	f.mouseUp(evento(asa, u, u + P(8, 0)));
	const bool mismo = p.modulacion() == hay && enCasa();
	p.ponerEfecto(1, fx::Vacio);
	esperar();
	auto& nada = f.modulos[1]->nombre;
	const P w = tomar(nada);
	f.mouseDrag(evento(nada, w, w + P(300, 0)));
	const bool vacio = !f.llevando() && !f.modulos[1]->asa.isVisible();
	f.mouseUp(evento(nada, w, w + P(300, 0)));
	probar("tambien de los puntos; soltado donde estaba no cambia nada; uno vacio no se arrastra", primero && mismo && vacio);
}

// Seis lugares en una fila que se desliza
static void seisEfectos(const juce::File& syx, const juce::File& fotos)
{
	using P = juce::Point<float>;
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 8); p.abrirCartucho(1, syx); p.elegir(1, 16);
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setSize(1240, 790);
	v.pestana(Ventana::Effects);
	const int T[] = {fx::Drive, fx::Chorus, fx::Delay, fx::Reverb, fx::Eq, fx::Filter};
	for(int i = 0; i < 6; ++i)
		p.ponerEfecto(i, T[i]);
	pone(*p.efecto[0].de, fx::SoloB); pone(*p.efecto[1].de, fx::SoloA); pone(*p.efecto[3].on, 0); pone(*p.efecto[5].de, fx::SoloA);
	esperar();
	auto& f = v.modulos;
	const auto ven = [&] { juce::String s; for(int i = 0; i < 6; ++i) if(f.modulos[size_t(i)]->isVisible()) s << i + 1; return s; };
	const auto x = [&](int i) { return f.getLocalPoint(f.modulos[size_t(i)].get(), juce::Point<int>()).x; };
	const auto esta = [&](int desde) { return f.primero() == desde && x(desde) == 46 && x(desde + 3) == 919 && ven() == juce::String("123456").substring(desde, desde + 4); };
	const auto r = f.riel.pastilla();
	const auto punto = [&](int i) { return P(r.getX() + (float(i) + .5f) * r.getWidth() / 6, r.getCentreY()); };
	bool sueltos = f.vista.getIndexOfChildComponent(&f.placas) == 0;	// las placas, al fondo; los módulos, sin tocarse
	for(int i = 0; i < 6; ++i)
		for(int k = 0; k < i; ++k)
			sueltos &= !f.modulos[size_t(i)]->getBounds().intersects(f.modulos[size_t(k)]->getBounds());
	const bool sale = esta(0) && sinPisarse(f) && sueltos;
	foto(v, fotos.getChildFile("seis.png"), 1.5f);
	f.riel.mouseDown(mouse(f.riel, punto(1), punto(1)));
	f.riel.mouseDrag(mouse(f.riel, punto(1) + P(26, 0), punto(1)));
	const bool medio = x(0) < 46 - 100 && x(0) > 46 - 200;
	foto(v, fotos.getChildFile("seis-medio.png"), 1.5f);
	f.riel.mouseUp(mouse(f.riel, punto(1) + P(26, 0), punto(1)));
	probar("se ven cuatro; arrastrar el deslizador corre la fila y al soltar queda en modulos enteros", sale && medio && esta(1) && sinPisarse(f));
	clic(f.riel, punto(5));
	const bool fin = esta(2);
	foto(v, fotos.getChildFile("seis-fin.png"), 1.5f);
	clic(f.riel, punto(3));
	const bool queda = esta(2);
	clic(f.riel, punto(1));
	const bool uno = esta(1);
	f.riel.mouseWheelMove(mouse(f.riel, punto(1), punto(1)), {0, .25f, false, false, false});
	probar("un clic en un punto de afuera va hasta ese efecto, adentro no hace nada, y la rueda va de a uno", fin && queda && uno && esta(0));

	// La fuente se apoya en la punta del deslizador y llega a una perilla que no se veía
	const auto enPanel = [&](juce::Component& c, P q) { return v.capa.getLocalPoint(&c, q); };
	v.capa.empezar(mod::Lfo2, {500, 700});
	v.capa.mover(enPanel(f.riel, punto(5)));
	esperar(380);
	v.capa.tic();
	const bool corrio = esta(2);
	auto& corte = *f.modulos[5]->perillas[0];
	v.capa.mover(enPanel(corte, corte.getLocalBounds().toFloat().getCentre()));
	v.capa.soltar(true);
	const auto m = p.modulacion();
	const bool asigno = m.filas.size() == 1 && m.filas[0].destino == "fx6_p1" && v.capa.asa(corte).x > 0;
	f.correr(0);
	v.capa.tic();
	probar("un LFO apoyado en la punta corre la fila y se asigna; escondida, la perilla no deja su arco afuera", corrio && asigno && v.capa.asa(corte).x < 0);

	// Llevar un efecto hasta el borde
	const auto evento = [&](juce::Component& c, P d, P h) { return mouse(c, c.getLocalPoint(&f, h), c.getLocalPoint(&f, d)); };
	auto& nombre = f.modulos[1]->nombre;
	const P d = f.getLocalPoint(&nombre, nombre.getLocalBounds().getCentre()).toFloat();
	f.mouseDown(evento(nombre, d, d));
	f.mouseDrag(evento(nombre, d, d + P(700, 0)));
	for(int i = 0; i < 3; ++i)
	{
		f.tic();
		esperar(470);
	}
	const bool dos = f.primero() == 2;
	foto(v, fotos.getChildFile("seis-borde.png"), 1.5f);
	f.mouseUp(evento(nombre, d, d + P(700, 0)));
	esperar();
	const int Q[] = {fx::Drive, fx::Delay, fx::Reverb, fx::Eq, fx::Filter, fx::Chorus};
	bool orden = true;
	for(int i = 0; i < 6; ++i)
		orden &= p.efecto[i].tipo->getIndex() == Q[i];
	probar("en el borde la fila se corre sola, y el efecto cae en el lugar seis con las modulaciones al dia", dos && orden && esta(2) && p.modulacion().filas[0].destino == "fx5_p1");
	p.deshacer();
	esperar();
	probar("y se deshace de una vez", p.efecto[1].tipo->getIndex() == fx::Chorus && p.modulacion().filas[0].destino == "fx6_p1");

	// Las listas no achican los renglones: se deslizan, y el elegido queda a la vista
	auto& fi = *f.modulos[5];
	pone(*p.efecto[5].p[2], fx::valorOpcion(9, 13));
	esperar();
	fi.tipoBoton.onClick();
	v.capa.tic();
	const bool sinArco = v.capa.asa(corte).x < 0;
	const auto visto = fi.vistaLista.getViewArea().toFloat();
	const bool alto = fi.lista.lugar(0).getHeight() >= 40 && fi.lista.getHeight() > fi.vistaLista.getHeight() && fi.vistaLista.isVisible() && visto.contains(fi.lista.lugar(9));
	foto(v, fotos.getChildFile("seis-tipos.png"), 1.5f);
	fi.vistaLista.setViewPosition(0, 0);
	fi.vistaLista.mouseWheelMove(mouse(fi.vistaLista, {50, 50}, {50, 50}), {0, -.25f, false, false, false});
	const int bajo = fi.vistaLista.getViewPositionY();
	clic(fi.lista, fi.lista.lugar(8).getCentre());
	esperar();
	probar("la lista de filtros se desliza con la rueda y abre en el elegido; un clic elige", alto && sinArco && bajo > 0 && fx::opcion(p.efecto[5].p[2]->get(), 13) == 8 && !fi.vistaLista.isVisible());
	fi.nombre.onClick();
	v.capa.tic();
	foto(v, fotos.getChildFile("seis-efectos.png"), 1.5f);
	probar("la de efectos tiene los mismos renglones", fi.lista.items().size() == 12 && fi.lista.lugar(0).getHeight() >= 40);
	f.cerrarListas();
	esperar(130);
	f.mouseWheelMove(mouse(f, {600, 400}, {600, 400}), {0, .25f, false, false, false});
	const bool quieta = f.primero() == 2;
	f.mouseWheelMove(mouse(f, {600, 400}, {600, 400}), {.25f, 0, false, false, false});
	probar("sobre los modulos, solo la rueda de costado corre la fila", quieta && f.primero() == 1);
	pone(*p.efecto[1].on, 0); pone(*p.efecto[2].on, 0); pone(*p.efecto[2].de, fx::SoloB);
	esperar();
	foto(v, fotos.getChildFile("seis-apagados.png"), 1.5f);
}

static void laMatriz(const juce::File& syx, const juce::File& fotos)
{
	using R = panel::Renglones;
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 8); p.abrirCartucho(1, syx); p.elegir(1, 16);
	p.ponerEfecto(0, fx::Drive);
	p.ponerEfecto(3, fx::Reverb);
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	auto& m = v.matriz;
	v.setSize(1240, 790);
	clic(v.matrix);
	const auto filas = [&] { return p.modulacion().filas; };
	const auto tocar = [&](int i, R::Parte q) {	// como el mouse de verdad: la ventana se entera después
		const auto c = m.filas.lugar({i, q}).getCentre();
		m.filas.mouseDown(mouse(m.filas, c, c));
		v.mouseDown(mouse(m.filas, c, c));
		m.filas.mouseUp(mouse(m.filas, c, c));
		esperar();
	};
	const auto opcion = [&](const juce::String& t, bool grupo = false) {
		for(const auto& o : m.lista.todas())
			if(o.texto == t && (o.grupo >= 0) == grupo)
				return o;
		return panel::Opciones::Una{{}, {}, {}, -1, -1, false, false};
	};
	const auto elegir = [&](const juce::String& t, bool grupo = false) {
		const auto c = opcion(t, grupo).r.getCentre();
		m.lista.mouseDown(mouse(m.lista, c, c));
		v.mouseDown(mouse(m.lista, c, c));
		m.lista.mouseUp(mouse(m.lista, c, c));
		esperar();
	};
	const auto adentro = [&] {	// la lista entra en el panel y nada se sale de ella
		bool bien = v.todo.getLocalBounds().contains(v.todo.getLocalArea(&m, m.lista.getBounds())) && !m.lista.todas().empty();
		const auto& l = m.lista.todas();
		for(size_t i = 0; i < l.size(); ++i)
		{
			bien &= m.lista.getLocalBounds().toFloat().reduced(12).contains(l[i].r) && panel::letra(panel::Media, 15).getStringWidthFloat(l[i].texto) <= l[i].r.getWidth() - 16;
			for(size_t k = 0; k < i; ++k)
				bien &= !l[i].r.intersects(l[k].r);
		}
		return bien;
	};
	probar("Matrix se abre vacia, con la placa abajo", v.enCual() == Ventana::Matrix && m.isVisible() && v.placa.isVisible() && !v.modulos.isVisible() && !v.teclado.isVisible() && !m.limpiar.isEnabled() && sinPisarse(v.todo) && sinPisarse(m));

	// Un renglón entero a mano
	tocar(0, R::Nueva);
	const bool nueva = filas().size() == 1 && filas()[0] == Fila{} && m.lista.isVisible() && !m.lista.deDestino() && adentro();
	elegir("Keyboard");
	const bool fuente = filas()[0].fuente == mod::Keyboard && !filas()[0].bipolar && m.lista.isVisible() && m.lista.deDestino() && adentro();
	elegir("B Op 3", true);
	const bool grupo = m.lista.isVisible() && adentro() && filas()[0].destino.isEmpty();
	elegir("Level");
	probar("un renglon entero a mano", nueva && fuente && grupo && filas()[0] == Fila{mod::Keyboard, "b_op3_nivel", .25f, false, false} && !m.lista.isVisible());

	const auto q = m.filas.lugar({0, R::Cantidad}).getCentre();
	arrastrar(m.filas, q, q + Punto(0, 66));
	const bool cantidad = std::abs(filas()[0].cantidad + .3f) < .011f;
	p.deshacer();
	const bool deshace = filas()[0].cantidad == .25f;
	arrastrar(m.filas, q, q + Punto(0, 30));
	dobleClic(m.filas, q);
	const bool vuelve = filas()[0].cantidad == .25f;
	tocar(0, R::Bipolar);
	const bool uno = filas()[0].bipolar;
	tocar(0, R::Muda);
	probar("cantidad, doble clic, Bipolar y Mute", cantidad && deshace && vuelve && uno && filas()[0].muda);

	// La lista se cierra
	tocar(0, R::DeDestino);
	const bool enSuGrupo = m.lista.isVisible() && opcion("B Op 3", true).elegida && opcion("Level").elegida;
	tocar(0, R::DeDestino);
	const bool otra = !m.lista.isVisible();
	tocar(0, R::DeFuente);
	v.mouseDown(mouse(v.todo, {5, 5}, {5, 5}));
	const bool afuera = !m.lista.isVisible();
	tocar(0, R::DeFuente);
	tocar(0, R::DeDestino);
	const bool pasa = m.lista.isVisible() && m.lista.deDestino();
	p.deshacer(); p.deshacer(); p.deshacer(); p.deshacer(); p.deshacer(); p.deshacer(); p.deshacer();
	esperar();
	probar("la lista: abre en su grupo; otro clic, uno afuera o deshacer el renglon la cierran", enSuGrupo && otra && afuera && pasa && filas().empty() && !m.lista.isVisible());

	// Lo que no se puede
	auto mo = p.modulacion();
	mo.filas = {{mod::Lfo1, "a_pan", .35f, true, false}, {mod::Lfo2, "a_pan", .2f, true, false}, {mod::Mac1, "lfo1_rate", .3f, false, false}};
	p.modulacion(mo);
	esperar();
	tocar(1, R::DeFuente);
	const bool repetida = !opcion("LFO 1").puede && opcion("LFO 2").elegida && opcion("LFO 3").puede && opcion("Mod wheel").puede;
	elegir("LFO 1");
	const bool nada = filas()[1].fuente == mod::Lfo2 && m.lista.isVisible();
	tocar(2, R::DeFuente);
	const bool acepta = opcion("LFO 3").puede && opcion("ENV 1").puede && opcion("Mod wheel").puede && opcion("Macro 2").puede;
	tocar(0, R::DeDestino);
	const bool grupos = opcion("LFO 2", true).puede && opcion("RND 1", true).puede && opcion("Macros", true).puede && opcion("Drive 1", true).puede && opcion("Pan").elegida;
	probar("lo repetido sale apagado; LFO, RND y macros reciben de cualquiera", repetida && nada && acepta && grupos);

	// Soltar una fuente encima
	m.cerrar();
	llevar(v, v.placa.macros[1]->fuente, enPanel(v, m.vista), false);
	foto(v, fotos.getChildFile("matrix-arrastrando.png"), 1.5f);
	v.capa.soltar(true);
	esperar();
	const bool solto = filas().size() == 4 && filas()[3] == Fila{mod::Mac2, "", .25f, false, false} && m.lista.isVisible() && m.lista.deDestino();
	elegir("Reverb 4", true);
	elegir("Mix");
	probar("soltar una fuente en Matrix crea su renglon y abre los destinos", solto && filas()[3].destino == "fx4_p2");
	llevar(v, v.placa.macros[0]->fuente, enPanel(v, *v.placa.perillas[2]));
	probar("y las perillas de la placa siguen aceptando", filas().size() == 5 && filas()[4].destino == "lfo1_dem");

	// Mute all
	{
		const auto estaban = filas();
		const auto mudas = [&] { int n = 0; for(const auto& f : filas()) n += f.muda; return n; };
		const int habia = mudas(), n = int(filas().size());
		const bool dice = m.mudas.getButtonText() == "Mute all";
		clic(m.mudas);
		esperar();
		const bool todas = mudas() == n && m.mudas.getButtonText() == "Unmute all";
		foto(v, fotos.getChildFile("matrix-mute-all.png"), 1.5f);
		clic(m.mudas);
		esperar();
		const bool ninguna = mudas() == 0 && m.mudas.getButtonText() == "Mute all";
		p.deshacer();
		p.deshacer();
		esperar();
		probar("Mute all calla todas, Unmute all las prende, y se deshace", dice && habia < n && todas && ninguna && filas() == estaban && m.mudas.isEnabled());
	}

	// Clear all
	const auto antes = filas();
	clic(m.limpiar);
	esperar();
	const bool vacia = filas().empty() && !m.limpiar.isEnabled() && !m.mudas.isEnabled();
	p.deshacer();
	esperar();
	probar("Clear all, y se deshace", vacia && filas() == antes && m.limpiar.isEnabled());

	// 64 renglones
	mo.filas.clear();
	const auto G = p.destinos();
	for(const auto& gr : G)
		for(const auto& u : gr.uno)
			if(mo.filas.size() < size_t(mod::Conexiones))
				mo.filas.push_back({mod::Mac1 + int(mo.filas.size() % 4), u.id, .1f, false, mo.filas.size() % 5 == 0});
	mo.filas.pop_back();
	p.modulacion(mo);
	esperar();
	tocar(63, R::Nueva);
	const bool baja = filas().size() == 64 && m.vista.getViewArea().contains(m.filas.lugar({63, R::DeFuente}).toNearestInt()) && m.lista.isVisible();
	elegir("Velocity");
	m.cerrar();
	m.crear(-1);
	const bool tope = filas().size() == 64 && m.filas.en(m.filas.lugar({64, R::Nueva}).getCentre()).parte == R::Nada;
	const int y = m.vista.getViewPositionY();
	m.vista.mouseWheelMove(mouse(m.vista, {50, 50}, {50, 50}), {0, .5f, false, false, false});
	const bool rueda = m.vista.getViewPositionY() < y;
	juce::MemoryBlock b;
	p.getStateInformation(b);
	Procesador o;
	o.setStateInformation(b.getData(), int(b.getSize()));
	probar("64 renglones: el nuevo queda a la vista, no entran mas, la rueda los recorre y se guardan todos", baja && tope && rueda && o.modulacion() == p.modulacion());

	// La biblioteca y las otras pestañas
	m.abrir(2, true);
	v.biblioteca(panel::Biblioteca::A);
	const bool tapa = !m.isVisible();
	v.cerrarBiblioteca();
	const bool vuelveA = v.enCual() == Ventana::Matrix && m.isVisible() && !m.lista.isVisible();
	v.forma(true);
	const bool forma = v.enForma() && !m.isVisible();
	v.forma(false);
	probar("despues de la biblioteca y de la forma en grande vuelve a Matrix", tapa && vuelveA && forma && m.isVisible());

	// Fotos
	mo.nombres = {"Brightness", "Space", "Macro 3", "Macro 4"};
	mo.filas = {{mod::Lfo1, "a_pan", .35f, true, false}, {mod::Env1, "b_vol", -.4f, false, false}, {mod::Mac1, "a_op2_nivel", .3f, false, true}, {mod::Mac1, "fx1_p4", -.35f, false, false},
		{mod::Mac2, "fx4_p2", .5f, false, false}, {mod::Mac2, "fx4_p1", .4f, false, true}, {mod::Random, "a_op4_gruesa", .2f, true, false}, {mod::Wheel, "", .25f, false, false}};
	p.modulacion(mo);
	esperar();
	m.vista.setViewPosition(0, 0);
	foto(v, fotos.getChildFile("matrix.png"), 1.5f);
	foto(v, fotos.getChildFile("matrix-chica.png"), .62f);
	m.abrir(1, false);
	foto(v, fotos.getChildFile("matrix-fuentes.png"), 1.5f);
	m.abrir(2, true);
	foto(v, fotos.getChildFile("matrix-destinos.png"), 1.5f);
}

// El panel queda ya dibujado y se retoca por pedacitos: tiene que verse igual que pintado entero
static void panelGuardado(const juce::File& syx)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 8);
	p.ponerEfecto(0, fx::Drive); p.ponerEfecto(1, fx::Phaser);
	p.prepareToPlay(48000, 512);
	Modulacion m;
	const char* D[] = {"a_pan", "b_vol", "a_op1_nivel", "a_op2_l2", "fx1_p1", "fx2_p3", "lfo2_rate"};
	for(int i = 0; i < 7; ++i)
		m.filas.push_back({mod::Lfo1, D[i], .3f, i % 2 == 0, false});
	p.modulacion(m);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setOpaque(true);
	e->addToDesktop(juce::ComponentPeer::windowIsTemporary, nullptr);	// a la vista para JUCE, pero fuera de la pantalla
	e->setTopLeftPosition(-4000, -4000);
	e->setVisible(true);
	int peor = 0, cambiaron = 0;
	for(const int ancho : {1240, 1063, 1517})	// también con la ventana achicada y agrandada
	{
		v.setSize(ancho, juce::roundToInt(ancho * 790 / 1240.));
		const auto pintar = [&] {
			juce::Image i(juce::Image::RGB, v.getWidth(), v.getHeight(), true);
			juce::Graphics g(i);
			v.paintEntireComponent(g, true);
			return i;
		};
		const auto distintos = [&](const juce::Image& a, const juce::Image& b) {
			int n = 0;
			juce::Rectangle<int> donde;
			for(int y = 0; y < a.getHeight(); ++y)
				for(int x = 0; x < a.getWidth(); ++x)
				{
					const auto s = a.getPixelAt(x, y), t = b.getPixelAt(x, y);
					if(std::abs(s.getRed() - t.getRed()) > 8 || std::abs(s.getGreen() - t.getGreen()) > 8 || std::abs(s.getBlue() - t.getBlue()) > 8)	// el borde de un retoque puede variar un poquito; no se ve
					{
						++n;
						donde = donde.isEmpty() ? juce::Rectangle<int>(x, y, 1, 1) : donde.getUnion({x, y, 1, 1});
					}
				}
			return std::pair(n, donde);
		};
		for(const auto t : {Ventana::Main, Ventana::Edit, Ventana::Effects})
		{
			v.pestana(t);
			esperar();
			const auto antes = pintar();
			int movio = 0;
			for(int k = 0; k < 6; ++k)	// de a poco, como en uso
			{
				const float x = float((k * 37 + int(t) * 23 + ancho) % 100) / 100;
				for(juce::RangedAudioParameter* q : std::initializer_list<juce::RangedAudioParameter*>{p.lado[0].pan, p.lado[1].vol, p.efecto[0].p[0], p.efecto[1].p[2]})
					q->setValueNotifyingHost(x);
				for(auto* q : p.getParameters())
					if(auto* r = dynamic_cast<juce::RangedAudioParameter*>(q); r && (r->paramID == "a_op1_nivel" || r->paramID == "a_op1_l2"))
						r->setValueNotifyingHost(x);
				auto l = p.modulacion();
				l.filas[size_t(k)].cantidad = x - .5f;
				p.modulacion(l);
				esperar();
				movio = std::max(movio, distintos(antes, pintar()).first);
			}
			const auto retocado = pintar();
			v.todo.repaint();
			const auto [mal, donde] = distintos(retocado, pintar());
			peor = std::max(peor, mal);
			cambiaron += movio > 50;
			if(movio <= 50) std::printf("       ancho %d, pestana %d: cambio poco, %d\n", ancho, int(t), movio);
			if(mal) std::printf("       ancho %d, pestana %d: %d puntos distintos en %s\n", ancho, int(t), mal, donde.toString().toRawUTF8());
		}
	}
	probar("el panel guardado se ve igual que pintado entero, con la ventana de tres tamanos", peor == 0 && cambiaron == 9);
	v.pestana(Ventana::Main);
	const bool habia = v.placa.cursor.isVisible();
	v.biblioteca(panel::Biblioteca::A);
	v.placa.refrescar();
	probar("el punto del LFO se esconde con su placa", habia && !v.placa.cursor.isVisible());
}

// Las bolitas de Main siguen al paneo modulado
static void paneoVivo(const juce::File& syx, const juce::File& fotos)
{
	std::printf("\nEl paneo modulado, en Main\n");
	Procesador p;
	p.abrirCartucho(0, syx); p.abrirCartucho(1, syx);
	p.prepareToPlay(48000, 480);
	Ventana v(p);
	v.addToDesktop(0);
	v.setVisible(true);
	const auto audio = [&](int n) {
		juce::AudioBuffer<float> b(2, 480);
		juce::MidiBuffer m;
		for(int i = 0; i < n; ++i)
			p.processBlock(b, m);
	};
	auto& c = v.campo;
	audio(20);
	esperar();
	const auto quieta = c.bola(1);
	probar("sin modulacion, la bolita esta en la perilla", c.bola(0) == c.perilla(0) && quieta == c.perilla(1));
	Modulacion m;
	m.filas.push_back({mod::Mac1, "a_pan", .5f, false, false});
	p.modulacion(m);
	auto& mac = *p.modulos.mac[0];
	mac.setValueNotifyingHost(.5f);
	audio(100);
	const float ancho = c.perilla(0).x * 2;
	const float medio = c.perilla(0).x + (float(c.getWidth()) / 2 - 29) * .5f;	// la mitad de la mitad del recorrido entero
	probar("con un macro a la mitad va a donde suena, y la de B no se mueve", esperarA([&] { return std::abs(c.bola(0).x - medio) < 1.5f; }) && c.bola(1) == quieta && c.perilla(0).x * 2 == ancho);
	foto(v, fotos.getChildFile("main-paneo-vivo.png"), 1.5f);
	arrastrar(c, c.bola(0), c.bola(0) - Punto(30, 0));
	const float pan = p.lado[0].pan->get();
	probar("agarrar la bolita mueve la perilla", pan < -20 && pan > -60);
	arrastrar(c, c.perilla(0), c.perilla(0) + Punto(30, 0));
	probar("y el aro tambien", std::abs(p.lado[0].pan->get()) <= 1);
	m.filas[0].muda = true;
	p.modulacion(m);
	audio(100);
	probar("muda, vuelve a la perilla", esperarA([&] { return c.bola(0) == c.perilla(0); }));
}

void modulacion(const juce::File& syx, const juce::File& fotos)
{
	panelGuardado(syx);
	guardadoMod();
	deshacerMod();
	suenaMod(syx);
	deLaPlaca(syx, fotos);
	pincel(fotos);
	asignar(syx, fotos);
	transpose(fotos);
	todosLosDestinos(syx);
	laMatriz(syx, fotos);
	paneoVivo(syx, fotos);
	detalles(syx, fotos);
	moverEfectos(syx, fotos);
	seisEfectos(syx, fotos);
}

// Cuánto procesador lleva la ventana a la vista, con una nota sonando. Sola, sin nada más corriendo.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
void medirVentana(const juce::File& syx)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 8); p.abrirCartucho(1, syx); p.elegir(1, 16);
	p.ponerEfecto(0, fx::Drive); p.ponerEfecto(1, fx::Chorus); p.ponerEfecto(2, fx::Eq); p.ponerEfecto(3, fx::Reverb); p.ponerEfecto(4, fx::Filter); p.ponerEfecto(5, fx::Delay);
	p.prepareToPlay(48000, 480);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setSize(1240, 790);
	v.setOpaque(true);	// como adentro del VST3; si no, Windows repinta todo por cada punto
	// Lo que gasta la ventana en cada décima de segundo, sin contar el audio. La del medio: así otro programa no la cambia
	bool nota = true;
	const auto medir = [&] {
		const auto gasto = [] { ULONG64 c = 0; QueryThreadCycleTime(GetCurrentThread(), &c); return double(c); };
		juce::AudioBuffer<float> b(2, 480);
		const double t0 = juce::Time::getMillisecondCounterHiRes(), r0 = double(__rdtsc());
		std::vector<double> x;
		double suma = 0;
		for(int i = 0; i < 300; ++i)	// tres segundos
		{
			juce::MidiBuffer m;
			if(std::exchange(nota, false))
				for(const int n : {48, 60, 64, 67})
					m.addEvent(juce::MidiMessage::noteOn(1, n, juce::uint8(100)), 0);
			p.processBlock(b, m);
			const double g0 = gasto();
			while(juce::Time::getMillisecondCounterHiRes() < t0 + i * 10)
				juce::MessageManager::getInstance()->runDispatchLoopUntil(1);
			suma += gasto() - g0;
			if(i % 10 == 9)
				x.push_back(std::exchange(suma, 0));
		}
		const double porSegundo = (double(__rdtsc()) - r0) / (juce::Time::getMillisecondCounterHiRes() - t0) * 1000;
		std::sort(x.begin(), x.end());
		return 100 * x[x.size() / 2] / (porSegundo / 10);
	};
	Modulacion m;
	const char* D[] = {"a_pan", "a_vol", "b_pan", "b_vol", "a_op1_nivel", "a_op1_fina", "a_op1_l2", "a_op1_r3", "a_op2_nivel", "a_op3_nivel", "fx1_p1", "fx1_p4", "fx2_p1", "fx3_p1", "fx4_p1", "fx4_p2"};
	for(int i = 0; i < 16; ++i)
		m.filas.push_back({mod::Lfo1 + i % 4, D[i], .3f, true, false});
	for(int con = 0; con < 2; ++con)
	{
		p.modulacion(con ? m : Modulacion());
		e->setVisible(false);
		e->removeFromDesktop();
		const double solo = medir();
		std::printf("%s  sin ventana %.1f %%", con ? "16 modulaciones" : "sin modulaciones", solo);
		e->addToDesktop(juce::ComponentPeer::windowHasTitleBar);
		e->setVisible(true);
		for(const auto t : {Ventana::Main, Ventana::Edit, Ventana::Effects})
		{
			v.pestana(t);
			std::printf("   %s +%.1f %%", t == Ventana::Main ? "Main" : t == Ventana::Edit ? "Edit" : "Effects", medir() - solo);
		}
		if(con)
		{
			auto q = m;
			q.filas.push_back({mod::Lfo2, "lfo1_cant", -1, false, false});
			p.modulacion(q);
			v.placa.elegir(mod::Lfo1);
			std::printf("   con Amount modulado +%.1f %%", medir() - solo);
			v.placa.elegir(mod::Rnd1);
			std::printf("   con RND +%.1f %%", medir() - solo);
		}
		std::puts("");
		std::fflush(stdout);
	}
}
