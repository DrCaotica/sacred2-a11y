#include "worldmap.h"
#include "config.h"
#include "pad.h"
#include "questguide.h"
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
#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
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
        {"active_mq", Quests, "Hauptquest, Ziel", "main quest, target"},
        {"active_sq", Quests, "Nebenquest, Ziel", "side quest, target"},
        {"active_cq", Quests, "Klassenquest, Ziel", "class quest, target"},
        {"inactive_sq", Quests, "Nebenquest, Ziel, nicht verfolgt", "side quest, target, not tracked"},
        {"inactive_cq", Quests, "Klassenquest, Ziel, nicht verfolgt", "class quest, target, not tracked"},
        {"questionmark_mq", Quests, "Fragezeichen, Hauptquest", "question mark, main quest"},
        {"questionmark_sq", Quests, "Fragezeichen, Nebenquest", "question mark, side quest"},
        {"questionmark_cq", Quests, "Fragezeichen, Klassenquest", "question mark, class quest"},
        {"exclamationmark_mq", Quests, "Ausrufezeichen, Hauptquest", "exclamation mark, main quest"},
        {"exclamationmark_sq", Quests, "Ausrufezeichen, Nebenquest", "exclamation mark, side quest"},
        {"exclamationmark_cq", Quests, "Ausrufezeichen, Klassenquest", "exclamation mark, class quest"},
        {"off_map_mq", Quests, "Hauptquest, Ziel außerhalb der Karte", "main quest, target off the map"},
        {"off_map_sq", Quests, "Nebenquest, Ziel außerhalb der Karte", "side quest, target off the map"},
        {"off_map_cq", Quests, "Klassenquest, Ziel außerhalb der Karte", "class quest, target off the map"},
        {"quest_won_sq", Quests, "Quest gewonnen", "quest won"},
        {"quest_lost_sq", Quests, "Quest verloren", "quest lost"},
        {"killtarget", Quests, "Questziel: besiegen", "quest target: defeat"},
        {"protecttarget", Quests, "Questziel: beschützen", "quest target: protect"},
        {"trigger", Quests, "Questort", "quest place"},
        {"area", Quests, "Questgebiet", "quest area"},
        {"item", Quests, "Questgegenstand", "quest item"},
        {"beacon", Quests, "Markierung", "beacon"},
        {"trader", People, "Händler", "trader"},
        {"blacksmith", People, "Schmied", "blacksmith"},
        {"priest", People, "Priester", "priest"},
        {"combomaster", People, "Kombomeister", "combo master"},
        {"horsetrader", People, "Pferdehändler", "horse trader"},
        {"mercenary", People, "Söldner", "mercenary"},
        {"captain", People, "Kapitän", "captain"},
        {"teleporter_world", Travel, "Teleporter", "teleporter"},
        {"teleporter_world_inactive", Travel, "Teleporter, nicht aktiviert", "teleporter, not activated"},
        {"teleporter_ship", Travel, "Schiff", "ship"},
        // The game's own words: "am zuletzt aktivierten Seelenstein auferstanden" / "resurrection monolith".
        {"respawnstone_active", Travel, "Seelenstein, aktiviert", "resurrection monolith, activated"},
        {"respawnstone_inactive", Travel, "Seelenstein, nicht aktiviert", "resurrection monolith, not activated"},
        {"dungeonentrance", Travel, "Eingang", "entrance"},
        {"playerchest", Travel, "Truhe", "chest"},
        {"enemy_pawn", Enemies, "Gegner", "enemy"},
        {"enemy_champion", Enemies, "Champion", "champion"},
        {"enemy_boss", Enemies, "Boss", "boss"},
        {"enemy_hero", Enemies, "feindlicher Held", "enemy hero"},
        {"neutral_hero", Party, "neutraler Held", "neutral hero"},
        {"ally_hero", Party, "Mitspieler", "fellow player"},
        {"ally_hireling", Party, "Begleiter", "companion"},
        {"ally_minion", Party, "Diener", "minion"},
        {"corpse", Party, "Leiche", "corpse"},
    };

    const char* groupName(Group g)
    {
        switch (g)
        {
        case All: return Lang::tr("Alles", "Everything");
        case Quests: return Lang::tr("Quests", "Quests");
        case People: return Lang::tr("Händler und Lehrer", "Traders and teachers");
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

    std::string describe(const Marker& m, size_t index, size_t count)
    {
        std::string s = std::format("{}, {}, {} {} {}", Lang::tr(m.kind->de, m.kind->en), Directions::place(m.dx, m.dy),
            index + 1, Lang::tr("von", "of"), count);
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
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (list[i].icon == g_cursorIcon && std::abs(list[i].mx - g_cursorX) < 2 && std::abs(list[i].my - g_cursorY) < 2)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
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
        g_cursorX = m.mx;
        g_cursorY = m.my;
        g_hasCursor = true;
        const std::string text = describe(m, at, list.size());
        Speech::say(prefix.empty() ? text : prefix + ". " + text, true, "map");
        if (World::inputDevice() != 1)   // with the gamepad the label names what is under the game's crosshair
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
        g_cursorX = m.mx;
        g_cursorY = m.my;
        g_hasCursor = true;
        std::string text = describe(m, static_cast<size_t>(i), list.size());
        const std::string label = shownLabel();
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
            // The symbol's words, with the name the game shows for the marker under its crosshair (a quest's).
            std::string name = Lang::tr(m.kind->de, m.kind->en);
            Marker cross;
            if (World::inputDevice() == 1 && crosshairMarker(cross) && cross.icon == m.icon && std::abs(cross.mx - m.mx) < 2 &&
                std::abs(cross.my - m.my) < 2)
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
            }
            LOG("WorldMap: {} markers ({} unknown), self {}", raw.size(), unknown, haveSelf ? "found" : "MISSING");
        }
        Speech::say(std::format("{} {}, {}", list.size(), Lang::tr("Markierungen", "markers"), groupName(g_group)), false, "map");
    }
}

bool WorldMap::active()
{
    return g_open;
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
