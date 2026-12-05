#include "smith.h"
#include "inventory.h"
#include "keys.h"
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

#include <format>
#include <string>
#include <vector>

namespace
{
    enum Kind { Target, Socket, Art, Stat, Forge, Close, Help };

    struct Row
    {
        Kind kind = Stat;
        Rml::Element* el = nullptr;   // the pointer goes here (tooltip, click); null: nothing to click
        std::string text;
        bool filled = false;          // the item slot holds an item / the socket holds one
    };

    bool g_open = false;
    int g_row = 0;
    Tooltip::Watch g_watch;
    int g_clickFrames = 0;
    int g_confirmRow = -1;            // the filled socket Enter was pressed on once
    std::string g_itemName;           // the item in the slot (the name it had at the pointer)
    std::vector<std::string> g_seen;  // the lines that tell what the game did, as last seen
    int g_seenStable = 0;
    std::vector<std::string> g_pending;
    // With the gamepad: what the game's selection was last said for.
    Rml::Element* g_padEl = nullptr;
    std::string g_padKey;
    std::string g_padSaid;
    int g_padStable = 0;
    bool g_padOn = false;             // the game's gamepad selection is on one of the blacksmith's lines

    Rml::ElementDocument* doc() { return Rmlx::visibleDocument("trader_blacksmith"); }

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

    Rml::Element* firstWithClass(Rml::Element* e, const char* cls)
    {
        Rml::Element* found = nullptr;
        walk(e, [&](Rml::Element* c) {
            if (!found && c->IsClassSet(cls))
            {
                found = c;
            }
        });
        return found;
    }

    // Also what is not drawn right now (the forge arts' texts are shown on hover only).
    std::string allText(Rml::Element* e)
    {
        return e ? Util::squeeze(Rmlx::text(e, false)) : std::string();
    }

    bool carrying(std::string* name = nullptr)
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("mouse_Inventory");
        Rml::Element* item = d ? d->GetElementById("mouse-item") : nullptr;
        const bool now = item && item->IsVisible(true) && item->GetNumChildren(false) > 0;
        if (now && name)
        {
            *name = Inventory::carriedName();
        }
        return now;
    }

    // A socket's kind by its class (rune-<kind>-big), in the words of the game's help text.
    // With what the socket takes (the game's help text; seen in the game: a forge art fits a silver socket and is
    // refused by a damage channel).
    std::string socketKind(Rml::Element* e)
    {
        const std::string cls = e->GetClassNames();
        if (cls.find("rune-bronze") != std::string::npos) return Lang::tr("Bronze, für Runen und Schmiedekünste", "Bronze, for runes and blacksmith arts");
        if (cls.find("rune-silver") != std::string::npos) return Lang::tr("Silber, für Runen, Schmiedekünste und Ringe", "Silver, for runes, blacksmith arts and rings");
        if (cls.find("rune-gold") != std::string::npos) return Lang::tr("Gold, für Runen, Schmiedekünste, Ringe und Amulette", "Gold, for runes, blacksmith arts, rings and amulets");
        if (cls.find("rune-damage") != std::string::npos) return Lang::tr("Schadenskanal, nur für Trophäen, keine Schmiedekunst", "Damage channel, for trophies only, no blacksmith art");
        return Lang::tr("unbekannte Art", "unknown kind");
    }

    // True for a socket a forge art goes into.
    bool takesArt(Rml::Element* e)
    {
        const std::string cls = e->GetClassNames();
        return cls.find("rune-bronze") != std::string::npos || cls.find("rune-silver") != std::string::npos || cls.find("rune-gold") != std::string::npos;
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
        // The item slot.
        if (Rml::Element* target = firstWithClass(d, "target-item"))
        {
            Rml::Element* icon = d->GetElementById("target-item-icon");
            Row r{Target, target};
            r.filled = icon && icon->IsVisible(true) && !Rmlx::attr(icon, "src").empty();
            if (r.filled)
            {
                r.text = g_itemName.empty() ? std::string(Lang::tr("Gegenstand: eingelegt", "Item: in the slot"))
                                            : Lang::format(Lang::tr("Gegenstand: {}", "Item: {}"), g_itemName);
                r.text += carried ? "" : World::inputDevice() == 1 ? Lang::tr(", Kreuz nimmt ihn zurück", ", Cross takes it back")
                                                                 : Lang::tr(", Enter nimmt ihn zurück", ", Enter takes it back");
            }
            else
            {
                r.text = Lang::format(Lang::tr("Gegenstandsplatz, leer. {}", "Item slot, empty. {}"), allText(d->GetElementById("item-tooltip")));
                r.text += !carried ? "" : World::inputDevice() == 1 ? Lang::tr(" Kreuz legt den getragenen Gegenstand hinein", " Cross puts the carried item in")
                                                                  : Lang::tr(" Enter legt den getragenen Gegenstand hinein", " Enter puts the carried item in");
                if (!carried && World::inputDevice() == 1)
                {
                    r.text += Lang::tr(" Kreuz wechselt in den Rucksack, dort Kreuz auf dem Gegenstand", " Cross goes to the backpack, Cross on the item there");
                }
            }
            out.push_back(std::move(r));
        }
        // Its sockets.
        if (Rml::Element* panel = d->GetElementById("item-slots-panel"))
        {
            std::vector<Rml::Element*> sockets;
            for (int i = 0; i < panel->GetNumChildren(false); ++i)
            {
                Rml::Element* s = panel->GetChild(i);
                if (s && !Rmlx::isTextNode(s) && s->IsClassSet("empty-rune-slot"))
                {
                    sockets.push_back(s);
                }
            }
            for (size_t i = 0; i < sockets.size(); ++i)
            {
                Row r{Socket, sockets[i]};
                r.filled = firstWithClass(sockets[i], "forged-in-item") != nullptr;
                r.text = std::format("{}, {}, {}", Lang::format(Lang::tr("Sockel {} von {}", "Socket {} of {}"), i + 1, sockets.size()),
                    socketKind(sockets[i]), r.filled ? Lang::tr("belegt", "filled") : Lang::tr("leer", "empty"));
                if (carried && !r.filled)
                {
                    r.text += sockets[i]->IsClassSet("unusable") ? Lang::tr(", passt nicht", ", does not fit") : Lang::tr(", passt", ", fits");
                }
                out.push_back(std::move(r));
            }
        }
        // An item none of whose sockets takes a forge art: said with the item, or the player looks for a way in vain.
        if (!out.empty() && out.front().kind == Target && out.front().filled)
        {
            bool any = false;
            int sockets = 0;
            for (const Row& r : out)
            {
                if (r.kind == Socket)
                {
                    ++sockets;
                    any |= takesArt(r.el);
                }
            }
            if (sockets == 0)
            {
                out.front().text += Lang::tr(". Dieser Gegenstand hat keinen Sockel", ". This item has no socket");
            }
            else if (!any)
            {
                out.front().text += Lang::tr(". Kein Sockel dieses Gegenstands nimmt eine Schmiedekunst", ". None of this item's sockets takes a blacksmith art");
            }
        }
        // The forge arts: the game writes name and values into their (hidden) tooltips when the window opens.
        static const char* arts[][2] = {{"offence-button", "offence-tooltip"}, {"defence-button", "defence-tooltip"}, {"magical-button", "magical-tooltip"}};
        for (const auto& a : arts)
        {
            if (Rml::Element* b = d->GetElementById(a[0]))
            {
                std::string t = allText(d->GetElementById(a[1]));
                for (size_t at; (at = t.find("%1")) != std::string::npos;)
                {
                    t.erase(at, 2);   // the text as the file has it, before the game put the values in
                }
                Rml::Element* icon = firstWithClass(b, "blacksmith-art-icon");
                std::string text = Lang::format(Lang::tr("Schmiedekunst {}", "Blacksmith art {}"), t);
                if (!carried)
                {
                    text += World::inputDevice() == 1 ? Lang::tr(", Kreuz nimmt sie auf, dann auf einen passenden Sockel legen", ", Cross takes it up, then put it on a socket that fits")
                                                      : Lang::tr(", Enter nimmt sie auf, dann Enter auf einem passenden Sockel", ", Enter takes it up, then Enter on a socket that fits");
                }
                out.push_back({Art, icon ? icon : b, text});
            }
        }
        // The item's values.
        if (Rml::Element* stats = d->GetElementById("dynamic-bonus-stats"))
        {
            walk(stats, [&](Rml::Element* e) {
                if (e->IsClassSet("bonus-stat-container"))
                {
                    const std::string t = Util::squeeze(Rmlx::text(e));
                    if (!t.empty())
                    {
                        out.push_back({Stat, nullptr, t});
                    }
                }
            });
        }
        // The forge button: hidden until there is something to forge.
        if (Rml::Element* forge = d->GetElementById("forge-button"); forge && forge->IsVisible(true))
        {
            Rml::Element* price = d->GetElementById("forge-price");
            const std::string p = price ? Util::squeeze(Rmlx::text(price)) : std::string();
            std::string t = Lang::tr("Schmieden", "Forge");
            if (!p.empty())
            {
                t += Lang::format(Lang::tr(", Preis {} Gold", ", price {} Gold"), p);
                if (price->IsClassSet("too-expensive") && !price->IsClassSet("can-be-purchased"))
                {
                    t += Lang::tr(", zu teuer", ", too expensive");
                }
            }
            out.push_back({Forge, forge, t});
        }
        if (Rml::Element* text = d->GetElementById("close-button-text"))
        {
            Rml::Element* button = text->GetParentNode();
            out.push_back({Close, button ? button : text, std::format("{}, {}", allText(text), Lang::tr("Schmied verlassen", "leave the blacksmith"))});
        }
        if (const std::string help = allText(d->GetElementById("blacksmith-tooltip")); !help.empty())
        {
            out.push_back({Help, nullptr, Lang::format(Lang::tr("Hilfe: {}", "Help: {}"), help)});
        }
        return out;
    }

    void sayRow(bool interrupt = true)
    {
        const std::vector<Row> list = rows();
        if (list.empty())
        {
            return;
        }
        const int n = static_cast<int>(list.size());
        g_row = (g_row % n + n) % n;
        g_confirmRow = -1;
        const Row& r = list[static_cast<size_t>(g_row)];
        Speech::say(std::format("{}, {}", r.text, Lang::format(Lang::tr("{} von {}", "{} of {}"), g_row + 1, n)), interrupt, "smith");
        g_watch.stop();
        if (!r.el || World::inputDevice() == 1)
        {
            return;
        }
        Mouse::moveToElement(r.el);
        // The game shows the item's tooltip for the filled slot and a filled socket.
        if (r.filled)
        {
            g_watch.start({"items_Tooltip"});
        }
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
        // Taking a socket's item out loses the items of the other sockets (the game's help text): asked for twice.
        if (r.kind == Socket && r.filled && !carrying() && g_confirmRow != g_row)
        {
            g_confirmRow = g_row;
            Speech::say(Lang::tr("Ausschmieden: Der Gegenstand dieses Sockels kommt zurück, die der anderen Sockel gehen verloren. Enter noch einmal bestätigt",
                "Remove: this socket's item comes back, those of the other sockets are lost. Enter again confirms"), true, "smith");
            return;
        }
        g_confirmRow = -1;
        LOG("Smith: click on row {} ('{}')", g_row, r.text);
        Mouse::moveToElement(r.el);
        g_clickFrames = 3;
    }

    // What the game did (after a click, its own or the mod's): the item slot, the sockets and the forge button are
    // said when they change and have stood for a moment.
    void watchChanges()
    {
        std::vector<std::string> now;
        const std::vector<Row> list = rows();
        for (const Row& r : list)
        {
            if (r.kind == Target || r.kind == Socket || r.kind == Forge)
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
        if (++g_seenStable != 6 || now == g_seen)
        {
            return;
        }
        // The lines that are new or different, a few of them.
        std::string said;
        int count = 0;
        for (const std::string& l : now)
        {
            if (std::find(g_seen.begin(), g_seen.end(), l) == g_seen.end() && count++ < 4)
            {
                said += (said.empty() ? "" : ". ") + l;
            }
        }
        const bool hadForge = std::any_of(g_seen.begin(), g_seen.end(), [](const std::string& l) { return l.starts_with(Lang::tr("Schmieden", "Forge")); });
        const bool hasForge = std::any_of(now.begin(), now.end(), [](const std::string& l) { return l.starts_with(Lang::tr("Schmieden", "Forge")); });
        if (hadForge && !hasForge)
        {
            said += (said.empty() ? "" : ". ") + std::string(Lang::tr("Nichts mehr zu schmieden", "Nothing left to forge"));
        }
        const bool first = g_seen.empty();
        g_seen = now;
        if (!first && !said.empty())
        {
            LOG("Smith: changed: {}", said);
            Speech::say(said, false, "smith");
        }
    }

    // The hero's gold as the backpack beside the blacksmith shows it, -1 when not shown.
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

    // The forge button's work shows in the gold: said, for the game says nothing.
    long long g_gold = -1;
    int g_quiet = 0;

    void watchForging()
    {
        if (g_quiet > 0)
        {
            --g_quiet;
        }
        const long long now = gold();
        if (g_gold >= 0 && now >= 0 && now < g_gold)
        {
            LOG("Smith: gold {} -> {}", g_gold, now);
            Speech::say(Lang::format(Lang::tr("Geschmiedet: {} Gold, jetzt {} Gold", "Forged: {} Gold, now {} Gold"), g_gold - now, now),
                true, "smith");
            g_quiet = 120;   // what follows (the selection's new line) does not cut this off
        }
        if (now >= 0)
        {
            g_gold = now;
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

    // With the gamepad the game moves a selection of its own (D-pad) over the backpack, the item slot, the forge
    // arts, the sockets and the buttons, and marks the chosen element with :hover.
    void padFollow()
    {
        Rml::Element* el = nullptr;
        if (Rml::ElementDocument* d = doc())
        {
            for (int i = 0; i < d->GetNumChildren(false); ++i)
            {
                walk(d->GetChild(i), [&](Rml::Element* e) {
                    if (e->IsPseudoClassSet("hover") && e->IsVisible(true))
                    {
                        el = e;
                    }
                });
            }
        }
        const std::vector<Row> list = rows();
        int at = -1;
        for (size_t i = 0; el && i < list.size() && at < 0; ++i)
        {
            if (list[i].el && (within(el, list[i].el) || within(list[i].el, el)) && list[i].el != doc())
            {
                // The panel itself is an ancestor of everything: only a row's own element or what is inside it.
                if (within(el, list[i].el))
                {
                    at = static_cast<int>(i);
                }
            }
        }
        g_padOn = at >= 0;
        if (at < 0)
        {
            g_padEl = nullptr;
            g_padStable = 0;
            return;
        }
        const std::string key = std::format("{} {}", static_cast<const void*>(list[static_cast<size_t>(at)].el), list[static_cast<size_t>(at)].text);
        g_padStable = key == g_padKey ? g_padStable + 1 : 0;
        g_padKey = key;
        if (g_padStable != 2 || key == g_padSaid)
        {
            return;
        }
        const bool interrupt = !g_padSaid.empty() && g_quiet == 0;
        g_padSaid = key;
        g_row = at;
        sayRow(interrupt);
        if (list[static_cast<size_t>(at)].filled)
        {
            g_watch.start({"items_Tooltip"});
        }
    }
}

void Smith::mock()
{
    static Rml::ElementDocument* mockDoc = nullptr;
    Rml::Context* ctx = Rml::GetContext(0);
    if (!ctx)
    {
        return;
    }
    if (mockDoc)
    {
        mockDoc->Close();
        mockDoc = nullptr;
        LOG("Smith: mock-up closed");
        return;
    }
    mockDoc = ctx->LoadDocument("ui/Ingame/trader_blacksmith.rml");
    if (!mockDoc)
    {
        LOG("Smith: mock-up: the document did not load");
        return;
    }
    // As 0x140410c00 builds it: the icon, one div per socket (an img inside a filled one), the values, the price.
    if (Rml::Element* icon = mockDoc->GetElementById("target-item-icon"))
    {
        icon->SetAttribute("src", "Textures/data/icons/items/010379a.dds");
    }
    if (Rml::Element* tip = mockDoc->GetElementById("item-tooltip"))
    {
        tip->SetProperty("visibility", "hidden");
    }
    if (Rml::Element* panel = mockDoc->GetElementById("item-slots-panel"))
    {
        panel->SetInnerRML(
            "<div class=\"empty-rune-slot rune-bronze-big\" id=\"0\"></div>"
            "<div class=\"empty-rune-slot rune-silver-big\" id=\"1\"><img class=\"forged-in-item\" src=\"Textures/data/icons/items/010377a.dds\"/></div>"
            "<div class=\"empty-rune-slot rune-gold-big unusable\" id=\"2\"></div>");
    }
    if (Rml::Element* stats = mockDoc->GetElementById("dynamic-bonus-stats"))
    {
        stats->SetInnerRML(
            "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Schaden</div><div class=\"stat-value\">12 - 15</div></div>"
            "<div class=\"separator\"></div>"
            "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Angriffswert</div><div class=\"stat-value\">+ 10</div></div>");
    }
    if (Rml::Element* price = mockDoc->GetElementById("forge-price"))
    {
        price->SetInnerRML("500");
        price->SetClass("too-expensive", true);
    }
    mockDoc->Show();
    LOG("Smith: mock-up shown");
}

std::string Smith::carriedArtName()
{
    Rml::ElementDocument* d = doc();
    Rml::ElementDocument* m = Rmlx::visibleDocument("mouse_Inventory");
    Rml::Element* item = m ? m->GetElementById("mouse-item") : nullptr;
    if (!d || !item)
    {
        return {};
    }
    std::string carried;
    walk(item, [&](Rml::Element* e) {
        if (carried.empty())
        {
            carried = Rmlx::attr(e, "src");
        }
    });
    if (carried.empty())
    {
        return {};
    }
    static const char* arts[][2] = {{"offence-button", "offence-tooltip"}, {"defence-button", "defence-tooltip"}, {"magical-button", "magical-tooltip"}};
    for (const auto& a : arts)
    {
        Rml::Element* b = d->GetElementById(a[0]);
        Rml::Element* icon = b ? firstWithClass(b, "blacksmith-art-icon") : nullptr;
        if (icon && Rmlx::attr(icon, "src") == carried)
        {
            // The tooltip's first words are the art's name (a span): "Schärfen".
            Rml::Element* tip = d->GetElementById(a[1]);
            Rml::Element* name = nullptr;
            walk(tip, [&](Rml::Element* e) {
                if (!name && e->GetTagName() == "span")
                {
                    name = e;
                }
            });
            const std::string n = name ? Util::squeeze(Rmlx::text(name, false)) : std::string();
            return Lang::format(Lang::tr("Schmiedekunst {}", "Blacksmith art {}"), n);
        }
    }
    return {};
}

bool Smith::active()
{
    return g_open;
}

bool Smith::padSelected()
{
    return g_open && World::inputDevice() == 1 && g_padOn;
}

bool Smith::alone()
{
    return g_open && !Inventory::active();
}

void Smith::enter()
{
    Speech::say(Lang::tr("Schmied", "Blacksmith"), true, "area");
    sayRow(false);
}

void Smith::step(int delta)
{
    g_row += delta;
    sayRow();
}

bool Smith::sayCurrent()
{
    if (!g_open || (Inventory::active() && !Inventory::atSmith()))
    {
        return false;
    }
    sayRow();
    return true;
}

void Smith::keys()
{
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::repeated(VK_DOWN)) { step(1); }
    else if (Keys::repeated(VK_UP)) { step(-1); }
    else if (Keys::pressed(VK_HOME)) { g_row = 0; sayRow(); }
    else if (Keys::pressed(VK_END)) { g_row = -1; sayRow(); }
    else if (Keys::pressed(VK_RETURN)) { activate(); }
}

void Smith::frame()
{
    const bool open = doc() != nullptr;
    if (open && !g_open)
    {
        g_row = 0;
        g_confirmRow = -1;
        g_seen.clear();
        g_pending.clear();
        g_seenStable = 0;
        g_itemName.clear();
        g_padSaid.clear();
        g_padKey.clear();
        const std::vector<Row> list = rows();
        LOG("Smith: opened, {} rows, backpack beside it: {}", list.size(), Inventory::active());
        for (const Row& r : list)
        {
            LOG("Smith:   {}", r.text);
        }
        if (Inventory::active())
        {
            const bool pad = World::inputDevice() == 1;
            Speech::say(std::format("{}. {} {}", Lang::tr("Schmied", "Blacksmith"),
                Lang::tr("Einen Gegenstand mit Bronze-, Silber- oder Goldsockel in den Gegenstandsplatz legen, eine der drei Schmiedekünste aufnehmen, auf den Sockel legen, dann Schmieden.",
                    "Put an item with a bronze, silver or gold socket into the item slot, take up one of the three forge arts, put it on the socket, then forge."),
                pad ? Lang::tr("Die Schmiedekünste liegen links vom Gegenstandsplatz, die Sockel rechts, Schmieden und Verlassen darunter. R3 mit L2 oder R2 geht durch alle Zeilen",
                          "The forge arts lie left of the item slot, the sockets right of it, forging and leaving below. R3 with L2 or R2 goes through all lines")
                    : Lang::tr("Tab wechselt zwischen Rucksack und Schmied", "Tab switches between backpack and blacksmith")), false, "smith");
        }
        else if (World::inputDevice() != 1)
        {
            sayRow(false);   // the menu said the window's name
        }
    }
    g_open = open;
    if (!open)
    {
        g_watch.stop();
        g_clickFrames = 0;
        g_gold = -1;
        return;
    }
    // The item in the slot keeps the name it had at the pointer.
    {
        static bool wasCarrying = false;
        static std::string carriedName;
        std::string name;
        const bool now = carrying(&name);
        if (now)
        {
            carriedName = name;
        }
        const std::vector<Row> list = rows();
        const bool filled = !list.empty() && list.front().kind == Target && list.front().filled;
        static bool wasFilled = false;
        static int sinceCarried = 1000;   // frames since something hung at the pointer (the slot fills a frame or two later)
        sinceCarried = now ? 0 : std::min(sinceCarried + 1, 1000);
        if (filled && !wasFilled && sinceCarried < 30)   // (the item may still hang at the pointer in that frame)
        {
            g_itemName = carriedName;
        }
        else if (!filled)
        {
            g_itemName.clear();
        }
        wasFilled = filled;
        wasCarrying = now;
    }
    watchForging();
    watchChanges();
    std::string tip;
    if (g_watch.frame(tip) && !tip.empty())
    {
        Speech::say(tip, false, "smith");
    }
    if (World::inputDevice() == 1)
    {
        padFollow();
        return;
    }
    g_padSaid.clear();
    g_padOn = false;
    if (g_clickFrames > 0 && --g_clickFrames == 0)
    {
        Mouse::click(0);
    }
    if (alone())
    {
        keys();   // beside the backpack the inventory's area "blacksmith" passes the keys on
    }
}
