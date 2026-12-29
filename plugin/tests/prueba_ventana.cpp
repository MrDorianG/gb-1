// Prueba la ventana y el guardado, sin pasar por un DAW.
// Uso: prueba_ventana <cartucho .syx> <carpeta para las fotos>
// Licencia: GPL v3.
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

#include <algorithm>
#include <chrono>

using panel::Biblioteca;
using P = juce::Point<float>;

static juce::MemoryBlock estado(Procesador& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }
static float pico(Procesador& p, const int bloques = 8)
{
	juce::AudioBuffer<float> b(2, 512);
	float m = 0;
	for(int i = 0; i < bloques; ++i)
	{
		juce::MidiBuffer nada;
		p.processBlock(b, nada);
		m = std::max(m, b.getMagnitude(0, 512));
	}
	return m;
}

void foco();	// prueba_foco.cpp
void edicion(const juce::File& syx, const juce::File& fotos);	// prueba_edicion.cpp
void efectos(const juce::File& syx, const juce::File& fotos);	// prueba_efectos_ventana.cpp
void medirVentana(const juce::File& syx);	// prueba_modulacion_ventana.cpp
void modulacion(const juce::File& syx, const juce::File& fotos);	// prueba_modulacion_ventana.cpp
void cartuchos(const juce::File& syx, const juce::File& fotos);	// prueba_cartuchos.cpp
void presets(const juce::File& syx, const juce::File& fotos);	// prueba_presets.cpp
void mandos(const juce::File& syx, const juce::File& fotos);	// prueba_mandos.cpp

bool sinPisarse(juce::Component& c)
{
	const auto cara = [](const juce::Component* k) {	// sin el aire que llevan para la sombra
		const bool conAire = dynamic_cast<const panel::Boton*>(k) || dynamic_cast<const panel::Visor*>(k) || dynamic_cast<const Edicion::Carta*>(k) || dynamic_cast<const panel::Fuente*>(k);
		return conAire ? k->getBounds().reduced(panel::Aire) : k->getBounds();
	};
	// lo que va encima a propósito
	const auto encima = [](const juce::Component* k) { return dynamic_cast<const juce::TooltipWindow*>(k) || dynamic_cast<const panel::Capa*>(k) || dynamic_cast<const panel::Cursor*>(k) || dynamic_cast<const panel::Estela*>(k) || dynamic_cast<const panel::Opciones*>(k); };
	bool bien = true;
	for(int i = 0; i < c.getNumChildComponents(); ++i)
	{
		const auto* a = c.getChildComponent(i);
		if(!a->isVisible() || encima(a))
			continue;
		bien &= c.getLocalBounds().contains(cara(a)) && !cara(a).isEmpty();
		for(int k = 0; k < i; ++k)
			if(const auto* b = c.getChildComponent(k); b->isVisible() && !encima(b) && cara(a).intersects(cara(b)))
			{
				std::printf("       se pisan %s (%s) y %s (%s)\n", a->getTitle().toRawUTF8(), cara(a).toString().toRawUTF8(), b->getTitle().toRawUTF8(), cara(b).toString().toRawUTF8());
				bien = false;
			}
	}
	return bien;
}

static void ventana(const juce::File& syx, const juce::File& fotos)
{
	Procesador p;
	p.prepareToPlay(48000, 512);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	v.setSize(1240, 790);
	const auto vol = [&](int i) { return p.lado[i].vol->get(); };
	const auto pan = [&](int i) { return p.lado[i].pan->get(); };

	foto(v, fotos.getChildFile("main-nueva.png"));
	probar("nuevo: voz inicial, A y B al centro, nada para deshacer", p.info(0).nombre == "INIT VOICE" && pan(0) == 0 && pan(1) == 0 && !v.atras.isEnabled() && !v.adelante.isEnabled());

	// ---- Cartuchos
	v.biblioteca(Biblioteca::A);
	foto(v, fotos.getChildFile("biblioteca-vacia.png"));
	const auto t0 = juce::Time::getMillisecondCounterHiRes();
	v.abrirSyx(0, syx);
	const auto abrir = juce::Time::getMillisecondCounterHiRes() - t0;
	const int enCarpeta = syx.getParentDirectory().getNumberOfChildFiles(juce::File::findFiles, "*.syx");
	const bool leidos = esperarA([&] { return int(v.cartuchos.lista()->size()) == enCarpeta; });
	std::printf("       abrir el cartucho: %.1f ms; los %d de la carpeta, listos a los %.0f ms\n", abrir, enCarpeta, juce::Time::getMillisecondCounterHiRes() - t0);
	esperar();
	probar("abrir en A no toca B y lee toda la carpeta", leidos && p.info(0).cartucho == syx.getFileNameWithoutExtension() && p.info(1).cartucho.isEmpty());
	probar("la biblioteca muestra los 32 presets y marca el elegido", v.elegir.presets.items().size() == 32 && v.elegir.presets.items()[0].elegido && int(v.elegir.nombres.items().size()) == enCarpeta);
	clic(v.elegir.presets, v.elegir.presets.lugar(7).getCentre());
	probar("un clic elige el preset y la lista queda abierta", p.info(0).elegido == 7 && v.enBiblioteca() && v.elegir.presets.items()[7].elegido);
	clic(v.elegir.presets, v.elegir.presets.lugar(8).getCentre());
	probar("y se prueba otro", p.info(0).elegido == 8 && v.enBiblioteca());
	dobleClic(v.elegir.presets, v.elegir.presets.lugar(7).getCentre());
	probar("doble clic elige y vuelve a Main", p.info(0).elegido == 7 && !v.enBiblioteca() && v.enCual() == Ventana::Main);
	p.deshacer();
	probar("en un solo paso para deshacer", p.info(0).elegido == 8);
	p.rehacer();
	const auto bajo = [&] { return v.todo.getComponentAt(v.todo.getWidth() / 2, v.todo.getHeight() / 2); };
	const bool tapado = !bajo();	// el clic no llega a ningún control
	esperar(juce::MouseEvent::getDoubleClickTimeout() + 50);
	probar("otro clic seguido no toca lo que quedo abajo", tapado && bajo());
	for(const auto t : {Ventana::Edit, Ventana::Matrix, Ventana::Effects})
	{
		v.pestana(t);
		v.biblioteca(Biblioteca::A);
		dobleClic(v.elegir.presets, v.elegir.presets.lugar(7).getCentre());
		probar("y desde otra pestana vuelve a esa", !v.enBiblioteca() && v.enCual() == t);
	}
	v.pestana(Ventana::Main);
	v.biblioteca(Biblioteca::A);
	probar("al volver a abrir esta marcado", v.elegir.presets.items()[7].elegido);
	foto(v, fotos.getChildFile("biblioteca.png"));
	clic(v.elegir.nombres, v.elegir.nombres.lugar(1).getCentre());
	clic(v.elegir.presets, v.elegir.presets.lugar(3).getCentre());
	probar("cambiar de cartucho sin la ventana de Windows", p.info(0).cartucho == v.cartuchos.lista()->at(1).nombre() && p.info(0).elegido == 3);
	v.biblioteca(Biblioteca::A);
	v.elegir.busca.setText("brass", true);
	esperar();
	const auto hallados = v.elegir.presets.items();
	foto(v, fotos.getChildFile("biblioteca-busca.png"));
	probar("buscar encuentra en todos los cartuchos", hallados.size() > 1 && hallados.size() < 1056 && std::all_of(hallados.begin(), hallados.end(), [](const auto& x) { return x.texto.containsIgnoreCase("brass"); }));
	clic(v.elegir.presets, v.elegir.presets.lugar(1).getCentre());
	probar("y elegir uno encontrado pone ese", p.info(0).nombre == hallados[1].texto);
	const auto siguen = v.elegir.presets.items().size();
	clic(v.elegir.listo);
	v.biblioteca(Biblioteca::A);
	esperar();
	probar("al volver a abrir, la busqueda esta como quedo", v.elegir.busca.getText() == "brass" && v.elegir.presets.items().size() == siguen);
	{
		Ventana w(p);	// el DAW cerró y abrió la ventana
		w.elegir.busca.setText("bells", false);
	}
	{
		Ventana w(p);
		probar("tambien si se cierra la ventana del plugin", w.elegir.busca.getText() == "bells");
	}
	v.elegir.busca.setText("zzzzz", true);
	clic(v.elegir.presets, {20, 20});
	probar("buscar algo que no esta no rompe nada", v.elegir.presets.items().empty());
	clic(v.elegir.volver);
	probar("Back cierra la biblioteca", !v.enBiblioteca() && v.a.pan.isVisible());

	// ---- A y B desde la biblioteca
	v.biblioteca(Biblioteca::A);
	clic(v.elegir.nombres, v.elegir.nombres.lugar(1).getCentre());
	v.elegir.busca.setText("a", true);
	esperar();
	const auto deA = p.info(0);
	clic(v.elegir.ladoB);
	const bool sigue = v.elegir.que() == Biblioteca::B && v.elegir.busca.getText() == "a" && v.elegir.ladoB.getToggleState() && !v.elegir.ladoA.getToggleState();
	foto(v, fotos.getChildFile("biblioteca-b.png"));
	clic(v.elegir.presets, v.elegir.presets.lugar(4).getCentre());
	probar("los botones A y B cambian de lado sin salir ni perder la busqueda", sigue && p.info(1).nombre == v.elegir.presets.items()[4].texto && p.info(0).nombre == deA.nombre && p.info(0).elegido == deA.elegido);
	v.cerrarBiblioteca();

	// ---- Flechas
	const auto lista = v.cartuchos.lista();
	const auto& ultimo = lista->back();
	p.poner(1, ultimo.archivo, ultimo.banco, 31);
	clic(v.b.despues);
	probar("despues del ultimo preset del ultimo cartucho viene el primero", p.info(1).cartucho == lista->front().nombre() && p.info(1).elegido == 0);
	clic(v.b.antes);
	probar("y para atras vuelve", p.info(1).cartucho == ultimo.nombre() && p.info(1).elegido == 31);

	// ---- Perillas y deshacer
	p.abrirCartucho(0, syx); p.elegir(0, 30); p.abrirCartucho(1, syx); p.elegir(1, 7);
	esperar();
	const auto antesVol = vol(0);
	arrastrar(v.a.vol, {64, 60}, {64, 105});
	const float bajado = vol(0);
	probar("arrastrar Volume para abajo lo baja: " + v.a.vol.texto(), bajado == antesVol - 30 && vol(1) == 80);
	clic(v.atras);
	probar("un arrastre es un solo paso", vol(0) == antesVol && v.adelante.isEnabled());
	clic(v.adelante);
	probar("rehacer", vol(0) == bajado);
	dobleClic(v.a.vol, {64, 60});
	probar("doble clic vuelve al valor inicial", vol(0) == 80);
	juce::MouseWheelDetails rueda{0, .2344f, false, false, false};
	for(int i = 0; i < 5; ++i)
		v.b.transpose.mouseWheelMove(mouse(v.b.transpose, {40, 40}, {40, 40}).withNewPosition(P(40, 40)), rueda);
	const bool conBoton = p.lado[1].transpose->get() == 0;	// con el botón apretado no hace nada
	auto suelto = juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {40, 40}, {}, 0, 0, 0, 0, 0, &v.b.transpose, &v.b.transpose, juce::Time::getCurrentTime(), {40, 40}, juce::Time::getCurrentTime(), 1, false);
	for(int i = 0; i < 5; ++i)
		v.b.transpose.mouseWheelMove(suelto, rueda);
	esperar();
	const auto cinco = v.b.transpose.texto();
	for(int i = 0; i < 40; ++i)
		v.b.transpose.mouseWheelMove(suelto, rueda);
	esperar();
	const bool subio = cinco == "+5 st" && v.b.transpose.texto() == "+36 st";
	clic(v.atras);
	probar("la rueda mueve de a uno, con tope, y se deshace junta", conBoton && subio && p.lado[1].transpose->get() == 0);

	// La rueda sobre una bolita
	{
		const auto sobre = [&](P q, int veces) {
			const auto e = juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), q, {}, 0, 0, 0, 0, 0, &v.campo, &v.campo, juce::Time::getCurrentTime(), q, juce::Time::getCurrentTime(), 1, false);
			for(int i = 0; i < veces; ++i)
				v.campo.mouseWheelMove(e, rueda);
			esperar();
		};
		const float a0 = vol(0), b0 = vol(1);
		sobre(v.campo.bola(1), 3);
		const bool soloB = vol(1) == b0 + 6 && vol(0) == a0;
		clic(v.atras);
		const bool junta = vol(1) == b0;
		const float mediana = v.campo.radio(0);
		sobre(v.campo.bola(0), 60);
		const bool tope2 = vol(0) == 100;
		const float grande = v.campo.radio(0);
		const bool entra = v.campo.bola(0).y + grande < v.campo.bola(1).y - grande && v.campo.bola(0).y > grande;
		clic(v.atras);
		probar("la bolita crece con el volumen, y al maximo entra", grande > mediana && grande >= 26 && entra);
		sobre({20, 220}, 3);
		probar("la rueda sobre una bolita cambia el volumen de ese lado, con tope, y se deshace junta", soloB && junta && tope2 && vol(0) == a0 && vol(1) == b0);
	}
	for(auto* l : {&v.a, &v.b})
	{
		const float centro = l == &v.a ? 193.f : 877.f;
		probar("Presets y sus flechas, centrados sobre Pan y Volume", l->presets.getBounds().toFloat().getCentreX() == centro && std::abs((l->antes.getBounds().toFloat().getCentreX() + l->despues.getBounds().toFloat().getCentreX()) / 2 - centro) < .6f);
	}

	arrastrar(v.campo, v.campo.bola(0), v.campo.bola(0) - P(200, 0));
	arrastrar(v.campo, v.campo.bola(1), v.campo.bola(1) + P(29, 0));
	probar("arrastrar A y B en la pantalla: " + v.a.pan.texto() + ", " + v.b.pan.texto(), pan(0) == -100 && pan(1) > 40 && pan(1) < 60);
	foto(v, fotos.getChildFile("main.png"));
	dobleClic(v.campo, v.campo.bola(0));
	probar("doble clic en A la centra", pan(0) == 0);
	clic(v.separar);
	const bool lejos = pan(0) == -100 && pan(1) == 100;
	clic(v.centrar);
	probar("A | B y Center", lejos && pan(0) == 0 && pan(1) == 0);
	clic(v.atras);
	probar("deshacer Center devuelve los dos lados juntos", pan(0) == -100 && pan(1) == 100);

	// Lo que mueve la automatización no se pisa al deshacer
	arrastrar(v.a.vol, {64, 60}, {64, 90});
	p.lado[1].vol->setValueNotifyingHost(.33f);
	clic(v.atras);
	probar("deshacer no pisa lo que movio la automatizacion", vol(0) == 80 && std::abs(vol(1) - 33) < .01f);
	p.lado[1].vol->setValueNotifyingHost(.8f);
	const auto z = [&](int c, int m) { return v.keyPressed(juce::KeyPress(c, m, 0)); };
	probar("ninguna tecla se queda en el plugin", !v.getWantsKeyboardFocus() && !z('Z', juce::ModifierKeys::ctrlModifier) && !z('Z', 0) && !z(juce::KeyPress::spaceKey, 0));
	for(int i = 0; i < 130; ++i)
	{
		p.empezarCambio();
		p.lado[0].cents->setValueNotifyingHost(float(i % 2));
		p.terminarCambio();
	}
	int pasos = 0;
	while(p.hayDeshacer()) { p.deshacer(); ++pasos; }
	probar("guarda hasta 100 pasos", pasos == 100);
	p.lado[0].cents->setValueNotifyingHost(.5f);

	// ---- Split y teclado
	clic(v.split);
	const float x = v.teclado.borde(60);
	arrastrar(v.teclado, {x, 10}, {v.teclado.borde(55) + 1, 12});
	bool todas = true;
	for(int n = 30; n <= 100; ++n)
	{
		const float de = v.teclado.borde(p.corte->get());
		arrastrar(v.teclado, {de, 10}, {v.teclado.borde(n), 12}, 1);
		todas &= p.corte->get() == n;
	}
	arrastrar(v.teclado, {v.teclado.borde(100), 10}, {v.teclado.borde(55) + 1, 12});
	probar("el corte puede caer en cualquier nota", todas);
	probar("arrastrar el corte: " + panel::nombreNota(p.corte->get()), p.modo->getIndex() == 1 && p.corte->get() == 55);
	clic(v.corteMas);
	const bool sube = p.corte->get() == 56;
	arrastrar(v.teclado, {v.teclado.borde(56), 10}, {-500, 10});
	const bool tope = p.corte->get() == 29;
	p.corte->setValueNotifyingHost(p.corte->convertTo0to1(55));
	probar("las flechas lo mueven de a una nota, y no se sale del teclado", sube && tope);
	pico(p, 400);
	auto& t = v.teclado;
	const auto la = t.tecla(57).getCentre() + P(0, 30);
	t.mouseDown(mouse(t, la, la));
	const float tocando = pico(p);
	esperar(80);
	foto(v, fotos.getChildFile("main-split.png"));
	const bool prendida = p.suena(57);
	p.tecla(54, true); p.tecla(64, true); p.tecla(66, true);	// blancas y negras, en la foto
	pico(p, 1);
	esperar(80);
	foto(v, fotos.getChildFile("main-teclas.png"), 2);
	p.tecla(54, false); p.tecla(64, false); p.tecla(66, false);
	pico(p, 1);
	t.mouseDrag(mouse(t, t.tecla(59).getCentre() + P(0, 30), la));
	pico(p, 1);
	const bool siguio = !p.suena(57) && p.suena(59);
	t.mouseUp(mouse(t, la, la));
	pico(p, 1);
	probar("tocar con el mouse suena, desliza y suelta", tocando > .001f && prendida && siguio && !p.suena(59));
	t.mouseDown(mouse(t, la, la));
	pico(p, 1);

	// ---- Performances
	const auto guardar = [&](const juce::String& n) { v.guardar(); v.presets.nombre.setText(n, true); esperar(); const auto b = v.presets.guarda.getButtonText(); clic(v.presets.guarda); return b; };
	const auto original = estado(p);
	v.guardar();
	probar("Save propone un nombre", v.presets.guardando() && v.presets.nombre.getText() == "New performance" && v.presets.guarda.getButtonText() == "Save");
	foto(v, fotos.getChildFile("main-guardar.png"));
	v.presets.nombre.setText("   ", true);
	esperar();
	v.presets.guarda.onClick();
	const bool vacio = !v.presets.guarda.isEnabled() && Procesador::carpetaPerformances().getNumberOfChildFiles(juce::File::findFiles) == 0;
	clic(v.presets.cancela);
	probar("un nombre vacio no se puede guardar", vacio && !v.enBiblioteca() && estado(p) == original);
	guardar("Uno");
	clic(v.dual); clic(v.centrar); p.elegir(0, 4);
	guardar("Dos: a/b?");
	probar("los nombres con signos raros se arreglan: " + p.performance(), p.performance() == "Dos ab" && v.perf.getTitle().contains("Dos ab"));
	probar("avisa si va a reemplazar otra", guardar("uno") == "Replace");
	clic(v.perfDespues);
	probar("pasar de una performance a otra", p.performance().isNotEmpty() && p.performance() != "uno");
	guardar("Uno");
	p.setStateInformation(original.getData(), int(original.getSize()));
	guardar("Tres");
	clic(v.dual); p.elegir(0, 9);
	const auto otra = estado(p);
	v.biblioteca(Biblioteca::Performances);
	foto(v, fotos.getChildFile("performances.png"));
	const auto& it = v.presets.lista.items();
	const auto tres = std::find_if(it.begin(), it.end(), [](const auto& i) { return i.nombre == "Tres"; });
	if(tres != it.end())
		clic(v.presets.lista, v.presets.lista.lugar(int(tres - it.begin())).getCentre());
	probar("una performance trae voces, mezcla, modo y corte", p.modo->getIndex() == 1 && p.corte->get() == 55 && p.info(0).elegido == 30 && p.performance() == "Tres");
	v.cerrarBiblioteca();
	clic(v.atras);
	probar("y abrirla se deshace de una vez", estado(p) == otra);
	const auto rota = Procesador::carpetaPerformances().getChildFile("Rota.gb1");
	rota.replaceWithText("GB1 nada");
	probar("una performance rota no cambia nada", !p.abrirPerformance(rota) && estado(p) == otra);
	rota.deleteFile();

	// ---- Archivos que no son cartuchos
	const auto malo = fotos.getChildFile("no-es.syx");
	malo.replaceWithText("esto no es un cartucho");
	v.biblioteca(Biblioteca::A);
	v.abrirSyx(0, malo);
	v.abrirSyx(0, fotos.getChildFile("no-existe.syx"));
	probar("un archivo que no es cartucho avisa y no cambia nada", estado(p) == otra && !v.enBiblioteca());
	clic(v.b.letra);
	foto(v, fotos.getChildFile("main-aviso.png"));
	malo.deleteFile();
	probar("la letra apaga el lado", !p.lado[1].on->get() && !v.b.letra.getToggleState());
	clic(v.b.letra);

	// ---- Nada se pisa ni se sale
	const bool main = sinPisarse(v.todo);
	v.biblioteca(Biblioteca::B);
	const bool bib = sinPisarse(v.elegir) && sinPisarse(v.todo);
	v.biblioteca(Biblioteca::Performances);
	const bool perfs = sinPisarse(v.presets) && sinPisarse(v.todo);
	v.cerrarBiblioteca();
	v.guardar();
	const bool ficha = sinPisarse(v.presets) && sinPisarse(v.todo);
	v.cerrarBiblioteca();
	probar("ningun control se pisa ni se sale", main && bib && perfs && ficha);

	// ---- Tamaños y costo de dibujar
	v.setSize(827, 527);
	foto(v, fotos.getChildFile("main-chica.png"));
	v.setSize(2480, 1580);
	foto(v, fotos.getChildFile("main-doble.png"));
	v.setSize(1240, 790);
	juce::Image im(juce::Image::RGB, 1240, 790, false);
	const auto medir = [&](juce::Rectangle<int> r) {
		double peor = 0, suma = 0;
		for(int i = 0; i < 30; ++i)
		{
			juce::Graphics g(im);
			g.reduceClipRegion(r);
			const auto a = juce::Time::getMillisecondCounterHiRes();
			v.paintEntireComponent(g, true);
			const double ms = juce::Time::getMillisecondCounterHiRes() - a;
			suma += ms;
			if(i) peor = std::max(peor, ms);	// la primera pinta el fondo
		}
		return std::pair(suma / 30, peor);
	};
	for(const auto& [n, r] : {std::pair("todo el panel", v.getLocalBounds()), std::pair("una perilla", v.a.pan.getBounds()), std::pair("una tecla", juce::Rectangle<int>(500, 660, 28, 112))})
	{
		const auto [medio, peor] = medir(r);
		std::printf("       dibujar %s: medio %.1f ms, peor %.1f ms\n", n, medio, peor);
	}

	// ---- Cerrar con una tecla apretada
	const bool estaba = p.suena(57) || [&] { t.mouseDown(mouse(t, la, la)); pico(p, 1); return p.suena(57); }();
	e.reset();
	pico(p, 1);
	probar("cerrar la ventana suelta la tecla apretada", estaba && !p.suena(57));
}

// Cada botón a la vista, en el medio y cerca de las esquinas: el clic tiene que llegarle a él
static int errados(juce::Component& raiz, juce::Component& c, int& cuantos)
{
	int n = 0;
	for(auto* h : c.getChildren())
	{
		if(!h->isVisible())
			continue;
		if(auto* b = dynamic_cast<juce::Button*>(h); b)
		{
			const auto cara = b->getLocalBounds().toFloat().reduced(panel::Aire);
			for(const auto& [x, y] : {std::pair(.5f, .5f), std::pair(.1f, .12f), std::pair(.9f, .12f), std::pair(.1f, .88f), std::pair(.9f, .88f)})
			{
				const auto q = raiz.getLocalPoint(b, cara.getRelativePoint(x, y));
				auto* quien = raiz.getComponentAt(q);
				++cuantos;
				if(quien != b && !b->isParentOf(quien))
				{
					++n;
					std::printf("       %s en %.1f %.1f: lo recibe %s\n", b->getName().toRawUTF8(), x, y, quien ? quien->getName().toRawUTF8() : "nadie");
				}
			}
		}
		else if(!dynamic_cast<juce::Viewport*>(h))
			n += errados(raiz, *h, cuantos);
	}
	return n;
}

static void clics(const juce::File& syx)
{
	Procesador p, otro;
	p.abrirCartucho(0, syx); p.abrirCartucho(1, syx);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	e->setVisible(true);	// como cuando la muestra el DAW
	for(const int ancho : {744, 1240, 2480})
	{
		auto& v = dynamic_cast<Ventana&>(*e);
		v.setSize(ancho, ancho * 790 / 1240);
		int n = 0, mal = 0;
		v.pestana(Ventana::Main);
		mal += errados(v, v, n);
		v.biblioteca(Biblioteca::A);
		mal += errados(v, v, n);
		v.pestana(Ventana::Edit);
		mal += errados(v, v, n);
		v.pestana(Ventana::Effects);
		mal += errados(v, v, n);
		probar("con " + juce::String(ancho) + " de ancho, los clics caen en el boton que se ve: " + juce::String(n) + " puntos", mal == 0 && n > 300);
	}
	// El DAW cierra la ventana y la vuelve a abrir
	dynamic_cast<Ventana&>(*e).pestana(Ventana::Edit);
	dynamic_cast<Ventana&>(*e).editar.alCambiarLado(1);
	e.reset();
	e.reset(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	const bool sigue = v.enEdit() && v.editar.isVisible() && v.editar.lado() == 1 && v.edit.getToggleState() && !v.a.pan.isVisible() && !v.teclado.isVisible();
	v.pestana(Ventana::Main);
	probar("al reabrir la ventana sigue en la misma pestana y lado", sigue && v.a.pan.isVisible());
	e.reset(otro.createEditor());
	probar("una instancia nueva abre en Main", !dynamic_cast<Ventana&>(*e).enEdit());
}

static void guardado(const juce::File& syx)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.elegir(0, 6); p.abrirCartucho(1, syx); p.elegir(1, 31);
	p.lado[0].vol->setValueNotifyingHost(.5f);
	p.lado[1].pan->setValueNotifyingHost(.375f);
	p.guardarPerformance("Mi performance");
	const auto antes = estado(p);

	// Rueda, bend y pedal en su momento exacto, con cualquier bloque
	const auto tocar = [&](const int bloque) {
		Procesador x;
		x.setStateInformation(antes.getData(), int(antes.getSize()));
		x.prepareToPlay(48000, bloque);
		using M = juce::MidiMessage;
		const std::pair<int, M> frase[] = {{100, M::noteOn(1, 48, juce::uint8(100))}, {3001, M::controllerEvent(1, 1, 110)}, {9007, M::pitchWheel(1, 12000)}, {15000, M::controllerEvent(1, 64, 127)}, {20011, M::noteOff(1, 48)}, {31000, M::controllerEvent(1, 64, 0)}};
		std::vector<float> s;
		juce::AudioBuffer<float> b(2, bloque);
		for(int i = 0; i < 48000; i += bloque)
		{
			juce::MidiBuffer m;
			for(const auto& [t, e] : frase)
				if(t >= i && t < i + bloque)
					m.addEvent(e, t - i);
			x.processBlock(b, m);
			for(int k = 0; k < bloque; ++k)
				for(int c = 0; c < 2; ++c)
					s.push_back(b.getSample(c, k));
		}
		s.resize(96000);
		return s;
	};
	const auto base = tocar(512);
	bool mismo = *std::max_element(base.begin(), base.end()) > .01f;
	for(const int n : {1, 17, 64, 441, 8192})
		mismo &= tocar(n) == base;
	probar("rueda, bend y pedal: identico con bloques de 1 a 8192", mismo);

	// Lo de la versión 10 en adelante abre sin corregir nada; lo anterior no abre, y no cambia lo que hay
	{
		Procesador q;
		const auto vacia = estado(q);
		auto viejo = antes;
		bool nada = antes[3] == 14;
		for(const char version : {0, 1, 5, 9})
		{
			viejo[3] = version;
			q.setStateInformation(viejo.getData(), int(viejo.getSize()));
			nada &= estado(q) == vacia;
		}
		viejo[3] = 10;
		q.setStateInformation(viejo.getData(), int(viejo.getSize()));
		probar("un proyecto de la version 10 abre como esta; uno anterior no cambia nada", nada && estado(q) == antes && q.performance() == "Mi performance" && !q.info(0).editada);
	}

	// El guardado, cortado en cada punto
	Procesador r;
	const auto vacio = estado(r);
	bool igual = true;
	for(size_t n = 0; n < antes.getSize(); ++n)
	{
		r.setStateInformation(antes.getData(), int(n));
		igual &= n % 61 || estado(r) == vacio;
	}
	probar("guardado cortado en cualquier punto: no cambia nada", igual && estado(r) == vacio);
	juce::Random azar(1);
	for(int i = 0; i < 3000; ++i)
	{
		auto roto = antes;
		for(int k = 0; k < 8; ++k)
			roto[azar.nextInt(int(i % 2 ? roto.getSize() : 400))] = char(azar.nextInt(256));
		r.setStateInformation(roto.getData(), int(roto.getSize()));
	}
	probar("3000 guardados con datos cambiados: sigue andando", r.info(0).elegido >= 0 && r.info(0).elegido < 32);
	r.setStateInformation(antes.getData(), int(antes.getSize()));
	probar("y despues abre uno bueno, identico", estado(r) == antes && r.info(1).elegido == 31 && r.performance() == "Mi performance");

	Procesador otro;
	probar("una ventana nueva arranca con el ultimo cartucho", otro.info(0).cartucho == syx.getFileNameWithoutExtension() && otro.info(1).elegido == 1);
	const auto ultimo = juce::PropertiesFile(Procesador::opciones()).getValue("cartucho");
	otro.arrancar();
	probar("la de fabrica: Piano 1 en A, Piano 2 en B y Flanger en los dos", otro.info(0).nombre == "Piano 1" && otro.info(1).nombre == "Piano 2" && otro.info(0).cartucho == "GB-1 Factory"	// A viene con un cambio de Gary
		&& otro.performance() == "EP Flanger" && otro.efecto[0].tipo->getIndex() == fx::Flanger);
	probar("no se deshace, Out queda en 0 dB y no cambia el ultimo cartucho", !otro.hayDeshacer() && std::abs(otro.out->get()) < .001f && juce::PropertiesFile(Procesador::opciones()).getValue("cartucho") == ultimo);
	otro.elegir(0, 2);
	probar("y desde ahi se recorre el cartucho de fabrica, sin el archivo", otro.info(0).nombre == "Dawn Pad");
}

static void salida(const juce::File& fotos)
{
	std::printf("\nSalida\n");
	Procesador p;
	auto& o = *p.out;
	juce::RangedAudioParameter& r = o;
	const auto pone = [&](float db) { o.setValueNotifyingHost(o.convertTo0to1(db)); };
	const juce::String menos(juce::CharPointer_UTF8("\xe2\x88\x92"));
	const auto dice = [&](float db) { return r.getText(o.convertTo0to1(db), 16); };
	probar("arranca en 0 dB, a tres cuartos", o.get() == 0 && std::abs(r.getValue() - .75f) < 1e-4f);
	probar("se lee bien", dice(-60) == menos + "inf dB" && dice(0) == "0 dB" && dice(6) == "+6 dB" && dice(-3.5f) == menos + "3.5 dB");
	probar("y se escribe", r.getValueForText("-inf") == 0 && std::abs(o.convertFrom0to1(r.getValueForText("-12.5 dB")) + 12.5f) < .01f && std::abs(o.convertFrom0to1(r.getValueForText(menos + "6")) + 6) < .01f);

	p.enableAllBuses();
	juce::AudioBuffer<float> x(2, 512);
	const auto tocar = [&](int bloques, int nota = -1) {
		float m = 0;
		for(int i = 0; i < bloques; ++i)
		{
			juce::MidiBuffer midi;
			if(nota >= 0 && i == 0) midi.addEvent(juce::MidiMessage::noteOn(1, nota, juce::uint8(100)), 0);
			p.processBlock(x, midi);
			if(i >= bloques / 2) m = std::max(m, x.getMagnitude(0, 0, 512));
		}
		return m;
	};
	Voz seno;	// quieto: así se puede comparar
	seno.p[105] = 99; seno.p[109] = seno.p[110] = seno.p[111] = 99;
	for(int i = 0; i < 2; ++i) p.poner(i, juce::File("C:/x.syx"), [&] { Banco b; b.fill(seno); return b; }(), 0);
	p.prepareToPlay(48000, 512);
	const float base = tocar(60, 60);
	pone(6); const float mas = tocar(60);
	pone(-60); const float nada = tocar(60);
	pone(0); const float vuelve = tocar(60);
	probar("+6 dB suena 6 dB mas fuerte y -inf es silencio", base > .01f && std::abs(juce::Decibels::gainToDecibels(mas / base) - 6) < .1f && nada == 0 && std::abs(vuelve / base - 1) < .01f);

	pone(-7.5f);
	const auto g = estado(p);
	Procesador q;
	q.setStateInformation(g.getData(), int(g.getSize()));
	probar("el proyecto la guarda", std::abs(q.out->get() + 7.5f) < .01f && estado(q) == g);
	pone(0);
	p.guardarPerformance("Con salida");
	pone(-20);
	p.empezarCambio();
	const bool abre = p.abrirPerformance(Procesador::archivoPerformance("Con salida"));
	p.terminarCambio();
	probar("abrir una performance no la mueve", abre && std::abs(o.get() + 20) < .01f);
	Procesador::archivoPerformance("Con salida").deleteFile();
	{	// un proyecto de antes: el mismo guardado, sin ese valor
		juce::MemoryOutputStream viejo;
		juce::MemoryInputStream s(g, false);
		char marca[4]; s.read(marca, 4); viejo.write(marca, 4);
		const int n = s.readInt(); viejo.writeInt(n - 1);
		for(int i = 0; i < n; ++i) { const auto id = s.readString(); const float v = s.readFloat(); if(id != "out") { viejo.writeString(id); viejo.writeFloat(v); } }
		viejo.writeFromInputStream(s, -1);
		q.setStateInformation(viejo.getData(), int(viejo.getDataSize()));
		probar("un proyecto de antes abre en 0 dB", q.out->get() == 0);
	}

	pone(0);
	const std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	const auto medio = v.out.getLocalBounds().toFloat().getCentre();
	arrastrar(v.out, medio, medio.translated(0, 400));
	const auto abajo = v.out.texto();
	p.deshacer();
	probar("arrastrarla hasta abajo da -inf, y se deshace", abajo == menos + "inf dB" && o.get() == 0);
	arrastrar(v.out, medio, medio.translated(0, -400));
	const bool tope = v.out.texto() == "+6 dB";
	dobleClic(v.out, medio);
	probar("arriba, +6; doble clic, 0", tope && o.get() == 0);

	const auto mirar = [&](int veces) { for(int i = 0; i < veces; ++i) { tocar(2); esperar(35); } };
	mirar(5);
	probar("con una nota se prenden los dos", v.niveles.prendidas(0) > 5 && v.niveles.prendidas(1) > 5);
	foto(v, fotos.getChildFile("salida.png"), 1.5f);
	p.lado[1].on->setValueNotifyingHost(0);
	p.lado[0].pan->setValueNotifyingHost(0);
	const bool solo = esperarA([&] { tocar(2); return v.niveles.prendidas(1) == 0; }, 6000);
	probar("con A a la izquierda y B apagado, solo L", solo && v.niveles.prendidas(0) > 5);
	pone(-60);
	probar("en silencio bajan del todo", esperarA([&] { tocar(2); return v.niveles.prendidas(0) == 0; }, 6000));
	v.niveles.mostrar(1.2f, .99f);
	probar("el rojo, solo al pasar de 0 dB", v.niveles.prendidas(0) == panel::Vumetro::Barras && v.niveles.prendidas(1) == panel::Vumetro::Barras - 1);
}

static void ruedas(const juce::File& fotos)
{
	std::printf("\nRuedas\n");
	Voz seno;
	seno.p[105] = 99; seno.p[109] = seno.p[110] = seno.p[111] = 99;
	seno.p[139] = 0; seno.p[143] = 7; seno.p[137] = 40;	// con vibrato sólo por la rueda
	Banco banco; banco.fill(seno);
	const auto armar = [&](Procesador& p) {
		for(int i = 0; i < 2; ++i) p.poner(i, juce::File("C:/x.syx"), banco, 0);
		p.enableAllBuses();
		p.prepareToPlay(48000, 512);
	};
	const auto tocar = [](Procesador& p, int bloques, std::vector<juce::MidiMessage> ms = {}) {
		std::vector<float> s;
		juce::AudioBuffer<float> x(2, 512);
		for(int i = 0; i < bloques; ++i)
		{
			juce::MidiBuffer midi;
			for(const auto& m : ms) midi.addEvent(m, 0);
			ms.clear();
			p.processBlock(x, midi);
			s.insert(s.end(), x.getReadPointer(0), x.getReadPointer(0) + 512);
		}
		return s;
	};
	const auto hz = [](const std::vector<float>& s) {
		double primero = -1, ultimo = 0; int n = -1;
		for(size_t i = 4096; i + 1 < s.size(); ++i)
			if(s[i] < 0 && s[i + 1] >= 0) { ultimo = double(i) + s[i] / double(s[i] - s[i + 1]); if(primero < 0) primero = ultimo; ++n; }
		return n * 48000 / (ultimo - primero);
	};
	const auto cents = [](double a, double b) { return 1200 * std::log2(a / b); };
	Procesador p;
	armar(p);
	const auto guardado = estado(p);
	const std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	const P medio(19, 68);
	const double base = hz(tocar(p, 60, {juce::MidiMessage::noteOn(1, 60, juce::uint8(100))}));
	v.bend.mouseDown(mouse(v.bend, medio, medio));
	v.bend.mouseDrag(mouse(v.bend, medio.translated(0, -300), medio));
	const double arriba = cents(hz(tocar(p, 60)), base);
	v.bend.mouseDrag(mouse(v.bend, medio.translated(0, 300), medio));
	const double abajo = cents(hz(tocar(p, 60)), base);
	v.bend.mouseUp(mouse(v.bend, medio.translated(900, 900), medio));	// soltada afuera
	const double vuelve = cents(hz(tocar(p, 60)), base);
	std::printf("       %.1f, %.1f y %.1f cents\n", arriba, abajo, vuelve);
	probar("Pitch mueve 2 semitonos para cada lado y vuelve sola", std::abs(arriba - 200) < 2 && std::abs(abajo + 200) < 2 && std::abs(vuelve) < .5 && v.bend.valor() == 0 && p.bend() == 8192);

	{	// el rango, y Mono y Glide de cada lado
		const P r(40, 11);
		arrastrar(v.rango, r, r - P(0, 400));
		const int maximo = p.rangoBend->get();
		v.bend.mouseDown(mouse(v.bend, medio, medio));
		v.bend.mouseDrag(mouse(v.bend, medio.translated(0, -300), medio));
		const double mucho = cents(hz(tocar(p, 60)), base);
		v.bend.mouseUp(mouse(v.bend, medio, medio));
		tocar(p, 20);
		dobleClic(v.rango, r);
		const int dos = p.rangoBend->get();
		probar("Bend cambia hasta donde llega Pitch, y con doble clic vuelve a 2", maximo == 24 && std::abs(mucho - 2400) < 4 && dos == 2 && v.rango.texto().endsWith("2"));
		tocar(p, 100, {juce::MidiMessage::noteOff(1, 60)});
		clic(v.a.mono); clic(v.b.mono);
		const bool prende = p.lado[0].mono->get() && p.lado[1].mono->get() && v.a.mono.getToggleState();
		tocar(p, 60, {juce::MidiMessage::noteOn(1, 48, juce::uint8(100))});
		const double una = cents(hz(tocar(p, 60, {juce::MidiMessage::noteOn(1, 60, juce::uint8(100))})), base);
		v.a.glide.fijar(99); v.b.glide.fijar(99);
		const double lejos = cents(hz(tocar(p, 20, {juce::MidiMessage::noteOff(1, 60)})), base);
		const double llego = (tocar(p, 200), cents(hz(tocar(p, 60)), base));
		const auto lee = v.a.glide.leer("off"), veinte = v.a.glide.leer("25");
		foto(v, fotos.getChildFile("main-mono.png"), 1.5f);
		const auto g = estado(p);
		Procesador q; q.setStateInformation(g.getData(), int(g.getSize()));
		probar("Mono toca una por vez, y Glide la desliza", prende && std::abs(una) < 3 && lejos > -1100 && lejos < -50 && std::abs(llego + 1200) < 3);
		probar("se guardan, y Glide se escribe", q.lado[0].mono->get() && q.lado[1].glide->get() == 99 && lee && *lee == 0 && veinte && *veinte == 25);
		probar("ni Mono ni Glide ni Bend reciben modulacion", !p.acepta(mod::Lfo1, "a_mono") && !p.acepta(mod::Lfo1, "a_glide") && !p.acepta(mod::Lfo1, "bend"));
		tocar(p, 100, {juce::MidiMessage::noteOff(1, 48)});
		while(p.hayDeshacer()) p.deshacer();
		probar("y se deshacen", !p.lado[0].mono->get() && p.lado[0].glide->get() == 0 && p.rangoBend->get() == 2);
		p.setStateInformation(guardado.getData(), int(guardado.getSize())); esperar(50);
		tocar(p, 60, {juce::MidiMessage::noteOn(1, 60, juce::uint8(100))});
	}

	arrastrar(v.mod, medio, medio.translated(0, -36));
	const int quedo = p.rueda();
	tocar(p, 1);
	probar("Mod se queda donde la dejan: " + juce::String(quedo), quedo > 50 && quedo < 75 && p.rueda() == quedo);
	{
		Procesador a, b, suelta;
		armar(a); armar(b); armar(suelta);
		Modulacion m; m.filas = {{mod::Wheel, "a_lfo_tono", 1, false, false}, {mod::Wheel, "b_lfo_tono", 1, false, false}};
		a.modulacion(m); b.modulacion(m);
		a.moverRueda(90); suelta.moverRueda(90);
		const auto on = juce::MidiMessage::noteOn(1, 60, juce::uint8(100));
		const auto x = tocar(a, 60, {on}), y = tocar(b, 60, {juce::MidiMessage::controllerEvent(1, 1, 90), on});
		Procesador c; armar(c);
		const auto quieta = tocar(c, 60, {on});
		probar("y suena igual que mandarla por MIDI", x == y && x != quieta);
		probar("sin asignarla no cambia el sonido", tocar(suelta, 60, {on}) == quieta);
	}
	tocar(p, 1, {juce::MidiMessage::controllerEvent(1, 1, 127), juce::MidiMessage::pitchWheel(1, 16383)});
	esperar(120);
	probar("las mueven los mensajes de afuera", v.mod.valor() == 1 && v.bend.valor() == 1);
	foto(v, fotos.getChildFile("ruedas.png"), 1.5f);
	tocar(p, 1, {juce::MidiMessage::controllerEvent(1, 121, 0)});
	esperar(120);
	probar("reset all controllers las devuelve", v.mod.valor() == 0 && v.bend.valor() == 0);
	tocar(p, 1, {juce::MidiMessage::controllerEvent(1, 1, 100)});
	p.prepareToPlay(44100, 512);
	probar("y preparar el motor, tambien", p.rueda() == 0);
	arrastrar(v.mod, medio, medio.translated(0, -36));
	dobleClic(v.mod, medio);
	probar("doble clic en Mod, a 0", p.rueda() == 0);
	probar("no cambian el proyecto ni se deshacen", !p.hayDeshacer() && estado(p) == guardado);

	v.bend.mouseDown(mouse(v.bend, medio, medio));
	v.bend.mouseDrag(mouse(v.bend, medio.translated(0, -30), medio));
	v.pestana(Ventana::Edit);
	const bool soltada = p.bend() == 8192, enEdit = v.bend.isVisible() || v.mod.isVisible();
	v.pestana(Ventana::Effects);
	const bool enEffects = v.bend.isVisible() || v.mod.isVisible();
	v.pestana(Ventana::Main);
	probar("solo en Main, y cambiar de pestana suelta Pitch", soltada && !enEdit && !enEffects && v.bend.isVisible() && v.mod.isVisible());
	bool teclas = true;
	for(int n = panel::Teclado::Primera; n <= panel::Teclado::Ultima; ++n)
	{
		const auto r = v.teclado.tecla(n);
		const P q(r.getCentreX(), r.getBottom() - 3);
		v.teclado.mouseDown(mouse(v.teclado, q, q));
		tocar(p, 1);
		teclas &= p.suena(n);
		v.teclado.mouseUp(mouse(v.teclado, q, q));
		tocar(p, 1);
		teclas &= !p.suena(n) && v.teclado.getLocalBounds().toFloat().contains(r);
	}
	probar("las 73 teclas tocan su nota", teclas);
}

static void carpetaGrande(const juce::File& syx, const juce::File& donde)
{
	donde.createDirectory();
	for(int i = 0; i < 600; ++i)
		syx.copyFileTo(donde.getChildFile("c" + juce::String(i) + ".syx"));
	donde.getChildFile("roto.syx").replaceWithText("nada");
	Cartuchos c;
	const auto a = juce::Time::getMillisecondCounterHiRes();
	c.leer(donde);
	const double traba = juce::Time::getMillisecondCounterHiRes() - a;
	const bool bien = esperarA([&] { return !c.leyendo(); });
	std::printf("       600 cartuchos: traba la ventana %.1f ms, listos a los %.0f ms\n", traba, juce::Time::getMillisecondCounterHiRes() - a);
	probar("una carpeta enorme no traba y se queda en 500 y los tres de fabrica, en orden", bien && traba < 50 && c.lista()->size() == 503 && c.lista()->at(2).fabrica && c.lista()->at(5).nombre() == "c2");
	c.leer(donde);	// y se puede soltar a mitad de camino
	donde.deleteRecursively();
}

// Quien recién instala GB-1 no tiene ningún .syx: igual están los tres cartuchos que vienen con el plugin
static void deFabrica(const juce::File& fotos)
{
	const auto olvidar = [] { juce::PropertiesFile a(Procesador::opciones()); a.removeValue("cartucho"); a.saveIfNeeded(); };
	olvidar();
	{
		Procesador p;
		p.arrancar();
		probar("un GB-1 nuevo arranca con EP Flanger y sus voces son del cartucho de fabrica", p.performance() == "EP Flanger" && p.info(0).cartucho == "GB-1 Factory" && p.info(1).cartucho == "GB-1 Factory");
		std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
		auto& v = dynamic_cast<Ventana&>(*e);
		auto& b = v.elegir;
		v.setSize(1240, 790);
		v.biblioteca(Biblioteca::A);
		esperarA([&] { return !v.cartuchos.leyendo() && !b.nombres.items().empty(); });
		esperar();
		const auto l = v.cartuchos.lista();
		const auto& c = l->front();
		foto(v, fotos.getChildFile("biblioteca-fabrica.png"));
		probar("sin ningun archivo, la biblioteca trae GB-1 Factory con sus 32 sonidos", c.fabrica && !c.archivo.existsAsFile() && b.nombres.items()[0].texto == "GB-1 Factory" && b.nombres.items()[0].elegido && b.presets.items().size() == 32
			&& b.presets.items()[0].texto == "Piano 1" && b.presets.items()[31].texto == "TuneSpring");
		b.nombres.alMenu(0, b.nombres.localPointToGlobal(juce::Point<int>(20, 20)));
		esperar();
		foto(v, fotos.getChildFile("biblioteca-fabrica-menu.png"));
		b.menu.setVisible(false);
		clic(b.presets, b.presets.lugar(3).getCentre());
		probar("se elige como cualquiera y no escribe ningun archivo", p.info(0).nombre == "Slap Bass" && p.info(0).elegido == 3 && !c.archivo.existsAsFile());
		const juce::StringArray tres{"GB-1 Factory", "GB-1 Digital 90", "GB-1 Oddities"};
		probar("vienen los tres, en orden", l->size() == 3 && b.nombres.items().size() == 3);
		for(int i = 0; i < juce::jmin(3, int(l->size())); ++i)
		{
			const auto& x = l->at(size_t(i));
			const auto& f = x.archivo;
			probar(tres[i] + ": viene adentro y no se le puede cambiar nada", x.nombre() == tres[i] && b.nombres.items()[size_t(i)].texto == tres[i] && x.fabrica && !f.existsAsFile()
				&& !Procesador::esMio(f) && !p.guardarEnCartucho(0, f, 0, "X") && !Procesador::borrarCartucho(f) && p.renombrarCartucho(f, "Otro") == juce::File() && !f.existsAsFile());
			probar("y ningun cartucho nuevo toma su nombre", Procesador::nombreLibre(juce::File::getSpecialLocation(juce::File::tempDirectory), tres[i].toLowerCase()).getFileNameWithoutExtension() == tres[i].toLowerCase() + "_1");
		}
		b.abrirParaGuardar(Biblioteca::A, "X", tres[2], false);
		probar("al guardar no aparece ninguno de los tres", b.nombres.items().empty() || std::none_of(b.nombres.items().begin(), b.nombres.items().end(), [&](const auto& x) { return tres.contains(x.texto); }));
	}
	{
		// Un proyecto con una voz de Oddities en A y la última de Factory en B, en una PC sin archivos
		juce::MemoryBlock d;
		Cartuchos c;
		c.leer({});
		esperarA([&] { return !c.leyendo(); });
		const auto l = c.lista();
		if(l->size() == 3)
		{
			Procesador p;
			p.poner(0, l->at(2).archivo, l->at(2).banco, 5);
			p.poner(1, l->at(0).archivo, l->at(0).banco, 31);
			p.getStateInformation(d);
		}
		Procesador p;
		p.setStateInformation(d.getData(), int(d.getSize()));
		std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
		auto& v = dynamic_cast<Ventana&>(*e);
		v.setSize(1240, 790);
		esperarA([&] { return !v.cartuchos.leyendo() && !v.cartuchos.lista()->empty(); });
		esperar();
		clic(v.a.despues);
		clic(v.b.despues);
		probar("las flechas siguen en su cartucho, y del final de Factory pasan a Digital 90", p.info(0).cartucho == "GB-1 Oddities" && p.info(0).elegido == 6 && p.info(1).cartucho == "GB-1 Digital 90" && p.info(1).elegido == 0);
	}
	{
		// Si en la carpeta hay uno con ese nombre, se ve ése, y los otros dos siguen
		const auto donde = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("gb1-tres");
		donde.deleteRecursively();
		donde.createDirectory();
		const auto d = escribirBanco(Banco{});
		donde.getChildFile("gb-1 digital 90.syx").replaceWithData(d.data(), d.size());
		Cartuchos c;
		c.leer(donde);
		esperarA([&] { return !c.leyendo(); });
		const auto l = c.lista();
		probar("en la carpeta hay un Digital 90: se ve ese, una sola vez", l->size() == 3 && l->at(0).nombre() == "GB-1 Factory" && l->at(0).fabrica && l->at(1).nombre() == "GB-1 Oddities" && l->at(1).fabrica && l->at(2).nombre() == "gb-1 digital 90" && !l->at(2).fabrica);
		donde.deleteRecursively();
	}
	{
		Procesador p;	// la próxima vez, sin que el archivo exista
		std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
		auto& v = dynamic_cast<Ventana&>(*e);
		probar("y al volver a abrir GB-1 sigue ahi", esperarA([&] { return !v.cartuchos.leyendo() && !v.cartuchos.lista()->empty(); }) && v.cartuchos.lista()->front().fabrica);
	}
	olvidar();
}

// Las 64 performances van adentro del plugin: quien recién instala GB-1 las ve sin copiar ningún archivo
static void performancesDeFabrica(const juce::File& fotos)
{
	_putenv_s("GB1_SIN_FABRICA", "");
	const auto carpeta = Procesador::carpetaPerformances();
	carpeta.deleteRecursively();	// la de prueba
	const auto buscar = [](const juce::String& n) {
		for(const auto& x : Procesador::leerPerformances())
			if(x.nombre() == n)
				return x;
		return Procesador::Performance{};
	};
	{
		const auto todas = Procesador::leerPerformances();
		Procesador p;
		juce::StringArray mal;
		for(const auto& x : todas)
			if(!x.fabrica || !juce::StringArray(Procesador::Etiquetas, int(std::size(Procesador::Etiquetas))).contains(x.etiqueta) || x.autor != "Garyware" || x.creada == juce::Time() || x.archivo.existsAsFile() || !p.abrirPerformance(x.archivo) || p.performance() != x.nombre() || p.retocada(x.archivo))
				mal.add(x.nombre());
		probar("sin ningun archivo estan las 64 de fabrica y todas abren " + mal.joinIntoString(", "), todas.size() == 64 && mal.isEmpty() && !carpeta.exists());

		const auto mark = buscar("Mark I");
		probar("no se pisan, ni se editan, ni se borran", !p.guardarPerformance("mark i", {}, {}) && !p.editarPerformance(mark, "Otra", {}, {}) && !Procesador::borrarPerformance(mark) && buscar("Mark I").fabrica);
		const auto copia = Procesador::duplicarPerformance(mark);
		const auto mia = buscar("Mark I_1");
		probar("duplicar una da una tuya, igual", copia.existsAsFile() && !mia.fabrica && mia.etiqueta == mark.etiqueta && p.abrirPerformance(mark.archivo) && !p.retocada(copia));

		copia.moveFileTo(carpeta.getChildFile("Mark I.gb1"));
		probar("una tuya con ese nombre se ve en vez de la otra", !buscar("Mark I").fabrica && Procesador::leerPerformances().size() == 64);
		carpeta.deleteRecursively();
	}
	{
		Procesador p;
		std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
		auto& v = dynamic_cast<Ventana&>(*e);
		v.setSize(1240, 790);
		v.biblioteca(panel::Biblioteca::Performances);
		esperar(100);
		foto(v, fotos.getChildFile("performances-fabrica.png"), 1.5f);
		probar("la lista muestra las 64", v.presets.lista.items().size() == 64);
	}
	carpeta.deleteRecursively();
	_putenv_s("GB1_SIN_FABRICA", "1");
}

int main(const int argc, char** argv)
{
	if(argc < 3)
		return 2;
	const juce::ScopedJuceInitialiser_GUI juceVive;
	const auto aca = juce::File::getCurrentWorkingDirectory();
	const auto syx = aca.getChildFile(argv[1]), fotos = aca.getChildFile(argv[2]);
	fotos.createDirectory();
	const juce::String carpeta = "Garyware-prueba-ventana" + juce::String(argc > 3 ? argv[3] : "");
	_putenv_s("GB1_AJUSTES", carpeta.toRawUTF8());
	_putenv_s("GB1_SIN_FABRICA", "1");	// las listas de las pruebas, sin las 64: esas se prueban aparte
	const auto ajustes = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(carpeta);
	ajustes.deleteRecursively();
	const int parte = argc > 3 ? std::atoi(argv[3]) : 0;	// 1 a 3: un tercio, para correrlas a la vez; 4 mide la ventana; sin nada, todo
	if(parte == 4)
		medirVentana(syx);
	if(parte < 2)
	{
		ventana(syx, fotos);
		foco();
		edicion(syx, fotos);
	}
	if(!parte || parte == 2)
	{
		performancesDeFabrica(fotos);
		deFabrica(fotos);
		clics(syx);
		guardado(syx);
		presets(syx, fotos);
		mandos(syx, fotos);
	}
	if(!parte || parte == 3)
	{
		efectos(syx, fotos);
		modulacion(syx, fotos);
		cartuchos(syx, fotos);
		salida(fotos);
		ruedas(fotos);
		carpetaGrande(syx, fotos.getChildFile("muchos"));
	}
	ajustes.deleteRecursively();
	std::printf(fallas ? "\n%d FALLAS\n" : "\nTodo bien\n", fallas);
	return fallas != 0;
}
