#include "testpad.h"
#include "config.h"
#include "guide.h"
#include "log.h"
#include "rml.h"
#include "util.h"

#include <windows.h>
#include <xinput.h>
#include <detours/detours.h>
#include <RmlUi/Core.h>

#include <atomic>
#include <cstdio>
#include <string>

// For tests without a person at the controls ([Debug] TestPad=1): the game asks XInput for its gamepads
// (XInputGetState, imported by TheForge_OS.dll from XInput1_4.dll); with the test pad on, pad 0 is always there and
// holds what the file Sacred2A11y-pad.txt in the game's folder says:
//   b <buttons hex> <ms>            buttons held for so long (XINPUT_GAMEPAD_*; 10000 left trigger, 20000 right)
//   s <lx> <ly> <rx> <ry> <ms>      the sticks, -100..100
//   d                               write a dump (as Ctrl+Shift+F6 does)
//   m                               show / close the blacksmith's window as a mock-up (Smith::mock)
//   p                               the horse trader's window as a mock-up (Horsetrader::mock): shown, another
//                                   mount, closed
//   h <x> <y>                       the UI's pointer there (RmlUi only, no mouse event of Windows)
//   e <event> <id> <title>          an event of the UI to an element of the visible documents of that title
//   g <x> <y> <z> <layer>           a target for the guide at that place of the world
//   a <seconds>                     for so long the left stick walks after the guide's tone (0: stop)
// The file is read and deleted once per frame.
namespace
{
    using GetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    GetStateFn g_getState = nullptr;
    bool g_on = false;

    std::atomic<uint32_t> g_buttons{0};
    std::atomic<ULONGLONG> g_buttonsUntil{0};
    std::atomic<int> g_lx{0}, g_ly{0}, g_rx{0}, g_ry{0};
    std::atomic<ULONGLONG> g_sticksUntil{0};
    std::atomic<DWORD> g_packet{1};
    ULONGLONG g_walkUntil = 0;          // until then the left stick walks after the guide's tone (0: not)
    bool g_dump = false;
    bool g_mock = false;
    bool g_horseMock = false;

    DWORD WINAPI getStateHook(DWORD index, XINPUT_STATE* state)
    {
        if (index != 0 || !state)
        {
            return g_getState(index, state);
        }
        const ULONGLONG now = GetTickCount64();
        const uint32_t b = now < g_buttonsUntil.load() ? g_buttons.load() : 0;
        const bool sticks = now < g_sticksUntil.load();
        *state = {};
        state->Gamepad.wButtons = static_cast<WORD>(b & 0xFFFF);
        state->Gamepad.bLeftTrigger = (b & 0x10000) ? 255 : 0;
        state->Gamepad.bRightTrigger = (b & 0x20000) ? 255 : 0;
        const auto axis = [](int v) { return static_cast<SHORT>(v * 327); };
        state->Gamepad.sThumbLX = sticks ? axis(g_lx) : 0;
        state->Gamepad.sThumbLY = sticks ? axis(g_ly) : 0;
        state->Gamepad.sThumbRX = sticks ? axis(g_rx) : 0;
        state->Gamepad.sThumbRY = sticks ? axis(g_ry) : 0;
        // A new packet number whenever something changed.
        static std::atomic<uint64_t> last{0};
        const uint64_t sig = (static_cast<uint64_t>(b) << 33) ^ (sticks ? (static_cast<uint64_t>(g_lx + 100) << 24 |
            static_cast<uint64_t>(g_ly + 100) << 16 | static_cast<uint64_t>(g_rx + 100) << 8 | static_cast<uint64_t>(g_ry + 100)) : 0);
        if (last.exchange(sig) != sig)
        {
            ++g_packet;
        }
        state->dwPacketNumber = g_packet.load();
        return ERROR_SUCCESS;
    }
}

void TestPad::install()
{
    if (!Config::settings.testPad)
    {
        return;
    }
    HMODULE xinput = LoadLibraryW(L"XInput1_4.dll");
    g_getState = xinput ? reinterpret_cast<GetStateFn>(GetProcAddress(xinput, "XInputGetState")) : nullptr;
    if (!g_getState)
    {
        LOG("TestPad: XInputGetState not found");
        return;
    }
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(reinterpret_cast<void**>(&g_getState), reinterpret_cast<void*>(&getStateHook));
    g_on = DetourTransactionCommit() == NO_ERROR;
    LOG("TestPad: {}", g_on ? "on: gamepad 0 is the test pad (Sacred2A11y-pad.txt)" : "hook FAILED");
}

bool TestPad::takeDumpRequest()
{
    const bool d = g_dump;
    g_dump = false;
    return d;
}

bool TestPad::takeHorseMockRequest()
{
    const bool m = g_horseMock;
    g_horseMock = false;
    return m;
}

bool TestPad::takeMockRequest()
{
    const bool m = g_mock;
    g_mock = false;
    return m;
}

void TestPad::frame()
{
    if (!g_on)
    {
        return;
    }
    // Walking after the guide's tone: the left stick where the tone came from in the last frame (the stick's up is
    // the camera's forward). A way through a cave can be walked like this without a person at the controls.
    if (g_walkUntil)
    {
        double forward = 0, right = 0;
        const ULONGLONG now = GetTickCount64();
        if (now >= g_walkUntil)
        {
            g_walkUntil = 0;
            g_sticksUntil = 0;
            LOG("TestPad: the walk after the guide's tone is over");
        }
        else if (Guide::aim(forward, right))
        {
            g_lx = static_cast<int>(right * 100);
            g_ly = static_cast<int>(forward * 100);
            g_rx = 0;
            g_ry = 0;
            g_sticksUntil = now + 150;
        }
    }
    static const std::wstring path = Util::gameDir() + L"\\Sacred2A11y-pad.txt";
    FILE* f = _wfopen(path.c_str(), L"r");
    if (!f)
    {
        return;
    }
    char line[128];
    while (fgets(line, sizeof(line), f))
    {
        unsigned buttons = 0;
        int ms = 0, lx = 0, ly = 0, rx = 0, ry = 0;
        if (sscanf(line, "b %x %d", &buttons, &ms) == 2)
        {
            g_buttons = buttons;
            g_buttonsUntil = GetTickCount64() + static_cast<ULONGLONG>(ms);
            LOG("TestPad: buttons {:x} for {} ms", buttons, ms);
        }
        else if (sscanf(line, "h %d %d", &lx, &ly) == 2)
        {
            // "h <x> <y>": tell RmlUi the pointer is there (context pixels; no mouse event of Windows)
            if (Rml::Context* ctx = Rml::GetContext(0))
            {
                ctx->ProcessMouseMove(lx, ly, 0);
                LOG("TestPad: pointer of the UI at {},{}", lx, ly);
            }
        }
        else if (char ev[32], id[48], title[48]; sscanf(line, "e %31s %47s %47s", ev, id, title) == 3)
        {
            // "e <event> <element id> <document title>": send the element an event of the UI (mouseover, mouseout,
            // click ...), in every visible document of that title
            int sent = 0;
            for (Rml::ElementDocument* d : Rmlx::visibleDocuments(title))
            {
                if (Rml::Element* el = d->GetElementById(id))
                {
                    el->DispatchEvent(Rml::String(ev), Rml::Dictionary());
                    ++sent;
                }
            }
            LOG("TestPad: event {} to #{} of {}: {} sent", ev, id, title, sent);
        }
        else if (double x = 0, y = 0, z = 0; sscanf(line, "g %lf %lf %lf %d", &x, &y, &z, &lx) == 4)
        {
            // "g <x> <y> <z> <layer>": a target for the guide at that place of the world
            Guide::setPlace({x, y, z}, "Testziel", lx);
            if (z == 0)
            {
                Guide::heightUnknown();
            }
            LOG("TestPad: guide target at ({:.0f},{:.0f},{:.0f}) layer {}", x, y, z, lx);
        }
        else if (sscanf(line, "a %d", &ms) == 1)
        {
            // "a <seconds>": for so long the left stick walks after the guide's tone (0: stop)
            g_walkUntil = GetTickCount64() + static_cast<ULONGLONG>(ms) * 1000;
            LOG("TestPad: walks after the guide's tone for {} s", ms);
        }
        else if (line[0] == 'p')
        {
            g_horseMock = true;   // "p": the horse trader's window as a mock-up (Horsetrader::mock)
        }
        else if (line[0] == 'm')
        {
            g_mock = true;   // "m": the blacksmith's window as a mock-up (Smith::mock)
        }
        else if (line[0] == 'd')
        {
            g_dump = true;   // "d": write a dump (without touching the keyboard, which would change the input device)
        }
        else if (sscanf(line, "s %d %d %d %d %d", &lx, &ly, &rx, &ry, &ms) == 5)
        {
            g_lx = lx;
            g_ly = ly;
            g_rx = rx;
            g_ry = ry;
            g_sticksUntil = GetTickCount64() + static_cast<ULONGLONG>(ms);
            LOG("TestPad: sticks {} {} {} {} for {} ms", lx, ly, rx, ry, ms);
        }
    }
    fclose(f);
    DeleteFileW(path.c_str());
}
