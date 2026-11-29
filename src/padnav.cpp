#include "padnav.h"
#include "config.h"
#include "gamecode.h"
#include "inventory.h"
#include "log.h"
#include "rml.h"
#include "world.h"

#include <windows.h>
#include <detours/detours.h>

#include <cstring>
#include <vector>

// Found on 29.11.2026 (CL22247): the string "forced-nav-up" is read by one function (the forced neighbour of an
// element); its only caller is the step function:
//   bool step(Selection* self, std::vector<Rml::Element*>* candidates, int direction, int mode, bool, bool)
// It finds the selected element by asking self for each candidate (virtual function 2: bool isSelected(Element*)),
// looks for the forced neighbour, else for the nearest element in the direction, and ends with virtual function 3:
// setSelected(old, false); setSelected(new, true). Directions: 1 up, 2 down, 3 left, 4 right.
namespace
{
    struct ElementVector
    {
        Rml::Element** first;
        Rml::Element** last;
        Rml::Element** end;
    };

    using StepFn = bool(__fastcall*)(void* self, ElementVector* candidates, int direction, int mode, bool a5, bool a6);
    using IsSelectedFn = bool(__fastcall*)(void* self, Rml::Element* e);
    using SetSelectedFn = void(__fastcall*)(void* self, Rml::Element* e, bool on);

    StepFn g_step = nullptr;
    bool g_ready = false;
    // The last step in the inventory: from which element, to which, in which direction (pointers are compared with
    // the game's candidates only, never used otherwise).
    Rml::Element* g_lastFrom = nullptr;
    Rml::Element* g_lastTo = nullptr;
    int g_lastDirection = 0;

    bool __fastcall stepHook(void* self, ElementVector* candidates, int direction, int mode, bool a5, bool a6)
    {
        if (World::inputDevice() != 1 || !self || !candidates || direction < 1 || direction > 4 ||
            !candidates->first || candidates->last <= candidates->first || !Inventory::active())
        {
            return g_step(self, candidates, direction, mode, a5, a6);
        }
        const auto* vtable = *reinterpret_cast<const uintptr_t* const*>(self);
        const auto isSelected = reinterpret_cast<IsSelectedFn>(vtable[2]);
        const auto setSelected = reinterpret_cast<SetSelectedFn>(vtable[3]);
        const auto selected = [&]() -> Rml::Element* {
            for (Rml::Element** p = candidates->first; p != candidates->last; ++p)
            {
                if (*p && isSelected(self, *p))
                {
                    return *p;
                }
            }
            return nullptr;
        };
        const auto offered = [&](Rml::Element* e) {
            for (Rml::Element** p = candidates->first; e && p != candidates->last; ++p)
            {
                if (*p == e)
                {
                    return true;
                }
            }
            return false;
        };
        Rml::Element* current = selected();
        const auto remember = [&](Rml::Element* to) {
            g_lastFrom = current;
            g_lastTo = to;
            g_lastDirection = direction;
        };
        const auto select = [&](Rml::Element* to, const char* why) {
            if (Config::settings.logLevel >= 2)
            {
                LOG("PadNav: direction {}: {} -> {} ({})", direction, Rmlx::describeNode(current), Rmlx::describeNode(to), why);
            }
            setSelected(self, current, false);
            setSelected(self, to, true);
            remember(to);
            return true;
        };
        // The game's own step, remembered for the way back.
        const auto gameStep = [&](ElementVector* from) {
            const bool moved = g_step(self, from, direction, mode, a5, a6);
            Rml::Element* now = moved ? selected() : nullptr;
            if (now && now != current)
            {
                remember(now);
            }
            return moved;
        };
        if (!current)
        {
            return g_step(self, candidates, direction, mode, a5, a6);
        }
        // Straight back: the opposite direction right after a step leads to where that step began. The game's own
        // steps do not (measured among the equipment, weapon and potion slots as well). Between two items of a grid
        // Inventory::padStep does the same with its cursor cell.
        const int opposite = direction == 1 ? 2 : direction == 2 ? 1 : direction == 3 ? 4 : 3;
        const bool grid = Inventory::padGridItem(current);
        if (current == g_lastTo && g_lastDirection == opposite && g_lastFrom != current && offered(g_lastFrom) &&
            !(grid && Inventory::padGridItem(g_lastFrom)))
        {
            return select(g_lastFrom, "straight back");
        }
        if (!grid)
        {
            return gameStep(candidates);
        }
        const int dx = direction == 3 ? -1 : direction == 4 ? 1 : 0;
        const int dy = direction == 1 ? -1 : direction == 2 ? 1 : 0;
        Rml::Element* target = Inventory::padStep(current, dx, dy);
        if (target && offered(target))
        {
            return select(target, "in the grid");
        }
        if (target)
        {
            LOG("PadNav: the item chosen is not among the game's {} elements; the game steps", candidates->last - candidates->first);
            return gameStep(candidates);
        }
        // No item further that way: the game chooses among the other elements (it would take an item of another row).
        std::vector<Rml::Element*> others;
        for (Rml::Element** p = candidates->first; p != candidates->last; ++p)
        {
            if (*p == current || !Inventory::padGridItem(*p))
            {
                others.push_back(*p);
            }
        }
        ElementVector v{others.data(), others.data() + others.size(), others.data() + others.size()};
        const bool moved = gameStep(&v);
        if (Config::settings.logLevel >= 2)
        {
            LOG("PadNav: direction {}: no item further from {}; the game {} among {} other elements", direction,
                Rmlx::describeNode(current), moved ? "stepped" : "found nothing", others.size() - 1);
        }
        return moved;
    }

    uintptr_t functionStart(uintptr_t inside)
    {
        DWORD64 imageBase = 0;
        const RUNTIME_FUNCTION* f = RtlLookupFunctionEntry(inside, &imageBase, nullptr);
        return f ? imageBase + f->BeginAddress : 0;
    }

    // The functions that hold a `call rel32` or `jmp rel32` to `target` (thunks give themselves).
    std::vector<uintptr_t> callers(uintptr_t target, uint8_t opcode)
    {
        std::vector<uintptr_t> out;
        const GameCode::Section text = GameCode::section(".text");
        const auto* p = reinterpret_cast<const uint8_t*>(text.start);
        for (size_t i = 0; i + 5 <= text.size; ++i)
        {
            if (p[i] != opcode)
            {
                continue;
            }
            int32_t rel;
            std::memcpy(&rel, p + i + 1, 4);
            if (text.start + i + 5 + static_cast<intptr_t>(rel) == target)
            {
                out.push_back(text.start + i);
            }
        }
        return out;
    }

    uintptr_t findStep()
    {
        const uintptr_t str = GameCode::findString("forced-nav-up");
        const GameCode::Section text = GameCode::section(".text");
        if (!str || !text.start)
        {
            return 0;
        }
        // An instruction that ends with [rip + rel32] -> the string (the game copies it with movsd, not by a lea).
        uintptr_t reader = 0;
        const auto* p = reinterpret_cast<const uint8_t*>(text.start);
        for (size_t i = 0; i + 4 <= text.size && !reader; ++i)
        {
            int32_t rel;
            std::memcpy(&rel, p + i, 4);
            if (text.start + i + 4 + static_cast<intptr_t>(rel) == str)
            {
                reader = functionStart(text.start + i);
            }
        }
        if (!reader)
        {
            LOG("PadNav: no code reads \"forced-nav-up\"");
            return 0;
        }
        // Its callers, directly or through a jump thunk (the exe is linked incrementally).
        std::vector<uintptr_t> sites = callers(reader, 0xE8);
        for (uintptr_t thunk : callers(reader, 0xE9))
        {
            for (uintptr_t s : callers(thunk, 0xE8))
            {
                sites.push_back(s);
            }
        }
        uintptr_t step = 0;
        for (uintptr_t s : sites)
        {
            const uintptr_t f = functionStart(s);
            if (!f || (step && f != step))
            {
                LOG("PadNav: the reader of \"forced-nav-up\" has {} callers", sites.size());
                return 0;   // more than one caller: not the code this was written for
            }
            step = f;
        }
        return step;
    }
}

bool PadNav::install()
{
    if (g_ready)
    {
        return true;
    }
    const uintptr_t at = findStep();
    if (!at || !GameCode::readable(reinterpret_cast<const void*>(at), 16))
    {
        LOG("PadNav: the game's step function was not found; its own steps stay");
        return false;
    }
    g_step = reinterpret_cast<StepFn>(at);
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(reinterpret_cast<void**>(&g_step), reinterpret_cast<void*>(&stepHook));
    g_ready = DetourTransactionCommit() == NO_ERROR;
    LOG("PadNav: the game's step function +{:x}: {}", at - GameCode::base(), g_ready ? "hooked" : "FAILED");
    return g_ready;
}
