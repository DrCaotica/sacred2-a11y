// dinput8.dll stand-in: the game's platform plugin imports dinput8.dll, so Windows loads this DLL from the game
// folder. Every export forwards to the system's dinput8.dll, loaded on first use (not in DllMain).
#include "log.h"

#include <windows.h>
#include <unknwn.h>
#include <mutex>

namespace
{
    HMODULE g_real = nullptr;
    std::once_flag g_once;

    FARPROC real(const char* name)
    {
        std::call_once(g_once, [] {
            wchar_t path[MAX_PATH];
            GetSystemDirectoryW(path, MAX_PATH);
            lstrcatW(path, L"\\dinput8.dll");
            g_real = LoadLibraryW(path);
        });
        return g_real ? GetProcAddress(g_real, name) : nullptr;
    }
}

extern "C"
{
    HRESULT WINAPI Proxy_DirectInput8Create(HINSTANCE inst, DWORD version, REFIID riid, LPVOID* out, LPUNKNOWN outer)
    {
        using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
        auto fn = reinterpret_cast<Fn>(real("DirectInput8Create"));
        const HRESULT hr = fn ? fn(inst, version, riid, out, outer) : E_FAIL;
        LOG("DirectInput8Create version {:#x} hr={:#x} outer={}", version, static_cast<uint32_t>(hr), outer != nullptr);
        return hr;
    }

    HRESULT WINAPI Proxy_DllCanUnloadNow()
    {
        using Fn = HRESULT(WINAPI*)();
        auto fn = reinterpret_cast<Fn>(real("DllCanUnloadNow"));
        return fn ? fn() : S_FALSE;
    }

    HRESULT WINAPI Proxy_DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID* out)
    {
        using Fn = HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*);
        auto fn = reinterpret_cast<Fn>(real("DllGetClassObject"));
        return fn ? fn(clsid, riid, out) : CLASS_E_CLASSNOTAVAILABLE;
    }

    HRESULT WINAPI Proxy_DllRegisterServer()
    {
        using Fn = HRESULT(WINAPI*)();
        auto fn = reinterpret_cast<Fn>(real("DllRegisterServer"));
        return fn ? fn() : E_FAIL;
    }

    HRESULT WINAPI Proxy_DllUnregisterServer()
    {
        using Fn = HRESULT(WINAPI*)();
        auto fn = reinterpret_cast<Fn>(real("DllUnregisterServer"));
        return fn ? fn() : E_FAIL;
    }

    const void* WINAPI Proxy_GetdfDIJoystick()
    {
        using Fn = const void*(WINAPI*)();
        auto fn = reinterpret_cast<Fn>(real("GetdfDIJoystick"));
        return fn ? fn() : nullptr;
    }
}
