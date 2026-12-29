// La pestaña Edit, My voices y la edición desde el DAW
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

#include <set>

using panel::Biblioteca;
using P = juce::Point<float>;

bool sinPisarse(juce::Component&);	// prueba_ventana.cpp

static juce::MemoryBlock estado(Procesador& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }
static float pico(Procesador& p, const int bloques = 8)
{
	juce::AudioBuffer<float> b(2, 512);
	juce::MidiBuffer nada;
	float m = 0;
	for(int i = 0; i < bloques; ++i)
	{
		p.processBlock(b, nada);
		m = std::max(m, b.getMagnitude(0, 512));
	}
	return m;
}
static std::vector<int> distintos(const Voz& a, const Voz& b)
{
	std::vector<int> r;
	for(int i = 0; i < 156; ++i)
		if(a.p[size_t(i)] != b.p[size_t(i)])
			r.push_back(i);
	return r;
}
static void elegirMia(Ventana& v, const juce::String& nombre)
{
	const auto& it = v.elegir.presets.items();
	for(int i = 0; i < int(it.size()); ++i)
		if(it[size_t(i)].texto == nombre)
			return clic(v.elegir.presets, v.elegir.presets.lugar(i).getCentre());
}

void edicion(const juce::File& syx, const juce::File& fotos)
{
	Procesador p;
	p.prepareToPlay(48000, 512);
	p.abrirCartucho(0, syx); p.elegir(0, 30); p.abrirCartucho(1, syx); p.elegir(1, 7);
	std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*ed);
	auto& e = v.editar;
	v.setSize(1240, 790);
	esperar();

	// ---- Los parámetros
	{
		std::set<juce::String> ids;
		std::set<int> numeros;
		const auto& ps = p.getParameters();
		for(auto* q : ps)
		{
			ids.insert(static_cast<juce::RangedAudioParameter*>(q)->paramID);
			numeros.insert(static_cast<juce::RangedAudioParameter*>(q)->paramID.hashCode() & 0x7fffffff);	// como los numera el VST3
		}
		const auto id = [&](int i) { return static_cast<juce::RangedAudioParameter*>(ps[i])->paramID; };
		probar("12 de la mezcla, 151 por lado, 66 de efectos, la salida, 64 de modulacion, el de todos los efectos, 5 de Mono, Glide y Bend y 126 del Compressor, sin repetir", ps.size() == 12 + 302 + 66 + 1 + 64 + 1 + 5 + 126 && ps[354] == p.out && int(ids.size()) == ps.size() && int(numeros.size()) == ps.size());
		probar("los de la fase 3 siguen primeros", id(0) == "a_on" && id(4) == "a_octava" && id(5) == "b_on" && id(10) == "modo" && id(11) == "corte" && id(12) == "a_op6_r1");
		bool vuelven = true;
		for(auto* q : ps)
			if(dynamic_cast<ControlVoz*>(q))
				for(int i = 0; i < q->getNumSteps(); ++i)
				{
					const float x = float(i) / float(q->getNumSteps() - 1);
					vuelven &= std::abs(q->getValueForText(q->getText(x, 64)) - x) < 1e-4f;
				}
		probar("cada valor se escribe y se lee como texto", vuelven);
	}

	// ---- Abrir
	const auto sobreB = mouse(v.b.pan, {60, 60}, {60, 60});
	v.mouseDown(sobreB);
	clic(v.edit);
	probar("Edit se abre en el ultimo lado tocado", v.enEdit() && e.isVisible() && e.lado() == 1 && !v.a.pan.isVisible() && !v.teclado.isVisible());
	foto(v, fotos.getChildFile("edit-b.png"));
	foto(v, fotos.getChildFile("edit-b-grande.png"), 1.5f);
	probar("ningun control de Edit se pisa ni se sale", sinPisarse(e));
	clic(e.editA);
	probar("Edit A y Edit B cambian de lado", e.lado() == 0 && e.editA.getToggleState() && !e.editB.getToggleState());
	{	// la letra grande, y la pantalla apagada si ese lado no va a sonar
		const auto pone = [](juce::RangedAudioParameter& q, float x) { q.setValueNotifyingHost(q.convertTo0to1(x)); esperar(100); };
		const float vol = p.lado[0].vol->get();
		const bool deA = e.visor.inicial == "A" && e.visor.prendido();
		pone(*p.lado[0].on, 0);
		const bool apagado = !e.visor.prendido();
		foto(v, fotos.getChildFile("edit-apagado.png"), 1.5f);
		clic(e.editB);
		const bool deB = e.visor.inicial == "B" && e.visor.prendido();
		clic(e.editA);
		const bool sigue = !e.visor.prendido();
		pone(*p.lado[0].on, 1);
		const bool vuelve = e.visor.prendido();
		pone(*p.lado[0].vol, 0);
		const bool enCero = !e.visor.prendido();
		auto m = p.modulacion();
		m.filas.push_back({mod::Mac1, "a_vol", .5f, false, false});
		p.modulacion(m);
		esperar(100);
		clic(e.editB); clic(e.editA);
		const bool modulado = e.visor.prendido();
		p.modulacion({});
		pone(*p.lado[0].vol, vol);
		probar("la pantalla de Edit dice de que lado es, y se apaga si ese lado esta apagado o sin volumen", deA && apagado && deB && sigue && vuelve && enCero && modulado && e.visor.prendido());

		// Un clic en la letra prende y apaga el lado que se ve, y sólo ése
		const auto on = [&] { return juce::String(int(p.lado[0].on->get())) + juce::String(int(p.lado[1].on->get())); };
		const auto vidrio = e.visor.vidrio();
		const auto letra = vidrio.withWidth(panel::Visor::AnchoInicial).getCentre();
		clic(e.visor, letra); esperar(100);
		bool bien = on() == "01" && !e.visor.inicialPrendida() && !v.enBiblioteca();
		foto(v, fotos.getChildFile("edit-letra-apagada.png"), 1.5f);
		clic(e.editB); clic(e.visor, letra); esperar(100);
		bien &= on() == "00" && !e.visor.inicialPrendida();
		clic(e.visor, letra); clic(e.editA); clic(e.visor, letra); esperar(100);
		probar("la letra de Edit prende y apaga su lado", bien && on() == "11" && e.visor.inicialPrendida() && !v.enBiblioteca());
		p.deshacer(); esperar(100);
		const bool deshace = on() == "01";
		p.rehacer(); esperar(100);
		probar("y se puede deshacer", deshace && on() == "11");
		pone(*p.lado[0].vol, 0);
		probar("sin volumen la pantalla se apaga y la letra no", !e.visor.prendido() && e.visor.inicialPrendida());
		pone(*p.lado[0].vol, vol);
		arrastrar(e.visor, letra, vidrio.getCentre());
		probar("soltar fuera de la letra no hace nada", on() == "11" && !v.enBiblioteca());
		clic(e.visor, vidrio.getCentre()); esperar(100);
		probar("el resto de la pantalla abre la biblioteca", v.enBiblioteca() && on() == "11");
		v.cerrarBiblioteca();
		esperar(100);
	}

	// ---- Cada mando mueve lo suyo y nada más
	const auto inicial = estado(p);
	const Voz a0 = p.voz(0), b0 = p.voz(1);
	bool suyo = true, vuelve = true;
	for(const int op : {1, 4, 6})
	{
		e.elegirOperador(op);
		for(int byte = 0; byte < 145; byte = byte == 20 ? 126 : byte + 1)
		{
			if(byte == 11 || byte == 12 || byte == 17 || byte == 134 || byte == 136 || byte == 141 || byte == 142)
				continue;	// son botones
			auto& m = e.del(byte);
			const bool alto = m.parametro().getValue() > .5f;
			arrastrar(m, {20, 60}, {20, alto ? 100.f : 20.f}, 2);
			const auto d = distintos(p.voz(0), a0);
			suyo &= d == std::vector{byte < 21 ? (6 - op) * 21 + byte : byte} && p.voz(1) == b0;
			p.deshacer();
			vuelve &= p.voz(0) == a0;
		}
	}
	probar("cada mando mueve su valor, en su operador y su lado, y nada mas", suyo);
	probar("y cada uno se deshace", vuelve && estado(p) == inicial);

	// ---- Elegir operador
	clic(*e.cartas[2], {60, 30});
	probar("un operador se elige en su tarjeta, sin apagarlo", e.operador() == 3 && p.voz(0) == a0);
	{
		const auto donde = [&](int alg, int n) {	// el medio de la caja
			const panel::Grafo g(conexiones(alg));
			const auto r = e.algoritmo.getLocalBounds().toFloat();
			P suma;
			float k = 0;
			for(float y = 0; y < r.getHeight(); ++y)
				for(float x = 0; x < r.getWidth(); ++x)
					if(panel::operadorEn({x, y}, r, g, 30) == n)
					{
						suma += P(x, y);
						++k;
					}
			return k > 100 ? suma / k : P(-1, -1);
		};
		bool bien = true;
		for(int n = 1; n <= 6; ++n)
		{
			const auto q = donde(a0.p[134], n);
			clic(e.algoritmo, q);
			bien &= p.voz(0) == a0 && e.operador() == n;
		}
		clic(e.algoritmo, donde(a0.p[134], 2));
		clic(e.algoritmo, {1, 1});
		probar("un clic en el algoritmo elige ese operador, sin apagarlo", bien && e.operador() == 2 && p.voz(0) == a0);
		bool queda = true;
		for(int n = 1; n <= 6; ++n)
		{
			clic(e.cartas[size_t(n - 1)]->prende);
			queda &= p.voz(0).p[155] == (a0.p[155] ^ (1 << (6 - n))) && !e.cartas[size_t(n - 1)]->prende.getToggleState() && e.operador() == 2;
			if(n == 5)
				foto(e.algoritmo, fotos.getChildFile("algoritmo-apagado.png"), 2);
			clic(v.atras);
			queda &= p.voz(0) == a0;
		}
		probar("On prende o apaga sin moverse de operador, y se deshace", queda);
		bool entran = true;
		for(int alg = 0; alg < 32; ++alg)
			for(int n = 1; n <= 6; ++n)
				entran &= donde(alg, n).x > 0;
		probar("en los 32 algoritmos los seis se pueden tocar", entran);
	}
	while(p.hayDeshacer()) p.deshacer();

	// ---- El dibujo del LFO
	{
		const auto fijar = [&](int byte, int valor) { auto& c = p.control(0, byte); c.setValueNotifyingHost(float(valor) / float(c.getNumSteps() - 1)); e.refrescar(); };
		const auto brilla = [](const juce::Image& im, int x, int y) { return im.getPixelAt(x, y).getBrightness() > .55f; };
		const auto cruces = [&] {	// cuántas veces pasa por el medio
			const auto im = e.onda.createComponentSnapshot(e.onda.getLocalBounds());
			int n = 0;
			for(int x = 1; x < im.getWidth(); ++x)
				n += brilla(im, x, im.getHeight() / 2) && !brilla(im, x - 1, im.getHeight() / 2);
			return n;
		};
		const auto altura = [&] {
			const auto im = e.onda.createComponentSnapshot(e.onda.getLocalBounds());
			int de = im.getHeight(), a = 0;
			for(int y = 0; y < im.getHeight(); ++y)
				for(int x = 0; x < im.getWidth(); ++x)
					if(brilla(im, x, y)) { de = std::min(de, y); a = std::max(a, y); }
			return a - de;
		};
		fijar(142, 0); fijar(137, 0); fijar(138, 0); fijar(139, 99);
		const int lento = cruces();
		fijar(137, 50);
		const int medio = cruces();
		fijar(137, 99);
		const int rapido = cruces(), alta = altura();
		foto(e.onda, fotos.getChildFile("lfo-rapido.png"), 3);
		fijar(138, 99);
		const int tarde = cruces();
		foto(e.onda, fotos.getChildFile("lfo-delay.png"), 3);
		fijar(138, 0); fijar(139, 0); fijar(140, 0);
		const int baja = altura();
		std::printf("       la onda del LFO pasa por el medio %d, %d y %d veces; con Delay, %d; alto %d y %d\n", lento, medio, rapido, tarde, alta, baja);
		probar("el dibujo del LFO cambia con Speed, Delay y la cantidad", lento < medio && medio < rapido && tarde < rapido && baja < alta && baja > 10);
		p.setStateInformation(inicial.getData(), int(inicial.getSize()));
		esperar();
	}

	// ---- Edited, doble clic, deshacer
	e.elegirOperador(1);
	arrastrar(e.del(18), {20, 60}, {20, 20});
	v.pestana(Ventana::Main);
	const auto editada = p.info(0);
	foto(v, fotos.getChildFile("main-editada.png"));
	v.pestana(Ventana::Edit);
	probar("la pantalla sabe que el preset esta editado", editada.editada && editada.elegido == 30 && !p.info(1).editada && v.a.visor.getTitle().contains(editada.nombre));
	dobleClic(e.del(18), {20, 60});
	probar("doble clic vuelve al valor del preset", p.voz(0) == a0 && !p.info(0).editada);

	// ---- Envolventes
	const auto asa = e.env.asa(1);
	arrastrar(e.env, asa, asa + P(-12, asa.y > 80 ? -40.f : 40.f));
	const auto d = distintos(p.voz(0), a0);
	const bool dos = !d.empty() && std::all_of(d.begin(), d.end(), [](int i) { return i == 5 * 21 + 1 || i == 5 * 21 + 5; });
	const bool iguales = e.del(5).texto() == juce::String(p.voz(0).p[5 * 21 + 5]);
	clic(v.atras);
	probar("arrastrar un punto de la envolvente mueve R y L, con los sliders, en un paso", dos && iguales && p.voz(0) == a0);
	const auto asaT = e.tono.asa(0);
	arrastrar(e.tono, asaT, asaT + P(0, asaT.y > 80 ? -50.f : 50.f));
	const auto dt = distintos(p.voz(0), a0);
	clic(v.atras);
	probar("y la de tono tambien", dt == std::vector{130} && p.voz(0) == a0);

	// ---- Botones
	clic(e.algMas);
	const bool sube = p.voz(0).p[134] == (a0.p[134] + 1) % 32;
	clic(e.algMenos); clic(e.algMenos);
	const bool baja = p.voz(0).p[134] == (a0.p[134] + 31) % 32;
	clic(e.fija);
	const bool fija = p.voz(0).p[5 * 21 + 17] == 1 && e.fija.getToggleState();
	clic(e.relacion); clic(e.curvaIzq); clic(e.curvaDer); clic(e.sync); clic(e.forma); clic(e.lfoSync);
	const auto x = p.voz(0);
	probar("algoritmo, modo, curvas, onda y syncs", sube && baja && fija && x.p[5 * 21 + 17] == 0 && x.p[5 * 21 + 11] == (a0.p[5 * 21 + 11] + 1) % 4 && x.p[5 * 21 + 12] == (a0.p[5 * 21 + 12] + 1) % 4
		&& x.p[136] != a0.p[136] && x.p[141] != a0.p[141] && x.p[142] == (a0.p[142] + 1) % 6);
	while(p.hayDeshacer()) p.deshacer();

	// ---- Suena
	p.setStateInformation(inicial.getData(), int(inicial.getSize()));
	p.lado[1].on->setValueNotifyingHost(0);
	p.elegir(0, 0);
	p.tecla(60, true);
	const float antes = pico(p, 20);
	for(int n = 1; n <= 6; ++n)
		clic(e.cartas[size_t(n - 1)]->prende);
	pico(p, 50);	// el filtro de 10 Hz tarda en volver a cero
	const float mudo = pico(p, 4);
	clic(v.atras); clic(v.atras); clic(v.atras); clic(v.atras); clic(v.atras); clic(v.atras);
	pico(p, 2);
	const float otra = pico(p, 10);
	p.tecla(60, false);
	std::printf("       tocando: %.3f, operadores apagados: %.5f, de nuevo prendidos: %.3f\n", antes, mudo, otra);
	probar("apagar los operadores calla la nota que suena, y prenderlos la devuelve", antes > .01f && mudo == 0 && otra > .005f);
	p.lado[1].on->setValueNotifyingHost(1);

	// ---- El DAW
	const Voz c0 = p.voz(0);
	e.elegirOperador(2);
	arrastrar(e.del(19), {20, 60}, {20, 30});
	p.control(0, 135).setValue(c0.p[135] ? 0.f : 1.f);
	esperar(80);
	const bool seVe = e.del(135).texto() == juce::String(int(p.voz(0).p[135])) && p.info(0).editada;
	clic(v.atras);
	probar("lo que mueve el DAW se ve en el panel, y deshacer no lo pisa", seVe && distintos(p.voz(0), c0) == std::vector{135});

	// Un cartucho que se pasa de 99
	{
		Banco banco;
		banco[0].p[5 * 21 + 16] = 120;
		p.poner(0, juce::File(), banco, 0);
		auto& q = p.control(0, 5 * 21 + 16);
		q.setValue(q.getValue());
		const bool repite = p.voz(0).p[5 * 21 + 16] == 120 && q.getValue() == 1;
		p.empezarCambio(); q.setValueNotifyingHost(.5f); p.terminarCambio();
		const bool baja50 = p.voz(0).p[5 * 21 + 16] == 50;
		p.deshacer();
		probar("un valor fuera de rango no cambia porque el DAW lo repita, y deshacer lo devuelve", repite && baja50 && p.voz(0).p[5 * 21 + 16] == 120);
	}

	// ---- Copiar
	p.setStateInformation(inicial.getData(), int(inicial.getSize()));
	esperar();
	arrastrar(e.del(16), {20, 60}, {20, 100});
	const auto mezclaB = p.lado[1].pan->get();
	clic(e.copiar);
	probar("Copy to B copia la voz editada y no la mezcla", p.voz(1) == p.voz(0) && p.info(1).editada && p.info(1).elegido == 30 && p.lado[1].pan->get() == mezclaB);
	clic(v.atras);
	probar("y se deshace", p.voz(1) == b0 && p.info(1).elegido == 7);

	// ---- Copiar un operador
	{
		const auto menu = [&](int op, int id) {
			auto& c = *e.cartas[size_t(op - 1)];
			const juce::Point<float> q(40, 40);
			const auto t = juce::Time::getCurrentTime();
			c.mouseDown({juce::Desktop::getInstance().getMainMouseSource(), q, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, &c, &c, t, q, t, 1, false});
			const auto& it = v.menu.items();
			for(int i = 0; i < int(it.size()); ++i)
				if(it[size_t(i)].id == id && !it[size_t(i)].apagado)
				{
					if(id == 5)
						foto(v, fotos.getChildFile("edit-operador.png"), 1.5f);
					clic(v.menu, v.menu.lugar(i).getCentre());
					return true;
				}
			v.menu.cerrar();
			return false;
		};
		const auto parte = [](const Voz& x, int op, int n) { const auto a = x.p.begin() + (6 - op) * 21; return std::vector<uint8_t>(a, a + n); };
		const bool nada = !menu(2, 4) && !menu(2, 5);
		p.control(0, (6 - 3) * 21 + 16).setValueNotifyingHost(77 / 99.f);
		p.control(0, (6 - 3) * 21 + 1).setValueNotifyingHost(33 / 99.f);
		p.encendido(0, 2).setValueNotifyingHost(0);
		esperar();
		const auto antes = p.voz(0);
		const bool copia = menu(3, 3) && p.voz(0) == antes;
		const bool sobre = menu(2, 5);
		const auto s = p.voz(0);
		bool bien = parte(s, 2, 8) == parte(antes, 3, 8) && s.p[4 * 21 + 16] == antes.p[4 * 21 + 16];
		clic(v.atras);
		bien &= p.voz(0) == antes;
		const bool entero = menu(2, 4);
		const auto t = p.voz(0);
		auto espera = antes;
		std::copy_n(antes.p.begin() + 3 * 21, 21, espera.p.begin() + 4 * 21);
		probar("copiar un operador: sin copiar no pega; solo la envolvente; entero, sin tocar el On", nada && copia && sobre && bien && entero && t == espera);
		clic(v.atras);
		probar("y se deshace de una vez", p.voz(0) == antes);
		clic(e.editB);
		const auto deB = p.voz(1);
		const bool alOtro = menu(6, 4);
		probar("tambien de A a B", alOtro && parte(p.voz(1), 6, 21) == parte(antes, 3, 21) && parte(p.voz(1), 5, 21) == parte(deB, 5, 21));
		clic(v.atras);
		clic(e.editA);
		p.encendido(0, 2).setValueNotifyingHost(1);
	}

	// ---- My voices
	v.biblioteca(Biblioteca::A);
	clic(v.elegir.mias);
	foto(v, fotos.getChildFile("my-voices-vacia.png"));
	probar("la biblioteca se abre desde Edit y arranca sin voces", v.enBiblioteca() && !e.isVisible() && v.elegir.presets.items().empty() && v.elegir.mias.getToggleState());
	clic(v.elegir.volver);
	probar("y vuelve a Edit", v.enEdit() && e.isVisible() && !v.enBiblioteca());
	const auto guardar = [&](const juce::String& n) {	// en My voices; dice si preguntó antes de reemplazar
		e.guardar(); e.nombre.setText(n, true); esperar(); e.guardar(); esperar();
		clic(v.elegir.mias);
		clic(v.elegir.aMias);
		const bool pregunta = v.elegir.reemplazar.isVisible();
		if(pregunta)
			clic(v.elegir.reemplazar);
		return pregunta;
	};
	const Voz deA = p.voz(0);
	e.guardar();
	foto(v, fotos.getChildFile("edit-guardar.png"));
	probar("Save voice propone el nombre del preset", e.nombre.isVisible() && e.nombre.getText() == p.info(0).nombre);
	e.nombre.setText("   ", true);
	esperar();
	e.guardar();
	const bool sinNombre = !v.enBiblioteca();
	e.dejarDeNombrar();
	const bool vacio = Procesador::leerMias().empty();
	e.guardar(); e.nombre.setText("GARY 1", true); esperar(); e.guardar(); esperar();
	const bool enSuCartucho = v.enBiblioteca() && !v.elegir.mias.getToggleState() && !v.elegir.aMias.isVisible();
	clic(v.elegir.mias);
	probar("sin un nombre no sigue; con nombre abre en el cartucho de la voz, y My voices esta a un clic", sinNombre && enSuCartucho && v.elegir.mias.getToggleState() && v.elegir.aMias.isVisible());
	foto(v, fotos.getChildFile("my-voices-guardar.png"));
	probar("y nada se pisa", sinPisarse(v.elegir));
	clic(v.elegir.volver);
	const auto primero = guardar("GARY 1");
	const auto i1 = p.info(0);
	probar("guardar: queda como voz propia, sin editar, y suena igual", vacio && !primero && !v.enBiblioteca() && v.enEdit() && i1.nombre == "GARY 1" && i1.mia == "GARY 1" && !i1.editada
		&& std::all_of(i1.original.p.begin(), i1.original.p.begin() + 145, [&, k = 0](uint8_t z) mutable { return z == deA.p[size_t(k++)]; }));
	arrastrar(e.del(18), {20, 60}, {20, 20});
	const Voz tercera = p.voz(0);
	guardar("GARY/2");
	guardar("GARY 3");
	probar("avisa si va a reemplazar otra", guardar("gary 1") && Procesador::leerMias().size() == 3);
	clic(e.editB);
	v.biblioteca(Biblioteca::B);
	clic(v.elegir.mias);
	elegirMia(v, "GARY/2");
	foto(v, fotos.getChildFile("my-voices.png"));
	probar("una voz guardada en A sirve en B", p.info(1).nombre == "GARY/2" && distintos(p.voz(1), tercera).size() <= 10 && distintos(p.voz(1), tercera).front() >= 145);
	v.elegir.busca.setText("gary", true);
	esperar();
	probar("y la busqueda las encuentra", v.elegir.presets.items().size() == 3);
	v.cerrarBiblioteca();
	v.pestana(Ventana::Main);
	std::set<juce::String> pasadas;
	for(int i = 0; i < 3; ++i)
	{
		clic(v.b.despues);
		pasadas.insert(p.info(1).nombre);
	}
	probar("las flechas de Main pasan por tus voces", pasadas.size() == 3 && p.info(1).nombre == "GARY/2");
	v.biblioteca(Biblioteca::B);
	clic(v.elegir.nombres, v.elegir.nombres.lugar(0).getCentre());
	clic(v.elegir.presets, v.elegir.presets.lugar(2).getCentre());
	probar("y se puede volver a un cartucho", p.info(1).mia.isEmpty() && p.info(1).elegido == 2);
	v.cerrarBiblioteca();
	clic(v.atras);

	// ---- Guardar el proyecto con voces editadas y propias
	e.mostrar(0);
	arrastrar(e.del(135), {20, 60}, {20, 20});
	p.encendido(0, 4).setValueNotifyingHost(0);
	const auto s = estado(p);
	Procesador::carpetaVoces().deleteRecursively();	// otra PC
	Procesador q;
	q.setStateInformation(s.getData(), int(s.getSize()));
	probar("el proyecto guarda la voz editada, la original y de donde salio", estado(q) == s && q.voz(0) == p.voz(0) && q.info(0).editada && q.info(0).original == p.info(0).original && q.info(1).mia == "GARY2" && !q.info(1).editada);

	// ---- Fotos y costo de dibujar
	p.setStateInformation(inicial.getData(), int(inicial.getSize()));
	v.mouseDown(mouse(v.a.pan, {60, 60}, {60, 60}));
	v.pestana(Ventana::Edit);
	e.elegirOperador(1);
	p.encendido(0, 6).setValueNotifyingHost(0);
	p.control(0, 5 * 21 + 10).setValueNotifyingHost(.6f);
	p.control(0, 5 * 21 + 9).setValueNotifyingHost(.4f);
	esperar(80);
	foto(v, fotos.getChildFile("edit.png"));
	foto(v, fotos.getChildFile("edit-doble.png"), 2);
	v.setSize(827, 527);
	foto(v, fotos.getChildFile("edit-chica.png"));
	v.setSize(1240, 790);
	{
		const auto panel = [&] { return v.getLocalArea(&v.marco, v.marco.getLocalBounds().toFloat()); };
		const auto cerca = [](juce::Rectangle<float> a, juce::Rectangle<float> b) { return std::abs(a.getX() - b.getX()) + std::abs(a.getY() - b.getY()) + std::abs(a.getRight() - b.getRight()) + std::abs(a.getBottom() - b.getBottom()) < .1f; };
		v.setSize(1240, 990);
		probar("con otra proporcion, el panel queda entero y centrado", cerca(panel(), {0, 100, 1240, 790}));
		v.setSize(790, 504);
		probar("por un pixel no quedan bandas", cerca(panel(), {0, 0, 790, 504}));
		juce::Rectangle<int> r(0, 0, 1000, 900);
		v.getConstrainer()->checkBounds(r, {0, 0, 1240, 790}, {}, false, false, true, true);
		probar("la esquina cuida la proporcion", std::abs(r.getWidth() * 790 / 1240. - r.getHeight()) <= 1);
		probar("pero al DAW no se la impone", v.getConstrainer()->getFixedAspectRatio() == 0);
		v.setSize(1240, 790);
	}
	juce::Image im(juce::Image::RGB, 1240, 790, false);
	const auto medir = [&](juce::Rectangle<int> r) {
		double suma = 0;
		for(int i = 0; i < 21; ++i)
		{
			juce::Graphics g(im);
			g.reduceClipRegion(r);
			const auto t = juce::Time::getMillisecondCounterHiRes();
			v.paintEntireComponent(g, true);
			if(i) suma += juce::Time::getMillisecondCounterHiRes() - t;	// la primera pinta el fondo
		}
		return suma / 20;
	};
	std::printf("       dibujar Edit entera: %.1f ms; la envolvente: %.1f ms\n", medir(v.getLocalBounds()), medir(e.env.getBounds()));
}
