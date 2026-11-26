#include "weapons.h"
#include "combatarts.h"
#include "hud.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "mouse.h"
#include "rml.h"
#include "speech.h"
#include "tooltip.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <format>
#include <string>

namespace
{
    int g_active = -1;          // the weapon slot in use (0-4), -1 unknown
    int g_saying = -1;          // the slot whose name is awaited
    Tooltip::Watch g_watch;
    POINT g_pointer{};          // where the pointer was before
    bool g_movedPointer = false;

    // The weapon bar: the hud_taskBarActionSlots whose slots are not combat arts.
    Rml::ElementDocument* weaponBar()
    {
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_taskBarActionSlots"))
        {
            Rml::Element* b = d->GetElementById("slot-0");
            if (b && !b->IsClassSet("hudSlotCA"))
            {
                return d;
            }
        }
        return nullptr;
    }

    int activeSlot(Rml::ElementDocument* d)
    {
        for (int k = 0; k < 5; ++k)
        {
            Rml::Element* b = d->GetElementById(std::format("slot-{}", k).c_str());
            if (b && b->IsClassSet("active-weapon-slot"))
            {
                return k;
            }
        }
        return -1;
    }

    // The combat arts bar (the second hud_taskBarActionSlots): the slot chosen with 1-5 has the class
    // active-spell-slot (checked in the game: 2 moves it to slot-1 without using the art).
    int g_activeArt = -1;

    void watchCombatArt()
    {
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_taskBarActionSlots"))
        {
            Rml::Element* first = d->GetElementById("slot-0");
            if (!first || !first->IsClassSet("hudSlotCA"))
            {
                continue;
            }
            int now = -1;
            Rml::Element* slot = nullptr;
            for (int k = 0; k < 5 && now < 0; ++k)
            {
                Rml::Element* b = d->GetElementById(std::format("slot-{}", k).c_str());
                if (b && b->IsClassSet("active-spell-slot"))
                {
                    now = k;
                    slot = b;
                }
            }
            if (now < 0 || now == g_activeArt)
            {
                return;
            }
            const bool initial = g_activeArt < 0;
            g_activeArt = now;
            if (initial || Menu::active() || Hud::quiet())
            {
                return;
            }
            std::string name;
            for (int i = 0; i < slot->GetNumChildren(false); ++i)
            {
                Rml::Element* c = slot->GetChild(i);
                if (c && !Rmlx::isTextNode(c) && c->IsClassSet("icon-combatart"))
                {
                    name = CombatArts::nameOfSprite(Rmlx::attr(c, "sprite"));
                }
            }
            LOG("Weapons: combat art slot {} '{}'", now + 1, name);
            Speech::say(std::format("{} {}: {}", Lang::tr("Kampfkunst", "Combat art"), now + 1,
                name.empty() ? std::string(Lang::tr("leer", "empty")) : name), true, "combatart");
            return;
        }
    }

    void putPointerBack()
    {
        if (g_movedPointer)
        {
            SetCursorPos(g_pointer.x, g_pointer.y);
            g_movedPointer = false;
        }
    }
}

void Weapons::frame()
{
    if (!World::hero())
    {
        g_active = -1;
        g_activeArt = -1;
        return;
    }
    watchCombatArt();
    std::string tip;
    if (g_saying >= 0 && g_watch.frame(tip))
    {
        const std::vector<std::string>& lines = g_watch.lastLines();
        const std::string name = lines.empty() ? std::string() : lines.front();
        LOG("Weapons: slot {} '{}'", g_saying + 1, name);
        Speech::say(name.empty() ? std::format("{} {}", Lang::tr("Waffe", "Weapon"), g_saying + 1)
                                 : std::format("{} {}: {}", Lang::tr("Waffe", "Weapon"), g_saying + 1, name),
            true, "weapon");
        g_saying = -1;
        putPointerBack();
    }
    Rml::ElementDocument* bar = weaponBar();
    if (!bar)
    {
        return;
    }
    const int now = activeSlot(bar);
    if (now < 0 || now == g_active)
    {
        return;
    }
    const bool first = g_active < 0;
    g_active = now;
    // Not on entering the world, not in a window (the inventory says it there), not in a cut scene.
    if (first || Menu::active() || Hud::quiet())
    {
        return;
    }
    Rml::Element* slot = bar->GetElementById(std::format("slot-{}", now).c_str());
    if (!slot)
    {
        return;
    }
    if (!g_movedPointer)
    {
        GetCursorPos(&g_pointer);
    }
    g_movedPointer = Mouse::moveToElement(slot);
    g_saying = now;
    g_watch.start({"items_Tooltip"});
}
