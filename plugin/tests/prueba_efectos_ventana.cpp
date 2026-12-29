// La pestaña Effects: que se vea bien, que cada control haga lo suyo y que guarde.
// Licencia: GPL v3.
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

bool sinPisarse(juce::Component& c);	// prueba_ventana.cpp

static juce::MemoryBlock estado(Procesador& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }
static float pico(Procesador& p, int bloques)
{
	juce::AudioBuffer<float> b(2, 512);
	float m = 0;
	for(int i = 0; i < bloques; ++i)
	{
		juce::MidiBuffer midi;
		if(i == 0)
			midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(110)), 0);
		if(i == 4)
			midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
		p.processBlock(b, midi);
		if(i > 200)	// dos segundos después de soltar la nota
			m = std::max(m, b.getMagnitude(0, 512));
	}
	return m;
}

void efectos(const juce::File& syx, const juce::File& fotos)
{
	Procesador p;
	p.abrirCartucho(0, syx); p.abrirCartucho(1, syx);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*e);
	auto& m = v.modulos.modulos;
	v.pestana(Ventana::Effects);
	probar("la pestana Effects muestra los modulos, sin teclado", v.modulos.isVisible() && v.efectos.getToggleState() && !v.teclado.isVisible() && !v.editar.isVisible());
	bool vacios = true;
	for(auto& x : m)
		vacios &= x->tipo() == fx::Vacio && x->vacio.isVisible() && !x->grafico.isVisible() && !x->on.isVisible();
	probar("una instancia nueva tiene los seis vacios", vacios);
	foto(v, fotos.getChildFile("effects-vacia.png"));

	// La lista: un clic la abre, elegir pone el efecto, y se deshace en un solo paso
	m[0]->vacio.onClick();
	probar("Choose effect abre la lista, que muestra solo los que andan", m[0]->lista.isVisible() && !m[0]->vacio.isVisible() && m[0]->vistaLista.getViewPositionY() == 0);
	foto(v, fotos.getChildFile("effects-lista.png"));
	m[1]->vacio.onClick();
	probar("abrir otra lista cierra la primera", !m[0]->lista.isVisible() && m[1]->lista.isVisible());
	m[1]->lista.alElegir(8);	// Delay: Chorus, Phaser, Flanger, Tremolo, Drive, EQ, Compressor, Filter, Delay, Reverb, Crush y la vacía
	probar("elegir un efecto lo pone, con sus perillas como vienen", m[1]->tipo() == fx::Delay && !m[1]->lista.isVisible() && std::abs(p.efecto[1].p[0]->get() - fx::ficha(fx::Delay).p[0].inicial) < 1e-3f);
	{	// Time: la rueda y Shift, de a 1 ms
		auto& t = *m[1]->perillas[0];
		const auto con = [&t](float y, int mods) {
			const auto ahora = juce::Time::getCurrentTime();
			return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {40, y}, juce::ModifierKeys(mods), 0, 0, 0, 0, 0, &t, &t, ahora, {40, 60}, ahora, 1, true);
		};
		const auto dice = [&t] { esperar(); return t.texto(); };
		const auto sale = dice();
		t.mouseWheelMove(con(60, 0), {0, .2344f, false, false, false});
		const auto rueda = dice();
		constexpr int Boton = juce::ModifierKeys::leftButtonModifier, Fino = Boton | juce::ModifierKeys::shiftModifier;
		t.mouseDown(con(60, Fino)); t.mouseDrag(con(53, Fino));
		const auto fino = dice();
		t.mouseDrag(con(53, Boton));	// soltar Shift sin moverse
		const auto suelta = dice();
		t.mouseDrag(con(-200, Boton)); t.mouseUp(con(-200, Boton));
		const auto tope = dice();
		std::printf("       Time: %s, rueda %s, Shift y 7 pixeles %s, sin Shift %s, tope %s\n", sale.toRawUTF8(), rueda.toRawUTF8(), fino.toRawUTF8(), suelta.toRawUTF8(), tope.toRawUTF8());
		probar("Time va de a 1 ms con la rueda y con Shift", sale == "370 ms" && rueda == "371 ms" && fino == "378 ms" && suelta == fino && tope == "2000 ms");
		p.deshacer(); p.deshacer();
	}
	p.deshacer();
	probar("y se deshace en un solo paso", m[1]->tipo() == fx::Vacio && m[1]->vacio.isVisible());
	p.rehacer();

	// Las flechas: recorren la lista en orden
	m[0]->vacio.onClick();
	m[0]->lista.alElegir(0);
	m[0]->despues.onClick();
	m[0]->despues.onClick();
	const bool flanger = m[0]->tipo() == fx::Flanger;
	m[0]->despues.onClick();
	m[0]->despues.onClick();
	const bool salta = flanger && m[0]->tipo() == fx::Drive;
	m[0]->antes.onClick();
	m[0]->antes.onClick();
	m[0]->antes.onClick();
	m[0]->antes.onClick();
	probar("las flechas recorren los efectos en orden", salta && m[0]->tipo() == fx::Chorus);
	m[2]->vacio.onClick();
	m[2]->lista.alElegir(9);	// Reverb
	m[1]->lados[2]->onClick();
	m[2]->lados[0]->onClick();
	probar("los botones de lado", p.efecto[1].de->getIndex() == fx::SoloB && p.efecto[2].de->getIndex() == fx::SoloA && m[2]->lados[0]->getToggleState());
	bool pisan = sinPisarse(v.modulos);
	for(auto& x : m)
		pisan &= sinPisarse(*x);
	probar("nada se pisa ni se sale", pisan);
	foto(v, fotos.getChildFile("effects.png"));
	foto(v, fotos.getChildFile("effects-doble.png"), 2);

	// Tempo sync: la primera perilla pasa a ser la división
	m[1]->sync.onClick();
	probar("Tempo sync cambia Time por la division", p.efecto[1].sync->get() && m[1]->compas.isVisible() && !m[1]->perillas[0]->isVisible());
	m[2]->on.onClick();
	probar("On apaga el modulo", !p.efecto[2].on->get() && !m[2]->on.getToggleState());
	pisan = true;
	for(auto& x : m)
		pisan &= sinPisarse(*x);
	probar("con sync y apagado tampoco se pisa nada", pisan);
	foto(v, fotos.getChildFile("effects-sync.png"));
	v.setSize(744, 744 * 790 / 1240);
	foto(v, fotos.getChildFile("effects-chica.png"));
	v.setSize(1240, 790);

	// Los otros cuatro: que se vean bien y que nada se pise
	{
		Procesador o;
		std::unique_ptr<juce::AudioProcessorEditor> eo(o.createEditor());
		auto& vo = dynamic_cast<Ventana&>(*eo);
		vo.pestana(Ventana::Effects);
		const int tipos[] = {fx::Phaser, fx::Tremolo, fx::Eq, fx::Crush, fx::Flanger, fx::Eq};
		for(int i = 0; i < fx::Lugares; ++i)
			o.ponerEfecto(i, tipos[i]);
		o.efecto[0].de->setValueNotifyingHost(0);
		o.efecto[3].de->setValueNotifyingHost(1);
		o.efecto[1].p[2]->setValueNotifyingHost(.6f);	// Shape entre Saw y Sqr
		bool bien = true;
		for(int i = 0; i < fx::Lugares; ++i)
		{
			auto& x = *vo.modulos.modulos[size_t(i)];
			bien &= sinPisarse(x) && x.tipo() == tipos[i] && x.grafico.isVisible();
		}
		const int chicas = int(vo.modulos.modulos[3]->perillas[3]->isVisible()) + int(vo.modulos.modulos[3]->perillas[4]->isVisible());
		probar("Phaser, Tremolo, EQ y Crush se muestran sin pisarse; Crush con una perilla chica menos", bien && chicas == 1);
		auto& ph = *vo.modulos.modulos[0];
		bool cuatro = ph.perillas[5]->isVisible() && o.efecto[0].p[5]->get() == 50 && !vo.modulos.modulos[1]->perillas[5]->isVisible();
		for(int k = 3; k < 6; ++k)
			cuatro &= ph.perillas[size_t(k)]->getX() >= ph.perillas[size_t(k - 1)]->getX() + 60;
		probar("el Phaser tiene cuatro chicas en fila, con Stereo; los demas no la muestran", cuatro);
		auto &fl = *vo.modulos.modulos[4], &eq = *vo.modulos.modulos[2];
		probar("el Flanger tiene Tempo sync y Stereo; Mid Q esta entre Mid Freq y Level", fl.sync.isVisible() && fl.perillas[5]->isVisible() && eq.perillas[3]->getX() < eq.perillas[5]->getX() && eq.perillas[5]->getX() < eq.perillas[4]->getX() && eq.perillas[5]->texto() == "1.00");
		o.efecto[2].p[2]->setValueNotifyingHost(.9f);
		o.efecto[2].p[5]->setValueNotifyingHost(.75f);
		vo.modulos.correr(2);
		esperar(700);
		foto(vo, fotos.getChildFile("effects-flanger.png"), 1.5f);
		vo.modulos.correr(0);
		esperar(700);
		foto(vo, fotos.getChildFile("effects-2.png"));
		foto(vo, fotos.getChildFile("effects-2-doble.png"), 2);
	}

	// Low Cut en Chorus, Delay y Reverb: la cuarta chica, en Off
	{
		Procesador o;
		std::unique_ptr<juce::AudioProcessorEditor> eo(o.createEditor());
		auto& vo = dynamic_cast<Ventana&>(*eo);
		vo.pestana(Ventana::Effects);
		const int tipos[] = {fx::Chorus, fx::Reverb, fx::Delay};
		for(int i = 0; i < fx::Lugares; ++i)
			o.ponerEfecto(i, tipos[i % 3]);
		bool bien = true;
		for(int i = 0; i < 3; ++i)
		{
			auto& x = *vo.modulos.modulos[size_t(i)];
			bien &= sinPisarse(x) && x.perillas[5]->isVisible() && x.perillas[5]->texto() == "Off" && x.perillas[5]->getX() >= x.perillas[4]->getX() + 60
				&& o.acepta(mod::Lfo1, "fx" + juce::String(i + 1) + "_p6");
		}
		probar("Chorus, Reverb y Delay tienen Low Cut, en Off, sin pisarse, y se puede modular", bien);
		probar("un efecto nuevo arranca en 1/8 con puntillo", o.efecto[0].div->getCurrentChoiceName() == "1/8." && o.efecto[2].div->getCurrentChoiceName() == "1/8.");
		o.efecto[0].sync->setValueNotifyingHost(1);
		o.efecto[0].p[5]->setValueNotifyingHost(.65f);
		o.efecto[1].p[5]->setValueNotifyingHost(.65f);
		Modulacion mo;
		mo.filas = {{mod::Lfo1, "fx2_p6", .3f, true, false}};
		o.modulacion(mo);
		vo.modulos.correr(0);
		esperar(700);
		foto(vo, fotos.getChildFile("effects-lowcut.png"), 1.5f);
	}

	// Drive y Filter: el Type se elige con flechas o de una lista, no con una perilla
	{
		Procesador o;
		std::unique_ptr<juce::AudioProcessorEditor> eo(o.createEditor());
		auto& vo = dynamic_cast<Ventana&>(*eo);
		vo.pestana(Ventana::Effects);
		const int tipos[] = {fx::Drive, fx::Filter, fx::Drive, fx::Filter, fx::Drive, fx::Filter};
		for(int i = 0; i < fx::Lugares; ++i)
			o.ponerEfecto(i, tipos[i]);
		o.efecto[1].de->setValueNotifyingHost(0);
		o.efecto[3].de->setValueNotifyingHost(1);
		auto& d = *vo.modulos.modulos[0];
		auto& f = *vo.modulos.modulos[1];
		bool bien = true;
		for(auto& x : vo.modulos.modulos)
			bien &= sinPisarse(*x) && x->grafico.isVisible() && x->tipoBoton.isVisible() && x->tipoAntes.isVisible() && !x->perillas[2]->isVisible()
					&& !x->sync.isVisible() && x->perillas[3]->isVisible() && x->perillas[4]->isVisible();
		probar("Drive y Filter muestran el Type entre flechas, sin su perilla", bien && d.tipoBoton.getButtonText() == "Soft" && f.tipoBoton.getButtonText() == "LP 12 dB");
		d.tipoDespues.onClick();
		d.tipoDespues.onClick();
		const bool adelante = d.tipoBoton.getButtonText() == "Hard";
		d.tipoAntes.onClick();
		d.tipoAntes.onClick();
		d.tipoAntes.onClick();
		probar("las flechas del Type pasan de uno a otro, y dan la vuelta", adelante && d.tipoBoton.getButtonText() == "Digital");
		o.ponerEfecto(2, fx::Drive);	// vuelve a Soft
		o.efecto[2].p[1]->setValueNotifyingHost(.5f);
		o.efecto[0].p[0]->setValueNotifyingHost(1);
		o.efecto[3].p[0]->setValueNotifyingHost(.45f);
		o.efecto[3].p[1]->setValueNotifyingHost(.9f);
		foto(vo, fotos.getChildFile("effects-3.png"));
		foto(vo, fotos.getChildFile("effects-3-doble.png"), 2);
		f.tipoBoton.onClick();
		const bool abre = f.lista.isVisible() && f.lista.items().size() == 13 && f.lista.items()[9].texto == "BP 24 dB" && !f.grafico.isVisible() && f.lista.items()[0].elegido;
		foto(vo, fotos.getChildFile("effects-3-tipos.png"));
		d.tipoBoton.onClick();
		const bool una = !f.lista.isVisible() && d.lista.isVisible();
		d.lista.alElegir(9);
		probar("el nombre abre la lista de los doce, de a una, y elegir pone ese tipo", abre && una && !d.lista.isVisible() && d.tipoBoton.getButtonText() == "West Coast"
			   && fx::opcion(o.efecto[0].p[2]->get(), 12) == 9);
		o.deshacer();
		probar("y se deshace en un solo paso", d.tipoBoton.getButtonText() == "Digital");
		f.nombre.onClick();
		f.abrir(false);
		probar("con la lista cerrada vuelve el dibujo", f.grafico.isVisible() && sinPisarse(f));
	}

	// Que suene: la reverb sigue después de soltar la nota
	p.prepareToPlay(48000, 512);
	const float sin = pico(p, 250);
	p.efecto[2].p[0]->setValueNotifyingHost(1);	// Decay al máximo
	m[2]->on.onClick();
	const float con = pico(p, 250);
	std::printf("       despues de soltar la nota: %.4f sin la reverb, %.4f con ella\n", sin, con);
	probar("la reverb se escucha, y la cola avisada al DAW crece", con > sin * 2 && p.getTailLengthSeconds() > 10.5);

	// Guardar y reabrir, y un proyecto de antes de los efectos
	const auto g = estado(p);
	Procesador q;
	q.setStateInformation(g.getData(), int(g.getSize()));
	bool igual = true;
	for(int i = 0; i < fx::Lugares; ++i)
	{
		igual &= q.efecto[i].tipo->getIndex() == p.efecto[i].tipo->getIndex() && q.efecto[i].de->getIndex() == p.efecto[i].de->getIndex() && q.efecto[i].sync->get() == p.efecto[i].sync->get();
		for(int k = 0; k < fx::Perillas; ++k)
			igual &= q.efecto[i].p[size_t(k)]->get() == p.efecto[i].p[size_t(k)]->get();
	}
	probar("guardar y reabrir deja los efectos como estaban", igual && estado(q) == g);
	juce::MemoryInputStream lee(g, false);
	juce::MemoryBlock viejo;
	{
		juce::MemoryOutputStream s(viejo, false);
		char marca[4];
		lee.read(marca, 4);
		s.write(marca, 4);
		const int n = lee.readInt();
		std::vector<std::pair<juce::String, float>> quedan;
		for(int i = 0; i < n; ++i)
		{
			const auto id = lee.readString();
			const float x = lee.readFloat();
			if(!id.startsWith("fx"))
				quedan.push_back({id, x});
		}
		s.writeInt(int(quedan.size()));
		for(const auto& [id, x] : quedan)
		{
			s.writeString(id);
			s.writeFloat(x);
		}
		s.writeFromInputStream(lee, -1);
	}
	Procesador r;
	r.efecto[0].tipo->setValueNotifyingHost(r.efecto[0].tipo->convertTo0to1(fx::Reverb));	// lo que tenía antes no queda
	r.setStateInformation(viejo.getData(), int(viejo.getSize()));
	bool limpios = true;
	for(auto& x : r.efecto)
		limpios &= x.tipo->getIndex() == fx::Vacio;
	probar("un proyecto de antes de los efectos abre con los seis vacios", limpios && r.lado[0].vol->get() == p.lado[0].vol->get());

	// Uno de antes del Stereo del Phaser: sin fx1_p6, suena como sonaba
	{
		Procesador de, a;
		de.ponerEfecto(0, fx::Phaser);
		a.ponerEfecto(0, fx::Phaser);
		const auto todo = estado(de);
		juce::MemoryInputStream l(todo, false);
		juce::MemoryBlock sin;
		{
			juce::MemoryOutputStream s(sin, false);
			char marca[4];
			l.read(marca, 4);
			s.write(marca, 4);
			const int n = l.readInt();
			s.writeInt(n - fx::Lugares);
			for(int i = 0; i < n; ++i)
			{
				const auto id = l.readString();
				const float x = l.readFloat();
				if(!id.endsWith("_p6"))
				{
					s.writeString(id);
					s.writeFloat(x);
				}
			}
			s.writeFromInputStream(l, -1);
		}
		a.setStateInformation(sin.getData(), int(sin.getSize()));
		std::printf("       Phaser sin fx1_p6: tipo %d, Stereo %.6f, Depth %.6f; el nuevo, Stereo %.6f\n", a.efecto[0].tipo->getIndex(), a.efecto[0].p[5]->get(), a.efecto[0].p[2]->get(), de.efecto[0].p[5]->get());
		probar("un Phaser guardado antes abre con Stereo en 0; uno nuevo, en 50", a.efecto[0].tipo->getIndex() == fx::Phaser && a.efecto[0].p[5]->get() == 0 && std::abs(a.efecto[0].p[2]->get() - 60) < 1e-3f && de.efecto[0].p[5]->get() == 50);
	}

	// La ventana se cierra y se abre: sigue en Effects
	e.reset();
	e.reset(p.createEditor());
	auto& w = dynamic_cast<Ventana&>(*e);
	probar("al reabrir la ventana sigue en Effects", w.enCual() == Ventana::Effects && w.modulos.isVisible() && w.modulos.modulos[1]->compas.isVisible());
	w.biblioteca(panel::Biblioteca::A);
	probar("la biblioteca tapa los modulos y muestra el teclado", !w.modulos.isVisible() && w.teclado.isVisible());
	w.cerrarBiblioteca();
	probar("y al cerrarla vuelve a Effects", w.modulos.isVisible() && !w.teclado.isVisible());
}
