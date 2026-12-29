// Compara las performances de antes en el plugin de antes con las convertidas en el de ahora: cada control y el sonido.
// comparar_performances VST3_DE_ANTES VST3_DE_AHORA CARPETA_DE_ANTES CARPETA_DE_AHORA
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <cstdio>
#include <map>

using Plugin = std::unique_ptr<juce::AudioPluginInstance>;
using Audio = juce::AudioBuffer<float>;

static Plugin abrir(juce::AudioPluginFormatManager& f, const juce::String& ruta, const juce::File& performance)
{
	juce::OwnedArray<juce::PluginDescription> d;
	for(auto* x : f.getFormats())
		x->findAllTypesForFile(d, ruta);
	juce::String error;
	Plugin p = d.isEmpty() ? nullptr : f.createPluginInstance(*d[0], 48000, 512, error);
	juce::MemoryBlock m, x;
	if(!p || !performance.loadFileAsData(m))
		throw std::runtime_error("no abre");
	p->setNonRealtime(true);
	p->prepareToPlay(48000, 512);
	juce::XmlElement e("VST3PluginState");	// como guarda JUCE lo de un VST3
	e.createNewChildElement("IComponent")->addTextElement(m.toBase64Encoding());
	juce::AudioProcessor::copyXmlToBinary(e, x);
	p->setStateInformation(x.getData(), int(x.getSize()));
	juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
	return p;
}

static Audio tocar(juce::AudioPluginInstance& p)
{
	constexpr int B = 512, N = 48000 * 5 / B;
	Audio todo(2, N * B), b(2, B);
	for(int i = 0; i < N; ++i)
	{
		juce::MidiBuffer m;
		const auto nota = [&](int n, int cuando, int hasta, int v) {
			if(i == cuando) m.addEvent(juce::MidiMessage::noteOn(1, n, juce::uint8(v)), 0);
			if(i == hasta) m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
		};
		nota(45, 10, 300, 100); nota(60, 60, 300, 60); nota(67, 120, 300, 120);
		if(i == 200) m.addEvent(juce::MidiMessage::controllerEvent(1, 1, 100), 0);
		b.clear();
		p.processBlock(b, m);
		for(int c = 0; c < 2; ++c)
			todo.copyFrom(c, i * B, b, c, 0, B);
	}
	return todo;
}

// El nombre que se ve puede cambiar; el código, no
static juce::String codigo(const juce::AudioProcessorParameter* p) { return dynamic_cast<const juce::HostedAudioProcessorParameter&>(*p).getParameterID(); }

int main(int argc, char** argv)
{
	juce::ScopedJuceInitialiser_GUI juce;
	if(argc != 5) return 2;
	const auto ruta = [&](int i) { return juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[i])); };
	juce::AudioPluginFormatManager f;
	f.addDefaultFormats();
	int mal = 0;
	for(const auto& g : ruta(3).findChildFiles(juce::File::findFiles, false, "*.gb1"))
	{
		try
		{
			auto a = abrir(f, ruta(1).getFullPathName(), g), b = abrir(f, ruta(2).getFullPathName(), ruta(4).getChildFile(g.getFileName()));
			auto otra = abrir(f, ruta(1).getFullPathName(), g);
			const auto &p = a->getParameters(), &q = b->getParameters();
			std::map<juce::String, juce::AudioProcessorParameter*> ahora;	// puede haber nuevos; de los de antes no puede faltar ninguno
			for(auto* x : q)
				ahora[codigo(x)] = x;
			int distintos = 0;
			for(auto* x : p)
			{
				const auto y = ahora.find(codigo(x));
				const auto dice = y == ahora.end() ? juce::String("no esta") : y->second->getCurrentValueAsText();
				if(x->getCurrentValueAsText() != dice)
				{
					++distintos;
					std::printf("       %s: %s | %s\n", x->getName(80).toRawUTF8(), x->getCurrentValueAsText().toRawUTF8(), dice.toRawUTF8());
				}
			}
			const auto x = tocar(*a), y = tocar(*b), z = tocar(*otra);
			const auto difiere = [&](const Audio& u) {
				double d = 0, t = 0;
				for(int c = 0; c < 2; ++c)
					for(int i = 0; i < x.getNumSamples(); ++i)
						d += std::pow(double(x.getSample(c, i)) - u.getSample(c, i), 2), t += std::pow(double(x.getSample(c, i)), 2);
				return 10 * std::log10((d + 1e-20) / (t + 1e-20));
			};
			const double nivel = juce::Decibels::gainToDecibels(double(y.getRMSLevel(0, 0, y.getNumSamples()) + y.getRMSLevel(1, 0, y.getNumSamples())) / (x.getRMSLevel(0, 0, x.getNumSamples()) + x.getRMSLevel(1, 0, x.getNumSamples())));
			std::printf("%s  %s: controles distintos %d; pico %.2f; nivel %+.2f dB; diferencia %.0f dB (la de antes contra si misma %.0f)\n", distintos ? "MAL  " : "bien ", g.getFileName().toRawUTF8(), distintos, x.getMagnitude(0, x.getNumSamples()), nivel, difiere(y), difiere(z));
			mal += distintos != 0;
		}
		catch(const std::exception& e) { std::printf("MAL    %s: %s\n", g.getFileName().toRawUTF8(), e.what()); ++mal; }
	}
	return mal != 0;
}
