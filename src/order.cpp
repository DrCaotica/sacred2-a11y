#include "order.h"
#include "config.h"
#include "gamecode.h"
#include "log.h"
#include "world.h"

#include <windows.h>
#include <detours/detours.h>
#include <intrin.h>

#include <atomic>
#include <cstddef>
#include <cstring>
#include <format>
#include <mutex>
#include <string>
#include <unordered_map>

namespace
{
    // The hero's input command as the game passes it (0x46 bytes).
    #pragma pack(push, 1)
    struct Command
    {
        uint32_t ref = 0;          // the target
        uint8_t kind = 0;          // 2: of the object manager, 1: of the world list
        uint8_t pad0[3] = {};
        uint32_t ref2 = 0;         // what the pointer is on: the same
        uint8_t kind2 = 0;
        uint8_t pad1[3] = {};
        World::Pos at;             // where the pointer is in the world: the target's place
        World::Pos at2;
        // [1] = 1: the left button went down (2: the right one). The game sets it in that one frame and, while the
        // button stays down on an enemy, [0] = 1 in the frames after; the mod sends [1] = 1 in every frame of an
        // order (with [0] = 1 after one frame of [1] the hero did not set off to someone to talk to).
        // [2] and [3]: what the pointer is on - 0 someone to talk to, 1 an enemy, 2 a door or a container (4, 0x20,
        // 0x30 seen on other things).
        uint8_t flags[4] = {};
        uint8_t gamepad = 0;
        uint8_t walking = 0;
        uint8_t rest[10] = {};
    };
    #pragma pack(pop)
    static_assert(offsetof(Command, at) == 0x10 && offsetof(Command, at2) == 0x28 && offsetof(Command, flags) == 0x40);

    constexpr uint32_t kSetCommand = 0x14E;
    constexpr uint32_t kGetCommand = 0x14F;

    using MessageFn = int64_t(__fastcall*)(void* self, uint32_t message, uint64_t a, void* b, uint64_t c);
    MessageFn g_message = nullptr;
    bool g_ready = false;

    // Each frame the game stores a command twice (movement keys, then the mouse), reads it back to send it on and
    // stores an empty one. The order takes the place of what is stored until it was read; the empty one passes.
    Command g_order;
    int g_frames = 0;          // frames the order still stands
    bool g_placed = false;     // stored in this round, not read yet
    bool g_read = false;       // read: the next store is the empty one

    // The game's own gamepad command with a target, as last stored (see Order::padTarget).
    std::atomic<uint64_t> g_padTarget{0};      // ref, kind << 32
    std::atomic<uint64_t> g_padTargetTick{0};

    // The game's gamepad code run for a key (CrossKey): see keyCall, dropMouse, taken.
    std::atomic<bool> g_keyCall{false};
    std::atomic<bool> g_dropMouse{false};
    uintptr_t g_mouseStore = 0;                // where the mouse code's store of the command returns to
    std::mutex g_takenMutex;
    struct
    {
        uint32_t ref = 0;
        uint8_t kind = 0;
        uint8_t flags[4] = {};
        bool fresh = false;
    } g_taken;                                 // guarded by g_takenMutex
    std::atomic<ULONGLONG> g_traceUntil{0};

    // Log level 2: the commands the game itself stores with a flag set (a click, a held button), once per change.
    void trace(const void* data)
    {
        static uint8_t last[14] = {};
        const auto* p = static_cast<const uint8_t*>(data);
        uint8_t now[14];
        std::memcpy(now, p, 5);
        std::memcpy(now + 5, p + 8, 5);
        std::memcpy(now + 10, p + 0x40, 4);
        if (std::memcmp(now, last, sizeof(now)) == 0 || (now[10] | now[11] | now[12] | now[13]) == 0)
        {
            return;
        }
        std::memcpy(last, now, sizeof(now));
        uint32_t ref = 0;
        uint32_t ref2 = 0;
        std::memcpy(&ref, p, 4);
        std::memcpy(&ref2, p + 8, 4);
        LOG("Order: the game's command: target {} kind {}, pointer on {} kind {}, flags {:02x} {:02x} {:02x} {:02x}, gamepad {}, walking {}",
            ref, p[4], ref2, p[12], p[0x40], p[0x41], p[0x42], p[0x43], p[0x44], p[0x45]);
    }

    // The window's lines, per place in the game's code: what it last stored or read, and how often again since (the
    // game stores and reads every frame; only what changes is worth a line). On the game's thread only.
    struct TraceSite
    {
        std::string last;
        int again = 0;
    };
    std::unordered_map<uintptr_t, TraceSite> g_traceSites;

    void traceFlush(uintptr_t from, TraceSite& site)
    {
        if (site.again > 0)
        {
            LOG("Order:   +{:x}: the same {} more times", from - GameCode::base(), site.again);
            site.again = 0;
        }
    }

    // traceFor: is the window open?
    bool tracing()
    {
        const ULONGLONG until = g_traceUntil.load();
        if (!until)
        {
            return false;
        }
        if (GetTickCount64() >= until)
        {
            g_traceUntil = 0;
            for (auto& [from, site] : g_traceSites)
            {
                traceFlush(from, site);
            }
            g_traceSites.clear();
            return false;
        }
        return true;
    }

    // One line of the window: a store or a read of the hero's command, and the place in the game's code it is from.
    void traceLine(const char* what, uintptr_t from, const void* data, const char* note)
    {
        const auto* c = static_cast<const Command*>(data);
        // A position the game has not set carries the layer 0x7F.
        std::string line = std::format("{} from +{:x}: target {} kind {}, flags {:02x} {:02x} {:02x} {:02x}, gamepad {}, walking {}, place {}{}",
            what, from - GameCode::base(), c->ref, c->kind, c->flags[0], c->flags[1], c->flags[2], c->flags[3], c->gamepad,
            c->walking, c->at.sz == 0x7F ? (c->at2.sz == 0x7F ? "none" : "second only") : "set", note);
        TraceSite& site = g_traceSites[from];
        if (line == site.last)
        {
            ++site.again;
            return;
        }
        traceFlush(from, site);
        LOG("Order: {}", line);
        site.last = std::move(line);
    }

    int64_t __fastcall messageHook(void* self, uint32_t message, uint64_t a, void* b, uint64_t c)
    {
        if ((message != kSetCommand && message != kGetCommand) || !b || self != World::hero())
        {
            return g_message(self, message, a, b, c);
        }
        const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress());
        const bool traced = Config::settings.logLevel >= 2 && tracing();
        if (message == kGetCommand)
        {
            if (g_frames > 0 && g_placed)
            {
                g_placed = false;
                g_read = true;
            }
            const int64_t result = g_message(self, message, a, b, c);
            if (traced)
            {
                traceLine("read", from, b, "");
            }
            return result;
        }
        if (Config::settings.logLevel >= 2)
        {
            trace(b);
        }
        const auto* cmd = static_cast<const Command*>(b);
        if (g_keyCall)
        {
            // The game's own gamepad code, run for the key: its command stands as it is.
            if (cmd->ref != 0)
            {
                std::scoped_lock lock(g_takenMutex);
                g_taken.ref = cmd->ref;
                g_taken.kind = cmd->kind;
                std::memcpy(g_taken.flags, cmd->flags, 4);
                g_taken.fresh = true;
            }
            if (traced)
            {
                traceLine("store", from, b, " (the gamepad's code, run for the key)");
            }
            return g_message(self, message, a, b, c);
        }
        if (g_dropMouse && g_mouseStore && from == g_mouseStore)
        {
            if (traced)
            {
                traceLine("store", from, b, " (the mouse code's: dropped)");
            }
            return 1;
        }
        if (g_frames <= 0)
        {
            if (cmd->gamepad && cmd->ref != 0 && (cmd->flags[0] | cmd->flags[1]))
            {
                g_padTarget = cmd->ref | (static_cast<uint64_t>(cmd->kind) << 32);
                g_padTargetTick = GetTickCount64();
            }
        }
        else if (g_read)
        {
            g_read = false;   // the empty one after the read
            --g_frames;
        }
        else
        {
            g_placed = true;
            Command mine = g_order;
            if (traced)
            {
                traceLine("store", from, &mine, " (the mod's order in its place)");
            }
            return g_message(self, message, a, &mine, c);
        }
        if (traced)
        {
            traceLine("store", from, b, "");
        }
        return g_message(self, message, a, b, c);
    }

    // The game stores the hero's command in a handful of places ("mov edx, 14Eh ... call qword ptr [rax]"). Only
    // the mouse code reads the command back right behind its store ("mov edx, 14Fh" within 0x40 bytes): where that
    // store returns to, 0 when it is not found or not the only one.
    uintptr_t findMouseStore()
    {
        uintptr_t found = 0;
        for (const uintptr_t at : GameCode::findPattern("BA 4E 01 00 00", 64))
        {
            const auto* p = reinterpret_cast<const uint8_t*>(at);
            if (!GameCode::readable(p, 0x48))
            {
                continue;
            }
            size_t call = 0;
            for (size_t i = 5; i < 0x24 && !call; ++i)
            {
                if (p[i] == 0xFF && p[i + 1] == 0x10)
                {
                    call = i;
                }
            }
            bool reads = false;
            for (size_t i = call + 2; call && i + 5 <= 0x40 && !reads; ++i)
            {
                reads = p[i] == 0xBA && p[i + 1] == 0x4F && p[i + 2] == 0x01 && p[i + 3] == 0x00 && p[i + 4] == 0x00;
            }
            if (!reads)
            {
                continue;
            }
            if (found)
            {
                return 0;
            }
            found = at + call + 2;
        }
        return found;
    }
}

bool Order::install()
{
    if (g_ready)
    {
        return true;
    }
    const uintptr_t vt = GameCode::vtableOf("cEntityCreature");
    if (!vt)
    {
        LOG("Order: no vtable of cEntityCreature");
        return false;
    }
    g_message = reinterpret_cast<MessageFn>(GameCode::followJumps(*reinterpret_cast<uintptr_t*>(vt)));
    const uintptr_t at = reinterpret_cast<uintptr_t>(g_message);
    if (!at || !GameCode::readable(g_message, 16))
    {
        LOG("Order: no message function");
        return false;
    }
    g_mouseStore = findMouseStore();
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(reinterpret_cast<void**>(&g_message), reinterpret_cast<void*>(&messageHook));
    const LONG err = DetourTransactionCommit();
    g_ready = err == NO_ERROR;
    LOG("Order: creature message function +{:x}: {}; the mouse code's store returns to +{:x}", at - GameCode::base(),
        g_ready ? "hooked" : "FAILED", g_mouseStore ? g_mouseStore - GameCode::base() : 0);
    return g_ready;
}

bool Order::ready()
{
    return g_ready;
}

namespace
{
    bool fill(Command& c, const void* target, uint32_t ref, int kind, bool hostile)
    {
        if (!g_ready || !World::hero() || !target || !World::posOf(target, c.at))
        {
            return false;
        }
        c.ref = c.ref2 = ref;
        c.kind = c.kind2 = static_cast<uint8_t>(kind);
        c.at2 = c.at;
        c.flags[2] = c.flags[3] = kind == 1 ? 2 : hostile ? 1 : 0;
        c.gamepad = World::inputDevice() == 1;
        return true;
    }
}

bool Order::leftClick(const void* target, uint32_t ref, int kind, bool hostile, int frames)
{
    Command c;
    if (frames <= 0 || !fill(c, target, ref, kind, hostile))
    {
        return false;
    }
    c.flags[1] = 1;
    g_frames = 0;
    g_order = c;
    g_placed = false;
    g_read = false;
    g_frames = frames;
    return true;
}

bool Order::hold(const void* target, uint32_t ref, int kind, bool hostile, int frames)
{
    Command c;
    if (g_frames <= 0 || g_order.ref != ref)
    {
        return leftClick(target, ref, kind, hostile, frames);   // nothing under way: a new click
    }
    if (frames <= 0 || !fill(c, target, ref, kind, hostile))
    {
        return false;
    }
    // The order under way goes on: where the target is now, and for longer.
    g_order.at = c.at;
    g_order.at2 = c.at2;
    g_order.flags[2] = c.flags[2];
    g_order.flags[3] = c.flags[3];
    g_frames = frames;
    return true;
}

void Order::stop()
{
    g_frames = 0;
    g_placed = false;
    g_read = false;
}

bool Order::padTarget(uint32_t& ref, int& kind, unsigned long long& tick)
{
    const uint64_t t = g_padTarget.load();
    ref = static_cast<uint32_t>(t);
    kind = static_cast<int>(t >> 32);
    tick = g_padTargetTick.load();
    return ref != 0;
}

bool Order::active()
{
    return g_frames > 0;
}

void Order::keyCall(bool on)
{
    g_keyCall = on;
}

void Order::dropMouse(bool on)
{
    g_dropMouse = on;
}

bool Order::mouseStoreKnown()
{
    return g_ready && g_mouseStore != 0;
}

bool Order::taken(uint32_t& ref, int& kind, uint8_t flags[4])
{
    std::scoped_lock lock(g_takenMutex);
    if (!g_taken.fresh)
    {
        return false;
    }
    g_taken.fresh = false;
    ref = g_taken.ref;
    kind = g_taken.kind;
    std::memcpy(flags, g_taken.flags, 4);
    return true;
}

void Order::traceFor(unsigned ms)
{
    if (Config::settings.logLevel >= 2)
    {
        g_traceUntil = GetTickCount64() + ms;
    }
}
