#include "inventory.h"
#include "bindings.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "mouse.h"
#include "rml.h"
#include "speech.h"
#include "tooltip.h"
#include "util.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <cmath>
#include <cstdio>
#include <format>
#include <string>
#include <vector>

namespace
{
    enum Area { Backpack, Equipment, Trader, Buttons, AreaCount };

    struct Item
    {
        Rml::Element* el = nullptr;
        int col = 0;
        int row = 0;
        int w = 1;
        int h = 1;
    };

    struct Grid
    {
        float x = 0;      // the first cell's corner (context pixels)
        float y = 0;
        float cell = 0;
        int cols = 0;
        int rows = 0;
        std::vector<Item> items;
    };

    struct Slot
    {
        Rml::Element* el = nullptr;
        std::string name;
        bool filled = false;
    };

    struct Cell
    {
        int col = 0;
        int row = 0;
    };

    bool g_open = false;
    Area g_area = Backpack;
    Cell g_cells[2];             // the cursor in the backpack and in the trader's grid
    int g_slot = 0;

    // The tooltip to say once the game shows it for the cell the pointer was moved to.
    Tooltip::Watch g_watch;
    std::string g_tipPrefix;     // said before the tooltip (the slot's name)
    std::string g_tipSuffix;     // said after its first line (the quantity)
    std::string g_lastName;      // the last item whose tooltip was said (the one a click picks up)

    Rml::ElementDocument* visibleDocument(const char* title) { return Rmlx::visibleDocument(title); }

    // Another grid of the backpack's kind (background-grid and inventory-container): a trader's goods
    // (trader_items), the player chest the carrier slave brings (ingame_PlayerChest).
    Rml::ElementDocument* otherGrid()
    {
        Rml::ElementDocument* d = visibleDocument("trader_items");
        return d ? d : visibleDocument("ingame_PlayerChest");
    }

    // The backpack (with the equipment); without it the other grid alone.
    Rml::ElementDocument* inventoryDocument()
    {
        Rml::ElementDocument* d = visibleDocument("ingame_Inventory");
        return d ? d : otherGrid();
    }

    // The trader's (or the chest's) grid next to the backpack: an area of its own.
    Rml::ElementDocument* traderDocument()
    {
        return visibleDocument("ingame_Inventory") ? otherGrid() : nullptr;
    }

    bool hasEquipment() { return visibleDocument("ingame_Inventory") != nullptr; }

    bool atTrader() { return visibleDocument("trader_items") != nullptr; }

    Rml::ElementDocument* gridDocument(Area a) { return a == Trader ? traderDocument() : inventoryDocument(); }

    Cell& cell() { return g_cells[g_area == Trader ? 1 : 0]; }

    std::string traderName()
    {
        Rml::ElementDocument* d = visibleDocument("trader_items");
        Rml::Element* n = d ? d->GetElementById("trader-name") : nullptr;
        const std::string t = n ? Rmlx::text(n) : std::string();
        return t.empty() ? std::string(Lang::tr("Händler", "Trader")) : t;
    }

    std::string gridName(Area a)
    {
        Rml::ElementDocument* d = gridDocument(a);
        if (d && d == visibleDocument("ingame_Inventory"))
        {
            return Lang::tr("Rucksack", "Backpack");
        }
        if (d && d == visibleDocument("trader_items"))
        {
            return std::format("{}, {}", traderName(), Lang::tr("Ware", "goods"));
        }
        return Lang::tr("Spielertruhe", "Player chest");
    }

    // The hero's gold as the backpack shows it, -1 when not shown.
    long long gold()
    {
        Rml::ElementDocument* d = visibleDocument("ingame_Inventory");
        Rml::Element* e = d ? d->GetElementById("gold-amount-text") : nullptr;
        if (!e)
        {
            return -1;
        }
        const std::string t = Rmlx::text(e, false);
        long long n = 0;
        bool any = false;
        for (char c : t)
        {
            if (c >= '0' && c <= '9')
            {
                n = n * 10 + (c - '0');
                any = true;
            }
        }
        return any ? n : -1;
    }

    // ---- The tooltip ------------------------------------------------------------------------------------------

    void waitForTip(const std::string& prefix, const std::string& suffix)
    {
        g_tipPrefix = prefix;
        g_tipSuffix = suffix;
        g_watch.start({"items_Tooltip"}, [](std::vector<std::string>& lines) {
            if (!g_tipSuffix.empty() && !lines.empty())
            {
                lines.insert(lines.begin() + 1, g_tipSuffix);   // the quantity right after the name
            }
            if (!g_tipPrefix.empty())
            {
                lines.insert(lines.begin(), g_tipPrefix);
            }
        });
    }

    void watchTip()
    {
        std::string t;
        if (!g_watch.frame(t))
        {
            return;
        }
        if (t.empty())
        {
            LOG("Inventory: no tooltip appeared");
            Speech::say(g_tipPrefix.empty() ? Lang::tr("Kein Tooltip", "No tooltip") : g_tipPrefix, true, "item");
            return;
        }
        if (!g_watch.lastLines().empty())
        {
            g_lastName = g_watch.lastLines().front();
        }
        Speech::say(t, true, "item");
    }

    // ---- The backpack ----------------------------------------------------------------------------------------

    void collectItems(Rml::Element* parent, const Grid& g, std::vector<Item>& out)
    {
        if (!parent)
        {
            return;
        }
        for (int i = 0; i < parent->GetNumChildren(false); ++i)
        {
            Rml::Element* e = parent->GetChild(i);
            if (!e || !e->IsClassSet("inventory-item") || !e->IsVisible(false))
            {
                continue;
            }
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
            Item it;
            it.el = e;
            it.col = static_cast<int>(std::lround((at.x - g.x) / g.cell));
            it.row = static_cast<int>(std::lround((at.y - g.y) / g.cell));
            it.w = std::max(1, static_cast<int>(std::lround(e->GetOffsetWidth() / g.cell)));
            it.h = std::max(1, static_cast<int>(std::lround(e->GetOffsetHeight() / g.cell)));
            out.push_back(it);
        }
    }

    // A trader's goods: no row elements, the items lie in background-grid placed by left/top in cells of 31dp. An
    // item's size in cells is in its background's class ("item-1-5" = 1 wide, 5 high).
    bool readLooseGrid(Rml::ElementDocument* doc, Rml::Element* bg, Grid& g)
    {
        for (int i = 0; i < bg->GetNumChildren(false) && g.cell <= 0; ++i)
        {
            Rml::Element* e = bg->GetChild(i);
            if (!e || !e->IsClassSet("inventory-item"))
            {
                continue;
            }
            for (int k = 0; k < e->GetNumChildren(false); ++k)
            {
                Rml::Element* c = e->GetChild(k);
                if (!c || !c->IsClassSet("item-background"))
                {
                    continue;
                }
                const std::string cls = c->GetClassNames();
                for (size_t p = cls.find("item-"); p != std::string::npos; p = cls.find("item-", p + 1))
                {
                    int w = 0;
                    int h = 0;
                    if (std::sscanf(cls.c_str() + p, "item-%d-%d", &w, &h) == 2 && w > 0)
                    {
                        g.cell = e->GetOffsetWidth() / static_cast<float>(w);
                        break;
                    }
                }
            }
        }
        if (g.cell <= 0)
        {
            return false;   // empty, or not laid out yet
        }
        const Rml::Vector2f at = bg->GetAbsoluteOffset(Rml::BoxArea::Border);
        g.x = at.x;
        g.y = at.y;
        Rml::Element* view = doc->GetElementById("item-trader-scroll-container");
        g.cols = view ? static_cast<int>(view->GetClientWidth() / g.cell) : 10;
        g.cols = std::clamp(g.cols, 1, 20);
        collectItems(bg, g, g.items);
        collectItems(doc->GetElementById("inventory-container"), g, g.items);
        for (const Item& it : g.items)
        {
            g.rows = std::max(g.rows, it.row + it.h);
            g.cols = std::max(g.cols, it.col + it.w);
        }
        return g.rows > 0;
    }

    bool readGrid(Grid& g, Area a)
    {
        Rml::ElementDocument* doc = gridDocument(a);
        Rml::Element* bg = doc ? doc->GetElementById("background-grid") : nullptr;
        if (!bg)
        {
            return false;
        }
        Rml::Element* first = nullptr;
        for (int i = 0; i < bg->GetNumChildren(false); ++i)
        {
            Rml::Element* r = bg->GetChild(i);
            if (r && r->IsClassSet("background-grid-row"))
            {
                if (!first)
                {
                    first = r;
                }
                ++g.rows;
            }
        }
        if (!first)
        {
            return readLooseGrid(doc, bg, g);
        }
        if (first->GetOffsetHeight() <= 0)
        {
            return false;
        }
        const Rml::Vector2f at = first->GetAbsoluteOffset(Rml::BoxArea::Border);
        g.x = at.x;
        g.y = at.y;
        g.cell = first->GetOffsetHeight();
        g.cols = static_cast<int>(std::lround(first->GetOffsetWidth() / g.cell));
        collectItems(bg, g, g.items);
        collectItems(doc->GetElementById("inventory-container"), g, g.items);
        return g.cols > 0;
    }

    // The grid of the current area (the backpack's while the cursor is elsewhere).
    bool readGrid(Grid& g) { return readGrid(g, g_area == Trader ? Trader : Backpack); }

    const Item* itemAt(const Grid& g, int col, int row)
    {
        for (const Item& it : g.items)
        {
            if (col >= it.col && col < it.col + it.w && row >= it.row && row < it.row + it.h)
            {
                return &it;
            }
        }
        return nullptr;
    }

    std::string quantityOf(const Item& it)
    {
        for (int i = 0; i < it.el->GetNumChildren(false); ++i)
        {
            Rml::Element* c = it.el->GetChild(i);
            if (c && c->IsClassSet("item-quantity"))
            {
                const std::string n = Rmlx::text(c);
                if (!n.empty() && n != "1")
                {
                    return std::format("{} {}", n, Lang::tr("Stück", "pieces"));
                }
            }
        }
        return {};
    }

    std::string cellName(int col, int row)
    {
        return std::format("{} {}, {} {}", Lang::tr("Zeile", "row"), row + 1, Lang::tr("Spalte", "column"), col + 1);
    }

    void sayCell(const Grid& g)
    {
        const Cell& at = cell();
        if (const Item* it = itemAt(g, at.col, at.row))
        {
            it->el->ScrollIntoView(false);   // a trader's goods scroll
            Mouse::moveToElement(it->el);
            waitForTip({}, quantityOf(*it));
            return;
        }
        Mouse::moveToUi(g.x + (at.col + 0.5f) * g.cell, g.y + (at.row + 0.5f) * g.cell);
        g_watch.stop();
        Speech::say(std::format("{}, {}", Lang::tr("leer", "empty"), cellName(at.col, at.row)), true, "item");
    }

    void moveInBackpack(int dc, int dr)
    {
        Grid g;
        if (!readGrid(g))
        {
            return;
        }
        Cell& at = cell();
        const Item* from = itemAt(g, at.col, at.row);
        int c = at.col;
        int r = at.row;
        do
        {
            c += dc;
            r += dr;
        } while (from && c >= 0 && r >= 0 && c < g.cols && r < g.rows && itemAt(g, c, r) == from);
        if (c < 0 || r < 0 || c >= g.cols || r >= g.rows)
        {
            Speech::say(Lang::tr("Rand", "Edge"), true, "item");
            return;
        }
        at.col = c;
        at.row = r;
        sayCell(g);
    }

    // ---- The equipment -----------------------------------------------------------------------------------------

    std::string slotName(const std::string& id)
    {
        struct Name { const char* id; const char* de; const char* en; };
        static const Name names[] = {
            {"Wings", "Flügel", "Wings"},
            {"Helmet", "Helm", "Helmet"},
            {"Shoulder", "Schultern", "Shoulders"},
            {"Arm", "Arme", "Arms"},
            {"Hand", "Handschuhe", "Gloves"},
            {"Chest", "Brust", "Chest"},
            {"Belt", "Gürtel", "Belt"},
            {"Leg", "Beine", "Legs"},
            {"Boot", "Stiefel", "Boots"},
            {"Ring1", "Ring 1", "Ring 1"},
            {"Ring2", "Ring 2", "Ring 2"},
            {"Amulet1", "Amulett", "Amulet"},
        };
        const std::string key = id.substr(std::string("Equip-Slot-").size());
        for (const Name& n : names)
        {
            if (key == n.id)
            {
                return Lang::tr(n.de, n.en);
            }
        }
        if (key.starts_with("Orb"))
        {
            const int n = std::atoi(key.c_str() + 3);
            if (n > 0)
            {
                return std::format("{} {}, {} {}", Lang::tr("Orb-Satz", "Orb set"), (n - 1) / 3 + 1,
                    Lang::tr("Platz", "slot"), (n - 1) % 3 + 1);
            }
        }
        return key;
    }

    void collectSlots(Rml::Element* e, std::vector<Slot>& out)
    {
        if (!e || !e->IsVisible(false))
        {
            return;
        }
        if (e->IsClassSet("equipment-slot"))
        {
            Slot s;
            s.el = e;
            s.name = slotName(e->GetId());
            for (int i = 0; i < e->GetNumChildren(false); ++i)
            {
                Rml::Element* c = e->GetChild(i);
                s.filled |= c && c->IsClassSet("equip-item-icon");
            }
            out.push_back(s);
            return;
        }
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            collectSlots(e->GetChild(i), out);
        }
    }

    std::vector<Slot> slots()
    {
        std::vector<Slot> out;
        Rml::ElementDocument* doc = visibleDocument("ingame_Inventory");
        if (!doc)
        {
            return out;   // the chest alone: no equipment
        }
        collectSlots(doc->GetElementById("inventory-equip-panel"), out);
        if (atTrader())
        {
            return out;   // the HUD's weapon bar is hidden at a trader
        }
        // The weapons: the weapon slots of the HUD's left bar (F1-F5), which the equipment panel leads to.
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_taskBarActionSlots"))
        {
            for (int k = 0; k < 5; ++k)
            {
                Rml::Element* b = d->GetElementById(std::format("slot-{}", k).c_str());
                if (!b || b->IsClassSet("hudSlotCA"))
                {
                    break;   // the combat arts bar
                }
                Slot s;
                s.el = b;
                s.name = std::format("{} {}", Lang::tr("Waffenplatz", "Weapon slot"), k + 1);
                const std::string key = Bindings::keyOf(std::format("binding_weapon_{}", k + 1));
                if (!key.empty())
                {
                    s.name += std::format(", {} {}", Lang::tr("Taste", "key"), key);
                }
                if (b->IsClassSet("active-weapon-slot"))
                {
                    s.name += Lang::tr(", aktiv", ", active");
                }
                if (b->IsPseudoClassSet("disabled"))
                {
                    s.name += Lang::tr(", gesperrt", ", locked");
                }
                for (int i = 0; i < b->GetNumChildren(false); ++i)
                {
                    Rml::Element* c = b->GetChild(i);
                    s.filled |= c && c->IsClassSet("icon-item");
                }
                out.push_back(s);
            }
        }
        return out;
    }

    void saySlot()
    {
        const std::vector<Slot> all = slots();
        if (all.empty())
        {
            return;
        }
        g_slot = std::clamp(g_slot, 0, static_cast<int>(all.size()) - 1);
        const Slot& s = all[static_cast<size_t>(g_slot)];
        Mouse::moveToElement(s.el);
        const std::string pos = std::format("{} {} {}", g_slot + 1, Lang::tr("von", "of"), all.size());
        if (s.filled)
        {
            waitForTip(s.name, pos);
        }
        else
        {
            g_watch.stop();
            Speech::say(std::format("{}, {}, {}", s.name, Lang::tr("leer", "empty"), pos), true, "item");
        }
    }

    std::string countText(size_t n)
    {
        return n == 1 ? std::string(Lang::tr("1 Gegenstand", "1 item"))
                      : std::format("{} {}", n, Lang::tr("Gegenstände", "items"));
    }

    // ---- Areas -------------------------------------------------------------------------------------------------

    bool available(Area a)
    {
        switch (a)
        {
        case Equipment: return hasEquipment();
        case Trader: return traderDocument() != nullptr;
        default: return true;
        }
    }

    void sayArea()
    {
        if (g_area == Backpack || g_area == Trader)
        {
            Speech::say(gridName(g_area), true, "area");
            Grid g;
            if (readGrid(g))
            {
                Cell& at = cell();
                at.col = std::clamp(at.col, 0, g.cols - 1);
                at.row = std::clamp(at.row, 0, g.rows - 1);
                Speech::say(countText(g.items.size()), false, "area");
                sayCell(g);
            }
        }
        else if (g_area == Equipment)
        {
            Speech::say(Lang::tr("Ausrüstung", "Equipment"), true, "area");
            saySlot();
        }
        else
        {
            Speech::say(Lang::tr("Filter und Knöpfe", "Filters and buttons"), true, "area");
        }
    }

    void opened()
    {
        g_area = Backpack;
        g_cells[0] = {};
        g_cells[1] = {};
        g_slot = 0;
        Grid g;
        if (readGrid(g))
        {
            LOG("Inventory: grid {}x{} cell {:.1f} at {:.0f},{:.0f}, {} items", g.cols, g.rows, g.cell, g.x, g.y, g.items.size());
            std::string text = std::format("{}, {}", gridName(Backpack), countText(g.items.size()));
            Grid t;
            if (readGrid(t, Trader))
            {
                LOG("Inventory: trader grid {}x{}, {} items", t.cols, t.rows, t.items.size());
                text += std::format(". {}: {}, {}", gridName(Trader), countText(t.items.size()),
                    Lang::tr("mit Tab", "with Tab"));
            }
            Speech::say(text, false, "area");
            sayCell(g);
        }
    }

    // A click picks the item under the pointer up (it then hangs at the pointer, in mouse_Inventory.rml), the next
    // click puts it down. Enter clicks; what the game did is said from what hangs at the pointer, so J and the real
    // mouse are followed as well. Backspace takes a carried item back to where it came from.
    bool g_carrying = false;
    std::string g_carriedName;
    Area g_fromArea = Backpack;
    Cell g_fromCell;
    int g_fromSlot = 0;
    int g_clickFrames = 0;       // frames until a click the pointer was moved for (it has to arrive first)

    // At a trader a put-down item may have been sold: "put down" waits a moment for the gold to change.
    int g_putDownFrames = 0;
    std::string g_putDownName;
    long long g_gold = -1;
    bool g_buyShown = false;

    bool carrying()
    {
        Rml::ElementDocument* d = visibleDocument("mouse_Inventory");
        Rml::Element* item = d ? d->GetElementById("mouse-item") : nullptr;
        return item && item->IsVisible(true) && item->GetNumChildren(false) > 0;
    }

    void watchCarrying()
    {
        const bool now = carrying();
        if (now == g_carrying)
        {
            return;
        }
        g_carrying = now;
        if (now)
        {
            g_carriedName = g_lastName;
            g_fromArea = g_area;
            g_fromCell = cell();
            g_fromSlot = g_slot;
            g_putDownFrames = 0;
            g_watch.stop();
            LOG("Inventory: carrying '{}'", g_carriedName);
            Speech::say(std::format("{}: {}", Lang::tr("Aufgenommen", "Taken"), g_carriedName), true, "item");
        }
        else if (g_lastName = g_carriedName; atTrader())   // it lies under the pointer now
        {
            g_putDownName = g_carriedName;
            g_putDownFrames = 30;
        }
        else
        {
            LOG("Inventory: put down '{}'", g_carriedName);
            Speech::say(std::format("{}: {}", Lang::tr("Abgelegt", "Put down"), g_carriedName), true, "item");
        }
    }

    // The trader: what a sale or purchase did to the gold, and the buy button once an item of his is selected.
    void watchTrade()
    {
        if (!atTrader())
        {
            g_gold = -1;
            g_buyShown = false;
            g_putDownFrames = 0;
            return;
        }
        const long long now = gold();
        if (g_gold >= 0 && now >= 0 && now != g_gold)
        {
            const bool sold = now > g_gold;
            const long long diff = sold ? now - g_gold : g_gold - now;
            const std::string name = g_putDownFrames > 0 ? g_putDownName : g_lastName;
            g_putDownFrames = 0;
            LOG("Inventory: gold {} -> {} ('{}')", g_gold, now, name);
            Speech::say(std::format("{}: {}, {} Gold, {} {} Gold",
                sold ? Lang::tr("Verkauft", "Sold") : Lang::tr("Gekauft", "Bought"), name, diff,
                Lang::tr("jetzt", "now"), now), true, "trade");
        }
        if (now >= 0)
        {
            g_gold = now;
        }
        if (g_putDownFrames > 0 && --g_putDownFrames == 0)
        {
            LOG("Inventory: put down '{}'", g_putDownName);
            Speech::say(std::format("{}: {}", Lang::tr("Abgelegt", "Put down"), g_putDownName), true, "item");
        }
        Rml::ElementDocument* d = visibleDocument("trader_items");
        Rml::Element* buy = d ? d->GetElementById("buy-button") : nullptr;
        const bool shown = buy && buy->IsVisible(true);
        if (shown && !g_buyShown)
        {
            Rml::Element* price = d->GetElementById("price-value");
            const std::string p = price ? Rmlx::text(price) : std::string();
            LOG("Inventory: buy button for '{}', price '{}'", g_lastName, p);
            Speech::say(std::format("{}: {}, {} {} Gold, {}", Lang::tr("Ausgewählt", "Selected"), g_lastName,
                Lang::tr("Kaufen für", "buy for"), p, Lang::tr("Leertaste kauft", "Space buys")), true, "trade");
        }
        g_buyShown = shown;
    }

    void buySelected()
    {
        Rml::ElementDocument* d = visibleDocument("trader_items");
        Rml::Element* buy = d ? d->GetElementById("buy-button") : nullptr;
        if (!buy || !buy->IsVisible(true))
        {
            Speech::say(Lang::tr("Nichts ausgewählt. Enter wählt einen Gegenstand des Händlers aus",
                "Nothing selected. Enter selects one of the trader's items"), true, "trade");
            return;
        }
        LOG("Inventory: buy '{}'", g_lastName);
        Mouse::moveToElement(buy);
        g_clickFrames = 3;
    }

    void putBack()
    {
        g_area = g_fromArea;
        g_slot = g_fromSlot;
        Grid g;
        if ((g_area == Backpack || g_area == Trader) && readGrid(g))
        {
            cell() = g_fromCell;
            Mouse::moveToUi(g.x + (g_fromCell.col + 0.5f) * g.cell, g.y + (g_fromCell.row + 0.5f) * g.cell);
        }
        else if (g_area == Equipment)
        {
            const std::vector<Slot> all = slots();
            if (g_slot >= 0 && g_slot < static_cast<int>(all.size()))
            {
                Mouse::moveToElement(all[static_cast<size_t>(g_slot)].el);
            }
        }
        g_clickFrames = 3;
    }
}

bool Inventory::active()
{
    return g_open;
}

bool Inventory::ownsArrows()
{
    return g_open && g_area != Buttons;
}

bool Inventory::sayCurrent()
{
    if (!ownsArrows())
    {
        return false;
    }
    if (g_area == Backpack || g_area == Trader)
    {
        Grid g;
        if (readGrid(g))
        {
            sayCell(g);
        }
    }
    else
    {
        saySlot();
    }
    return true;
}

void Inventory::frame()
{
    // Another grid in place of the backpack (the chest's tabs): a new window.
    static Rml::ElementDocument* shown = nullptr;
    Rml::ElementDocument* now = inventoryDocument();
    const bool open = now != nullptr;
    if (open && (!g_open || now != shown))
    {
        g_open = true;
        opened();
    }
    shown = now;
    g_open = open;
    if (!open)
    {
        g_watch.stop();
        g_carrying = false;
        g_clickFrames = 0;
        g_putDownFrames = 0;
        g_gold = -1;
        g_buyShown = false;
        return;
    }
    if (!available(g_area))
    {
        g_area = Backpack;   // the trader's grid went away
    }
    watchTip();
    watchCarrying();
    watchTrade();
    if (g_clickFrames > 0 && --g_clickFrames == 0)
    {
        Mouse::click(0);
    }
    if (!Keys::gameHasFocus() || Keys::alt())
    {
        return;
    }
    if (Keys::pressed(VK_TAB) && !Keys::ctrl())
    {
        const int step = Keys::shift() ? -1 : 1;
        do
        {
            g_area = static_cast<Area>(((g_area + step) % AreaCount + AreaCount) % AreaCount);
        } while (!available(g_area));
        sayArea();
        return;
    }
    if (g_area == Buttons)
    {
        return;
    }
    // Enter clicks, Ctrl+Enter too: at a trader Ctrl and a click on an item of the backpack sell it at once.
    if (Keys::pressed(VK_RETURN))
    {
        Mouse::click(0);
        const Cell& at = cell();
        LOG("Inventory: {}click ({})", Keys::ctrl() ? "Ctrl+" : "",
            g_area == Equipment ? std::to_string(g_slot) : cellName(at.col, at.row));
        return;
    }
    if (Keys::ctrl())
    {
        return;
    }
    if (g_area == Backpack || g_area == Trader)
    {
        if (Keys::repeated(VK_UP)) moveInBackpack(0, -1);
        else if (Keys::repeated(VK_DOWN)) moveInBackpack(0, 1);
        else if (Keys::repeated(VK_LEFT)) moveInBackpack(-1, 0);
        else if (Keys::repeated(VK_RIGHT)) moveInBackpack(1, 0);
        else if (Keys::pressed(VK_HOME) || Keys::pressed(VK_END))
        {
            Grid g;
            if (readGrid(g))
            {
                Cell& at = cell();
                at.col = Keys::pressed(VK_HOME) ? 0 : g.cols - 1;
                at.row = Keys::pressed(VK_HOME) ? 0 : g.rows - 1;
                sayCell(g);
            }
        }
        else if (Keys::pressed(VK_SPACE) && g_area == Trader && atTrader())
        {
            buySelected();
        }
    }
    else
    {
        const int n = static_cast<int>(slots().size());
        if (n > 0 && (Keys::repeated(VK_UP) || Keys::repeated(VK_LEFT)))
        {
            g_slot = (g_slot + n - 1) % n;
            saySlot();
        }
        else if (n > 0 && (Keys::repeated(VK_DOWN) || Keys::repeated(VK_RIGHT)))
        {
            g_slot = (g_slot + 1) % n;
            saySlot();
        }
        else if (Keys::pressed(VK_HOME))
        {
            g_slot = 0;
            saySlot();
        }
        else if (Keys::pressed(VK_END))
        {
            g_slot = n - 1;
            saySlot();
        }
    }
    if (g_carrying && Keys::pressed(VK_BACK))
    {
        putBack();
    }
}
