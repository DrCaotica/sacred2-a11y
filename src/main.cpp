// Entry: DllMain of the dinput8.dll stand-in. Installs the one hook everything runs from: Rml::Context::Update of
// the game's rmlui.dll, called on the game's thread once per frame and context.
#include "a11y.h"
#include "config.h"
#include "log.h"
#include "util.h"

#include <windows.h>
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
        DetourTransactionBegin();
        DetourUpdateThread(GetCurrentThread());
        DetourAttach(reinterpret_cast<void**>(&g_update), reinterpret_cast<void*>(&updateHook));
        if (g_keyDown)
        {
            DetourAttach(reinterpret_cast<void**>(&g_keyDown), reinterpret_cast<void*>(&keyDownHook));
        }
        const LONG err = DetourTransactionCommit();
        LOG("Hook Rml::Context::Update: {}", err == NO_ERROR ? "installed" : "FAILED");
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
        LOG("Sacred2A11y 0.1.0 loaded into {}", Util::utf8(Util::gameDir()));
        Config::load();
        install();
    }
    return TRUE;
}
