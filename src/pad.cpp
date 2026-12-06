#include "pad.h"
#include "config.h"
#include "gamecode.h"
#include "log.h"
#include "order.h"
#include "world.h"

#include <windows.h>
#include <detours/detours.h>

#include <atomic>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// The gamepad as the game sees it. The game registers its input actions with TheForge (TheForge_OS.dll,
// addInputAction: an action id and a callback) and tells it which buttons belong to which action
// (addActionMappings); TheForge calls the callback when a button of the action changes. The mod hooks both: it puts
// its own function in front of every callback, so it sees each action event and can keep one from the game, and it
// keeps the mappings, so it knows which button an event came from.
namespace
{
    // TheForge's structures, as far as they are used (checked in the game: see docs/Welt.md).
    struct InputActionContext
    {
        void* userData;                 // +0x00: what the action was registered with
        uint8_t values[0x44];           // +0x08: the value (floats), pointers
        uint32_t actionId;              // +0x4C
        uint8_t phase;                  // +0x50: 0 started, 1 performed, 3 canceled (the button went up)
        uint8_t device;                 // +0x51: 1 the gamepad
    };
    static_assert(offsetof(InputActionContext, actionId) == 0x4C && offsetof(InputActionContext, phase) == 0x50);
    using ActionFn = bool(__cdecl*)(InputActionContext*);
    struct InputActionDesc
    {
        uint32_t actionId;
        ActionFn function;
        void* userData;
        uint8_t userId;
    };
    // One mapping of buttons to an action (0x34 bytes).
    struct ActionMappingDesc
    {
        int32_t type;                   // +0x00
        int32_t device;                 // +0x04: 1 the gamepad
        uint32_t actionId;              // +0x08
        int32_t buttons[4];             // +0x0C
        uint8_t rest[0x34 - 0x1C];
    };
    static_assert(sizeof(ActionMappingDesc) == 0x34);

    using AddActionFn = void(__cdecl*)(const InputActionDesc*, int);
    using AddMappingsFn = void(__cdecl*)(ActionMappingDesc*, uint32_t, int);
    AddActionFn g_addAction = nullptr;
    AddMappingsFn g_addMappings = nullptr;

    // One registration of the game's. The game registers every action with no user data, and what TheForge passes
    // as user data is not the registration's for every device, so an event cannot be told by it. Each registration
    // gets a few bytes of code of its own instead ("mov rdx, record; mov rax, dispatch; jmp rax"), registered in
    // place of the game's callback.
    struct Registration
    {
        uint32_t actionId;
        int target;
        ActionFn function;      // the game's callback
        void* stub;             // the code registered for it
    };
    std::mutex g_mutex;
    std::deque<Registration> g_registrations;                    // never shrinks: the stubs point at these
    std::unordered_map<uint32_t, std::vector<int>> g_buttons;    // action id -> the gamepad buttons mapped to it
    uint8_t* g_stubs = nullptr;
    size_t g_stubsUsed = 0;
    constexpr size_t kStubSize = 24;
    constexpr size_t kStubRoom = 4096 * 4;                       // 682 registrations

    // ---- Buttons and the modifier ------------------------------------------------------------------------------
    //
    // While the modifier (R3) is held, every other button goes to the mod alone: its events are kept from the game.
    // The modifier itself is kept from the game too; let go without another button having been pressed, it is handed
    // on as a short press (the game resets the camera on R3), so its own function stays.
    constexpr int kFirstButton = 0x2C;
    constexpr int kButtons = Pad::Count;
    constexpr ULONGLONG kRepeatDelay = 450;   // as the keyboard's (Keys)
    constexpr ULONGLONG kRepeatEvery = 110;

    struct ButtonState
    {
        bool down = false;          // held (whoever gets it)
        bool chord = false;         // went down while the modifier was held: the mod's until it is up
        bool kept = false;          // went down while a menu of the mod's had the buttons (Pad::keepForMenu)
        int chordPresses = 0;       // presses with the modifier since the last frame
        int plainPresses = 0;       // presses that went to the game since the last frame
        ULONGLONG since = 0;
        ULONGLONG lastRepeat = 0;
    };
    ButtonState g_state[kButtons];      // guarded by g_mutex
    bool g_modifierDown = false;
    bool g_chordUsed = false;
    bool g_framePressed[kButtons] = {};
    bool g_frameRepeated[kButtons] = {};
    bool g_framePlain[kButtons] = {};
    bool g_framePlainRepeated[kButtons] = {};
    bool g_frameDown[kButtons] = {};
    bool g_frameModifier = false;
    std::atomic<bool> g_menuKeeps{false};
    // The buttons a menu that the mod drives keeps from the game (Pad::keepForMenu).
    bool keptForMenu(int b)
    {
        return b == Pad::DpadUp || b == Pad::DpadDown || b == Pad::DpadLeft || b == Pad::DpadRight || b == Pad::Cross ||
               b == Pad::Circle || b == Pad::L1 || b == Pad::R1 || b == Pad::L2 || b == Pad::R2;
    }

    // Keys the mod uses together with Shift whose own action the game must not get then: G (Shift+G turns the
    // exploration guide on and off; G alone is the Divine Gift).
    constexpr int kShiftKeys[] = {'G'};
    struct KeptAction
    {
        uint32_t actionId;
        bool released;      // its key went up: the next press is looked at anew
        ULONGLONG at;       // when the press came
    };
    std::vector<KeptAction> g_keptActions;   // guarded by g_mutex

    // The gamepad button an action stands for (0 when it has none or several, or an axis).
    int buttonOf(uint32_t actionId)
    {
        const auto it = g_buttons.find(actionId);
        if (it == g_buttons.end() || it->second.size() != 1)
        {
            return 0;
        }
        const int b = it->second.front();
        return b >= kFirstButton && b < kFirstButton + kButtons ? b : 0;
    }

    bool __cdecl dispatch(InputActionContext* ctx, Registration* r)
    {
        if (ctx->device != 1)
        {
            // The keyboard's keys come through here as well (device 3; measured on 2.12.2026: G alone is action 3e,
            // the Divine Gift, and it came with Shift held just the same). A key the mod uses together with Shift
            // (kShiftKeys) is kept from the game while Shift is held: the action that starts then, until it ends.
            bool keep = false;
            {
                std::scoped_lock lock(g_mutex);
                const auto kept = std::find_if(g_keptActions.begin(), g_keptActions.end(), [&](const KeptAction& k) { return k.actionId == r->actionId; });
                if (ctx->phase == 0)
                {
                    bool combo = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 && World::hero() != nullptr;
                    if (combo)
                    {
                        combo = false;
                        for (int vk : kShiftKeys)
                        {
                            combo = combo || (GetAsyncKeyState(vk) & 0x8000) != 0;
                        }
                    }
                    const ULONGLONG now = GetTickCount64();
                    if (combo)
                    {
                        if (kept == g_keptActions.end())
                        {
                            g_keptActions.push_back({r->actionId, false, now});
                        }
                        else
                        {
                            kept->released = false;
                            kept->at = now;
                        }
                        keep = true;
                    }
                    else if (kept != g_keptActions.end())
                    {
                        // Another registration of the same press (it comes in the same moment) is kept too; a press
                        // later, without Shift, is the game's again - also when the kept one's end never came.
                        keep = !kept->released && now - kept->at < 100;
                        if (!keep)
                        {
                            g_keptActions.erase(kept);
                        }
                    }
                }
                else if (kept != g_keptActions.end())
                {
                    keep = true;
                    if (ctx->phase == 3)
                    {
                        kept->released = true;
                    }
                }
            }
            // (Log level 3: what the keyboard and the mouse make of the game's actions - which action a key is.)
            if (Config::settings.logLevel >= 3 && ctx->phase != 1)
            {
                LOG("Pad: device {} action {:x} phase {}{}", ctx->device, r->actionId, ctx->phase, keep ? " (kept from the game: Shift + a key of the mod's)" : "");
            }
            return keep ? true : r->function(ctx);
        }
        bool swallow = false;
        bool replay = false;
        int button = 0;
        {
            std::scoped_lock lock(g_mutex);
            button = buttonOf(r->actionId);
            if (button)
            {
                ButtonState& s = g_state[button - kFirstButton];
                const bool up = ctx->phase == 3;
                const bool started = ctx->phase == 0 && !s.down;
                const bool modifier = Config::settings.padModifier && button == Pad::R3;
                if (modifier)
                {
                    if (started)
                    {
                        g_modifierDown = true;
                        g_chordUsed = false;
                    }
                    if (!up)
                    {
                        s.down = true;
                    }
                    // Every registration of the modifier's action gets its own events: each hands the press on
                    // itself when the modifier goes up unused.
                    replay = up && !g_chordUsed;
                    if (up)
                    {
                        s.down = false;
                        g_modifierDown = false;
                    }
                    swallow = true;
                }
                else
                {
                    if (started)
                    {
                        s.since = GetTickCount64();
                        s.lastRepeat = s.since;
                        s.chord = Config::settings.padModifier && g_modifierDown;
                        s.kept = !s.chord && g_menuKeeps.load() && keptForMenu(button);
                        if (s.chord)
                        {
                            g_chordUsed = true;
                            ++s.chordPresses;
                        }
                        else
                        {
                            ++s.plainPresses;
                        }
                    }
                    if (!up)
                    {
                        s.down = true;
                    }
                    swallow = s.chord || s.kept;
                    if (up)
                    {
                        // Several registrations of one button each get the release: the chord ends with the frame.
                        s.down = false;
                    }
                }
            }
            else if (Config::settings.padModifier && g_modifierDown)
            {
                // The triggers as axes (4 and 5) are actions of their own: the mod's as well while the modifier is held.
                const auto it = g_buttons.find(r->actionId);
                swallow = it != g_buttons.end() && it->second.size() == 1 && (it->second.front() == 4 || it->second.front() == 5);
            }
        }
        if (Config::settings.logLevel >= 3)
        {
            LOG("Pad: action {:x} phase {} button {:x}{}{}", r->actionId, ctx->phase, button, swallow ? " (kept from the game)" : "",
                replay ? " (handed on as a short press)" : "");
        }
        if (button == Pad::Cross && ctx->phase == 0 && !swallow)
        {
            Order::traceFor(1000);   // log level 2: what the game makes of Cross, to compare with the key (CrossKey)
        }
        if (replay)
        {
            const uint8_t phase = ctx->phase;
            ctx->phase = 0;
            r->function(ctx);
            ctx->phase = 1;
            r->function(ctx);
            ctx->phase = phase;
            return r->function(ctx);
        }
        return swallow ? true : r->function(ctx);
    }

    // The code for a registration; null when there is no room left.
    void* makeStub(Registration* r)
    {
        if (!g_stubs)
        {
            g_stubs = static_cast<uint8_t*>(VirtualAlloc(nullptr, kStubRoom, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        }
        if (!g_stubs || g_stubsUsed + kStubSize > kStubRoom)
        {
            return nullptr;
        }
        uint8_t* p = g_stubs + g_stubsUsed;
        g_stubsUsed += kStubSize;
        const uintptr_t record = reinterpret_cast<uintptr_t>(r);
        const uintptr_t target = reinterpret_cast<uintptr_t>(&dispatch);
        p[0] = 0x48; p[1] = 0xBA;                    // mov rdx, imm64
        std::memcpy(p + 2, &record, 8);
        p[10] = 0x48; p[11] = 0xB8;                  // mov rax, imm64
        std::memcpy(p + 12, &target, 8);
        p[20] = 0xFF; p[21] = 0xE0;                  // jmp rax
        p[22] = 0xCC; p[23] = 0xCC;
        FlushInstructionCache(GetCurrentProcess(), p, kStubSize);
        return p;
    }

    void __cdecl addActionHook(const InputActionDesc* desc, int target)
    {
        if (!desc || !desc->function)
        {
            g_addAction(desc, target);
            return;
        }
        void* stub = nullptr;
        {
            std::scoped_lock lock(g_mutex);
            // The game registers everything again when a game is loaded: the same registration keeps its stub.
            for (Registration& r : g_registrations)
            {
                if (r.actionId == desc->actionId && r.target == target && r.function == desc->function)
                {
                    stub = r.stub;
                }
            }
            if (!stub)
            {
                g_registrations.push_back({desc->actionId, target, desc->function, nullptr});
                Registration& r = g_registrations.back();
                r.stub = makeStub(&r);
                stub = r.stub;
                if (!stub)
                {
                    g_registrations.pop_back();
                }
            }
        }
        if (!stub)
        {
            g_addAction(desc, target);   // no room: the game's own callback, unseen by the mod
            return;
        }
        // The game's description with the stub in the callback's place. The bytes behind the fields known here are
        // taken along, should TheForge's structure be longer.
        union
        {
            InputActionDesc desc;
            uint8_t bytes[64];
        } mine;
        std::memcpy(mine.bytes, desc, sizeof(InputActionDesc));
        if (GameCode::readable(desc, sizeof(mine.bytes)))
        {
            std::memcpy(mine.bytes, desc, sizeof(mine.bytes));
        }
        mine.desc.function = reinterpret_cast<ActionFn>(stub);
        g_addAction(&mine.desc, target);
    }

    void __cdecl addMappingsHook(ActionMappingDesc* mappings, uint32_t count, int target)
    {
        if (mappings)
        {
            std::scoped_lock lock(g_mutex);
            int pad = 0;
            for (uint32_t i = 0; i < count; ++i)
            {
                const ActionMappingDesc& m = mappings[i];
                if (m.device != 1)
                {
                    if (Config::settings.logLevel >= 3)
                    {
                        LOG("Pad: mapping of device {} type {} action {:x} buttons {:x} {:x} {:x} {:x}", m.device, m.type, m.actionId,
                            m.buttons[0], m.buttons[1], m.buttons[2], m.buttons[3]);
                    }
                    continue;
                }
                ++pad;
                std::vector<int>& list = g_buttons[m.actionId];
                for (int b : m.buttons)
                {
                    if (b > 0 && std::find(list.begin(), list.end(), b) == list.end())
                    {
                        list.push_back(b);
                    }
                }
                if (Config::settings.logLevel >= 3)
                {
                    LOG("Pad: mapping type {} action {:x} buttons {:x} {:x} {:x} {:x}", m.type, m.actionId, m.buttons[0], m.buttons[1],
                        m.buttons[2], m.buttons[3]);
                }
            }
            LOG("Pad: {} mappings added (target {}), {} of them for the gamepad", count, target, pad);
        }
        g_addMappings(mappings, count, target);
    }
}

void Pad::install()
{
    HMODULE forge = GetModuleHandleW(L"TheForge_OS.dll");
    g_addAction = forge ? reinterpret_cast<AddActionFn>(GetProcAddress(forge,
        "?addInputAction@@YAXPEBUInputActionDesc@@W4InputActionMappingDeviceTarget@@@Z")) : nullptr;
    g_addMappings = forge ? reinterpret_cast<AddMappingsFn>(GetProcAddress(forge,
        "?addActionMappings@@YAXQEAUActionMappingDesc@@IW4InputActionMappingDeviceTarget@@@Z")) : nullptr;
    if (!g_addAction || !g_addMappings)
    {
        LOG("Pad: TheForge_OS.dll {}; its input functions were not found: the gamepad is not read", forge ? "loaded" : "not loaded yet");
        return;
    }
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(reinterpret_cast<void**>(&g_addAction), reinterpret_cast<void*>(&addActionHook));
    DetourAttach(reinterpret_cast<void**>(&g_addMappings), reinterpret_cast<void*>(&addMappingsHook));
    const LONG err = DetourTransactionCommit();
    LOG("Pad: TheForge's input functions {}", err == NO_ERROR ? "hooked" : "hook FAILED");
}

int Pad::registered()
{
    std::scoped_lock lock(g_mutex);
    return static_cast<int>(g_registrations.size());
}

void* Pad::callbackFor(unsigned actionId)
{
    std::scoped_lock lock(g_mutex);
    ActionFn found = nullptr;
    for (const Registration& r : g_registrations)
    {
        if (r.actionId != actionId || r.function == found)
        {
            continue;
        }
        bool shared = false;
        for (const Registration& other : g_registrations)
        {
            shared = shared || (other.function == r.function && other.actionId != actionId);
        }
        if (shared)
        {
            continue;
        }
        if (found)
        {
            return nullptr;   // two of its own: not what this was written for
        }
        found = r.function;
    }
    return reinterpret_cast<void*>(found);
}

void Pad::frame()
{
    const ULONGLONG now = GetTickCount64();
    std::scoped_lock lock(g_mutex);
    g_frameModifier = g_modifierDown;
    for (int i = 0; i < kButtons; ++i)
    {
        ButtonState& s = g_state[i];
        g_framePressed[i] = s.chordPresses > 0;
        g_framePlain[i] = s.plainPresses > 0;
        g_frameRepeated[i] = g_framePressed[i];
        g_framePlainRepeated[i] = g_framePlain[i];
        g_frameDown[i] = s.down;
        if (!g_framePressed[i] && !g_framePlain[i] && s.down && now - s.since >= kRepeatDelay && now - s.lastRepeat >= kRepeatEvery)
        {
            s.lastRepeat = now;
            (s.chord ? g_frameRepeated : g_framePlainRepeated)[i] = true;
        }
        s.chordPresses = 0;
        s.plainPresses = 0;
        if (!s.down)
        {
            s.chord = false;
        }
    }
}

bool Pad::chord(Button b)
{
    return b >= kFirstButton && b < kFirstButton + kButtons && g_framePressed[b - kFirstButton];
}

bool Pad::chordRepeated(Button b)
{
    return b >= kFirstButton && b < kFirstButton + kButtons && g_frameRepeated[b - kFirstButton];
}

bool Pad::pressedAlone(Button b)
{
    return b >= kFirstButton && b < kFirstButton + kButtons && g_framePlain[b - kFirstButton];
}

bool Pad::repeatedAlone(Button b)
{
    return b >= kFirstButton && b < kFirstButton + kButtons && g_framePlainRepeated[b - kFirstButton];
}

void Pad::keepForMenu(bool keep)
{
    g_menuKeeps = keep;
}

bool Pad::modifierDown()
{
    return g_frameModifier;
}
