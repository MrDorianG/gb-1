// Las fotos del manual, sólo con lo que trae GB-1. Se compila si se la pide: --target fotos_manual
// Uso: fotos_manual <carpeta para las fotos>
// Licencia: GPL v3.
#include "../plugin/tests/prueba_panel.h"

#include "procesador.h"
#include "ventana.h"

using P = juce::Point<float>;

static void tocar(Procesador& p, const std::vector<int>& notas)
{
	juce::AudioBuffer<float> b(2, 512);
	for(int i = 0; i < 40; ++i)
	{
		juce::MidiBuffer m;
		if(i == 0)
			for(const int n : notas)
				m.addEvent(juce::MidiMessage::noteOn(1, n, juce::uint8(100)), 0);
		p.processBlock(b, m);
	}
}

struct Sesion
{
	Procesador p;
	std::unique_ptr<juce::AudioProcessorEditor> e;
	explicit Sesion(const juce::String& performance, const std::vector<int>& notas = {48, 60, 63, 67, 70})
	{
		p.arrancar();
		if(performance.isNotEmpty())
			for(const auto& x : Procesador::leerPerformances())
				if(x.nombre() == performance)
					probar("abre " + performance, p.abrirPerformance(x.archivo));
		p.prepareToPlay(48000, 512);
		e.reset(p.createEditor());
		v().setSize(1240, 790);
		tocar(p, notas);
		esperarA([&] { return !v().cartuchos.leyendo(); });
		esperar(150);
	}
	Ventana& v() { return dynamic_cast<Ventana&>(*e); }
};

int main(const int argc, char** argv)
{
	if(argc < 2)
		return 2;
	const juce::ScopedJuceInitialiser_GUI juceVive;
	const auto fotos = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
	fotos.createDirectory();
	const juce::String carpeta = "Garyware-fotos-manual";
	_putenv_s("GB1_AJUSTES", carpeta.toRawUTF8());
	const auto ajustes = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(carpeta);
	ajustes.deleteRecursively();
	const auto sacar = [&](Ventana& v, const juce::String& n) { esperar(100); foto(v, fotos.getChildFile(n + ".png"), 1.5f); };

	{
		Sesion s({});
		auto& v = s.v();
		sacar(v, "main");
		v.pestana(Ventana::Matrix);
		sacar(v, "matrix");
		// una fuente en el aire, arriba de la perilla
		v.pestana(Ventana::Main);
		auto& f = *v.placa.fuentes[1];
		const auto a = f.getLocalBounds().toFloat().getCentre();
		const auto b = f.getLocalPoint(&v.a.pan, v.a.pan.getLocalBounds().toFloat().getCentre() - P(0, 14));
		f.mouseDown(mouse(f, a, a));
		for(int i = 1; i <= 8; ++i)
			f.mouseDrag(mouse(f, a + (b - a) * (float(i) / 8), a));
		sacar(v, "arrastrar");
		f.mouseUp(mouse(f, b, a));
		sacar(v, "asignada");
		v.placa.elegir(mod::Env1);
		v.forma(true);
		sacar(v, "envolvente");
		v.forma(false);
		v.placa.elegir(mod::Lfo2);
		v.forma(true);
		sacar(v, "forma");
	}
	{
		Sesion s({});
		auto& v = s.v();
		v.biblioteca(panel::Biblioteca::Performances);
		sacar(v, "performances");
		v.biblioteca(panel::Biblioteca::A);
		esperarA([&] { return !v.elegir.nombres.items().empty(); });
		sacar(v, "biblioteca");
	}
	{
		Sesion s({});
		auto& v = s.v();
		clic(v.guarda);
		v.presets.nombre.setText("My first sound", true);
		v.presets.autor.setText("Gary", true);
		sacar(v, "guardar");
	}
	{
		Sesion s({}, {40, 43, 72, 76});
		auto& v = s.v();
		clic(v.split);
		sacar(v, "split");
	}
	const auto parte = [&](Ventana& v, const juce::Component& c, const juce::String& n) {	// un pedazo del panel, más grande
		esperar(100);
		const auto f = fotos.getChildFile(n + ".png");
		f.deleteFile();
		juce::FileOutputStream sale(f);
		juce::PNGImageFormat().writeImageToStream(v.createComponentSnapshot(v.getLocalArea(&c, c.getLocalBounds()).getIntersection(v.getLocalBounds()), true, 2.4f), sale);
	};
	{	// cada efecto, como viene
		Sesion s({});
		auto& v = s.v();
		v.pestana(Ventana::Effects);
		auto& m = *v.modulos.modulos[0];
		const auto uno = [&](const juce::String& n) { tocar(s.p, {36, 48, 60, 67}); parte(v, m, "fx-" + n); };
		for(int t = fx::Chorus; t < fx::Tipos; ++t)
		{
			s.p.ponerEfecto(0, t);
			uno(juce::String(fx::ficha(t).nombre).toLowerCase());
		}
		s.p.ponerEfecto(0, fx::Compressor);
		for(int k = 0; k < fx::comp::Modos; ++k)
		{
			uno("compressor-" + juce::String(k));
			m.tipoDespues.onClick();
		}
	}
	{	// la placa de abajo, con cada clase de fuente
		Sesion s({});
		auto& v = s.v();
		for(const auto& [f, n] : {std::pair<int, const char*>{mod::Lfo1, "lfo"}, {mod::Env1, "env"}, {mod::Rnd1, "rnd"}})
		{
			v.placa.elegir(f);
			parte(v, v.placa, juce::String("placa-") + n);
		}
	}
	for(const char* n : {"Mark I", "Crystal EP", "Night Runner", "Millennia", "Rain Ritual", "Fantasia"})
	{
		Sesion s(n);
		auto& v = s.v();
		const auto corto = juce::String(n).removeCharacters(" ").toLowerCase();
		v.pestana(Ventana::Effects);
		sacar(v, "efectos-" + corto);
		v.pestana(Ventana::Edit);
		sacar(v, "edit-" + corto);
		if(corto == "crystalep")
			parte(v, v, "edit-grande");
	}
	ajustes.deleteRecursively();
	return fallas != 0;
}
