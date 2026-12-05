#include "combomaster.h"
#include "inventory.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "speech.h"
#include "util.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

namespace
{
    enum Kind { Slot, Hero, Aspect, Art, Buy, Close };

    struct Row
    {
        Kind kind = Close;
        Rml::Element* el = nullptr;     // the row's element (with the gamepad the game's selection lies in it)
        Rml::Element* prev = nullptr;   // class, aspect, combat art: the arrow buttons
        Rml::Element* next = nullptr;
        std::string text;
        bool filled = false;            // a slot with a rune in it
        bool usable = true;             // the buy button: shown and not too expensive
    };

    constexpr int kSlots = 4;

    bool g_open = false;
    int g_row = 0;
    std::string g_names[kSlots];          // the runes in the slots, by the names they had at the pointer
    std::string g_pictures[kSlots];
    std::vector<std::string> g_seen;      // the lines as last said
    std::vector<std::string> g_pending;
    int g_seenStable = 0;
    // With the gamepad: what the game's selection was last said for.
    std::string g_padKey;
    std::string g_padSaid;
    int g_padStable = 0;

    Rml::ElementDocument* doc() { return Rmlx::visibleDocument("trader_combomaster"); }

    template <class F>
    void walk(Rml::Element* e, F&& f)
    {
        if (!e || Rmlx::isTextNode(e))
        {
            return;
        }
        f(e);
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            walk(e->GetChild(i), f);
        }
    }

    bool within(Rml::Element* e, Rml::Element* box)
    {
        for (; e; e = e->GetParentNode())
        {
            if (e == box)
            {
                return true;
            }
        }
        return false;
    }

    std::string textOf(Rml::Element* e)
    {
        return e ? Util::squeeze(Rmlx::text(e)) : std::string();
    }

    bool carrying()
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("mouse_Inventory");
        Rml::Element* item = d ? d->GetElementById("mouse-item") : nullptr;
        return item && item->IsVisible(true) && item->GetNumChildren(false) > 0;
    }

    // The picture of the rune in a slot ("" for an empty one).
    std::string pictureOf(Rml::Element* slot)
    {
        for (int i = 0; i < slot->GetNumChildren(false); ++i)
        {
            Rml::Element* c = slot->GetChild(i);
            if (c && !Rmlx::isTextNode(c) && c->IsClassSet("selected-rune-icon"))
            {
                return Rmlx::attr(c, "src");
            }
        }
        return {};
    }

    // The button with this handler ("CombomasterOnHeroPrev").
    Rml::Element* buttonFor(Rml::ElementDocument* d, const char* handler)
    {
        Rml::Element* found = nullptr;
        walk(d, [&](Rml::Element* e) {
            if (!found && Rmlx::attr(e, "onclick") == handler)
            {
                found = e;
            }
        });
        return found;
    }

    std::vector<Row> rows()
    {
        std::vector<Row> out;
        Rml::ElementDocument* d = doc();
        if (!d)
        {
            return out;
        }
        const bool carried = carrying();
        // The rune slots: div.rune-slot with the ids 0-3; a rune in one is an img.selected-rune-icon.
        std::vector<Rml::Element*> slots;
        walk(d, [&](Rml::Element* e) {
            if (e->IsClassSet("rune-slot"))
            {
                slots.push_back(e);
            }
        });
        int given = 0;
        for (size_t i = 0; i < slots.size(); ++i)
        {
            Row r{Slot, slots[i]};
            r.filled = !pictureOf(slots[i]).empty();
            given += r.filled;
            r.text = Lang::format(Lang::tr("Runenplatz {} von {}", "Rune slot {} of {}"), i + 1, slots.size()) + ", ";
            if (r.filled)
            {
                const std::string& name = i < kSlots ? g_names[i] : std::string();
                r.text += name.empty() ? std::string(Lang::tr("Rune", "rune")) : name;
            }
            else
            {
                r.text += Lang::tr("leer", "empty");
            }
            out.push_back(std::move(r));
        }
        // The rune wanted: class, aspect, combat art, each with a button back and one on.
        struct Choice { Kind kind; const char* text; const char* prev; const char* next; const char* de; const char* en; };
        static const Choice choices[] = {
            {Hero, "hero-text", "CombomasterOnHeroPrev", "CombomasterOnHeroNext", L10N("Klasse", "Class")},
            {Aspect, "aspect-text", "CombomasterOnAspectPrev", "CombomasterOnAspectNext", L10N("Aspekt", "Aspect")},
            {Art, "rune-text", "CombomasterOnCombatArtPrev", "CombomasterOnCombatArtNext", L10N("Kampfkunst", "Combat art")},
        };
        for (const Choice& c : choices)
        {
            Rml::Element* text = d->GetElementById(c.text);
            if (!text)
            {
                continue;
            }
            Row r{c.kind, text->GetParentNode()};   // the section holds the text and the buttons
            r.prev = buttonFor(d, c.prev);
            r.next = buttonFor(d, c.next);
            r.text = std::format("{}: {}", Lang::tr(c.de, c.en), textOf(text));
            out.push_back(std::move(r));
        }
        // The buy button: hidden until a rune lies in a slot.
        if (Rml::Element* buy = d->GetElementById("buy-rune-button"))
        {
            Row r{Buy, buy};
            Rml::Element* price = d->GetElementById("rune-price");
            const std::string p = textOf(price);
            if (!buy->IsVisible(true))
            {
                r.usable = false;
                r.text = Lang::tr("Kaufen: erst eine Rune in einen Runenplatz legen", "Buy: first put a rune into a rune slot");
            }
            else
            {
                r.text = Lang::format(Lang::tr("Kaufen: {} für {} Gold", "Buy: {} for {} Gold"), textOf(d->GetElementById("rune-text")), p) + ", "
                    + Lang::format(Lang::plural(given, "{} Rune gegeben", "{} rune given", "{} Runen gegeben", "{} runes given"), given);
                if (price && price->IsClassSet("too-expensive"))
                {
                    r.usable = false;
                    r.text += Lang::tr(", zu teuer", ", too expensive");
                }
            }
            out.push_back(std::move(r));
        }
        if (Rml::Element* text = d->GetElementById("close-button-text"))
        {
            Rml::Element* button = text->GetParentNode();
            out.push_back({Close, button ? button : text, nullptr, nullptr,
                std::format("{}, {}", textOf(text), Lang::tr("Runentausch verlassen", "leave the rune exchange"))});
        }
        (void)carried;
        return out;
    }

    // What Enter does on the line, said after it.
    std::string hint(const Row& r)
    {
        const bool pad = World::inputDevice() == 1;
        const bool carried = carrying();
        switch (r.kind)
        {
        case Slot:
            if (r.filled)
            {
                return carried ? "" : pad ? Lang::tr("Kreuz nimmt sie zurück", "Cross takes it back") : Lang::tr("Enter nimmt sie zurück", "Enter takes it back");
            }
            if (carried)
            {
                return pad ? Lang::tr("Kreuz legt die getragene Rune hinein", "Cross puts the carried rune in")
                           : Lang::tr("Enter legt die getragene Rune hinein", "Enter puts the carried rune in");
            }
            return pad ? Lang::tr("Kreuz wechselt in den Rucksack, dort Kreuz auf einer Rune", "Cross goes to the backpack, Cross on a rune there")
                       : Lang::tr("erst im Rucksack eine Rune mit Enter aufnehmen, Tab wechselt dorthin",
                             "first take a rune in the backpack with Enter, Tab goes there");
        case Hero:
        case Aspect:
        case Art:
            return pad ? "" : Lang::tr("Pfeil links und rechts wählen", "Left and Right choose");
        default:
            return {};
        }
    }

    void sayRow(bool interrupt = true, const std::string& suffix = {})
    {
        const std::vector<Row> list = rows();
        if (list.empty())
        {
            return;
        }
        const int n = static_cast<int>(list.size());
        g_row = (g_row % n + n) % n;
        const Row& r = list[static_cast<size_t>(g_row)];
        std::string text = r.text;
        if (!suffix.empty())
        {
            text += ", " + suffix;
        }
        if (const std::string h = hint(r); !h.empty())
        {
            text += ", " + h;
        }
        Speech::say(std::format("{}, {}", text, Lang::format(Lang::tr("{} von {}", "{} of {}"), g_row + 1, n)), interrupt, "combomaster");
    }

    void activate()
    {
        const std::vector<Row> list = rows();
        if (g_row < 0 || g_row >= static_cast<int>(list.size()))
        {
            return;
        }
        const Row& r = list[static_cast<size_t>(g_row)];
        if (!r.el)
        {
            return;
        }
        if (r.kind == Hero || r.kind == Aspect || r.kind == Art)
        {
            sayRow();
            return;
        }
        if (r.kind == Slot && !r.filled && !carrying())
        {
            Speech::say(Lang::tr("Keine Rune aufgenommen. Mit Tab in den Rucksack, dort Enter auf einer Rune, dann mit Tab zurück und Enter auf dem Runenplatz",
                "No rune taken up. Tab to the backpack, Enter on a rune there, then Tab back and Enter on the rune slot"), true, "combomaster");
            return;
        }
        if (r.kind == Buy && !r.usable)
        {
            sayRow();
            return;
        }
        LOG("Combomaster: click on row {} ('{}')", g_row, r.text);
        r.el->Click();
    }

    // Left / Right on class, aspect and combat art: the arrow buttons.
    void choose(int delta)
    {
        const std::vector<Row> list = rows();
        if (g_row < 0 || g_row >= static_cast<int>(list.size()))
        {
            return;
        }
        const Row& r = list[static_cast<size_t>(g_row)];
        Rml::Element* b = delta < 0 ? r.prev : r.next;
        if (!b)
        {
            return;
        }
        LOG("Combomaster: {} on '{}'", delta < 0 ? "back" : "on", r.text);
        b->Click();   // what changed is said by watchChanges
    }

    // What the game did (after a click, its own or the mod's): every line that changed, once it has stood a moment.
    void watchChanges()
    {
        std::vector<std::string> now;
        for (const Row& r : rows())
        {
            if (r.kind != Close)
            {
                now.push_back(r.text);
            }
        }
        if (now != g_pending)
        {
            g_pending = now;
            g_seenStable = 0;
            return;
        }
        if (++g_seenStable != 5 || now == g_seen)
        {
            return;
        }
        std::string said;
        for (const std::string& l : now)
        {
            if (std::find(g_seen.begin(), g_seen.end(), l) == g_seen.end())
            {
                said += (said.empty() ? "" : ". ") + l;
            }
        }
        const bool first = g_seen.empty();
        g_seen = now;
        if (!first && !said.empty())
        {
            LOG("Combomaster: changed: {}", said);
            Speech::say(said, true, "combomaster");
            g_padSaid = g_padKey;   // the selection's line reads differently now, but it was just said
        }
    }

    // The hero's gold as the backpack beside the exchange shows it, -1 when not shown.
    long long gold()
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("ingame_Inventory");
        Rml::Element* e = d ? d->GetElementById("gold-amount-text") : nullptr;
        if (!e)
        {
            return -1;
        }
        long long n = 0;
        bool any = false;
        for (char c : Rmlx::text(e, false))
        {
            if (c >= '0' && c <= '9')
            {
                n = n * 10 + (c - '0');
                any = true;
            }
        }
        return any ? n : -1;
    }

    // A purchase shows in the gold: said with the rune that was chosen.
    long long g_gold = -1;
    std::string g_wanted;

    void watchPurchase()
    {
        const long long now = gold();
        if (g_gold >= 0 && now >= 0 && now < g_gold)
        {
            LOG("Combomaster: gold {} -> {} ('{}')", g_gold, now, g_wanted);
            Speech::say(Lang::format(Lang::tr("Gekauft: Rune {}, {} Gold, jetzt {} Gold", "Bought: rune {}, {} Gold, now {} Gold"), g_wanted,
                g_gold - now, now), false, "combomaster");
        }
        if (now >= 0)
        {
            g_gold = now;
        }
        if (Rml::ElementDocument* d = doc())
        {
            if (const std::string t = textOf(d->GetElementById("rune-text")); !t.empty())
            {
                g_wanted = t;
            }
        }
    }

    // The element the game's gamepad selection is on, inside the rune exchange (null: elsewhere).
    Rml::Element* padElement()
    {
        Rml::Element* el = nullptr;
        if (Rml::ElementDocument* d = doc())
        {
            for (int i = 0; i < d->GetNumChildren(false); ++i)
            {
                walk(d->GetChild(i), [&](Rml::Element* e) {
                    if (e->IsPseudoClassSet("hover") && e->IsVisible(true) && (e->IsClassSet("rune-slot") || e->GetTagName() == "button"))
                    {
                        el = e;
                    }
                });
            }
        }
        return el;
    }

    // With the gamepad the game moves a selection of its own (D-pad) over the slots, the arrow buttons and the
    // buttons below, and marks the chosen element with :hover.
    void padFollow()
    {
        Rml::Element* el = padElement();
        const std::vector<Row> list = rows();
        int at = -1;
        for (size_t i = 0; el && i < list.size() && at < 0; ++i)
        {
            if (list[i].el && within(el, list[i].el))
            {
                at = static_cast<int>(i);
            }
        }
        if (at < 0)
        {
            g_padStable = 0;
            g_padKey.clear();
            return;
        }
        const Row& r = list[static_cast<size_t>(at)];
        const std::string key = std::format("{} {} {}", static_cast<const void*>(el), at, carrying());
        g_padStable = key == g_padKey ? g_padStable + 1 : 0;
        g_padKey = key;
        if (g_padStable != 2 || key == g_padSaid)
        {
            return;
        }
        g_padSaid = key;
        g_row = at;
        std::string suffix;
        if (r.prev && r.next)
        {
            suffix = el == r.prev ? Lang::tr("Pfeil zurück, Kreuz wählt die vorige", "arrow back, Cross chooses the previous one")
                                  : Lang::tr("Pfeil weiter, Kreuz wählt die nächste", "arrow on, Cross chooses the next one");
        }
        sayRow(true, suffix);
    }
}

bool Combomaster::active()
{
    return g_open;
}

bool Combomaster::padSelected()
{
    return g_open && World::inputDevice() == 1 && padElement() != nullptr;
}

void Combomaster::enter()
{
    Speech::say(Lang::tr("Runentausch", "Rune exchange"), true, "area");
    sayRow(false);
}

void Combomaster::step(int delta)
{
    g_row += delta;
    sayRow();
}

bool Combomaster::sayCurrent()
{
    if (!g_open || (World::inputDevice() != 1 && !Inventory::atCombomaster()) || (World::inputDevice() == 1 && !padSelected()))
    {
        return false;
    }
    sayRow();
    return true;
}

void Combomaster::keys()
{
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::repeated(VK_DOWN)) { step(1); }
    else if (Keys::repeated(VK_UP)) { step(-1); }
    else if (Keys::pressed(VK_HOME)) { g_row = 0; sayRow(); }
    else if (Keys::pressed(VK_END)) { g_row = -1; sayRow(); }
    else if (Keys::repeated(VK_LEFT)) { choose(-1); }
    else if (Keys::repeated(VK_RIGHT)) { choose(1); }
    else if (Keys::pressed(VK_RETURN)) { activate(); }
}

void Combomaster::frame()
{
    const bool open = doc() != nullptr;
    if (open && !g_open)
    {
        g_row = 0;
        g_seen.clear();
        g_pending.clear();
        g_seenStable = 0;
        g_padSaid.clear();
        g_padKey.clear();
        for (int i = 0; i < kSlots; ++i)
        {
            g_names[i].clear();
            g_pictures[i].clear();
        }
        const std::vector<Row> list = rows();
        LOG("Combomaster: opened, {} rows", list.size());
        for (const Row& r : list)
        {
            LOG("Combomaster:   {}", r.text);
        }
        Speech::say(std::format("{}. {}. {}", Lang::tr("Runentausch", "Rune exchange"),
            Lang::tr("Bis zu vier eigene Runen in die Runenplätze legen, die gewünschte Rune nach Klasse, Aspekt und Kampfkunst wählen, dann kaufen; je mehr Runen, desto billiger",
                "Put up to four runes of your own into the rune slots, choose the rune you want by class, aspect and combat art, then buy; the more runes, the cheaper"),
            World::inputDevice() == 1 ? Lang::tr("L1 und R1 wechseln zwischen Inventar, Kaufen und Runentausch", "L1 and R1 switch between inventory, buying and the rune exchange")
                                      : Lang::tr("Tab wechselt zwischen Rucksack und Runentausch", "Tab switches between backpack and rune exchange")),
            false, "combomaster");
    }
    g_open = open;
    if (!open)
    {
        g_gold = -1;
        return;
    }
    // A rune in a slot keeps the name it had at the pointer.
    {
        std::vector<Rml::Element*> slots;
        walk(doc(), [&](Rml::Element* e) {
            if (e->IsClassSet("rune-slot"))
            {
                slots.push_back(e);
            }
        });
        for (size_t i = 0; i < slots.size() && i < kSlots; ++i)
        {
            const std::string picture = pictureOf(slots[i]);
            if (picture != g_pictures[i])
            {
                g_pictures[i] = picture;
                g_names[i] = picture.empty() ? std::string() : Inventory::carriedName();
            }
        }
    }
    watchPurchase();
    watchChanges();
    if (World::inputDevice() == 1)
    {
        padFollow();
        return;
    }
    g_padSaid.clear();
}
