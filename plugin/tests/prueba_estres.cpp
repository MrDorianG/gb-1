// Usa la ventana al azar mientras otro hilo toca, como en un DAW. Busca caídas y errores de memoria.
// El detector de Visual Studio 14.37 no arranca en Windows 11 26300; éste es más simple: no ve las lecturas fuera de lugar.
// prueba_estres SYX CARPETA_DE_PERFORMANCES SEGUNDOS SEMILLA
#include "prueba_panel.h"
#include "../src/ventana.h"

#include <atomic>
#include <random>
#include <thread>

// Cada pedazo lleva una marca a cada lado. Al liberarlo se llena de 0xDD y espera antes de volver a usarse:
// leer un puntero de ahí cae, y si alguien escribió se nota.
namespace memoria
{
	constexpr size_t Borde = 32, Espera = 1 << 16;
	struct Cabeza { void* base; size_t n; juce::uint64 marca; };
	constexpr juce::uint64 Viva = 0x5AFE5AFE5AFE5AFEull, Muerta = 0xDEADDEADDEADDEADull;
	static std::atomic_flag traba = ATOMIC_FLAG_INIT;
	static void* cola[Espera];
	static size_t donde = 0;
	[[noreturn]] static void mal(const char* que)
	{
		std::printf("FALLA  memoria: %s\n%s\n", que, juce::SystemStats::getStackBacktrace().toRawUTF8());
		std::fflush(stdout);
		std::_Exit(3);
	}
	static void* pedir(size_t n, size_t alinear)
	{
		alinear = std::max<size_t>(alinear, 16);
		auto* const base = static_cast<char*>(std::malloc(n + alinear + sizeof(Cabeza) + 2 * Borde));
		if(!base)
			throw std::bad_alloc();
		auto* const p = reinterpret_cast<char*>((reinterpret_cast<size_t>(base) + sizeof(Cabeza) + Borde + alinear - 1) & ~(alinear - 1));
		*reinterpret_cast<Cabeza*>(p - sizeof(Cabeza)) = {base, n, Viva};
		std::memset(p, 0xCD, n);
		std::memset(p + n, 0xFB, Borde);
		return p;
	}
	static void soltar(void* v)
	{
		if(!v)
			return;
		auto* const p = static_cast<unsigned char*>(v);
		auto& c = *reinterpret_cast<Cabeza*>(p - sizeof(Cabeza));
		if(c.marca == Muerta) mal("liberada dos veces");
		if(c.marca != Viva) mal("escribieron antes del comienzo");
		for(size_t i = 0; i < Borde; ++i)
			if(p[c.n + i] != 0xFB) mal("escribieron despues del final");
		c.marca = Muerta;
		std::memset(p, 0xDD, c.n);
		if(c.n > 1 << 16)	// lo grande no espera, o se acaba la memoria
			return std::free(c.base);
		while(traba.test_and_set(std::memory_order_acquire)) {}
		std::swap(v, cola[donde]);
		donde = (donde + 1) % Espera;
		traba.clear(std::memory_order_release);
		if(!v)
			return;
		auto* const q = static_cast<unsigned char*>(v);
		const auto d = *reinterpret_cast<Cabeza*>(q - sizeof(Cabeza));
		if(d.marca != Muerta) mal("escribieron en algo ya liberado");
		for(size_t i = 0; i < d.n; ++i)
			if(q[i] != 0xDD) mal("escribieron en algo ya liberado");
		std::free(d.base);
	}
}
void* operator new(size_t n) { return memoria::pedir(n, 16); }
void* operator new[](size_t n) { return memoria::pedir(n, 16); }
void* operator new(size_t n, std::align_val_t a) { return memoria::pedir(n, size_t(a)); }
void* operator new[](size_t n, std::align_val_t a) { return memoria::pedir(n, size_t(a)); }
void operator delete(void* p) noexcept { memoria::soltar(p); }
void operator delete[](void* p) noexcept { memoria::soltar(p); }
void operator delete(void* p, size_t) noexcept { memoria::soltar(p); }
void operator delete[](void* p, size_t) noexcept { memoria::soltar(p); }
void operator delete(void* p, std::align_val_t) noexcept { memoria::soltar(p); }
void operator delete[](void* p, std::align_val_t) noexcept { memoria::soltar(p); }
void operator delete(void* p, size_t, std::align_val_t) noexcept { memoria::soltar(p); }
void operator delete[](void* p, size_t, std::align_val_t) noexcept { memoria::soltar(p); }

struct Reloj final : juce::AudioPlayHead
{
	juce::Optional<PositionInfo> getPosition() const override
	{
		PositionInfo p;
		p.setBpm(bpm);
		p.setPpqPosition(ppq);
		p.setIsPlaying(anda);
		p.setTimeSignature(TimeSignature{4, 4});
		return p;
	}
	double bpm = 120, ppq = 0;
	bool anda = true;
};

int main(int argc, char** argv)
{
	if(argc != 5)
		return 2;
	juce::SystemStats::setApplicationCrashHandler([](void*) { memoria::mal("se cayo"); });
	const juce::ScopedJuceInitialiser_GUI juceVive;
	{	// la vigilancia vigila
		auto* const x = new char[10];
		x[10] = 1;
		const bool lo_ve = static_cast<unsigned char*>(static_cast<void*>(x))[10] != 0xFB;
		x[10] = char(0xFB);
		delete[] x;
		probar("la vigilancia de memoria esta puesta", lo_ve);
	}
	const auto aca = juce::File::getCurrentWorkingDirectory();
	const auto syx = aca.getChildFile(argv[1]), deGary = aca.getChildFile(argv[2]);
	const int segundos = std::atoi(argv[3]), semilla = std::atoi(argv[4]);
	const juce::String carpeta = "Garyware-prueba-estres" + juce::String(semilla);
	_putenv_s("GB1_AJUSTES", carpeta.toRawUTF8());
	const auto ajustes = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(carpeta);
	ajustes.deleteRecursively();
	Procesador::carpetaPerformances().createDirectory();
	deGary.copyDirectoryTo(Procesador::carpetaPerformances());
	{	// recién abierta, ninguna figura como retocada
		Procesador p;
		int cuantas = 0;
		juce::StringArray mal;
		for(const auto& x : Procesador::leerPerformances())
		{
			++cuantas;
			if(!p.abrirPerformance(x.archivo) || p.retocada(x.archivo))
				mal.add(x.nombre());
		}
		probar("recien abiertas, ninguna de " + juce::String(cuantas) + " figura retocada " + mal.joinIntoString(", "), cuantas > 0 && mal.isEmpty());
	}
	std::mt19937 azar{unsigned(semilla)};
	const auto hasta = [&](int n) { return int(azar() % unsigned(n)); };
	int hechas = 0, nuevas = 0, abiertas = 0, ventanas = 0;
	long long bloques = 0;
	bool sano = true;
	{
		Procesador p;
		p.abrirCartucho(1, syx);
		Reloj reloj;
		p.setPlayHead(&reloj);
		p.prepareToPlay(44100, 512);
		std::atomic<bool> fin{false};
		std::thread hilo([&] {
			std::mt19937 a{unsigned(semilla + 1000)};
			juce::AudioBuffer<float> b(2, 512);
			const auto& todos = p.getParameters();
			while(!fin)
			{
				const int n = a() % 4 ? 512 : 1 + int(a() % 512);
				juce::MidiBuffer m;
				if(a() % 6 == 0) m.addEvent(juce::MidiMessage::noteOn(1, 24 + int(a() % 80), juce::uint8(1 + a() % 127)), int(a() % unsigned(n)));
				if(a() % 6 == 0) m.addEvent(juce::MidiMessage::noteOff(1, 24 + int(a() % 80)), int(a() % unsigned(n)));
				if(a() % 40 == 0) m.addEvent(juce::MidiMessage::controllerEvent(1, 1, int(a() % 128)), 0);
				if(a() % 400 == 0) m.addEvent(juce::MidiMessage::allNotesOff(1), 0);
				if(a() % 20 == 0)	// la automatización llega por este hilo
				{
					auto* q = todos[int(a() % unsigned(todos.size()))];
					const float v = float(a() % 1000) / 999;
					q->setValue(v);
					q->sendValueChangedMessageToListeners(v);
				}
				b.setSize(2, n, false, false, true);
				b.clear();
				p.processBlock(b, m);
				for(int c = 0; c < 2; ++c)
					for(int i = 0; i < n; ++i)
						sano &= std::isfinite(b.getSample(c, i));
				reloj.ppq += n / 44100. * reloj.bpm / 60;
				if(a() % 500 == 0) reloj.ppq = 0;
				if(a() % 300 == 0) reloj.anda = !reloj.anda;
				++bloques;
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
		});
		std::unique_ptr<juce::AudioProcessorEditor> e;
		const auto fin2 = juce::Time::getMillisecondCounter() + juce::uint32(segundos * 1000);
		while(juce::Time::getMillisecondCounter() < fin2)
		{
			if(!e)
			{
				e.reset(p.createEditor());
				e->setSize(1240, 790);
				++ventanas;
				auto& v = dynamic_cast<Ventana&>(*e);
				v.presets.alMostrar = [](int) {};	// no abrir carpetas de Windows
			}
			auto& v = dynamic_cast<Ventana&>(*e);
			const int que = hasta(100);
			if(que < 3) { v.presets.alNueva(); ++nuevas; }
			else if(que < 8) { (hasta(2) ? v.perfAntes : v.perfDespues).triggerClick(); ++abiertas; }
			else if(que < 13) p.deshacer();
			else if(que < 16) p.rehacer();
			else if(que < 18) { auto& l = hasta(2) ? v.a : v.b; (hasta(2) ? l.antes : l.despues).triggerClick(); }
			else if(que < 21) v.pestana(Ventana::Pestana(hasta(4)));
			else if(que < 23) v.biblioteca(panel::Biblioteca::Que(hasta(3)));
			else if(que < 24) p.guardarPerformance("Estres " + juce::String(hasta(4)), "Bass", "x");
			else if(que < 26) { juce::MemoryBlock m; p.getStateInformation(m); if(hasta(2)) p.setStateInformation(m.getData(), int(m.getSize())); }
			else if(que < 27) p.ponerEfecto(hasta(fx::Lugares), hasta(fx::Tipos));
			else if(que < 28) { if(hasta(3) == 0) e.reset(); }
			else if(que < 32) (void)v.createComponentSnapshot(v.getLocalBounds());
			else	// el mouse, en cualquier lado
			{
				const juce::Point<int> aqui(hasta(1240), hasta(790));
				auto* c = v.getComponentAt(aqui);
				if(!c)
					continue;
				const auto local = c->getLocalPoint(&v, aqui).toFloat();
				if(auto* m = dynamic_cast<panel::Menu*>(c); m && std::any_of(m->items().begin(), m->items().end(), [](const auto& i) { return i.texto.startsWith("Delete") || i.texto.startsWith("Show"); }))
				{
					m->cerrar();	// nada a la papelera de verdad
					continue;
				}
				if(auto* b = dynamic_cast<juce::Button*>(c))
				{
					const auto t = b->getButtonText() + b->getTitle();
					if(!t.contains("Open") && !t.containsIgnoreCase("delete") && !t.contains("Show"))
						b->triggerClick();
				}
				else
				{
					const juce::Component::SafePointer<juce::Component> vive(c);
					const auto va = local + juce::Point<float>(float(hasta(201) - 100), float(hasta(201) - 100));
					const int tipo = hasta(10);
					const auto t = juce::Time::getCurrentTime();
					const auto x = tipo != 1 ? mouse(*c, local, local, tipo == 0 ? 2 : 1)
						: juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), local, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, c, c, t, local, t, 1, false);
					c->mouseDown(x);
					for(int i = 1; i <= 4 && vive && tipo > 1; ++i)
						vive->mouseDrag(mouse(*vive, local + (va - local) * (float(i) / 4), local));
					if(vive) vive->mouseUp(tipo == 1 ? x : mouse(*vive, tipo > 1 ? va : local, local));
					if(vive && tipo == 0) vive->mouseDoubleClick(x);
				}
			}
			++hechas;
			esperar(hasta(8) ? 2 : 40);
		}
		fin = true;
		hilo.join();
	}
	ajustes.deleteRecursively();
	std::printf("%s  semilla %d: %d acciones, %d nuevas, %d performances, %d ventanas, %lld bloques\n", sano ? "bien " : "FALLA", semilla, hechas, nuevas, abiertas, ventanas, bloques);
	return !sano || fallas;
}
