#include "menu.h"
#include "modmenu.h"
#include "pad.h"
#include "world.h"
#include "smith.h"
#include "worldmap.h"
#include "inventory.h"
#include "logbook.h"
#include "combatarts.h"
#include "attributes.h"
#include "colors.h"
#include "config.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "speech.h"
#include "util.h"

#include <windows.h>
#include <algorithm>
#include <format>
#include <string>
#include <unordered_map>
#include <span>
#include <vector>

namespace
{
    enum class Kind
    {
        Button,
        Tab,
        Choice,   // a row with a previous and a next button around a value (options, hero customisation)
        Input,
        Checkbox,
        Range,
        Select,
        Binding,  // a key binding in the options (an input the game fills with the next key pressed)
        Info,     // text to read, not a control (a hero's attributes)
    };

    struct Item
    {
        Rml::Element* el = nullptr;      // focused / clicked
        Kind kind = Kind::Button;
        Rml::Element* prev = nullptr;    // Choice: the "previous" button
        Rml::Element* next = nullptr;    // Choice: the "next" button
        Rml::Element* value = nullptr;   // Choice: where the value is shown
    };

    struct State
    {
        Rml::Context* context = nullptr;
        Rml::ElementDocument* doc = nullptr;  // the active menu document
        std::string docTitle;
        std::vector<Item> items;
        Rml::Element* cursor = nullptr;       // Item::el of the control under the cursor
        Rml::Element* lastGameFocus = nullptr;
        Rml::Element* lastHover = nullptr;
        std::string lastTabText;
        std::unordered_map<std::string, std::string> liveTexts;  // id -> text, for descriptions that change
        // A value that should change after a click: said once it does (or after a while).
        Rml::Element* pendingItem = nullptr;
        std::string pendingBefore;
        int pendingFrames = 0;
        bool inGame = false;
        int frame = 0;
        int focusChangedFrame = -100;   // when the game last moved its focus
    };

    State g;

    // ---- What the elements are -------------------------------------------------------------------------------

    bool hasClass(Rml::Element* e, const char* c) { return e->IsClassSet(c); }

    bool isArrowButton(Rml::Element* e)
    {
        return e->GetTagName() == "button" &&
            (hasClass(e, "button-previous") || hasClass(e, "button-next") || hasClass(e, "arrow-left") || hasClass(e, "arrow-right"));
    }

    bool isPrevButton(Rml::Element* e) { return hasClass(e, "button-previous") || hasClass(e, "arrow-left"); }

    // Documents that are never menus.
    bool ignoredDocument(const std::string& title)
    {
        return title.starts_with("hud_") || title == "fadeScreen" || title == "loadingScreen" || title.empty();
    }

    // The previous and next buttons among an element's direct children, if it is a choice row.
    bool findChoice(Rml::Element* e, Item& item)
    {
        Rml::Element* prev = nullptr;
        Rml::Element* next = nullptr;
        Rml::Element* value = nullptr;
        const int n = e->GetNumChildren(false);
        for (int i = 0; i < n; ++i)
        {
            Rml::Element* c = e->GetChild(i);
            if (!c)
            {
                continue;
            }
            if (isArrowButton(c))
            {
                (isPrevButton(c) ? prev : next) = c;
            }
            else if (!value && (hasClass(c, "value-label") || hasClass(c, "secondary-list-value") || hasClass(c, "selector-background")))
            {
                value = c;
            }
        }
        if (!prev || !next)
        {
            return false;
        }
        item.kind = Kind::Choice;
        item.prev = prev;
        item.next = next;
        item.value = value;
        return true;
    }

    // Lines of text the cursor stops on too, though nothing can be done with them.
    bool isInfo(Rml::Element* e)
    {
        static const char* classes[] = {"attribute-line", "stat-container", "hero-description-text"};
        for (const char* c : classes)
        {
            if (e->IsClassSet(c))
            {
                return true;
            }
        }
        const std::string& id = e->GetId();
        return id == "god-description" || id == "difficulty-description";
    }

    void collectItems(Rml::Element* e, std::vector<Item>& out)
    {
        if (!e->IsVisible(false))
        {
            return;
        }
        const std::string& tag = e->GetTagName();
        if (tag == "#text")
        {
            return;
        }
        Item item;
        item.el = e;
        if (findChoice(e, item))
        {
            out.push_back(item);
            return;
        }
        if (tag == "button")
        {
            // The hero's turn buttons work by hovering only.
            if (!isArrowButton(e) && !e->IsClassSet("rotate-button"))
            {
                // Hardcore and expert touch switch on and off.
                item.kind = e->IsClassSet("game-mode-toggle") ? Kind::Checkbox : Kind::Button;
                out.push_back(item);
            }
            // Buttons hold icons and labels only: nothing inside is a control of its own.
            return;
        }
        if (tag == "tab")
        {
            item.kind = Kind::Tab;
            out.push_back(item);
            return;
        }
        if (isInfo(e))
        {
            item.kind = Kind::Info;
            if (!Rmlx::text(e).empty())
            {
                out.push_back(item);
            }
            return;
        }
        if (tag == "input")
        {
            const std::string type = Rmlx::attr(e, "type");
            item.kind = type == "checkbox" || type == "radio" ? Kind::Checkbox : type == "range" ? Kind::Range : Kind::Input;
            if (e->IsClassSet("mapping-input"))
            {
                item.kind = Kind::Binding;
            }
            if (type != "hidden")
            {
                out.push_back(item);
            }
            return;
        }
        if (tag == "select")
        {
            item.kind = Kind::Select;
            out.push_back(item);
            return;
        }
        if (tag == "textarea")
        {
            item.kind = Kind::Input;
            out.push_back(item);
            return;
        }
        const int n = e->GetNumChildren(false);
        for (int i = 0; i < n; ++i)
        {
            if (Rml::Element* c = e->GetChild(i))
            {
                collectItems(c, out);
            }
        }
    }

    // ---- Words -----------------------------------------------------------------------------------------------

    // Names of controls that only show a picture.
    std::string iconName(const std::string& id)
    {
        struct Name { const char* id; const char* de; const char* en; };
        static const Name names[] = {
            {"character-seraphim", L10N("Seraphim", "Seraphim")},
            {"character-dryadin", L10N("Dryadin", "Dryad")},
            {"character-shadowwarrior", L10N("Schattenkrieger", "Shadow Warrior")},
            {"character-inquisitor", L10N("Inquisitor", "Inquisitor")},
            {"character-highelve", L10N("Hochelfe", "High Elf")},
            {"character-templeguard", L10N("Tempelwächter", "Temple Guardian")},
            {"character-dragonmage", L10N("Drachenmagier", "Dragon Mage")},
            {"god-lumen", L10N("Lumen", "Lumen")},
            {"god-kybele", L10N("Kybele", "Kybele")},
            {"god-forens", L10N("Forens", "Forens")},
            {"god-tasta", L10N("Testa", "Testa")},
            {"god-kuan", L10N("Kuan", "Kuan")},
            {"god-ker", L10N("Ker", "Ker")},
            {"hero-name", L10N("Name", "Name")},
            // Inventory: filters and buttons
            {"all-tab", L10N("Alle Gegenstände", "All items")},
            {"weapons-tab", L10N("Waffen", "Weapons")},
            {"armor-tab", L10N("Rüstung", "Armour")},
            {"potions-tab", L10N("Verbrauchsgüter", "Consumables")},
            {"jewels-tab", L10N("Edelsteine und Runen", "Gems and runes")},
            {"mounts-button", L10N("Reittiere", "Mounts")},
            {"statistics-button", L10N("Statistik", "Statistics")},
            {"smithy-button", L10N("Schmieden", "Forging")},
            {"scrap-button", L10N("Zerlegen", "Scrap")},
            {"normal-mount-icon", L10N("Reittier", "Mount")},
            // Combat arts
            {"combo-button-1", L10N("Kombo 1", "Combo 1")},
            {"combo-button-2", L10N("Kombo 2", "Combo 2")},
            {"combo-button-3", L10N("Kombo 3", "Combo 3")},
            {"combo-button-4", L10N("Kombo 4", "Combo 4")},
            // Log book
            {"quests-tab", L10N("Quests", "Quests")},
            {"books-tab", L10N("Bücher", "Books")},
            {"stats-tab", L10N("Statistik", "Statistics")},
            {"special-mount-icon", L10N("Besonderes Reittier", "Special mount")},
            // Horse trader
            {"prev", L10N("Voriges Reittier", "Previous mount")},
            {"next", L10N("Nächstes Reittier", "Next mount")},
        };
        for (const Name& n : names)
        {
            if (id == n.id)
            {
                return Lang::tr(n.de, n.en);
            }
        }
        return {};
    }

    std::string screenName(const std::string& title)
    {
        struct Name { const char* title; const char* de; const char* en; };
        static const Name names[] = {
            {"mainMenu_main", L10N("Hauptmenü", "Main menu")},
            {"mainMenu_characterSelection", L10N("Charakterauswahl", "Character selection")},
            {"mainMenu_newCharacter", L10N("Neuer Charakter", "New character")},
            {"mainMenu_options", L10N("Optionen", "Options")},
            {"shared_gameSettings", L10N("Optionen", "Options")},
            {"mainMenu_credits", L10N("Mitwirkende", "Credits")},
            {"mainMenu_movies", L10N("Videos", "Videos")},
            {"mainMenu_platformProfile", L10N("Profil", "Profile")},
            {"outGameMenu", L10N("Spielmenü", "Game menu")},
            {"ingame_MenuTopbar", L10N("Spielmenü", "Game menu")},
            {"messageBox", L10N("Meldung", "Message")},
            {"messageBox_quest", L10N("Quest", "Quest")},
            {"ingame_Options", L10N("Optionen", "Options")},
            {"ingame_Inventory", L10N("Inventar", "Inventory")},
            {"ingame_Attributes", L10N("Charakterwerte", "Attributes")},
            {"ingame_CombatArts", L10N("Kampfkünste", "Combat arts")},
            {"ingame_Logbook", L10N("Logbuch", "Logbook")},
            {"ingame_WorldMap", L10N("Weltkarte", "World map")},
            {"ingame_PlayerChest", L10N("Spielertruhe", "Player chest")},
            {"trader_items", L10N("Händler", "Merchant")},
            {"trader_Topbar", L10N("Händler", "Merchant")},
            {"trader_blacksmith", L10N("Schmied", "Blacksmith")},
            {"trader_combomaster", L10N("Runentausch", "Rune exchange")},
            {"trader_horsetrader", L10N("Pferdehändler", "Horse trader")},
        };
        for (const Name& n : names)
        {
            if (title == n.title)
            {
                return Lang::tr(n.de, n.en);
            }
        }
        return title;
    }

    // Text of `e` without the text inside `skip`.
    void textWithout(Rml::Element* e, Rml::Element* skip, std::string& out)
    {
        if (e == skip || !e->IsVisible(false))
        {
            return;
        }
        if (Rmlx::isTextNode(e))
        {
            const std::string t = Util::squeeze(static_cast<Rml::ElementText*>(e)->GetText());
            if (!t.empty())
            {
                if (!out.empty())
                {
                    out += ' ';
                }
                out += t;
            }
            return;
        }
        const int n = e->GetNumChildren(false);
        for (int i = 0; i < n; ++i)
        {
            if (Rml::Element* c = e->GetChild(i))
            {
                textWithout(c, skip, out);
            }
        }
    }

    // The first line of text beside a control (a title above its explanation).
    std::string titleBeside(Rml::Element* parent, Rml::Element* skip)
    {
        struct Walk
        {
            Rml::Element* skip;
            std::string found;
            void run(Rml::Element* e)
            {
                if (!found.empty() || e == skip || !e->IsVisible(false))
                {
                    return;
                }
                if (Rmlx::isTextNode(e))
                {
                    found = Util::squeeze(static_cast<Rml::ElementText*>(e)->GetText());
                    return;
                }
                for (int i = 0; i < e->GetNumChildren(false) && found.empty(); ++i)
                {
                    if (Rml::Element* c = e->GetChild(i))
                    {
                        run(c);
                    }
                }
            }
        } walk{skip, {}};
        walk.run(parent);
        return walk.found;
    }

    // The explanation beside a control after its title, said after its state.
    std::string detailOf(const Item& item)
    {
        if (item.kind != Kind::Button && item.kind != Kind::Checkbox)
        {
            return {};
        }
        Rml::Element* e = item.el;
        if (!Rmlx::text(e).empty() || !iconName(e->GetId()).empty())
        {
            return {};
        }
        Rml::Element* parent = e->GetParentNode();
        if (!parent)
        {
            return {};
        }
        std::string beside;
        textWithout(parent, e, beside);
        const std::string title = titleBeside(parent, e);
        if (beside.size() > 300 || title.empty() || beside.size() <= title.size())
        {
            return {};
        }
        return Util::squeeze(beside.substr(title.size()));
    }

    // The words for a control: its own text, else its picture's name, else the text beside it.
    std::string labelOf(const Item& item)
    {
        Rml::Element* e = item.el;
        if (item.kind == Kind::Choice && e->IsClassSet("mount-panel"))
        {
            // The horse trader's mount with its two arrows: no words of its own (Horsetrader says the mount's values).
            Rml::Element* name = e->GetOwnerDocument() ? e->GetOwnerDocument()->GetElementById("horse-name") : nullptr;
            return std::format("{}: {}", Lang::tr("Reittier", "Mount"), name ? Util::squeeze(Rmlx::text(name)) : std::string());
        }
        if (item.kind == Kind::Choice)
        {
            std::string label;
            const int n = e->GetNumChildren(false);
            for (int i = 0; i < n; ++i)
            {
                Rml::Element* c = e->GetChild(i);
                if (c && c != item.value && !isArrowButton(c))
                {
                    std::string t = Rmlx::text(c);
                    if (!t.empty())
                    {
                        label += (label.empty() ? "" : " ") + t;
                    }
                }
            }
            if (e->GetId() == "imp-skin-tone-section")
            {
                // The game writes only "Kistenträger" here; in the world it is the "Trägersklave" (he carries the player chest).
                return Lang::tr("Hautfarbe des Trägersklaven", "Skin colour of the Carrier Imp");
            }
            if (item.value)
            {
                // The hero customisation: the name sits inside the value's box.
                Rml::Element* name = nullptr;
                const int m = item.value->GetNumChildren(false);
                for (int i = 0; i < m && !name; ++i)
                {
                    Rml::Element* c = item.value->GetChild(i);
                    if (c && hasClass(c, "selector-name"))
                    {
                        name = c;
                    }
                }
                if (name)
                {
                    label += (label.empty() ? "" : " ") + Rmlx::text(name);
                }
            }
            if (label.empty())
            {
                // The hero card: "<span>Difficulty</span><div class=difficulty-button>...</div>".
                if (Rml::Element* parent = e->GetParentNode())
                {
                    textWithout(parent, e, label);
                }
            }
            return label;
        }
        std::string own = Rmlx::text(e);
        if (item.kind == Kind::Info)
        {
            if (e->IsClassSet("health-stat"))
            {
                return Lang::format(Lang::tr("Leben {}", "Health {}"), own);
            }
            if (e->IsClassSet("damage-stat"))
            {
                return Lang::format(Lang::tr("Schaden {}", "Damage {}"), own);
            }
            if (e->IsClassSet("defence-stat"))
            {
                return Lang::format(Lang::tr("Rüstung {}", "Armor {}"), own);
            }
            return own;
        }
        if (!own.empty())
        {
            return own;
        }
        std::string icon = iconName(e->GetId());
        if (!icon.empty())
        {
            return icon;
        }
        // The text next to it: campaign buttons, hardcore toggle (its title; the explanation follows as detail).
        if (Rml::Element* parent = e->GetParentNode())
        {
            std::string beside;
            textWithout(parent, e, beside);
            // Only a label, not a whole panel of text.
            if (!beside.empty() && beside.size() <= 300)
            {
                const std::string title = titleBeside(parent, e);
                return title.empty() ? beside : title;
            }
        }
        return e->GetId();
    }

    // "17 / 32" -> 17.
    int leadingNumber(const std::string& t)
    {
        int n = 0;
        size_t i = 0;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9')
        {
            n = n * 10 + (t[i++] - '0');
        }
        return i == 0 ? -1 : n;
    }

    // The hero class chosen on the first tab, in the order of the class buttons (0 = Seraphim).
    int selectedClass(Rml::Element* any)
    {
        static const char* ids[] = {"character-seraphim", "character-dryadin", "character-shadowwarrior",
            "character-inquisitor", "character-highelve", "character-templeguard", "character-dragonmage"};
        Rml::ElementDocument* doc = any->GetOwnerDocument();
        for (int i = 0; i < 7; ++i)
        {
            Rml::Element* e = doc->GetElementById(ids[i]);
            if (e && e->IsPseudoClassSet("selected"))
            {
                return i;
            }
        }
        return -1;
    }

    // What a hair style looks like (the game shows a row of dots only). Seen in the game from the front; only the
    // Seraphim, the Dryad and the High Elf have hair styles.
    std::string hairStyleOf(int heroClass, int style)
    {
        struct Style { const char* de; const char* en; };
        static const Style seraphim[6] = {
            {L10N("kurz und zerzaust, Strähnen fallen ins Gesicht", "short and tousled, strands falling into the face")},
            {L10N("zwei hohe Zöpfe", "two high pigtails")},
            {L10N("lang und offen, glatt bis auf die Schultern", "long and loose, straight to the shoulders")},
            {L10N("kurz, eng nach hinten gekämmt", "short, combed back tightly")},
            {L10N("nach hinten gekämmt, lange Strähnen seitlich bis zum Hals", "combed back, long strands at the sides down to the neck")},
            {L10N("Mittelscheitel, kinnlange Strähnen an beiden Seiten", "centre parting, chin-length strands on both sides")},
        };
        static const Style dryad[6] = {
            {L10N("kurze, eng am Kopf geflochtene Zöpfe", "short braids woven close to the head")},
            {L10N("kurz und glatt am Kopf anliegend, Seitenscheitel", "short and sleek against the head, side parting")},
            {L10N("kurz, mit rotem Stirnband", "short, with a red headband")},
            {L10N("rotes Stirnband, lange geflochtene Strähnen an den Seiten", "red headband, long braided strands at the sides")},
            {L10N("kurze krause Locken, die Haarfarbe wirkt hier kaum", "short frizzy curls, the hair colour hardly shows")},
            {L10N("kurz, nach hinten gekämmt, oben etwas hochstehend", "short, combed back, a little raised on top")},
        };
        static const Style highElf[6] = {
            {L10N("hoher, langer Pferdeschwanz", "high, long ponytail")},
            {L10N("kurz und fransig", "short and choppy")},
            {L10N("zwei Haarknoten oben auf dem Kopf", "two buns on top of the head")},
            {L10N("zwei seitliche Zöpfe", "two pigtails at the sides")},
            {L10N("kurz, langer Pony schräg über einem Auge", "short, a long fringe slanting over one eye")},
            {L10N("schulterlang mit Pony", "shoulder length with a fringe")},
        };
        const Style* table = heroClass == 0 ? seraphim : heroClass == 1 ? dryad : heroClass == 4 ? highElf : nullptr;
        if (!table || style < 1 || style > 6)
        {
            return {};
        }
        return Lang::tr(table[style - 1].de, table[style - 1].en);
    }

    // The colour a customisation row stands for (the game shows numbers only).
    std::string colourOf(const Item& item, const std::string& value)
    {
        const std::string& id = item.el->GetId();
        if (id == "hair-style-section")
        {
            return hairStyleOf(selectedClass(item.el), leadingNumber(value));
        }
        if (id == "skin-tone-section" || id == "imp-skin-tone-section")
        {
            const int row = id == "skin-tone-section" ? selectedClass(item.el) : Colors::kChestCarrierRow;
            return Colors::skin(row, leadingNumber(value));
        }
        if (id.starts_with("hair-color-section-"))
        {
            Rml::ElementDocument* doc = item.el->GetOwnerDocument();
            int channel[3] = {};
            for (int i = 0; i < 3; ++i)
            {
                Rml::Element* t = doc->GetElementById(std::format("hair-color-selector-text-{}", i + 1));
                channel[i] = t ? leadingNumber(Rmlx::text(t)) : -1;
                if (channel[i] < 1)
                {
                    return {};
                }
            }
            return Lang::format(Lang::tr("Haar {}", "hair {}"), Colors::hair(channel[0], channel[1], channel[2]));
        }
        return {};
    }

    std::string valueOf(const Item& item)
    {
        switch (item.kind)
        {
        case Kind::Choice:
        {
            if (!item.value)
            {
                return {};
            }
            // Without the name that sits in the same box (hero customisation).
            std::string out;
            const int n = item.value->GetNumChildren(false);
            const std::string flag = Rmlx::attr(item.value, "value");
            if (Rmlx::text(item.value).empty() && (flag == "true" || flag == "false"))
            {
                // A check box drawn as a picture (V-Sync).
                return flag == "true" ? Lang::tr("an", "on") : Lang::tr("aus", "off");
            }
            if (n == 0)
            {
                return Rmlx::text(item.value);
            }
            for (int i = 0; i < n; ++i)
            {
                Rml::Element* c = item.value->GetChild(i);
                if (c && hasClass(c, "selector-dots"))
                {
                    // A row of dots, one of them selected (the hair style).
                    int count = 0;
                    int selected = 0;
                    for (int j = 0; j < c->GetNumChildren(false); ++j)
                    {
                        Rml::Element* dot = c->GetChild(j);
                        if (dot && hasClass(dot, "selector-dot"))
                        {
                            ++count;
                            if (hasClass(dot, "selected"))
                            {
                                selected = count;
                            }
                        }
                    }
                    if (count > 0)
                    {
                        out += (out.empty() ? "" : " ") + Lang::format(Lang::tr("{} von {}", "{} of {}"), selected, count);
                    }
                    continue;
                }
                if (c && !hasClass(c, "selector-name"))
                {
                    std::string t = Rmlx::text(c);
                    if (!t.empty())
                    {
                        out += (out.empty() ? "" : " ") + t;
                    }
                }
            }
            const std::string colour = colourOf(item, out);
            if (!colour.empty())
            {
                out += ", " + colour;
            }
            return out;
        }
        case Kind::Binding:
        {
            const std::string v = static_cast<Rml::ElementFormControl*>(item.el)->GetValue();
            return v.empty() ? Lang::tr("nicht belegt", "not bound") : v;
        }
        case Kind::Input:
        case Kind::Range:
        case Kind::Select:
            return static_cast<Rml::ElementFormControl*>(item.el)->GetValue();
        default:
            return {};
        }
    }

    // Set while the cursor's move selects a god: its new description follows on its own (watchLive).
    bool g_godJustClicked = false;

    void click(Rml::Element* e);

    bool isGod(Rml::Element* e) { return e->GetTagName() == "button" && e->GetId().starts_with("god-"); }

    bool isDisabled(Rml::Element* e) { return e->IsPseudoClassSet("disabled") || e->IsClassSet("disabled"); }

    bool isSelected(Rml::Element* e)
    {
        return e->IsPseudoClassSet("selected") || e->IsPseudoClassSet("checked") || e->IsClassSet("selected") ||
            e->IsClassSet("active") || e->IsClassSet("checked") || e->IsClassSet("selected-button");
    }

    const char* roleOf(Kind k)
    {
        switch (k)
        {
        case Kind::Button: return Lang::tr("Schaltfläche", "button");
        case Kind::Tab: return Lang::tr("Registerkarte", "tab");
        case Kind::Choice: return Lang::tr("Auswahl", "choice");
        case Kind::Input: return Lang::tr("Eingabefeld", "edit");
        case Kind::Checkbox: return Lang::tr("Kontrollkästchen", "check box");
        case Kind::Range: return Lang::tr("Schieberegler", "slider");
        case Kind::Select: return Lang::tr("Auswahlliste", "combo box");
        case Kind::Binding: return Lang::tr("Tastenbelegung", "key binding");
        case Kind::Info: return "";
        }
        return "";
    }

    Rml::Element* headingOf(Rml::Element* e);

    // Position among the controls of the same group and under the same heading ("3 von 7").
    std::pair<int, int> positionOf(size_t index)
    {
        Rml::Element* el = g.items[index].el;
        Rml::Element* heading = headingOf(el);
        for (Rml::Element* group = el->GetParentNode(); group; group = group->GetParentNode())
        {
            int count = 0;
            int pos = 0;
            for (size_t i = 0; i < g.items.size(); ++i)
            {
                bool inside = false;
                for (Rml::Element* p = g.items[i].el->GetParentNode(); p; p = p->GetParentNode())
                {
                    if (p == group)
                    {
                        inside = true;
                        break;
                    }
                }
                if (inside && headingOf(g.items[i].el) == heading)
                {
                    ++count;
                    if (i == index)
                    {
                        pos = count;
                    }
                }
            }
            if (count > 1)
            {
                return {pos, count};
            }
        }
        return {1, 1};
    }

    int indexOf(Rml::Element* el)
    {
        for (size_t i = 0; i < g.items.size(); ++i)
        {
            if (g.items[i].el == el)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // The item that is or holds `el` (a click lands on an icon inside a button).
    int itemContaining(Rml::Element* el)
    {
        for (Rml::Element* p = el; p; p = p->GetParentNode())
        {
            const int i = indexOf(p);
            if (i >= 0)
            {
                return i;
            }
            for (size_t j = 0; j < g.items.size(); ++j)
            {
                if (g.items[j].prev == p || g.items[j].next == p)
                {
                    return static_cast<int>(j);
                }
            }
        }
        return -1;
    }

    std::string describe(size_t index)
    {
        const Item& item = g.items[index];
        std::string s = labelOf(item);
        const std::string value = valueOf(item);
        if (!value.empty() && item.kind != Kind::Input)
        {
            s += s.ends_with(':') ? " " + value : ": " + value;
        }
        if (item.kind == Kind::Info)
        {
            return s;
        }
        s += std::string(", ") + roleOf(item.kind);
        if (item.kind == Kind::Input)
        {
            s += value.empty() ? std::string(", ") + Lang::tr("leer", "blank") : ", " + value;
        }
        if (item.kind == Kind::Checkbox)
        {
            s += std::string(", ") + (isSelected(item.el) ? Lang::tr("aktiviert", "checked") : Lang::tr("nicht aktiviert", "not checked"));
        }
        else if (isSelected(item.el))
        {
            s += std::string(", ") + Lang::tr("ausgewählt", "selected");
        }
        if (item.el->IsPseudoClassSet("disabled") || item.el->IsClassSet("disabled"))
        {
            s += std::string(", ") + Lang::tr("nicht verfügbar", "unavailable");
        }
        const auto [pos, count] = positionOf(index);
        if (count > 1)
        {
            s += ", " + Lang::format(Lang::tr("{} von {}", "{} of {}"), pos, count);
        }
        const std::string detail = detailOf(item);
        if (!detail.empty())
        {
            s += ". " + detail;
        }
        // The menu Barrierefreiheit: what the sound means.
        if (const std::string words = ModMenu::glossary(item.el); !words.empty())
        {
            s += ". " + words;
        }
        if (isGod(item.el) && isSelected(item.el) && !g_godJustClicked)
        {
            // The game shows the description of the selected god only.
            if (Rml::Element* d = item.el->GetOwnerDocument()->GetElementById("god-description"))
            {
                const std::string t = Rmlx::text(d);
                if (!t.empty())
                {
                    s += ". " + t;
                }
            }
        }
        return s;
    }

    // Text of a card or panel the cursor entered, said before the control (the hero cards).
    Rml::Element* cardOf(Rml::Element* e)
    {
        for (Rml::Element* p = e; p; p = p->GetParentNode())
        {
            if (p->GetTagName() == "card")
            {
                return p;
            }
        }
        return nullptr;
    }

    Rml::Element* g_lastCard = nullptr;

    std::string cardText(Rml::Element* card)
    {
        // Everything but the controls' own words.
        std::string out;
        std::vector<Rml::Element*> skip;
        for (const Item& it : g.items)
        {
            if (cardOf(it.el) == card && it.kind == Kind::Button)
            {
                skip.push_back(it.el);
            }
        }
        struct Walk
        {
            const std::vector<Rml::Element*>& skip;
            std::string& out;
            void add(const std::string& t)
            {
                if (!t.empty())
                {
                    out += (out.empty() ? "" : ", ") + t;
                }
            }
            void run(Rml::Element* e)
            {
                if (!e->IsVisible(false) || std::find(skip.begin(), skip.end(), e) != skip.end() || isArrowButton(e))
                {
                    return;
                }
                // A placeholder the game draws in transparent ink.
                if (Rmlx::attr(e, "style").find("transparent") != std::string::npos)
                {
                    return;
                }
                if (Rmlx::isTextNode(e))
                {
                    add(Util::squeeze(static_cast<Rml::ElementText*>(e)->GetText()));
                    return;
                }
                if (e->IsClassSet("char-level"))
                {
                    add(Lang::format(Lang::tr("Stufe {}", "Level {}"), Rmlx::text(e)));
                    return;
                }
                const int n = e->GetNumChildren(false);
                for (int i = 0; i < n; ++i)
                {
                    Rml::Element* c = e->GetChild(i);
                    if (!c)
                    {
                        continue;
                    }
                    // "Label" and "value" side by side: "Klasse: Seraphim".
                    Rml::Element* next = i + 1 < n ? e->GetChild(i + 1) : nullptr;
                    if (c->IsClassSet("secondary-list-label") && next && next->IsClassSet("secondary-list-value") &&
                        Rmlx::attr(c, "style").find("transparent") == std::string::npos)
                    {
                        add(Rmlx::text(c) + ": " + Rmlx::text(next));
                        ++i;
                        continue;
                    }
                    run(c);
                }
            }
        } walk{skip, out};
        walk.run(card);
        return out;
    }

    bool isHeading(Rml::Element* e)
    {
        static const char* classes[] = {"category-caption", "sub-category-caption", "section-title", "customisations-section-text",
            "difficulty-title", "bindings-category"};
        for (const char* c : classes)
        {
            if (e->IsClassSet(c))
            {
                return true;
            }
        }
        return false;
    }

    // The nearest heading before a control: a previous sibling of it or of one of its ancestors.
    Rml::Element* headingOf(Rml::Element* e)
    {
        for (Rml::Element* node = e; node; node = node->GetParentNode())
        {
            Rml::Element* parent = node->GetParentNode();
            if (!parent)
            {
                break;
            }
            int index = -1;
            const int n = parent->GetNumChildren(false);
            for (int i = 0; i < n; ++i)
            {
                if (parent->GetChild(i) == node)
                {
                    index = i;
                    break;
                }
            }
            for (int i = index - 1; i >= 0; --i)
            {
                Rml::Element* sib = parent->GetChild(i);
                if (sib && sib->IsVisible(false) && isHeading(sib))
                {
                    return sib;
                }
            }
        }
        return nullptr;
    }

    Rml::Element* g_lastHeading = nullptr;
    std::string g_prefix;   // said before the next control (a new tab's name)

    void announce(size_t index, bool interrupt, const char* reason)
    {
        std::string s = describe(index);
        Rml::Element* heading = headingOf(g.items[index].el);
        if (heading && heading != g_lastHeading)
        {
            const std::string h = Rmlx::text(heading);
            if (!h.empty())
            {
                s = h + ". " + s;
            }
        }
        g_lastHeading = heading;
        Rml::Element* card = cardOf(g.items[index].el);
        if (card && card != g_lastCard)
        {
            const std::string info = cardText(card);
            if (!info.empty())
            {
                s = info + ". " + s;
            }
        }
        g_lastCard = card;
        if (!g_prefix.empty())
        {
            // The tab's name, unless the heading just said it ("Anpassung. Anpassung.").
            if (!s.starts_with(g_prefix + "."))
            {
                s = g_prefix + ". " + s;
            }
            g_prefix.clear();
        }
        Speech::say(s, interrupt, reason);
    }

    // ---- The active document -----------------------------------------------------------------------------

    // Topmost visible menu document: the root's children are in drawing order.
    Rml::ElementDocument* findActive(Rml::Context* ctx, std::vector<Item>& items)
    {
        Rml::Element* root = ctx->GetRootElement();
        if (!root)
        {
            return nullptr;
        }
        bool hud = false;
        for (int i = root->GetNumChildren(false) - 1; i >= 0; --i)
        {
            Rml::Element* child = root->GetChild(i);
            if (!child || !child->IsVisible(false))
            {
                continue;
            }
            Rml::ElementDocument* doc = child->GetOwnerDocument();
            if (!doc || doc != child)
            {
                continue;
            }
            const std::string& title = doc->GetTitle();
            if (title.starts_with("hud_") && title != "hud_FadingText")
            {
                hud = true;
            }
        }
        g.inGame = hud;
        // The trader's tab bar left alone: after the horse trader was opened with Shift+J (the order as a mouse
        // click) and closed again, the game keeps trader_Topbar on the screen without the inventory beside it
        // (seen on 3.12.2026). It is no menu then: the world's keys stay the world's, and a click on its tabs made
        // the game crash (rmlui.dll).
        bool traderShown = false;
        for (int i = 0; i < root->GetNumChildren(false); ++i)
        {
            Rml::Element* child = root->GetChild(i);
            Rml::ElementDocument* doc = child && child->IsVisible(false) ? child->GetOwnerDocument() : nullptr;
            if (doc && doc == child)
            {
                const std::string& title = doc->GetTitle();
                traderShown = traderShown || title == "ingame_Inventory" || title == "ingame_PlayerChest" ||
                              (title.starts_with("trader_") && title != "trader_Topbar");
            }
        }
        // From the top down: the topmost menu document is the screen; menus below it that are still shown (the
        // main menu's category buttons beside the options) belong to it, unless the top one is a question.
        std::vector<Rml::ElementDocument*> docs;
        for (int i = root->GetNumChildren(false) - 1; i >= 0; --i)
        {
            Rml::Element* child = root->GetChild(i);
            if (!child || !child->IsVisible(false))
            {
                continue;
            }
            Rml::ElementDocument* doc = child->GetOwnerDocument();
            if (!doc || doc != child || ignoredDocument(doc->GetTitle()) || (doc->GetTitle() == "trader_Topbar" && !traderShown))
            {
                continue;
            }
            std::vector<Item> own;
            collectItems(doc, own);
            if (own.empty())
            {
                continue;
            }
            docs.push_back(doc);
            if (doc->IsModal() || doc->GetTitle().starts_with("messageBox"))
            {
                break;
            }
        }
        items.clear();
        if (docs.empty())
        {
            return nullptr;
        }
        // Reading order: the lower documents (left side panels) first. The screen is named after the document with
        // the most controls (the options, not the category buttons beside them), whichever the game draws on top.
        // A tab bar on top (the game menu's, a trader's) names no screen: its tab does.
        Rml::ElementDocument* primary = docs.front();
        size_t most = 0;
        for (auto it = docs.rbegin(); it != docs.rend(); ++it)
        {
            const size_t before = items.size();
            collectItems(*it, items);
            const bool topbar = (*it)->GetTitle().ends_with("Topbar") && docs.size() > 1;
            if (items.size() - before > most && !topbar)
            {
                most = items.size() - before;
                primary = *it;
            }
        }
        return primary;
    }

    void moveTo(int index, const char* reason)
    {
        if (index < 0 || index >= static_cast<int>(g.items.size()))
        {
            return;
        }
        const Item& item = g.items[static_cast<size_t>(index)];
        g.cursor = item.el;
        // The game shows (and its gamepad navigation starts from) RmlUi's focus.
        if (item.el->Focus(true))
        {
            item.el->ScrollIntoView(false);
            // A text field: all of it selected, so typing replaces what the game put there.
            if (item.kind == Kind::Input && item.el->GetTagName() == "input")
            {
                static_cast<Rml::ElementFormControlInput*>(item.el)->Select();
            }
        }
        g.lastGameFocus = g.context->GetFocusElement();
        if (isGod(item.el) && !isSelected(item.el) && !isDisabled(item.el))
        {
            // Selection follows the cursor: the game describes the selected god only. The name now, the new
            // description once the game has shown it (watchLive).
            click(item.el);
            g_godJustClicked = true;
        }
        announce(static_cast<size_t>(index), true, reason);
        g_godJustClicked = false;
    }

    int initialIndex()
    {
        if (Rml::Element* f = g.context->GetFocusElement())
        {
            const int i = itemContaining(f);
            if (i >= 0)
            {
                return i;
            }
        }
        for (size_t i = 0; i < g.items.size(); ++i)
        {
            if (g.items[i].el->GetId() == "first-focus")
            {
                return static_cast<int>(i);
            }
        }
        // A selected tab is not where one starts: the first control after the tabs, on the screen's main document.
        for (size_t i = 0; i < g.items.size(); ++i)
        {
            if (g.items[i].kind != Kind::Tab && g.items[i].el->GetOwnerDocument() == g.doc)
            {
                return static_cast<int>(i);
            }
        }
        return 0;
    }

    // ---- Texts that change (descriptions) ------------------------------------------------------------------

    void collectLive(Rml::Element* e, std::vector<Rml::Element*>& out)
    {
        if (!e->IsVisible(false) || Rmlx::isTextNode(e))
        {
            return;
        }
        const std::string& id = e->GetId();
        if (id.find("description") != std::string::npos)
        {
            out.push_back(e);
            return;
        }
        const int n = e->GetNumChildren(false);
        for (int i = 0; i < n; ++i)
        {
            if (Rml::Element* c = e->GetChild(i))
            {
                collectLive(c, out);
            }
        }
    }

    void watchLive(bool announceChanges)
    {
        std::vector<Rml::Element*> live;
        collectLive(g.doc, live);
        for (Rml::Element* e : live)
        {
            std::string t = Rmlx::text(e);
            const bool known = g.liveTexts.contains(e->GetId());
            std::string& before = g.liveTexts[e->GetId()];
            if (t != before)
            {
                before = t;
                // The log book reads its page itself (with the description in it).
                if (announceChanges && known && !t.empty() && !Logbook::active())
                {
                    Speech::say(t, false, "description");
                }
            }
        }
    }

    void watchTabs()
    {
        for (const Item& it : g.items)
        {
            if (it.kind == Kind::Tab && isSelected(it.el))
            {
                std::string t = Rmlx::text(it.el);
                if (t != g.lastTabText)
                {
                    const bool first = g.lastTabText.empty();
                    g.lastTabText = t;
                    if (!first)
                    {
                        // Said with the control the cursor lands on in the new tab.
                        g_prefix = t;
                    }
                }
                return;
            }
        }
    }

    // ---- Keys ----------------------------------------------------------------------------------------------

    void step(int delta)
    {
        if (g.items.empty())
        {
            return;
        }
        int i = indexOf(g.cursor);
        const int n = static_cast<int>(g.items.size());
        i = i < 0 ? 0 : (i + delta + n) % n;
        moveTo(i, "nav");
    }

    void click(Rml::Element* e)
    {
        LOG("Menu: click {}", Rmlx::path(e));
        e->Click();
    }

    void adjust(const Item& item, bool forward)
    {
        g.pendingItem = item.el;
        g.pendingBefore = valueOf(item);
        g.pendingFrames = 30;
        click(forward ? item.next : item.prev);
    }

    // The controls before a tab switch; the first one not among them is where the cursor goes.
    std::vector<Rml::Element*> g_tabJump;
    int g_tabJumpFrames = 0;

    void tabJump()
    {
        if (g_tabJump.empty())
        {
            return;
        }
        for (size_t i = 0; i < g.items.size(); ++i)
        {
            const Item& it = g.items[i];
            if (it.kind != Kind::Tab && std::find(g_tabJump.begin(), g_tabJump.end(), it.el) == g_tabJump.end())
            {
                g_tabJump.clear();
                g.cursor = it.el;
                if (it.el->Focus(true))
                {
                    it.el->ScrollIntoView(false);
                }
                g.lastGameFocus = g.context->GetFocusElement();
                g_lastHeading = nullptr;
                announce(i, true, "tab");
                return;
            }
        }
        if (--g_tabJumpFrames <= 0)
        {
            g_tabJump.clear();
        }
    }

    // The tab set's tabs, in order, and the selected one.
    void switchTab(int delta)
    {
        std::vector<size_t> tabs;
        int selected = -1;
        for (size_t i = 0; i < g.items.size(); ++i)
        {
            if (g.items[i].kind == Kind::Tab)
            {
                if (isSelected(g.items[i].el))
                {
                    selected = static_cast<int>(tabs.size());
                }
                tabs.push_back(i);
            }
        }
        if (tabs.empty())
        {
            return;
        }
        const int n = static_cast<int>(tabs.size());
        const int next = selected < 0 ? 0 : (selected + delta + n) % n;
        // Unless the cursor is on the tabs, it goes to the first control the new tab shows.
        const int cur = indexOf(g.cursor);
        g_tabJump.clear();
        if (cur < 0 || g.items[static_cast<size_t>(cur)].kind != Kind::Tab)
        {
            for (const Item& it : g.items)
            {
                g_tabJump.push_back(it.el);
            }
            g_tabJumpFrames = 30;
        }
        click(g.items[tabs[static_cast<size_t>(next)]].el);
    }

    // Tab between the documents that make up the screen (the options' categories and their settings), back to
    // where the cursor was in each.
    std::unordered_map<Rml::Element*, Rml::Element*> g_panelCursor;

    bool switchPanel(int delta)
    {
        std::vector<Rml::Element*> docs;
        for (const Item& it : g.items)
        {
            Rml::Element* d = it.el->GetOwnerDocument();
            if (docs.empty() || docs.back() != d)
            {
                docs.push_back(d);
            }
        }
        if (docs.size() < 2)
        {
            return false;
        }
        Rml::Element* curDoc = g.cursor ? g.cursor->GetOwnerDocument() : nullptr;
        int at = 0;
        for (size_t i = 0; i < docs.size(); ++i)
        {
            if (docs[i] == curDoc)
            {
                at = static_cast<int>(i);
            }
        }
        if (curDoc)
        {
            g_panelCursor[curDoc] = g.cursor;
        }
        const int n = static_cast<int>(docs.size());
        Rml::Element* target = docs[static_cast<size_t>((at + delta + n) % n)];
        int index = -1;
        auto remembered = g_panelCursor.find(target);
        if (remembered != g_panelCursor.end())
        {
            index = indexOf(remembered->second);
        }
        if (index < 0)
        {
            for (size_t i = 0; i < g.items.size(); ++i)
            {
                if (g.items[i].el->GetOwnerDocument() == target)
                {
                    index = static_cast<int>(i);
                    break;
                }
            }
        }
        g_lastHeading = nullptr;
        moveTo(index, "panel");
        return true;
    }

    bool editing()
    {
        const int i = indexOf(g.cursor);
        return i >= 0 && g.items[static_cast<size_t>(i)].kind == Kind::Input && g.context->GetFocusElement() == g.cursor;
    }

    bool g_waitingBinding = false;
    int g_escapeFrames = 0;
    Rml::Element* g_escapeDoc = nullptr;

    // Directions (1 up, 2 down, 3 left, 4 right). The game passes the arrow keys (and, it seems, the pad's
    // directions) to RmlUi, whose own navigation follows each document's nav-* links and stays inside groups (the
    // seven hero classes): the mod takes them instead and goes through every control in reading order. A pressed
    // arrow the game does not pass on within a few frames is taken from the keyboard directly.
    std::vector<int> g_dirQueue;
    struct PhysicalArrow
    {
        int dir = 0;
        int frames = 0;
    };
    PhysicalArrow g_arrow;

    // A new screen (or none): steps, the tab jump and the Escape fallback were meant for the old one. Kept, they
    // moved the cursor on the new screen at once and cut off its announcement.
    void forgetInput()
    {
        g_dirQueue.clear();
        g_arrow.dir = 0;
        g_escapeFrames = 0;
        g_escapeDoc = nullptr;
        g_tabJump.clear();
        g_tabJumpFrames = 0;
    }
    int g_gameDirFrame[5] = {-100, -100, -100, -100, -100};   // when the game last passed each direction

    void navigate(int dir)
    {
        const int cur = indexOf(g.cursor);
        if ((dir == 3 || dir == 4) && cur >= 0)
        {
            const Item& item = g.items[static_cast<size_t>(cur)];
            if (item.kind == Kind::Choice)
            {
                adjust(item, dir == 4);
                return;
            }
            if (item.kind == Kind::Tab)
            {
                switchTab(dir == 4 ? 1 : -1);
                return;
            }
        }
        step(dir == 1 || dir == 3 ? -1 : 1);
    }

    // ---- Typing in a text field ----------------------------------------------------------------------------

    Rml::Element* g_editEl = nullptr;
    std::wstring g_editValue;
    int g_caretCheck = 0;   // frames until the caret's character is said (after a caret key)

    std::string spell(std::wstring_view text)
    {
        if (text == L" ")
        {
            return Lang::tr("Leerzeichen", "space");
        }
        return Util::utf8(text);
    }

    void echoTyping()
    {
        if (!editing())
        {
            g_editEl = nullptr;
            return;
        }
        auto* input = static_cast<Rml::ElementFormControl*>(g.cursor);
        const std::wstring value = Util::wide(input->GetValue());
        if (g_editEl != g.cursor)
        {
            g_editEl = g.cursor;
            g_editValue = value;
            return;
        }
        if (value != g_editValue)
        {
            size_t pre = 0;
            while (pre < value.size() && pre < g_editValue.size() && value[pre] == g_editValue[pre])
            {
                ++pre;
            }
            size_t post = 0;
            while (post < value.size() - pre && post < g_editValue.size() - pre &&
                value[value.size() - 1 - post] == g_editValue[g_editValue.size() - 1 - post])
            {
                ++post;
            }
            // Typing over a selection ("Seraphim" selected, "m" typed): the match at the end is the typed letter.
            bool typed = false;
            for (int vk = 0x30; vk <= 0x5A && !typed; ++vk)
            {
                typed = Keys::down(vk);
            }
            for (int vk = 0xBA; vk <= 0xE2 && !typed; ++vk)
            {
                typed = Keys::down(vk);
            }
            typed |= Keys::down(VK_SPACE);
            if (typed && post > 0 && value.size() - pre - post == 0 && g_editValue.size() - pre - post > 0)
            {
                --post;
            }
            const std::wstring added = value.substr(pre, value.size() - pre - post);
            const std::wstring removed = g_editValue.substr(pre, g_editValue.size() - pre - post);
            g_editValue = value;
            if (!added.empty())
            {
                Speech::say(spell(added), true, "typed");
            }
            else if (!removed.empty())
            {
                Speech::say(Lang::format(Lang::tr("{} gelöscht", "{} deleted"), spell(removed)), true, "typed");
            }
            if (value.empty())
            {
                Speech::say(Lang::tr("leer", "blank"), false, "typed");
            }
        }
        if (Keys::pressed(VK_LEFT) || Keys::pressed(VK_RIGHT) || Keys::pressed(VK_HOME) || Keys::pressed(VK_END) ||
            Keys::repeated(VK_LEFT) || Keys::repeated(VK_RIGHT))
        {
            g_caretCheck = 2;
        }
        if (g_caretCheck > 0 && --g_caretCheck == 0 && g.cursor->GetTagName() == "input")
        {
            int start = 0;
            int end = 0;
            static_cast<Rml::ElementFormControlInput*>(g.cursor)->GetSelection(&start, &end, nullptr);
            // RmlUi counts in UTF-8 bytes.
            const std::string utf8 = Util::utf8(value);
            if (start >= static_cast<int>(utf8.size()))
            {
                Speech::say(Lang::tr("Ende", "end"), true, "caret");
            }
            else
            {
                const std::wstring rest = Util::wide(utf8.substr(static_cast<size_t>(start)));
                Speech::say(spell(rest.substr(0, 1)), true, "caret");
            }
        }
    }

    // Enter (and the gamepad's Cross in the settings) on a control.
    void activate(size_t index, bool edit)
    {
        const Item& item = g.items[index];
        if (item.kind == Kind::Choice && ModMenu::preview(item.el))
        {
            // A sound's row in the menu Barrierefreiheit: Enter plays it (the arrows change it).
        }
        else if (item.kind == Kind::Choice)
        {
            adjust(item, true);
        }
        else if (item.kind == Kind::Binding)
        {
            g.pendingItem = item.el;
            g.pendingBefore = valueOf(item);
            g.pendingFrames = 60 * 30;
            g_waitingBinding = true;
            click(item.el);
            Speech::say(Lang::tr("Neue Taste drücken", "Press the new key"), true, "binding");
        }
        else if (item.kind == Kind::Input)
        {
            if (!edit)
            {
                item.el->Focus(true);
                Speech::say(Lang::tr("Bearbeiten", "Editing"), true, "edit");
            }
        }
        else
        {
            g.pendingItem = item.el;
            g.pendingBefore = describe(index);
            g.pendingFrames = 20;
            click(item.el);
        }
    }

    void handleKeys()
    {
        // The game waits for the key to bind: every key is its.
        if (g_waitingBinding)
        {
            if (!g.pendingItem || Keys::pressed(VK_ESCAPE))
            {
                g_waitingBinding = false;
            }
            return;
        }
        const bool edit = editing();
        // Keys the game does not pass to a text field.
        if (edit)
        {
            if (Keys::pressed(VK_HOME))
            {
                g.context->ProcessKeyDown(Rml::Input::KI_HOME, 0);
            }
            if (Keys::pressed(VK_END))
            {
                g.context->ProcessKeyDown(Rml::Input::KI_END, 0);
            }
            if (Keys::repeated(VK_DELETE))
            {
                g.context->ProcessKeyDown(Rml::Input::KI_DELETE, 0);
            }
        }
        // A window with its own reading (the world map) has the arrows, Home, End and Enter; the tab bar above it
        // keeps Page Up / Page Down.
        const bool windowKeys = WorldMap::active() || Inventory::ownsArrows() || Logbook::active() || CombatArts::active() || Attributes::active() || Smith::alone();
        if (windowKeys)
        {
            g_dirQueue.clear();
            g_arrow.dir = 0;
        }
        // Directions the game passed on (keyboard arrows, the pad).
        for (int dir : g_dirQueue)
        {
            if (g_arrow.dir == dir)
            {
                g_arrow.dir = 0;
            }
            navigate(dir);
        }
        g_dirQueue.clear();
        // An arrow pressed that the game did not pass on.
        if (g_arrow.dir && --g_arrow.frames <= 0)
        {
            const int dir = g_arrow.dir;
            g_arrow.dir = 0;
            LOG("Menu: arrow {} not passed on by the game", dir);
            navigate(dir);
        }
        // W/A/S/D only outside the game world (there they walk) and not while typing a name.
        const bool wasd = !g.inGame && !edit && !Keys::ctrl() && !Keys::alt() && !Keys::shift();
        struct Dir { int vk; int letter; int dir; };
        static const Dir dirs[] = {{VK_UP, 'W', 1}, {VK_DOWN, 'S', 2}, {VK_LEFT, 'A', 3}, {VK_RIGHT, 'D', 4}};
        for (const Dir& d : windowKeys ? std::span<const Dir>() : std::span<const Dir>(dirs))
        {
            if (edit && (d.dir == 3 || d.dir == 4))
            {
                continue;   // the caret in a text field
            }
            if (wasd && Keys::repeated(d.letter))
            {
                navigate(d.dir);
                return;
            }
            if (Keys::repeated(d.vk) && g.frame - g_gameDirFrame[d.dir] > 2)
            {
                g_arrow.dir = d.dir;
                g_arrow.frames = 4;
            }
        }
        // Escape: when the game does not go back by itself (the credits), the screen's "Back" button.
        if (Keys::pressed(VK_ESCAPE) && !g.inGame)
        {
            g_escapeFrames = 8;
            g_escapeDoc = g.doc;
        }
        else if (g_escapeFrames > 0 && --g_escapeFrames == 0 && g.doc == g_escapeDoc)
        {
            // The back button by what it does, not by its word (that is the player's language): onclick
            // "ReturnTo...", id or class "back-button"/"return-button", or the game's text 2417289527 ("Zurück").
            static const std::string back = Rmlx::translate("2417289527");
            for (const Item& it : g.items)
            {
                if (it.kind != Kind::Button)
                {
                    continue;
                }
                const std::string onclick = Rmlx::attr(it.el, "onclick");
                const std::string& id = it.el->GetId();
                const bool isBack = onclick.starts_with("ReturnTo") || id == "back-button" || id == "return-button" ||
                                    it.el->IsClassSet("back-button") || (!back.empty() && Rmlx::text(it.el) == back);
                if (isBack)
                {
                    LOG("Menu: Escape -> {}", Rmlx::path(it.el));
                    click(it.el);
                    break;
                }
            }
        }
        const int cur = indexOf(g.cursor);
        if (windowKeys)
        {
            if (Keys::pressed(VK_PRIOR) || Keys::pressed(VK_NEXT) || (Keys::pressed(VK_TAB) && Keys::ctrl()))
            {
                switchTab(Keys::pressed(VK_PRIOR) || Keys::shift() ? -1 : 1);
            }
            return;
        }
        if (Keys::pressed(VK_HOME) && !edit)
        {
            moveTo(0, "nav");
            return;
        }
        if (Keys::pressed(VK_END) && !edit)
        {
            moveTo(static_cast<int>(g.items.size()) - 1, "nav");
            return;
        }
        if (Keys::pressed(VK_TAB) && !Keys::ctrl() && Inventory::active())
        {
            return;   // the inventory's areas
        }
        if (Keys::pressed(VK_TAB) || Keys::pressed(VK_PRIOR) || Keys::pressed(VK_NEXT))
        {
            const bool back = Keys::pressed(VK_PRIOR) || (Keys::pressed(VK_TAB) && Keys::shift());
            bool hasTabs = false;
            for (const Item& it : g.items)
            {
                hasTabs |= it.kind == Kind::Tab;
            }
            if (hasTabs && (!Keys::pressed(VK_TAB) || Keys::ctrl()))
            {
                switchTab(back ? -1 : 1);
            }
            else if (Keys::pressed(VK_TAB))
            {
                if (!switchPanel(back ? -1 : 1))
                {
                    if (hasTabs)
                    {
                        switchTab(back ? -1 : 1);
                    }
                    else
                    {
                        step(back ? -1 : 1);
                    }
                }
            }
            return;
        }
        const bool enter = Keys::pressed(VK_RETURN) && !Keys::alt();
        const bool space = Keys::pressed(VK_SPACE) && !edit;
        if ((enter || space) && cur >= 0)
        {
            activate(static_cast<size_t>(cur), edit);
        }
    }

    // The gamepad in the game's settings: the game moves nothing there (its focus stays on the first row, the
    // category buttons are hidden; measured 6.12.2026), so the mod does: D-pad up / down from row to row, left /
    // right change the value, Cross as Enter, L1 / R1 (or L2 / R2) the category (Barrierefreiheit among them). The
    // game does not get those buttons there: with them it moved a selection of its own over the hidden category
    // buttons, and Cross opened that category; after that the game's Circle only went back to those buttons. Circle
    // is "Zurück" (what the game's Circle clicks) at once.
    bool padSettings()
    {
        return World::inputDevice() == 1 && g.docTitle == "shared_gameSettings" && !g_waitingBinding && !editing();
    }

    std::string g_categoryPrefix;   // said before the first row of the category just shown

    void handlePad()
    {
        const bool own = padSettings();
        Pad::keepForMenu(own);
        if (!own)
        {
            return;
        }
        struct PadDir { Pad::Button b; int dir; };
        static const PadDir dirs[] = {{Pad::DpadUp, 1}, {Pad::DpadDown, 2}, {Pad::DpadLeft, 3}, {Pad::DpadRight, 4}};
        for (const PadDir& d : dirs)
        {
            if (Pad::repeatedAlone(d.b))
            {
                LOG("Menu: gamepad direction {} in the settings", d.dir);
                navigate(d.dir);
                return;
            }
        }
        const bool next = Pad::pressedAlone(Pad::R1) || Pad::pressedAlone(Pad::R2);
        if (next || Pad::pressedAlone(Pad::L1) || Pad::pressedAlone(Pad::L2))
        {
            const std::string name = ModMenu::switchCategory(next ? 1 : -1);
            if (!name.empty())
            {
                // The rows change with the next frames; the cursor starts over there, with the category's name.
                g_categoryPrefix = name;
                g.cursor = nullptr;
            }
            return;
        }
        if (Pad::pressedAlone(Pad::Circle))
        {
            ModMenu::exitSettings();
            return;
        }
        const int cur = indexOf(g.cursor);
        if (Pad::pressedAlone(Pad::Cross) && cur >= 0)
        {
            LOG("Menu: gamepad Cross in the settings on {}", Rmlx::path(g.cursor));
            if (g.items[static_cast<size_t>(cur)].kind == Kind::Binding)
            {
                // The game then waits for a key of the keyboard (and showed the binding as "not bound" meanwhile).
                Speech::say(Lang::tr("Tasten werden mit der Tastatur belegt: Enter auf der Zeile, dann die neue Taste.",
                                     "Keys are bound with the keyboard: Enter on the row, then the new key."), true, "binding");
                return;
            }
            activate(static_cast<size_t>(cur), false);
        }
    }

    void sayPending()
    {
        if (!g.pendingItem || --g.pendingFrames < 0)
        {
            g.pendingItem = nullptr;
            return;
        }
        const int i = indexOf(g.pendingItem);
        if (i < 0)
        {
            g.pendingItem = nullptr;
            return;
        }
        const Item& item = g.items[static_cast<size_t>(i)];
        const bool valued = item.kind == Kind::Choice || item.kind == Kind::Binding;
        const std::string now = valued ? valueOf(item) : describe(static_cast<size_t>(i));
        if (now != g.pendingBefore)
        {
            g.pendingItem = nullptr;
            if (valued)
            {
                Speech::say(now, true, "value");
            }
            else if (item.kind == Kind::Checkbox)
            {
                Speech::say(isSelected(item.el) ? Lang::tr("aktiviert", "checked") : Lang::tr("nicht aktiviert", "not checked"), true, "state");
            }
            else if (isSelected(item.el))
            {
                Speech::say(Lang::tr("ausgewählt", "selected"), true, "state");
            }
        }
    }

    bool g_active = false;
}

bool Menu::active()
{
    return g_active;
}

std::string Menu::controlName(const std::string& id)
{
    return iconName(id);
}

bool Menu::typing()
{
    return g_active && (g_waitingBinding || editing());
}

bool Menu::takeGameKey(int key)
{
    int dir = 0;
    switch (key)
    {
    case Rml::Input::KI_UP: dir = 1; break;
    case Rml::Input::KI_DOWN: dir = 2; break;
    case Rml::Input::KI_LEFT: dir = 3; break;
    case Rml::Input::KI_RIGHT: dir = 4; break;
    default: return false;
    }
    if (WorldMap::active() || Inventory::ownsArrows() || Logbook::active() || CombatArts::active() || Attributes::active() || Smith::alone())
    {
        return true;   // the window's own reading has the arrows (its module reads them from the keyboard)
    }
    if (!g_active || g_waitingBinding || g.items.empty() || (editing() && (dir == 3 || dir == 4)))
    {
        return false;
    }
    g_dirQueue.push_back(dir);
    g_gameDirFrame[dir] = g.frame;
    return true;
}

void Menu::sayCurrent()
{
    const int i = indexOf(g.cursor);
    if (i >= 0)
    {
        g_lastCard = nullptr;
        g_lastHeading = nullptr;
        announce(static_cast<size_t>(i), true, "repeat");
    }
}

void Menu::sayScreen()
{
    if (!g.doc)
    {
        Speech::say(Lang::tr("Kein Menü", "No menu"), true, "screen");
        return;
    }
    Speech::say(screenName(g.docTitle) + ". " + Rmlx::text(g.doc), true, "screen");
}

void Menu::frame()
{
    Rml::Context* ctx = Rml::GetContext(0);
    if (!ctx)
    {
        g_active = false;
        Pad::keepForMenu(false);
        return;
    }
    g.context = ctx;
    ++g.frame;
    std::vector<Item> items;
    Rml::ElementDocument* doc = findActive(ctx, items);
    g.items = std::move(items);
    g_active = doc != nullptr;
    if (!doc)
    {
        Pad::keepForMenu(false);
        if (g.doc)
        {
            LOG("Menu: no menu document");
        }
        g.doc = nullptr;
        g.docTitle.clear();
        g.cursor = nullptr;
        forgetInput();
        return;
    }

    bool newScreen = false;
    if (doc != g.doc || doc->GetTitle() != g.docTitle)
    {
        g.doc = doc;
        g.docTitle = doc->GetTitle();
        g.cursor = nullptr;
        g.liveTexts.clear();
        g.lastTabText.clear();
        g_lastCard = nullptr;
        g_lastHeading = nullptr;
        forgetInput();
        newScreen = true;
        LOG("Menu: screen '{}' ({}, {}) with {} controls", g.docTitle, doc->GetSourceURL(), static_cast<void*>(doc), g.items.size());
    }

    // The game moved its focus (gamepad, mouse click, its own code).
    Rml::Element* focus = ctx->GetFocusElement();
    if (focus != g.lastGameFocus)
    {
        g.lastGameFocus = focus;
        g.focusChangedFrame = g.frame;
        const int i = focus ? itemContaining(focus) : -1;
        if (i >= 0 && g.items[static_cast<size_t>(i)].el != g.cursor && !newScreen)
        {
            g.cursor = g.items[static_cast<size_t>(i)].el;
            LOG("Menu: game focus -> {}", Rmlx::path(focus));
            announce(static_cast<size_t>(i), true, "focus");
        }
    }

    if (Config::settings.hover)
    {
        Rml::Element* hover = ctx->GetHoverElement();
        if (hover != g.lastHover)
        {
            g.lastHover = hover;
            const int i = hover ? itemContaining(hover) : -1;
            if (i >= 0 && g.items[static_cast<size_t>(i)].el != g.cursor)
            {
                g.cursor = g.items[static_cast<size_t>(i)].el;
                announce(static_cast<size_t>(i), true, "hover");
            }
        }
    }

    if (!newScreen)
    {
        watchTabs();
        tabJump();
    }
    // The control under the cursor went away (a panel switched): start over on this screen.
    if (newScreen || indexOf(g.cursor) < 0)
    {
        const int i = initialIndex();
        if (newScreen)
        {
            g.cursor = g.items[static_cast<size_t>(i)].el;
            if (g.cursor->Focus(true))
            {
                g.cursor->ScrollIntoView(false);
            }
            g.lastGameFocus = ctx->GetFocusElement();
            std::string s = screenName(g.docTitle);
            watchTabs();
            if (!g.lastTabText.empty() && g.lastTabText != s)
            {
                s += ", " + g.lastTabText;
            }
            Speech::say(s, true, "screen");
            if (g.docTitle.starts_with("messageBox"))
            {
                // A question: its text before the buttons.
                std::string text;
                Rml::Element* title = doc->GetElementById("message-box-title");
                Rml::Element* body = doc->GetElementById("message-box-text");
                if (title || body)
                {
                    const std::string t = title ? Rmlx::text(title) : std::string();
                    const std::string b = body ? Rmlx::text(body) : std::string();
                    text = t.empty() ? b : b.empty() ? t : t + ". " + b;
                }
                else
                {
                    textWithout(doc, nullptr, text);
                    // Without the buttons' words, which follow as controls. Only here: title and body hold none,
                    // and cutting "No" out of them made "Note" into "te".
                    for (const Item& it : g.items)
                    {
                        const std::string w = Rmlx::text(it.el);
                        const size_t at = w.empty() ? std::string::npos : text.rfind(w);
                        if (at != std::string::npos)
                        {
                            text.erase(at, w.size());
                        }
                    }
                }
                Speech::say(Util::squeeze(text), false, "message");
            }
            // Windows the mod reads itself say their first line on their own.
            if (g.docTitle != "ingame_Attributes" && g.docTitle != "ingame_CombatArts")
            {
                announce(static_cast<size_t>(i), false, "screen");
            }
            if (padSettings())
            {
                Speech::say(Lang::tr("L1 und R1 wechseln die Kategorie.", "L1 and R1 switch the category."), false, "hint");
            }
        }
        else if (g.docTitle == "ingame_Attributes")
        {
            g.cursor = g.items[static_cast<size_t>(i)].el;   // the window's own reading says what changed
        }
        else
        {
            if (!g_categoryPrefix.empty())
            {
                g_prefix = std::move(g_categoryPrefix);
                g_categoryPrefix.clear();
                g_lastHeading = nullptr;
            }
            moveTo(i, "reset");
        }
    }

    // "ausgewählt" first (it interrupts), then the description the choice brought (queued behind it).
    sayPending();
    watchLive(!newScreen);
    echoTyping();
    handleKeys();
    handlePad();
    if (!g_prefix.empty())
    {
        // A tab changed and the cursor stayed (on the tab itself).
        const int i = indexOf(g.cursor);
        if (i >= 0)
        {
            if (g.items[static_cast<size_t>(i)].kind == Kind::Tab)
            {
                g_prefix.clear();   // the tab says its own name
            }
            g_lastHeading = nullptr;
            announce(static_cast<size_t>(i), true, "tab");
        }
        g_prefix.clear();
    }
}
