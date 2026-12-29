// El clic derecho de las perillas: escribir el valor, y el menú que da el DAW. Y el Feedback de antes.
// Licencia: GPL v3.
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

using panel::Mando;
bool sinPisarse(juce::Component& c);	// prueba_ventana.cpp

namespace
{
struct MenuFalso final : juce::HostProvidedContextMenu
{
	explicit MenuFalso(juce::PopupMenu p) : m(std::move(p)) {}
	juce::PopupMenu getEquivalentPopupMenu() const override { return m; }
	void showNativeMenu(juce::Point<int>) const override {}
	juce::PopupMenu m;
};
struct DawFalso final : juce::AudioProcessorEditorHostContext
{
	std::unique_ptr<juce::HostProvidedContextMenu> getContextMenuForParameter(const juce::AudioProcessorParameter* q) const override
	{
		pedido = q;
		juce::PopupMenu m, sub;
		if(!nada)
		{
			m.addItem("Edit events", true, false, [this] { ++eventos; });
			m.addItem("Create automation clip", true, false, [this] { ++clips; });
			m.addSeparator();
			m.addItem("Paste value", false, false, [] {});
			sub.addItem("None", true, true, [] {});
			m.addSubMenu("Controller", sub);
		}
		return std::make_unique<MenuFalso>(m);
	}
	mutable const juce::AudioProcessorParameter* pedido = nullptr;
	mutable int clips = 0, eventos = 0;
	bool nada = false;
};
void recorrer(juce::Component& c, const std::function<void(Mando&)>& f)
{
	for(auto* h : c.getChildren())
	{
		if(auto* m = dynamic_cast<Mando*>(h))
			f(*m);
		recorrer(*h, f);
	}
}
}

// El Compressor: los cuatro modos, su pantalla, y escribir y automatizar los puntos
static void compresor(const juce::File& syx, const juce::File& fotos)
{
	using namespace fx::comp;
	using C = Dinamica::Cual;
	std::printf("\nCompressor\n");
	Procesador p;
	p.abrirCartucho(0, syx);
	p.prepareToPlay(48000, 512);
	Ventana v(p);
	v.addToDesktop(0);
	v.setVisible(true);
	for(int i = 0; i < 4; ++i)
		p.ponerEfecto(i, fx::Compressor);
	v.pestana(Ventana::Effects);
	esperar(100);
	auto& ef = p.efecto[0];
	auto& m = *v.modulos.modulos[0];
	auto& d = m.dinamica;
	const auto vale = [&](int b, int k) { return ef.puntos[size_t(b)][size_t(k)]->get(); };
	const auto cerca = [](float a, float b, float q = .02f) { return std::abs(a - b) < q; };
	const auto cuantas = [](Efectos::Modulo& x) { int n = 0; for(auto& q : x.compresor) n += q->isVisible(); return n; };
	probar("arranca en tres bandas, con sus valores", ef.modo->getIndex() == 0 && d.isVisible() && !m.grafico.isVisible() && cuantas(m) == 6 && m.tipoBoton.getButtonText() == "3 Bands" && cerca(vale(Baja, UmbralBaja), -28) && cerca(vale(Alta, RazonSube), 80)
		   && m.compresor[Suelta]->texto() == "28 ms" && m.compresor[Ataque]->texto() == "1.4 ms" && m.compresor[VolAlta]->texto() == "+16.3 dB" && m.compresor[VolMedia]->texto() == "+11.7 dB" && m.compresor[Mezcla]->texto() == "100 %");

	// Los modos, con flechas y de la lista
	bool entran = true;
	const int Perillas[] = {6, 6, 4, 3};
	for(int i = 0; i < 4; ++i)
	{
		auto& x = *v.modulos.modulos[size_t(i)];
		for(int k = 0; k < i; ++k)
			x.tipoDespues.onClick();
		x.lados[size_t(i % 3)]->onClick();
		entran &= sinPisarse(x) && cuantas(x) == Perillas[i] && p.efecto[i].modo->getIndex() == i && x.tipoBoton.getButtonText() == Nombre[i];
	}
	probar("los cuatro modos entran sin pisarse, cada uno con sus perillas", entran);
	{
		juce::AudioBuffer<float> b(2, 512);
		for(int i = 0; i < 40; ++i)
		{
			juce::MidiBuffer midi;
			if(!i)
				for(const int n : {36, 60, 67})
					midi.addEvent(juce::MidiMessage::noteOn(1, n, juce::uint8(120)), 0);
			p.processBlock(b, midi);
		}
		esperar(100);
		const auto q = p.mide(0);
		probar("la pantalla recibe lo que mide", q.entra[0] > -60 && q.entra[0] < 6 && (q.mueve[0] != 0 || q.mueve[1] != 0 || q.mueve[2] != 0));
	}
	foto(v, fotos.getChildFile("compresor.png"));
	foto(v, fotos.getChildFile("compresor-doble.png"), 2);
	m.tipoBoton.onClick();
	probar("la lista de modos", m.lista.isVisible() && m.lista.items().size() == 4 && !d.isVisible() && m.lista.items()[3].texto == "Limiter");
	foto(v, fotos.getChildFile("compresor-lista.png"));
	m.tipoBoton.onClick();

	// Arrastrar un punto: de costado el umbral, para arriba la razón
	const C baja{Media, false}, sube{Media, true};
	const auto a = d.donde(baja);
	arrastrar(d, a, a + juce::Point<float>(164 / 7.f, -5));
	probar("arrastrar mueve umbral y razon: " + d.lee(baja), cerca(vale(Media, UmbralBaja), -15) && cerca(vale(Media, RazonBaja), 96));
	foto(v, fotos.getChildFile("compresor-punto.png"), 2);
	arrastrar(d, d.donde(baja), d.donde(baja) + juce::Point<float>(-150, 0));
	const bool freno = cerca(vale(Media, UmbralBaja), -34);
	arrastrar(d, d.donde(sube), d.donde(sube) + juce::Point<float>(150, 0));
	probar("los dos umbrales no se cruzan: quedan a 2 dB", freno && cerca(vale(Media, UmbralSube), -36));
	clic(v.atras);
	clic(v.atras);
	clic(v.atras);
	esperar();
	probar("cada arrastre se deshace de una vez", cerca(vale(Media, UmbralBaja), -25) && cerca(vale(Media, RazonBaja), 85.7f) && cerca(vale(Media, UmbralSube), -36));
	arrastrar(d, d.donde(baja), d.donde(baja) + juce::Point<float>(30, 20));
	dobleClic(d, d.donde(baja));
	probar("doble clic vuelve al valor inicial", cerca(vale(Media, UmbralBaja), -25) && cerca(vale(Media, RazonBaja), 85.7f));

	// La ruedita, sobre un punto: la razón. Varias vueltas seguidas se deshacen juntas, y sigue con el mismo punto
	{
		const auto rueda = [&](Dinamica& x, juce::Point<float> c, float cuanto) {
			const auto t = juce::Time::getCurrentTime();
			const juce::MouseEvent e{juce::Desktop::getInstance().getMainMouseSource(), c, {}, 0, 0, 0, 0, 0, &x, &x, t, c, t, 0, false};
			juce::MouseWheelDetails w{};
			w.deltaY = cuanto;
			x.mouseWheelMove(e, w);
		};
		const auto encima = [&](Dinamica& x, juce::Point<float> c) {
			const auto t = juce::Time::getCurrentTime();
			x.mouseMove({juce::Desktop::getInstance().getMainMouseSource(), c, {}, 0, 0, 0, 0, 0, &x, &x, t, c, t, 0, false});
		};
		const auto q = d.donde(baja);
		encima(d, q);
		for(int i = 0; i < 8; ++i)
			rueda(d, q, -.2f);
		const float bajo = vale(Media, RazonBaja);
		const bool umbral = cerca(vale(Media, UmbralBaja), -25);
		clic(v.atras);
		esperar();
		const bool vuelve = cerca(vale(Media, RazonBaja), 85.7f, .1f);
		encima(d, {90, 4});
		rueda(d, {90, 4}, -.2f);
		const bool nada = cerca(vale(Media, RazonBaja), 85.7f, .1f);
		auto& una = v.modulos.modulos[2]->dinamica;	// 1 Band
		const C sola{Sola, false};
		const float antes = p.efecto[2].puntos[Sola][RazonBaja]->get();
		encima(una, una.donde(sola));
		rueda(una, una.donde(sola), .2f);
		probar("la ruedita mueve la razon del punto: " + juce::String(bajo, 1), bajo < 80 && umbral && vuelve && nada && p.efecto[2].puntos[Sola][RazonBaja]->get() > antes);
	}

	// Clic derecho en el punto: escribir cada valor
	const auto derecho = [&](Dinamica& x, juce::Point<float> c) {
		const auto t = juce::Time::getCurrentTime();
		x.mouseDown({juce::Desktop::getInstance().getMainMouseSource(), c, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, &x, &x, t, c, t, 1, false});
		esperar();
	};
	const auto elegir = [&](const juce::String& n) {
		const auto& it = v.menu.items();
		for(int i = 0; i < int(it.size()); ++i)
			if(it[size_t(i)].texto == n)
			{
				clic(v.menu, v.menu.lugar(i).getCentre());
				esperar();
				return true;
			}
		return false;
	};
	const auto escribir = [&](const C& c, const juce::String& cual, const juce::String& s) {
		derecho(d, d.donde(c));
		const bool hay = elegir("Enter " + cual) && v.valor.isVisible();
		v.valor.setText(s, false);
		v.valor.onReturnKey();
		esperar();
		return hay && !v.valor.isVisible();
	};
	derecho(d, d.donde(baja));
	probar("el menu del punto", v.menu.isVisible() && v.menu.items().size() == 2 && v.menu.items()[0].texto == "Enter threshold" && v.menu.items()[1].texto == "Enter ratio" && cerca(vale(Media, UmbralBaja), -25));
	foto(v, fotos.getChildFile("compresor-menu.png"), 1.5f);
	elegir("Enter threshold");
	foto(v, fotos.getChildFile("compresor-valor.png"), 1.5f);
	v.valor.onEscapeKey();
	bool escribe = escribir(baja, "threshold", "-18.5") && cerca(vale(Media, UmbralBaja), -18.5f, .06f);
	escribe &= escribir(baja, "ratio", "4:1") && cerca(vale(Media, RazonBaja), 75, .5f);
	escribe &= escribir(baja, "ratio", "2") && cerca(vale(Media, RazonBaja), 50, .7f);
	escribe &= escribir(baja, "ratio", "inf") && vale(Media, RazonBaja) > 95;
	escribe &= escribir(sube, "threshold", "-30") && cerca(vale(Media, UmbralSube), -30, .06f);
	probar("escribir umbral y razon: " + d.lee(baja) + ", " + d.lee(sube), escribe);
	probar("y un umbral escrito tampoco cruza al otro", escribir(baja, "threshold", "-55") && cerca(vale(Media, UmbralBaja), -28, .06f));

	// Con el DAW, las opciones de cada valor
	DawFalso daw;
	v.setHostContext(&daw);
	derecho(d, d.donde(baja));
	const bool cuatro = v.menu.items().size() == 4 && v.menu.items()[2].texto == "Threshold automation" && v.menu.items()[3].texto == "Ratio automation";
	elegir("Ratio automation");
	const bool suyo = v.menu.isVisible() && daw.pedido == ef.puntos[Media][RazonBaja] && v.menu.items()[0].texto == "Edit events";
	foto(v, fotos.getChildFile("compresor-daw.png"), 1.5f);
	elegir("Create automation clip");
	probar("el menu del DAW, para el umbral y para la razon", cuatro && suyo && daw.clips == 1);
	v.setHostContext(nullptr);
	v.menu.cerrar();

	// El Limiter: la raya del techo
	auto& li = v.modulos.modulos[3]->dinamica;
	const C techo{Sola, false, true};
	arrastrar(li, li.donde(techo), li.donde(techo) + juce::Point<float>(0, 146 / 76.f * 6));
	const auto bajo = v.modulos.modulos[3]->compresor[Techo]->texto();
	derecho(li, li.donde(techo));
	const bool menu = v.menu.items().size() == 1 && elegir("Enter value");
	v.valor.setText("-3", false);
	v.valor.onReturnKey();
	esperar();
	probar("el techo se arrastra y se escribe: " + bajo + ", " + v.modulos.modulos[3]->compresor[Techo]->texto(), bajo == "-12.0 dB" && menu && v.modulos.modulos[3]->compresor[Techo]->texto() == "-3.0 dB");
	auto& gana = *v.modulos.modulos[3]->compresor[Ganancia];
	auto& soltar = *v.modulos.modulos[3]->compresor[Suelta];
	gana.fijar(0); soltar.fijar(0);
	const auto g0 = gana.texto(), s0 = soltar.texto();
	gana.fijar(100); soltar.fijar(100);
	probar("Gain va de " + g0 + " a " + gana.texto() + ", y Release de " + s0 + " a " + soltar.texto(), g0 == "-24.0 dB" && gana.texto() == "+24.0 dB" && s0 == "1.0 ms" && soltar.texto() == "1000 ms");

	// Se modulan las perillas, no los puntos. Mover el módulo y guardar llevan todo.
	probar("las perillas se modulan y los puntos no", p.acepta(mod::Lfo1, "fx1_p10") && p.acepta(mod::Lfo1, "fx1_p1") && !p.acepta(mod::Lfo1, "fx1_mid_dt") && !p.acepta(mod::Lfo1, "fx1_comp"));
	const float razon = vale(Media, RazonBaja), umbral = vale(Media, UmbralBaja);
	p.moverEfecto(0, 2);
	const bool viaja = cerca(p.efecto[2].puntos[Media][RazonBaja]->get(), razon) && cerca(p.efecto[2].puntos[Media][UmbralBaja]->get(), umbral) && p.efecto[2].modo->getIndex() == 0 && p.efecto[0].modo->getIndex() == 1;
	juce::MemoryBlock g, h;
	p.getStateInformation(g);
	Procesador q;
	q.setStateInformation(g.getData(), int(g.getSize()));
	q.getStateInformation(h);
	probar("mover el modulo lleva sus puntos, y guardar tambien", viaja && g == h && q.efecto[3].modo->getIndex() == 3 && cerca(q.efecto[2].puntos[Media][RazonBaja]->get(), razon));
	p.ponerEfecto(2, fx::Vacio);
	p.ponerEfecto(2, fx::Compressor);
	probar("uno nuevo empieza de cero", cerca(p.efecto[2].puntos[Media][UmbralBaja]->get(), -25));
}

void mandos(const juce::File& syx, const juce::File& fotos)
{
	std::printf("\nClic derecho en las perillas\n");
	Procesador p;
	p.abrirCartucho(0, syx);
	Ventana v(p);
	v.addToDesktop(0);
	v.setVisible(true);
	esperar(100);
	const auto derecho = [&](Mando& m) {
		const auto t = juce::Time::getCurrentTime();
		const auto c = m.getLocalBounds().toFloat().getCentre();
		m.mouseDown({juce::Desktop::getInstance().getMainMouseSource(), c, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, &m, &m, t, c, t, 1, false});
		esperar();
	};
	{	// Control: diez veces más lento
		constexpr int Boton = juce::ModifierKeys::leftButtonModifier, Lento = Boton | juce::ModifierKeys::ctrlModifier;
		const auto en = [](Mando& m, float y, int mods) {
			const auto t = juce::Time::getCurrentTime();
			return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {20, y}, juce::ModifierKeys(mods), 0, 0, 0, 0, 0, &m, &m, t, {20, 300}, t, 1, true);
		};
		const auto vale = [](Mando& m) { return m.parametro().convertFrom0to1(m.parametro().getValue()); };
		const auto pone = [](Mando& m, float x) { m.parametro().setValueNotifyingHost(m.parametro().convertTo0to1(x)); esperar(); };
		auto& pan = v.a.pan;	// 200 en 150 píxeles
		pone(pan, 0);
		pan.mouseDown(en(pan, 300, Boton));
		pan.mouseDrag(en(pan, 285, Boton));
		const float rapido = vale(pan);
		pan.mouseDrag(en(pan, 285, Lento));	// apretarlo sin moverse
		const float igual = vale(pan);
		pan.mouseDrag(en(pan, 270, Lento));
		const float lento = vale(pan);
		pan.mouseDrag(en(pan, 255, Boton));
		const float sigue = vale(pan);
		pan.mouseDrag(en(pan, -900, Boton));
		const float tope = vale(pan);
		pan.mouseDrag(en(pan, -885, Boton));
		const float baja = vale(pan);
		pan.mouseUp(en(pan, -885, Boton));
		std::printf("       Pan: 15 pixeles %.1f; con Control %.1f; sin Control %.1f; tope %.0f, y 15 para abajo %.0f\n", rapido, lento, sigue, tope, baja);
		probar("con Control la perilla va diez veces mas lento, sin saltos al apretarlo", std::abs(rapido - 20) < .01f && igual == rapido && std::abs(lento - 22) < .01f && std::abs(sigue - 42) < .01f);
		probar("pasarse del tope no se acumula", tope == 100 && baja == 80);
		pone(pan, 0);
		pone(v.out, 0);
		v.out.mouseDown(en(v.out, 300, Lento));
		v.out.mouseDrag(en(v.out, 297, Lento));
		const float fino = vale(v.out);
		v.out.mouseUp(en(v.out, 297, Lento));
		probar("Out, con Control, va de a decimas", std::abs(fino - .1f) < .001f);
		pone(v.out, 0);
		bool enteros = true, flecha = true;
		int cuantos = 0;
		recorrer(v, [&](Mando& m) {
			flecha &= m.getMouseCursor() == juce::MouseCursor(juce::MouseCursor::NormalCursor);
			++cuantos;
			if(m.parametro().getNormalisableRange().interval != 1)
				return;
			const float antes = vale(m);
			m.mouseDown(en(m, 300, Lento));
			for(int i = 1; i < 60; ++i)
			{
				m.mouseDrag(en(m, 300.f - float(i), Lento));
				enteros &= vale(m) == std::round(vale(m));
			}
			m.mouseUp(en(m, 241, Lento));
			m.parametro().setValueNotifyingHost(m.parametro().convertTo0to1(antes));
		});
		esperar();
		probar("los que van de a uno siguen en enteros, y la flechita no cambia sobre ninguno", enteros && flecha && cuantos > 20);
	}
	const auto elegir = [&](const juce::String& n) {
		const auto& it = v.menu.items();
		for(int i = 0; i < int(it.size()); ++i)
			if(it[size_t(i)].texto == n)
			{
				clic(v.menu, v.menu.lugar(i).getCentre());
				esperar();
				return true;
			}
		return false;
	};
	const auto poner = [&](Mando& m, const juce::String& s) {
		derecho(m);
		elegir("Enter value");
		v.valor.setText(s, false);
		v.valor.onReturnKey();
		esperar();
		return m.texto();
	};

	// ---- Sin DAW
	auto& vol = v.a.vol;
	const auto antes = vol.texto();
	derecho(vol);
	probar("el menu abre y no mueve la perilla", v.menu.isVisible() && v.menu.items().size() == 1 && v.menu.items()[0].texto == "Enter value" && vol.texto() == antes);
	elegir("Enter value");
	probar("Enter value muestra el valor, listo para escribir encima", v.valor.isVisible() && !v.menu.isVisible() && v.valor.getText() == antes && v.valor.getHighlightedText() == antes && v.valor.hasKeyboardFocus(true));
	foto(v, fotos.getChildFile("mando-valor.png"), 1.5f);
	v.valor.setText("37", false);
	v.valor.onReturnKey();
	probar("Enter lo pone y cierra: " + vol.texto(), vol.texto().contains("37") && !v.valor.isVisible() && std::abs(p.lado[0].vol->get() - 37) < .02f);
	clic(v.atras);
	probar("y se deshace de una vez", vol.texto() == antes);
	derecho(vol);
	elegir("Enter value");
	v.valor.setText("12", false);
	v.valor.onEscapeKey();
	const bool escape = !v.valor.isVisible() && vol.texto() == antes;
	derecho(vol);
	elegir("Enter value");
	v.valor.setText("cualquiera", false);
	v.valor.onReturnKey();
	const bool sigue = v.valor.isVisible() && vol.texto() == antes;
	v.pestana(Ventana::Effects);
	probar("Escape no cambia nada; lo que no se entiende deja el campo abierto, y cambiar de pestana lo cierra", escape && sigue && !v.valor.isVisible());
	v.pestana(Ventana::Main);
	const auto pan = poner(v.a.pan, "L 30"), pan2 = poner(v.a.pan, "-45"), pan3 = poner(v.a.pan, "20 r"), pan4 = poner(v.a.pan, "0");
	probar("Pan: " + pan + ", " + pan2 + ", " + pan3 + ", " + pan4, pan == "L 30" && pan2 == "L 45" && pan3 == "R 20" && pan4 == "Center" && p.lado[0].pan->get() == 0);
	const auto o1 = poner(v.out, "-6"), o2 = poner(v.out, "-inf"), o3 = poner(v.out, "2,5 dB"), o4 = poner(v.out, "99");
	probar("Out: " + o1 + ", " + o2 + ", " + o3 + ", " + o4, o1.contains("6 dB") && o2.contains("inf") && o3 == "+2.5 dB" && o4 == "+6 dB");
	poner(v.out, "0");

	// ---- Efectos: con unidades
	p.ponerEfecto(0, fx::Filter);
	p.ponerEfecto(1, fx::Delay);
	p.ponerEfecto(2, fx::Phaser);
	p.ponerEfecto(3, fx::Flanger);
	v.pestana(Ventana::Effects);
	esperar();
	const auto ef = [&](int m, int k) -> Mando& { return *v.modulos.modulos[size_t(m)]->perillas[size_t(k)]; };
	const auto c1 = poner(ef(0, 0), "500"), c2 = poner(ef(0, 0), "1.2k"), c3 = poner(ef(0, 0), "3"), c4 = poner(ef(0, 0), "440 hz");
	probar("Cutoff: " + c1 + ", " + c2 + ", " + c3 + ", " + c4, c1 == "500 Hz" && c2 == "1.2 kHz" && c3 == "3.0 kHz" && c4 == "440 Hz");
	const auto t1 = poner(ef(1, 0), "375"), t2 = poner(ef(1, 0), "1.5 s"), t3 = poner(ef(1, 0), "9999");
	probar("Time: " + t1 + ", " + t2 + ", " + t3, t1 == "375 ms" && t2 == "1500 ms" && t3 == "2000 ms");
	const auto f1 = poner(ef(2, 3), "-40"), f2 = poner(ef(3, 3), "-75 %"), f3 = poner(ef(3, 3), "25");
	probar("Feedback negativo: " + f1 + ", " + f2 + ", " + f3, f1 == "-40 %" && f2 == "-75 %" && f3 == "+25 %");
	poner(ef(3, 3), "-60");
	esperar(100);
	foto(v, fotos.getChildFile("feedback-negativo.png"), 1.5f);

	// ---- Con el menú del DAW
	DawFalso daw;
	v.setHostContext(&daw);
	auto& corte = ef(0, 0);
	derecho(corte);
	const auto& it = v.menu.items();
	probar("con un DAW se suman sus opciones, para esa perilla", daw.pedido == &corte.parametro() && it.size() == 5 && it[1].texto == "Edit events" && it[1].raya && it[2].texto == "Create automation clip" && it[3].apagado && it[4].texto == "Controller: None" && it[4].marcado);
	foto(v, fotos.getChildFile("mando-menu.png"), 1.5f);
	clic(v.menu, v.menu.lugar(3).getCentre());
	const bool apagada = v.menu.isVisible();
	elegir("Create automation clip");
	probar("elegir una la hace, una sola vez; una apagada no hace nada", apagada && daw.clips == 1 && daw.eventos == 0 && !v.menu.isVisible());
	daw.nada = true;
	derecho(corte);
	probar("si el DAW no da opciones, queda la entrada a su propio menu", v.menu.items().size() == 2 && v.menu.items()[1].texto == "Automation");
	v.menu.cerrar();
	v.setHostContext(nullptr);

	compresor(syx, fotos);

	// ---- Todas: lo que muestra cada una, escrito, vuelve al mismo lugar
	int cuantas = 0;
	juce::StringArray mal;
	double peor = 0;
	for(const auto t : {Ventana::Main, Ventana::Edit, Ventana::Effects})
	{
		v.pestana(t);
		if(t == Ventana::Effects)
			p.ponerEfecto(1, fx::Compressor);
		recorrer(v.todo, [&](Mando& m) {
			if(!m.isShowing() || !m.seEscribe())
				return;
			++cuantas;
			const auto& r = m.parametro().getNormalisableRange();
			const float inicio = m.parametro().convertFrom0to1(m.parametro().getValue());
			for(const float x : {0.f, .31f, .77f, 1.f})
			{
				m.fijar(r.convertFrom0to1(x));
				const auto texto = m.texto();
				m.fijar(r.convertFrom0to1(.5f));
				const auto t0 = juce::Time::getMillisecondCounterHiRes();
				const auto q = m.leer(texto);
				peor = std::max(peor, juce::Time::getMillisecondCounterHiRes() - t0);
				if(q)
					m.fijar(*q);
				if(!q || m.texto() != texto)
					mal.add(m.getTitle() + " " + texto + " -> " + m.texto());
			}
			m.fijar(inicio);
		});
	}
	probar(juce::String(cuantas) + " perillas leen lo que muestran " + mal.joinIntoString("; "), cuantas > 60 && mal.isEmpty());
	probar("leer tarda " + juce::String(peor, 0) + " ms como mucho", peor < 150);

	// ---- El Filter avisa cuando hay uno por nota
	{
		Procesador q;
		Ventana w(q);
		q.setPlayConfigDetails(0, 2, 48000, 512);
		q.prepareToPlay(48000, 512);
		const auto sonar = [&] {
			juce::AudioBuffer<float> b(2, 512);
			juce::MidiBuffer m;
			for(int i = 0; i < 20; ++i)
				q.processBlock(b, m);
			esperar(100);
		};
		q.ponerEfecto(0, fx::Filter);
		w.pestana(Ventana::Effects);
		Modulacion mo;
		mo.filas = {{mod::Env1, "fx1_p1", .3f, false, false}};
		sonar();
		const bool antes = q.filtraNotas(0);
		q.modulacion(mo);
		sonar();
		const bool con = q.filtraNotas(0);
		foto(w, fotos.getChildFile("filtro-por-nota.png"), 1.5f);
		q.ponerEfecto(1, fx::Eq);
		q.moverEfecto(0, 1);
		sonar();
		const bool atras = q.filtraNotas(1) || q.filtraNotas(0);
		q.moverEfecto(1, 0);
		sonar();
		const bool vuelve = q.filtraNotas(0);
		q.efectos->setValueNotifyingHost(0);
		sonar();
		probar("un filtro por nota: con una envolvente y primero en la fila; detras de otro efecto, o con todo apagado, no", !antes && con && !atras && vuelve && !q.filtraNotas(0));
	}
}
