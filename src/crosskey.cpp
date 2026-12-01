#include "crosskey.h"
#include "config.h"
#include "gamecode.h"
#include "log.h"
#include "order.h"
#include "pad.h"
#include "prompt.h"
#include "speech.h"
#include "world.h"

#include <windows.h>
#include <detours/detours.h>

#include <atomic>
#include <cstring>
#include <string>

// What the game does with Cross (found on 1.12.2026 in the exe of 26.11.2026, see docs/Welt.md "Kreuz per Taste"):
//
//   Each frame the game's input object fills its list of candidates (+0x50: what is within reach in front of the
//   hero, best first), then calls TheForge's updateInputSystem, which calls the callbacks of the buttons that
//   changed. Cross in the world is the action 0xB7; its callback (a lambda, "mov rdx, rcx; xor ecx, ecx; jmp f")
//   gathers the enemies in reach and then either starts the attack (flags that a second function, called every
//   frame, turns into the hero's command while the button is held) or uses the first candidate (one command to the
//   hero). The release goes to both. All of it returns at once unless the game's state names the gamepad as the
//   input device (state +0x198 == 1).
//
//   Cross is mapped to that action only in the input object's mode 1 (+0xB0: the world; 2 a window, 3 a cutscene,
//   0 a menu). On every change of mode the game resets the state of its attack itself.
//
// A press that is never let go leaves the game's "released" flag at 0, and its movement code then does nothing: the
// release is sent whatever happens to the key.
namespace
{
    constexpr uint32_t kCross = 0xB7;
    constexpr uint32_t kInputMode = 0xB0;
    constexpr uint32_t kCandidates = 0x50;
    constexpr size_t kCandidateSize = 0x18;

    // f(unused, InputActionContext*): what the lambda registered for the action jumps to.
    using CrossFn = bool(__fastcall*)(void* unused, void* context);
    using MemberFn = void(__fastcall*)(void* self);
    using UpdateInputFn = void(__cdecl*)(float, uint32_t, uint32_t);

    const char* const kCrossBody = "40 53 48 83 EC 20 80 7A 50 03 48 8B DA 75 ?? 48 8B 0D ?? ?? ?? ?? 41 B8 B7 00 00 00 E8";
    const char* const kAttackFrame =
        "40 55 48 81 EC E0 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 C8 00 00 00 48 8B E9 E8 ?? ?? ?? ?? 84 C0 0F 84 "
        "?? ?? ?? ?? E8 ?? ?? ?? ?? 83 B8 98 01 00 00 01 0F 85";
    const char* const kPrompt =
        "40 57 48 83 EC 40 48 8B F9 E8 ?? ?? ?? ?? 48 83 B8 C8 01 00 00 00 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B C8 E8 "
        "?? ?? ?? ?? 48 85 C0 74 ?? 80 3D ?? ?? ?? ?? 00";

    CrossFn g_cross = nullptr;
    MemberFn g_attackFrame = nullptr;      // the attack while the button is held, once per frame
    MemberFn g_prompt = nullptr;           // the interaction hint, once per frame
    UpdateInputFn g_updateInput = nullptr;
    void** g_inputGlobal = nullptr;        // the game's pointer to its input object
    uint8_t* g_released = nullptr;         // the game's flag "no attack or use button is held" (null: not found)
    std::atomic<bool> g_ready{false};
    bool g_promptHooked = false;

    std::atomic<bool> g_want{false};       // J as Clicks reports it
    std::atomic<ULONGLONG> g_wantTick{0};  // when it last reported
    std::atomic<bool> g_active{false};     // a press is with the game (written on the game's thread)
    bool g_spent = false;                  // this time the key is down has had its press (or was not to have one)
    bool g_dropEnds = false;               // the mouse code's stores stay dropped until the next frame's input
    // The first candidate: ref, kind << 32, hint type << 40, bit 63 set when there is one.
    std::atomic<uint64_t> g_candidate{0};

    void fault(const char* where)
    {
        LOG("CrossKey: the game's code faulted in {}; J goes back to the mod's own order", where);
        g_ready = false;
        g_active = false;
        g_dropEnds = false;
        Order::dropMouse(false);
        if (g_released)
        {
            *g_released = 1;   // whatever state the press is in: the movement keys must go on working
        }
    }

    // The game's code with the gamepad as the device for the length of the call. 0: done, 1: the state could not be
    // written (nothing was called), 2: the code faulted. (SEH: no objects to unwind in these two.)
    int callAsPad(CrossFn f, void* context)
    {
        if (!World::beginPadDevice())
        {
            return 1;
        }
        Order::keyCall(true);
        int result = 0;
        __try
        {
            f(nullptr, context);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            result = 2;
        }
        Order::keyCall(false);
        World::endPadDevice();
        return result;
    }

    int callAsPad(MemberFn f, void* self)
    {
        if (!World::beginPadDevice())
        {
            return 1;
        }
        Order::keyCall(true);
        int result = 0;
        __try
        {
            f(self);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            result = 2;
        }
        Order::keyCall(false);
        World::endPadDevice();
        return result;
    }

    // Cross as TheForge would report it: phase 0 started, 1 performed, 3 let go. The context is the game's
    // InputActionContext as far as this path reads it (the action at +0x4C, the phase at +0x50); the device at
    // +0x51 stays 0, as in the contexts the game makes up itself.
    bool send(uint8_t phase)
    {
        alignas(16) uint8_t context[0x80] = {};
        std::memcpy(context + 0x4C, &kCross, 4);
        context[0x50] = phase;
        const int result = callAsPad(g_cross, context);
        if (result == 2)
        {
            fault("the callback of Cross");
        }
        return result == 0;
    }

    void* inputObject()
    {
        if (!g_inputGlobal || !GameCode::readable(g_inputGlobal, sizeof(void*)))
        {
            return nullptr;
        }
        void* p = *g_inputGlobal;
        return p && GameCode::readable(p, 0xC0) ? p : nullptr;
    }

    void rememberCandidate(void* input)
    {
        const uint8_t* first = nullptr;
        const uint8_t* last = nullptr;
        std::memcpy(&first, static_cast<const uint8_t*>(input) + kCandidates, sizeof(first));
        std::memcpy(&last, static_cast<const uint8_t*>(input) + kCandidates + 8, sizeof(last));
        uint64_t packed = 0;
        if (first && last >= first + kCandidateSize && GameCode::readable(first, kCandidateSize))
        {
            uint32_t ref = 0;
            int32_t type = 0;
            std::memcpy(&ref, first, 4);
            std::memcpy(&type, first + 0x10, 4);
            packed = ref | (static_cast<uint64_t>(first[4]) << 32) | (static_cast<uint64_t>(static_cast<uint8_t>(type)) << 40) | (1ull << 63);
        }
        g_candidate = packed;
    }

    // The game's "released" flag stands at 0 although no press of the key's is out: its movement code would do
    // nothing. First the release once more, then the flag itself.
    void watchReleased(int mode, int device)
    {
        static ULONGLONG since = 0;
        static int tries = 0;
        if (!g_released || g_active || mode != 1 || device == 0 || device == 1 || *g_released != 0)
        {
            since = 0;
            tries = 0;
            return;
        }
        const ULONGLONG now = GetTickCount64();
        if (!since)
        {
            since = now;
            return;
        }
        if (now - since < 500)
        {
            return;
        }
        since = now;
        if (tries++ == 0)
        {
            LOG("CrossKey: the game still has a button held with the keyboard as the device; the release is sent once more");
            send(3);
        }
        else
        {
            LOG("CrossKey: still held; the game's flag is set back (the movement keys work again)");
            *g_released = 1;
        }
    }

    // Right after the game's own button callbacks ran: the key's press and release, as if TheForge had called them.
    void afterInput()
    {
        if (g_dropEnds)
        {
            Order::dropMouse(false);
            g_dropEnds = false;
        }
        if (!g_ready)
        {
            return;
        }
        void* input = inputObject();
        if (!input)
        {
            if (g_active)
            {
                g_active = false;
                Order::dropMouse(false);
            }
            g_candidate = 0;
            return;
        }
        int mode = 0;
        std::memcpy(&mode, static_cast<const uint8_t*>(input) + kInputMode, 4);
        const int device = World::inputDevice();
        // The key counts as up when the mod's frame has not reported for a while (it reports every frame).
        const bool want = g_want && GetTickCount64() - g_wantTick < 500;
        if (g_active)
        {
            if (mode != 1)
            {
                // A window, a cutscene: the game has reset the state of its attack itself and Cross is another
                // action now. Nothing to let go.
                g_active = false;
                Order::dropMouse(false);
                if (Config::settings.logLevel >= 2)
                {
                    LOG("CrossKey: the game left the world's input mode (now {}); the press ended there", mode);
                }
            }
            else if (!want || device == 1)
            {
                send(3);
                g_active = false;
                g_dropEnds = true;   // the frame of the release is the key's still
                if (Config::settings.logLevel >= 2)
                {
                    LOG("CrossKey: J let go");
                }
            }
        }
        else if (!want)
        {
            g_spent = false;
        }
        else if (!g_spent)
        {
            // One press per time the key goes down, as a button gives one: a key held through a window or a
            // cutscene does not press again when the world is back, and one that went down outside the world's
            // input mode does nothing.
            g_spent = true;
            if (mode == 1 && device != 0 && device != 1 && World::hero())
            {
                Order::stop();
                Order::traceFor(1000);
                Order::dropMouse(true);
                if (send(0))
                {
                    send(1);
                    g_active = g_ready.load();
                    if (Config::settings.logLevel >= 2)
                    {
                        LOG("CrossKey: J pressed: the game's code for Cross ran");
                    }
                }
                if (!g_active)
                {
                    Order::dropMouse(false);
                }
            }
            else if (Config::settings.logLevel >= 2)
            {
                LOG("CrossKey: J pressed, but not for the game's Cross now (input mode {}, device {})", mode, device);
            }
        }
        if (g_ready)
        {
            rememberCandidate(input);
            watchReleased(mode, device);
        }
    }

    void __cdecl updateInputHook(float dt, uint32_t width, uint32_t height)
    {
        g_updateInput(dt, width, height);
        afterInput();
    }

    // While the key's press is out the game's attack goes on as with Cross held: the function runs with the gamepad
    // as the device.
    void __fastcall attackFrameHook(void* self)
    {
        if (g_ready && g_active)
        {
            const int device = World::inputDevice();
            if (device != 0 && device != 1)
            {
                const int result = callAsPad(g_attackFrame, self);
                if (result == 2)
                {
                    fault("the attack's frame function");
                }
                if (result != 1)
                {
                    return;
                }
            }
        }
        g_attackFrame(self);
    }

    // With the keyboard as the device the hint is the gamepad's: about the first candidate.
    void __fastcall promptHook(void* self)
    {
        if (g_ready && Config::settings.crossHint)
        {
            const int device = World::inputDevice();
            if (device != 0 && device != 1)
            {
                const int result = callAsPad(g_prompt, self);
                if (result == 2)
                {
                    fault("the hint's function");
                }
                if (result != 1)
                {
                    return;
                }
            }
        }
        g_prompt(self);
    }
}

bool CrossKey::install()
{
    if (g_ready)
    {
        return true;
    }
    if (!Config::settings.crossKey)
    {
        LOG("CrossKey: off ([World] CrossKey=0); J stays the mod's own order");
        return false;
    }
    if (!Order::ready() || !Order::mouseStoreKnown())
    {
        LOG("CrossKey: the hook on the hero's commands or the mouse code's store is missing; J stays the mod's own order");
        return false;
    }
    const uintptr_t base = GameCode::base();
    // The callback the game registered for Cross alone, and the function it jumps to; else that function by its
    // bytes (the registrations were not seen, or the code is not what this was written for).
    uintptr_t body = 0;
    const uintptr_t lambda = reinterpret_cast<uintptr_t>(Pad::callbackFor(kCross));
    if (lambda && GameCode::matches(lambda, "48 8B D1 33 C9 E9"))
    {
        body = GameCode::followJumps(lambda + 5);
    }
    const bool registered = body && GameCode::matches(body, kCrossBody);
    if (!registered)
    {
        body = GameCode::findUnique(kCrossBody);
    }
    const uintptr_t attack = GameCode::findUnique(kAttackFrame);
    const uintptr_t prompt = GameCode::findUnique(kPrompt);
    HMODULE forge = GetModuleHandleW(L"TheForge_OS.dll");
    g_updateInput = forge ? reinterpret_cast<UpdateInputFn>(GetProcAddress(forge, "?updateInputSystem@@YAXMII@Z")) : nullptr;
    if (!body || !attack || !g_updateInput || !World::stateKnown())
    {
        LOG("CrossKey: not found - Cross +{:x}, attack frame +{:x}, updateInputSystem {}, the game's state {}; J stays the mod's own order",
            body ? body - base : 0, attack ? attack - base : 0, g_updateInput ? "yes" : "no", World::stateKnown() ? "yes" : "no");
        return false;
    }
    // "mov rcx, [rip + rel32]" at +0x0F of the function: the game's pointer to its input object.
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void*>(body + 0x12), 4);
    g_inputGlobal = reinterpret_cast<void**>(body + 0x16 + rel);
    if (!GameCode::readable(g_inputGlobal, sizeof(void*)))
    {
        LOG("CrossKey: the game's input object is not where the code says; J stays the mod's own order");
        return false;
    }
    g_cross = reinterpret_cast<CrossFn>(body);
    g_attackFrame = reinterpret_cast<MemberFn>(attack);
    if (prompt)
    {
        // "cmp byte ptr [rip + rel32], 0" at +0x2E of the hint's function: the "released" flag.
        std::memcpy(&rel, reinterpret_cast<const void*>(prompt + 0x30), 4);
        g_released = reinterpret_cast<uint8_t*>(prompt + 0x35 + rel);
        if (!GameCode::readable(g_released, 1))
        {
            g_released = nullptr;
        }
        g_prompt = reinterpret_cast<MemberFn>(prompt);
    }
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(reinterpret_cast<void**>(&g_attackFrame), reinterpret_cast<void*>(&attackFrameHook));
    DetourAttach(reinterpret_cast<void**>(&g_updateInput), reinterpret_cast<void*>(&updateInputHook));
    if (prompt)
    {
        DetourAttach(reinterpret_cast<void**>(&g_prompt), reinterpret_cast<void*>(&promptHook));
    }
    const LONG err = DetourTransactionCommit();
    g_promptHooked = err == NO_ERROR && prompt != 0;
    g_ready = err == NO_ERROR;
    LOG("CrossKey: Cross +{:x} ({}), attack frame +{:x}, hint +{:x}, input object at +{:x}, released flag +{:x}: {}",
        body - base, registered ? "as registered" : "by its bytes", attack - base, prompt ? prompt - base : 0,
        reinterpret_cast<uintptr_t>(g_inputGlobal) - base, g_released ? reinterpret_cast<uintptr_t>(g_released) - base : 0,
        g_ready ? "hooked; J is the gamepad's Cross" : "hook FAILED; J stays the mod's own order");
    return g_ready;
}

bool CrossKey::ready()
{
    return g_ready;
}

void CrossKey::setKey(bool down)
{
    g_want = down;
    g_wantTick = GetTickCount64();
}

bool CrossKey::active()
{
    return g_active;
}

void CrossKey::frame()
{
    uint32_t ref = 0;
    int kind = 0;
    uint8_t flags[4] = {};
    if (!g_ready || !Order::taken(ref, kind, flags))
    {
        return;
    }
    // Whom the command went to, once per target (an attack sends its command every frame).
    static uint32_t lastRef = 0;
    static int lastKind = 0;
    static ULONGLONG lastSeen = 0;
    const ULONGLONG now = GetTickCount64();
    const bool same = ref == lastRef && kind == lastKind && now - lastSeen < 3000;
    lastRef = ref;
    lastKind = kind;
    lastSeen = now;
    if (same)
    {
        return;
    }
    std::string name;
    uint32_t creature = 0;
    const bool known = Prompt::nameOf(ref, static_cast<uint32_t>(kind), name, creature);
    LOG("CrossKey: the game's command goes to '{}' (ref {}, kind {}, flags {:02x} {:02x} {:02x} {:02x}{})", name, ref, kind,
        flags[0], flags[1], flags[2], flags[3], known ? "" : ", not found in the mod's lists");
    if (!name.empty())
    {
        Speech::say(name, false, "target");
    }
}

bool CrossKey::candidate(uint32_t& ref, int& kind, int& type)
{
    const uint64_t packed = g_candidate.load();
    if (!g_ready || !(packed >> 63))
    {
        return false;
    }
    ref = static_cast<uint32_t>(packed);
    kind = static_cast<int>((packed >> 32) & 0xFF);
    type = static_cast<int>((packed >> 40) & 0xFF);
    return ref != 0;
}

bool CrossKey::padHint()
{
    return g_ready && g_promptHooked && Config::settings.crossHint;
}
