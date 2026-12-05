#include "weapons.h"
#include "combatarts.h"
#include "gamedata.h"
#include "hud.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "mouse.h"
#include "rml.h"
#include "speech.h"
#include "tooltip.h"
#include "util.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <algorithm>
#include <cstdio>
#include <format>
#include <string>
#include <vector>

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
            Speech::say(Lang::format(Lang::tr("Kampfkunst {}: {}", "Combat art {}: {}"), now + 1,
                name.empty() ? std::string(Lang::tr("leer", "empty")) : name), true, "combatart");
            return;
        }
    }

    // ---- The names of the weapons, kept -------------------------------------------------------------------
    //
    // With the gamepad the game shows a tooltip only for what its selection is on in a window; in the world there
    // is none for the weapon bar (a pointer of the UI or its events get none either: tried on 29.11.2026). The
    // names the game makes up ("Erleuchtender Zerstampfer") are in no table. So the mod keeps every name it sees:
    // from the tooltip of a weapon slot in the inventory (keyboard and gamepad), from the item put into a slot, and
    // from the tooltip of a switch with the keyboard. They are kept per hero class, slot and picture in
    // Sacred2A11y-weapons.txt in the game's folder, so they are there after a new start as well.
    struct Name
    {
        std::string hero;      // language and the hero's class picture ("de|ShadowWariorIcon")
        int slot = 0;
        std::string picture;   // "Textures/data/icons/items/002521a.dds"
        std::string name;
    };
    std::vector<Name> g_names;
    bool g_namesLoaded = false;

    std::wstring namesPath() { return Util::gameDir() + L"\\Sacred2A11y-weapons.txt"; }

    void loadNames()
    {
        if (g_namesLoaded)
        {
            return;
        }
        std::string text;
        const Util::Read r = Util::readFile(namesPath(), text);
        if (r == Util::Read::Failed)
        {
            // There but not readable just now: try again next time, and write nothing over it meanwhile.
            LOG("Weapons: Sacred2A11y-weapons.txt not readable now");
            return;
        }
        g_namesLoaded = true;
        for (const std::string& l : Util::lines(text))
        {
            const size_t a = l.find('\t');
            const size_t b = a == std::string::npos ? a : l.find('\t', a + 1);
            const size_t c = b == std::string::npos ? b : l.find('\t', b + 1);
            if (c == std::string::npos)
            {
                continue;
            }
            // The slot is one digit 0-4; anything else is a broken line.
            if (b != a + 2 || l[a + 1] < '0' || l[a + 1] > '4')
            {
                continue;
            }
            Name n{l.substr(0, a), l[a + 1] - '0', l.substr(b + 1, c - b - 1), l.substr(c + 1)};
            if (n.hero.find('|') == std::string::npos)
            {
                n.hero = std::string(Lang::code()) + "|" + n.hero;   // from before the languages: the one spoken now
            }
            if (!n.picture.empty() && !n.name.empty())
            {
                g_names.push_back(std::move(n));
            }
        }
        LOG("Weapons: {} names of weapons read from Sacred2A11y-weapons.txt", g_names.size());
    }

    void saveNames()
    {
        if (!g_namesLoaded)
        {
            return;   // the file could not be read: writing now would lose the names in it
        }
        std::string out;
        for (const Name& n : g_names)
        {
            out += std::format("{}\t{}\t{}\t{}\n", n.hero, n.slot, n.picture, n.name);
        }
        if (!Util::writeFileSafely(namesPath(), out))
        {
            LOG("Weapons: Sacred2A11y-weapons.txt could not be written");
        }
    }

    // The hero as far as the HUD tells: his class picture.
    // The portrait is hidden while a window is open: the class last seen counts until the hero is gone.
    std::string g_hero;

    std::string heroKey()
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("hud_characterDetails");
        Rml::Element* e = d ? d->GetElementById("character-icon") : nullptr;
        const std::string now = e ? Rmlx::attr(e, "sprite") : std::string();
        if (!now.empty())
        {
            g_hero = now;
        }
        // The names are the game's, in its language: kept per language ("fr|ShadowWariorIcon").
        return g_hero.empty() ? std::string() : std::string(Lang::code()) + "|" + g_hero;
    }

    // The pictures in a slot (the "src" of its children), one per item.
    std::vector<std::string> picturesOf(Rml::Element* slot)
    {
        std::vector<std::string> out;
        for (int i = 0; i < slot->GetNumChildren(false); ++i)
        {
            Rml::Element* c = slot->GetChild(i);
            const std::string src = c && !Rmlx::isTextNode(c) ? Rmlx::attr(c, "src") : std::string();
            if (!src.empty())
            {
                out.push_back(src);
            }
        }
        return out;
    }

    const std::string* knownName(const std::string& hero, int slot, const std::string& picture)
    {
        for (const Name& n : g_names)
        {
            if (n.slot == slot && n.picture == picture && n.hero == hero)
            {
                return &n.name;
            }
        }
        return nullptr;
    }

    // A general word for an item from its picture ("Textures/data/icons/items/007474a.dds": the item type) and the
    // type's class.
    std::string generalName(const std::string& src)
    {
        const size_t slash = src.find_last_of('/');
        const uint32_t type = static_cast<uint32_t>(std::strtoul(src.c_str() + (slash == std::string::npos ? 0 : slash + 1), nullptr, 10));
        const GameData::Type* t = type ? GameData::type(type) : nullptr;
        return t ? GameData::genericName(t->classification) : std::string();
    }

    // The picture a tooltip shows of its item.
    std::string tooltipPicture(Rml::ElementDocument* d)
    {
        Rml::Element* e = d ? d->GetElementById("tooltip-item-icon") : nullptr;
        return e ? Rmlx::attr(e, "src") : std::string();
    }

    // What the pictures of the slots were a frame ago: an item that left a slot takes its name with it.
    std::vector<std::string> g_seen[5];
    bool g_seenKnown = false;
    std::string g_seenHero;

    void watchSlots(Rml::ElementDocument* bar)
    {
        const std::string hero = heroKey();
        if (hero.empty() || Hud::quiet())
        {
            g_seenKnown = false;   // loading, a cut scene: the bar may be empty for a while
            return;
        }
        bool changed = false;
        for (int k = 0; k < 5; ++k)
        {
            Rml::Element* slot = bar->GetElementById(std::format("slot-{}", k).c_str());
            if (!slot)
            {
                continue;
            }
            std::vector<std::string> now = picturesOf(slot);
            if (g_seenKnown && hero == g_seenHero && now != g_seen[k])
            {
                const size_t before = g_names.size();
                std::erase_if(g_names, [&](const Name& n) {
                    return n.hero == hero && n.slot == k && std::find(now.begin(), now.end(), n.picture) == now.end();
                });
                changed |= g_names.size() != before;
            }
            g_seen[k] = std::move(now);
        }
        g_seenKnown = true;
        g_seenHero = hero;
        if (changed)
        {
            saveNames();
        }
    }

    // The names of the items in a slot, joined with "und"; "leer" when it is empty.
    std::string namesIn(Rml::Element* slot, int k, int* known = nullptr)
    {
        const std::string hero = heroKey();
        const std::vector<std::string> pictures = picturesOf(slot);
        std::string names;
        for (const std::string& p : pictures)
        {
            const std::string* n = knownName(hero, k, p);
            const std::string word = n ? *n : generalName(p);
            if (known && n)
            {
                ++*known;
            }
            if (!word.empty())
            {
                names = names.empty() ? word : Lang::format(Lang::tr("{} und {}", "{} and {}"), names, word);
            }
        }
        if (pictures.empty())
        {
            names = Lang::tr("leer", "empty");
        }
        return names;
    }

    void sayWithoutTooltip(Rml::Element* slot, int k)
    {
        int known = 0;
        const std::string names = namesIn(slot, k, &known);
        LOG("Weapons: slot {} '{}' (gamepad, {} of {} names known)", k + 1, names, known, picturesOf(slot).size());
        Speech::say(names.empty() ? Lang::format(Lang::tr("Waffe {}", "Weapon {}"), k + 1)
                                  : Lang::format(Lang::tr("Waffe {}: {}", "Weapon {}: {}"), k + 1, names),
            true, "weapon");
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

void Weapons::learn(int slot, const std::string& picture, const std::string& name)
{
    if (slot < 0 || slot >= 5 || picture.empty() || name.empty())
    {
        return;
    }
    loadNames();
    const std::string hero = heroKey();
    Rml::ElementDocument* bar = weaponBar();
    Rml::Element* el = bar ? bar->GetElementById(std::format("slot-{}", slot).c_str()) : nullptr;
    if (hero.empty() || !el)
    {
        return;
    }
    // Only what the slot holds.
    const std::vector<std::string> pictures = picturesOf(el);
    if (std::find(pictures.begin(), pictures.end(), picture) == pictures.end())
    {
        return;
    }
    for (Name& n : g_names)
    {
        if (n.slot == slot && n.picture == picture && n.hero == hero)
        {
            if (n.name != name)
            {
                LOG("Weapons: slot {} now holds '{}' (was '{}')", slot + 1, name, n.name);
                n.name = name;
                saveNames();
            }
            return;
        }
    }
    LOG("Weapons: slot {} holds '{}'", slot + 1, name);
    g_names.push_back({hero, slot, picture, name});
    saveNames();
}

void Weapons::learnFromTooltips(int slot)
{
    for (Rml::ElementDocument* d : Rmlx::visibleDocuments("items_Tooltip"))
    {
        const std::string picture = tooltipPicture(d);
        const std::vector<std::string> lines = picture.empty() ? std::vector<std::string>() : Tooltip::lines(d, false);
        if (!lines.empty())
        {
            learn(slot, picture, lines.front());
        }
    }
}

std::vector<std::string> Weapons::pictures(int slot)
{
    Rml::ElementDocument* bar = weaponBar();
    Rml::Element* el = bar ? bar->GetElementById(std::format("slot-{}", slot).c_str()) : nullptr;
    return el ? picturesOf(el) : std::vector<std::string>();
}

std::string Weapons::contents(int slot)
{
    loadNames();
    Rml::ElementDocument* bar = weaponBar();
    Rml::Element* el = bar ? bar->GetElementById(std::format("slot-{}", slot).c_str()) : nullptr;
    return el ? namesIn(el, slot) : std::string();
}

std::string Weapons::nameOf(const std::string& picture)
{
    loadNames();
    const std::string hero = heroKey();
    for (int k = 0; k < 5; ++k)
    {
        if (const std::string* n = knownName(hero, k, picture))
        {
            return *n;
        }
    }
    return generalName(picture);
}

void Weapons::frame()
{
    if (!World::hero())
    {
        g_active = -1;
        g_activeArt = -1;
        g_seenKnown = false;
        g_hero.clear();
        return;
    }
    loadNames();
    watchCombatArt();
    std::string tip;
    if (g_saying >= 0 && g_watch.frame(tip))
    {
        // A slot with a weapon and a shield shows two tooltips.
        std::string names;
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("items_Tooltip"))
        {
            const std::vector<std::string> lines = Tooltip::lines(d, false);
            if (!lines.empty() && !lines.front().empty())
            {
                names = names.empty() ? lines.front() : Lang::format(Lang::tr("{} und {}", "{} and {}"), names, lines.front());
            }
        }
        learnFromTooltips(g_saying);
        LOG("Weapons: slot {} '{}'", g_saying + 1, names);
        Speech::say(names.empty() ? Lang::format(Lang::tr("Waffe {}", "Weapon {}"), g_saying + 1)
                                  : Lang::format(Lang::tr("Waffe {}: {}", "Weapon {}: {}"), g_saying + 1, names),
            true, "weapon");
        g_saying = -1;
        putPointerBack();
    }
    Rml::ElementDocument* bar = weaponBar();
    if (!bar)
    {
        return;
    }
    watchSlots(bar);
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
    if (World::inputDevice() == 1)
    {
        sayWithoutTooltip(slot, now);   // no mouse events with the gamepad, so no tooltip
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
