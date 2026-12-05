#include "inventory.h"
#include "smith.h"
#include "combomaster.h"
#include "horsetrader.h"
#include "bindings.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "mouse.h"
#include "pad.h"
#include "rml.h"
#include "speech.h"
#include "tooltip.h"
#include "util.h"
#include "weapons.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    enum Area { Backpack, Equipment, Trader, Forge, Runes, Horses, Buttons, AreaCount };   // Forge: the blacksmith (smith.cpp); Runes: the combo master's rune exchange (combomaster.cpp); Horses: the horse trader (horsetrader.cpp)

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
        bool button = false;   // the button of a relic set (Enter chooses the set)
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
        return t.empty() ? std::string(Lang::tr("Händler", "Merchant")) : t;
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
            return Lang::format(Lang::tr("{}, Ware", "{}, goods"), traderName());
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

    // ---- Comparing ------------------------------------------------------------------------------------------
    //
    // The left Alt key is the game's switch for comparing: every press turns it on or off, in the world as well, and
    // it stays as it is when the backpack closes (the right Alt key does nothing; a new start of the game begins
    // with it off). While it is on, an item of the backpack or of a trader's goods that has an equipped
    // counterpart gets a second items_Tooltip document beside its own: the equipped item's tooltip, with its
    // prompts hidden. The line "Vergleichen" in a tooltip does not tell whether there is a counterpart: a shield has
    // it with no shield equipped, and so has the weapon in a weapon slot that is not the active one; neither is
    // compared. The second tooltip follows a press at once or only when the pointer comes onto the item anew, so
    // after a press the pointer is taken off the item and put back.
    //
    // What the switch is at shows only on an item with a counterpart, so the presses are counted, and what is seen
    // in the backpack or in a trader's goods corrects the count. The equipment is left out of that: a press on a
    // weapon slot can show a second tooltip for a moment whatever the switch is at.
    bool g_compare = false;
    constexpr int kRunDelay = 7;            // frames: surely before the game saw the key
    int g_equippedRun[kRunDelay + 1] = {};  // frames in a row the second tooltip stood, now and the frames before
    bool g_tipForSwitch = false;            // the tooltip waited for is only looked at for the switch, not said
    int g_switchFrames = 0;                 // after a press: frames until the pointer is back on the item
    bool g_comparedAtPress = false;         // the item had the second tooltip before the key was pressed
    int g_equippedFrames = 0;               // after a tooltip: frames left for the equipped item's tooltip to show
    bool g_equippedAnnounce = false;        // say what the switch is at with it
    std::string g_equippedLast;
    int g_equippedStable = 0;

    // The pointer moves on, or the window closed.
    void cancelCompare()
    {
        g_tipForSwitch = false;
        g_switchFrames = 0;
        g_equippedFrames = 0;
        std::fill(std::begin(g_equippedRun), std::end(g_equippedRun), 0);
    }

    bool shows(Rml::ElementDocument* d, const char* id)
    {
        Rml::Element* e = d ? d->GetElementById(id) : nullptr;
        return e && e->IsVisible(true);
    }

    struct Tips
    {
        Rml::ElementDocument* own = nullptr;        // the item under the pointer
        Rml::ElementDocument* equipped = nullptr;   // its equipped counterpart, while comparing
    };

    Tips tips()
    {
        Tips t;
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("items_Tooltip"))
        {
            if (!shows(d, "tooltip-panel"))
            {
                continue;
            }
            if (!t.own)
            {
                t.own = d;
            }
            else if (!t.equipped)
            {
                t.equipped = d;
            }
        }
        // The equipped item's is the one without prompts.
        if (t.equipped && !shows(t.own, "input-prompts-panel") && shows(t.equipped, "input-prompts-panel"))
        {
            std::swap(t.own, t.equipped);
        }
        return t;
    }

    std::string switchText()
    {
        std::string word = Rmlx::translate("3670332394");   // "Vergleichen"
        if (word.empty())
        {
            word = Lang::tr("Vergleichen", "Compare");
        }
        return Lang::format(g_compare ? Lang::tr("{} an", "{} on") : Lang::tr("{} aus", "{} off"), word);
    }

    // After an item's tooltip: the equipped item's tooltip, once it stands.
    void watchEquipped()
    {
        if (g_equippedFrames <= 0)
        {
            return;
        }
        --g_equippedFrames;
        const Tips t = tips();
        const std::string text = t.equipped ? Tooltip::join(Tooltip::lines(t.equipped, false)) : std::string();
        g_equippedStable = (!text.empty() && text == g_equippedLast) ? g_equippedStable + 1 : 0;
        g_equippedLast = text;
        if (g_equippedStable >= 2)
        {
            g_equippedFrames = 0;
            g_compare = true;   // seen
            const std::string said = Lang::format(Lang::tr("Angelegt: {}", "Equipped: {}"), text);
            if (g_equippedAnnounce)
            {
                Speech::say(std::format("{}. {}", switchText(), said), true, "compare");
            }
            else
            {
                Speech::say(said, false, "compare");   // after the item's own tooltip
            }
            return;
        }
        // Without the line "Vergleichen" there is never a second tooltip; with it, it had its time.
        if (g_equippedFrames > 0 && shows(t.own, "compare-item-line"))
        {
            return;
        }
        g_equippedFrames = 0;
        if (!g_equippedAnnounce)
        {
            return;
        }
        if (g_comparedAtPress)
        {
            g_compare = false;   // seen: this item was compared before the press
        }
        std::string said = switchText();
        if (g_compare && t.own)
        {
            said += std::format(", {}", Lang::tr("kein Vergleich für diesen Gegenstand", "no comparison for this item"));
        }
        LOG("Inventory: compare {}, no second tooltip", g_compare ? "on" : "off");
        Speech::say(said, true, "compare");
    }

    // ---- With the gamepad -------------------------------------------------------------------------------------
    //
    // Driven by the gamepad the game has a selection of its own in these windows (the D-pad moves it) and shows the
    // tooltip of what is selected. The mod sends no mouse events then (see Mouse) and has no cursor of its own: it
    // says the game's tooltip whenever it changes.
    //
    // Measured on 29.11.2026 with the test pad: the game marks what its selection is on with the pseudo class
    // :hover: an item (div.inventory-item), an equipment slot (div.equipment-slot), a weapon slot of the HUD
    // (button#slot-N.hudSlot), a potion slot (button#slot-l-N.potionSlot), an orb set's button, a button below the
    // backpack. While an item is carried (Cross held) the selection goes through the backpack cell by cell
    // (div#cell-ROW-COL.background-grid-cell-no-hover-feedback) and jumps to the slots that take the item (class
    // "usable"). A cell of the plain class background-grid-cell can keep a stale :hover: it is not looked at.
    // padFollow says the place with its tooltip; without a marked element it says the tooltip alone, as before.
    std::string g_padLast;      // the tooltip in the last frame
    std::string g_padSaid;      // the tooltip last said ("": none shown)
    int g_padStable = 0;
    std::string g_padRepeat;    // the whole announcement, for "say again"
    std::string g_padKey;       // the selected element in the last frame
    int g_padSelFrames = 0;     // frames it has been selected
    std::string g_padTipBefore; // the tooltip when the selection moved (it stands a moment longer)
    std::string g_padSaidKey;   // element and tooltip last said
    std::string g_padArea;      // the area last said
    int g_padQuiet = 0;         // frames in which the next announcement does not interrupt ("Angelegt: ...")

    void padFollow();
    void padReset()
    {
        g_padSaid.clear();
        g_padLast.clear();
        g_padStable = 0;
        g_padRepeat.clear();
        g_padKey.clear();
        g_padSelFrames = 0;
        g_padSaidKey.clear();
        g_padArea.clear();
        g_padQuiet = 0;
    }

    // ---- The tooltip ------------------------------------------------------------------------------------------

    // A weapon slot with two items (weapon and shield) shows two items_Tooltip documents. Both names come first
    // ("Turmschild und Stahlverstärktes Beil"), then the first item's lines, "dazu <name>" and the second's.
    void addSecondItem(std::vector<std::string>& lines, const std::vector<std::string>& second)
    {
        if (lines.empty() || second.empty() || second.front().empty())
        {
            return;
        }
        lines.front() = Lang::format(Lang::tr("{} und {}", "{} and {}"), lines.front(), second.front());
        lines.push_back(Lang::format(Lang::tr("dazu {}", "and {}"), second.front()));
        lines.insert(lines.end(), second.begin() + 1, second.end());
    }

    // The tooltip of a weapon slot's second item: the items_Tooltip besides the one Tooltip::Watch reads.
    std::vector<std::string> secondTooltip()
    {
        Rml::ElementDocument* first = visibleDocument("items_Tooltip");
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("items_Tooltip"))
        {
            if (d != first)
            {
                std::vector<std::string> l = Tooltip::lines(d, false);
                if (!l.empty())
                {
                    return l;
                }
            }
        }
        return {};
    }

    bool g_tipSecond = false;   // the tooltip waited for is a weapon slot's: a second item may be there

    void waitForTip(const std::string& prefix, const std::string& suffix, bool weaponSlot = false)
    {
        cancelCompare();
        g_tipPrefix = prefix;
        g_tipSuffix = suffix;
        g_tipSecond = weaponSlot;
        g_watch.start({"items_Tooltip"}, [](std::vector<std::string>& lines) {
            if (g_tipSecond)
            {
                addSecondItem(lines, secondTooltip());
            }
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
        const bool forSwitch = g_tipForSwitch;
        g_tipForSwitch = false;
        if (t.empty())
        {
            LOG("Inventory: no tooltip appeared");
            Speech::say(forSwitch ? switchText() : g_tipPrefix.empty() ? Lang::tr("Kein Tooltip", "No tooltip") : g_tipPrefix,
                true, forSwitch ? "compare" : "item");
            return;
        }
        if (!g_watch.lastLines().empty())
        {
            g_lastName = g_watch.lastLines().front();
        }
        if (!forSwitch)
        {
            Speech::say(t, true, "item");
        }
        if (g_area != Equipment)   // equipped items are not compared
        {
            g_equippedFrames = 30;
            g_equippedAnnounce = forSwitch;
            g_equippedLast.clear();
            g_equippedStable = 0;
        }
    }

    // Without a marked element: the game's tooltip whenever it changes.
    void padFollowTooltip()
    {
        const std::vector<std::string> lines = Tooltip::lines("items_Tooltip");
        const std::string t = Tooltip::join(lines);
        g_padStable = t == g_padLast ? g_padStable + 1 : 0;
        g_padLast = t;
        // A tooltip that stands; none for a while (between two items it is gone for a moment).
        if (t == g_padSaid || g_padStable != (t.empty() ? 20 : 2))
        {
            return;
        }
        g_padSaid = t;
        g_padSaidKey.clear();
        if (t.empty())
        {
            g_padRepeat = Lang::tr("leer", "empty");
            Speech::say(g_padRepeat, true, "item");
            return;
        }
        g_lastName = lines.front();
        g_padRepeat = t;
        Speech::say(t, true, "item");
        g_equippedFrames = 30;      // the equipped counterpart when the game compares
        g_equippedAnnounce = false;
        g_equippedLast.clear();
        g_equippedStable = 0;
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

    std::string quantityOf(Rml::Element* item)
    {
        for (int i = 0; i < item->GetNumChildren(false); ++i)
        {
            Rml::Element* c = item->GetChild(i);
            if (c && c->IsClassSet("item-quantity"))
            {
                const std::string n = Rmlx::text(c);
                if (!n.empty() && n != "1")
                {
                    return Lang::format(Lang::plural(std::atoll(n.c_str()), "{} Stück", "{} piece", "{} Stück", "{} pieces"), n);
                }
            }
        }
        return {};
    }

    std::string quantityOf(const Item& it) { return quantityOf(it.el); }

    // ---- With the gamepad: the way through a grid ----------------------------------------------------------------
    //
    // The game's own step takes the element whose middle is nearest in the direction pressed. Among items of
    // different sizes that is not to be foreseen and does not lead back: left and then right often ends on another
    // item (measured on 29.11.2026: 24 of 110 steps). The mod chooses instead (PadNav puts it into the game's
    // selection): it keeps a cursor cell inside the selected item and goes along that cell's row or column to the
    // next item, over empty cells. The way back along the same row or column ends where it began.
    Rml::Element* g_navItem = nullptr;   // the item the cursor cell belongs to
    Cell g_navCell;
    // The last step, for the way straight back (pointers are compared only, never used).
    Rml::Element* g_navBackFrom = nullptr;
    Rml::Element* g_navBackTo = nullptr;
    Cell g_navBackCell;
    int g_navBackDx = 0;
    int g_navBackDy = 0;

    Area areaOfItem(Rml::Element* item, bool& known)
    {
        Rml::ElementDocument* doc = item->GetOwnerDocument();
        known = doc && (doc == traderDocument() || doc == inventoryDocument());
        return doc && doc == traderDocument() ? Trader : Backpack;
    }

    std::string cellName(int col, int row)
    {
        return Lang::format(Lang::tr("Zeile {}, Spalte {}", "row {}, column {}"), row + 1, col + 1);
    }

    // A trader's goods shrink when the last row is bought: keep the cursor inside the grid (an empty grid keeps 0, 0).
    void clampCell(const Grid& g)
    {
        Cell& at = cell();
        at.col = std::max(0, std::min(at.col, g.cols - 1));
        at.row = std::max(0, std::min(at.row, g.rows - 1));
    }

    void sayCell(const Grid& g)
    {
        clampCell(g);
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
        cancelCompare();
        Speech::say(std::format("{}, {}", Lang::tr("leer", "empty"), cellName(at.col, at.row)), true, "item");
    }

    void moveInBackpack(int dc, int dr)
    {
        Grid g;
        if (!readGrid(g))
        {
            return;
        }
        clampCell(g);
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
            {"Wings", L10N("Flügel", "Wings")},
            {"Helmet", L10N("Helm", "Head")},
            {"Shoulder", L10N("Schulterrüstung", "Shoulders")},
            {"Arm", L10N("Armpanzer", "Arms")},
            {"Hand", L10N("Handschuhe", "Gloves")},
            {"Chest", L10N("Brustrüstung", "Chest")},
            {"Belt", L10N("Gürtel", "Belt")},
            {"Leg", L10N("Beinrüstung", "Legs")},
            {"Boot", L10N("Stiefel", "Boots")},
            {"Ring1", L10N("Ring 1", "Ring 1")},
            {"Ring2", L10N("Ring 2", "Ring 2")},
            {"Amulet1", L10N("Amulett", "Amulet")},
            {"Amulet2", L10N("Amulett 2", "Amulet 2")},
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
                return Lang::format(Lang::tr("Reliquien-Satz {}, Platz {}", "Relic set {}, slot {}"), (n - 1) / 3 + 1,
                    (n - 1) % 3 + 1);
            }
        }
        return key;
    }

    // ---- The relics ----------------------------------------------------------------------------------------
    //
    // Relics lie in the "orb" below the amulets: four sets of three slots (#Equip-Slot-Orb1 - 12), before each set
    // its button (div#orb-preset-N.orb-preset-selector-button; :selected on the chosen one). Only the chosen set
    // protects; its slots have the class panel-1-1-orb, the others panel-1-1-orb-inactive.
    bool isRelicSlot(Rml::Element* e)
    {
        return e->GetId().starts_with("Equip-Slot-Orb");
    }

    // A slot's name as it is said: a relic slot with what its set is ("Reliquien-Satz 2, Platz 1, nicht aktiv").
    std::string slotLabel(Rml::Element* e)
    {
        std::string name = slotName(e->GetId());
        if (isRelicSlot(e))
        {
            name += e->IsClassSet("panel-1-1-orb-inactive") ? Lang::tr(", nicht aktiv", ", not active") : Lang::tr(", aktiv", ", active");
        }
        return name;
    }

    // The button of a relic set: "Reliquien-Satz 2, Schaltfläche, aktiv".
    std::string relicSetLabel(Rml::Element* e)
    {
        const std::string& id = e->GetId();
        return std::format("{}, {}, {}", Lang::format(Lang::tr("Reliquien-Satz {}", "Relic set {}"), id.empty() ? 0 : id.back() - '0'),
            Lang::tr("Schaltfläche", "button"),
            e->IsPseudoClassSet("selected") ? Lang::tr("aktiv", "active") : Lang::tr("nicht aktiv", "not active"));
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
            s.name = slotLabel(e);
            for (int i = 0; i < e->GetNumChildren(false); ++i)
            {
                Rml::Element* c = e->GetChild(i);
                s.filled |= c && c->IsClassSet("equip-item-icon");
            }
            out.push_back(s);
            return;
        }
        if (e->IsClassSet("orb-preset-selector-button"))
        {
            Slot s;
            s.el = e;
            s.name = relicSetLabel(e);
            s.button = true;
            out.push_back(s);
            return;
        }
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            collectSlots(e->GetChild(i), out);
        }
    }

    // A weapon slot of the HUD's left bar. `withKey`: with its key (not for the gamepad).
    Slot weaponSlot(Rml::Element* b, int k, bool withKey)
    {
        Slot s;
        s.el = b;
        s.name = Lang::format(Lang::tr("Waffenplatz {}", "Weapon slot {}"), k + 1);
        const std::string key = withKey ? Bindings::keyOf(std::format("binding_weapon_{}", k + 1)) : std::string();
        if (!key.empty())
        {
            s.name += ", " + Lang::format(Lang::tr("Taste {}", "key {}"), key);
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
            s.filled |= c && (c->IsClassSet("icon-item") || c->IsClassSet("icon-item-square"));
        }
        return s;
    }

    std::vector<Slot> slots(bool withKey = true)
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
                out.push_back(weaponSlot(b, k, withKey));
            }
        }
        return out;
    }

    bool carrying();
    int numberAtEnd(const std::string& id);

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
        const std::string pos = Lang::format(Lang::tr("{} von {}", "{} of {}"), g_slot + 1, all.size());
        // While an item is carried the game shows no tooltip but marks the slots that take it ("usable") and those
        // that do not ("unusable"; measured 4.12.2026: a shield does not go beside a two-handed weapon, a two-handed
        // weapon not into a slot with weapon and shield).
        if (carrying() && !s.button)
        {
            g_watch.stop();
            cancelCompare();
            std::string text = s.name;
            if (s.el->IsClassSet("usable"))
            {
                text += Lang::tr(", passt", ", fits");
            }
            else if (s.el->IsClassSet("unusable"))
            {
                text += Lang::tr(", passt nicht", ", does not fit");
            }
            if (s.el->IsClassSet("hudSlot"))
            {
                text += std::format(", {}", Weapons::contents(numberAtEnd(s.el->GetId())));
            }
            else
            {
                text += s.filled ? Lang::tr(", belegt", ", taken") : Lang::tr(", leer", ", empty");
            }
            Speech::say(std::format("{}, {}", text, pos), true, "item");
            return;
        }
        if (s.filled)
        {
            waitForTip(s.name, pos, s.el->IsClassSet("hudSlot"));
        }
        else
        {
            g_watch.stop();
            cancelCompare();
            Speech::say(s.button ? std::format("{}, {}", s.name, pos)
                                 : std::format("{}, {}, {}", s.name, Lang::tr("leer", "empty"), pos), true, "item");
        }
    }

    // The item the mod's cursor is on, null on an empty cell or slot.
    Rml::Element* currentItem()
    {
        if (g_area == Backpack || g_area == Trader)
        {
            Grid g;
            if (!readGrid(g))
            {
                return nullptr;
            }
            const Cell& at = cell();
            const Item* it = itemAt(g, at.col, at.row);
            return it ? it->el : nullptr;
        }
        if (g_area == Equipment)
        {
            const std::vector<Slot> all = slots();
            if (g_slot >= 0 && g_slot < static_cast<int>(all.size()) && all[static_cast<size_t>(g_slot)].filled)
            {
                return all[static_cast<size_t>(g_slot)].el;
            }
        }
        return nullptr;
    }

    std::string countText(size_t n)
    {
        return Lang::format(Lang::plural(static_cast<long long>(n), "{} Gegenstand", "{} item", "{} Gegenstände", "{} items"), n);
    }

    // ---- Areas -------------------------------------------------------------------------------------------------

    bool available(Area a)
    {
        switch (a)
        {
        case Equipment: return hasEquipment();
        case Trader: return traderDocument() != nullptr;
        case Forge: return Smith::active();
        case Runes: return Combomaster::active();
        case Horses: return Horsetrader::active();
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
                clampCell(g);
                Speech::say(countText(g.items.size()), false, "area");
                sayCell(g);
            }
        }
        else if (g_area == Equipment)
        {
            Speech::say(Lang::tr("Ausrüstung", "Equipment"), true, "area");
            saySlot();
        }
        else if (g_area == Forge)
        {
            g_watch.stop();
            Smith::enter();
        }
        else if (g_area == Runes)
        {
            g_watch.stop();
            Combomaster::enter();
        }
        else if (g_area == Horses)
        {
            g_watch.stop();
            Horsetrader::enter();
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
            padReset();
            g_padArea = gridName(Backpack);   // just said
            g_padQuiet = 30;
            if (World::inputDevice() != 1)   // with the gamepad the game's own selection is followed (padFollow)
            {
                sayCell(g);
            }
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
    // Enter while carrying onto a filled slot that takes the item: the game swaps them. With the same picture the
    // carried picture does not change, so this counts down and then says the swap; the name of the item now
    // carried is not known then (never learnt as a weapon name).
    int g_swapCheckFrames = 0;
    bool g_carriedNameKnown = true;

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

    // The first picture (an "src") in an element or below it.
    std::string firstPicture(Rml::Element* e)
    {
        if (!e || Rmlx::isTextNode(e))
        {
            return {};
        }
        if (std::string src = Rmlx::attr(e, "src"); !src.empty())
        {
            return src;
        }
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            if (std::string src = firstPicture(e->GetChild(i)); !src.empty())
            {
                return src;
            }
        }
        return {};
    }

    // The picture of the carried item.
    std::string carriedPicture()
    {
        Rml::ElementDocument* d = visibleDocument("mouse_Inventory");
        return firstPicture(d ? d->GetElementById("mouse-item") : nullptr);
    }

    // The names of the items whose tooltips were seen, by picture: an item that comes to the pointer in a swap shows
    // no tooltip.
    std::vector<std::pair<std::string, std::string>> g_seenNames;

    void rememberTooltipNames()
    {
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("items_Tooltip"))
        {
            Rml::Element* icon = d->GetElementById("tooltip-item-icon");
            const std::string picture = icon ? Rmlx::attr(icon, "src") : std::string();
            if (picture.empty())
            {
                continue;
            }
            const std::vector<std::string> lines = Tooltip::lines(d, false);
            if (lines.empty() || lines.front().empty())
            {
                continue;
            }
            auto it = std::find_if(g_seenNames.begin(), g_seenNames.end(), [&](const auto& n) { return n.first == picture; });
            if (it == g_seenNames.end())
            {
                g_seenNames.emplace_back(picture, lines.front());
            }
            else
            {
                it->second = lines.front();
            }
        }
    }

    std::string nameOfPicture(const std::string& picture)
    {
        for (const auto& n : g_seenNames)
        {
            if (n.first == picture)
            {
                return n.second;
            }
        }
        std::string name = Weapons::nameOf(picture);
        return name.empty() ? std::string(Lang::tr("ein anderer Gegenstand", "another item")) : name;
    }

    // ---- With the gamepad: the game's selection ---------------------------------------------------------------

    enum class PadKind { None, Item, Slot, Weapon, Potion, Orb, Button, Cell };

    struct PadSel
    {
        PadKind kind = PadKind::None;
        Rml::Element* el = nullptr;
        Rml::ElementDocument* doc = nullptr;
    };

    PadKind padKindOf(Rml::Element* e, bool carried, bool window)
    {
        if (e->IsClassSet("inventory-item")) return PadKind::Item;
        if (e->IsClassSet("equipment-slot")) return PadKind::Slot;
        if (e->IsClassSet("orb-preset-selector-button")) return PadKind::Orb;
        if (e->IsClassSet("background-grid-cell-no-hover-feedback")) return carried ? PadKind::Cell : PadKind::None;
        if (e->IsClassSet("potionSlot")) return PadKind::Potion;
        if (e->IsClassSet("hudSlot") && !e->IsClassSet("hudSlotCA")) return PadKind::Weapon;
        const std::string& tag = e->GetTagName();
        if (window && (tag == "button" || tag == "tab")) return PadKind::Button;
        return PadKind::None;
    }

    bool findSelected(Rml::Element* e, bool carried, bool window, PadSel& out)
    {
        if (!e || Rmlx::isTextNode(e) || !e->IsVisible(false))
        {
            return false;
        }
        if (e->IsPseudoClassSet("hover"))
        {
            const PadKind k = padKindOf(e, carried, window);
            if (k != PadKind::None)
            {
                out.kind = k;
                out.el = e;
                return true;
            }
        }
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            if (findSelected(e->GetChild(i), carried, window, out))
            {
                return true;
            }
        }
        return false;
    }

    PadSel padSelection(bool carried)
    {
        PadSel sel;
        std::vector<std::pair<Rml::ElementDocument*, bool>> docs;
        docs.emplace_back(visibleDocument("ingame_Inventory"), true);
        docs.emplace_back(otherGrid(), true);
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_taskBarActionSlots"))
        {
            docs.emplace_back(d, false);
        }
        docs.emplace_back(visibleDocument("hud_taskBarCenter"), false);
        for (const auto& [d, window] : docs)
        {
            if (d && findSelected(d, carried, window, sel))
            {
                sel.doc = d;
                break;
            }
        }
        return sel;
    }

    bool hasIcon(Rml::Element* e, const char* cls, const char* cls2 = nullptr)
    {
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            Rml::Element* c = e->GetChild(i);
            if (c && !c->IsClassSet("stack-empty") && (c->IsClassSet(cls) || (cls2 && c->IsClassSet(cls2))))
            {
                return true;
            }
        }
        return false;
    }

    // The number at the end of an id ("slot-l-3" -> 3), -1 without one.
    int numberAtEnd(const std::string& id)
    {
        size_t at = id.size();
        while (at > 0 && id[at - 1] >= '0' && id[at - 1] <= '9')
        {
            --at;
        }
        return at == id.size() ? -1 : std::atoi(id.c_str() + at);
    }

    std::string gridNameOf(Rml::ElementDocument* d)
    {
        if (d == visibleDocument("ingame_Inventory"))
        {
            return Lang::tr("Rucksack", "Backpack");
        }
        if (d == visibleDocument("trader_items"))
        {
            return Lang::format(Lang::tr("{}, Ware", "{}, goods"), traderName());
        }
        return Lang::tr("Spielertruhe", "Player chest");
    }

    // Equipping with the gamepad (Cross on an item of the backpack) shows nowhere but in the slots: what they hold
    // is watched, and a slot that got something else is said ("Angelegt: Armschienen, Arme").
    std::vector<std::pair<std::string, std::string>> g_padWorn;   // slot id, its pictures
    bool g_padWornKnown = false;
    std::string g_padCrossName;
    int g_padCrossFrames = 0;
    Rml::Element* g_padCrossItem = nullptr;   // the backpack item Cross was pressed on (compared, never used)
    std::string g_padCrossPicture;
    Rml::Vector2f g_padCrossAt;

    // The picture of an item of a grid.
    std::string itemPicture(Rml::Element* item)
    {
        for (int i = 0; i < item->GetNumChildren(false); ++i)
        {
            Rml::Element* c = item->GetChild(i);
            if (c && c->IsClassSet("item-icon"))
            {
                return Rmlx::attr(c, "src");
            }
        }
        return {};
    }

    std::string picturesOf(Rml::Element* slot)
    {
        std::string out;
        for (int i = 0; i < slot->GetNumChildren(false); ++i)
        {
            Rml::Element* c = slot->GetChild(i);
            if (c && !Rmlx::isTextNode(c))
            {
                out += Rmlx::attr(c, "src") + ";";
            }
        }
        return out.find_first_not_of(';') == std::string::npos ? std::string() : out;
    }

    void padWatchSlots(bool carried)
    {
        if (carried)
        {
            g_padCrossFrames = 0;
        }
        else if (World::inputDevice() == 1 ? Pad::pressedAlone(Pad::Cross)
                                             : Keys::pressed('N') && (g_area == Backpack || g_area == Trader))
        {
            // Cross on an item, or N (the right click: "Ausrüsten") with the keyboard.
            g_padCrossName = g_lastName;
            g_padCrossFrames = 90;
            const PadSel sel = World::inputDevice() == 1 ? padSelection(false) : PadSel{};
            g_padCrossItem = sel.kind == PadKind::Item ? sel.el : World::inputDevice() == 1 ? nullptr : currentItem();
            g_padCrossPicture = g_padCrossItem ? itemPicture(g_padCrossItem) : std::string();
            g_padCrossAt = g_padCrossItem ? g_padCrossItem->GetAbsoluteOffset(Rml::BoxArea::Border) : Rml::Vector2f();
        }
        else if (g_padCrossFrames > 0)
        {
            --g_padCrossFrames;
        }
        std::vector<std::pair<std::string, std::string>> now;
        const std::vector<Slot> all = slots(false);
        for (const Slot& s : all)
        {
            now.emplace_back(s.el->GetId(), picturesOf(s.el));
        }
        // A weapon slot that got an item: the weapon's name for the switch in the world (Weapons), where the gamepad
        // gets no tooltip. The name is the carried item's, or that of the item Cross was pressed on.
        bool slotChanged = false;
        for (size_t i = 0; g_padWornKnown && now.size() == g_padWorn.size() && i < now.size(); ++i)
        {
            if (now[i].first != g_padWorn[i].first || now[i].second == g_padWorn[i].second)
            {
                continue;
            }
            slotChanged = true;
            const std::string name = (carried || g_carrying) ? (g_carriedNameKnown ? g_carriedName : std::string())
                                     : g_padCrossFrames > 0 ? g_padCrossName : std::string();
            if (!all[i].el->IsClassSet("hudSlot") || name.empty())
            {
                continue;
            }
            const int k = numberAtEnd(now[i].first);
            std::vector<std::string> fresh;
            for (const std::string& p : Weapons::pictures(k))
            {
                if (g_padWorn[i].second.find(p + ";") == std::string::npos)
                {
                    fresh.push_back(p);
                }
            }
            if (fresh.size() == 1)
            {
                Weapons::learn(k, fresh.front(), name);
            }
        }
        // Cross swapped the item for an equipped one of the same picture: no slot looks different, but another
        // item (a new element) lies where the item was.
        if (g_padCrossFrames > 0 && g_padCrossFrames < 80 && !slotChanged && g_padCrossItem && !g_padCrossPicture.empty() && !carried)
        {
            const PadSel sel = padSelection(false);
            if (sel.kind == PadKind::Item && sel.el != g_padCrossItem &&
                sel.el->GetAbsoluteOffset(Rml::BoxArea::Border) == g_padCrossAt && !g_lastName.empty() && g_lastName != g_padCrossName)
            {
                int slot = -1;
                int found = 0;
                for (int k = 0; k < 5; ++k)
                {
                    const std::vector<std::string> p = Weapons::pictures(k);
                    if (std::find(p.begin(), p.end(), g_padCrossPicture) != p.end())
                    {
                        slot = k;
                        ++found;
                    }
                }
                if (found == 1)
                {
                    Weapons::learn(slot, g_padCrossPicture, g_padCrossName);
                }
                g_padCrossItem = nullptr;
            }
        }
        // A carried item put into a slot is said as put down already.
        if (g_padWornKnown && !carried && !g_carrying && now.size() == g_padWorn.size())
        {
            for (size_t i = 0; i < now.size(); ++i)
            {
                if (now[i].first != g_padWorn[i].first || now[i].second == g_padWorn[i].second)
                {
                    continue;
                }
                const std::string& slot = all[i].name;
                std::string text;
                if (now[i].second.empty())
                {
                    text = Lang::format(Lang::tr("{}: jetzt leer", "{}: empty now"), slot);
                }
                else if (g_padCrossFrames > 0 && !g_padCrossName.empty())
                {
                    text = Lang::format(Lang::tr("Angelegt: {}, {}", "Equipped: {}, {}"), g_padCrossName, slot);
                }
                else
                {
                    text = Lang::format(Lang::tr("Angelegt: {}", "Equipped: {}"), slot);
                }
                // A weapon slot holds one or two items (weapon and shield): what it holds now.
                if (!now[i].second.empty() && all[i].el->IsClassSet("hudSlot"))
                {
                    text += ", " + Lang::format(Lang::tr("jetzt {}", "now {}"), Weapons::contents(numberAtEnd(now[i].first)));
                }
                LOG("Inventory: slot {} changed: {}", now[i].first, text);
                Speech::say(text, true, "item");
                g_padQuiet = 90;
                g_padCrossFrames = 0;
                break;
            }
        }
        g_padWorn = std::move(now);
        g_padWornKnown = true;
    }

    void padFollow()
    {
        g_watch.stop();
        g_switchFrames = 0;
        g_tipForSwitch = false;
        const bool carried = carrying();
        padWatchSlots(carried);
        if (g_padQuiet > 0)
        {
            --g_padQuiet;
        }
        // Picking up and putting down: the selection and the tooltips need some frames to settle.
        static bool carriedBefore = false;
        static int settle = 0;
        if (carried != carriedBefore)
        {
            carriedBefore = carried;
            settle = 10;
        }
        if (settle > 0)
        {
            --settle;
            g_padKey.clear();
            g_padSelFrames = 0;
            return;
        }
        const PadSel sel = padSelection(carried);
        if (sel.kind == PadKind::None && Horsetrader::padSelected())
        {
            // The game's selection is in the horse trader's window beside the backpack: horsetrader.cpp says it.
            g_padKey.clear();
            g_padSelFrames = 0;
            g_padSaidKey.clear();
            g_padArea = Lang::tr("Pferdehändler", "Horse trader");
            g_padSaid = g_padLast = Tooltip::join(Tooltip::lines("items_Tooltip"));
            return;
        }
        if (sel.kind == PadKind::None && (Combomaster::padSelected() || Smith::padSelected()))
        {
            // The game's selection is in the rune exchange or the blacksmith beside the backpack: their modules say it.
            g_padKey.clear();
            g_padSelFrames = 0;
            g_padSaidKey.clear();
            g_padArea = Smith::padSelected() ? Lang::tr("Schmied", "Blacksmith") : Lang::tr("Runentausch", "Rune exchange");
            g_padSaid = g_padLast = Tooltip::join(Tooltip::lines("items_Tooltip"));
            return;
        }
        if (sel.kind == PadKind::None)
        {
            g_padKey.clear();
            g_padSelFrames = 0;
            padFollowTooltip();
            return;
        }
        const Tips tp = tips();
        std::vector<std::string> lines = tp.own ? Tooltip::lines(tp.own) : std::vector<std::string>();
        std::string t = Tooltip::join(lines);
        const std::string key = std::format("{} {} {}", static_cast<int>(sel.kind), static_cast<const void*>(sel.el), sel.el->GetId());
        if (key != g_padKey)
        {
            g_padKey = key;
            g_padSelFrames = 0;
            g_padTipBefore = g_padLast;
        }
        else
        {
            ++g_padSelFrames;
        }
        g_padStable = t == g_padLast ? g_padStable + 1 : 0;
        g_padLast = t;

        // L3 is the game's switch for comparing (as the left Alt key): said with what it is at now. The second
        // tooltip comes or goes some frames later.
        static int compareIn = 0;
        if (Pad::pressedAlone(Pad::L3))
        {
            g_compare = !g_compare;
            g_comparedAtPress = tp.equipped != nullptr;
            cancelCompare();
            if (sel.kind == PadKind::Item && !carried)
            {
                compareIn = 12;
            }
            else
            {
                Speech::say(switchText(), true, "compare");   // nothing here shows what the switch is at
            }
        }
        else if (compareIn > 0 && --compareIn == 0)
        {
            g_equippedFrames = 30;
            g_equippedAnnounce = true;
            g_equippedLast.clear();
            g_equippedStable = 0;
        }

        // A direction that moved nothing: the selection is at the edge.
        static int moveFrames = 0;
        static std::string moveKey;
        if (Pad::pressedAlone(Pad::DpadLeft) || Pad::pressedAlone(Pad::DpadRight) || Pad::pressedAlone(Pad::DpadUp) ||
            Pad::pressedAlone(Pad::DpadDown))
        {
            // The game moves its selection in the frame of the press, or a few frames around it.
            moveFrames = g_padSelFrames > 4 ? 25 : 0;
            moveKey = key;
        }
        else if (moveFrames > 0 && key != moveKey)
        {
            moveFrames = 0;
        }
        else if (moveFrames > 0 && --moveFrames == 0)
        {
            Speech::say(Lang::tr("Rand", "Edge"), true, "item");
        }

        bool filled = false;
        switch (sel.kind)
        {
        case PadKind::Item: filled = true; break;
        case PadKind::Slot: filled = hasIcon(sel.el, "equip-item-icon"); break;
        case PadKind::Weapon: filled = hasIcon(sel.el, "icon-item", "icon-item-square"); break;
        case PadKind::Potion: filled = hasIcon(sel.el, "icon-item"); break;
        default: break;
        }
        if (g_padSelFrames < 2)
        {
            return;
        }
        if (filled)
        {
            // Its tooltip, once it stands; the one before stays a moment (two items of one kind have the same).
            const bool ready = !t.empty() && g_padStable >= 2 && (t != g_padTipBefore || g_padSelFrames >= 12);
            if (!ready && g_padSelFrames < 30)
            {
                return;
            }
            // Said with its tooltip already: the tooltip goes away while a button is held.
            if (t.empty() && g_padSaidKey.starts_with(key + "|"))
            {
                return;
            }
            if (!ready && t == g_padTipBefore)
            {
                lines.clear();
                t.clear();
            }
        }
        else
        {
            lines.clear();   // what still stands belongs to the place before
            t.clear();
        }
        // Cross on an orb set or a potion slot chooses it: said again with its new state.
        const std::string sayKey = std::format("{}|{}|{}|{}", key, t, carried, sel.el->IsPseudoClassSet("selected"));
        if (sayKey == g_padSaidKey)
        {
            return;
        }
        g_padSaidKey = sayKey;
        g_padSaid = g_padLast;   // for the way without a marked element

        const std::string empty = Lang::tr("leer", "empty");
        std::string area;
        std::string place;
        if (!lines.empty())
        {
            g_lastName = lines.front();
        }
        switch (sel.kind)
        {
        case PadKind::Item:
        {
            area = gridNameOf(sel.doc);
            const std::string n = quantityOf(sel.el);
            if (lines.empty())
            {
                lines.push_back(Lang::tr("Gegenstand", "Item"));
            }
            else if (!n.empty())
            {
                lines.insert(lines.begin() + 1, n);
            }
            Grid g;
            if (readGrid(g, sel.doc == traderDocument() ? Trader : Backpack))
            {
                for (const Item& it : g.items)
                {
                    if (it.el == sel.el)
                    {
                        lines.push_back(cellName(it.col, it.row));
                    }
                }
            }
            break;
        }
        case PadKind::Slot:
            area = Lang::tr("Ausrüstung", "Equipment");
            place = slotLabel(sel.el);
            break;
        case PadKind::Weapon:
        {
            area = Lang::tr("Waffenplätze", "Weapon slots");
            place = weaponSlot(sel.el, std::max(0, numberAtEnd(sel.el->GetId())), false).name;
            // A slot with two items (weapon and shield) shows both tooltips.
            if (filled && tp.equipped)
            {
                addSecondItem(lines, Tooltip::lines(tp.equipped, false));
            }
            // For the weapon switch in the world, where the gamepad gets no tooltip.
            if (filled && !lines.empty())
            {
                Weapons::learnFromTooltips(numberAtEnd(sel.el->GetId()));
            }
            break;
        }
        case PadKind::Potion:
        {
            area = Lang::tr("Trankplätze", "Potion slots");
            place = Lang::format(Lang::tr("Trankplatz {}", "Potion slot {}"), numberAtEnd(sel.el->GetId()) + 1);
            if (sel.el->IsPseudoClassSet("selected"))
            {
                place += Lang::tr(", gewählt", ", chosen");
            }
            for (int i = 0; filled && !lines.empty() && i < sel.el->GetNumChildren(false); ++i)
            {
                Rml::Element* c = sel.el->GetChild(i);
                const std::string n = c && c->IsClassSet("stack-count") ? Rmlx::text(c) : std::string();
                if (!n.empty())
                {
                    lines.insert(lines.begin() + 1,
                        Lang::format(Lang::plural(std::atoll(n.c_str()), "{} Stück", "{} piece", "{} Stück", "{} pieces"), n));
                    break;
                }
            }
            break;
        }
        case PadKind::Orb:
            area = Lang::tr("Ausrüstung", "Equipment");
            place = relicSetLabel(sel.el);
            lines.clear();
            break;
        case PadKind::Button:
        {
            area = Lang::tr("Filter und Knöpfe", "Filters and buttons");
            place = Menu::controlName(sel.el->GetId());
            if (place.empty())
            {
                place = Rmlx::text(sel.el);
            }
            if (place.empty())
            {
                place = sel.el->GetId();
            }
            place += std::format(", {}", sel.el->GetTagName() == "tab" ? Lang::tr("Filter", "filter") : Lang::tr("Schaltfläche", "button"));
            if (sel.el->IsPseudoClassSet("selected"))
            {
                place += Lang::tr(", gewählt", ", chosen");
            }
            if (sel.el->IsPseudoClassSet("disabled"))
            {
                place += Lang::tr(", nicht verfügbar", ", not available");
            }
            lines.clear();
            break;
        }
        case PadKind::Cell:
        {
            area = gridNameOf(sel.doc);
            int row = 0;
            int col = 0;
            if (std::sscanf(sel.el->GetId().c_str(), "cell-%d-%d", &row, &col) != 2)
            {
                return;
            }
            place = cellName(col, row);
            Grid g;
            const bool taken = readGrid(g, sel.doc == traderDocument() ? Trader : Backpack) && itemAt(g, col, row);
            Rml::Element* over = sel.doc->GetElementById("highlight-overlay");
            if (over && over->GetClassNames().find("negative") != std::string::npos)
            {
                place += Lang::tr(", passt nicht", ", does not fit");
            }
            else
            {
                place += taken ? Lang::tr(", belegt", ", taken") : Lang::tr(", frei", ", free");
            }
            lines.clear();
            break;
        }
        default:
            break;
        }
        if (sel.kind == PadKind::Slot || sel.kind == PadKind::Weapon || sel.kind == PadKind::Potion)
        {
            if (carried && sel.el->IsClassSet("usable"))
            {
                place += Lang::tr(", passt", ", fits");
            }
            if (lines.empty())
            {
                lines.push_back(empty);
            }
        }
        if (!place.empty())
        {
            lines.insert(lines.begin(), place);
        }
        const std::string text = Tooltip::join(lines);
        g_padRepeat = text;
        bool interrupt = g_padQuiet == 0;
        if (area != g_padArea)
        {
            g_padArea = area;
            Speech::say(area, interrupt, "area");
            interrupt = false;
        }
        Speech::say(text, interrupt, "item");
        cancelCompare();
        if (sel.kind == PadKind::Item && !carried)
        {
            g_equippedFrames = 30;      // the equipped counterpart when the game compares
            g_equippedAnnounce = false;
            g_equippedLast.clear();
            g_equippedStable = 0;
        }
    }

    std::string g_carriedPicture;

    void watchCarrying()
    {
        const bool now = carrying();
        if (now && g_carrying)
        {
            // Put down onto an item the game swaps them: the other item hangs at the pointer now (measured
            // 4.12.2026 on the weapon slots: shield for shield, weapon for weapon).
            const std::string picture = carriedPicture();
            if (!picture.empty() && !g_carriedPicture.empty() && picture != g_carriedPicture)
            {
                g_swapCheckFrames = 0;
                const std::string before = g_carriedName;
                g_carriedName = nameOfPicture(picture);
                g_carriedNameKnown = !g_carriedName.empty();
                g_carriedPicture = picture;
                LOG("Inventory: swapped '{}' for '{}'", before, g_carriedName);
                Speech::say(Lang::format(Lang::tr("Abgelegt: {}. Aufgenommen: {}", "Put down: {}. Taken: {}"), before,
                    g_carriedName), true, "item");
            }
            else if (!picture.empty())
            {
                g_carriedPicture = picture;
                if (g_swapCheckFrames > 0 && --g_swapCheckFrames == 0)
                {
                    const std::string before = g_carriedName;
                    g_carriedName = Lang::tr("Gegenstand aus dem Platz", "the item from the slot");
                    g_carriedNameKnown = false;
                    LOG("Inventory: swapped '{}' for an item of the same picture", before);
                    Speech::say(Lang::format(Lang::tr("Abgelegt: {}. Aufgenommen: {}", "Put down: {}. Taken: {}"), before,
                        g_carriedName), true, "item");
                }
            }
            return;
        }
        g_swapCheckFrames = 0;
        if (now == g_carrying)
        {
            return;
        }
        g_carrying = now;
        g_carriedPicture = now ? carriedPicture() : std::string();
        if (now)
        {
            g_carriedName = g_lastName;
            g_carriedNameKnown = true;
            if (const std::string art = Smith::carriedArtName(); !art.empty())
            {
                g_carriedName = art;   // a forge art of the blacksmith, not the item last said
            }
            g_fromArea = g_area;
            g_fromCell = cell();
            g_fromSlot = g_slot;
            g_putDownFrames = 0;
            g_watch.stop();
            cancelCompare();
            LOG("Inventory: carrying '{}'", g_carriedName);
            Speech::say(Lang::format(Lang::tr("Aufgenommen: {}", "Taken: {}"), g_carriedName), true, "item");
        }
        else if (g_lastName = g_carriedName; atTrader())   // it lies under the pointer now
        {
            g_putDownName = g_carriedName;
            g_putDownFrames = 30;
        }
        else
        {
            std::string text = Lang::format(Lang::tr("Abgelegt: {}", "Put down: {}"), g_carriedName);
            // Into a weapon slot (keyboard): what the slot holds now, one item or two.
            if (g_area == Equipment && World::inputDevice() != 1)
            {
                const std::vector<Slot> all = slots();
                if (g_slot >= 0 && g_slot < static_cast<int>(all.size()) && all[static_cast<size_t>(g_slot)].el->IsClassSet("hudSlot"))
                {
                    const int k = numberAtEnd(all[static_cast<size_t>(g_slot)].el->GetId());
                    text += ", " + Lang::format(Lang::tr("Waffenplatz {}, jetzt {}", "Weapon slot {}, now {}"), k + 1,
                        Weapons::contents(k));
                }
            }
            LOG("Inventory: put down '{}'", g_carriedName);
            Speech::say(text, true, "item");
        }
    }

    // An amount of gold as it is said: "120 Gold".
    std::string goldText(long long n)
    {
        return Lang::format(Lang::plural(n, "{} Gold", "{} Gold", "{} Gold", "{} Gold"), n);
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
            Speech::say(Lang::format(sold ? Lang::tr("Verkauft: {}, {}, jetzt {}", "Sold: {}, {}, now {}")
                                          : Lang::tr("Gekauft: {}, {}, jetzt {}", "Bought: {}, {}, now {}"),
                name, goldText(diff), goldText(now)), true, "trade");
        }
        if (now >= 0)
        {
            g_gold = now;
        }
        if (g_putDownFrames > 0 && --g_putDownFrames == 0)
        {
            LOG("Inventory: put down '{}'", g_putDownName);
            Speech::say(Lang::format(Lang::tr("Abgelegt: {}", "Put down: {}"), g_putDownName), true, "item");
        }
        Rml::ElementDocument* d = visibleDocument("trader_items");
        Rml::Element* buy = d ? d->GetElementById("buy-button") : nullptr;
        const bool shown = buy && buy->IsVisible(true);
        if (shown && !g_buyShown)
        {
            Rml::Element* price = d->GetElementById("price-value");
            const std::string p = price ? Rmlx::text(price) : std::string();
            LOG("Inventory: buy button for '{}', price '{}'", g_lastName, p);
            Speech::say(Lang::format(Lang::tr("Ausgewählt: {}, Kaufen für {} Gold, Leertaste kauft",
                "Selected: {}, buy for {} Gold, Space buys"), g_lastName, p), true, "trade");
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
        // Only where the pointer can be brought back: a click on whatever lies under it would put the item there.
        bool moved = false;
        const bool there = available(g_fromArea);
        if (there && (g_fromArea == Backpack || g_fromArea == Trader))
        {
            const Area keep = g_area;
            g_area = g_fromArea;
            Grid g;
            if (readGrid(g))
            {
                cell() = g_fromCell;
                Mouse::moveToUi(g.x + (g_fromCell.col + 0.5f) * g.cell, g.y + (g_fromCell.row + 0.5f) * g.cell);
                moved = true;
            }
            else
            {
                g_area = keep;
            }
        }
        else if (there && g_fromArea == Equipment)
        {
            const std::vector<Slot> all = slots();
            if (g_fromSlot >= 0 && g_fromSlot < static_cast<int>(all.size()))
            {
                g_area = Equipment;
                g_slot = g_fromSlot;
                Mouse::moveToElement(all[static_cast<size_t>(g_fromSlot)].el);
                moved = true;
            }
        }
        if (!moved)
        {
            Speech::say(Lang::tr("Zurücklegen geht hier nicht, bitte selbst ablegen", "Cannot put it back from here, put it down yourself"),
                true, "item");
            return;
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

bool Inventory::atSmith()
{
    return g_open && g_area == Forge;
}

bool Inventory::atCombomaster()
{
    return g_open && g_area == Runes;
}

bool Inventory::atHorsetrader()
{
    return g_open && g_area == Horses;
}

void Inventory::goToHorses()
{
    if (g_open && Horsetrader::active() && g_area != Horses)
    {
        g_area = Horses;
        g_watch.stop();
        LOG("Inventory: area horse trader");
    }
}

bool Inventory::padGridItem(Rml::Element* e)
{
    bool known = false;
    if (e && e->IsClassSet("inventory-item"))
    {
        areaOfItem(e, known);
    }
    return known;
}

Rml::Element* Inventory::padStep(Rml::Element* current, int dx, int dy)
{
    bool known = false;
    if (!current || !current->IsClassSet("inventory-item"))
    {
        return nullptr;
    }
    const Area a = areaOfItem(current, known);
    Grid g;
    if (!known || !readGrid(g, a))
    {
        return nullptr;
    }
    const Item* cur = nullptr;
    int cols = g.cols;
    int rows = g.rows;
    for (const Item& it : g.items)
    {
        if (it.el == current)
        {
            cur = &it;
        }
        cols = std::max(cols, it.col + it.w);
        rows = std::max(rows, it.row + it.h);
    }
    if (!cur)
    {
        return nullptr;
    }
    const auto inside = [](const Item& it, int c, int r) {
        return c >= it.col && c < it.col + it.w && r >= it.row && r < it.row + it.h;
    };
    if (g_navItem != current || !inside(*cur, g_navCell.col, g_navCell.row))
    {
        g_navCell = {cur->col, cur->row};
    }
    const Item* target = nullptr;
    Cell at = g_navCell;
    // Straight back after a step: to where it came from, whatever way led here.
    if (g_navBackTo == current && dx == -g_navBackDx && dy == -g_navBackDy)
    {
        for (const Item& it : g.items)
        {
            if (it.el == g_navBackFrom && inside(it, g_navBackCell.col, g_navBackCell.row))
            {
                target = &it;
                at = g_navBackCell;
            }
        }
    }
    // Along the cursor's row or column.
    for (int c = at.col + dx, r = at.row + dy; !target && c >= 0 && r >= 0 && c < cols && r < rows; c += dx, r += dy)
    {
        const Item* it = itemAt(g, c, r);
        if (it && it != cur)
        {
            target = it;
            at = {c, r};
            break;
        }
    }
    // Nothing in that row or column: the item beyond the selected one that is nearest to the row or column, then
    // nearest along it.
    if (!target)
    {
        int best = INT_MAX;
        for (const Item& it : g.items)
        {
            if (&it == cur)
            {
                continue;
            }
            int along = 0;
            int off = 0;
            if (dx != 0)
            {
                along = dx > 0 ? it.col - (cur->col + cur->w - 1) : cur->col - (it.col + it.w - 1);
                off = g_navCell.row < it.row ? it.row - g_navCell.row : std::max(0, g_navCell.row - (it.row + it.h - 1));
            }
            else
            {
                along = dy > 0 ? it.row - (cur->row + cur->h - 1) : cur->row - (it.row + it.h - 1);
                off = g_navCell.col < it.col ? it.col - g_navCell.col : std::max(0, g_navCell.col - (it.col + it.w - 1));
            }
            if (along <= 0)
            {
                continue;
            }
            const int score = off * 1000 + along;
            if (score < best)
            {
                best = score;
                target = &it;
            }
        }
        if (target)
        {
            if (dx != 0)
            {
                at = {dx > 0 ? target->col : target->col + target->w - 1, std::clamp(g_navCell.row, target->row, target->row + target->h - 1)};
            }
            else
            {
                at = {std::clamp(g_navCell.col, target->col, target->col + target->w - 1), dy > 0 ? target->row : target->row + target->h - 1};
            }
        }
    }
    if (!target)
    {
        return nullptr;
    }
    g_navBackFrom = current;
    g_navBackCell = g_navCell;
    g_navBackTo = target->el;
    g_navBackDx = dx;
    g_navBackDy = dy;
    g_navItem = target->el;
    g_navCell = at;
    if (a == Trader)
    {
        target->el->ScrollIntoView(false);   // a trader's goods scroll
    }
    return target->el;
}

std::string Inventory::carriedName()
{
    return g_carriedName;
}

bool Inventory::sayCurrent()
{
    if (!ownsArrows() || g_area == Forge || g_area == Runes || g_area == Horses)
    {
        return false;
    }
    if (World::inputDevice() == 1 && (Combomaster::padSelected() || Smith::padSelected() || Horsetrader::padSelected()))
    {
        return false;   // the game's selection is in the rune exchange: its line
    }
    if (World::inputDevice() == 1)
    {
        // With the gamepad: what the game's own selection is on.
        Speech::say(g_padRepeat.empty() ? Lang::tr("leer", "empty") : g_padRepeat, true, "item");
        return true;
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
    // The game's compare switch turns with every press of the left Alt key, whatever is open.
    const bool altPressed = Keys::pressed(VK_LMENU);
    if (altPressed)
    {
        g_compare = !g_compare;
    }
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
        cancelCompare();
        g_carrying = false;
        g_clickFrames = 0;
        g_putDownFrames = 0;
        g_gold = -1;
        g_buyShown = false;
        // The slots are read afresh at the next opening (maybe another hero after loading): no comparison with this
        // snapshot, and no name of an item chosen just before closing.
        g_padWornKnown = false;
        g_padCrossFrames = 0;
        g_padCrossItem = nullptr;
        g_carriedName.clear();
        return;
    }
    if (!available(g_area))
    {
        g_area = Backpack;   // the trader's grid went away
    }
    rememberTooltipNames();
    const bool pad = World::inputDevice() == 1;
    if (pad)
    {
        padFollow();
    }
    else
    {
        padReset();
        padWatchSlots(carrying());
        watchTip();
        // Enter on the button of a relic set chose it: said with what it is now.
        {
            static std::string chosen;
            Rml::Element* set = nullptr;
            for (const Slot& sl : slots())
            {
                if (sl.button && sl.el->IsPseudoClassSet("selected"))
                {
                    set = sl.el;
                }
            }
            if (set && !chosen.empty() && set->GetId() != chosen && g_area == Equipment)
            {
                Speech::say(relicSetLabel(set), true, "item");
            }
            chosen = set ? set->GetId() : std::string();
        }
        // The pointer on a weapon slot: its tooltip's names for the weapon switch with the gamepad (Weapons).
        if (g_area == Equipment && !g_watch.waiting() && visibleDocument("items_Tooltip"))
        {
            const std::vector<Slot> all = slots();
            if (g_slot >= 0 && g_slot < static_cast<int>(all.size()) && all[static_cast<size_t>(g_slot)].el->IsClassSet("hudSlot"))
            {
                Weapons::learnFromTooltips(numberAtEnd(all[static_cast<size_t>(g_slot)].el->GetId()));
            }
        }
    }
    watchEquipped();
    watchCarrying();
    watchTrade();
    if (pad)
    {
        return;   // the game moves its own selection
    }
    if (g_clickFrames > 0 && --g_clickFrames == 0)
    {
        Mouse::click(0);
    }
    if (g_switchFrames > 0)
    {
        --g_switchFrames;
        if (g_switchFrames == 6)
        {
            Mouse::moveToUi(2, 2);   // off the item
        }
        else if (g_switchFrames == 0)
        {
            if (Rml::Element* item = currentItem())
            {
                const std::string prefix = g_tipPrefix;
                const std::string suffix = g_tipSuffix;
                const bool second = g_tipSecond;
                Mouse::moveToElement(item);
                waitForTip(prefix, suffix, second);
                g_tipForSwitch = true;
            }
            else
            {
                Speech::say(switchText(), true, "compare");
            }
        }
    }
    // How long the second tooltip has stood, with the frames before (see kRunDelay).
    std::copy_backward(std::begin(g_equippedRun), std::end(g_equippedRun) - 1, std::end(g_equippedRun));
    g_equippedRun[0] = tips().equipped ? g_equippedRun[1] + 1 : 0;
    if (altPressed)
    {
        g_comparedAtPress = g_area != Equipment && g_equippedRun[kRunDelay] >= 10;
        cancelCompare();
        LOG("Inventory: left Alt, compare by count {}{}", g_compare ? "on" : "off", g_comparedAtPress ? " (was compared)" : "");
        if (g_area == Equipment && !g_carrying && currentItem())
        {
            Speech::say(std::format("{}{}", switchText(), g_compare ? Lang::tr(", kein Vergleich für angelegte Gegenstände",
                ", no comparison for equipped items") : ""), true, "compare");
        }
        else if (g_carrying || !currentItem())
        {
            Speech::say(switchText(), true, "compare");   // nothing here shows what the switch is at
        }
        else
        {
            g_watch.stop();
            g_switchFrames = 8;
        }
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
    if (g_area == Forge)
    {
        Smith::keys();
        return;
    }
    if (g_area == Runes)
    {
        Combomaster::keys();
        return;
    }
    if (g_area == Horses)
    {
        Horsetrader::keys();
        return;
    }
    if (g_area == Buttons)
    {
        return;
    }
    // Enter clicks, Ctrl+Enter too: at a trader Ctrl and a click on an item of the backpack sell it at once.
    if (Keys::pressed(VK_RETURN))
    {
        if (g_carrying && g_area == Equipment)
        {
            const std::vector<Slot> all = slots();
            if (g_slot >= 0 && g_slot < static_cast<int>(all.size()))
            {
                const Slot& s = all[static_cast<size_t>(g_slot)];
                const bool filled = s.el->IsClassSet("hudSlot") ? !Weapons::pictures(numberAtEnd(s.el->GetId())).empty() : s.filled;
                if (s.el->IsClassSet("usable") && filled)
                {
                    g_swapCheckFrames = 12;
                }
            }
        }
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
