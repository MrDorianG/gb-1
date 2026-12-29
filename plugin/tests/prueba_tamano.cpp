// El tamaño de la ventana, hablado con el DAW como lo hace FL: lo que el DAW fija tiene que ser lo que el plugin contesta.
// Si no coinciden, los dos se corrigen sin fin y FL queda congelado. prueba_tamano GB-1.vst3
#define NOMINMAX
#include <windows.h>
#define RELEASE 1
#define INIT_CLASS_IID
#include <pluginterfaces/base/funknown.h>
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/gui/iplugview.h>
#include <pluginterfaces/gui/iplugviewcontentscalesupport.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstmessage.h>
#include <pluginterfaces/vst/ivsthostapplication.h>
#include <pluginterfaces/base/funknown.cpp>

#include <cstdio>
#include <filesystem>
#include <string>

using namespace Steinberg;

static int fallas = 0;
static void probar(const std::string& n, const bool b)
{
	std::printf("%s  %s\n", b ? "bien " : "FALLA", n.c_str());
	fallas += !b;
}

struct Marco final : IPlugFrame	// contesta como un DAW obediente: acepta el tamaño y lo confirma
{
	tresult PLUGIN_API resizeView(IPlugView* v, ViewRect* r) override
	{
		++pedidos;
		if(pedidos > 200)	// un DAW se quedaría acá para siempre
			return kResultFalse;
		SetWindowPos(ventana, nullptr, 0, 0, r->getWidth(), r->getHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		ViewRect a = *r;
		return v->onSize(&a);
	}
	tresult PLUGIN_API queryInterface(const TUID iid, void** o) override
	{
		*o = FUnknownPrivate::iidEqual(iid, IPlugFrame::iid) || FUnknownPrivate::iidEqual(iid, FUnknown::iid) ? this : nullptr;
		return *o ? kResultOk : kNoInterface;
	}
	uint32 PLUGIN_API addRef() override { return 1; }
	uint32 PLUGIN_API release() override { return 1; }
	HWND ventana = nullptr;
	int pedidos = 0;
};

static void mensajes(const DWORD ms)
{
	for(const auto t = GetTickCount(); GetTickCount() - t < ms;)
	{
		for(MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); DispatchMessageW(&m))
			TranslateMessage(&m);
		Sleep(1);
	}
}

static std::string texto(const ViewRect& r) { return std::to_string(r.getWidth()) + "x" + std::to_string(r.getHeight()); }
static bool igual(const ViewRect& a, const ViewRect& b) { return a.getWidth() == b.getWidth() && a.getHeight() == b.getHeight(); }

int main(int argc, char** argv)
{
	if(argc != 2)
		return 2;
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	SetEnvironmentVariableA("GB1_AJUSTES", "Garyware-prueba-tamano");
	_putenv("GB1_AJUSTES=Garyware-prueba-tamano");
	const auto ajustes = std::filesystem::path(_wgetenv(L"APPDATA")) / L"Garyware-prueba-tamano";
	std::error_code no;
	std::filesystem::remove_all(ajustes, no);
	OleInitialize(nullptr);
	const auto dll = LoadLibraryA(argv[1]);
	if(!dll)
		return std::printf("FALLA  no se pudo cargar %s\n", argv[1]), 1;
	if(const auto f = reinterpret_cast<bool(PLUGIN_API*)()>(GetProcAddress(dll, "InitDll")))
		f();
	auto* const fabrica = reinterpret_cast<IPluginFactory*(PLUGIN_API*)()>(GetProcAddress(dll, "GetPluginFactory"))();
	Vst::IComponent* c = nullptr;
	Vst::IEditController* e = nullptr;
	for(int i = 0; i < fabrica->countClasses(); ++i)
	{
		PClassInfo k;
		fabrica->getClassInfo(i, &k);
		if(!std::strcmp(k.category, "Audio Module Class"))
			fabrica->createInstance(k.cid, Vst::IComponent::iid, reinterpret_cast<void**>(&c));
	}
	TUID id;
	if(!c || c->initialize(nullptr) != kResultOk || c->getControllerClassId(id) != kResultOk
		|| fabrica->createInstance(id, Vst::IEditController::iid, reinterpret_cast<void**>(&e)) != kResultOk || e->initialize(nullptr) != kResultOk)
		return std::printf("FALLA  no arranca\n"), 1;
	Vst::IConnectionPoint *pc = nullptr, *pe = nullptr;
	c->queryInterface(Vst::IConnectionPoint::iid, reinterpret_cast<void**>(&pc));
	e->queryInterface(Vst::IConnectionPoint::iid, reinterpret_cast<void**>(&pe));
	pc->connect(pe);
	pe->connect(pc);

	for(const float escala : {1.f, 1.0625f, 1.1f, 1.25f, 1.5f, 1.75f, 2.f})
	{
		const auto n = "escala " + std::to_string(escala).substr(0, 6) + ": ";
		Marco marco;
		marco.ventana = CreateWindowExW(0, L"STATIC", L"", WS_POPUP | WS_CLIPCHILDREN, 0, 0, 1300, 850, nullptr, nullptr, nullptr, nullptr);
		auto* const v = e->createView(Vst::ViewType::kEditor);
		v->setFrame(&marco);
		IPlugViewContentScaleSupport* s = nullptr;
		v->queryInterface(IPlugViewContentScaleSupport::iid, reinterpret_cast<void**>(&s));
		s->setContentScaleFactor(escala);
		v->attached(marco.ventana, kPlatformTypeHWND);
		s->setContentScaleFactor(escala);
		mensajes(700);	// pasa también el control de escala de JUCE, cada medio segundo
		ViewRect r;
		v->getSize(&r);
		std::printf("       %sabre en %s\n", n.c_str(), texto(r).c_str());

		int distinto = 0, inestable = 0, hijo = 0, muchos = 0, total = 0;
		std::string a, b, h, m;
		const auto probarUno = [&](ViewRect pide) {
			++total;
			ViewRect q = pide;
			v->checkSizeConstraint(&q);
			ViewRect q2 = q;
			SetWindowPos(marco.ventana, nullptr, 0, 0, q.getWidth(), q.getHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			marco.pedidos = 0;
			ViewRect fija = q;
			v->onSize(&fija);
			v->checkSizeConstraint(&q2);
			if(!igual(q, q2) && !inestable++)
				a = texto(q) + " -> " + texto(q2);
			ViewRect dice;
			v->getSize(&dice);
			if(!igual(q, dice) && !distinto++)
				b = "el DAW fija " + texto(q) + " y contesta " + texto(dice);
			RECT w;
			GetWindowRect(GetWindow(marco.ventana, GW_CHILD), &w);
			if((w.right - w.left != q.getWidth() || w.bottom - w.top != q.getHeight()) && !hijo++)
				h = texto(q) + " y la ventana mide " + std::to_string(w.right - w.left) + "x" + std::to_string(w.bottom - w.top);
			if(marco.pedidos > 1 && !muchos++)
				m = texto(q) + ": " + std::to_string(marco.pedidos) + " pedidos";
		};
		for(int ancho = int(700 * escala); ancho < int(1500 * escala); ancho += 3)	// arrastrar la esquina, y un solo borde
		{
			probarUno({0, 0, ancho, int(ancho * 790. / 1240 + ancho % 5)});
			if(ancho % 4 == 0)
			{
				ViewRect ya;
				v->getSize(&ya);
				probarUno({0, 0, ya.getWidth() + 7, ya.getHeight()});
				v->getSize(&ya);
				probarUno({0, 0, ya.getWidth(), ya.getHeight() - 5});
			}
		}
		probarUno({0, 0, 1, 1});
		probarUno({0, 0, 9000, 9000});
		const auto de = [&](int k, const std::string& t) { return " (" + std::to_string(k) + " de " + std::to_string(total) + (k ? "; " + t : "") + ")"; };
		probar(n + "contesta el tamano que le fijaron" + de(distinto, b), !distinto);
		probar(n + "un tamano ya aceptado no cambia" + de(inestable, a), !inestable);
		probar(n + "la ventana mide lo que fijo el DAW" + de(hijo, h), !hijo);
		probar(n + "no pide otro tamano" + de(muchos, m), !muchos);

		marco.pedidos = 0;
		mensajes(700);
		probar(n + "quieta, no pide nada", marco.pedidos == 0);
		v->removed();
		v->setFrame(nullptr);
		s->release();
		v->release();
		DestroyWindow(marco.ventana);
	}
	std::filesystem::remove_all(ajustes, no);
	std::printf(fallas ? "\n%d fallas\n" : "\nTodo bien\n", fallas);
	std::fflush(stdout);
	TerminateProcess(GetCurrentProcess(), UINT(fallas != 0));	// lo que falta cerrar no es lo que se prueba
}
