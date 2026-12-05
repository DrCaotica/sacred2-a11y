#include "worldsounds.h"
#include "config.h"
#include "cues.h"
#include "directions.h"
#include "gamedata.h"
#include "queststate.h"
#include "hud.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "nearby.h"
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
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    // The carrier slave (creatures.txt id; named "Trägersklave" by the game).
    constexpr uint32_t kCarrierCreature = 1854;
    // "Far" for the sounds' pace and volume (world units, about 40 to the metre): the screen's reach.
    constexpr double kFar = 1600.0;
    constexpr double kHeightRange = 400.0;
    // The hero stops and shoots this much beyond his weapon's reach (measured with a bow: he stood 543 to 555 units
    // from the enemy; the reach is 525, the rest is the two figures' size).
    constexpr double kReachSlack = 20.0;
    // An enemy in reach stays "in reach" until he is this much farther: the hero stops right at the edge, and the
    // sound must not flip there.
    constexpr double kReachHold = 40.0;
    // An item that vanished within this reach of the hero was picked up.
    constexpr double kPickupReach = 160.0;

    bool g_on = true;
    bool g_configRead = false;

    struct Seen
    {
        std::string name;
        bool gold = false;
        bool nearHero = false;
    };
    std::unordered_map<uint32_t, Seen> g_items;     // ground items of the last tick, by ref
    std::unordered_map<uint32_t, std::string> g_labels;   // names from the game's labels (hud_AltText), by ref
    bool g_carrierHere = false;
    std::unordered_set<uint32_t> g_reached;         // the enemies in the weapon's reach at the last tick, by ref

    bool isAnimal(const GameData::Type* t)
    {
        return t && (t->subfamily == "SUBFAM_LIFE_ANIMAL" || t->subfamily == "SUBFAM_LIFE_ANIMAL_ATMO" ||
                        t->subfamily == "SUBFAM_LIFE_INSECT");
    }

    bool isHorse(const GameData::Type* t, const std::string& name)
    {
        if (t && t->subfamily == "SUBFAM_TRANSPORT_HORSE")
        {
            return true;
        }
        // By the name in the game's languages (de, en, fr "cheval", es "caballo", it "cavallo"), when the type is
        // not known.
        for (const char* word : {"Pferd", "Horse", "horse", "Ross", "heval", "aballo", "avallo"})
        {
            if (name.find(word) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    Cues::LoopKind itemKind(const GameData::Type* t, uint32_t blueprint)
    {
        if (t && t->classification == "CLF_GOLD")
        {
            return Cues::LoopKind::Gold;
        }
        if (t && t->classification == "CLF_POTION")
        {
            return Cues::LoopKind::Potion;
        }
        std::string n = GameData::blueprintName(blueprint);
        std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (n.find("legendary") != std::string::npos || n.find("unique") != std::string::npos ||
            n.find("unqiue") != std::string::npos || n.starts_with("set_") || n.starts_with("tset") ||
            n.starts_with("miniset") || n.find("_set_") != std::string::npos || n.starts_with("xbox_set"))
        {
            return Cues::LoopKind::ItemLegendary;
        }
        if (n.find("_rare") != std::string::npos)
        {
            return Cues::LoopKind::ItemRare;
        }
        if (n.find("_magic") != std::string::npos)
        {
            return Cues::LoopKind::ItemMagic;
        }
        return Cues::LoopKind::ItemNormal;
    }

    // The game's labels over things (shown while names are on, and briefly for new drops): "OnShowAltTextButtonDetails(49)"
    // and the name. Kept by ref so a picked-up item can be named.
    void readLabels()
    {
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_AltText"))
        {
            Rml::Element* b = d->GetElementById("text-content");
            if (!b)
            {
                continue;
            }
            const std::string on = Rmlx::attr(b, "onclick");
            const size_t open = on.find('(');
            if (open == std::string::npos)
            {
                continue;
            }
            const uint32_t ref = static_cast<uint32_t>(std::strtoul(on.c_str() + open + 1, nullptr, 10));
            const std::string t = Util::squeeze(Rmlx::text(b));
            if (!t.empty())
            {
                g_labels[ref] = t;
            }
        }
    }

    std::string itemName(const World::GroundItem& it, const GameData::Type* t)
    {
        if (const auto l = g_labels.find(it.ref); l != g_labels.end())
        {
            // Gold's label is only the amount ("6").
            if (t && t->classification == "CLF_GOLD" && l->second.find_first_not_of("0123456789.") == std::string::npos)
            {
                return Lang::format(Lang::tr("{} Gold", "{} gold"), l->second);
            }
            return l->second;
        }
        if (const std::string& n = GameData::blueprintText(it.blueprint); !n.empty())
        {
            return n;
        }
        if (t && t->classification == "CLF_GOLD")
        {
            return Lang::tr("Gold", "Gold");
        }
        if (t)
        {
            if (std::string g = GameData::genericName(t->classification); !g.empty())
            {
                return g;
            }
        }
        return Lang::tr("Gegenstand", "Item");
    }

    // A quest to take from this person now (offered: "?") or one to report to them (done: "!"), as the game's quest
    // states say. Without the states (not found): every quest giver of the tables.
    // Why a person counts as having a quest, once per person and reason (for the log).
    void logQuestReason(uint32_t taskId, uint32_t quest, int state, const char* why)
    {
        static std::unordered_map<uint32_t, uint64_t> said;
        const uint64_t key = (static_cast<uint64_t>(quest) << 8) | static_cast<uint8_t>(state);
        if (auto [it, fresh] = said.try_emplace(taskId, key); fresh || it->second != key)
        {
            it->second = key;
            LOG("WorldSounds: task creature {} has a quest: quest {} is in state {} ({})", taskId, quest, state, why);
        }
    }

    bool hasQuestNow(uint32_t taskId)
    {
        const GameData::CreatureQuests* q = GameData::questsOf(taskId);
        if (!q)
        {
            return false;
        }
        bool known = false;
        for (uint32_t id : q->gives)
        {
            const QuestState::State st = QuestState::of(id);
            known |= st != QuestState::Unknown;
            if (st == QuestState::PrecondsFulfilled || st == QuestState::PreTaskDialog)
            {
                logQuestReason(taskId, id, st, "to give");
                return true;
            }
        }
        for (uint32_t id : q->takes)
        {
            const QuestState::State st = QuestState::of(id);
            known |= st != QuestState::Unknown;
            if (st == QuestState::TaskFulfilled)
            {
                logQuestReason(taskId, id, st, "to report");
                return true;
            }
        }
        if (!known && !q->gives.empty())
        {
            logQuestReason(taskId, q->gives.front(), -1, "no state known");
            return true;
        }
        return false;
    }

    struct View
    {
        World::Vec3 hero;
        int layer = 0;
        double heroY = 0;    // the hero's place on the screen (projection y)
    };

    // Where a thing sounds from: false when it is off the screen (out of the player's view) or on another level.
    // `thing`: a chest, a door, an item on the ground, a soul stone - only as far and as much higher or lower as a
    // seeing player makes it out (WorldSounds::thingInView).
    bool place(const View& v, const World::Vec3& at, int layer, float& pan, float& height, float& distance, bool thing = false)
    {
        if (layer != v.layer || std::abs(at.z - v.hero.z) > kHeightRange || (thing && !WorldSounds::thingInView(v.hero, at)))
        {
            return false;
        }
        double nx = 0, ny = 0;
        if (!World::toScreen({at.x, at.y, at.z + 30}, nx, ny) || std::abs(nx) > 1.0 || std::abs(ny) > 1.0)
        {
            return false;
        }
        const double d = std::hypot(at.x - v.hero.x, at.y - v.hero.y);
        // Nothing sounds from farther than 40 m, on the screen or not: with the camera looking far over the land the
        // screen reaches 150 m, and in a region full of kobolds 148 enemies sounded at once, the nearest 17 m away
        // (seen on 29.11.2026; within 40 m there were 11).
        if (d > kFar)
        {
            return false;
        }
        pan = static_cast<float>(std::clamp(nx, -1.0, 1.0));
        height = static_cast<float>(std::clamp((ny - v.heroY) * 1.5, -1.0, 1.0));
        distance = static_cast<float>(std::clamp(d / kFar, 0.0, 1.0));
        return true;
    }

    void silence()
    {
        Cues::setSources({});
        Cues::setObjectLoops({});
        g_reached.clear();
    }

    void tick()
    {
        World::Pos hp;
        if (!World::heroPos(hp))
        {
            return;
        }
        View v;
        v.hero = World::global(hp);
        v.layer = hp.sz;
        double hx = 0;
        if (!World::toScreen({v.hero.x, v.hero.y, v.hero.z + 30}, hx, v.heroY))
        {
            v.heroY = 0;
        }
        std::vector<Cues::Source> sources;
        float pan = 0, height = 0, distance = 0;

        // People and enemies.
        const double reach = World::weaponReach();
        int inReach = 0;
        std::unordered_set<uint32_t> reached;
        bool carrier = false;
        uint32_t carrierRef = 0;
        World::Vec3 carrierAt;
        for (const World::Creature& c : World::creatures())
        {
            const GameData::Type* t = GameData::type(c.type);
            if (c.creatureId == kCarrierCreature)
            {
                carrier = true;
                carrierRef = c.ref;
                carrierAt = c.at;
            }
            Cues::Kind kind;
            if (!c.active)
            {
                continue;   // not placed by the game yet: nothing a seeing player has on his screen
            }
            if (c.hostile)
            {
                kind = Cues::Kind::Enemy;
                if (reach > 0 && WorldSounds::inReach(v.hero, v.layer, c, reach + (g_reached.contains(c.ref) ? kReachHold : 0.0)))
                {
                    kind = Cues::Kind::EnemyInRange;
                    reached.insert(c.ref);
                }
            }
            else
            {
                const bool horse = isHorse(t, c.name);
                if (isAnimal(t) && !horse)
                {
                    continue;
                }
                if (!horse && c.taskId == 0 && c.creatureId != kCarrierCreature)
                {
                    continue;   // a passer-by without a word to say
                }
                kind = hasQuestNow(c.taskId) ? Cues::Kind::QuestNpc : Cues::Kind::Npc;
            }
            // People only on the ground the hero stands on, like chests: the village elder of Schlehenfurt sounded on
            // the ground floor of his house, 5.8 m under him, with nobody there to talk to. Enemies from above and
            // below as before (an archer on a rock shoots).
            const bool person = kind == Cues::Kind::QuestNpc || kind == Cues::Kind::Npc;
            if (place(v, c.at, c.layer, pan, height, distance, person))
            {
                sources.push_back({c.ref, kind, pan, height, distance});
                inReach += kind == Cues::Kind::EnemyInRange;
            }
        }
        g_reached.swap(reached);

        // Chests and barrels not opened yet; doors; mounts. Soul stones: a loop of their own (below).
        std::vector<Cues::LoopSource> loops;
        for (const World::WorldObject& o : World::worldObjects())
        {
            Cues::Kind kind;
            if (WorldSounds::isSoulStone(o))
            {
                if (place(v, o.at, o.layer, pan, height, distance, true))
                {
                    loops.push_back({0x40000000u | o.ref, Cues::LoopKind::Soulstone, pan, height, distance});
                }
                continue;
            }
            if (o.cls == "cEntityMount")
            {
                kind = Cues::Kind::Npc;
            }
            else if (WorldSounds::isContainer(o))
            {
                kind = Cues::Kind::Container;
            }
            else if (o.cls == "cEntityDoor")
            {
                kind = Cues::Kind::Door;   // doors of houses (FAMILY_DOOR, SUBFAM_INTERN_DOOR): clicked, they open
            }
            else
            {
                continue;
            }
            if (place(v, o.at, o.layer, pan, height, distance, true))
            {
                sources.push_back({0x40000000u | o.ref, kind, pan, height, distance});
            }
        }
        if (Config::settings.logLevel >= 2)
        {
            // How many of each kind sound now (enemy, npc, quest npc, container), for tests.
            static std::string said;
            int n[4] = {};
            for (const Cues::Source& s : sources)
            {
                n[s.kind == Cues::Kind::Enemy || s.kind == Cues::Kind::EnemyInRange ? 0
                    : s.kind == Cues::Kind::Npc                                       ? 1
                    : s.kind == Cues::Kind::QuestNpc                                  ? 2
                                                                                      : 3]++;
            }
            const std::string t = std::format("enemies {} (in reach {}, weapon reach {:.0f}) npcs {} quest {} containers {} soul stones {}",
                n[0], inReach, reach, n[1], n[2], n[3], loops.size());
            if (t != said)
            {
                said = t;
                LOG("WorldSounds: {}", t);
            }
        }
        Cues::setSources(std::move(sources));

        // Items on the ground, and what was picked up.
        readLabels();
        std::unordered_set<uint32_t> now;
        for (const World::GroundItem& it : World::groundItems())
        {
            const GameData::Type* t = GameData::type(it.type);
            const Cues::LoopKind kind = itemKind(t, it.blueprint);
            now.insert(it.ref);
            Seen& s = g_items[it.ref];
            s.name = itemName(it, t);
            s.gold = kind == Cues::LoopKind::Gold;
            s.nearHero = it.layer == v.layer && std::hypot(it.at.x - v.hero.x, it.at.y - v.hero.y) < kPickupReach &&
                         std::abs(it.at.z - v.hero.z) < 200;
            if (place(v, it.at, it.layer, pan, height, distance, true))
            {
                loops.push_back({it.ref, kind, pan, height, distance});
            }
        }
        Cues::setObjectLoops(std::move(loops));
        for (auto i = g_items.begin(); i != g_items.end();)
        {
            if (now.contains(i->first))
            {
                ++i;
                continue;
            }
            if (i->second.nearHero)
            {
                LOG("WorldSounds: picked up '{}' (ref {})", i->second.name, i->first);
                Speech::say(Lang::format(Lang::tr("Aufgehoben: {}", "Picked up: {}"), i->second.name), false, "pickup");
            }
            g_labels.erase(i->first);
            i = g_items.erase(i);
        }

        // The carrier slave comes (X) and goes.
        if (carrier != g_carrierHere)
        {
            g_carrierHere = carrier;
            if (carrier)
            {
                Nearby::select(carrierRef);
                const std::string where = Directions::place(carrierAt.x - v.hero.x, carrierAt.y - v.hero.y);
                Speech::say(Lang::format(Lang::tr("Trägersklave da, {}. J öffnet die Spielertruhe", "Carrier slave here, {}. J opens the player chest"),
                                where),
                    false, "carrier");
            }
            else
            {
                Speech::say(Lang::tr("Trägersklave fort", "Carrier slave gone"), false, "carrier");
            }
        }
    }
}

void WorldSounds::frame()
{
    if (!g_configRead)
    {
        g_configRead = true;
        g_on = Config::settings.worldSounds;
    }
    if (Keys::pressed('V') && Keys::shift() && !Keys::ctrl() && !Keys::alt() && Keys::gameHasFocus() && !Menu::active() &&
        World::hero())
    {
        g_on = !g_on;
        Speech::say(g_on ? Lang::tr("Umgebungsklänge an", "World sounds on") : Lang::tr("Umgebungsklänge aus", "World sounds off"),
            true, "worldsounds");
        if (!g_on)
        {
            silence();
        }
    }
    static ULONGLONG last = 0;
    static bool active = false;
    const ULONGLONG now = GetTickCount64();
    if (now - last < 150)
    {
        return;
    }
    last = now;
    if (!World::hero())
    {
        // Loading another save or the main menu: refs are indexes into the entity list and mean other things in the
        // next world. Forget them, or the first tick there reports "picked up" for every item that stood near.
        g_items.clear();
        g_labels.clear();
        g_carrierHere = false;
    }
    if (!g_on || !GameData::ready() || Menu::active() || !World::hero() || Hud::quiet())
    {
        if (active)
        {
            silence();
            active = false;
        }
        return;
    }
    active = true;
    tick();
}

bool WorldSounds::thingInView(const World::Vec3& hero, const World::Vec3& at)
{
    // The camera's view has no far end, and a point on a rock above or in a hollow below is "on the screen" as well:
    // a chest was listed and heard from 100 m away. A seeing player makes out a chest up to about 40 m, on the ground
    // he stands on: within 3 m of his height, and a quarter of the distance more for a slope.
    const double d = std::hypot(at.x - hero.x, at.y - hero.y);
    return d <= kFar && std::abs(at.z - hero.z) <= std::min(kHeightRange, 120.0 + 0.25 * d);
}

bool WorldSounds::inReach(const World::Vec3& hero, int layer, const World::Creature& c, double reach)
{
    if (reach <= 0 || !c.hostile || !c.active || c.layer != layer)
    {
        return false;
    }
    // The distance alone, as the game decides it: the navigation mesh's obstacles do not stop a shot (tried in the
    // game: from the soul stone's platform, ringed by obstacle outlines, the hero shot an enemy 7 m away without a
    // step). Whether a house wall stops one was not tried.
    return std::abs(c.at.z - hero.z) <= kHeightRange && std::hypot(c.at.x - hero.x, c.at.y - hero.y) <= reach + kReachSlack;
}

bool WorldSounds::hasQuest(uint32_t taskId)
{
    return taskId != 0 && hasQuestNow(taskId);
}

std::string WorldSounds::itemName(const World::GroundItem& item)
{
    return ::itemName(item, GameData::type(item.type));
}

namespace
{
    // The types of the things one can use, from scripts\server\worldobjects.txt (the editor's name of each placed
    // object and its type). The soul stone at the dryad's start (type 9641) is a cEntityObject of the world list.
    enum Landmark { NoLandmark, SoulStone, Portal, PlayerChest, RuneStone, Altar, Book, Console, Switch };
    Landmark landmarkOf(uint32_t type)
    {
        switch (type)
        {
        case 8265: case 9639: case 9640: case 9641: case 11721: return SoulStone;     // "Respawn-Stone"
        case 7544: case 8682: case 8684: case 8685: case 998: return Portal;          // "Portal", "WOOB_SHIP_PORTAL"
        case 8957: return PlayerChest;                                                // "Spielerkiste"
        case 8765: case 8766: case 12455: case 12456: return RuneStone;               // "Runenstein"
        case 1443: case 4038: case 4040: return Altar;                                // "Altar Attribute"
        case 2934: case 622: return Book;                                             // "Buch"
        case 1894: case 1895: case 1907: case 1908: case 1909: case 1910: case 1911: return Console;   // "T-Energie-Konsole"
        case 7040: return Switch;                                                     // "Schalter ..."
        default: return NoLandmark;
        }
    }
}

bool WorldSounds::isSoulStone(const World::WorldObject& o)
{
    return landmarkOf(o.type) == SoulStone;
}

std::string WorldSounds::landmarkName(uint32_t type)
{
    // The statues of the six gods (models "statues/b_statues-forens01" ... "-tesla02", two shapes each): the game
    // shows "Benutzen" at them (seen at the temple of the gods in Schlehenfurt on 29.11.2026, type 3515).
    if (type >= 3514 && type <= 3525)
    {
        static const char* gods[] = {"Forens", "Kybele", "Ker", "Kuan", "Lumen", "Testa"};
        return Lang::format(Lang::tr("Götterstatue {}", "Statue of {}"), gods[(type - 3514) / 2]);
    }
    switch (landmarkOf(type))
    {
    case SoulStone: return Lang::tr("Seelenstein", "Resurrection monolith");
    case Portal: return Lang::tr("Portal", "Portal");
    case PlayerChest: return Lang::tr("Spielertruhe", "Player chest");
    case RuneStone: return Lang::tr("Runenstein", "Rune stone");
    case Altar: return Lang::tr("Altar", "Altar");
    case Book: return Lang::tr("Buch", "Book");
    case Console: return Lang::tr("Konsole", "Console");
    case Switch: return Lang::tr("Schalter", "Switch");
    default: return {};
    }
}

bool WorldSounds::isContainer(const World::WorldObject& o)
{
    // Only the openable kinds (models "..._op"): SUBFAM_STATIC_CHEST, _BARREL, _BOX ... The same shapes as decoration
    // (SUBFAM_INTERN_STATIC) cannot be opened. +0x138 is 14 while shut, 0 once opened.
    const GameData::Type* t = GameData::type(o.type);
    if (o.cls != "cEntityObject" || !t || o.closed == 0)
    {
        return false;
    }
    static const char* kKinds[] = {"SUBFAM_STATIC_CHEST", "SUBFAM_STATIC_BARREL", "SUBFAM_STATIC_BOX", "SUBFAM_STATIC_COFFIN",
        "SUBFAM_STATIC_SARCOPHAGUS", "SUBFAM_STATIC_HAMPER", "SUBFAM_STATIC_JUG"};
    for (const char* k : kKinds)
    {
        if (t->subfamily == k)
        {
            return true;
        }
    }
    return false;
}

std::string WorldSounds::containerName(const World::WorldObject& o)
{
    const GameData::Type* t = GameData::type(o.type);
    const std::string sub = t ? t->subfamily : std::string();
    if (sub == "SUBFAM_STATIC_BARREL") return Lang::tr("Fass", "Barrel");
    if (sub == "SUBFAM_STATIC_BOX") return Lang::tr("Kiste", "Box");
    if (sub == "SUBFAM_STATIC_COFFIN") return Lang::tr("Sarg", "Coffin");
    if (sub == "SUBFAM_STATIC_SARCOPHAGUS") return Lang::tr("Sarkophag", "Sarcophagus");
    if (sub == "SUBFAM_STATIC_HAMPER") return Lang::tr("Korb", "Basket");
    if (sub == "SUBFAM_STATIC_JUG") return Lang::tr("Krug", "Jug");
    return Lang::trc("container", "Truhe", "Chest");
}
