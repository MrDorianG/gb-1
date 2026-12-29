// De quién es el teclado de la PC: del DAW, salvo mientras se escribe en un campo de texto.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class Foco
{
public:
	void mirar(juce::Component&);		// cada tanto: recuerda qué ventana del DAW lo tiene
	void devolver(juce::Component&);

private:
	void* m_antes = nullptr;
};
