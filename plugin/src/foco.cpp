#include "foco.h"

#if JUCE_WINDOWS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

void Foco::mirar([[maybe_unused]] juce::Component& c)
{
#if JUCE_WINDOWS
	const auto* const ventana = c.getPeer();
	const auto h = GetFocus();
	if(!ventana || !h)
		return;
	const auto propia = HWND(ventana->getNativeHandle());
	if(h != propia && !IsChild(propia, h) && GetAncestor(h, GA_ROOT) == GetAncestor(propia, GA_ROOT))
		m_antes = h;
#endif
}

// JUCE suelta el campo, pero Windows le sigue mandando las teclas a la ventana del plugin.
// En FL no sirve dárselo a la ventana madre: sólo toca notas si vuelve a la que lo tenía.
void Foco::devolver(juce::Component& c)
{
	c.giveAwayKeyboardFocus();
#if JUCE_WINDOWS
	const auto* const ventana = c.getPeer();
	if(!ventana)
		return;
	const auto propia = HWND(ventana->getNativeHandle()), antes = HWND(m_antes);
	if(GetFocus() != propia)
		return;
	const bool sirve = antes && IsWindow(antes) && GetAncestor(antes, GA_ROOT) == GetAncestor(propia, GA_ROOT);
	if(const auto destino = sirve ? antes : GetParent(propia))
		SetFocus(destino);
#endif
}
