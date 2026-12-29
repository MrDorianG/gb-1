#include "procesador.h"

#include "ventana.h"

#include <BinaryData.h>

namespace
{
constexpr char Marca[4] = {'G', 'B', '1', 14};	// la última es la versión: se sube cuando cambia el formato o lo que significa un valor. Qué trajo cada una: docs/pendientes.md
constexpr char PrimeraIgual = 10;	// desde ésta se guarda lo mismo y en el mismo orden: abre, pero sus valores no se corrigen. Lo anterior no se abre
constexpr int MaxEventos = 512;
constexpr size_t MaxPasos = 100;
constexpr float OutMinimo = -60, OutMaximo = 6;

juce::NormalisableRange<float> rangoOut()	// con 0 dB a tres cuartos del recorrido
{
	return {OutMinimo, OutMaximo, .1f, std::log(.75f) / std::log(-OutMinimo / (OutMaximo - OutMinimo))};
}

juce::String textoOut(float db, int)
{
	const juce::String menos(juce::CharPointer_UTF8("\xe2\x88\x92"));
	if(db <= OutMinimo)
		return menos + "inf dB";
	const int d = juce::roundToInt(db * 10);
	return (d < 0 ? menos : d > 0 ? juce::String("+") : juce::String()) + (d % 10 ? juce::String(std::abs(d) / 10.f, 1) : juce::String(std::abs(d) / 10)) + " dB";
}

float leerOut(const juce::String& s)
{
	const auto t = s.replace(juce::CharPointer_UTF8("\xe2\x88\x92"), "-").toLowerCase();
	return t.contains("inf") ? OutMinimo : t.retainCharacters("0123456789.-").getFloatValue();
}

juce::String nombreNota(int n, int)
{
	return juce::MidiMessage::getMidiNoteName(n, true, true, 5);	// la 60 es C5, como en FL
}
}

Procesador::Procesador() : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
	using Atributos = juce::AudioParameterFloatAttributes;
	const auto entero = [](float v, int) { return juce::String(juce::roundToInt(v)); };
	for(int i = 0; i < 2; ++i)
	{
		const juce::String id = i ? "b_" : "a_", n = i ? "B " : "A ";
		const auto p = [](const juce::String& s) { return juce::ParameterID(s, 1); };
		auto& l = lado[i];
		addParameter(l.on = new juce::AudioParameterBool(p(id + "on"), n + "On", true));
		addParameter(l.vol = new juce::AudioParameterFloat(p(id + "vol"), n + "Volume", {0, 100}, 80, Atributos().withLabel("%").withStringFromValueFunction(entero)));
		addParameter(l.pan = new juce::AudioParameterFloat(p(id + "pan"), n + "Pan", {-100, 100}, 0,
			Atributos().withStringFromValueFunction([](float v, int) {
				const int x = juce::roundToInt(v);
				return x ? (x < 0 ? "L " : "R ") + juce::String(std::abs(x)) : juce::String("Center");
			}).withValueFromStringFunction([](const juce::String& s) {
				const auto t = s.trim().toUpperCase();
				const float v = t.retainCharacters("0123456789.-").getFloatValue();
				return t.startsWithChar('L') ? -v : v;
			})));
		addParameter(l.cents = new juce::AudioParameterFloat(p(id + "cents"), n + "Detune", {-50, 50}, 0, Atributos().withLabel("c").withStringFromValueFunction(entero)));
		// Antes era Octave: conserva el nombre interno y se guarda en octavas, así lo ya hecho abre igual
		addParameter(l.transpose = new juce::AudioParameterFloat(p(id + "octava"), n + "Transpose", {-3, 3, 1 / 12.f}, 0,
			Atributos().withStringFromValueFunction([](float v, int) { return modula::semitonos(std::round(v * 12)); })
				.withValueFromStringFunction([](const juce::String& s) { return s.replace(juce::CharPointer_UTF8("\xe2\x88\x92"), "-").getFloatValue() / 12; })));
	}
	addParameter(modo = new juce::AudioParameterChoice(juce::ParameterID("modo", 1), "Mode", {"Dual", "Split"}, 0));
	addParameter(corte = new juce::AudioParameterInt(juce::ParameterID("corte", 1), "Split Point", 0, 127, 60, juce::AudioParameterIntAttributes().withStringFromValueFunction(nombreNota)));
	const auto anotar = [this](int desde) {
		for(int i = desde; i < getParameters().size(); ++i)
			m_mezcla.push_back(static_cast<juce::RangedAudioParameter*>(getParameters()[i]));
	};
	anotar(0);
	for(int i = 0; i < 2; ++i)	// al final, para que los de la fase 3 sigan en su lugar
	{
		m_voz[i].escribir(Voz());
		for(auto& q : controlesDeVoz(m_voz[i], i))
		{
			m_controles[i].push_back(q.get());
			addParameter(q.release());
		}
	}
	// Los efectos. Se guardan como la mezcla: un proyecto anterior no los tiene y abre con todos vacíos.
	const int primero = getParameters().size();
	juce::StringArray tipos, divisiones;
	for(int t = 0; t < fx::Tipos; ++t)	// todos desde el principio: si la lista creciera, la automatización guardada apuntaría a otro
		tipos.add(fx::ficha(t).nombre);
	for(int d = 0; d < fx::Divisiones; ++d)
		divisiones.add(fx::division(d));
	const auto perillaFx = [&](const int i, const int k) {
		auto& e = efecto[i];
		const auto n = juce::String(i + 1), c = juce::String(k + 1);
		const auto texto = [tipo = e.tipo, k](float v, int) {
			const auto& q = fx::ficha(tipo->getIndex()).p[size_t(k)];
			return q.texto ? juce::String(juce::CharPointer_UTF8(q.texto(v).c_str())) : juce::String(juce::roundToInt(v));
		};
		auto* q = new modula::PerillaConNombre(juce::ParameterID("fx" + n + "_p" + c, 1), "FX" + n + " Knob " + c, {0, 100}, 0, Atributos().withStringFromValueFunction(texto));
		q->nombrar = [tipo = e.tipo, k, vacia = q->name, n] {
			const auto& f = fx::ficha(tipo->getIndex());
			const auto* r = f.p[size_t(k)].rotulo;
			return r ? "FX" + n + " " + f.nombre + " " + juce::String(juce::CharPointer_UTF8(r)) : vacia;
		};
		addParameter(e.p[size_t(k)] = q);
	};
	const auto crear = [&](const int i) {
		const auto n = juce::String(i + 1);
		const auto p = [&](const juce::String& s) { return juce::ParameterID("fx" + n + "_" + s, 1); };
		auto& e = efecto[i];
		addParameter(e.tipo = new juce::AudioParameterChoice(p("tipo"), "FX" + n + " Effect", tipos, fx::Vacio));
		addParameter(e.on = new juce::AudioParameterBool(p("on"), "FX" + n + " On", true));
		addParameter(e.de = new juce::AudioParameterChoice(p("de"), "FX" + n + " Side", {"A", "A + B", "B"}, fx::Ambos));
		addParameter(e.sync = new juce::AudioParameterBool(p("sync"), "FX" + n + " Tempo Sync", false));
		addParameter(e.div = new juce::AudioParameterChoice(p("div"), "FX" + n + " Division", divisiones, fx::DivisionInicial));
		for(int k = 0; k < 5; ++k)
			perillaFx(i, k);
	};
	for(int i = 0; i < 4; ++i)
		crear(i);
	addParameter(out = new juce::AudioParameterFloat(juce::ParameterID("out", 1), "Output", rangoOut(), 0, Atributos().withStringFromValueFunction(textoOut).withValueFromStringFunction(leerOut)));
	const int deMod = getParameters().size();
	modulos.crear(*this);
	for(int i = 0; i < modula::Parametros::Primeros; ++i)
		m_deModulacion[size_t(i)] = getParameters()[deMod + i];
	jassert(getParameters().size() == deMod + modula::Parametros::Primeros);
	addParameter(efectos = new juce::AudioParameterBool(juce::ParameterID("fx_on", 1), "FX All On", true));	// los nuevos, siempre al final
	for(int i = 4; i < fx::Lugares; ++i)	// el quinto y el sexto llegaron después
		crear(i);
	for(int i = 0; i < fx::Lugares; ++i)	// la sexta perilla: en un proyecto de antes queda en 0, y el Phaser suena como sonaba
		perillaFx(i, 5);
	for(int i = 0; i < 2; ++i)	// un proyecto de antes no los tiene: abre con Mono y Glide apagados y dos semitonos de bend
	{
		const juce::String id = i ? "b_" : "a_", n = i ? "B " : "A ";
		addParameter(lado[i].mono = new juce::AudioParameterBool(juce::ParameterID(id + "mono", 1), n + "Mono", false));
		addParameter(lado[i].glide = new juce::AudioParameterInt(juce::ParameterID(id + "glide", 1), n + "Glide", 0, 99, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return v ? juce::String(v) : juce::String("Off"); })));
	}
	addParameter(rangoBend = new juce::AudioParameterInt(juce::ParameterID("bend", 1), "Pitch Bend Range", 1, 24, 2, juce::AudioParameterIntAttributes().withLabel("semitones")));
	// El Compressor: sus perillas de más, el modo y los puntos de la pantalla. A los puntos no los mueve la modulación.
	for(int i = 0; i < fx::Lugares; ++i)
	{
		for(int k = 6; k < fx::Perillas; ++k)
			perillaFx(i, k);
		auto& e = efecto[i];
		const juce::String n(i + 1);
		juce::StringArray modos;
		for(const auto* m : fx::comp::Nombre)
			modos.add(m);
		addParameter(e.modo = new juce::AudioParameterChoice(juce::ParameterID("fx" + n + "_comp", 1), "FX" + n + " Comp Mode", modos, 0));
		constexpr const char* Banda[][2] = {{"low", "Low"}, {"mid", "Mid"}, {"high", "High"}, {"one", "1 Band"}};
		constexpr const char* Punto[][2] = {{"dt", "Down Threshold"}, {"dr", "Down Ratio"}, {"ut", "Up Threshold"}, {"ur", "Up Ratio"}};
		for(size_t b = 0; b < fx::comp::Bandas; ++b)
			for(size_t k = 0; k < fx::comp::Puntos; ++k)
			{
				const bool razon = k % 2 != 0;
				const auto l = fx::comp::DeUmbral[k / 2];
				addParameter(e.puntos[b][k] = new juce::AudioParameterFloat(juce::ParameterID("fx" + n + "_" + Banda[b][0] + "_" + Punto[k][0], 1), "FX" + n + " Comp " + Banda[b][1] + " " + Punto[k][1],
					razon ? juce::NormalisableRange<float>(0, 100) : juce::NormalisableRange<float>(l.desde, l.hasta), fx::comp::Iniciales[b][k],
					Atributos().withStringFromValueFunction([razon](float v, int) { return juce::String(razon ? fx::comp::razon(v) : fx::comp::db(v)); })));
			}
	}
	const int deRnd = getParameters().size();
	modulos.crearMas(*this);
	for(int i = modula::Parametros::Primeros; i < modula::Parametros::Cuantos; ++i)
		m_deModulacion[size_t(i)] = getParameters()[deRnd + i - modula::Parametros::Primeros];
	anotar(primero);
	m_eventos.reserve(MaxEventos);
	for(size_t i = 0; i < mod::Macros; ++i)
		modulos.mac[i]->nombrar = [this, i, suyo = modulos.mac[i]->name] {
			const std::lock_guard traba(m_mutex);
			const auto& n = m_modulacion.nombres[i];
			return n == suyo ? suyo : suyo + ": " + n;
		};
	for(auto& e : efecto)
		e.tipo->addListener(this);

	using D = mod::Destino;
	for(int i = 0; i < 2; ++i)
	{
		const auto lado8 = int8_t(i);
		m_destinos[lado[i].pan->paramID] = {D::Mezcla, lado8, mod::Pan};
		m_destinos[lado[i].vol->paramID] = {D::Mezcla, lado8, mod::Vol};
		m_destinos[lado[i].cents->paramID] = {D::Mezcla, lado8, mod::Cents};
		m_destinos[lado[i].transpose->paramID] = {D::Mezcla, lado8, mod::Transpose};
		for(int b = 0; b < 145; ++b)
			if(modulable(b))
				m_destinos[control(i, b).paramID] = {D::DeVoz, lado8, int16_t(b)};
	}
	for(int i = 0; i < fx::Lugares; ++i)
		for(int k = 0; k < fx::Perillas; ++k)
			m_destinos[efecto[i].p[size_t(k)]->paramID] = {D::Efecto, 0, int16_t(i * fx::Perillas + k)};
	const auto perilla = [this](juce::RangedAudioParameter* p, int cual) { m_destinos[p->paramID] = {D::Perilla, 0, int16_t(cual)}; };
	for(int i = 0; i < mod::Lfos; ++i)
	{
		const auto& l = modulos.lfo[size_t(i)];
		juce::RangedAudioParameter* const p[] = {l.rate, l.fase, l.dem, l.ent, l.sua, l.cant};
		for(int k = 0; k < mod::DeLfo; ++k)
			perilla(p[k], mod::perillaLfo(i, k));
	}
	for(int i = 0; i < mod::Envs; ++i)
		for(int k = 0; k < mod::DeEnv; ++k)
			perilla(modulos.env[size_t(i)].p[size_t(k)], mod::perillaEnv(i, k));
	for(int i = 0; i < mod::Rnds; ++i)
	{
		const auto& r = modulos.rnd[size_t(i)];
		juce::RangedAudioParameter* const p[] = {r.rate, r.sua, r.dem, r.ent};
		for(int k = 0; k < mod::DeRnd; ++k)
			perilla(p[k], mod::perillaRnd(i, k));
	}
	for(int i = 0; i < mod::Macros; ++i)
		perilla(modulos.mac[size_t(i)], mod::perillaMac(i));

	// Arranca con el último cartucho: A en el primer preset y B en el segundo
	const auto ruta = juce::PropertiesFile(opciones()).getValue("cartucho");
	if(juce::File::isAbsolutePath(ruta) && juce::File(ruta).existsAsFile() && abrirCartucho(0, ruta) && abrirCartucho(1, ruta))
		elegir(1, 1);
}

Procesador::~Procesador()
{
	for(auto& e : efecto)
		e.tipo->removeListener(this);
	cancelPendingUpdate();
}

void Procesador::arrancar()
{
	const juce::String nombre("EP Flanger");
	leer(BinaryData::EP_Flanger_gb1, BinaryData::EP_Flanger_gb1Size, &nombre);
}

juce::PropertiesFile::Options Procesador::opciones()
{
	juce::PropertiesFile::Options o;
	o.applicationName = "GB-1";
	o.folderName = juce::SystemStats::getEnvironmentVariable("GB1_AJUSTES", "Garyware");	// otra carpeta para las pruebas
	o.filenameSuffix = "ajustes";
	return o;
}

// ---- Presets ---------------------------------------------------------------

Procesador::Info Procesador::info(const int i) const
{
	const auto v = voz(i);
	const std::lock_guard traba(m_mutex);
	const auto& o = m_origen[i];
	return {o.cartucho, o.preset, juce::String(v.nombre()).trim(), v.p[134], o.mia, o.original, v != o.original};
}

bool Procesador::abrirCartucho(const int i, const juce::File& f)
{
	juce::MemoryBlock d;
	if(f.getSize() > 1 << 20 || !f.loadFileAsData(d))
		return false;
	const auto banco = leerBanco(static_cast<const uint8_t*>(d.getData()), d.getSize());
	if(!banco)
		return false;
	poner(i, f, *banco, 0);
	return true;
}

void Procesador::poner(const int i, const juce::File& f, const Banco& banco, const int preset)
{
	{
		const std::lock_guard traba(m_mutex);
		auto& o = m_origen[i];
		const int n = juce::jlimit(0, 31, preset);
		if(*o.banco != banco)
			o.banco = std::make_shared<Banco>(banco);
		o.cartucho = f.getFileNameWithoutExtension();
		o.preset = n;
		o.mia = {};
		o.original = banco[size_t(n)];
		sonar(i, o.original);
	}
	juce::PropertiesFile p(opciones());
	if(p.getValue("cartucho") != f.getFullPathName())
	{
		p.setValue("cartucho", f.getFullPathName());
		p.saveIfNeeded();
	}
	avisar();
}

void Procesador::elegir(const int i, const int preset)
{
	{
		const std::lock_guard traba(m_mutex);
		auto& o = m_origen[i];
		o.preset = juce::jlimit(0, 31, preset);
		o.mia = {};
		o.original = (*o.banco)[size_t(o.preset)];
		sonar(i, o.original);
	}
	avisar();
}

void Procesador::sonar(const int i, const Voz& v)
{
	m_voz[i].escribir(v);
	m_otra[i] = true;
}

void Procesador::avisar()
{
	updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true).withProgramChanged(true));
	sendChangeMessage();
}

void Procesador::ponerEfecto(const int lugar, const int tipo)
{
	const auto poner = [](juce::RangedAudioParameter& p, float v) {
		p.beginChangeGesture();
		p.setValueNotifyingHost(p.convertTo0to1(v));
		p.endChangeGesture();
	};
	auto& e = efecto[lugar];
	if(auto m = modulacion(); e.tipo->getIndex() != tipo && std::erase_if(m.filas, [&](const Fila& f) { return f.destino.startsWith("fx" + juce::String(lugar + 1) + "_"); }))
		modulacion(std::move(m));
	poner(*e.tipo, float(tipo));	// primero: así el que sale termina de apagarse con los valores que tenía
	for(int k = 0; k < fx::Perillas; ++k)
		poner(*e.p[size_t(k)], fx::ficha(tipo).p[size_t(k)].inicial);
	if(tipo == fx::Compressor)
	{
		poner(*e.modo, 0);
		for(size_t b = 0; b < fx::comp::Bandas; ++b)
			for(size_t k = 0; k < fx::comp::Puntos; ++k)
				poner(*e.puntos[b][k], fx::comp::Iniciales[b][k]);
	}
	poner(*e.sync, 0);
	poner(*e.div, float(fx::DivisionInicial));
	poner(*e.on, 1);
}

void Procesador::moverEfecto(const int de, const int a)
{
	if(de == a || de < 0 || a < 0 || de >= fx::Lugares || a >= fx::Lugares)
		return;
	std::array<int, fx::Lugares> viene{};	// en cada lugar, el que estaba en cuál
	for(int i = 0; i < fx::Lugares; ++i)
		viene[size_t(i)] = i;
	const auto b = viene.begin();
	if(de < a)
		std::rotate(b + de, b + de + 1, b + a + 1);
	else
		std::rotate(b + a, b + de, b + de + 1);

	const auto todos = [this](int i) {	// el tipo primero, como en ponerEfecto
		auto& e = efecto[i];
		std::vector<juce::RangedAudioParameter*> l{e.tipo, e.on, e.de, e.sync, e.div};
		l.insert(l.end(), e.p.begin(), e.p.end());
		l.push_back(e.modo);
		for(auto& b : e.puntos)
			l.insert(l.end(), b.begin(), b.end());
		return l;
	};
	std::array<std::vector<float>, fx::Lugares> habia;
	for(int i = 0; i < fx::Lugares; ++i)
		for(const auto* p : todos(i))
			habia[size_t(i)].push_back(p->getValue());
	for(size_t k = 0; k < habia[0].size(); ++k)
		for(int i = 0; i < fx::Lugares; ++i)
			if(auto* const p = todos(i)[k]; p->getValue() != habia[size_t(viene[size_t(i)])][k])
			{
				p->beginChangeGesture();
				p->setValueNotifyingHost(habia[size_t(viene[size_t(i)])][k]);
				p->endChangeGesture();
			}

	auto m = modulacion();
	bool cambia = false;
	for(auto& f : m.filas)
		for(int i = 0; i < fx::Lugares; ++i)
			if(const auto antes = "fx" + juce::String(viene[size_t(i)] + 1) + "_"; viene[size_t(i)] != i && f.destino.startsWith(antes))
			{
				f.destino = "fx" + juce::String(i + 1) + "_" + f.destino.substring(antes.length());
				cambia = true;
				break;
			}
	if(cambia)
		modulacion(std::move(m));
}

void Procesador::iniciar(const int i)
{
	const auto& l = lado[i];
	for(auto* q : std::initializer_list<juce::RangedAudioParameter*>{l.vol, l.pan, l.cents, l.transpose, l.mono, l.glide})
		if(q->getValue() != q->getDefaultValue())
		{
			q->beginChangeGesture();
			q->setValueNotifyingHost(q->getDefaultValue());
			q->endChangeGesture();
		}
	if(auto m = modulacion(); std::erase_if(m.filas, [&](const Fila& f) { return f.destino.startsWith(i ? "b_" : "a_"); }))
		modulacion(std::move(m));
	{
		const std::lock_guard traba(m_mutex);
		m_origen[i] = {};
		sonar(i, {});
	}
	avisar();
}

void Procesador::copiar(const int desde)
{
	{
		const std::lock_guard traba(m_mutex);
		m_origen[1 - desde] = m_origen[desde];
		sonar(1 - desde, voz(desde));
	}
	avisar();
}

void Procesador::copiarOperador(const int i, const int op)
{
	std::array<int, DeOperador> v;
	for(int k = 0; k < DeOperador; ++k)
		v[size_t(k)] = control(i, (6 - op) * DeOperador + k).leer();
	m_operador = {op, v};
}

void Procesador::pegarOperador(const int i, const int op, const bool soloEnvolvente)
{
	if(!m_operador)
		return;
	for(int k = 0; k < (soloEnvolvente ? 8 : DeOperador); ++k)	// lo primero son los cuatro Rate y los cuatro Level
		if(auto& c = control(i, (6 - op) * DeOperador + k); c.leer() != m_operador->second[size_t(k)])
		{
			c.beginChangeGesture();
			c.setValueNotifyingHost(float(m_operador->second[size_t(k)]) / float(c.getNumSteps() - 1));
			c.endChangeGesture();
		}
}

// ---- Modulación ------------------------------------------------------------

Modulacion Procesador::modulacion() const
{
	const std::lock_guard traba(m_mutex);
	return m_modulacion;
}

mod::Destino Procesador::destino(const juce::String& id) const
{
	const auto d = m_destinos.find(id);
	return d == m_destinos.end() ? mod::Destino{} : d->second;
}

void Procesador::conectar(Modulacion m)
{
	if(m.nombres != m_modulacion.nombres)
		triggerAsyncUpdate();	// avisa después, ya sin m_mutex
	if(m.filas.size() > size_t(mod::Conexiones))
		m.filas.resize(size_t(mod::Conexiones));
	m_modulacion = std::move(m);
	m_mapa.n = int(m_modulacion.filas.size());
	for(size_t i = 0; i < m_modulacion.filas.size(); ++i)	// cada fila queda en su lugar, aunque no suene: así se la encuentra al dibujar
	{
		const auto& f = m_modulacion.filas[i];
		m_mapa.c[i] = {mod::Fuente(std::max(f.fuente, 0)), f.fuente < 0 ? mod::Destino{} : destino(f.destino), f.cantidad, f.bipolar, f.muda};
	}
	m_mapa.formas = m_modulacion.formas;
	m_mapa.dobleces = m_modulacion.dobleces;
	m_otroMapa = true;
}

void Procesador::modulacion(Modulacion m)
{
	{
		const std::lock_guard traba(m_mutex);
		if(m == m_modulacion)
			return;
		conectar(std::move(m));
	}
	if(!m_antes)	// en medio de un arrastre se avisa una sola vez, al terminar
		updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
	sendChangeMessage();
}

juce::File Procesador::carpetaFormas() { return opciones().getDefaultFile().getSiblingFile("GB-1 Shapes"); }

void Procesador::leerFormas()
{
	formasMias.clear();
	for(const auto& f : carpetaFormas().findChildFiles(juce::File::findFiles, false, "*.gbshape"))
	{
		juce::MemoryBlock d;
		if(f.getSize() > 4096 || !f.loadFileAsData(d))
			continue;
		const auto g = modula::leerForma(d.getData(), d.getSize());
		const auto& trae = modula::formasFabrica();
		if(g && std::none_of(trae.begin(), trae.end(), [&](const auto& x) { return x.forma == *g && x.nombre.equalsIgnoreCase(f.getFileNameWithoutExtension()); }))	// una copia de las que vienen no sale dos veces
			formasMias.push_back({f, *g});
	}
	std::sort(formasMias.begin(), formasMias.end(), [](const auto& a, const auto& b) { return a.nombre().compareNatural(b.nombre()) < 0; });
}

bool Procesador::guardarForma(const int lfo, const juce::String& pedido)
{
	const auto carpeta = carpetaFormas();
	if(!carpeta.createDirectory())
		return false;
	auto base = juce::File::createLegalFileName(pedido.trim()).trim().trimCharactersAtEnd(". ");
	if(base.isEmpty())
		base = "My shape";
	const auto hay = [&](const juce::String& n) {
		for(int i = 0; i < modula::Formas; ++i)
			if(n.equalsIgnoreCase(modula::nombreForma(i)))
				return true;
		for(const auto& x : modula::formasFabrica())
			if(n.equalsIgnoreCase(x.nombre))
				return true;
		return n.equalsIgnoreCase("Custom") || carpeta.getChildFile(n + ".gbshape").exists();
	};
	auto n = base;
	for(int i = 1; hay(n); ++i)
		n = base + "_" + juce::String(i);
	juce::MemoryOutputStream s;
	s.write(modula::MarcaForma, 4);
	modula::escribir(modulacion().formas[size_t(lfo)], s);
	const bool bien = carpeta.getChildFile(n + ".gbshape").replaceWithData(s.getData(), s.getDataSize());
	leerFormas();
	return bien;
}

bool Procesador::borrarForma(const int i)
{
	const bool bien = i >= 0 && size_t(i) < formasMias.size() && formasMias[size_t(i)].archivo.moveToTrash();
	leerFormas();
	return bien;
}

juce::String Procesador::nombreForma(const mod::Forma& f) const
{
	if(const int i = modula::cual(f); i >= 0)
		return modula::nombreForma(i);
	for(const auto& x : modula::formasFabrica())
		if(x.forma == f)
			return x.nombre;
	for(const auto& m : formasMias)
		if(m.forma == f)
			return m.nombre();
	return "Custom";
}

static std::array<juce::RangedAudioParameter*, 9> deLfo(const modula::Lfo& q) { return {q.rate, q.fase, q.dem, q.ent, q.sua, q.sync, q.div, q.modo, q.cant}; }

void Procesador::copiarLfo(const int i)
{
	m_copiado.emplace();
	m_copiado->first = modulacion().formas[size_t(i)];
	const auto q = deLfo(modulos.lfo[size_t(i)]);
	for(size_t k = 0; k < q.size(); ++k)
		m_copiado->second[k] = q[k]->getValue();
}

void Procesador::pegarLfo(const int i)
{
	if(!m_copiado)
		return;
	empezarCambio();
	auto m = modulacion();
	m.formas[size_t(i)] = m_copiado->first;
	modulacion(std::move(m));
	const auto q = deLfo(modulos.lfo[size_t(i)]);
	for(size_t k = 0; k < q.size(); ++k)
		if(q[k]->getValue() != m_copiado->second[k])
		{
			q[k]->beginChangeGesture();
			q[k]->setValueNotifyingHost(m_copiado->second[k]);
			q[k]->endChangeGesture();
		}
	terminarCambio();
}

bool Procesador::acepta(const int fuente, const juce::String& id) const
{
	const auto d = destino(id);
	if(!mod::acepta(mod::Fuente(fuente), d))
		return false;
	if(d.que != mod::Destino::Efecto)
		return true;
	const auto& q = fx::ficha(efecto[d.cual / fx::Perillas].tipo->getIndex()).p[size_t(d.cual % fx::Perillas)];
	return q.rotulo && !q.opciones;
}

std::vector<Procesador::Grupo> Procesador::destinos() const
{
	std::vector<Grupo> r;
	struct Nombre { int byte; const char* n; };
	constexpr Nombre Op[] = {{0, "Env rate 1"}, {1, "Env rate 2"}, {2, "Env rate 3"}, {3, "Env rate 4"}, {4, "Env level 1"}, {5, "Env level 2"}, {6, "Env level 3"}, {7, "Env level 4"},
		{16, "Level"}, {18, "Coarse"}, {19, "Fine"}, {20, "Detune"}, {9, "Scale left"}, {8, "Scale break"}, {10, "Scale right"}, {13, "Scale rate"}, {15, "Velocity"}, {14, "LFO Amp"}};
	constexpr Nombre DeVoz[] = {{135, "Feedback"}, {144, "Transpose"}, {137, "LFO speed"}, {138, "LFO delay"}, {139, "Pitch mod"}, {143, "Pitch sens"}, {140, "Amp mod"},
		{126, "Pitch rate 1"}, {127, "Pitch rate 2"}, {128, "Pitch rate 3"}, {129, "Pitch rate 4"}, {130, "Pitch level 1"}, {131, "Pitch level 2"}, {132, "Pitch level 3"}, {133, "Pitch level 4"}};
	for(int i = 0; i < 2; ++i)
	{
		const juce::String k = i ? "B" : "A";
		const auto& l = lado[i];
		r.push_back({k, k, {{l.pan->paramID, "Pan"}, {l.vol->paramID, "Volume"}, {l.cents->paramID, "Detune"}, {l.transpose->paramID, "Transpose"}}});
		const auto& c = m_controles[i];
		for(int n = 1; n <= 6; ++n)
		{
			Grupo g{k + " Op " + juce::String(n), k + ", operator " + juce::String(n), {}};
			for(const auto& q : Op)
				g.uno.push_back({c[size_t((6 - n) * 21 + q.byte)]->paramID, q.n});
			r.push_back(std::move(g));
		}
		Grupo g{k + " Voice", k + ", voice", {}};
		for(const auto& q : DeVoz)
			g.uno.push_back({c[size_t(q.byte)]->paramID, q.n});
		r.push_back(std::move(g));
	}
	for(int i = 0; i < fx::Lugares; ++i)
	{
		const auto& f = fx::ficha(efecto[i].tipo->getIndex());
		const auto n = f.nombre + juce::String(" ") + juce::String(i + 1);
		Grupo g{n, n, {}};
		for(size_t k = 0; k < fx::Perillas; ++k)
			if(f.p[k].rotulo && !f.p[k].opciones)
				g.uno.push_back({efecto[i].p[k]->paramID, f.p[k].rotulo});
		if(!g.uno.empty())
			r.push_back(std::move(g));
	}
	const auto otro = [&](const juce::String& n, std::vector<Grupo::Uno> u) { r.push_back({n, n, std::move(u)}); };
	for(int i = 0; i < mod::Lfos; ++i)
	{
		const auto& l = modulos.lfo[size_t(i)];
		otro("LFO " + juce::String(i + 1), {{l.rate->paramID, "Rate"}, {l.fase->paramID, "Phase"}, {l.dem->paramID, "Delay"}, {l.ent->paramID, "Fade in"}, {l.sua->paramID, "Smooth"}, {l.cant->paramID, "Amount"}});
	}
	for(int i = 0; i < mod::Envs; ++i)
	{
		const auto& p = modulos.env[size_t(i)].p;
		otro("ENV " + juce::String(i + 1), {{p[0]->paramID, "Delay"}, {p[1]->paramID, "Attack"}, {p[2]->paramID, "Decay"}, {p[3]->paramID, "Sustain"}, {p[4]->paramID, "Release"}});
	}
	for(int i = 0; i < mod::Rnds; ++i)
	{
		const auto& q = modulos.rnd[size_t(i)];
		otro("RND " + juce::String(i + 1), {{q.rate->paramID, "Rate"}, {q.dem->paramID, "Delay"}, {q.ent->paramID, "Fade in"}, {q.sua->paramID, "Smooth"}});
	}
	const auto nombres = modulacion().nombres;
	Grupo macros{"Macros", "Macros", {}};
	for(size_t i = 0; i < nombres.size(); ++i)
		macros.uno.push_back({modulos.mac[i]->paramID, nombres[i]});
	r.push_back(std::move(macros));
	return r;
}

juce::String Procesador::nombreDestino(const juce::String& id) const
{
	for(const auto& g : destinos())
		for(const auto& u : g.uno)
			if(u.id == id)
				return g.largo + ": " + u.nombre;
	return id;
}

// ---- My voices -------------------------------------------------------------

juce::File Procesador::carpetaVoces()
{
	return opciones().getDefaultFile().getSiblingFile("GB-1 Voices");
}

static juce::String nombreDeVoz(const juce::String& s)	// 10 letras, como en el DX7
{
	juce::String r;
	for(auto c = s.trim().getCharPointer(); !c.isEmpty(); ++c)
		if(*c >= 32 && *c < 127)
			r += *c;
	return r.substring(0, 10).trim();
}

juce::File Procesador::archivoVoz(const juce::String& nombre)
{
	const auto n = juce::File::createLegalFileName(nombreDeVoz(nombre)).trimCharactersAtEnd(". ");
	return n.isEmpty() ? juce::File() : carpetaVoces().getChildFile(n + ".syx");
}

std::vector<Procesador::Mia> Procesador::leerMias()
{
	std::vector<Mia> r;
	for(const auto& f : carpetaVoces().findChildFiles(juce::File::findFiles, false, "*.syx"))
	{
		juce::MemoryBlock d;
		if(f.getSize() <= 4096 && f.loadFileAsData(d))
			if(const auto v = leerVoz(static_cast<const uint8_t*>(d.getData()), d.getSize()))
				r.push_back({f, *v});
	}
	std::sort(r.begin(), r.end(), [](const auto& a, const auto& b) { return a.archivo.getFileName().compareNatural(b.archivo.getFileName()) < 0; });
	return r;
}

bool Procesador::guardarVoz(const int i, const juce::String& nombre)
{
	const auto f = archivoVoz(nombre);
	if(f == juce::File() || !carpetaVoces().createDirectory())
		return false;
	auto v = voz(i);
	const auto n = nombreDeVoz(nombre).paddedRight(' ', 10);
	for(int k = 0; k < 10; ++k)
		v.p[size_t(145 + k)] = uint8_t(n[k]);
	const auto d = escribirVoz(v);
	if(!f.replaceWithData(d.data(), d.size()))
		return false;
	{
		const std::lock_guard traba(m_mutex);
		m_voz[i].escribir(v);	// suena lo mismo: sólo cambió el nombre
		m_origen[i].mia = f.getFileNameWithoutExtension();
		m_origen[i].original = v;
	}
	avisar();
	return true;
}

void Procesador::poner(const int i, const Mia& m)
{
	{
		const std::lock_guard traba(m_mutex);
		m_origen[i].mia = m.archivo.getFileNameWithoutExtension();
		m_origen[i].original = m.voz;
		sonar(i, m.voz);
	}
	avisar();
}

// ---- Tus cartuchos ---------------------------------------------------------

juce::StringArray Procesador::cartuchosMios()
{
	juce::PropertiesFile p(opciones());
	auto l = juce::StringArray::fromLines(p.getValue("mios"));
	l.removeEmptyStrings();
	return l;
}
static juce::StringArray mios() { return Procesador::cartuchosMios(); }

static void anotarMios(juce::StringArray l)
{
	l.removeEmptyStrings();
	l.removeDuplicates(true);
	juce::PropertiesFile p(Procesador::opciones());
	p.setValue("mios", l.joinIntoString("\n"));
	p.saveIfNeeded();
}

juce::File Procesador::carpetaCartuchos()
{
	juce::PropertiesFile p(opciones());
	if(const auto ruta = p.getValue("cartucho"); juce::File::isAbsolutePath(ruta) && juce::File(ruta).getParentDirectory().isDirectory())
		return juce::File(ruta).getParentDirectory();
	return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("GB-1 Cartridges");
}

juce::File Procesador::nombreLibre(const juce::File& carpeta, const juce::String& pedido)
{
	auto base = juce::File::createLegalFileName(pedido.trim()).trim().trimCharactersAtEnd(". ");
	if(base.isEmpty())
		base = "My cartridge";
	const auto hay = [&](const juce::String& n) {	// Windows no distingue mayúsculas
		if(Cartuchos::esDeFabrica(n))	// taparía a uno de los que vienen con el plugin
			return true;
		for(const auto& f : carpeta.findChildFiles(juce::File::findFiles, false, "*.syx"))
			if(f.getFileNameWithoutExtension().equalsIgnoreCase(n))
				return true;
		return false;
	};
	auto n = base;
	for(int i = 1; hay(n); ++i)
		n = base + "_" + juce::String(i);
	return carpeta.getChildFile(n + ".syx");
}

bool Procesador::esMio(const juce::File& f)
{
	return f.existsAsFile() && mios().contains(f.getFullPathName(), true);
}

juce::File Procesador::crearCartucho(const juce::String& pedido)
{
	const auto carpeta = carpetaCartuchos();
	if(!carpeta.createDirectory())
		return {};
	const auto f = nombreLibre(carpeta, pedido);
	const auto d = escribirBanco(Banco{});
	if(!f.replaceWithData(d.data(), d.size()))
		return {};
	auto l = mios();
	for(int i = l.size(); --i >= 0;)	// de paso, olvida los que ya no están
		if(!juce::File(l[i]).existsAsFile())
			l.remove(i);
	l.add(f.getFullPathName());
	anotarMios(l);
	return f;
}

juce::File Procesador::renombrarCartucho(const juce::File& f, const juce::String& pedido)
{
	const auto n = juce::File::createLegalFileName(pedido.trim()).trim().trimCharactersAtEnd(". ");
	if(!esMio(f) || n.isEmpty())
		return {};
	const auto nuevo = f.getSiblingFile(n + ".syx");
	if(nuevo.getFullPathName() == f.getFullPathName())
		return f;
	if((nuevo != f && (nuevo.exists() || Cartuchos::esDeFabrica(n))) || !f.moveFileTo(nuevo))	// nunca pisa otro; cambiar sólo mayúsculas sí se puede
		return {};
	const auto copia = f.withFileExtension("syx.bak"), copiaNueva = nuevo.withFileExtension("syx.bak");
	if(copia.existsAsFile() && (copia == copiaNueva || !copiaNueva.exists()))
		copia.moveFileTo(copiaNueva);
	auto l = mios();
	l.removeString(f.getFullPathName(), true);
	l.add(nuevo.getFullPathName());
	anotarMios(l);
	juce::PropertiesFile p(opciones());
	if(juce::File::isAbsolutePath(p.getValue("cartucho")) && juce::File(p.getValue("cartucho")) == f)
	{
		p.setValue("cartucho", nuevo.getFullPathName());
		p.saveIfNeeded();
	}
	const auto antes = f.getFileNameWithoutExtension(), ahora = nuevo.getFileNameWithoutExtension();
	const auto cambiar = [&](juce::String& s) { if(s == antes) s = ahora; };	// en los lados y en lo que se puede deshacer
	for(auto* pasos : {&m_atras, &m_adelante})
		for(auto& x : *pasos)
			for(int i = 0; i < 2; ++i)
			{
				cambiar(x.antes.sonido[i].de.cartucho);
				cambiar(x.despues.sonido[i].de.cartucho);
			}
	{
		const std::lock_guard traba(m_mutex);
		for(auto& o : m_origen)
			cambiar(o.cartucho);
	}
	updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
	sendChangeMessage();
	return nuevo;
}

bool Procesador::borrarCartucho(const juce::File& f)
{
	if(!esMio(f) || !f.moveToTrash())
		return false;
	if(const auto copia = f.withFileExtension("syx.bak"); copia.existsAsFile())
		copia.moveToTrash();
	auto l = mios();
	l.removeString(f.getFullPathName(), true);
	anotarMios(l);
	return true;	// el lado que lo usaba sigue sonando: tiene su copia de las 32 voces
}

bool Procesador::guardarEnCartucho(const int i, const juce::File& f, const int lugar, const juce::String& nombre)
{
	if(!f.existsAsFile() || lugar < 0 || lugar > 31)
	{
		if(!f.existsAsFile())
		{
			auto l = mios();
			l.removeString(f.getFullPathName(), true);
			anotarMios(l);
		}
		return false;
	}
	juce::MemoryBlock datos;
	if(f.getSize() > 1 << 20 || !f.loadFileAsData(datos))
		return false;
	const auto* bytes = static_cast<const uint8_t*>(datos.getData());
	auto banco = leerBanco(bytes, datos.getSize());
	if(!banco || !soloUnBanco(bytes, datos.getSize()))
		return false;
	auto v = voz(i);
	const auto n = nombreDeVoz(nombre).paddedRight(' ', 10);
	for(int k = 0; k < 10; ++k)
		v.p[size_t(145 + k)] = uint8_t(n[k]);
	auto& queda = (*banco)[size_t(lugar)] = v;
	for(int op = 1; op <= 6; ++op)
		if(!(v.p[155] >> (6 - op) & 1))
			queda.p[size_t((6 - op) * DeOperador + 16)] = 0;
	queda.p[155] = 63;
	const auto d = escribirBanco(*banco);
	const auto original = f.withFileExtension("syx.original");	// el .bak se pisa en cada guardado; éste, nunca
	if(!esMio(f) && !original.exists() && !f.copyFileTo(original))
		return false;
	if(!f.copyFileTo(f.withFileExtension("syx.bak")) || !f.replaceWithData(d.data(), d.size()))
		return false;
	poner(i, f, *banco, lugar);	// suena lo mismo: sólo cambió el nombre
	if(v != queda)	// lo que suena conserva los apagados y su Level, hasta que se elija otra
	{
		{
			const std::lock_guard traba(m_mutex);
			m_origen[i].original = v;
			sonar(i, v);
		}
		avisar();
	}
	return true;
}

// ---- Guardar y abrir -------------------------------------------------------

// Marca y versión; la mezcla, por nombre; y por lado, el cartucho entero y la voz que suena.
// Así el proyecto no depende de que el .syx siga en su lugar.
void Procesador::getStateInformation(juce::MemoryBlock& datos)
{
	juce::MemoryOutputStream s(datos, false);
	s.write(Marca, sizeof(Marca));
	s.writeInt(int(m_mezcla.size()));
	for(auto* p : m_mezcla)
	{
		s.writeString(p->paramID);
		s.writeFloat(p->convertFrom0to1(p->getValue()));	// el valor real: aguanta un cambio de rango
	}
	const std::lock_guard traba(m_mutex);
	const auto voces = [&](const Voz& v) { s.write(v.p.data(), v.p.size()); };
	for(int i = 0; i < 2; ++i)
	{
		s.writeString(m_origen[i].cartucho);
		s.writeInt(m_origen[i].preset);
		voces(voz(i));
		for(const auto& v : *m_origen[i].banco)
			voces(v);
	}
	s.writeString(m_performance);
	for(const auto& o : m_origen)
	{
		s.writeString(o.mia);
		voces(o.original);
	}
	juce::MemoryOutputStream m;	// con su largo adelante
	m_modulacion.escribir(m);
	s.writeInt(int(m.getDataSize()));
	s << m;
}

void Procesador::setStateInformation(const void* datos, const int largo)
{
	if(leer(datos, largo, nullptr))
		m_olvidar = true;	// lo deshecho era de otro proyecto
}

bool Procesador::leer(const void* datos, const int largo, const juce::String* performance)
{
	auto l = descifrar(datos, largo);
	if(!l)
		return false;
	aplicar(l->valores, l->sonido, std::move(l->modulacion), performance ? *performance : l->performance, !performance);
	return true;
}

std::optional<Procesador::Leido> Procesador::descifrar(const void* datos, const int largo)
{
	if(!datos || largo < int(sizeof(Marca)) || std::memcmp(datos, Marca, 3) != 0 || static_cast<const char*>(datos)[3] < PrimeraIgual)
		return {};

	// Primero se lee todo; si algo falta, queda lo que había
	juce::MemoryInputStream s(datos, size_t(largo), false);
	s.setPosition(sizeof(Marca));
	const int cuantos = s.readInt();
	if(cuantos < 0 || cuantos > 4096)
		return {};
	Valores valores;
	for(int i = 0; i < cuantos; ++i)
	{
		const auto id = s.readString();
		if(s.getNumBytesRemaining() < 4)
			return {};
		const float v = s.readFloat();
		if(!std::isfinite(v))
			return {};
		valores.push_back({id, v});
	}
	Sonido nuevo[2];
	const auto leerVoz156 = [&s](Voz& v) { s.read(v.p.data(), int(v.p.size())); sanear(v); };
	for(auto& l : nuevo)
	{
		l.de.cartucho = s.readString();
		if(s.getNumBytesRemaining() < 4 + 33 * 156)
			return {};
		l.de.preset = juce::jlimit(0, 31, s.readInt());
		leerVoz156(l.voz);
		auto banco = std::make_shared<Banco>();
		for(auto& v : *banco)
			leerVoz156(v);
		l.de.banco = std::move(banco);
	}
	if(s.isExhausted())
		return {};
	const auto nombre = s.readString();
	for(auto& l : nuevo)
	{
		l.de.mia = s.readString();
		if(s.getNumBytesRemaining() < 156)
			return {};
		leerVoz156(l.de.original);
	}
	const int deMod = s.getNumBytesRemaining() < 4 ? -1 : s.readInt();
	if(deMod < 0 || s.getNumBytesRemaining() < deMod)
		return {};
	juce::MemoryInputStream b(static_cast<const char*>(datos) + s.getPosition(), size_t(deMod), false);
	auto mod = Modulacion::leer(b);
	if(!mod)
		return {};
	return Leido{std::move(valores), {std::move(nuevo[0]), std::move(nuevo[1])}, std::move(*mod), nombre};
}

void Procesador::quitarImposibles(Modulacion& mod) const
{
	std::erase_if(mod.filas, [this](const Fila& f) { return f.destino.isNotEmpty() && !acepta(f.fuente < 0 ? int(mod::Mac1) : f.fuente, f.destino); });
}

void Procesador::aplicar(const Valores& valores, Sonido (&nuevo)[2], Modulacion mod, const juce::String& performance, const bool conOut)
{
	for(auto* p : m_mezcla)
	{
		if(!conOut && p == out)	// pasar de una performance a otra no da saltos de volumen
			continue;
		float v = p->convertFrom0to1(p->getDefaultValue());	// lo que no estaba guardado
		for(const auto& [id, guardado] : valores)
			if(id == p->paramID)
				v = guardado;
		p->setValueNotifyingHost(p->convertTo0to1(v));
	}
	// Con los efectos ya puestos se sabe qué destinos existen
	quitarImposibles(mod);
	{
		const std::lock_guard traba(m_mutex);
		for(int i = 0; i < 2; ++i)
		{
			m_origen[i] = std::move(nuevo[i].de);
			sonar(i, nuevo[i].voz);
		}
		m_performance = performance;
		conectar(std::move(mod));
	}
	sendChangeMessage();
}

// ---- Performances ----------------------------------------------------------

juce::File Procesador::carpetaPerformances()
{
	return opciones().getDefaultFile().getSiblingFile("GB-1 Performances");
}

juce::File Procesador::archivoPerformance(const juce::String& nombre)
{
	const auto n = juce::File::createLegalFileName(nombre.trim()).trimCharactersAtEnd(". ").substring(0, 60);
	return n.isEmpty() ? juce::File() : carpetaPerformances().getChildFile(n + ".gb1");
}

juce::File Procesador::carpetaFabrica() { return carpetaPerformances().getChildFile("Factory"); }

// El final del archivo: la etiqueta y el autor, cuántos bytes ocupan, y una marca
static constexpr char MarcaPie[4] = {'G', 'B', 'e', 't'};
static constexpr int LargoPie = 8, MaxPie = 1024;

static juce::int64 leerPie(juce::InputStream& s, juce::String& etiqueta, juce::String& autor)	// cuánto ocupa todo; 0 si no hay
{
	const auto total = s.getTotalLength();
	char marca[4] = {};
	if(total < LargoPie || !s.setPosition(total - LargoPie))
		return 0;
	const int largo = s.readInt();
	if(s.read(marca, 4) != 4 || std::memcmp(marca, MarcaPie, 4) != 0 || largo < 2 || largo > MaxPie || largo > total - LargoPie || !s.setPosition(total - LargoPie - largo))
		return 0;
	juce::MemoryBlock b;
	if(s.readIntoMemoryBlock(b, largo) != size_t(largo))
		return 0;
	juce::MemoryInputStream m(b, false);
	etiqueta = m.readString().substring(0, 40);
	autor = m.readString().substring(0, 40);
	return largo + LargoPie;
}

static void ponerPie(juce::MemoryBlock& d, const juce::String& etiqueta, const juce::String& autor)	// cambia el que haya
{
	{
		juce::MemoryInputStream s(d, false);
		juce::String e, a;
		const auto hay = leerPie(s, e, a);
		d.setSize(d.getSize() - size_t(hay));
	}
	juce::MemoryOutputStream m;
	m.writeString(etiqueta.trim().substring(0, 40));
	m.writeString(autor.trim().substring(0, 40));
	const int largo = int(m.getDataSize());
	m.writeInt(largo);
	m.write(MarcaPie, 4);
	d.append(m.getData(), m.getDataSize());
}

// Las que vienen adentro del plugin
struct DeFabrica { juce::String nombre, etiqueta, autor; const char* datos; int largo; };
static const std::vector<DeFabrica>& deFabrica()
{
	static const auto todas = [] {
		std::vector<DeFabrica> r;
		for(int i = 0; i < BinaryData::namedResourceListSize; ++i)
			if(const auto archivo = juce::String::fromUTF8(BinaryData::originalFilenames[i]); archivo.endsWith(".gb1"))
			{
				DeFabrica x{archivo.dropLastCharacters(4), {}, {}, nullptr, 0};
				x.datos = BinaryData::getNamedResource(BinaryData::namedResourceList[i], x.largo);
				juce::MemoryInputStream s(x.datos, size_t(x.largo), false);
				leerPie(s, x.etiqueta, x.autor);
				r.push_back(std::move(x));
			}
		return r;
	}();
	return todas;
}

static bool traer(const juce::File& f, juce::MemoryBlock& d)	// de la PC o de adentro del plugin
{
	if(f.existsAsFile())
		return f.getSize() <= 1 << 20 && f.loadFileAsData(d);
	if(f.getParentDirectory() == Procesador::carpetaFabrica())
		for(const auto& x : deFabrica())
			if(x.nombre == f.getFileNameWithoutExtension())
			{
				d.replaceAll(x.datos, size_t(x.largo));
				return true;
			}
	return false;
}

static juce::StringArray favoritas()
{
	juce::PropertiesFile p(Procesador::opciones());
	auto l = juce::StringArray::fromLines(p.getValue("favoritas"));
	l.removeEmptyStrings();
	return l;
}

void Procesador::ponerFavorita(const juce::String& nombre, const bool si)
{
	auto l = favoritas();
	l.removeString(nombre, true);
	if(si)
		l.add(nombre);
	juce::PropertiesFile p(opciones());
	p.setValue("favoritas", l.joinIntoString("\n"));
	p.saveIfNeeded();
}

juce::String Procesador::ultimoAutor() { return juce::PropertiesFile(opciones()).getValue("autor"); }

bool Procesador::nuevasPrimero() { return juce::PropertiesFile(opciones()).getBoolValue("nuevas"); }

void Procesador::ponerNuevasPrimero(const bool si)
{
	juce::PropertiesFile p(opciones());
	p.setValue("nuevas", si);
	p.saveIfNeeded();
}

std::vector<Procesador::Performance> Procesador::leerPerformances()
{
	std::vector<Performance> r;
	const auto fav = favoritas();
	const auto suma = [&](Performance p) {
		if(p.fabrica && std::any_of(r.begin(), r.end(), [&](const auto& x) { return x.nombre().equalsIgnoreCase(p.nombre()); }))
			return;	// una tuya con ese nombre es de antes: manda la tuya
		p.favorita = fav.contains(p.nombre(), true);
		r.push_back(std::move(p));
	};
	for(const bool fabrica : {false, true})
		for(const auto& f : (fabrica ? carpetaFabrica() : carpetaPerformances()).findChildFiles(juce::File::findFiles, false, "*.gb1"))
		{
			Performance p{f, {}, {}, fabrica, false, f.getCreationTime()};
			if(juce::FileInputStream s(f); s.openedOk())
				leerPie(s, p.etiqueta, p.autor);
			suma(std::move(p));
		}
	const juce::Time salida(2026, 11, 28, 0, 0);	// la fecha que muestran: la de lanzamiento, poner la de verdad al armar el ZIP. El mes cuenta desde 0
	if(juce::SystemStats::getEnvironmentVariable("GB1_SIN_FABRICA", {}).isEmpty())	// las pruebas arman su propia lista
		for(const auto& x : deFabrica())
			suma({carpetaFabrica().getChildFile(x.nombre + ".gb1"), x.etiqueta, x.autor, true, false, salida});
	const bool nuevas = nuevasPrimero();
	std::sort(r.begin(), r.end(), [nuevas](const auto& a, const auto& b) {
		if(nuevas && a.creada != b.creada)
			return a.creada > b.creada;
		return a.nombre().compareNatural(b.nombre()) < 0;
	});
	return r;
}

juce::File Procesador::duplicarPerformance(const Performance& p)
{
	const auto todas = leerPerformances();
	const auto base = p.nombre().substring(0, 55);
	for(int i = 1; i < 10000; ++i)
	{
		const auto n = base + "_" + juce::String(i);
		const auto f = archivoPerformance(n);
		if(f.exists() || std::any_of(todas.begin(), todas.end(), [&](const auto& x) { return x.nombre().equalsIgnoreCase(n); }))
			continue;
		juce::MemoryBlock d;
		return traer(p.archivo, d) && carpetaPerformances().createDirectory() && f.replaceWithData(d.getData(), d.getSize()) ? f : juce::File();
	}
	return {};
}

bool Procesador::borrarPerformance(const Performance& p)
{
	if(p.fabrica || !p.archivo.moveToTrash())
		return false;
	ponerFavorita(p.nombre(), false);
	return true;
}

bool Procesador::editarPerformance(const Performance& p, const juce::String& nombre, const juce::String& etiqueta, const juce::String& autor)
{
	const auto f = archivoPerformance(nombre);
	juce::MemoryBlock d;
	if(p.fabrica || f == juce::File() || p.archivo.getSize() > 1 << 20 || !p.archivo.loadFileAsData(d))
		return false;
	for(const auto& x : leerPerformances())	// nunca pisa otra
		if(x.archivo != p.archivo && x.nombre().equalsIgnoreCase(f.getFileNameWithoutExtension()))
			return false;
	ponerPie(d, etiqueta, autor);
	if(!p.archivo.replaceWithData(d.getData(), d.getSize()))
		return false;
	const auto antes = p.nombre(), ahora = f.getFileNameWithoutExtension();
	if(antes == ahora)
		return true;
	if(!p.archivo.moveFileTo(f))
		return false;
	if(p.favorita)
	{
		ponerFavorita(antes, false);
		ponerFavorita(ahora, true);
	}
	const auto cambiar = [&](juce::String& n) { if(n == antes) n = ahora; };	// también en lo que se puede deshacer
	for(auto* l : {&m_atras, &m_adelante})
		for(auto& x : *l)
		{
			cambiar(x.antes.performance);
			cambiar(x.despues.performance);
		}
	if(performance() == antes)
	{
		{
			const std::lock_guard traba(m_mutex);
			m_performance = ahora;
		}
		updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
		sendChangeMessage();
	}
	return true;
}

bool Procesador::guardarPerformance(const juce::String& nombre, const juce::String& etiqueta, const juce::String& autor)
{
	const auto f = archivoPerformance(nombre);
	if(f == juce::File() || !carpetaPerformances().createDirectory())
		return false;
	for(const auto& x : leerPerformances())
		if(x.nombre().equalsIgnoreCase(f.getFileNameWithoutExtension()))
		{
			if(x.fabrica)
				return false;
			if(x.nombre() != f.getFileNameWithoutExtension())	// «uno» sobre «Uno»: queda como se escribió ahora
				x.archivo.moveFileTo(f);
		}
	const auto anterior = performance();
	const auto llamar = [&](const juce::String& n) { const std::lock_guard traba(m_mutex); m_performance = n; };
	llamar(f.getFileNameWithoutExtension());
	juce::MemoryBlock d;
	getStateInformation(d);
	ponerPie(d, etiqueta, autor);
	if(!f.replaceWithData(d.getData(), d.getSize()))	// escribe aparte y recién después reemplaza
	{
		llamar(anterior);
		return false;
	}
	if(juce::PropertiesFile p(opciones()); autor.trim().isNotEmpty() && p.getValue("autor") != autor.trim())
	{
		p.setValue("autor", autor.trim());
		p.saveIfNeeded();
	}
	updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
	sendChangeMessage();
	return true;
}

bool Procesador::abrirPerformance(const juce::File& f)
{
	juce::MemoryBlock d;
	const auto nombre = f.getFileNameWithoutExtension();	// por si la renombraron afuera
	if(!traer(f, d) || !leer(d.getData(), int(d.getSize()), &nombre))
		return false;
	avisar();
	return true;
}

void Procesador::nuevaPerformance()
{
	Sonido nuevo[2];
	aplicar({{lado[1].on->paramID, 0.f}}, nuevo, {}, {}, false);
	avisar();
}

juce::String Procesador::performance() const
{
	const std::lock_guard traba(m_mutex);
	return m_performance;
}

bool Procesador::retocada(const juce::File& f)
{
	auto& g = m_guardada;
	if(const auto t = f.getLastModificationTime(); g.archivo != f || g.cuando != t)
	{
		juce::MemoryBlock d;
		g = {f, t, {}};
		if(traer(f, d))
			g.tiene = descifrar(d.getData(), int(d.getSize()));
	}
	if(!g.tiene)	// no se sabe
		return false;
	for(auto* p : m_mezcla)
	{
		if(p == out)
			continue;
		float v = p->getDefaultValue();
		for(const auto& [id, guardado] : g.tiene->valores)
			if(id == p->paramID)
				v = p->convertTo0to1(guardado);
		if(std::abs(v - p->getValue()) > 1e-5f)
			return true;
	}
	auto m = g.tiene->modulacion;
	quitarImposibles(m);
	return voz(0) != g.tiene->sonido[0].voz || voz(1) != g.tiene->sonido[1].voz || !(m == modulacion());
}

// ---- Deshacer --------------------------------------------------------------

Procesador::Foto Procesador::foto() const
{
	Foto f;
	for(auto* p : m_mezcla)
		f.valores.push_back(p->getValue());
	const std::lock_guard traba(m_mutex);
	for(int i = 0; i < 2; ++i)
		f.sonido[i] = {m_origen[i], voz(i)};
	f.performance = m_performance;
	f.modulacion = m_modulacion;
	return f;
}

void Procesador::empezarCambio()
{
	if(m_olvidar.exchange(false))
	{
		m_atras.clear();
		m_adelante.clear();
	}
	m_antes = foto();
}

void Procesador::terminarCambio(const juce::String& grupo)
{
	if(!m_antes)
		return;
	auto antes = std::move(*m_antes);
	m_antes.reset();
	auto despues = foto();
	if(antes == despues)
		return;
	if(!(antes.modulacion == despues.modulacion))
		updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
	const auto ahora = juce::Time::getMillisecondCounter();
	m_adelante.clear();
	if(grupo.isNotEmpty() && !m_atras.empty() && m_atras.back().grupo == grupo && ahora - m_atras.back().cuando < 800)
	{
		m_atras.back().despues = std::move(despues);
		m_atras.back().cuando = ahora;
	}
	else
		m_atras.push_back({std::move(antes), std::move(despues), grupo, ahora});
	if(m_atras.size() > MaxPasos)
		m_atras.erase(m_atras.begin());
	sendChangeMessage();
}

void Procesador::mover(std::vector<Paso>& de, std::vector<Paso>& a, const bool adelante)
{
	if(m_olvidar.exchange(false))
	{
		m_atras.clear();
		m_adelante.clear();
		sendChangeMessage();
	}
	if(de.empty() || m_antes)	// en medio de un arrastre, no
		return;
	auto paso = std::move(de.back());
	de.pop_back();
	const auto &desde = adelante ? paso.antes : paso.despues, &hacia = adelante ? paso.despues : paso.antes;
	// Sólo lo que cambió ese gesto: lo que movió la automatización queda como está
	for(size_t i = 0; i < hacia.valores.size(); ++i)
		if(hacia.valores[i] != desde.valores[i])
		{
			auto* p = m_mezcla[i];
			p->beginChangeGesture();
			p->setValueNotifyingHost(hacia.valores[i]);
			p->endChangeGesture();
		}
	for(int i = 0; i < 2; ++i)
	{
		const auto &x = desde.sonido[i], &y = hacia.sonido[i];
		if(!(x.de == y.de))	// otra voz
		{
			const std::lock_guard traba(m_mutex);
			m_origen[i] = y.de;
			sonar(i, y.voz);
		}
		else if(x.voz != y.voz)	// una edición: sólo esos valores, y la nota sigue
			for(auto* c : m_controles[i])
				if(c->leer(x.voz) != c->leer(y.voz))
				{
					c->beginChangeGesture();
					c->tomar(y.voz);
					c->setValueNotifyingHost(c->getValue());
					c->endChangeGesture();
				}
	}
	{
		const std::lock_guard traba(m_mutex);
		m_performance = hacia.performance;
		if(!(desde.modulacion == hacia.modulacion))
			conectar(hacia.modulacion);
	}
	paso.grupo = {};
	a.push_back(std::move(paso));
	avisar();
}

// ---- Teclado de la ventana -------------------------------------------------

void Procesador::tecla(const int nota, const bool apretada)
{
	if(m_fila.getFreeSpace() < (apretada ? 2 : 1))	// siempre queda lugar para soltarla
		return;
	m_fila.write(1).forEach([&](int i) { m_notas[size_t(i)] = apretada ? nota : -1 - nota; });
}

void Procesador::marcar(const uint8_t* d)
{
	const int tipo = d[0] & 0xf0, n = d[1] & 127;
	if(tipo == 0x90 && d[2])
		m_teclas[size_t(n >> 5)].fetch_or(1u << (n & 31), std::memory_order_relaxed);
	else if(tipo == 0x80 || tipo == 0x90)
		m_teclas[size_t(n >> 5)].fetch_and(~(1u << (n & 31)), std::memory_order_relaxed);
	else if(tipo == 0xb0 && (n == 120 || n == 123))
		for(auto& t : m_teclas)
			t.store(0, std::memory_order_relaxed);
	else if(tipo == 0xb0 && n == 1)
		m_rueda = d[2] & 127;
	else if(tipo == 0xb0 && n == 121)
	{
		m_rueda = 0;
		m_bend = 8192;
	}
	else if(tipo == 0xe0)
		m_bend = n | (d[2] & 127) << 7;
}

// ---- Audio -----------------------------------------------------------------

void Procesador::prepareToPlay(const double frecuencia, int)
{
	m_motor.preparar(frecuencia > 0 ? frecuencia : 44100);
	m_rueda = 0;	// el motor arranca así
	m_bend = 8192;
}

void Procesador::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
	const juce::ScopedNoDenormals sinDenormales;

	if(m_soltar.exchange(false))
	{
		m_motor.soltarTodo();
		for(auto& t : m_teclas)
			t.store(0, std::memory_order_relaxed);
	}
	bool otro = false;	// cambiaron las conexiones
	// En vivo no espera: si la ventana la está cambiando, la toma en el próximo bloque. Al exportar, sí.
	if(const auto traba = isNonRealtime() ? std::unique_lock(m_mutex) : std::unique_lock(m_mutex, std::try_to_lock); traba)
	{
		if(std::exchange(m_otroMapa, false))
		{
			m_suena = m_mapa;
			otro = true;
		}
		for(int i = 0; i < 2; ++i)
		{
			const bool tocada = m_voz[i].tocada.exchange(false, std::memory_order_acquire);
			if(std::exchange(m_otra[i], false))
				m_motor.cambiarVoz(i, voz(i));
			else if(tocada)
				m_motor.editarVoz(i, voz(i));
		}
	}
	{
		std::array<float, modula::Parametros::Cuantos> ahora;
		for(size_t i = 0; i < ahora.size(); ++i)
			ahora[i] = m_deModulacion[i]->getValue();
		if(ahora != m_perillas || otro)
		{
			m_perillas = ahora;
			modulos.leer(m_suena);
			m_motor.modulacion(m_suena);
		}
	}
	for(int i = 0; i < 2; ++i)
	{
		const auto& l = lado[i];
		m_motor.ajustar(i, {l.on->get(), l.vol->get() / 100, l.pan->get() / 100, l.cents->get(), juce::roundToInt(l.transpose->get() * 12), l.mono->get(), l.glide->get()});
	}
	m_motor.rangoBend(rangoBend->get());
	m_motor.modo(modo->getIndex() == 1, corte->get());
	for(int i = 0; i < fx::Lugares; ++i)
	{
		const auto& e = efecto[i];
		fx::Ajuste a{e.tipo->getIndex(), e.on->get() && efectos->get(), e.de->getIndex(), e.sync->get(), e.div->getIndex(), {}};
		for(size_t k = 0; k < fx::Perillas; ++k)
			a.p[k] = e.p[k]->get();
		if(a.tipo == fx::Compressor)
		{
			a.modo = e.modo->getIndex();
			for(size_t b = 0; b < fx::comp::Bandas; ++b)
				for(size_t k = 0; k < fx::comp::Puntos; ++k)
					a.puntos[b][k] = e.puntos[b][k]->get();
		}
		m_motor.efecto(i, a);
	}
	if(auto* const reloj = getPlayHead())
		if(const auto donde = reloj->getPosition())
		{
			const auto compas = donde->getTimeSignature().orFallback(juce::AudioPlayHead::TimeSignature{4, 4});
			m_motor.tempo(donde->getBpm().orFallback(120), compas.denominator > 0 ? 4. * compas.numerator / compas.denominator : 4,
				donde->getPpqPosition().orFallback(0), donde->getIsPlaying() && donde->getPpqPosition().hasValue());
		}
	const float db = out->get();
	m_motor.salida(db <= OutMinimo ? 0 : std::abs(db) < .01f ? 1 : juce::Decibels::decibelsToGain(db));	// en 0 dB, exactamente lo mismo que sin la perilla
	m_cola.store(m_motor.cola(), std::memory_order_relaxed);

	const int total = audio.getNumSamples();
	float *izq = audio.getWritePointer(0), *der = audio.getWritePointer(1);
	int hecho = 0;
	const auto tocar = [&](int hasta) {
		m_motor.procesar(izq + hecho, der + hecho, hasta - hecho, m_eventos.data(), int(m_eventos.size()));
		m_eventos.clear();
		hecho = hasta;
	};
	m_fila.read(m_fila.getNumReady()).forEach([&](int i) {
		const int n = m_notas[size_t(i)];
		const Evento e{0, {uint8_t(n < 0 ? 0x80 : 0x90), uint8_t(n < 0 ? -1 - n : n), 100}};
		marcar(e.d);
		m_eventos.push_back(e);
	});
	const auto pedido = [&](std::atomic<int>& de, auto mensaje) {
		if(const int v = de.load(); v >= 0)
		{
			const Evento e = mensaje(v);
			marcar(e.d);	// antes de borrar el pedido, para que la ventana no vea el valor viejo
			m_eventos.push_back(e);
			int visto = v;
			de.compare_exchange_strong(visto, -1);
		}
	};
	pedido(m_pideRueda, [](int v) { return Evento{0, {0xb0, 1, uint8_t(v)}}; });
	pedido(m_pideBend, [](int v) { return Evento{0, {0xe0, uint8_t(v & 127), uint8_t(v >> 7)}}; });
	for(const auto m : midi)
	{
		if(m.numBytes < 2 || m.numBytes > 3)
			continue;	// sysex, reloj y demás
		const int t = juce::jlimit(hecho, total, m.samplePosition);
		if(int(m_eventos.size()) == MaxEventos)
			tocar(t);	// nunca crece: toca lo juntado y sigue
		const Evento e{t - hecho, {m.data[0], m.data[1], uint8_t(m.numBytes == 3 ? m.data[2] : 0)}};
		marcar(e.d);
		m_eventos.push_back(e);
	}
	tocar(total);
	for(int c = 0; c < 2; ++c)
		m_pico[c].store(std::max(m_pico[c].load(std::memory_order_relaxed), audio.getMagnitude(c, 0, total)), std::memory_order_relaxed);
	midi.clear();
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Ventana(*this); }

// Si el DAW abre un proyecto, después carga lo guardado encima
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
	auto p = std::make_unique<Procesador>();
	if(juce::SystemStats::getEnvironmentVariable("GB1_SIN_INICIO", {}).isEmpty())	// las pruebas parten de la voz inicial
		p->arrancar();
	return p.release();
}
