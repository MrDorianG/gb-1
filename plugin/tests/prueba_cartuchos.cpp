// Tus cartuchos: crearlos, guardar voces en ellos, y la biblioteca que lleva a eso
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

static std::optional<Banco> leer(const juce::File& f)
{
	juce::MemoryBlock d;
	if(!f.loadFileAsData(d))
		return {};
	return leerBanco(static_cast<const uint8_t*>(d.getData()), d.getSize());
}

static void procesador(const juce::File& carpeta, const juce::File& bajado)
{
	Procesador p;
	p.abrirCartucho(0, bajado);	// la carpeta de los cartuchos pasa a ser la de prueba
	probar("los cartuchos nuevos van a la carpeta del ultimo abierto", Procesador::carpetaCartuchos() == carpeta);

	const auto a = p.crearCartucho(""), b = p.crearCartucho(""), c = p.crearCartucho("my cartridge");
	probar("nombre vacio da My cartridge, y repetido _1, _2", a.getFileName() == "My cartridge.syx" && b.getFileName() == "My cartridge_1.syx"
		   && c.getFileName() == "my cartridge_2.syx" && a.existsAsFile() && Procesador::esMio(a) && Procesador::esMio(c));
	const auto raro = p.crearCartucho("a/b:c");
	probar("un nombre con letras raras se limpia", raro.existsAsFile() && raro.getParentDirectory() == carpeta && leer(raro).has_value());

	const auto banco = leer(a);
	bool iniciales = banco.has_value() && a.getSize() == 4104;
	for(int i = 0; banco && i < 32; ++i)
		iniciales &= (*banco)[size_t(i)].nombre() == "INIT VOICE";
	probar("el cartucho nuevo tiene 32 INIT VOICE", iniciales);

	// Una voz de Dexed, cambiada, al lugar 3 (el cuarto)
	p.elegir(0, 5);
	auto& alg = p.control(0, 134);	// otro algoritmo
	alg.setValueNotifyingHost(alg.convertTo0to1(float((alg.leer() + 7) % 32)));
	const auto voz = p.voz(0);
	const bool bien = p.guardarEnCartucho(0, a, 3, "Gary Bell");
	const auto d = leer(a);
	bool resto = d.has_value();
	for(int i = 0; d && i < 32; ++i)
		resto &= i == 3 || (*d)[size_t(i)] == (*banco)[size_t(i)];
	const auto x = p.info(0);
	probar("guardar en el lugar 4: la voz y el nombre quedan ahi, lo demas igual, con copia .bak",
		   bien && d && (*d)[3].nombre() == "Gary Bell " && (*d)[3].p[134] == voz.p[134] && resto && a.withFileExtension("syx.bak").existsAsFile());
	probar("y el lado queda en ese cartucho y ese lugar, sin edited", x.cartucho == "My cartridge" && x.elegido == 3 && !x.editada && x.nombre == "Gary Bell");

	{	// un operador apagado: el cartucho no tiene dónde anotarlo
		auto& nivel = p.control(0, 3 * 21 + 16);	// el del operador 3
		nivel.setValueNotifyingHost(nivel.convertTo0to1(88));
		p.encendido(0, 3).setValueNotifyingHost(0);
		const auto suena = p.voz(0);
		const bool va = p.guardarEnCartucho(0, a, 3, "Gary Bell");
		const auto b2 = leer(a);
		probar("un operador apagado va al cartucho con Level 0, y los demas como estaban", va && b2 && (*b2)[3].p[3 * 21 + 16] == 0 && (*b2)[3].p[155] == 63 && (*b2)[3].p[5 * 21 + 16] == suena.p[5 * 21 + 16]);
		probar("lo que suena no cambia, ni queda edited", p.voz(0) == suena && !p.info(0).editada);
		p.elegir(0, 3);
		probar("al volver a elegirla sigue callado", p.voz(0).p[3 * 21 + 16] == 0 && !p.info(0).editada);
	}

	{	// uno bajado de internet
		juce::MemoryBlock antes, ahora, guardado;
		const auto original = bajado.withFileExtension("syx.original");
		const auto b0 = leer(bajado);
		bajado.loadFileAsData(antes);
		bool va = !Procesador::esMio(bajado) && p.guardarEnCartucho(0, bajado, 0, "UNA");
		original.loadFileAsData(guardado);
		probar("en un cartucho bajado guarda, y el original queda aparte", va && guardado == antes && !Procesador::esMio(bajado));
		va = p.guardarEnCartucho(0, bajado, 1, "DOS");
		guardado.reset();
		original.loadFileAsData(guardado);
		const auto b1 = leer(bajado);
		bool resto = b1.has_value();
		for(int i = 2; b1 && i < 32; ++i)
			resto &= (*b1)[size_t(i)] == (*b0)[size_t(i)];
		probar("al segundo guardado el original sigue, y las otras voces tambien", va && guardado == antes && resto && (*b1)[0].nombre() == "UNA       " && (*b1)[1].nombre() == "DOS       ");
		original.deleteFile();
		bajado.withFileExtension("syx.bak").deleteFile();
		bajado.replaceWithData(antes.getData(), antes.getSize());
		const auto doble = bajado.getSiblingFile("Doble.syx");	// un banco y algo más
		auto dos = antes;
		dos.append(antes.getData(), antes.getSize());
		doble.replaceWithData(dos.getData(), dos.getSize());
		va = p.guardarEnCartucho(0, doble, 0, "NO");
		doble.loadFileAsData(ahora);
		probar("en uno que trae algo mas que un banco no escribe, porque se perderia", !va && ahora == dos && !doble.withFileExtension("syx.original").exists() && !doble.withFileExtension("syx.bak").exists());
		doble.deleteFile();
		p.elegir(0, 3);
		p.guardarEnCartucho(0, a, 3, "Gary Bell");
	}

	// Cambiar el nombre y eliminar: sólo los tuyos
	const auto texto = a.loadFileAsString();
	probar("no pisa a otro, ni toca uno bajado", p.renombrarCartucho(a, "MY CARTRIDGE_1") == juce::File() && p.renombrarCartucho(a, "gb-1 oddities") == juce::File() && p.renombrarCartucho(bajado, "Otro") == juce::File() && p.renombrarCartucho(a, "  ") == juce::File()
		   && !Procesador::borrarCartucho(bajado) && a.existsAsFile() && b.existsAsFile() && bajado.existsAsFile());
	const auto nuevo = p.renombrarCartucho(a, "Campanas");
	probar("cambiar el nombre lleva el contenido, la copia y lo que suena", nuevo.getFileName() == "Campanas.syx" && !a.exists() && nuevo.loadFileAsString() == texto && Procesador::esMio(nuevo) && !Procesador::esMio(a)
		   && nuevo.withFileExtension("syx.bak").existsAsFile() && !a.withFileExtension("syx.bak").exists() && p.info(0).cartucho == "Campanas" && p.info(0).elegido == 3 && !p.info(0).editada);
	const auto may = p.renombrarCartucho(nuevo, "CAMPANAS");
	probar("cambiar solo mayusculas no lo pierde", may.getFileName() == "CAMPANAS.syx" && may.loadFileAsString() == texto && Procesador::esMio(may) && p.guardarEnCartucho(0, may, 4, "OTRA"));
	const auto suena = p.voz(0);
	probar("eliminar lo saca con su copia, y lo que suena sigue", Procesador::borrarCartucho(may) && !may.exists() && !may.withFileExtension("syx.bak").exists() && !Procesador::esMio(may) && p.voz(0) == suena);

	b.deleteFile();
	probar("si lo borraron, no guarda y deja de ser tuyo", !p.guardarEnCartucho(0, b, 0, "NO") && !Procesador::esMio(b) && !b.existsAsFile());
}

bool sinPisarse(juce::Component&);	// prueba_ventana.cpp

static juce::String elegido(const panel::Grilla& g)
{
	for(const auto& x : g.items())
		if(x.elegido)
			return x.texto;
	return {};
}
static bool hay(const panel::Grilla& g, const juce::String& texto)
{
	for(const auto& x : g.items())
		if(x.texto == texto)
			return true;
	return false;
}
static int cuantos(const juce::File& carpeta) { return carpeta.getNumberOfChildFiles(juce::File::findFiles, "*.syx"); }

static void ventana(const juce::File& carpeta, const juce::File& bajado, const juce::File& fotos)
{
	Procesador p;
	p.prepareToPlay(48000, 512);
	p.abrirCartucho(0, bajado); p.elegir(0, 5); p.abrirCartucho(1, bajado);
	std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
	auto& v = dynamic_cast<Ventana&>(*ed);
	auto& b = v.elegir;
	auto& e = v.editar;
	v.setSize(1240, 790);
	esperarA([&] { return !v.cartuchos.leyendo(); });

	// ---- New cartridge
	v.biblioteca(panel::Biblioteca::A);
	clic(b.nuevo);
	probar("New cartridge pide el nombre", b.nuevoNombre.isVisible() && b.crear.isVisible() && !b.nuevo.isVisible());
	foto(v, fotos.getChildFile("biblioteca-nuevo.png"));
	probar("nada se pisa mientras pide el nombre", sinPisarse(b));
	const int antes = cuantos(carpeta);
	b.nuevoNombre.setText("No va", false);
	b.nuevoNombre.onEscapeKey();
	esperar();
	probar("Escape cancela sin crear", !b.nuevoNombre.isVisible() && b.nuevo.isVisible() && cuantos(carpeta) == antes);
	clic(b.nuevo);
	probar("y la proxima vez arranca vacio", b.nuevoNombre.getText().isEmpty());
	b.nuevoNombre.onReturnKey();
	const auto mio = carpeta.getChildFile("My cartridge.syx");
	esperarA([&] { return hay(b.nombres, "My cartridge"); });
	probar("Enter con el nombre vacio crea My cartridge y lo muestra", mio.existsAsFile() && elegido(b.nombres) == "My cartridge"
		   && b.presets.items().size() == 32 && b.presets.items().front().texto == "INIT VOICE");
	v.cerrarBiblioteca();

	// ---- Save voice
	v.pestana(Ventana::Edit);
	const auto guardar = [&](const juce::String& n) {
		e.guardar();
		e.nombre.setText(n, true);
		esperar();
		e.guardar();
		esperar();
	};
	const auto enLugar = [&](int i) { clic(b.presets, b.presets.lugar(i).getCentre()); };
	const auto escrito = [&](int i) { const auto x = leer(mio); return x ? juce::String((*x)[size_t(i)].nombre()).trim() : juce::String(); };
	const auto releido = [&](int i, const juce::String& n) { return esperarA([&] { return b.presets.items().size() > size_t(i) && b.presets.items()[size_t(i)].texto == n; }); };
	guardar("GARY BELL");
	const auto& todos = b.nombres.items();
	probar("Save voice lleva a elegir donde, en todos y los tuyos primero", v.enBiblioteca() && todos.size() == 2 && todos[0].texto == "My cartridge" && todos[1].texto == "Dexed_01" && elegido(b.nombres) == "Dexed_01"
		   && !b.archivo.isVisible() && !b.busca.isVisible() && !b.ladoA.isVisible());
	foto(v, fotos.getChildFile("biblioteca-guardar.png"));
	{	// en uno bajado: siempre hay voces, así que pregunta
		const auto original = bajado.withFileExtension("syx.original");
		const auto tal = bajado.loadFileAsString();
		clic(b.nombres, b.nombres.lugar(1).getCentre());
		enLugar(0);
		probar("en un cartucho bajado pregunta antes, sin tocarlo", b.reemplazar.isVisible() && bajado.loadFileAsString() == tal && !original.exists());
		clic(b.reemplazar);
		const auto x = leer(bajado);
		probar("y Replace guarda ahi, con el original aparte", !v.enBiblioteca() && x && juce::String((*x)[0].nombre()).trim() == "GARY BELL" && p.info(0).cartucho == "Dexed_01" && original.loadFileAsString() == tal);
		guardar("GARY BELL");
		probar("una voz de uno bajado abre en ese", elegido(b.nombres) == "Dexed_01");
		clic(b.nombres, b.nombres.lugar(0).getCentre());
	}
	probar("nada se pisa al elegir donde guardar", sinPisarse(b));
	enLugar(0);
	const auto x0 = p.info(0);
	probar("un lugar vacio se guarda sin preguntar", !v.enBiblioteca() && v.enEdit() && escrito(0) == "GARY BELL" && x0.cartucho == "My cartridge" && x0.elegido == 0 && !x0.editada);

	guardar("OTRA");
	releido(0, "GARY BELL");
	enLugar(1);
	p.elegir(0, 0);	// otra vez en GARY BELL
	esperar();
	p.encendido(0, 2).setValueNotifyingHost(0);
	p.encendido(0, 5).setValueNotifyingHost(0);
	guardar("GARY 2");
	probar("avisa que hay operadores apagados", b.apagados == 0b10010);
	releido(1, "OTRA");
	enLugar(1);
	probar("uno ocupado pregunta antes", v.enBiblioteca() && b.reemplazar.isVisible() && b.cancelar.isVisible());
	foto(v, fotos.getChildFile("biblioteca-reemplazar.png"));
	probar("nada se pisa con la pregunta", sinPisarse(b));
	const auto tal = mio.loadFileAsString();
	clic(b.cancelar);
	probar("Cancel no toca el archivo", v.enBiblioteca() && !b.reemplazar.isVisible() && mio.loadFileAsString() == tal);
	enLugar(1);
	clic(b.reemplazar);
	probar("Replace lo escribe", !v.enBiblioteca() && escrito(1) == "GARY 2" && p.info(0).elegido == 1);

	guardar("GARY 3");
	releido(1, "GARY 2");
	enLugar(1);
	probar("el mismo lugar no pregunta", !v.enBiblioteca() && escrito(1) == "GARY 3");

	// ---- Crear desde el modo guardar
	guardar("GARY 4");
	clic(b.nuevo);
	b.nuevoNombre.setText("Pads", true);
	clic(b.crear);
	esperarA([&] { return hay(b.nombres, "Pads"); });
	probar("crear al guardar sigue guardando, en el nuevo", v.enBiblioteca() && !b.ladoA.isVisible() && elegido(b.nombres) == "Pads" && b.nombres.items().size() == 3 && b.nombres.items()[2].texto == "Dexed_01");
	v.cerrarBiblioteca();
	// ---- El menú del clic derecho
	v.biblioteca(panel::Biblioteca::A);
	esperarA([&] { return !v.cartuchos.leyendo() && hay(b.nombres, "Pads"); });
	foto(v, fotos.getChildFile("biblioteca.png"));
	const auto derecho = [&](const juce::String& n) {
		for(int i = 0; i < int(b.nombres.items().size()); ++i)
			if(b.nombres.items()[size_t(i)].texto == n)
			{
				const auto c = b.nombres.lugar(i).getCentre();
				const auto t = juce::Time::getCurrentTime();
				b.nombres.mouseDown({juce::Desktop::getInstance().getMainMouseSource(), c, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, &b.nombres, &b.nombres, t, c, t, 1, false});
				esperar();
			}
	};
	const auto tocar = [&](int i) { clic(b.menu, b.menu.lugar(i).getCentre()); esperar(); };
	derecho("Dexed_01");
	probar("uno que no es tuyo solo se puede mostrar", b.menu.isVisible() && b.menu.items().size() == 3 && b.menu.items()[0].apagado && !b.menu.items()[1].apagado && b.menu.items()[2].apagado);
	b.menu.cerrar();
	derecho("Pads");
	foto(v, fotos.getChildFile("biblioteca-menu.png"));
	tocar(0);
	probar("Rename trae el nombre", b.nuevoNombre.isVisible() && b.nuevoNombre.getText() == "Pads" && b.crear.getButtonText() == "Rename" && sinPisarse(b));
	foto(v, fotos.getChildFile("biblioteca-renombrar.png"));
	b.nuevoNombre.setText("My cartridge", false);
	b.nuevoNombre.onReturnKey();
	probar("un nombre ocupado no cambia nada", carpeta.getChildFile("Pads.syx").existsAsFile());
	derecho("Pads");
	tocar(0);
	b.nuevoNombre.setText("Colchones", false);
	clic(b.crear);
	probar("y uno libre si", esperarA([&] { return hay(b.nombres, "Colchones") && !hay(b.nombres, "Pads"); }) && elegido(b.nombres) == "Colchones" && !carpeta.getChildFile("Pads.syx").exists());
	derecho("Colchones");
	tocar(2);
	const bool pregunta = b.menu.isVisible() && b.menu.items().size() == 2;
	foto(v, fotos.getChildFile("biblioteca-eliminar.png"));
	tocar(1);
	const bool queda = carpeta.getChildFile("Colchones.syx").existsAsFile();
	derecho("Colchones");
	tocar(2);
	tocar(0);
	probar("Delete pregunta; Keep lo deja y Delete lo saca", pregunta && queda && esperarA([&] { return !hay(b.nombres, "Colchones"); }) && !carpeta.getChildFile("Colchones.syx").exists() && elegido(b.nombres).isNotEmpty());
	clic(b.nuevo);
	probar("New cartridge vuelve a pedir uno nuevo", b.crear.getButtonText() == "Create" && b.nuevoNombre.getText().isEmpty());
	b.nuevoNombre.setText("Pads", false);
	b.nuevoNombre.onReturnKey();
	esperarA([&] { return hay(b.nombres, "Pads"); });
	v.cerrarBiblioteca();
	ed.reset();	// una ventana nueva, sin abrir antes la biblioteca
	ed.reset(p.createEditor());
	auto& w = dynamic_cast<Ventana&>(*ed);
	w.setSize(1240, 790);
	esperarA([&] { return !w.cartuchos.leyendo(); });
	w.pestana(Ventana::Edit);
	w.editar.guardar(); w.editar.nombre.setText("GARY 5", true); esperar(); w.editar.guardar(); esperar();
	probar("en una ventana recien abierta, Save voice tambien va a tus cartuchos", w.enBiblioteca() && !w.elegir.aMias.isVisible() && elegido(w.elegir.nombres) == "My cartridge");
	w.cerrarBiblioteca();
	probar("Back no guarda nada", leer(carpeta.getChildFile("Pads.syx")).has_value() && juce::String((*leer(carpeta.getChildFile("Pads.syx")))[0].nombre()).trim() == "INIT VOICE");
}

void cartuchos(const juce::File& syx, const juce::File& fotos)
{
	const auto carpeta = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("gb1-cartuchos");
	carpeta.deleteRecursively();
	carpeta.createDirectory();
	const auto bajado = carpeta.getChildFile("Dexed_01.syx");
	syx.copyFileTo(bajado);
	procesador(carpeta, bajado);
	const auto otra = carpeta.getChildFile("ventana");	// sin los de la prueba anterior
	otra.createDirectory();
	syx.copyFileTo(otra.getChildFile("Dexed_01.syx"));
	ventana(otra, otra.getChildFile("Dexed_01.syx"), fotos);
	carpeta.deleteRecursively();
}
