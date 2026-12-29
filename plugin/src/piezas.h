// Piezas de panel de Garyware, dibujadas con código (JUCE 7). La luz viene siempre de arriba.
// Cada plugin define su Estilo; las formas y el relieve salen de acá.
// Lo que no cambia va en un Fondo (se pinta una vez por tamaño). Lo que cambia, en el paint de su componente.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

namespace piezas
{
using juce::Colour;
using juce::Graphics;
using juce::Path;
using Rect = juce::Rectangle<float>;
using Punto = juce::Point<float>;
constexpr float Pi = juce::MathConstants<float>::pi;

struct Estilo
{
	Colour chapa{0xff6f6c6f}, chapa2{0xff514e51};	// la superficie, arriba y abajo
	Colour hueco{0xff0c0c0e};						// canaletas y marcos
	Colour tecla{0xff3b3d42}, tecla2{0xff232428};
	Colour tapa{0xff6a6c72}, tapa2{0xff242529};		// perillas y tapas de slider
	Colour marca{0xfff1f1f2};						// la raya de perillas y sliders
	Colour texto{0xfff1f1f2}, luz{0xffff3b22};
};

// Contraste entre dos colores (WCAG). Texto: 4.5 o más contra el peor punto de su fondo.
inline float contraste(const Colour _a, const Colour _b)
{
	const auto l = [](const Colour _c)
	{
		const auto f = [](const float _v) { return _v <= 0.03928f ? _v / 12.92f : std::pow((_v + 0.055f) / 1.055f, 2.4f); };
		return 0.2126f * f(_c.getFloatRed()) + 0.7152f * f(_c.getFloatGreen()) + 0.0722f * f(_c.getFloatBlue());
	};
	const float a = l(_a), b = l(_b);
	return (std::max(a, b) + 0.05f) / (std::min(a, b) + 0.05f);
}

inline Path redondeado(const Rect _r, const float _radio) { Path p; p.addRoundedRectangle(_r, _radio); return p; }
inline Path circulo(const Punto _c, const float _radio) { Path p; p.addEllipse(Rect(_radio * 2, _radio * 2).withCentre(_c)); return p; }

// Sombra blanda: un contacto oscuro y una caída que se abre. `alto` es cuánto sobresale la pieza.
inline void sombra(Graphics& _g, const Path& _p, const float _alto, const float _fuerza = 0.5f)
{
	const auto r = _p.getBounds();
	if(r.isEmpty())
		return;
	const int capas = juce::jlimit(7, 28, int(_alto * 2));	// con pocas se ven anillos
	for(int i = capas; i >= 1; --i)
	{
		const float k = float(i) / float(capas);
		_g.setColour(juce::Colours::black.withAlpha(_fuerza / float(capas)));
		// la misma forma, un poco más grande en cada capa
		const float crece = _alto * 1.3f * k;
		_g.fillPath(_p, juce::AffineTransform::scale(1 + crece / r.getWidth(), 1 + crece / r.getHeight(), r.getCentreX(), r.getCentreY())
			.translated(0, _alto * (0.25f + 0.75f * k)));
	}
}

// ---- Superficies -----------------------------------------------------------

inline juce::Image ruido(const int _ancho, const int _alto, const float _fuerza, const int _estirado, const int _semilla)
{
	juce::Image im(juce::Image::ARGB, _ancho, _alto, true);
	juce::Random azar(_semilla);
	for(int y = 0; y < _alto; ++y)
	{
		// Con estirado, cada punto arrastra al anterior y queda el rayado de un metal cepillado. Da la vuelta sin costura.
		float v = azar.nextFloat() - 0.5f;
		const float k = _estirado > 1 ? std::exp(-1.0f / float(_estirado)) : 0.0f, norma = std::sqrt(1 - k * k);
		for(int x = -_estirado * 4; x < _ancho; ++x)
		{
			v = v * k + (azar.nextFloat() - 0.5f) * norma;
			if(x >= 0)
				im.setPixelAt(x, y, (v > 0 ? juce::Colours::white : juce::Colours::black).withAlpha(juce::jlimit(0.0f, 1.0f, std::abs(v) * 2 * _fuerza)));
		}
	}
	return im;
}

enum class Acabado { Pintura, Cepillado };

inline void superficie(Graphics& _g, const Path& _forma, const Colour _arriba, const Colour _abajo, const Acabado _a)
{
	const auto r = _forma.getBounds();
	const Graphics::ScopedSaveState guarda(_g);
	_g.reduceClipRegion(_forma);
	_g.setGradientFill({_arriba, 0, r.getY(), _abajo, 0, r.getBottom(), false});
	_g.fillRect(r);
	if(_a == Acabado::Cepillado)	// el brillo ancho de un metal
	{
		juce::ColourGradient b(juce::Colours::transparentWhite, r.getX(), 0, juce::Colours::transparentWhite, r.getRight(), 0, false);
		b.addColour(0.28, juce::Colours::white.withAlpha(0.16f));
		b.addColour(0.55, juce::Colours::transparentWhite);
		b.addColour(0.82, juce::Colours::white.withAlpha(0.09f));
		_g.setGradientFill(b);
		_g.fillRect(r);
	}
	_g.setTiledImageFill(_a == Acabado::Cepillado ? ruido(1024, 256, 0.075f, 90, 11) : ruido(256, 256, 0.07f, 1, 800), 0, 0, 1);
	_g.fillRect(r);
}

// Veta a lo largo del lado más largo
inline void madera(Graphics& _g, const Rect _r, const Colour _base, const int _semilla = 3)
{
	const bool parada = _r.getHeight() > _r.getWidth();
	const int largo = int(std::ceil(std::max(_r.getWidth(), _r.getHeight()))), ancho = int(std::ceil(std::min(_r.getWidth(), _r.getHeight()))) * 2;
	juce::Image im(juce::Image::RGB, parada ? ancho : largo, parada ? largo : ancho, false);
	juce::Random azar(_semilla);
	const float f1 = azar.nextFloat() * 6, f2 = azar.nextFloat() * 6;
	std::vector<float> fibra(size_t(ancho) + 1);
	for(auto& f : fibra)
		f = azar.nextFloat() - 0.5f;
	for(int l = 0; l < largo; ++l)
		for(int a = 0; a < ancho; ++a)
		{
			const float x = float(a) / 2, y = float(l);
			const float onda = x + 5 * std::sin(y * 0.011f + f1) + 2 * std::sin(y * 0.031f + f2);
			const float anillo = std::pow(0.5f + 0.5f * std::sin(onda * 0.75f + 1.5f * std::sin(onda * 0.21f)), 3.0f);
			const float v = 0.80f + 0.22f * anillo + 0.16f * fibra[size_t(a)] + 0.05f * (azar.nextFloat() - 0.5f);
			const auto c = _base.withMultipliedBrightness(v);
			parada ? im.setPixelAt(a, l, c) : im.setPixelAt(l, a, c);
		}
	_g.drawImage(im, _r);
	// canto redondeado: más claro donde mira a la luz
	const auto claro = juce::Colours::white.withAlpha(0.16f), oscuro = juce::Colours::black.withAlpha(0.45f);
	juce::ColourGradient c(oscuro, _r.getX(), _r.getY(), oscuro, parada ? _r.getRight() : _r.getX(), parada ? _r.getY() : _r.getBottom(), false);
	c.addColour(0.3, claro);
	c.addColour(0.6, juce::Colours::transparentBlack);
	_g.setGradientFill(c);
	_g.fillRect(_r);
}

// Algo metido en la chapa: oscuro, con sombra adentro arriba y el filo de abajo que agarra luz
inline void hundido(Graphics& _g, const Rect _r, const float _radio, const Colour _fondo)
{
	_g.setColour(juce::Colours::white.withAlpha(0.22f));
	_g.fillRoundedRectangle(_r.expanded(0.8f).translated(0, 1.0f), _radio + 0.8f);
	_g.setColour(_fondo);
	_g.fillRoundedRectangle(_r, _radio);
	const Graphics::ScopedSaveState guarda(_g);
	_g.reduceClipRegion(redondeado(_r, _radio));
	const float s = std::min(8.0f, _r.getHeight() * 0.3f);
	_g.setGradientFill({juce::Colours::black.withAlpha(0.55f), 0, _r.getY(), juce::Colours::transparentBlack, 0, _r.getY() + s, false});
	_g.fillRect(_r.withHeight(s));
}

// Una placa apoyada encima de la chapa, para agrupar
inline void placa(Graphics& _g, const Rect _r, const float _radio, const Colour _c)
{
	const auto p = redondeado(_r, _radio);
	sombra(_g, p, 3, 0.35f);
	_g.setGradientFill({_c.brighter(0.07f), 0, _r.getY(), _c.darker(0.10f), 0, _r.getBottom(), false});
	_g.fillPath(p);
	_g.setGradientFill({juce::Colours::white.withAlpha(0.30f), 0, _r.getY(), juce::Colours::white.withAlpha(0.03f), 0, _r.getBottom(), false});
	_g.drawRoundedRectangle(_r.reduced(0.5f), _radio, 1);
}

inline void tornillo(Graphics& _g, const Punto _c, const float _radio, const float _angulo)
{
	const auto p = circulo(_c, _radio);
	sombra(_g, p, _radio * 0.35f, 0.5f);
	_g.setGradientFill({Colour(0xffd6d6d9), _c.x, _c.y - _radio, Colour(0xff68686d), _c.x, _c.y + _radio, false});
	_g.fillPath(p);
	_g.setGradientFill({Colour(0xff85858a), _c.x, _c.y - _radio, Colour(0xffbcbcc1), _c.x, _c.y + _radio, false});
	_g.fillPath(circulo(_c, _radio * 0.76f));
	_g.setColour(Colour(0xff252528));
	_g.drawLine({_c.getPointOnCircumference(_radio * 0.66f, _angulo), _c.getPointOnCircumference(_radio * 0.66f, _angulo + Pi)}, _radio * 0.28f);
}

// ---- Controles -------------------------------------------------------------

// De cualquier forma: la sombra y el filo siguen al contorno
inline void tecla(Graphics& _g, const Path& _forma, const Estilo& _e, const bool _encima, const bool _abajo)
{
	const auto r = _forma.getBounds();
	const auto baja = juce::AffineTransform::translation(0, _abajo ? 1.2f : 0.0f);
	sombra(_g, _forma, _abajo ? 1.0f : 3.0f, 0.55f);
	const float claro = _encima && !_abajo ? 0.18f : 0.0f;
	_g.setGradientFill({(_abajo ? _e.tecla2 : _e.tecla).brighter(claro), 0, r.getY(), (_abajo ? _e.tecla2.brighter(0.08f) : _e.tecla2).brighter(claro), 0, r.getBottom(), false});
	_g.fillPath(_forma, baja);
	if(!_abajo)
	{
		const Graphics::ScopedSaveState guarda(_g);
		_g.reduceClipRegion(_forma);
		_g.setGradientFill({juce::Colours::white.withAlpha(0.38f), 0, r.getY(), juce::Colours::transparentWhite, 0, r.getY() + r.getHeight() * 0.5f, false});
		_g.strokePath(_forma, juce::PathStrokeType(3.0f));
	}
	_g.setColour(juce::Colours::black.withAlpha(0.8f));
	_g.strokePath(_forma, juce::PathStrokeType(1.0f), baja);
}

inline void luz(Graphics& _g, const Punto _c, const float _radio, const bool _prendida, const Colour _color)
{
	if(_prendida)
	{
		const float h = _radio * 3.4f;
		juce::ColourGradient halo(_color.withAlpha(0.60f), _c.x, _c.y, _color.withAlpha(0.0f), _c.x, _c.y + h, true);
		halo.addColour(0.45, _color.withAlpha(0.20f));
		_g.setGradientFill(halo);
		_g.fillPath(circulo(_c, h));
	}
	_g.setColour(juce::Colours::black.withAlpha(0.85f));
	_g.fillPath(circulo(_c, _radio + 0.9f));
	const auto borde = _prendida ? _color : _color.withMultipliedBrightness(0.26f);
	const auto centro = _prendida ? _color.interpolatedWith(juce::Colours::white, 0.72f) : _color.withMultipliedBrightness(0.46f);
	_g.setGradientFill({centro, _c.x, _c.y - _radio * 0.25f, borde, _c.x, _c.y + _radio, true});
	_g.fillPath(circulo(_c, _radio));
	_g.setColour(juce::Colours::white.withAlpha(_prendida ? 0.55f : 0.22f));
	_g.fillEllipse(Rect(_radio * 0.75f, _radio * 0.45f).withCentre(_c.translated(-_radio * 0.2f, -_radio * 0.5f)));
}

enum class Perilla { Plastico, Metal };
inline float angulo(const float _v) { return Pi * 1.5f * (_v - 0.5f); }	// de las 7 a las 5

// Las rayitas alrededor. Van en el fondo.
inline void escala(Graphics& _g, const Punto _c, const float _radio, const Colour _color, const int _marcas = 11)
{
	for(int i = 0; i < _marcas; ++i)
	{
		const float a = angulo(float(i) / float(_marcas - 1));
		const bool larga = i == 0 || i == _marcas - 1 || i * 2 == _marcas - 1;
		_g.setColour(_color.withMultipliedAlpha(larga ? 1.0f : 0.7f));
		_g.drawLine({_c.getPointOnCircumference(_radio * 1.20f, a), _c.getPointOnCircumference(_radio * (larga ? 1.40f : 1.32f), a)}, larga ? 1.5f : 1.0f);
	}
}

// La luz queda quieta cuando la perilla gira: sólo se mueven las estrías y la marca
inline void perilla(Graphics& _g, const Punto _c, const float _radio, const float _v, const Estilo& _e, const Perilla _tipo, const bool _encima = false)
{
	const float a = angulo(_v), claro = _encima ? 0.12f : 0.0f;
	const auto arriba = _e.tapa.brighter(claro), abajo = _e.tapa2.brighter(claro);
	const auto falda = circulo(_c, _radio);
	sombra(_g, falda, _radio * 0.30f, 0.62f);
	// la falda, con estrías
	_g.setGradientFill({arriba.darker(0.25f), _c.x, _c.y - _radio, abajo.darker(0.55f), _c.x, _c.y + _radio, false});
	_g.fillPath(falda);
	const int estrias = juce::jlimit(24, 60, int(_radio * 1.7f));
	for(int i = 0; i < estrias; ++i)
	{
		const float x = a + float(i) * 2 * Pi / float(estrias), cara = 0.5f + 0.5f * std::cos(x);	// 1 mira arriba
		_g.setColour(juce::Colours::white.withAlpha(0.05f + 0.30f * cara));
		_g.drawLine({_c.getPointOnCircumference(_radio * 0.84f, x), _c.getPointOnCircumference(_radio * 0.975f, x)}, _radio * 0.045f);
	}
	_g.setColour(juce::Colours::black.withAlpha(0.75f));
	_g.strokePath(falda, juce::PathStrokeType(1));
	// la cara de arriba
	const float rc = _radio * 0.80f;
	const auto tapa = circulo(_c, rc);
	_g.setColour(juce::Colours::black.withAlpha(0.55f));
	_g.fillPath(circulo(_c.translated(0, _radio * 0.03f), rc * 1.04f));
	if(_tipo == Perilla::Metal)		// torneado: brillos en abanico, opuestos de a dos
	{
		const Graphics::ScopedSaveState guarda(_g);
		_g.reduceClipRegion(tapa);
		const auto medio = arriba.interpolatedWith(abajo, 0.62f);
		_g.setColour(medio);
		_g.fillPath(tapa);
		constexpr int Gajos = 120;
		for(int i = 0; i < Gajos; ++i)
		{
			const float x = float(i) * 2 * Pi / Gajos;
			const float b = std::pow(std::abs(std::cos(x - 0.55f)), 5.0f) * 0.85f + std::pow(std::abs(std::sin(x - 0.35f)), 12.0f) * 0.30f;
			Path gajo;
			gajo.startNewSubPath(_c);
			gajo.lineTo(_c.getPointOnCircumference(rc * 1.1f, x));
			gajo.lineTo(_c.getPointOnCircumference(rc * 1.1f, x + 2.6f * Pi / Gajos));
			gajo.closeSubPath();
			_g.setColour(medio.interpolatedWith(arriba.brighter(0.9f), juce::jlimit(0.0f, 1.0f, b)));
			_g.fillPath(gajo);
		}
		for(float r = rc * 0.18f; r < rc; r += 1.5f)
		{
			_g.setColour(juce::Colours::black.withAlpha(0.045f));
			_g.strokePath(circulo(_c, r), juce::PathStrokeType(0.6f));
		}
	}
	else							// plástico: apenas cóncavo
	{
		_g.setGradientFill({arriba, _c.x, _c.y - rc, abajo, _c.x, _c.y + rc, false});
		_g.fillPath(tapa);
		_g.setGradientFill({abajo.brighter(0.06f), _c.x, _c.y - rc, arriba.darker(0.35f), _c.x, _c.y + rc, false});
		_g.fillPath(circulo(_c, rc * 0.88f));
	}
	_g.setGradientFill({juce::Colours::white.withAlpha(0.55f), _c.x, _c.y - rc, juce::Colours::transparentWhite, _c.x, _c.y + rc * 0.3f, false});
	_g.strokePath(circulo(_c, rc - 0.6f), juce::PathStrokeType(1.1f));
	// la marca, calada
	const juce::Line<float> m(_c.getPointOnCircumference(rc * 0.36f, a), _c.getPointOnCircumference(rc * 0.90f, a));
	Path raya;
	raya.addLineSegment(m, std::max(2.0f, _radio * 0.11f));
	_g.setColour((_tipo == Perilla::Metal ? juce::Colours::white : juce::Colours::black).withAlpha(0.45f));
	_g.fillPath(raya, juce::AffineTransform::translation(0, 1));
	_g.setColour(_e.marca);
	_g.fillPath(raya);
}

// La canaleta y su escala no cambian: van en el fondo
inline Rect recorrido(const Rect _canal) { return _canal.reduced(0, _canal.getWidth() * 0.62f); }
inline void canaleta(Graphics& _g, const Rect _canal, const Estilo& _e, const Colour _marcas)
{
	hundido(_g, _canal, 2, _e.hueco);
	_g.setColour(_e.hueco.brighter(0.14f));
	_g.fillRect(_canal.withSizeKeepingCentre(_canal.getWidth() * 0.16f, _canal.getHeight() - 8));
	const auto r = recorrido(_canal);
	for(int i = 0; i <= 10; ++i)
	{
		_g.setColour(_marcas.withMultipliedAlpha(i % 5 ? 0.65f : 1.0f));
		_g.fillRect(_canal.getRight() + 2.5f, r.getY() + r.getHeight() * float(i) / 10 - 0.5f, i % 5 ? 3.0f : 6.0f, 1.0f);
	}
}
inline void tapaSlider(Graphics& _g, const Rect _canal, const float _v, const Estilo& _e, const bool _agarrado = false)
{
	const auto r = recorrido(_canal);
	const float w = _canal.getWidth() - 2;
	const auto t = Rect(w, w * 0.98f).withCentre({_canal.getCentreX(), r.getBottom() - r.getHeight() * _v});
	const auto p = redondeado(t, 1.8f);
	const float claro = _agarrado ? 0.2f : 0.0f;
	const auto a = _e.tapa.brighter(claro), b = _e.tapa2.brighter(claro);
	sombra(_g, p, 4, 0.7f);
	{
		const Graphics::ScopedSaveState guarda(_g);
		_g.reduceClipRegion(p);
		const auto alta = t.withHeight(t.getHeight() / 2), baja = t.withTrimmedTop(t.getHeight() / 2);
		_g.setGradientFill({a.brighter(0.15f), 0, alta.getY(), a.interpolatedWith(b, 0.45f), 0, alta.getBottom(), false});
		_g.fillRect(alta);
		_g.setGradientFill({a.interpolatedWith(b, 0.6f), 0, baja.getY(), b.darker(0.25f), 0, baja.getBottom(), false});
		_g.fillRect(baja);
		_g.setColour(juce::Colours::white.withAlpha(0.35f));
		_g.fillRect(t.withHeight(1));
	}
	_g.setColour(_e.marca);
	_g.fillRect(t.withSizeKeepingCentre(t.getWidth(), 2.0f));
	_g.setColour(juce::Colours::black.withAlpha(0.8f));
	_g.strokePath(p, juce::PathStrokeType(0.9f));
}

// ---- Pantalla --------------------------------------------------------------

// Primero pantalla(), después lo que muestra, y al final reflejo()
inline void pantalla(Graphics& _g, const Rect _r, const Colour _fondo)
{
	hundido(_g, _r.expanded(5), 5, Colour(0xff141416));
	_g.setGradientFill({_fondo.brighter(0.14f), _r.getCentreX(), _r.getCentreY(), _fondo.darker(0.28f), _r.getX(), _r.getY(), true});
	_g.fillRoundedRectangle(_r, 2.5f);
}
// La franja de luz sobre el vidrio. En las pantallas oscuras se nota más: va más suave
inline void franja(Graphics& _g, const Rect _r, const bool _oscura)
{
	const Graphics::ScopedSaveState guarda(_g);
	_g.reduceClipRegion(redondeado(_r, 2.5f));
	const float w = _r.getWidth(), k = _r.getHeight() * 0.35f, a = _oscura ? 0.05f : 0.09f;
	Path b;
	b.addQuadrilateral(_r.getX() + w * 0.60f + k, _r.getY(), _r.getX() + w * 0.80f + k, _r.getY(), _r.getX() + w * 0.80f - k, _r.getBottom(), _r.getX() + w * 0.60f - k, _r.getBottom());
	_g.setGradientFill({juce::Colours::white.withAlpha(a), 0, _r.getY(), juce::Colours::white.withAlpha(a * 0.15f), 0, _r.getBottom(), false});
	_g.fillPath(b);
}
inline void reflejo(Graphics& _g, const Rect _r, const bool _oscura = false)
{
	const Graphics::ScopedSaveState guarda(_g);
	_g.reduceClipRegion(redondeado(_r, 2.5f));
	_g.setGradientFill({juce::Colours::black.withAlpha(0.45f), 0, _r.getY(), juce::Colours::transparentBlack, 0, _r.getY() + 8, false});
	_g.fillRect(_r.withHeight(8));
	franja(_g, _r, _oscura);
}
// Para envolventes, ondas o filtros, siempre recortada al vidrio. Con brillo si el trazo es luz (claro sobre oscuro);
// sin brillo si es tinta (oscuro sobre claro), porque queda una mancha.
inline void curva(Graphics& _g, const Path& _p, const Rect _vidrio, const Colour _c, const bool _brilla, const float _grosor = 1.6f)
{
	const Graphics::ScopedSaveState guarda(_g);
	_g.reduceClipRegion(redondeado(_vidrio, 2.5f));
	if(_brilla)
		for(const float e : {6.0f, 3.4f})
		{
			_g.setColour(_c.withAlpha(0.13f));
			_g.strokePath(_p, juce::PathStrokeType(_grosor + e, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
		}
	_g.setColour(_c);
	_g.strokePath(_p, juce::PathStrokeType(_grosor, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ---- El fondo, pintado una sola vez por tamaño de ventana ------------------

class Fondo
{
public:
	void dibujar(Graphics& _g, const int _ancho, const int _alto, const std::function<void(Graphics&)>& _pintar)
	{
		const float e = _g.getInternalContext().getPhysicalPixelScaleFactor();
		if(m_imagen.isNull() || e != m_escala || _ancho != m_ancho || _alto != m_alto)
		{
			m_escala = e; m_ancho = _ancho; m_alto = _alto;
			m_imagen = juce::Image(juce::Image::RGB, int(std::ceil(float(_ancho) * e)), int(std::ceil(float(_alto) * e)), true);
			Graphics g(m_imagen);
			g.addTransform(juce::AffineTransform::scale(e));
			_pintar(g);
		}
		_g.drawImageTransformed(m_imagen, juce::AffineTransform::scale(1 / m_escala));
	}
	void olvidar() { m_imagen = {}; }	// si cambia el tema
private:
	juce::Image m_imagen;
	float m_escala = 0;
	int m_ancho = 0, m_alto = 0;
};

// Un componente opaco, con todo lo que tiene adentro, ya dibujado: se vuelve a pintar sólo lo que pidió repintarse.
// Para lo que se mueve encima, que si no obliga a pintar de nuevo lo de abajo. El de JUCE deja borroso con algunos tamaños de ventana.
class Guardado final : public juce::CachedComponentImage
{
public:
	explicit Guardado(juce::Component& _c) : m_c(_c) {}
	void paint(Graphics& _g) override
	{
		const float e = _g.getInternalContext().getPhysicalPixelScaleFactor();
		const auto todo = m_c.getLocalBounds();
		const int ancho = std::max(1, int(std::ceil(float(todo.getWidth()) * e))), alto = std::max(1, int(std::ceil(float(todo.getHeight()) * e)));
		if(m_imagen.isNull() || e != m_escala || ancho != m_imagen.getWidth() || alto != m_imagen.getHeight())
		{
			m_escala = e;
			m_imagen = juce::Image(juce::Image::RGB, ancho, alto, true);
			m_falta = {todo};
		}
		if(!m_c.isShowing())	// si no está a la vista, JUCE no avisa lo que cambió de lugar
			m_falta = {todo};
		for(const auto& r : std::exchange(m_falta, {}))	// de a uno: con varios juntos, JUCE arma una máscara de toda la ventana por cada figura
		{
			Graphics g(m_imagen);
			g.addTransform(juce::AffineTransform::scale(e));
			g.reduceClipRegion(r);
			m_c.paintEntireComponent(g, true);
		}
		_g.setOpacity(1);
		_g.drawImageTransformed(m_imagen, juce::AffineTransform::scale(1 / e));
	}
	bool invalidateAll() override { m_falta = {m_c.getLocalBounds()}; return true; }
	bool invalidate(const juce::Rectangle<int>& _r) override
	{
		auto r = _r.expanded(2).getIntersection(m_c.getLocalBounds());	// un poco más: con la ventana agrandada, los bordes caen entre dos píxeles
		const auto area = [](const juce::Rectangle<int>& _x) { return _x.getWidth() * _x.getHeight(); };
		for(size_t i = 0; i < m_falta.size();)	// los que están pegados, en uno solo
			if(const auto u = r.getUnion(m_falta[i]); area(u) <= area(r) + area(m_falta[i]) + 200)
			{
				r = u;
				m_falta.erase(m_falta.begin() + std::ptrdiff_t(i));
				i = 0;
			}
			else
				++i;
		if(!r.isEmpty())
			m_falta.push_back(r);
		return true;
	}
	void releaseResources() override { m_imagen = {}; }
private:
	juce::Component& m_c;
	juce::Image m_imagen;
	std::vector<juce::Rectangle<int>> m_falta;	// lo que hay que volver a pintar
	float m_escala = 0;
};
}
