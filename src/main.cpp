// Entry: DllMain of the dinput8.dll stand-in. Installs the one hook everything runs from: Rml::Context::Update of
// the game's rmlui.dll, called on the game's thread once per frame and context.
#include "a11y.h"
#include "config.h"
#include "lang.h"
#include "updater.h"
#include "version.h"
#include "log.h"
#include "pad.h"
#include "util.h"

#include <windows.h>
#include <cstdlib>
#include <detours/detours.h>
#include <RmlUi/Core/Context.h>

namespace
{
    using UpdateFn = bool(__fastcall*)(Rml::Context*);
    UpdateFn g_update = nullptr;

    bool __fastcall updateHook(Rml::Context* self)
    {
        const bool r = g_update(self);
        A11y::onContextUpdated(self);
        return r;
    }

    using KeyFn = bool(__fastcall*)(Rml::Context*, unsigned char, int);
    KeyFn g_keyDown = nullptr;

    bool __fastcall keyDownHook(Rml::Context* self, unsigned char key, int mods)
    {
        if (A11y::takeKeyDown(self, key, mods))
        {
            return false;   // the mod's: RmlUi does not see it ("not handled", as for a key it ignores)
        }
        return g_keyDown(self, key, mods);
    }

    // A guard against a crash of the game: when it switches between gamepad and mouse while one of its windows is
    // open, it builds the window anew and destroys the old one's event listeners, but elements under the mouse
    // pointer still hold them. The next mouse move then sends "mouse out" to such an element and RmlUi calls a pure
    // virtual function of the destroyed listener - the game ends ("pure virtual function call"; seen in
    // Context::ProcessMouseMove -> UpdateHoverChain -> SendEvents -> Element::DispatchEvent). Here that call is
    // caught: the C runtime's pure-call handler throws while a mouse move is under way, and the mouse move is
    // given up. The stale elements go away when the game drops the old window.
    using MouseMoveFn = bool(__fastcall*)(Rml::Context*, int, int, int);
    MouseMoveFn g_mouseMove = nullptr;
    using PureCallHandler = void(__cdecl*)();
    PureCallHandler g_previousPureCall = nullptr;
    thread_local bool t_inMouseMove = false;
    struct PureCall
    {
    };

    void __cdecl pureCallHandler()
    {
        if (t_inMouseMove)
        {
            throw PureCall{};
        }
        if (g_previousPureCall)
        {
            g_previousPureCall();
        }
        abort();
    }

    bool __fastcall mouseMoveHook(Rml::Context* self, int x, int y, int mods)
    {
        const bool outer = t_inMouseMove;
        t_inMouseMove = true;
        bool result = true;
        try
        {
            result = g_mouseMove(self, x, y, mods);
        }
        catch (const PureCall&)
        {
            static int times = 0;
            if (++times <= 20)
            {
                LOG("Guard: a mouse move reached a listener the game had destroyed (pure virtual call); given up, the game goes on");
            }
        }
        t_inMouseMove = outer;
        return result;
    }

    void installGuard(HMODULE rml)
    {
        HMODULE crt = GetModuleHandleW(L"VCRUNTIME140.dll");
        using SetHandler = PureCallHandler(__cdecl*)(PureCallHandler);
        const auto set = crt ? reinterpret_cast<SetHandler>(GetProcAddress(crt, "_set_purecall_handler")) : nullptr;
        g_mouseMove = reinterpret_cast<MouseMoveFn>(GetProcAddress(rml, "?ProcessMouseMove@Context@Rml@@QEAA_NHHH@Z"));
        if (!set || !g_mouseMove)
        {
            LOG("Guard: not installed (runtime {}, ProcessMouseMove {})", set != nullptr, g_mouseMove != nullptr);
            g_mouseMove = nullptr;
            return;
        }
        g_previousPureCall = set(&pureCallHandler);
    }

    bool isGame()
    {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        const wchar_t* name = wcsrchr(path, L'\\');
        return name && _wcsicmp(name + 1, L"sacred2.exe") == 0;
    }

    void install()
    {
        HMODULE rml = GetModuleHandleW(L"rmlui.dll");
        if (!rml)
        {
            LOG("rmlui.dll is not loaded: the mod stays off");
            return;
        }
        g_update = reinterpret_cast<UpdateFn>(GetProcAddress(rml, "?Update@Context@Rml@@QEAA_NXZ"));
        if (!g_update)
        {
            LOG("Rml::Context::Update not exported: the mod stays off");
            return;
        }
        g_keyDown = reinterpret_cast<KeyFn>(GetProcAddress(rml, "?ProcessKeyDown@Context@Rml@@QEAA_NW4KeyIdentifier@Input@2@H@Z"));
        installGuard(rml);
        DetourTransactionBegin();
        DetourUpdateThread(GetCurrentThread());
        DetourAttach(reinterpret_cast<void**>(&g_update), reinterpret_cast<void*>(&updateHook));
        if (g_keyDown)
        {
            DetourAttach(reinterpret_cast<void**>(&g_keyDown), reinterpret_cast<void*>(&keyDownHook));
        }
        if (g_mouseMove)
        {
            DetourAttach(reinterpret_cast<void**>(&g_mouseMove), reinterpret_cast<void*>(&mouseMoveHook));
        }
        const LONG err = DetourTransactionCommit();
        LOG("Hook Rml::Context::Update: {}", err == NO_ERROR ? "installed" : "FAILED");
        LOG("Guard against the pure-call crash on mouse moves: {}", g_mouseMove && err == NO_ERROR ? "installed" : "off");
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(inst);
        if (!isGame())
        {
            return TRUE;
        }
        Log::init(Util::gameDir() + L"\\Sacred2A11y.log");
        LOG("Sacred2A11y {} loaded into {}", S2A11Y_VERSION, Util::utf8(Util::gameDir()));
        Config::load();
        Lang::detect();   // before anything is said (the main menu's first words come before Steam answers)
        install();
        Pad::install();
        Updater::start();
    }
    return TRUE;
}
