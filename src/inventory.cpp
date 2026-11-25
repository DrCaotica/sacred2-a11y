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
#include <format>
#include <string>
#include <vector>

namespace
{
    enum Area { Backpack, Equipment, Buttons, AreaCount };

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

    bool g_open = false;
    Area g_area = Backpack;
    int g_col = 0;
    int g_row = 0;
    int g_slot = 0;

    // The tooltip to say once the game shows it for the cell the pointer was moved to.
    Tooltip::Watch g_watch;
    std::string g_tipPrefix;     // said before the tooltip (the slot's name)
    std::string g_tipSuffix;     // said after its first line (the quantity)
    std::string g_lastName;      // the last item whose tooltip was said (the one a click picks up)

    Rml::ElementDocument* visibleDocument(const char* title) { return Rmlx::visibleDocument(title); }

    // The backpack, or another grid of the same kind (background-grid and inventory-container): a trader's goods
    // (trader_items), the player chest the carrier slave brings (ingame_PlayerChest).
    Rml::ElementDocument* otherGrid()
    {
        Rml::ElementDocument* d = visibleDocument("trader_items");
        return d ? d : visibleDocument("ingame_PlayerChest");
    }

    Rml::ElementDocument* inventoryDocument()
    {
        Rml::ElementDocument* d = visibleDocument("ingame_Inventory");
        return d ? d : otherGrid();
    }

    // At a trader or the chest: the grid is not the backpack and there is no equipment.
    bool atTrader() { return !visibleDocument("ingame_Inventory") && otherGrid() != nullptr; }

    const char* gridName()
    {
        if (!atTrader())
        {
            return Lang::tr("Rucksack", "Backpack");
        }
        return visibleDocument("trader_items") ? Lang::tr("Ware des Händlers", "Trader's goods") : Lang::tr("Spielertruhe", "Player chest");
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

    bool readGrid(Grid& g)
    {
        Rml::ElementDocument* doc = inventoryDocument();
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
        if (!first || first->GetOffsetHeight() <= 0)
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
        if (const Item* it = itemAt(g, g_col, g_row))
        {
            it->el->ScrollIntoView(false);   // a trader's goods scroll
            Mouse::moveToElement(it->el);
            waitForTip({}, quantityOf(*it));
            return;
        }
        Mouse::moveToUi(g.x + (g_col + 0.5f) * g.cell, g.y + (g_row + 0.5f) * g.cell);
        g_watch.stop();
        Speech::say(std::format("{}, {}", Lang::tr("leer", "empty"), cellName(g_col, g_row)), true, "item");
    }

    void moveInBackpack(int dc, int dr)
    {
        Grid g;
        if (!readGrid(g))
        {
            return;
        }
        const Item* from = itemAt(g, g_col, g_row);
        int c = g_col;
        int r = g_row;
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
        g_col = c;
        g_row = r;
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
        if (Rml::ElementDocument* doc = inventoryDocument())
        {
            collectSlots(doc->GetElementById("inventory-equip-panel"), out);
        }
        if (atTrader())
        {
            return out;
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

    void sayArea()
    {
        static const char* de[] = {"Rucksack", "Ausrüstung", "Filter und Knöpfe"};
        static const char* en[] = {"Backpack", "Equipment", "Filters and buttons"};
        Speech::say(g_area == Backpack ? gridName() : Lang::german() ? de[g_area] : en[g_area], true, "area");
        if (g_area == Backpack)
        {
            Grid g;
            if (readGrid(g))
            {
                g_col = std::clamp(g_col, 0, g.cols - 1);
                g_row = std::clamp(g_row, 0, g.rows - 1);
                Speech::say(countText(g.items.size()), false, "area");
                sayCell(g);
            }
        }
        else if (g_area == Equipment)
        {
            saySlot();
        }
    }

    void opened()
    {
        g_area = Backpack;
        g_col = 0;
        g_row = 0;
        g_slot = 0;
        Grid g;
        if (readGrid(g))
        {
            LOG("Inventory: grid {}x{} cell {:.1f} at {:.0f},{:.0f}, {} items", g.cols, g.rows, g.cell, g.x, g.y, g.items.size());
            Speech::say(std::format("{}, {}", gridName(), countText(g.items.size())), false, "area");
            sayCell(g);
        }
    }

    // A click picks the item under the pointer up (it then hangs at the pointer, in mouse_Inventory.rml), the next
    // click puts it down. Enter clicks; what the game did is said from what hangs at the pointer, so J and the real
    // mouse are followed as well. Backspace takes a carried item back to where it came from.
    bool g_carrying = false;
    std::string g_carriedName;
    Area g_fromArea = Backpack;
    int g_fromCol = 0;
    int g_fromRow = 0;
    int g_fromSlot = 0;
    int g_backFrames = 0;        // frames until the put-back click (the pointer has to arrive first)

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
            g_fromCol = g_col;
            g_fromRow = g_row;
            g_fromSlot = g_slot;
            g_watch.stop();
            LOG("Inventory: carrying '{}'", g_carriedName);
            Speech::say(std::format("{}: {}", Lang::tr("Aufgenommen", "Taken"), g_carriedName), true, "item");
        }
        else
        {
            LOG("Inventory: put down '{}'", g_carriedName);
            Speech::say(std::format("{}: {}", Lang::tr("Abgelegt", "Put down"), g_carriedName), true, "item");
        }
    }

    void putBack()
    {
        g_area = g_fromArea;
        g_col = g_fromCol;
        g_row = g_fromRow;
        g_slot = g_fromSlot;
        Grid g;
        if (g_area == Backpack && readGrid(g))
        {
            Mouse::moveToUi(g.x + (g_col + 0.5f) * g.cell, g.y + (g_row + 0.5f) * g.cell);
        }
        else if (g_area == Equipment)
        {
            const std::vector<Slot> all = slots();
            if (g_slot >= 0 && g_slot < static_cast<int>(all.size()))
            {
                Mouse::moveToElement(all[static_cast<size_t>(g_slot)].el);
            }
        }
        g_backFrames = 3;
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
    if (g_area == Backpack)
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
    // The trader's tabs switch between his goods and the backpack: a new grid, said like a new window.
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
        g_backFrames = 0;
        return;
    }
    watchTip();
    watchCarrying();
    if (g_backFrames > 0 && --g_backFrames == 0)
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
        g_area = static_cast<Area>(((g_area + step) % AreaCount + AreaCount) % AreaCount);
        if (g_area == Equipment && atTrader())
        {
            g_area = static_cast<Area>(((g_area + step) % AreaCount + AreaCount) % AreaCount);   // a trader has none
        }
        sayArea();
        return;
    }
    if (Keys::ctrl() || g_area == Buttons)
    {
        return;
    }
    if (g_area == Backpack)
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
                g_col = Keys::pressed(VK_HOME) ? 0 : g.cols - 1;
                g_row = Keys::pressed(VK_HOME) ? 0 : g.rows - 1;
                sayCell(g);
            }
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
    if (Keys::pressed(VK_RETURN))
    {
        Mouse::click(0);
        LOG("Inventory: click ({})", g_area == Backpack ? cellName(g_col, g_row) : std::to_string(g_slot));
    }
    else if (g_carrying && Keys::pressed(VK_BACK))
    {
        putBack();
    }
}
