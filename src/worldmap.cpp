#include "worldmap.h"
#include "config.h"
#include "gamecode.h"
#include "gamedata.h"
#include "pad.h"
#include "questguide.h"
#include "queststate.h"
#include "directions.h"
#include "guide.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "mouse.h"
#include "rml.h"
#include "speech.h"
#include "util.h"
#include "world.h"

#include <windows.h>
#include <detours/detours.h>
#include <RmlUi/Core.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <string>
#include <vector>

namespace
{
    constexpr double kUnitsPerPoint = 100.0;

    enum Group { All, Quests, People, Travel, Enemies, Party, GroupCount };

    struct Kind
    {
        const char* icon;   // the class without "icon-"
        Group group;
        const char* de;
        const char* en;
    };

    // What each symbol shows, in words. Quest symbols say what a seeing player sees (a question mark, an
    // exclamation mark); "mq" is the main quest, "sq" a side quest, "cq" the class quest.
    const Kind kKinds[] = {
        {"active_mq", Quests, L10N("Hauptquest, Ziel", "main quest, target")},
        {"active_sq", Quests, L10N("Nebenquest, Ziel", "side quest, target")},
        {"active_cq", Quests, L10N("Klassenquest, Ziel", "class quest, target")},
        {"inactive_sq", Quests, L10N("Nebenquest, Ziel, nicht verfolgt", "side quest, target, not tracked")},
        {"inactive_cq", Quests, L10N("Klassenquest, Ziel, nicht verfolgt", "class quest, target, not tracked")},
        {"questionmark_mq", Quests, L10N("Fragezeichen, Hauptquest", "question mark, main quest")},
        {"questionmark_sq", Quests, L10N("Fragezeichen, Nebenquest", "question mark, side quest")},
        {"questionmark_cq", Quests, L10N("Fragezeichen, Klassenquest", "question mark, class quest")},
        {"exclamationmark_mq", Quests, L10N("Ausrufezeichen, Hauptquest", "exclamation mark, main quest")},
        {"exclamationmark_sq", Quests, L10N("Ausrufezeichen, Nebenquest", "exclamation mark, side quest")},
        {"exclamationmark_cq", Quests, L10N("Ausrufezeichen, Klassenquest", "exclamation mark, class quest")},
        {"off_map_mq", Quests, L10N("Hauptquest, Ziel außerhalb der Karte", "main quest, target off the map")},
        {"off_map_sq", Quests, L10N("Nebenquest, Ziel außerhalb der Karte", "side quest, target off the map")},
        {"off_map_cq", Quests, L10N("Klassenquest, Ziel außerhalb der Karte", "class quest, target off the map")},
        {"quest_won_sq", Quests, L10N("Quest gewonnen", "quest won")},
        {"quest_lost_sq", Quests, L10N("Quest verloren", "quest lost")},
        {"killtarget", Quests, L10N("Questziel: besiegen", "quest target: defeat")},
        {"protecttarget", Quests, L10N("Questziel: beschützen", "quest target: protect")},
        {"trigger", Quests, L10N("Questort", "quest place")},
        {"area", Quests, L10N("Questgebiet", "quest area")},
        {"item", Quests, L10N("Questgegenstand", "quest item")},
        {"beacon", Quests, L10N("Markierung", "beacon")},
        {"trader", People, L10N("Händler", "merchant")},
        {"blacksmith", People, L10N("Schmied", "blacksmith")},
        {"priest", People, L10N("Priester", "priest")},
        {"combomaster", People, L10N("Kombomeister", "combo master")},
        {"horsetrader", People, L10N("Pferdehändler", "horse trader")},
        {"mercenary", People, L10N("Söldner", "mercenary")},
        {"captain", People, L10N("Kapitän", "captain")},
        {"teleporter_world", Travel, L10N("Teleporter", "teleporter")},
        {"teleporter_world_inactive", Travel, L10N("Teleporter, nicht aktiviert", "teleporter, not activated")},
        {"teleporter_ship", Travel, L10N("Schiff", "ship")},
        // The game's own words: "am zuletzt aktivierten Seelenstein auferstanden" / "resurrection monolith".
        {"respawnstone_active", Travel, L10N("Seelenstein, aktiviert", "resurrection monolith, activated")},
        {"respawnstone_inactive", Travel, L10N("Seelenstein, nicht aktiviert", "resurrection monolith, not activated")},
        {"dungeonentrance", Travel, L10N("Eingang", "entrance")},
        {"playerchest", Travel, L10N("Truhe", "chest")},
        {"enemy_pawn", Enemies, L10N("Gegner", "enemy")},
        {"enemy_champion", Enemies, L10N("Champion", "champion")},
        {"enemy_boss", Enemies, L10N("Boss", "boss")},
        {"enemy_hero", Enemies, L10N("feindlicher Held", "enemy hero")},
        {"neutral_hero", Party, L10N("neutraler Held", "neutral hero")},
        {"ally_hero", Party, L10N("Mitspieler", "fellow player")},
        {"ally_hireling", Party, L10N("Begleiter", "companion")},
        {"ally_minion", Party, L10N("Diener", "minion")},
        {"corpse", Party, L10N("Leiche", "corpse")},
    };

    const char* groupName(Group g)
    {
        switch (g)
        {
        case All: return Lang::tr("Alles", "Everything");
        case Quests: return Lang::tr("Quests", "Quests");
        case People: return Lang::tr("Händler und Lehrer", "Merchants and teachers");
        case Travel: return Lang::tr("Reisen", "Travel");
        case Enemies: return Lang::tr("Gegner", "Enemies");
        case Party: return Lang::tr("Gruppe", "Party");
        default: return "";
        }
    }

    struct Marker
    {
        const Kind* kind = nullptr;
        Rml::Element* el = nullptr;
        std::string icon;
        double mx = 0;   // map points
        double my = 0;
        double dx = 0;   // world units from the hero
        double dy = 0;
        double distance = 0;
    };

    bool g_open = false;
    Group g_group = All;
    std::string g_cursorIcon;    // the marker under the cursor: its symbol and place (markers have no ids)
    Rml::Element* g_cursorEl = nullptr;   // ... and its element (only compared: a marker that moves stays found)
    double g_cursorX = 0;
    double g_cursorY = 0;
    bool g_hasCursor = false;

    Rml::ElementDocument* mapDocument()
    {
        Rml::Context* ctx = Rml::GetContext(0);
        if (!ctx)
        {
            return nullptr;
        }
        for (int i = 0; i < ctx->GetNumDocuments(); ++i)
        {
            Rml::ElementDocument* d = ctx->GetDocument(i);
            if (d && d->IsVisible() && d->GetTitle() == "ingame_WorldMap")
            {
                return d;
            }
        }
        return nullptr;
    }

    std::string iconOf(Rml::Element* e)
    {
        std::string classes = e->GetClassNames();
        size_t at = 0;
        while ((at = classes.find("icon-", at)) != std::string::npos)
        {
            if (at == 0 || classes[at - 1] == ' ')
            {
                const size_t end = classes.find(' ', at);
                return classes.substr(at + 5, end == std::string::npos ? std::string::npos : end - at - 5);
            }
            at += 5;
        }
        return {};
    }

    const Kind* kindOf(const std::string& icon)
    {
        for (const Kind& k : kKinds)
        {
            if (icon == k.icon)
            {
                return &k;
            }
        }
        return nullptr;
    }

    void collectFrom(Rml::Element* parent, std::vector<Marker>& out, bool& haveSelf, Rml::Vector2f& self)
    {
        if (!parent)
        {
            return;
        }
        for (int i = 0; i < parent->GetNumChildren(); ++i)
        {
            Rml::Element* e = parent->GetChild(i);
            if (!e || !e->IsVisible())
            {
                continue;
            }
            const std::string icon = iconOf(e);
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
            if (icon == "self")
            {
                haveSelf = true;
                self = at;
                continue;
            }
            Marker m;
            m.el = e;
            m.icon = icon;
            m.kind = kindOf(icon);
            m.mx = at.x;
            m.my = at.y;
            out.push_back(std::move(m));
        }
    }

    // The markers of the group, nearest first; false when the map or the hero is not there.
    bool snapshot(std::vector<Marker>& out)
    {
        out.clear();
        Rml::ElementDocument* doc = mapDocument();
        World::Pos hp;
        if (!doc || !World::heroPos(hp))
        {
            return false;
        }
        const World::Vec3 h = World::global(hp);
        bool haveSelf = false;
        Rml::Vector2f self;
        std::vector<Marker> all;
        collectFrom(doc->GetElementById("worldmap-static-icons"), all, haveSelf, self);
        collectFrom(doc->GetElementById("worldmap-dynamic-icons"), all, haveSelf, self);
        for (Marker& m : all)
        {
            if (!m.kind || (g_group != All && m.kind->group != g_group))
            {
                continue;
            }
            // The same symbol twice at one place (static and dynamic) is one marker.
            const bool twice = std::any_of(out.begin(), out.end(), [&](const Marker& o) {
                return o.icon == m.icon && std::abs(o.mx - m.mx) < 1 && std::abs(o.my - m.my) < 1;
            });
            if (twice)
            {
                continue;
            }
            if (haveSelf)
            {
                m.dx = (m.mx - self.x) * kUnitsPerPoint;
                m.dy = -(m.my - self.y) * kUnitsPerPoint;
            }
            else
            {
                m.dx = m.mx * kUnitsPerPoint - h.x;
                m.dy = (2048.0 - m.my) * kUnitsPerPoint - h.y;
            }
            m.distance = std::hypot(m.dx, m.dy);
            out.push_back(std::move(m));
        }
        std::sort(out.begin(), out.end(), [](const Marker& a, const Marker& b) { return a.distance < b.distance; });
        return true;
    }

    // ---- The game's own records of the symbols ---------------------------------------------------------------
    //
    // The map's manager (worldMapUiManager) keeps a vector of records (0x98 bytes each) at +0xE8 for the symbols one
    // can click: onclick="QuestIconClick(N)" / "TeleporterClick(N)" names the record N. A record: the symbol's type
    // at +0x10, its name (std::wstring: a quest's title, a teleporter's place) at +0x30, "has a quest" at +0x50, the
    // quest's number at +0x54 and its step's at +0x5C. Question marks and exclamation marks have no record.
    using MapFrameFn = void(__fastcall*)(void* self, float dt);
    MapFrameFn g_mapFrame = nullptr;
    std::atomic<void*> g_manager{nullptr};
    uintptr_t g_managerVtable = 0;

    void __fastcall mapFrameHook(void* self, float dt)
    {
        g_manager = self;
        g_mapFrame(self, dt);
    }

    constexpr size_t kRecords = 0xE8;
    constexpr size_t kRecordSize = 0x98;

    struct Record
    {
        std::string name;
        bool hasQuest = false;
        uint32_t quest = 0;
        uint32_t step = 0;
    };

    bool readRecord(int n, Record& out)
    {
        const auto* mgr = static_cast<const uint8_t*>(g_manager.load());
        if (!mgr || n < 0 || !GameCode::readable(mgr, kRecords + 16))
        {
            return false;
        }
        uintptr_t vtable = 0;
        const uint8_t* first = nullptr;
        const uint8_t* last = nullptr;
        std::memcpy(&vtable, mgr, sizeof(vtable));
        std::memcpy(&first, mgr + kRecords, sizeof(first));
        std::memcpy(&last, mgr + kRecords + 8, sizeof(last));
        if (vtable != g_managerVtable || !first || last < first || static_cast<size_t>(last - first) % kRecordSize != 0 ||
            static_cast<size_t>(n) >= static_cast<size_t>(last - first) / kRecordSize)
        {
            return false;
        }
        const uint8_t* r = first + static_cast<size_t>(n) * kRecordSize;
        if (!GameCode::readable(r, kRecordSize))
        {
            return false;
        }
        out.hasQuest = r[0x50] != 0;
        std::memcpy(&out.quest, r + 0x54, 4);
        std::memcpy(&out.step, r + 0x5C, 4);
        // std::wstring: up to 7 characters in place, else a pointer; the length at +0x10, the capacity at +0x18.
        uint64_t length = 0;
        uint64_t capacity = 0;
        std::memcpy(&length, r + 0x40, 8);
        std::memcpy(&capacity, r + 0x48, 8);
        if (length > 0 && length < 200)
        {
            const wchar_t* text = reinterpret_cast<const wchar_t*>(r + 0x30);
            if (capacity >= 8)
            {
                std::memcpy(&text, r + 0x30, sizeof(text));
            }
            if (text && GameCode::readable(text, length * sizeof(wchar_t)))
            {
                out.name = Util::squeeze(Util::utf8(std::wstring(text, static_cast<size_t>(length))));
            }
        }
        return true;
    }

    // The N of onclick="QuestIconClick(N)"; -1 when the symbol has none.
    int clickIndex(Rml::Element* e)
    {
        const std::string onclick = e ? Rmlx::attr(e, "onclick") : std::string();
        const size_t open = onclick.find('(');
        if (open == std::string::npos || open + 1 >= onclick.size() || onclick[open + 1] < '0' || onclick[open + 1] > '9')
        {
            return -1;
        }
        return std::atoi(onclick.c_str() + open + 1);
    }

    enum class QuestRole { None, Offered, Report, Target };

    QuestRole roleOf(const std::string& icon)
    {
        if (icon.starts_with("questionmark_"))
        {
            return QuestRole::Offered;
        }
        if (icon.starts_with("exclamationmark_"))
        {
            return QuestRole::Report;
        }
        if (icon.starts_with("active_") || icon.starts_with("inactive_") || icon.starts_with("off_map_") || icon == "killtarget" ||
            icon == "protecttarget" || icon == "area" || icon == "item" || icon == "trigger")
        {
            return QuestRole::Target;
        }
        return QuestRole::None;
    }

    // The name the game has for a symbol: a quest's title, a teleporter's place. Empty when it has none.
    //   1. the game's record of the symbol;
    //   2. an exclamation mark (no record): the quest under way that names the figure standing there - the one to be
    //      reported first -, its title from the text table;
    //   3. else the record of a quest's symbol at the same place (the game's own label goes by 20 map points).
    std::string nameOf(const Marker& m, const std::vector<Marker>& all)
    {
        Record r;
        if (const int n = clickIndex(m.el); n >= 0 && readRecord(n, r))
        {
            if (!r.name.empty())
            {
                return r.name;
            }
            if (r.hasQuest)
            {
                if (std::string t = GameData::questTitle(r.step ? r.step : r.quest, World::heroType()); !t.empty())
                {
                    return t;
                }
            }
        }
        if (roleOf(m.icon) != QuestRole::Report)
        {
            return {};
        }
        World::Pos hp;
        uint32_t task = 0;
        GameData::Place place;
        if (World::heroPos(hp))
        {
            const World::Vec3 h = World::global(hp);
            if (GameData::taskCreatureAt(h.x + m.dx, h.y + m.dy, 40, task, place))
            {
                uint32_t best = 0;
                int bestRank = 9;
                for (uint32_t id : GameData::questsNaming(task))
                {
                    const QuestState::State st = QuestState::of(id);
                    const int rank = st == QuestState::TaskFulfilled ? 0
                                   : st == QuestState::TaskAwaiting || st == QuestState::Accepted || st == QuestState::TaskNotFulfilled ? 1
                                   : 9;
                    if (rank < bestRank)
                    {
                        bestRank = rank;
                        best = id;
                    }
                }
                if (best)
                {
                    if (std::string t = GameData::questTitle(best, World::heroType()); !t.empty())
                    {
                        return t;
                    }
                    LOG("WorldMap: quest {} (task creature {}) has no title in the text table", best, task);
                }
            }
        }
        for (const Marker& o : all)
        {
            Record other;
            if (o.el != m.el && std::abs(o.mx - m.mx) <= 20 && std::abs(o.my - m.my) <= 20 && roleOf(o.icon) == QuestRole::Target &&
                readRecord(clickIndex(o.el), other) && !other.name.empty())
            {
                return other.name;
            }
        }
        LOG("WorldMap: no quest found for the exclamation mark at {:.0f},{:.0f} (task creature {})", m.mx, m.my, task);
        return {};
    }

    // The symbol in words. Quests: one not accepted yet is its symbol alone ("Fragezeichen, Nebenquest"); the person
    // to report to and the target of an accepted quest carry the quest's name ("Ausrufezeichen, Die streunende
    // Katze", "Questziel, Kornkreise"). `named`: a name of the game's is in it.
    std::string wordsOf(const Marker& m, const std::vector<Marker>& all, bool* named = nullptr)
    {
        const std::string kind = Lang::tr(m.kind->de, m.kind->en);
        const QuestRole role = roleOf(m.icon);
        const std::string name = role == QuestRole::Offered ? std::string() : nameOf(m, all);
        if (named)
        {
            *named = !name.empty();
        }
        if (role == QuestRole::Report)
        {
            return name.empty() ? kind : std::format("{}, {}", Lang::tr("Ausrufezeichen", "exclamation mark"), name);
        }
        if (role == QuestRole::Target)
        {
            const std::string sort = m.icon.ends_with("_mq") ? Lang::tr("Hauptquest", "main quest")
                                   : m.icon.ends_with("_sq") ? Lang::tr("Nebenquest", "side quest")
                                   : m.icon.ends_with("_cq") ? Lang::tr("Klassenquest", "class quest")
                                   : "";
            const std::string head = m.icon.starts_with("off_map_") ? Lang::tr("Questziel außerhalb der Karte", "quest target off the map")
                                   : m.icon.starts_with("active_") || m.icon.starts_with("inactive_") ? Lang::tr("Questziel", "quest target")
                                   : kind;   // "Questziel: besiegen", "Questgebiet", "Questgegenstand", "Questort"
            // The game keeps a target symbol under the quest of its log book entry: "Erhobene Steuern" is solved in
            // the log book, its symbol is where the next part of the main quest starts (quest 298, same entry,
            // begins when the hero enters that area; seen in the game on 5.12.2026). A quest done and not reported
            // yet keeps its target symbol as well.
            std::string state;
            if (Record r; !name.empty() && readRecord(clickIndex(m.el), r) && r.hasQuest)
            {
                const QuestState::State st = QuestState::of(r.step ? r.step : r.quest);
                if (st == QuestState::Won || st == QuestState::Lost)
                {
                    state = Lang::tr(", nächster Teil", ", next part");
                }
                else if (st == QuestState::TaskFulfilled)
                {
                    state = Lang::tr(", erfüllt, zur Abgabe", ", done, to be reported");
                }
            }
            return !name.empty() ? std::format("{}, {}{}", head, name, state) : sort.empty() ? head : std::format("{}, {}", head, sort);
        }
        // A soul stone's name in the game's record ("Aktiver Seelenstein") says what the symbol's words say already.
        return name.empty() || m.icon.starts_with("respawnstone_") ? kind : std::format("{}, {}", kind, name);
    }

    std::string describe(const Marker& m, size_t index, size_t count, const std::vector<Marker>& all, bool* named = nullptr)
    {
        std::string s = std::format("{}, {}, {}", wordsOf(m, all, named), Directions::place(m.dx, m.dy),
            Lang::format(Lang::tr("{} von {}", "{} of {}"), index + 1, count));
        // Shift+Enter clicks the symbol: an active teleporter takes the hero there. With the gamepad the game's own
        // button does it, on the marker under its crosshair.
        if (m.icon == "teleporter_world")
        {
            s += World::inputDevice() == 1 ? Lang::tr(", Kreuz: teleportieren", ", Cross: teleport")
                                           : Lang::tr(", Umschalt+Enter: teleportieren", ", Shift+Enter: teleport");
        }
        return s;
    }

    std::string nothing()
    {
        return g_group == All ? Lang::tr("Keine Markierungen", "No markers")
                              : std::string(Lang::tr("Nichts in der Gruppe", "Nothing in this group"));
    }

    int indexOfCursor(const std::vector<Marker>& list)
    {
        if (!g_hasCursor)
        {
            return -1;
        }
        // The nearest of the markers with its symbol, not the first within reach: two exclamation marks stood a
        // map point and a half apart (two people side by side, each with a quest to report), the cursor on the second
        // was taken for the first - Enter set the other quest's target, and the list never got past the second.
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (g_cursorEl && list[i].el == g_cursorEl && list[i].icon == g_cursorIcon)
            {
                return static_cast<int>(i);
            }
        }
        int best = -1;
        double bestD = 2.0;
        for (size_t i = 0; i < list.size(); ++i)
        {
            const double d = std::max(std::abs(list[i].mx - g_cursorX), std::abs(list[i].my - g_cursorY));
            if (list[i].icon == g_cursorIcon && d < bestD)
            {
                bestD = d;
                best = static_cast<int>(i);
            }
        }
        return best;
    }

    // A quest symbol's name: the game writes it into #worldmap-controller-label when the symbol is hovered (the
    // label is shown only with a gamepad). The mod sends the hover itself and reads the label a few frames later.
    Rml::Element* g_hovered = nullptr;   // the symbol the pointer was moved onto
    int g_labelIn = 0;
    std::string g_labelBefore;

    std::string labelText()
    {
        Rml::ElementDocument* d = mapDocument();
        Rml::Element* l = d ? d->GetElementById("worldmap-controller-label") : nullptr;
        return l ? Util::squeeze(Rmlx::text(l, false)) : std::string();
    }

    // Where an element's middle is on screen, through the map's zoom and pan (transforms): Project takes a screen
    // point to the element's untransformed plane; for a scale and a shift two points give the whole mapping.
    bool screenOf(Rml::Element* e, float& x, float& y)
    {
        const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
        const float lx = at.x + e->GetOffsetWidth() / 2;
        const float ly = at.y + e->GetOffsetHeight() / 2;
        Rml::Vector2f p0(0, 0), p1(1000, 1000);
        if (!e->Project(p0) || !e->Project(p1) || std::abs(p1.x - p0.x) < 1e-3f || std::abs(p1.y - p0.y) < 1e-3f)
        {
            x = lx;
            y = ly;
            return true;
        }
        const float ax = (p1.x - p0.x) / 1000.f;
        const float ay = (p1.y - p0.y) / 1000.f;
        x = (lx - p0.x) / ax;
        y = (ly - p0.y) / ay;
        return true;
    }

    void hoverForName(Rml::Element* e)
    {
        g_labelIn = 0;
        if (!e || !e->IsClassSet("interactable"))
        {
            return;
        }
        float x = 0, y = 0;
        Rml::Context* ctx = Rml::GetContext(0);
        if (!ctx || !screenOf(e, x, y) || x < 0 || y < 0 || x >= ctx->GetDimensions().x || y >= ctx->GetDimensions().y)
        {
            LOG("WorldMap: symbol off screen ({:.0f}, {:.0f})", x, y);
            return;
        }
        g_labelBefore = labelText();
        Mouse::moveToUi(x, y);
        g_hovered = e;
        g_labelIn = 4;
    }

    void watchLabel()
    {
        if (g_labelIn <= 0 || --g_labelIn > 0)
        {
            return;
        }
        const std::string t = labelText();
        LOG("WorldMap: label '{}' (before '{}')", t, g_labelBefore);
        if (!t.empty() && t != g_labelBefore)
        {
            Speech::say(t, false, "map");
        }
    }

    void sayAt(const std::vector<Marker>& list, int i, const std::string& prefix)
    {
        if (list.empty())
        {
            g_hasCursor = false;
            Speech::say(prefix.empty() ? nothing() : prefix + ". " + nothing(), true, "map");
            return;
        }
        const int n = static_cast<int>(list.size());
        const size_t at = static_cast<size_t>((i % n + n) % n);
        const Marker& m = list[at];
        g_cursorIcon = m.icon;
        g_cursorEl = m.el;
        g_cursorX = m.mx;
        g_cursorY = m.my;
        g_hasCursor = true;
        bool named = false;
        const std::string text = describe(m, at, list.size(), list, &named);
        Speech::say(prefix.empty() ? text : prefix + ". " + text, true, "map");
        // What the game's records do not name and is no quest's (a soul stone, a place): the game's label, read
        // after the pointer went there. (With the gamepad the label names what is under the game's crosshair.)
        if (World::inputDevice() != 1 && !named && roleOf(m.icon) == QuestRole::None)
        {
            hoverForName(m.el);
        }
    }

    void step(int delta)
    {
        std::vector<Marker> list;
        if (!snapshot(list))
        {
            return;
        }
        const int i = indexOfCursor(list);
        sayAt(list, i < 0 ? 0 : i + delta, {});
    }

    // ---- With the gamepad -----------------------------------------------------------------------------------
    //
    // The game has a cursor of its own on the map then: the crosshair in the middle (#cursor). R2 / L2 put the next /
    // previous marker under it, the left stick moves the map under it, and the marker's name (a quest's) is in
    // #worldmap-controller-label. Cross acts on that marker: a teleporter takes the hero there, a quest symbol makes
    // the quest the one the compass follows. The mod says the marker under the crosshair when it changes, and its
    // own list's cursor goes there.
    constexpr float kCrosshairReach = 26.0f;   // context pixels
    std::string g_crossIcon;      // the marker under the crosshair in the last frame ("": none)
    double g_crossX = 0;
    double g_crossY = 0;
    float g_crossScreenX = 0;
    float g_crossScreenY = 0;
    int g_crossStable = 0;
    std::string g_crossSaid;      // the marker last said, as "icon x y"
    int g_crossNone = 0;

    // The label as far as the game shows it: for a marker without a name it is hidden and still holds the last
    // marker's name.
    std::string shownLabel()
    {
        Rml::ElementDocument* d = mapDocument();
        Rml::Element* l = d ? d->GetElementById("worldmap-controller-label") : nullptr;
        if (!l || !l->IsVisible(true))
        {
            return {};
        }
        const Rml::Property* opacity = l->GetProperty("opacity");
        if (opacity && opacity->Get<float>() <= 0.0f)
        {
            return {};
        }
        return Util::squeeze(Rmlx::text(l, true));
    }

    // Every marker, whatever the group.
    bool allMarkers(std::vector<Marker>& out)
    {
        const Group group = g_group;
        g_group = All;
        const bool ok = snapshot(out);
        g_group = group;
        return ok;
    }

    // The marker under the game's crosshair; -1 when none is.
    int underCrosshair(const std::vector<Marker>& list, float& sx, float& sy)
    {
        Rml::ElementDocument* doc = mapDocument();
        Rml::Context* ctx = Rml::GetContext(0);
        if (!doc || !ctx)
        {
            return -1;
        }
        float cx = ctx->GetDimensions().x / 2.0f;
        float cy = ctx->GetDimensions().y / 2.0f;
        // The crosshair (#cursor) is laid out at 50% / 50% and drawn shifted back by half its size: its layout
        // corner is the point it marks (measured: the chosen marker's middle is exactly there).
        if (Rml::Element* cross = doc->GetElementById("cursor"); cross && cross->IsVisible(true))
        {
            const Rml::Vector2f at = cross->GetAbsoluteOffset(Rml::BoxArea::Border);
            cx = at.x;
            cy = at.y;
        }
        int best = -1;
        float bestD = kCrosshairReach;
        for (size_t i = 0; i < list.size(); ++i)
        {
            float x = 0, y = 0;
            if (!screenOf(list[i].el, x, y))
            {
                continue;
            }
            const float d = std::hypot(x - cx, y - cy);
            if (d < bestD)
            {
                bestD = d;
                best = static_cast<int>(i);
                sx = x;
                sy = y;
            }
        }
        return best;
    }

    void followCrosshair()
    {
        std::vector<Marker> list;
        float sx = 0, sy = 0;
        const int i = allMarkers(list) ? underCrosshair(list, sx, sy) : -1;
        if (i < 0)
        {
            g_crossIcon.clear();
            g_crossStable = 0;
            if (++g_crossNone > 20)
            {
                g_crossSaid.clear();   // the same marker again later is news again
            }
            return;
        }
        g_crossNone = 0;
        const Marker& m = list[static_cast<size_t>(i)];
        const bool same = m.icon == g_crossIcon && std::abs(m.mx - g_crossX) < 2 && std::abs(m.my - g_crossY) < 2 &&
                          std::abs(sx - g_crossScreenX) < 0.75f && std::abs(sy - g_crossScreenY) < 0.75f;
        g_crossIcon = m.icon;
        g_crossX = m.mx;
        g_crossY = m.my;
        g_crossScreenX = sx;
        g_crossScreenY = sy;
        g_crossStable = same ? g_crossStable + 1 : 0;
        if (g_crossStable != 4)   // the map stands
        {
            return;
        }
        const std::string key = std::format("{} {:.0f} {:.0f}", m.icon, m.mx, m.my);
        if (key == g_crossSaid)
        {
            return;
        }
        g_crossSaid = key;
        g_cursorIcon = m.icon;
        g_cursorEl = m.el;
        g_cursorX = m.mx;
        g_cursorY = m.my;
        g_hasCursor = true;
        bool named = false;
        // "N of M" as Up/Down count it: within the group chosen, when the marker is in it.
        size_t number = static_cast<size_t>(i);
        size_t count = list.size();
        std::vector<Marker> group;
        if (g_group != All && snapshot(group))
        {
            for (size_t k = 0; k < group.size(); ++k)
            {
                if (group[k].el == m.el)
                {
                    number = k;
                    count = group.size();
                    break;
                }
            }
        }
        std::string text = describe(m, number, count, list, &named);
        // The game's label only for what is no quest's and has no name yet: for quests it names the nearest named
        // symbol within 20 map points, which need not be this one, and keeps an old name while hidden.
        const std::string label = named || roleOf(m.icon) != QuestRole::None ? std::string() : shownLabel();
        if (!label.empty())
        {
            text += ", " + label;
        }
        LOG("WorldMap: under the crosshair: {} at {:.0f},{:.0f} (screen {:.0f},{:.0f}), label '{}'", m.icon, m.mx, m.my, sx, sy, label);
        Speech::say(text, true, "map");
    }

    // The marker under the crosshair right now (not waiting for the map to stand); false when none is.
    bool crosshairMarker(Marker& out)
    {
        std::vector<Marker> list;
        float sx = 0, sy = 0;
        const int i = allMarkers(list) ? underCrosshair(list, sx, sy) : -1;
        if (i < 0)
        {
            return false;
        }
        out = list[static_cast<size_t>(i)];
        return true;
    }

    void targetMarker(const Marker& m)
    {
        World::Pos hp;
        if (World::heroPos(hp))
        {
            // The symbol's words as the list says them, with the quest's name where it has one.
            std::vector<Marker> all;
            allMarkers(all);
            bool named = false;
            std::string name = wordsOf(m, all, &named);
            Marker cross;
            if (!named && roleOf(m.icon) == QuestRole::None && World::inputDevice() == 1 && crosshairMarker(cross) &&
                cross.icon == m.icon && std::abs(cross.mx - m.mx) < 2 && std::abs(cross.my - m.my) < 2)
            {
                if (const std::string label = shownLabel(); !label.empty())
                {
                    name += ": " + label;
                }
            }
            // On the hero's height: the map has none.
            const World::Vec3 h = World::global(hp);
            if (m.kind->group == Quests && QuestGuide::figureAt(h.x + m.dx, h.y + m.dy, name))
            {
                return;   // the figure the symbol stands for, with its height
            }
            Guide::setPlace({h.x + m.dx, h.y + m.dy, h.z}, name);
            Guide::heightUnknown();
        }
    }

    void opened()
    {
        g_crossSaid.clear();
        g_crossIcon.clear();
        g_crossStable = 0;
        g_hasCursor = false;
        std::vector<Marker> list;
        snapshot(list);
        size_t unknown = 0;
        std::vector<Marker> raw;
        if (Rml::ElementDocument* doc = mapDocument())
        {
            bool haveSelf = false;
            Rml::Vector2f self;
            collectFrom(doc->GetElementById("worldmap-static-icons"), raw, haveSelf, self);
            collectFrom(doc->GetElementById("worldmap-dynamic-icons"), raw, haveSelf, self);
            for (const Marker& m : raw)
            {
                if (!m.kind)
                {
                    ++unknown;
                    LOG("WorldMap: unknown symbol '{}' at {:.0f},{:.0f}", m.icon, m.mx, m.my);
                }
                else if (Record r; roleOf(m.icon) == QuestRole::Target && readRecord(clickIndex(m.el), r))
                {
                    LOG("WorldMap: quest symbol {} at {:.0f},{:.0f}: '{}' quest {} (state {}) step {} (state {})", m.icon, m.mx, m.my,
                        r.name, r.quest, static_cast<int>(QuestState::of(r.quest)), r.step, static_cast<int>(QuestState::of(r.step)));
                }
            }
            LOG("WorldMap: {} markers ({} unknown), self {}", raw.size(), unknown, haveSelf ? "found" : "MISSING");
        }
        const long long shown = static_cast<long long>(list.size());
        Speech::say(std::format("{}, {}", Lang::format(Lang::plural(shown, "{} Markierung", "{} marker", "{} Markierungen", "{} markers"), shown),
                        groupName(g_group)),
            false, "map");
    }
}

bool WorldMap::active()
{
    return g_open;
}

bool WorldMap::install()
{
    if (g_mapFrame)
    {
        return true;
    }
    // The manager's fifth virtual function runs every frame while the map is open (+36c1b0 in the exe of
    // 26.11.2026): through it the mod learns where the manager is.
    g_managerVtable = GameCode::vtableOf("worldMapUiManager");
    const uintptr_t frameFn = g_managerVtable ? GameCode::followJumps(reinterpret_cast<const uintptr_t*>(g_managerVtable)[4]) : 0;
    if (!frameFn || !GameCode::readable(reinterpret_cast<const void*>(frameFn), 16))
    {
        LOG("WorldMap: the game's map manager was not found; quest names come from the tables alone");
        return false;
    }
    g_mapFrame = reinterpret_cast<MapFrameFn>(frameFn);
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(reinterpret_cast<void**>(&g_mapFrame), reinterpret_cast<void*>(&mapFrameHook));
    const bool ok = DetourTransactionCommit() == NO_ERROR;
    LOG("WorldMap: the map manager's frame function +{:x}: {}", frameFn - GameCode::base(), ok ? "hooked" : "hook FAILED");
    if (!ok)
    {
        g_mapFrame = nullptr;
    }
    return ok;
}

void WorldMap::step(int delta)
{
    ::step(delta);
}

void WorldMap::switchGroup(int delta)
{
    g_group = static_cast<Group>(((g_group + delta) % GroupCount + GroupCount) % GroupCount);
    std::vector<Marker> list;
    if (snapshot(list))
    {
        sayAt(list, 0, groupName(g_group));
    }
}

void WorldMap::sayCurrent()
{
    std::vector<Marker> list;
    if (snapshot(list))
    {
        const int i = indexOfCursor(list);
        sayAt(list, i < 0 ? 0 : i, {});
    }
}

void WorldMap::setTarget()
{
    // The marker becomes the guide's target. The cursor may be on a marker outside the group shown (the game's
    // crosshair put it there), so every marker is looked through.
    std::vector<Marker> list;
    const int i = allMarkers(list) ? indexOfCursor(list) : -1;
    if (i < 0)
    {
        Speech::say(Lang::tr("Erst eine Markierung wählen", "First choose a marker"), true, "map");
        return;
    }
    targetMarker(list[static_cast<size_t>(i)]);
}

void WorldMap::frame()
{
    const bool open = mapDocument() != nullptr && World::hero() != nullptr;
    if (open && !g_open)
    {
        g_open = true;
        opened();
    }
    g_open = open;
    if (!open)
    {
        g_hovered = nullptr;
        g_labelIn = 0;
        return;
    }
    watchLabel();
    if (World::inputDevice() == 1)
    {
        followCrosshair();
        // Cross alone on a quest symbol: the game makes the quest the one its compass follows, and the guide gets
        // the same target. (On a teleporter Cross travels; the guide is left alone there.)
        Marker m;
        if (Pad::pressedAlone(Pad::Cross) && crosshairMarker(m) && m.kind && m.kind->group == Quests)
        {
            LOG("WorldMap: Cross on a quest symbol ({}): the guide's target as well", m.icon);
            targetMarker(m);
        }
    }
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::repeated(VK_DOWN))
    {
        step(1);
    }
    else if (Keys::repeated(VK_UP))
    {
        step(-1);
    }
    else if (Keys::pressed(VK_RIGHT) || Keys::pressed(VK_LEFT))
    {
        switchGroup(Keys::pressed(VK_RIGHT) ? 1 : -1);
    }
    else if (Keys::pressed(VK_HOME))
    {
        std::vector<Marker> list;
        if (snapshot(list))
        {
            sayAt(list, 0, {});
        }
    }
    else if (Keys::pressed(VK_RETURN) && Keys::shift())
    {
        // The symbol's own click, as a mouse click on it would do (a teleporter: travel there; a quest: its entry).
        std::vector<Marker> list;
        if (!snapshot(list))
        {
            return;
        }
        const int i = indexOfCursor(list);
        if (i < 0)
        {
            Speech::say(Lang::tr("Erst mit den Pfeilen eine Markierung wählen", "First choose a marker with the arrows"), true, "map");
            return;
        }
        const Marker& m = list[static_cast<size_t>(i)];
        const std::string onclick = Rmlx::attr(m.el, "onclick");
        float x = 0, y = 0;
        Rml::Context* ctx = Rml::GetContext(0);
        const bool onScreen = ctx && screenOf(m.el, x, y) && x >= 0 && y >= 0 && x < ctx->GetDimensions().x &&
                              y < ctx->GetDimensions().y;
        LOG("WorldMap: click on {} ({}) at {:.0f},{:.0f}{}", m.icon, onclick, x, y, onScreen ? "" : " (off screen)");
        if (onclick.empty() && !m.el->IsClassSet("interactable") && m.icon != "teleporter_world")
        {
            Speech::say(Lang::tr("Nicht anklickbar", "Not clickable"), true, "map");
            return;
        }
        // The game takes the click where the real pointer is; off the shown part of the map only the event is left.
        if (onScreen)
        {
            Mouse::moveToUi(x, y);
            Mouse::click(0);
        }
        else
        {
            m.el->Click();
        }
    }
    else if (Keys::pressed(VK_RETURN))
    {
        setTarget();
    }
    else if (Keys::pressed(VK_END))
    {
        sayCurrent();
    }
}
