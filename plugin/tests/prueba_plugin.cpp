// Carga el VST3 compilado como lo haría un DAW y lo exige.
// Uso: prueba_plugin <archivo .vst3> <cartucho .syx>
// Licencia: GPL v3.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <thread>

#define NOMINMAX
#include <windows.h>

using Plugin = std::unique_ptr<juce::AudioPluginInstance>;
using Reloj = std::chrono::steady_clock;
using Audio = juce::AudioBuffer<float>;
using M = juce::MidiMessage;

static int fallas = 0;
static void probar(const juce::String& n, const bool b)
{
	std::printf("%s  %s\n", b ? "bien " : "FALLA", n.toRawUTF8());
	std::fflush(stdout);
	fallas += !b;
}

// Trabajo de este hilo, sin contar el rato en que Windows lo frenó para atender otra cosa
static double ciclos() { ULONG64 c = 0; QueryThreadCycleTime(GetCurrentThread(), &c); return double(c); }
static double ciclosPorMs()
{
	const auto t = Reloj::now();
	const double c = ciclos();
	double ms;
	while((ms = std::chrono::duration<double, std::milli>(Reloj::now() - t).count()) < 200) {}
	return (ciclos() - c) / ms;
}

static juce::AudioPluginFormatManager formatos;
static juce::PluginDescription que;

static Plugin abrir(const double hz, const int bloque)
{
	juce::String error;
	auto p = formatos.createPluginInstance(que, hz, bloque, error);
	if(!p)
		throw std::runtime_error(error.toStdString());
	p->setNonRealtime(true);
	p->prepareToPlay(hz, bloque);
	return p;
}

static juce::AudioProcessorParameter& parametro(juce::AudioPluginInstance& p, const char* n)
{
	for(auto* q : p.getParameters())
		if(q->getName(64) == n)
			return *q;
	throw std::runtime_error(std::string("falta el parametro ") + n);
}

struct Nota { double cuando; M m; };

static Audio tocar(juce::AudioPluginInstance& p, const double hz, const int bloque, const double segundos, const std::vector<Nota>& notas = {})
{
	const int total = int(segundos * hz);
	Audio todo(2, total + bloque), b(2, bloque);
	todo.clear();
	for(int i = 0; i < total; i += bloque)
	{
		juce::MidiBuffer midi;
		for(const auto& n : notas)
			if(const int s = int(n.cuando * hz); s >= i && s < i + bloque)
				midi.addEvent(n.m, s - i);
		b.clear();
		p.processBlock(b, midi);
		for(int c = 0; c < 2; ++c)
			todo.copyFrom(c, i, b, c, 0, bloque);
	}
	return todo;
}

static bool iguales(const Audio& a, const Audio& b, const int n)
{
	for(int c = 0; c < 2; ++c)
		for(int i = 0; i < n; ++i)
			if(a.getSample(c, i) != b.getSample(c, i))
				return false;
	return true;
}

static double altura(const Audio& a, const double hz)	// cruces por cero: la voz inicial es un seno
{
	double primero = -1, ultimo = 0;
	int n = -1;
	for(int i = int(hz * .3); i < int(hz * 1.2); ++i)
		if(const float x = a.getSample(0, i), y = a.getSample(0, i + 1); x < 0 && y >= 0)
		{
			ultimo = i + x / double(x - y);
			if(primero < 0)
				primero = ultimo;
			++n;
		}
	return n * hz / (ultimo - primero);
}

static juce::MemoryBlock estado(juce::AudioPluginInstance& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }

int main(const int argc, char** argv)
{
	if(argc < 3)
		return 2;
	const juce::ScopedJuceInitialiser_GUI juceVive;
	const auto aca = juce::File::getCurrentWorkingDirectory();

	// Ajustes aparte: no toca los de verdad
	const juce::String carpeta = "Garyware-prueba";
	_putenv_s("GB1_AJUSTES", carpeta.toRawUTF8());
	_putenv_s("GB1_SIN_INICIO", "1");	// las pruebas parten de la voz inicial; el arranque de verdad se prueba aparte
	const auto ajustes = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(carpeta);
	ajustes.deleteRecursively();
	try
	{
		formatos.addDefaultFormats();
		juce::OwnedArray<juce::PluginDescription> hay;
		for(auto* f : formatos.getFormats())
			f->findAllTypesForFile(hay, aca.getChildFile(argv[1]).getFullPathName());
		probar("el DAW lo reconoce como instrumento", hay.size() == 1 && hay[0]->isInstrument);
		if(hay.size() != 1)
			return 1;
		que = *hay[0];
		probar("se llama Garyware GB-1", que.manufacturerName == "Garyware" && que.name == "GB-1");

		// Recién instalado, con la voz inicial
		for(const double hz : {44100., 48000., 88200., 96000., 192000.})
		{
			auto p = abrir(hz, 512);
			const auto a = tocar(*p, hz, 512, 1.5, {{0, M::noteOn(1, 69, juce::uint8(100))}});
			int i = 0;
			while(i < a.getNumSamples() && std::abs(a.getSample(0, i)) < 1e-4f)
				++i;
			const double c = 1200 * std::log2(altura(a, hz) / 440);
			std::printf("       %.0f Hz: error %.3f cents, empieza a los %.2f ms, pico %.2f\n", hz, c, i / hz * 1000, a.getMagnitude(0, a.getNumSamples()));
			probar("afinado y a tiempo", std::abs(c) < 1 && i / hz < .003 && p->getLatencySamples() == 0);
		}

		// Con el último cartucho abierto, como queda para las ventanas nuevas
		{
			juce::PropertiesFile::Options o;
			o.applicationName = "GB-1";
			o.folderName = carpeta;
			o.filenameSuffix = "ajustes";
			juce::PropertiesFile p(o);
			p.setValue("cartucho", aca.getChildFile(argv[2]).getFullPathName());
			p.save();
		}
		const std::vector<Nota> frase{{.1, M::noteOn(1, 48, juce::uint8(100))}, {.23, M::noteOn(1, 60, juce::uint8(80))}, {.5, M::controllerEvent(1, 1, 100)}, {.7, M::noteOff(1, 48)}, {.9, M::pitchWheel(1, 12000)}, {1.2, M::noteOff(1, 60)}};
		// Sólo notas: el DAW de prueba de JUCE manda rueda y bend al principio del bloque. Eso se prueba en prueba_ventana.
		std::vector<Nota> notas;
		for(const auto& n : frase)
			if(n.m.isNoteOnOrOff())
				notas.push_back(n);
		const auto base = tocar(*abrir(48000, 512), 48000, 512, 2, notas);
		for(const int b : {1, 17, 64, 441, 2048, 8192})
			probar("bloques de " + juce::String(b) + " suenan identico a los de 512", iguales(tocar(*abrir(48000, b), 48000, b, 2, notas), base, 90000));
		{
			const auto distancia = [](const auto& x) {
				float d = 0;
				for(int i = 0; i < 90000; ++i)
					d = std::max(d, std::abs(x.getSample(0, i) - x.getSample(1, i)));
				return d;
			};
			probar("nuevo suena, con A y B al centro", base.getMagnitude(0, 90000) > .01f && distancia(base) < .0001f);
			const auto p = abrir(48000, 512);
			parametro(*p, "A Pan").setValue(.3f);
			parametro(*p, "B Pan").setValue(.7f);
			probar("con A y B a los costados suena distinto de cada lado", distancia(tocar(*p, 48000, 512, 2, notas)) > .01f);
		}

		// Automatización y lados
		{
			auto p = abrir(48000, 512);
			std::printf("       parametros: ");
			for(auto* q : p->getParameters())
				if(!q->getName(64).startsWith("MIDI CC"))
					std::printf("%s [%s], ", q->getName(64).toRawUTF8(), q->getCurrentValueAsText().toRawUTF8());
			std::puts("");
			parametro(*p, "A Pan").setValue(0);
			parametro(*p, "B On").setValue(0);
			auto a = tocar(*p, 48000, 512, 1, {{.2, M::noteOn(1, 60, juce::uint8(100))}});
			probar("A solo y a la izquierda: derecha en cero", a.getMagnitude(0, 9600, 30000) > .01f && a.getMagnitude(1, 9600, 30000) == 0);
			parametro(*p, "A Volume").setValue(0);
			tocar(*p, 48000, 512, .2);
			probar("volumen en cero no suena", tocar(*p, 48000, 512, .2).getMagnitude(0, 9600) == 0);
		}

		// Los nombres, desde el DAW
		{
			auto p = abrir(48000, 512);
			const auto hay = [&](const char* n) { for(auto* q : p->getParameters()) if(q->getName(64) == n) return true; return false; };
			auto& tipo = parametro(*p, "FX2 Effect");
			tipo.setValueNotifyingHost(tipo.getValueForText("Reverb"));
			tocar(*p, 48000, 512, .1);
			const auto fin = juce::Time::getMillisecondCounter() + 3000;
			while(!hay("FX2 Reverb Mix") && juce::Time::getMillisecondCounter() < fin)
				juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
			probar("al cambiar el efecto, el DAW recibe el nombre nuevo de la perilla", hay("FX2 Reverb Mix") && !hay("FX2 Knob 2"));
		}

		// La voz, desde el DAW
		{
			auto p = abrir(48000, 512);
			int deVoz = 0;
			for(auto* q : p->getParameters())
				deVoz += q->getName(64).startsWith("A Op") || q->getName(64).startsWith("B Op");
			probar("los operadores se ven en el DAW", deVoz == 2 * 6 * 22);
			parametro(*p, "B On").setValue(0);
			const std::vector<Nota> larga{{0, M::noteOn(1, 60, juce::uint8(100))}};
			tocar(*p, 48000, 512, .5, larga);
			for(int n = 1; n <= 6; ++n)
				parametro(*p, ("A Op" + juce::String(n) + " On").toRawUTF8()).setValue(0);
			tocar(*p, 48000, 512, .5);	// el filtro de 10 Hz tarda en volver a cero
			const float mudo = tocar(*p, 48000, 512, .1).getMagnitude(0, 4000);
			for(int n = 1; n <= 6; ++n)
				parametro(*p, ("A Op" + juce::String(n) + " On").toRawUTF8()).setValue(1);
			tocar(*p, 48000, 512, .1);
			probar("automatizar la voz cambia la nota que suena", mudo == 0 && tocar(*p, 48000, 512, .1).getMagnitude(0, 4000) > .001f);
			parametro(*p, "A Algorithm").setValue(4 / 31.f);
			parametro(*p, "A Op2 Coarse").setValue(7 / 31.f);
			tocar(*p, 48000, 512, .1);
			const auto g = estado(*p);
			auto q = abrir(48000, 512);
			q->setStateInformation(g.getData(), int(g.getSize()));
			std::printf("       al reabrir: algoritmo %s, gruesa %s\n", parametro(*q, "A Algorithm").getCurrentValueAsText().toRawUTF8(), parametro(*q, "A Op2 Coarse").getCurrentValueAsText().toRawUTF8());
			probar("y al reabrir, el DAW lee la voz editada", estado(*q) == g && parametro(*q, "A Algorithm").getCurrentValueAsText() == "5" && parametro(*q, "A Op2 Coarse").getCurrentValueAsText() == "7");
		}

		// Los 577, uno por uno
		{
			auto p = abrir(48000, 512), q = abrir(48000, 512);
			const auto propios = [](auto& x) {
				std::vector<juce::AudioProcessorParameter*> r;
				for(auto* c : x.getParameters())
					if(const auto n = c->getName(64); n.startsWith("A ") || n.startsWith("B ") || n.startsWith("FX") || n == "Mode" || n == "Split Point" || n == "Pitch Bend Range" || n == "Output" || n.startsWith("Macro ") || n.startsWith("Mod "))
						r.push_back(c);	// JUCE suma otros, para la rueda y los demás MIDI
				return r;
			};
			const auto a = propios(*p), b = propios(*q);
			std::vector<juce::String> antes;
			for(auto* c : a)
				antes.push_back(c->getCurrentValueAsText());
			for(auto* c : a)
				c->setValue(c->getValue() > .5f ? .2f : .8f);
			tocar(*p, 48000, 512, .1);
			int cambiaron = 0, iguales = 0;
			const auto g = estado(*p);
			q->setStateInformation(g.getData(), int(g.getSize()));
			const bool seguido = estado(*q) == g;	// apenas se abre, sin haber tocado nada
			for(size_t i = 0; i < a.size(); ++i)
			{
				cambiaron += a[i]->getCurrentValueAsText() != antes[i];
				if(a[i]->getCurrentValueAsText() == b[i]->getCurrentValueAsText())
					++iguales;
				else
					std::printf("       %s: %s y %s\n", a[i]->getName(64).toRawUTF8(), a[i]->getCurrentValueAsText().toRawUTF8(), b[i]->getCurrentValueAsText().toRawUTF8());
			}
			probar("los controles llegan desde el DAW: " + juce::String(cambiaron) + ", y vuelven al reabrir: " + juce::String(iguales), a.size() == 577 && cambiaron == 577 && iguales == 577);
			probar("guardar justo despues de abrir no pierde nada", seguido);
		}

		// Guardar y reabrir el proyecto
		{
			auto p = abrir(44100, 512);
			const std::pair<const char*, float> cambios[] = {{"A Pan", .1f}, {"A Volume", .95f}, {"B Detune", .6f}, {"B Transpose", 43 / 72.f}, {"Mode", 1}, {"Split Point", .43f}};
			for(const auto& [n, v] : cambios)
				parametro(*p, n).setValue(v);
			tocar(*p, 44100, 512, .2);
			const auto guardado = estado(*p);
			const auto a = tocar(*p, 44100, 512, 2, frase);
			ajustes.deleteRecursively();	// otra PC: sin cartucho anotado
			auto q = abrir(44100, 512), nuevo = abrir(44100, 512);
			q->setStateInformation(guardado.getData(), int(guardado.getSize()));
			probar("vuelve el mismo estado", estado(*q) == guardado);
			bool bien = true;
			for(const auto& [n, v] : cambios)
				bien &= parametro(*q, n).getCurrentValueAsText() == parametro(*p, n).getCurrentValueAsText();
			probar("vuelven los controles", bien);
			auto p2 = abrir(44100, 512);
			p2->setStateInformation(guardado.getData(), int(guardado.getSize()));
			tocar(*q, 44100, 512, .2);
			tocar(*p2, 44100, 512, .2);
			const auto b = tocar(*q, 44100, 512, 2, frase), c = tocar(*p2, 44100, 512, 2, frase);
			probar("reabierto suena igual que antes de guardar, sin el .syx", iguales(a, b, 80000) && iguales(b, c, 80000) && a.getMagnitude(0, 80000) > .01f);
			tocar(*nuevo, 44100, 512, .2);
			probar("y no como uno nuevo", !iguales(a, tocar(*nuevo, 44100, 512, 2, frase), 80000));
			std::printf("       el estado ocupa %d bytes\n", int(guardado.getSize()));
			for(size_t n = 0; n < guardado.getSize(); n += 97)
				q->setStateInformation(guardado.getData(), int(n));
			q->setStateInformation("basura", 6);
			probar("un estado cortado o roto no lo cuelga", tocar(*q, 44100, 512, 1, frase).getMagnitude(0, 40000) > .01f);
		}

		// Play y stop del DAW
		{
			auto p = abrir(44100, 512);
			tocar(*p, 44100, 512, .5, {{.1, M::noteOn(1, 48, juce::uint8(100))}, {.1, M::controllerEvent(1, 64, 127)}});
			p->reset();
			tocar(*p, 44100, 512, 1);
			probar("reiniciar suelta las notas y el pedal", tocar(*p, 44100, 512, 1).getMagnitude(0, 40000) < 1e-4f);
			p->reset();
			const auto a = tocar(*p, 44100, 512, .5, {{0, M::noteOn(1, 60, juce::uint8(100))}});
			int i = 0;
			while(i < 20000 && std::abs(a.getSample(0, i)) < 1e-4f)
				++i;
			probar("la primera nota sale a los " + juce::String(i / 44.1, 2) + " ms", i / 44.1 < 3);
		}
		{
			auto p = abrir(44100, 512);
			Audio b(2, 512);
			juce::MidiBuffer m;
			for(int i = 0; i < 3000; ++i)
				m.addEvent(i % 2 ? M::noteOff(1, i / 2 % 128) : M::noteOn(1, i / 2 % 128, juce::uint8(90)), i * 512 / 3000);
			p->processBlock(b, m);
			tocar(*p, 44100, 512, 1);
			probar("3000 eventos en un bloque no dejan notas pegadas", tocar(*p, 44100, 512, 1).getMagnitude(0, 40000) < 1e-4f);
		}

		// Tiempo real, cada instancia en su hilo y con prioridad alta, como en un DAW. Tocan 16 notas por lado.
		const double porMs = ciclosPorMs();
		for(const int caso : {1, 2, 4, 8, -4})	// negativo: además, la voz automatizada en cada bloque
		{
			const int cuantas = std::abs(caso);
			const int bloque = 256;
			const double hz = 48000;
			std::atomic<int> tarde{0}, total{0};
			std::atomic<double> peor{0}, suma{0}, trabajo{0};
			std::vector<Plugin> ps;
			for(int i = 0; i < cuantas; ++i)
			{
				ps.push_back(abrir(hz, bloque));
				tocar(*ps.back(), hz, bloque, .1);
				ps.back()->setNonRealtime(false);
			}
			std::vector<std::array<juce::AudioProcessorParameter*, 2>> mueve;
			for(auto& q : ps)
				mueve.push_back({&parametro(*q, "A Op2 Level"), &parametro(*q, "B Op2 Level")});
			std::vector<std::thread> hilos;
			const auto inicio = Reloj::now() + std::chrono::milliseconds(50);
			for(int i = 0; i < cuantas; ++i)
				hilos.emplace_back([&, i] {
					SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
					Audio b(2, bloque);
					for(int k = 0; k < int(5 * hz / bloque); ++k)
					{
						juce::MidiBuffer midi;
						if(caso < 0)
						{
							mueve[size_t(i)][0]->setValue(float(k % 100) / 99);
							mueve[size_t(i)][1]->setValue(float(k % 100) / 99);
						}
						if(k % 8 == 0)
							midi.addEvent(M::noteOn(1, 36 + k / 8 * 7 % 48, juce::uint8(90)), 0);
						std::this_thread::sleep_until(inicio + std::chrono::microseconds(juce::int64(k * 1e6 * bloque / hz)));
						const double c = ciclos();
						const auto t = Reloj::now();
						ps[size_t(i)]->processBlock(b, midi);
						const double ms = std::chrono::duration<double, std::milli>(Reloj::now() - t).count();
						if(const double x = (ciclos() - c) / porMs; x > trabajo)
							trabajo = x;
						++total;
						tarde += ms > 1000 * bloque / hz;
						suma = suma + ms;
						if(ms > peor)
							peor = ms;
					}
				});
			for(auto& t : hilos)
				t.join();
			std::printf("       %d a la vez%s: medio %.2f, peor %.2f, peor sin interrupciones %.2f, de %.2f ms; tarde %d de %d\n", cuantas, caso < 0 ? ", con la voz automatizada" : "", suma / total, peor.load(), trabajo.load(), 1000 * bloque / hz, tarde.load(), total.load());
			probar("rinde en tiempo real", trabajo < 1000 * bloque / hz / 2 && (cuantas > 1 || tarde == 0));
		}

		// Un plugin nuevo, como lo abre cualquiera: con la performance de fábrica, aunque lo último haya sido otro cartucho
		{
			const auto guardado = estado(*abrir(48000, 512));
			_putenv_s("GB1_SIN_INICIO", "");
			const auto p = abrir(48000, 512);
			const auto dice = [&](const char* n) { return parametro(*p, n).getCurrentValueAsText(); };
			std::printf("       A Pan %s, B Pan %s, FX 1 %s\n", dice("A Pan").toRawUTF8(), dice("B Pan").toRawUTF8(), dice("FX1 Effect").toRawUTF8());
			probar("nuevo, arranca con la performance de fabrica", parametro(*p, "A Pan").getValue() == 0 && parametro(*p, "B Pan").getValue() == 1 && dice("FX1 Effect") == "Flanger" && estado(*p) != guardado);
			const auto a = tocar(*p, 48000, 512, 2, notas);
			float d = 0;
			for(int i = 0; i < 90000; ++i)
				d = std::max(d, std::abs(a.getSample(0, i) - a.getSample(1, i)));
			std::printf("       pico %.2f\n", a.getMagnitude(0, 90000));
			probar("suena, en estereo y sin pasarse", a.getMagnitude(0, 90000) > .05f && a.getMagnitude(0, 90000) < 1 && d > .05f);
			const auto q = abrir(48000, 512);
			q->setStateInformation(guardado.getData(), int(guardado.getSize()));
			probar("un proyecto guardado abre lo suyo, sin restos de la de fabrica", estado(*q) == guardado);
			_putenv_s("GB1_SIN_INICIO", "1");
		}

		for(int i = 0; i < 20; ++i)
		{
			auto p = abrir(44100, 256);
			std::unique_ptr<juce::AudioProcessorEditor> v(i % 2 ? p->createEditorIfNeeded() : nullptr);
			juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
			tocar(*p, 44100, 256, .05);
		}
		probar("20 veces abrir y cerrar, con y sin ventana", true);
	}
	catch(const std::exception& e)
	{
		std::printf("ERROR: %s\n", e.what());
		++fallas;
	}
	ajustes.deleteRecursively();
	std::printf(fallas ? "\n%d FALLAS\n" : "\nTodo bien\n", fallas);
	return fallas != 0;
}
