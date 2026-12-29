// El teclado de la PC tiene que volver al DAW. Con ventanas de Windows de verdad: como en FL, la de afuera tiene el
// teclado y entre ella y el plugin hay otra.
#include "prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

// Mientras existe, la ventana no recibe el mouse de la PC: si quien la usa mueve el puntero, Windows avisa «sin botón
// apretado» y corta el arrastre de la prueba. Lo que manda la prueba entra directo y no pasa por acá.
struct SinMouse
{
	explicit SinMouse(HWND h) : ventana(h) { SetPropW(h, L"antes", HANDLE(SetWindowLongPtrW(h, GWLP_WNDPROC, LONG_PTR(filtrar)))); }
	~SinMouse() { SetWindowLongPtrW(ventana, GWLP_WNDPROC, LONG_PTR(RemovePropW(ventana, L"antes"))); }
	static LRESULT CALLBACK filtrar(HWND h, UINT m, WPARAM w, LPARAM l)
	{
		if((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == 0x2a3 || (m >= 0x245 && m <= 0x257))	// WM_MOUSELEAVE y los WM_POINTER
			return 0;
		return CallWindowProcW(WNDPROC(GetPropW(h, L"antes")), h, m, w, l);
	}
	HWND ventana;
};

void foco()
{
	Procesador p;
	Ventana v(p);
	juce::Component daw, panel;
	daw.setBounds(40, 40, v.getWidth(), v.getHeight());
	daw.setOpaque(true);
	daw.setAlwaysOnTop(true);	// JUCE descarta los clics donde otra ventana la tapa
	daw.addToDesktop(0);
	daw.setVisible(true);
	const auto afuera = HWND(daw.getWindowHandle());
	panel.setOpaque(true);
	panel.setBounds(daw.getLocalBounds());
	panel.addToDesktop(0, afuera);
	panel.setVisible(true);
	const auto medio = HWND(panel.getWindowHandle());
	v.setOpaque(true);	// como hace el envoltorio VST3 de JUCE
	v.addToDesktop(0, medio);
	v.setVisible(true);
	esperar(50);
	const auto adentro = HWND(v.getWindowHandle());
	probar("la ventana esta adentro de otra", adentro && medio && GetParent(adentro) == medio && GetParent(medio) == afuera);
	if(!adentro)
		return;
	const auto esDelDaw = [&] { return GetFocus() == afuera; };
	const auto debajo = [&](juce::Component& c) {	// a quién le llega un clic en el medio de c
		auto* x = v.getComponentAt(v.getLocalPoint(&c, c.getLocalBounds().getCentre()));
		return x && (x == &c || c.isParentOf(x));
	};
	const auto tocar = [&](juce::Component& c) {	// el camino entero de un clic, desde la ventana
		const auto donde = v.getLocalPoint(&c, c.getLocalBounds().getCentre()).toFloat();
		for(const int boton : {int(juce::ModifierKeys::leftButtonModifier), 0})
			v.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, donde, juce::ModifierKeys(boton),
				juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
		esperar(150);
	};
	{	// clics rápidos, sin esperar entre uno y otro
		const auto donde = v.getLocalPoint(&v.a.despues, v.a.despues.getLocalBounds().getCentre()).toFloat();
		const auto hora = juce::Time::currentTimeMillis();
		for(int i = 0; i < 10; ++i)
			v.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, donde, juce::ModifierKeys(i % 2 ? 0 : int(juce::ModifierKeys::leftButtonModifier)),
				juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, hora + i * 30);
		esperar(300);
		probar("cinco clics rapidos pasan cinco presets", p.info(0).elegido == 5);
	}
	{	// arrastrar un efecto, con el mouse entero: apretar, mover y soltar
		p.ponerEfecto(0, fx::Chorus);
		p.ponerEfecto(1, fx::Delay);
		v.pestana(Ventana::Effects);
		esperar(100);
		auto& m = *v.modulos.modulos[0];
		const auto en = [&](juce::Point<float> q, bool apretado) {
			v.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, q, juce::ModifierKeys(apretado ? int(juce::ModifierKeys::leftButtonModifier) : 0),
				juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
			esperar(20);
		};
		const auto lista = [&] { return v.modulos.modulos[0]->lista.isVisible() || v.modulos.modulos[1]->lista.isVisible(); };
		const auto desde = v.getLocalPoint(&m.nombre, m.nombre.getLocalBounds().getCentre()).toFloat();
		const float ancho = v.getLocalPoint(&v.modulos, juce::Point<float>(291, 0)).x - v.getLocalPoint(&v.modulos, juce::Point<float>()).x;
		const SinMouse sinMouse(adentro);
		en(desde, true);
		for(int i = 1; i <= 8; ++i)
			en(desde.translated(ancho * float(i) / 8, 2), true);
		const bool llevado = v.modulos.llevando();
		en(desde.translated(ancho, 2), false);
		const bool movio = p.efecto[0].tipo->getIndex() == fx::Delay && p.efecto[1].tipo->getIndex() == fx::Chorus && !lista();
		en(desde, true);	// ir y volver no lo mueve ni abre la lista
		en(desde.translated(40, 0), true);
		en(desde, true);
		en(desde, false);
		const bool quieto = p.efecto[0].tipo->getIndex() == fx::Delay && !lista();
		en(desde, true);
		en(desde, false);
		probar("con el mouse de verdad: arrastrar mueve, ir y volver no hace nada, un clic abre la lista", llevado && movio && quieto && lista());
		v.pestana(Ventana::Main);
	}
	{	// mover una perilla esconde el puntero, y al soltar vuelve adonde estaba
		const auto raton = juce::Desktop::getInstance().getMainMouseSource();
		const auto en = [&](juce::Point<float> q, bool apretado) {
			v.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, q, juce::ModifierKeys(apretado ? int(juce::ModifierKeys::leftButtonModifier) : 0),
				juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
		};
		POINT estaba, medio, quedo;
		GetCursorPos(&estaba);
		bool escondido = true, vuelve = true, sinLimite = true;
		for(auto* m : {static_cast<panel::Mando*>(&v.a.pan), static_cast<panel::Mando*>(&v.b.vol)})
		{
			const auto c = v.getLocalPoint(m, m->getLocalBounds().getCentre()).toFloat();
			SetCursorPos(200, 200);	// lejos: JUCE, solo, lo llevaría al borde de la perilla
			GetCursorPos(&medio);
			en(c, true);
			escondido &= raton.isUnboundedMouseMovementEnabled();
			en(c.translated(0, -20), true);
			en(c.translated(0, 40), true);
			en(c, false);
			GetCursorPos(&quedo);
			escondido &= !raton.isUnboundedMouseMovementEnabled();
			vuelve &= std::abs(quedo.x - medio.x) <= 1 && std::abs(quedo.y - medio.y) <= 1;
			en(c, true);	// más allá del borde de la pantalla
			en(c.translated(0, -6000), true);
			en(c, false);
			GetCursorPos(&quedo);
			vuelve &= std::abs(quedo.x - medio.x) <= 1 && std::abs(quedo.y - medio.y) <= 1;
			sinLimite &= m->proporcion() == 1;
		}
		SetCursorPos(estaba.x, estaba.y);
		probar("mover una perilla esconde el puntero, y al soltar aparece en el mismo lugar", escondido && vuelve);
		probar("y sigue aunque se acabe la pantalla", sinLimite);
	}
	SetFocus(afuera);
	esperar(100);
	tocar(v.a.pan);
	probar("una perilla no le saca el teclado al DAW", esDelDaw());
	tocar(v.a.presets);
	probar("abrir la biblioteca tampoco", v.enBiblioteca() && esDelDaw());
	auto& busca = v.elegir.busca;
	probar("nada tapa la busqueda, Done ni Back", debajo(busca) && debajo(v.elegir.listo) && debajo(v.elegir.volver));
	tocar(busca);
	probar("la busqueda si lo pide", busca.hasKeyboardFocus(true) && GetFocus() == adentro);
	tocar(v.principal);
	probar("un clic en otra parte lo devuelve", !busca.hasKeyboardFocus(true) && esDelDaw());
	tocar(v.a.presets);	// Main cerró la biblioteca
	tocar(busca);
	tocar(v.elegir.listo);
	probar("Done cierra la biblioteca despues de buscar", !v.enBiblioteca());
	probar("cerrar la biblioteca lo devuelve", esDelDaw());
	tocar(v.guarda);
	probar("Save lo pide para el nombre", v.presets.nombre.hasKeyboardFocus(true) && GetFocus() == adentro);
	v.cerrarBiblioteca();
	probar("cancelar el nombre lo devuelve", esDelDaw());
	tocar(v.a.presets);
	tocar(v.elegir.nuevo);
	probar("New cartridge lo pide para el nombre", v.elegir.nuevoNombre.hasKeyboardFocus(true) && GetFocus() == adentro);
	v.elegir.nuevoNombre.onEscapeKey();
	esperar(100);
	probar("Escape lo devuelve", esDelDaw());
	v.cerrarBiblioteca();
	v.removeFromDesktop();
}
