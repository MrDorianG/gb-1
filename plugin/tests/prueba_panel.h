// Mouse de mentira y fotos, para probar la ventana sin un DAW
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <cstdio>
#include <functional>

inline int fallas = 0;
inline void probar(const juce::String& n, const bool b)
{
	std::printf("%s  %s\n", b ? "bien " : "FALLA", n.toRawUTF8());
	std::fflush(stdout);
	fallas += !b;
}

inline void esperar(const int ms = 40) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
inline bool esperarA(const std::function<bool()>& listo, const int maximo = 10000)
{
	for(const auto t = juce::Time::getMillisecondCounter(); !listo() && juce::Time::getMillisecondCounter() - t < juce::uint32(maximo);)
		esperar(5);
	return listo();
}

inline juce::MouseEvent mouse(juce::Component& c, const juce::Point<float> p, const juce::Point<float> desde, const int clics = 1)
{
	const auto t = juce::Time::getCurrentTime();
	return {juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &c, &c, t, desde, t, clics, p != desde};
}
inline void arrastrar(juce::Component& c, const juce::Point<float> a, const juce::Point<float> b, const int pasos = 8)
{
	c.mouseDown(mouse(c, a, a));
	for(int i = 1; i <= pasos; ++i)
		c.mouseDrag(mouse(c, a + (b - a) * (float(i) / float(pasos)), a));
	c.mouseUp(mouse(c, b, a));
	esperar();
}
inline void clic(juce::Component& c, const juce::Point<float> p) { arrastrar(c, p, p, 0); }
inline void clic(juce::Button& b) { b.triggerClick(); esperar(130); }	// triggerClick llega por mensaje
inline void dobleClic(juce::Component& c, const juce::Point<float> p)
{
	clic(c, p);
	c.mouseDown(mouse(c, p, p, 2));
	c.mouseUp(mouse(c, p, p, 2));
	c.mouseDoubleClick(mouse(c, p, p, 2));	// JUCE lo avisa después de soltar
	esperar();
}

inline void foto(juce::Component& c, const juce::File& f, const float escala = 1)
{
	f.deleteFile();
	juce::FileOutputStream s(f);
	juce::PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(), true, escala), s);
}
