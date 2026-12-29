// Los presets de performance: etiqueta, autor, favoritos, filtros, el menú y la ficha.
// Licencia: GPL v3.
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

#include <algorithm>

using panel::Biblioteca;
using Pre = panel::Presets;

static juce::MemoryBlock guardadoDe(Procesador& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }
static juce::MouseEvent derecho(juce::Component& c, const juce::Point<float> p)
{
	const auto t = juce::Time::getCurrentTime();
	return {juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, &c, &c, t, p, t, 1, false};
}

void presets(const juce::File& syx, const juce::File& fotos)
{
	std::printf("\nPresets de performance\n");
	const auto carpeta = Procesador::carpetaPerformances(), fabrica = Procesador::carpetaFabrica();
	carpeta.deleteRecursively();	// la de prueba
	fabrica.createDirectory();
	Procesador p;
	p.abrirCartucho(0, syx);
	p.abrirCartucho(1, syx);

	// Una de antes: el guardado solo, sin nada al final. Y tres de fábrica
	p.elegir(0, 3);
	const auto deAntes = guardadoDe(p);
	carpeta.getChildFile("De antes.gb1").replaceWithData(deAntes.getData(), deAntes.getSize());
	int voz = 5;
	for(const juce::StringArray& x : {juce::StringArray{"Glass Bells", "Keys"}, {"Rubber Bass", "Bass"}, {"Wide Chroma", "Pad"}})
	{
		p.elegir(0, voz++);
		p.guardarPerformance(x[0], x[1], "Garyware");
		carpeta.getChildFile(x[0] + ".gb1").moveFileTo(fabrica.getChildFile(x[0] + ".gb1"));
	}
	const auto buscar = [](const juce::String& n) {
		for(const auto& x : Procesador::leerPerformances())
			if(x.nombre() == n)
				return x;
		return Procesador::Performance{};
	};
	const auto vieja = buscar("De antes"), bells = buscar("Glass Bells");
	probar("una de antes esta en la lista, sin etiqueta ni autor", vieja.archivo.existsAsFile() && vieja.etiqueta.isEmpty() && vieja.autor.isEmpty() && !vieja.fabrica);
	probar("y abre igual", p.abrirPerformance(vieja.archivo) && p.info(0).elegido == 3);
	probar("las de fabrica traen etiqueta y autor", bells.fabrica && bells.etiqueta == "Keys" && bells.autor == "Garyware");
	juce::PropertiesFile(Procesador::opciones()).getFile().deleteFile();	// que el autor arranque vacío

	Ventana v(p);
	v.addToDesktop(0);
	v.setVisible(true);
	esperar(100);
	auto& q = v.presets;
	const auto fila = [&](const juce::String& n) {
		const auto& it = q.lista.items();
		const auto x = std::find_if(it.begin(), it.end(), [&](const auto& i) { return i.nombre == n; });
		return x == it.end() ? -1 : int(x - it.begin());
	};
	const auto nombres = [&] { juce::StringArray r; for(const auto& i : q.lista.items()) r.add(i.nombre); return r.joinIntoString(","); };
	bool volvio = true;
	const auto elegir = [&](const juce::String& n) {	// un clic la abre y la lista queda
		clic(q.lista, q.lista.lugar(fila(n)).getCentre());
		volvio &= v.enBiblioteca() && p.performance() == n && q.lista.items()[size_t(fila(n))].elegido;
	};
	const auto abrirMenu = [&](const juce::String& n) { q.lista.mouseDown(derecho(q.lista, q.lista.lugar(fila(n)).getCentre())); esperar(); };
	const auto menu = [&](int id) {
		const auto& it = q.menu.items();
		for(int i = 0; i < int(it.size()); ++i)
			if(it[size_t(i)].id == id)
			{
				clic(q.menu, q.menu.lugar(i).getCentre());
				return true;
			}
		return false;
	};
	const auto tecla = [&](std::vector<std::unique_ptr<panel::Boton>>& a, const juce::String& n) -> panel::Boton& {
		for(auto& b : a)
			if(b->getButtonText() == n)
				return *b;
		std::printf("falta %s\n", n.toRawUTF8());
		return *a[0];
	};
	const auto guardar = [&](const juce::String& n, const juce::String& autor, const juce::String& etiqueta) {
		clic(v.guarda);
		q.nombre.setText(n, true);
		if(autor.isNotEmpty())
			q.autor.setText(autor, true);
		if(auto& b = tecla(q.etiquetas, etiqueta); !b.getToggleState())
			clic(b);
		clic(q.guarda);
	};

	// ---- Guardar
	const auto antes = guardadoDe(p);
	clic(v.guarda);
	probar("Save abre la ficha, con el autor vacio la primera vez", q.isVisible() && q.guardando() && q.nombre.getText() == "De antes" && q.guarda.getButtonText() == "Replace" && q.autor.isEmpty());
	probar("con la ficha abierta no se pasa a otra", !v.perfAntes.isEnabled() && !v.perfDespues.isEnabled() && !v.guarda.isEnabled());
	q.nombre.setText("glass bells", true);
	esperar();
	probar("una de fabrica no se puede pisar", !q.guarda.isEnabled() && !p.guardarPerformance("Glass bells"));
	clic(q.cancela);
	probar("cancelar no cambia nada", !v.enBiblioteca() && guardadoDe(p) == antes && v.perfDespues.isEnabled());
	guardar("Night Bass", "Gary", "Bass");
	const auto noche = buscar("Night Bass");
	probar("guarda nombre, etiqueta y autor, y cierra", !v.enBiblioteca() && noche.etiqueta == "Bass" && noche.autor == "Gary" && p.performance() == "Night Bass");
	clic(v.guarda);
	probar("la segunda vez el autor ya esta escrito", q.autor.getText() == "Gary" && tecla(q.etiquetas, "Bass").getToggleState());
	clic(q.cancela);
	{
		Procesador otro;
		Ventana w(otro);
		w.guardar();
		probar("y en otra instancia tambien", w.presets.autor.getText() == "Gary");
	}
	p.elegir(0, 11);
	guardar("Slow Tide", {}, "Pad");
	guardar("Comb Sweep", {}, "SFX");
	guardar("night bass", {}, "Bass");
	probar("reemplazar con otras mayusculas deja una sola", buscar("night bass").archivo.existsAsFile() && !buscar("Night Bass").archivo.existsAsFile() && p.performance() == "night bass");
	guardar("Night Bass", {}, "Bass");

	// ---- Filtros
	v.biblioteca(Biblioteca::Performances);
	esperar();
	probar("la lista esta por orden: " + nombres(), nombres() == "Comb Sweep,De antes,Glass Bells,Night Bass,Rubber Bass,Slow Tide,Wide Chroma");
	clic(tecla(q.filtros, "Bass"));
	const auto bajos = nombres();
	clic(tecla(q.que, "Mine"));
	const auto mios = nombres();
	clic(tecla(q.que, "Factory"));
	const auto deFabrica = nombres();
	probar("etiqueta y Mine o Factory se combinan: " + bajos + " / " + mios + " / " + deFabrica, bajos == "Night Bass,Rubber Bass" && mios == "Night Bass" && deFabrica == "Rubber Bass");
	clic(tecla(q.que, "All"));
	clic(v.perfDespues);
	const auto uno = p.performance();
	clic(v.perfDespues);
	probar("las flechas recorren lo filtrado", uno == "Rubber Bass" && p.performance() == "Night Bass" && q.filtro() == "Bass");
	v.cerrarBiblioteca();
	clic(v.perfAntes);
	probar("tambien con la lista cerrada", p.performance() == "Rubber Bass");
	foto(v, fotos.getChildFile("presets-cabecera.png"));
	probar("arriba, el nombre y el filtro, sin numeros: " + v.perf.getTitle(), v.perf.getTitle().contains("Rubber Bass") && !v.perf.getTitle().containsAnyOf("0123456789/"));
	v.biblioteca(Biblioteca::Performances);
	clic(tecla(q.filtros, "Bass"));
	q.busca.setText("GARYW", true);
	esperar();
	const auto porAutor = nombres();
	q.busca.setText("tide", true);
	esperar();
	probar("busca por autor y por nombre", porAutor == "Glass Bells,Rubber Bass,Wide Chroma" && nombres() == "Slow Tide");
	q.busca.setText({}, true);
	esperar();

	// ---- Favoritos
	const auto sonando = guardadoDe(p);
	clic(q.lista, q.lista.estrella(fila("Glass Bells")).getCentre());
	clic(q.lista, q.lista.estrella(fila("Night Bass")).getCentre());
	clic(tecla(q.que, "Favorites"));
	probar("la estrella marca favoritos y no cambia lo que suena", nombres() == "Glass Bells,Night Bass" && guardadoDe(p) == sonando);
	clic(q.lista, q.lista.estrella(fila("Glass Bells")).getCentre());
	probar("y los saca", nombres() == "Night Bass");
	clic(tecla(q.que, "All"));
	{
		bool aparte = q.lista.numero(0).getRight() <= q.lista.estrella(0).getX();
		foto(v, fotos.getChildFile("presets-numero.png"), 1.5f);
		clic(q.lista, q.lista.numero(fila("Slow Tide")).getCentre());
		probar("el numero va antes de la estrella y no marca favoritos", aparte && std::none_of(q.lista.items().begin(), q.lista.items().end(), [](const auto& i) { return i.nombre == "Slow Tide" && i.favorita; }));
	}

	// ---- Las más nuevas primero
	{
		const bool cerrada = !q.isVisible();
		if(cerrada)
			v.biblioteca(Biblioteca::Performances);
		const auto antes = nombres();
		const auto poner = [&](const char* n, int dia) {
			auto f = buscar(n).archivo;
			f.setCreationTime(juce::Time(2026, 11, dia, 12, 0));
			f.setLastModificationTime(juce::Time(2026, 11, 28 - dia, 12, 0));	// al revés: no es la que cuenta
		};
		int dia = 1;
		for(const auto* n : {"Slow Tide", "Glass Bells", "Night Bass", "Comb Sweep", "Wide Chroma", "De antes", "Rubber Bass"})
			poner(n, dia++);
		clic(q.ordena);
		probar("Newest: por fecha de creacion, la ultima primero: " + nombres(), nombres() == "Rubber Bass,De antes,Wide Chroma,Comb Sweep,Night Bass,Glass Bells,Slow Tide" && q.ordena.getButtonText() == "Newest");
		probar("y muestra la fecha", q.lista.items()[0].fecha == "7 Dec 2026" && q.lista.items()[6].fecha == "1 Dec 2026");
		foto(v, fotos.getChildFile("presets-newest.png"), 1.5f);
		clic(tecla(q.filtros, "Bass"));
		probar("tambien con un filtro", nombres() == "Rubber Bass,Night Bass");
		clic(tecla(q.filtros, "Bass"));
		p.abrirPerformance(buscar("De antes").archivo);
		clic(v.perfDespues);
		probar("las flechas siguen ese orden", p.performance() == "Wide Chroma");
		const auto x = buscar("Night Bass");
		p.editarPerformance(x, "Night Bass 2", x.etiqueta, x.autor);
		const bool igual = buscar("Night Bass 2").creada == x.creada;
		p.editarPerformance(buscar("Night Bass 2"), "Night Bass", x.etiqueta, x.autor);
		probar("renombrar conserva la fecha", igual && buscar("Night Bass").creada == x.creada);
		const auto copia = p.duplicarPerformance(buscar("Slow Tide"));
		probar("una copia cuenta como nueva", copia.existsAsFile() && Procesador::leerPerformances().front().archivo == copia);
		copia.deleteFile();
		{
			Ventana otra(p);
			probar("se recuerda al abrir otra ventana", otra.presets.ordena.getButtonText() == "Newest" && otra.presets.lista.items().size() == 7 && otra.presets.lista.items()[0].nombre == "Rubber Bass");
		}
		clic(q.ordena);
		probar("y vuelve a ir por nombre", nombres() == antes && q.ordena.getButtonText() != "Newest");
		if(cerrada)
			v.cerrarBiblioteca();
	}

	// ---- Clic derecho
	elegir("Night Bass");
	abrirMenu("Glass Bells");
	probar("el menu de una de fabrica no renombra ni borra", q.menu.isVisible() && q.menu.items().size() == 3 && p.performance() == "Night Bass");
	clic(q.menu, {4, 4});
	probar("un clic afuera lo cierra", !q.menu.isVisible() && p.performance() == "Night Bass");
	abrirMenu("Night Bass");
	probar("el de una tuya: " + q.menu.items()[0].texto, q.menu.items().size() == 5 && q.menu.items()[0].texto == "Rename");
	q.menu.mouseMove(mouse(q.menu, q.menu.lugar(0).getCentre(), {}));
	foto(v, fotos.getChildFile("presets-menu.png"), 1.5f);
	menu(Pre::Renombrar);
	probar("Rename abre la ficha con sus datos", q.guardando() && q.nombre.getText() == "Night Bass" && q.autor.getText() == "Gary" && q.guarda.getButtonText() == "Save");
	foto(v, fotos.getChildFile("presets-ficha.png"), 1.5f);
	q.nombre.setText("slow tide", true);
	esperar();
	const bool ocupado = !q.guarda.isEnabled();
	clic(q.volver);
	probar("renombrar no pisa otra, y Back vuelve a la lista", ocupado && q.isVisible() && !q.guardando() && fila("Night Bass") >= 0 && v.perfDespues.isEnabled());
	abrirMenu("Night Bass");
	menu(Pre::Renombrar);
	q.nombre.setText("Deep Bass", true);
	q.autor.setText("MrDorianG", true);
	clic(tecla(q.etiquetas, "Lead"));
	clic(q.guarda);
	const auto honda = buscar("Deep Bass");
	probar("renombrar cambia nombre, etiqueta y autor, y sigue favorita", honda.etiqueta == "Lead" && honda.autor == "MrDorianG" && honda.favorita && buscar("Night Bass").archivo == juce::File() && p.performance() == "Deep Bass" && Procesador::ultimoAutor() == "Gary");
	const auto conPie = guardadoDe(p);
	elegir("Glass Bells");
	elegir("Deep Bass");
	probar("y suena igual que antes de renombrarla", guardadoDe(p) == conPie);
	clic(v.atras);
	clic(v.atras);
	clic(v.atras);	// deshace hasta antes de renombrar: el nombre viejo ya no existe
	probar("deshacer no trae un nombre que ya no esta", p.performance() != "Night Bass");
	abrirMenu("De antes");
	menu(Pre::Renombrar);
	clic(tecla(q.etiquetas, "Keys"));
	clic(q.guarda);
	probar("a una de antes se le puede poner etiqueta", buscar("De antes").etiqueta == "Keys" && p.abrirPerformance(buscar("De antes").archivo) && p.info(0).elegido == 3);

	abrirMenu("Glass Bells");
	menu(Pre::Duplicar);
	abrirMenu("Glass Bells");
	menu(Pre::Duplicar);
	const auto copia = buscar("Glass Bells_1");
	probar("duplicar una de fabrica da una tuya, y otra vez da _2", !copia.fabrica && copia.etiqueta == "Keys" && copia.archivo.existsAsFile() && fila("Glass Bells_2") >= 0);
	abrirMenu("Glass Bells_2");
	menu(Pre::Borrar);
	const bool pregunta = q.menu.isVisible() && copia.archivo.existsAsFile() && fila("Glass Bells_2") >= 0;
	foto(v, fotos.getChildFile("presets-borrar.png"), 1.5f);
	menu(Pre::Dejar);
	const bool queda = fila("Glass Bells_2") >= 0;
	abrirMenu("Glass Bells_2");
	menu(Pre::Borrar);
	menu(Pre::BorrarSi);
	probar("borrar pregunta antes, y borra una sola", pregunta && queda && fila("Glass Bells_2") < 0 && fila("Glass Bells_1") >= 0);
	probar("ni borra ni edita una de fabrica", !Procesador::borrarPerformance(bells) && !p.editarPerformance(bells, "Otra", {}, {}) && bells.archivo.existsAsFile());
	abrirMenu("Wide Chroma");
	probar("el menu no se sale", q.getLocalBounds().toFloat().contains(q.menu.cara()));
	q.menu.cerrar();

	// ---- Finales rotos y muchas
	{
		juce::MemoryBlock d;
		copia.archivo.loadFileAsData(d);
		bool bien = true;
		for(const int largo : {-1, 0, 1, 500000, 0x7fffffff})	// un largo que miente
		{
			juce::MemoryBlock m(deAntes);
			m.append(&largo, 4);
			m.append("GBet", 4);
			const auto f = carpeta.getChildFile("Rota.gb1");
			f.replaceWithData(m.getData(), m.getSize());
			bien &= buscar("Rota").etiqueta.isEmpty() && p.abrirPerformance(f);
		}
		for(size_t n = 1; n < 60; ++n)	// con 0, JUCE lo borra
		{
			carpeta.getChildFile("Rota.gb1").replaceWithData(d.getData(), n);
			bien &= buscar("Rota").nombre() == "Rota" && !p.abrirPerformance(carpeta.getChildFile("Rota.gb1"));
		}
		carpeta.getChildFile("Rota.gb1").deleteFile();
		probar("un archivo roto no molesta", bien);
		for(int i = 0; i < 300; ++i)
			carpeta.getChildFile("Muchas " + juce::String(i) + ".gb1").replaceWithData(d.getData(), d.getSize());
	}
	p.abrirPerformance(buscar("Muchas 250").archivo);
	const auto t = juce::Time::getMillisecondCounterHiRes();
	v.biblioteca(Biblioteca::Performances);
	const double ms = juce::Time::getMillisecondCounterHiRes() - t;
	esperar();
	const auto r = q.lista.lugar(fila("Muchas 250"));
	const int y = q.vista.getViewPositionY();
	probar("con 300 abre en " + juce::String(ms, 0) + " ms, y la que suena esta a la vista", ms < 500 && r.getY() >= float(y) && r.getBottom() <= float(y + q.vista.getHeight()));
	q.vista.setViewPosition(0, 46 * 20);
	clic(q.lista, q.lista.estrella(22).getCentre());
	probar("marcar una no mueve la lista", q.vista.getViewPositionY() == 46 * 20);
	for(int i = 0; i < 300; ++i)
		carpeta.getChildFile("Muchas " + juce::String(i) + ".gb1").deleteFile();
	v.biblioteca(Biblioteca::Performances);
	elegir("Comb Sweep");
	foto(v, fotos.getChildFile("presets.png"), 1.5f);
	foto(v, fotos.getChildFile("performances.png"));
	v.pestana(Ventana::Effects);
	v.biblioteca(Biblioteca::Performances);
	q.busca.setText("tide", true);
	esperar();
	dobleClic(q.lista, q.lista.lugar(fila("Slow Tide")).getCentre());
	const bool cerro = !v.enBiblioteca();
	v.biblioteca(Biblioteca::Performances);
	esperar();
	probar("la busqueda de performances queda como estaba", cerro && q.busca.getText() == "tide" && nombres() == "Slow Tide");
	q.busca.setText({}, true);
	v.cerrarBiblioteca();
	probar("un clic la abre y deja la lista; doble clic vuelve a la pestana de antes", volvio && p.performance() == "Slow Tide" && !v.enBiblioteca() && v.enCual() == Ventana::Effects);

	// ---- Una nueva
	{
		auto con = p.modulacion();
		con.filas = {{mod::Lfo1, "a_pan", .3f}};
		p.ponerEfecto(0, fx::Drive);
		p.modulacion(con);
		p.modo->setValueNotifyingHost(1);
		p.out->setValueNotifyingHost(p.out->convertTo0to1(-6));
		p.lado[0].transpose->setValueNotifyingHost(p.lado[0].transpose->convertTo0to1(1));
		p.lado[1].vol->setValueNotifyingHost(.3f);
		esperar();
		const auto lleno = guardadoDe(p);
		const int archivos = carpeta.getNumberOfChildFiles(juce::File::findFiles);
		const auto limpia = [&] {
			bool bien = p.performance().isEmpty() && p.modulacion() == Modulacion() && p.modo->getIndex() == 0 && p.corte->get() == 60 && p.rangoBend->get() == 2 && p.lado[0].on->get() && !p.lado[1].on->get();
			for(int i = 0; i < 2; ++i)
				bien &= p.voz(i) == Voz() && p.info(i).nombre == "INIT VOICE" && !p.info(i).editada && juce::roundToInt(p.lado[i].vol->get()) == 80 && p.lado[i].transpose->get() == 0;
			for(const auto& e : p.efecto)
				bien &= e.tipo->getIndex() == fx::Vacio;
			return bien;
		};
		v.biblioteca(Biblioteca::Performances);
		foto(v, fotos.getChildFile("presets-new.png"), 1.5f);
		clic(q.nueva);
		probar("+ New deja todo inicial, y cierra la lista", limpia() && !v.enBiblioteca() && v.enCual() == Ventana::Effects);
		probar("Out queda como estaba", std::abs(p.out->get() + 6) < .01f);
		probar("arriba dice New performance", v.perf.getTitle().contains("New performance"));
		clic(v.atras);
		probar("un solo paso la deshace entera", guardadoDe(p) == lleno);
		clic(v.adelante);
		probar("y rehacer la trae", limpia());
		clic(v.atras);
		esperar(juce::MouseEvent::getDoubleClickTimeout() + 50);
		v.pestana(Ventana::Main);
		v.perf.mouseDown(derecho(v.perf, {100, 30}));
		static_cast<juce::Component&>(v.perf).mouseUp(derecho(v.perf, {100, 30}));
		esperar();
		foto(v, fotos.getChildFile("main-init.png"), 1.5f);
		const bool menuSolo = v.menu.isVisible() && !v.enBiblioteca() && v.menu.items().size() == 1 && guardadoDe(p) == lleno;
		clic(v.menu, v.menu.lugar(0).getCentre());
		probar("clic derecho en el nombre: Init performance, y hace lo mismo", menuSolo && limpia());
		foto(v, fotos.getChildFile("main-new.png"), 1.5f);
		probar("no toca ningun archivo", carpeta.getNumberOfChildFiles(juce::File::findFiles) == archivos);
		clic(v.guarda);
		const auto propone = q.nombre.getText();
		clic(q.guarda);
		clic(v.guarda);
		const bool guardada = p.performance() == "New performance" && buscar("New performance").archivo.existsAsFile();
		clic(q.cancela);
		clic(v.perfDespues);
		p.abrirPerformance(buscar("New performance").archivo);
		probar("se guarda, y abre igual", propone == "New performance" && guardada && p.performance() == "New performance" && p.voz(0) == Voz() && !p.lado[1].on->get());
		p.nuevaPerformance();
		clic(v.guarda);
		probar("la siguiente no la pisa: " + q.nombre.getText(), q.nombre.getText() == "New performance 2" && q.guarda.getButtonText() == "Save");
		clic(q.cancela);
		p.abrirPerformance(buscar("Slow Tide").archivo);
		v.pestana(Ventana::Effects);
	}
	{	// ---- Init de un lado solo, con el clic derecho en su pantalla
		p.abrirPerformance(buscar("Slow Tide").archivo);
		const auto ponga = [](juce::RangedAudioParameter& x, float a) { x.setValueNotifyingHost(x.convertTo0to1(a)); };
		p.elegir(0, 4);
		p.elegir(1, 6);
		for(int i = 0; i < 2; ++i)
		{
			ponga(*p.lado[i].on, 1); ponga(*p.lado[i].vol, 33); ponga(*p.lado[i].pan, 20); ponga(*p.lado[i].transpose, 5); ponga(*p.lado[i].mono, 1);
		}
		Modulacion m;
		m.filas = {{mod::Lfo1, "a_vol", .5f}, {mod::Lfo2, "b_vol", .5f}, {mod::Lfo1, "a_op1_level", .3f}};
		p.modulacion(m);
		v.pestana(Ventana::Main);
		for(int i = 0; i < 2; ++i)
		{
			const juce::String que = i ? "B: " : "A: ";
			const auto antes = guardadoDe(p);
			const auto otra = p.voz(1 - i);
			const bool enEdit = i == 1;	// una vez en cada pestaña
			if(enEdit) { v.editar.alCambiarLado(1); v.pestana(Ventana::Edit); }
			esperar();
			juce::Component& pantalla = enEdit ? static_cast<juce::Component&>(v.editar.visor) : v.a.visor;
			pantalla.mouseDown(derecho(pantalla, {120, 30}));
			pantalla.mouseUp(derecho(pantalla, {120, 30}));
			esperar();
			foto(v, fotos.getChildFile(enEdit ? "edit-init.png" : "main-init-a.png"), 1.5f);
			const auto pestana = v.enCual();
			const bool abre = v.menu.isVisible() && v.menu.items().size() == 1 && v.menu.items()[0].texto == (i ? "Init side B" : "Init side A") && pestana == (enEdit ? Ventana::Edit : Ventana::Main);
			probar(que + "clic derecho en la pantalla ofrece Init, sin hacer nada mas", abre && guardadoDe(p) == antes);
			clic(v.menu, v.menu.lugar(0).getCentre());
			const auto& l = p.lado[i];
			const auto& o = p.lado[1 - i];
			probar(que + "queda un seno con su mezcla inicial", p.voz(i) == Voz() && !p.info(i).editada && p.info(i).cartucho.isEmpty() && juce::roundToInt(l.vol->get()) == 80 && l.transpose->get() == 0 && !l.mono->get() && l.on->get());
			probar(que + "el otro lado queda igual", p.voz(1 - i) == otra && (i || (juce::roundToInt(o.vol->get()) == 33 && o.mono->get() && juce::roundToInt(o.pan->get()) == 20)));
			const auto filas = p.modulacion().filas;
			probar(que + "se va lo que lo modulaba, y nada mas", int(filas.size()) == (i ? 0 : 1) && std::none_of(filas.begin(), filas.end(), [&](const auto& f) { return f.destino.startsWith(i ? "b_" : "a_"); }));
			const auto hecho = guardadoDe(p);
			clic(v.atras);
			probar(que + "un solo paso lo deshace", guardadoDe(p) == antes);
			clic(v.adelante);
			probar(que + "y rehacer lo trae", guardadoDe(p) == hecho);
		}
		v.editar.alCambiarLado(0);
		v.pestana(Ventana::Main);
	}
	{	// ---- Edited: la performance guardada se retocó
		const auto marca = [&] { esperar(); return v.perf.pie().containsIgnoreCase("edited"); };
		v.biblioteca(Biblioteca::Performances); v.cerrarBiblioteca();
		bool limpias = true;
		for(const auto& x : Procesador::leerPerformances())
		{
			limpias &= p.abrirPerformance(x.archivo) && !marca();
		}
		probar("recien abiertas, ninguna dice Edited", limpias);
		p.abrirPerformance(buscar("Slow Tide").archivo);
		auto& vol = *p.lado[0].vol;
		const auto mueve = [&](juce::RangedAudioParameter& x, float a) { p.empezarCambio(); x.setValueNotifyingHost(x.convertTo0to1(a)); p.terminarCambio(); };
		mueve(*p.out, -9);
		probar("Out no cuenta", !marca());
		mueve(vol, 41);
		probar("mover una perilla la marca", marca());
		foto(v, fotos.getChildFile("main-edited.png"), 1.5f);
		clic(v.atras);
		probar("deshacer la saca", !marca());
		mueve(p.control(0, 134), 9);
		probar("editar la voz la marca", marca());
		clic(v.atras);
		p.empezarCambio(); auto m = p.modulacion(); m.nombres[0] = "Otro"; p.modulacion(m); p.terminarCambio();
		probar("cambiar la modulacion la marca", marca());
		const auto e = guardadoDe(p);
		Procesador q2;
		q2.setStateInformation(e.getData(), int(e.getSize()));
		probar("un proyecto guardado con el retoque tambien lo sabe", q2.retocada(buscar("Slow Tide").archivo));
		p.guardarPerformance("Slow Tide", "Pad", "Gary");
		v.biblioteca(Biblioteca::Performances); v.cerrarBiblioteca();
		probar("al guardarla se va", !marca());
		p.nuevaPerformance();
		probar("una nueva dice Not saved, no Edited", !marca() && v.perf.pie() == "Not saved");
		p.abrirPerformance(buscar("Slow Tide").archivo);
	}
	carpeta.getChildFile("Mala.gb1").replaceWithText("GB1 nada");
	v.biblioteca(Biblioteca::Performances);
	clic(q.lista, q.lista.lugar(fila("Mala")).getCentre());
	probar("una rota no cierra la lista, asi se ve el aviso", v.enBiblioteca() && p.performance() == "Slow Tide");
	carpeta.deleteRecursively();
}
