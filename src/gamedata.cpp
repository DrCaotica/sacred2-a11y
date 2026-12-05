#include "gamedata.h"
#include "lang.h"
#include "log.h"
#include "util.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    std::atomic<bool> g_ready{false};
    bool g_started = false;

    std::unordered_map<uint32_t, std::string> g_texts;
    std::unordered_map<uint32_t, GameData::Type> g_types;
    std::unordered_map<uint32_t, std::string> g_blueprints;
    std::unordered_set<uint32_t> g_givers;
    std::unordered_map<std::string, std::string> g_generic;   // "2H_SWORD" -> first name
    const std::string kEmpty;

    // Item names of named blueprints: the text key is the hash of this prefix and the blueprint id (found by
    // matching global.res: 1144 of 2539 blueprints, e.g. 57 "Schwacher Heiltrank", 3111 "Kal'durs Erbe").
    constexpr uint32_t kBlueprintNamePrefix = 549065396u;

    std::string readAll(const std::wstring& path)
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    template <class T>
    T rd(const std::string& d, size_t at)
    {
        T v{};
        if (at + sizeof v <= d.size())
        {
            std::memcpy(&v, d.data() + at, sizeof v);
        }
        return v;
    }

    void appendUtf8(std::string& out, uint32_t cp)
    {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    }

    // global.res: "L10C", version, n, m; uint32[n]; m entries {key, bit offset, length}; node count, nodes {uint16
    // child0, uint16 child1, uint32 code point}; then the Huffman bit stream (lowest bit first, 0 = child0).
    void loadTexts(const std::wstring& path)
    {
        const std::string d = readAll(path);
        if (d.size() < 16 || d.compare(0, 4, "L10C") != 0)
        {
            LOG("GameData: {} not readable", Util::utf8(path));
            return;
        }
        const uint32_t n = rd<uint32_t>(d, 8);
        const uint32_t m = rd<uint32_t>(d, 12);
        const size_t table = 16 + 4ull * n;
        const size_t tree = table + 12ull * m;
        const uint32_t count = rd<uint32_t>(d, tree);
        struct Node { uint16_t c0, c1; uint32_t cp; };
        std::vector<Node> nodes(count);
        for (uint32_t i = 0; i < count; ++i)
        {
            const size_t at = tree + 4 + 8ull * i;
            nodes[i] = {rd<uint16_t>(d, at), rd<uint16_t>(d, at + 2), rd<uint32_t>(d, at + 4)};
        }
        const size_t base = (tree + 4 + 8ull * count) * 8;
        const size_t bits = d.size() * 8;
        g_texts.reserve(m);
        for (uint32_t i = 0; i < m; ++i)
        {
            const size_t e = table + 12ull * i;
            const uint32_t key = rd<uint32_t>(d, e);
            size_t b = base + rd<uint32_t>(d, e + 4);
            const uint32_t length = rd<uint32_t>(d, e + 8);
            std::string s;
            bool ok = true;
            for (uint32_t k = 0; k < length && ok; ++k)
            {
                uint32_t node = 0;
                while (node < count && (nodes[node].c0 || nodes[node].c1))
                {
                    if (b >= bits)
                    {
                        ok = false;
                        break;
                    }
                    node = ((static_cast<uint8_t>(d[b >> 3]) >> (b & 7)) & 1) ? nodes[node].c1 : nodes[node].c0;
                    ++b;
                }
                if (ok && node < count)
                {
                    appendUtf8(s, nodes[node].cp);
                }
            }
            if (ok)
            {
                g_texts.emplace(key, std::move(s));
            }
        }
    }

    // A quoted value after `key` within [from, to): key = "VALUE".
    std::string quoted(const std::string& t, size_t from, size_t to, const char* key)
    {
        size_t at = t.find(key, from);
        if (at == std::string::npos || at >= to)
        {
            return {};
        }
        const size_t q1 = t.find('"', at);
        const size_t q2 = q1 == std::string::npos ? q1 : t.find('"', q1 + 1);
        return q2 == std::string::npos || q2 >= to ? std::string() : t.substr(q1 + 1, q2 - q1 - 1);
    }

    // itemtype.txt: "newItemType = { ... subfamily = "..", classification = "..", ... }" then
    // "mgr.typeCreate(N, newItemType);".
    void loadTypes(const std::wstring& path)
    {
        const std::string t = readAll(path);
        const std::string mark = "mgr.typeCreate(";
        size_t blockStart = 0;
        for (size_t at = t.find(mark); at != std::string::npos; at = t.find(mark, at + 1))
        {
            const uint32_t id = static_cast<uint32_t>(std::strtoul(t.c_str() + at + mark.size(), nullptr, 10));
            const size_t begin = t.rfind("newItemType = {", at);
            if (begin != std::string::npos && begin >= blockStart)
            {
                GameData::Type ty;
                ty.subfamily = quoted(t, begin, at, "subfamily");
                ty.classification = quoted(t, begin, at, "classification");
                ty.flags = quoted(t, begin, at, "flags");
                // logicBox = { minx=.., miny=.., minz=.., maxx=.., maxy=.., maxz=.. }
                const size_t box = t.find("logicBox", begin);
                if (box != std::string::npos && box < at)
                {
                    static const char* keys[6] = {"minx=", "miny=", "minz=", "maxx=", "maxy=", "maxz="};
                    bool ok = true;
                    for (int k = 0; k < 6 && ok; ++k)
                    {
                        const size_t v = t.find(keys[k], box);
                        ok = v != std::string::npos && v < at;
                        if (ok)
                        {
                            ty.box[k] = static_cast<float>(std::strtod(t.c_str() + v + 5, nullptr));
                        }
                    }
                    ty.hasBox = ok;
                }
                g_types[id] = std::move(ty);
            }
            blockStart = at;
        }
    }

    // blueprint.txt: "newBlueprint = {\n  id = 57,\n  name = "potion_heal_small", ...".
    void loadBlueprints(const std::wstring& path)
    {
        const std::string t = readAll(path);
        const std::string mark = "newBlueprint = {";
        for (size_t at = t.find(mark); at != std::string::npos; at = t.find(mark, at + 1))
        {
            const size_t idAt = t.find("id =", at);
            const size_t next = t.find(mark, at + 1);
            if (idAt == std::string::npos || (next != std::string::npos && idAt > next))
            {
                continue;
            }
            const uint32_t id = static_cast<uint32_t>(std::strtoul(t.c_str() + idAt + 4, nullptr, 10));
            g_blueprints[id] = quoted(t, idAt, next == std::string::npos ? t.size() : next, "name =");
        }
    }

    std::unordered_map<uint32_t, GameData::Quest> g_quests;
    std::unordered_map<uint32_t, GameData::Place> g_taskCreatures;
    std::unordered_map<uint32_t, GameData::Place> g_taskItems;
    std::unordered_set<uint32_t> g_droppedItems;   // task items that enemies drop (no place of their own)
    std::vector<GameData::Passage> g_passages;
    std::unordered_map<uint32_t, GameData::CreatureQuests> g_byCreature;

    // The block that starts at `open` (the position of its "{"): [open, the matching "}"].
    size_t blockEnd(const std::string& t, size_t open, size_t limit)
    {
        int depth = 0;
        for (size_t i = open; i < limit; ++i)
        {
            if (t[i] == '{') ++depth;
            else if (t[i] == '}' && --depth == 0) return i;
        }
        return limit;
    }

    // "name = {" inside [from, to): the block's range, false when missing.
    bool subBlock(const std::string& t, size_t from, size_t to, const char* name, size_t& begin, size_t& end)
    {
        const size_t at = t.find(name, from);
        if (at == std::string::npos || at >= to)
        {
            return false;
        }
        begin = t.find('{', at);
        if (begin == std::string::npos || begin >= to)
        {
            return false;
        }
        end = blockEnd(t, begin, to);
        return true;
    }

    // Every number after `key` in [from, to) ("taskcreature = 2981").
    void numbersAfter(const std::string& t, size_t from, size_t to, const char* key, std::vector<uint32_t>& out)
    {
        const size_t n = std::strlen(key);
        for (size_t at = t.find(key, from); at != std::string::npos && at < to; at = t.find(key, at + n))
        {
            size_t p = at + n;
            while (p < to && (t[p] == ' ' || t[p] == '=' || t[p] == '{'))
            {
                ++p;
            }
            const uint32_t v = static_cast<uint32_t>(std::strtoul(t.c_str() + p, nullptr, 10));
            if (v)
            {
                out.push_back(v);
            }
        }
    }

    double numberAfter(const std::string& t, size_t from, size_t to, const char* key)
    {
        const size_t at = t.find(key, from);
        if (at == std::string::npos || at >= to)
        {
            return 0;
        }
        const size_t eq = t.find('=', at);
        return eq == std::string::npos || eq >= to ? 0 : std::strtod(t.c_str() + eq + 1, nullptr);
    }

    // An area: "p1 = { x = .., y = .., z = .., layer = .. }, p2 = { ... }": its middle.
    bool areaMiddle(const std::string& t, size_t from, size_t to, GameData::Place& out)
    {
        size_t b1, e1, b2, e2;
        if (!subBlock(t, from, to, "p1 =", b1, e1) || !subBlock(t, e1, to, "p2 =", b2, e2))
        {
            return false;
        }
        out.x = (numberAfter(t, b1, e1, "x =") + numberAfter(t, b2, e2, "x =")) / 2;
        out.y = (numberAfter(t, b1, e1, "y =") + numberAfter(t, b2, e2, "y =")) / 2;
        out.z = 0;
        out.layer = static_cast<int>(numberAfter(t, b1, e1, "layer ="));
        return out.x != 0 || out.y != 0;
    }

    // A position block of quest.txt, in either of its two forms: "{ sx, sy, layer , x, y, height, turn }" (a sector
    // and the place in it) or "{ x = .., y = .., z = .., layer = .. }" (world coordinates). Checked against living
    // figures: Zamanar (8242, { 21,27,0 , 2850.900,861.852,99.691 }) stands at (70051, 87262, 100).
    bool position(const std::string& t, size_t pb, size_t pe, GameData::Place& out)
    {
        size_t first = pb + 1;
        while (first < pe && std::isspace(static_cast<unsigned char>(t[first])))
        {
            ++first;
        }
        if (first < pe && (std::isdigit(static_cast<unsigned char>(t[first])) || t[first] == '-'))
        {
            double v[6] = {};
            const char* p = t.c_str() + first;
            for (double& x : v)
            {
                char* next = nullptr;
                x = std::strtod(p, &next);
                p = next;
                while (*p == ',' || std::isspace(static_cast<unsigned char>(*p)))
                {
                    ++p;
                }
            }
            out = {v[0] * 3200.0 + v[3], v[1] * 3200.0 + v[4], v[5], static_cast<int>(v[2])};
        }
        else
        {
            out = {numberAfter(t, pb, pe, "x ="), numberAfter(t, pb, pe, "y ="), numberAfter(t, pb, pe, "z ="),
                static_cast<int>(numberAfter(t, pb, pe, "layer ="))};
        }
        return out.x != 0 || out.y != 0;
    }

    // creatures.txt: mgr.createCreature { id = N, itemtype_id = M, name = "Helf_interact_combatmaster", ... }. Kept:
    // the names of those one trades with ("..._interact_..." and the quest traders).
    std::unordered_map<uint32_t, std::string> g_creatureNames;
    // ... and what is more than an ordinary monster: creature id -> monstertype (1 elite, 2 boss).
    std::unordered_map<uint32_t, int> g_monsterTypes;
    // The creature (creatures.txt id) a task creature is, for those placed under the ground.
    std::vector<std::pair<GameData::Place, uint32_t>> g_caveTaskCreatures;
    std::vector<GameData::BossPlace> g_bossPlaces;

    void loadCreatures(const std::wstring& path)
    {
        const std::string t = readAll(path);
        const std::string mark = "mgr.createCreature {";
        for (size_t at = t.find(mark); at != std::string::npos; at = t.find(mark, at + mark.size()))
        {
            const size_t open = at + mark.size() - 1;
            const size_t end = std::min(t.size(), open + 400);   // id and name are the block's first lines
            const uint32_t id = static_cast<uint32_t>(numberAfter(t, open, end, "id ="));
            // monstertype = 0 | 1 (elite) | 2 (boss), further down in the block.
            if (id)
            {
                const size_t close = blockEnd(t, open, t.size());
                const int kind = static_cast<int>(numberAfter(t, open, close, "monstertype ="));
                if (kind > 0)
                {
                    g_monsterTypes[id] = kind;
                }
            }
            const size_t n = t.find("name = \"", open);
            if (!id || n == std::string::npos || n >= end)
            {
                continue;
            }
            const size_t from = n + 8;
            const size_t to = t.find('"', from);
            if (to == std::string::npos || to >= end)
            {
                continue;
            }
            std::string name = t.substr(from, to - from);
            for (char& c : name)
            {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            if (name.find("interact") != std::string::npos || name.find("trader") != std::string::npos)
            {
                g_creatureNames[id] = std::move(name);
            }
        }
    }

    // The quests that follow a quest (see GameData::followers).
    std::unordered_map<uint32_t, std::vector<uint32_t>> g_followers;

    // Things of the world a quest sends the hero to (questReach stations): quest id, world object id.
    std::vector<std::pair<uint32_t, uint32_t>> g_reachObjects;

    // worldobjects.txt: mgr.addWorldObject( ID, { px=, py=, pz=, sx=, sy=, sz=, ... }) - the place in its sector and the
    // level. Only the things quests name are looked up.
    void loadReachObjects(const std::wstring& path)
    {
        if (g_reachObjects.empty())
        {
            return;
        }
        const std::string t = readAll(path);
        int found = 0;
        for (const auto& [quest, object] : g_reachObjects)
        {
            const std::string mark = std::format("mgr.addWorldObject( {},", object);
            const size_t at = t.find(mark);
            const size_t open = at == std::string::npos ? at : t.find('{', at);
            if (open == std::string::npos)
            {
                continue;
            }
            const size_t end = blockEnd(t, open, t.size());
            GameData::Place p;
            p.x = numberAfter(t, open, end, "sx=") * 3200.0 + numberAfter(t, open, end, "px=");
            p.y = numberAfter(t, open, end, "sy=") * 3200.0 + numberAfter(t, open, end, "py=");
            p.z = numberAfter(t, open, end, "pz=");
            p.layer = static_cast<int>(numberAfter(t, open, end, "sz="));
            if (const auto q = g_quests.find(quest); q != g_quests.end())
            {
                q->second.areas.push_back(p);
                ++found;
            }
        }
        LOG("GameData: {} of {} world objects of quests placed", found, g_reachObjects.size());
    }

    // quest.txt: quest.createQuest(N, { ... }), quest.createTaskCreature(N, { position = ... }),
    // quest.createTaskItem(N, { position = ... }).
    void loadQuests(const std::wstring& path)
    {
        const std::string t = readAll(path);
        const auto each = [&](const std::string& mark, auto&& f) {
            for (size_t at = t.find(mark); at != std::string::npos; at = t.find(mark, at + mark.size()))
            {
                const uint32_t id = static_cast<uint32_t>(std::strtoul(t.c_str() + at + mark.size(), nullptr, 10));
                const size_t open = t.find('{', at);
                if (open == std::string::npos)
                {
                    break;
                }
                f(id, open, blockEnd(t, open, t.size()));
            }
        };
        each("quest.createTaskCreature(", [&](uint32_t id, size_t b, size_t e) {
            size_t pb, pe;
            GameData::Place place;
            if (subBlock(t, b, e, "position =", pb, pe) && position(t, pb, pe, place))
            {
                g_taskCreatures[id] = place;
                if (place.layer != 0)
                {
                    g_caveTaskCreatures.emplace_back(place, static_cast<uint32_t>(numberAfter(t, b, e, "creature =")));
                }
            }
        });
        each("quest.createTaskItem(", [&](uint32_t id, size_t b, size_t e) {
            size_t pb, pe;
            GameData::Place place;
            if (subBlock(t, b, e, "position =", pb, pe) && position(t, pb, pe, place))
            {
                g_taskItems[id] = place;
            }
        });
        // Whom a finished quest is reported to: the creature named in reportcompletion_to; without one the giver,
        // but only when the quest asks for a report (report_required = 1) and no other quest continues it. A part
        // of a chain ("Der Koboldkoenig 1v3") stays "fulfilled" in the game while the next part runs, and its giver
        // has nothing to say then (seen in the game on 29.11.2026: Thelal sounded as a quest giver and did not talk).
        std::unordered_set<uint32_t> continued;
        std::vector<std::pair<uint32_t, uint32_t>> toGiver;   // quest, giver: reported to the giver unless continued
        each("quest.createQuest(", [&](uint32_t id, size_t b, size_t e) {
            GameData::Quest q;
            size_t sb, se;
            if (subBlock(t, b, e, "questgiver = {", sb, se))
            {
                std::vector<uint32_t> g;
                numbersAfter(t, sb, se, "taskcreature", g);
                if (!g.empty())
                {
                    q.giver = g.front();
                    g_givers.insert(q.giver);
                }
            }
            {
                std::vector<uint32_t> r;
                numbersAfter(t, b, e, "reportcompletion_to", r);
                q.reportTo = r.empty() ? 0 : r.front();
            }
            if (subBlock(t, b, e, "questKill = {", sb, se))
            {
                numbersAfter(t, sb, se, "taskcreature", q.creatures);
            }
            if (subBlock(t, b, e, "questRescue = {", sb, se))
            {
                size_t vb, ve;
                if (subBlock(t, sb, se, "victims = {", vb, ve))
                {
                    // victim0 ... victim8 occur in quest.txt (18 quests have a third one).
                    for (int k = 0; k < 16; ++k)
                    {
                        numbersAfter(t, vb, ve, std::format("victim{} =", k).c_str(), q.creatures);
                    }
                    q.rescue = !q.creatures.empty();
                }
            }
            if (subBlock(t, b, e, "questCollect = {", sb, se))
            {
                // drop0 = { taskitem = 167, dropper0 = { taskcreature = 1174, dropchance = 100 }, dropper1 = ... }:
                // the item comes from those who drop it - only droppers with a chance count (in "Das beste
                // Omelette" one robber of six drops the herb pouch, the others 0). Such an item lies nowhere: its
                // createTaskItem position is only a placeholder (86750, 84850 there, where nothing is).
                bool anyDrop = false;
                for (int d = 0; d < 16; ++d)
                {
                    size_t db, de;
                    if (!subBlock(t, sb, se, std::format("drop{} = {{", d).c_str(), db, de))
                    {
                        continue;
                    }
                    anyDrop = true;
                    std::vector<uint32_t> item;
                    numbersAfter(t, db, de, "taskitem", item);
                    bool dropped = false;
                    for (int k = 0; k < 16; ++k)
                    {
                        size_t kb, ke;
                        if (!subBlock(t, db, de, std::format("dropper{} = {{", k).c_str(), kb, ke))
                        {
                            continue;
                        }
                        std::vector<uint32_t> who;
                        numbersAfter(t, kb, ke, "taskcreature", who);
                        if (!who.empty() && numberAfter(t, kb, ke, "dropchance") > 0)
                        {
                            q.creatures.push_back(who.front());
                            dropped = true;
                        }
                    }
                    q.items.insert(q.items.end(), item.begin(), item.end());
                    if (dropped)
                    {
                        g_droppedItems.insert(item.begin(), item.end());
                    }
                }
                if (!anyDrop)
                {
                    numbersAfter(t, sb, se, "taskcreature", q.creatures);
                    numbersAfter(t, sb, se, "taskitem", q.items);
                }
            }
            if (subBlock(t, b, e, "questReach = {", sb, se))
            {
                // A station is an area, or a figure to go to ("stations0 = { taskcreature = 7988 }": the smith's
                // apprentice sends the hero to the robbers' leader), a task item, or a thing of the world
                // (worldobjects.txt, resolved after loading).
                numbersAfter(t, sb, se, "taskcreature", q.creatures);
                numbersAfter(t, sb, se, "taskitem", q.items);
                {
                    std::vector<uint32_t> objects;
                    numbersAfter(t, sb, se, "worldobject", objects);
                    for (uint32_t o : objects)
                    {
                        g_reachObjects.emplace_back(id, o);
                    }
                }
                // stations0 = { ... p1, p2 ... }, stations1 ...
                for (size_t from = sb; from < se;)
                {
                    size_t xb, xe;
                    if (!subBlock(t, from, se, "stations", xb, xe))
                    {
                        break;
                    }
                    GameData::Place p;
                    if (areaMiddle(t, xb, xe, p))
                    {
                        q.areas.push_back(p);
                    }
                    from = xe + 1;
                }
            }
            if (subBlock(t, b, e, "target_area = {", sb, se))
            {
                GameData::Place p;
                if (areaMiddle(t, sb, se, p))
                {
                    q.areas.push_back(p);
                }
            }
            if (q.giver)
            {
                g_byCreature[q.giver].gives.push_back(id);
            }
            {
                std::vector<uint32_t> c;
                numbersAfter(t, b, e, "continues_quest_id", c);
                if (!c.empty() && c.front() != 0)
                {
                    continued.insert(c.front());
                    q.continues = c.front();
                }
                std::vector<uint32_t> entry;
                numbersAfter(t, b, e, "continues_bookentry", entry);
                q.bookEntry = entry.empty() ? 0 : entry.front();
            }
            {
                // precond_quest0 = { quest_dbid = 1065, queststate = 9 }: this quest comes after that one.
                std::vector<uint32_t> before;
                numbersAfter(t, b, e, "quest_dbid", before);
                for (uint32_t pre : before)
                {
                    g_followers[pre].push_back(id);
                }
            }
            if (q.reportTo)
            {
                g_byCreature[q.reportTo].takes.push_back(id);
            }
            else if (q.giver)
            {
                std::vector<uint32_t> r;
                numbersAfter(t, b, e, "report_required", r);
                if (!r.empty() && r.front() == 1)
                {
                    toGiver.emplace_back(id, q.giver);
                }
            }
            g_quests[id] = std::move(q);
        });
        for (const auto& [id, giver] : toGiver)
        {
            if (!continued.contains(id))
            {
                g_byCreature[giver].takes.push_back(id);
            }
        }
    }

    // triggervolumes.txt: mgr.addTriggerVolume({ pos="x,y,z", ..., onenter = "teleport:sector(sx,sy,layer);dest(x,y,z);" },
    // sx,sy,layer) - the volume's place in its sector, and where it puts the hero.
    void loadPassages(const std::wstring& path)
    {
        const std::string t = readAll(path);
        const std::string mark = "mgr.addTriggerVolume(";
        for (size_t at = t.find(mark); at != std::string::npos; at = t.find(mark, at + mark.size()))
        {
            const size_t open = t.find('{', at);
            if (open == std::string::npos)
            {
                break;
            }
            const size_t end = blockEnd(t, open, t.size());
            const size_t pos = t.find("pos=\"", open);
            const size_t tele = t.find("teleport:sector(", open);
            if (pos == std::string::npos || pos > end || tele == std::string::npos || tele > end)
            {
                continue;
            }
            double px = 0, py = 0, pz = 0, dx = 0, dy = 0, dz = 0;
            int sx = 0, sy = 0, sl = 0, tx = 0, ty = 0, tl = 0;
            if (std::sscanf(t.c_str() + pos, "pos=\"%lf,%lf,%lf", &px, &py, &pz) != 3 ||
                std::sscanf(t.c_str() + tele, "teleport:sector(%d,%d,%d);dest(%lf,%lf,%lf)", &tx, &ty, &tl, &dx, &dy, &dz) != 6 ||
                std::sscanf(t.c_str() + end, "} , %d , %d , %d", &sx, &sy, &sl) != 3)
            {
                continue;
            }
            // How far the volume reaches on the ground: ext="42.922,42.922,60.620" are the half sides of its box (a
            // cave's mouth: about 2 by 2 by 3 m), turned any way; rad="85.787" the sphere around all of it.
            double rad = 0;
            double ex = 0, ey = 0, ez = 0;
            if (const size_t e = t.find("ext=\"", open); e != std::string::npos && e < end &&
                std::sscanf(t.c_str() + e, "ext=\"%lf,%lf,%lf", &ex, &ey, &ez) == 3)
            {
                rad = std::hypot(ex, ey);
            }
            else if (const size_t r = t.find("rad=\"", open); r != std::string::npos && r < end)
            {
                std::sscanf(t.c_str() + r, "rad=\"%lf", &rad);
            }
            g_passages.push_back({{sx * 3200.0 + px, sy * 3200.0 + py, pz, sl}, {tx * 3200.0 + dx, ty * 3200.0 + dy, dz, tl}, rad, ez});
        }
    }

    // Itemnames.csv (Latin-1): "NGCLF_2H_SWORD;Bihänder,1;Großklinge,2;...".
    void loadGeneric(const std::wstring& path)
    {
        std::istringstream in(readAll(path));
        std::string line;
        while (std::getline(in, line))
        {
            const size_t semi = line.find(';');
            if (semi == std::string::npos || line.compare(0, 6, "NGCLF_") != 0)
            {
                continue;
            }
            const size_t comma = line.find_first_of(",;\r", semi + 1);
            std::string word;
            for (char c : line.substr(semi + 1, comma == std::string::npos ? std::string::npos : comma - semi - 1))
            {
                appendUtf8(word, static_cast<uint8_t>(c));
            }
            g_generic[line.substr(6, semi - 6)] = word;
        }
    }

    void run()
    {
        const std::wstring dir = Util::gameDir();
        const std::wstring locale = dir + L"\\locale\\" + Lang::gameLocale();
        loadTexts(locale + L"\\global.res");
        loadTypes(dir + L"\\scripts\\shared\\itemtype.txt");
        loadBlueprints(dir + L"\\scripts\\server\\blueprint.txt");
        loadQuests(dir + L"\\scripts\\server\\quest.txt");
        loadCreatures(dir + L"/scripts/server/creatures.txt");
        // Where the tables put a boss under the ground (a task creature whose creature has monstertype 2).
        for (const auto& [place, creature] : g_caveTaskCreatures)
        {
            const auto kind = g_monsterTypes.find(creature);
            if (kind != g_monsterTypes.end() && kind->second == 2)
            {
                g_bossPlaces.push_back({place, creature});
            }
        }
        LOG("GameData: {} creatures that are elite or boss, {} bosses placed under the ground", g_monsterTypes.size(), g_bossPlaces.size());
        loadReachObjects(dir + L"\\scripts\\server\\worldobjects.txt");
        loadPassages(dir +L"\\scripts\\server\\triggervolumes.txt");
        LOG("GameData: {} passages between layers", g_passages.size());
        loadGeneric(locale + L"\\Itemnames.csv");
        LOG("GameData: {} texts, {} types, {} blueprints, {} quests, {} quest givers, {} task creatures, {} item classes",
            g_texts.size(), g_types.size(), g_blueprints.size(), g_quests.size(), g_givers.size(), g_taskCreatures.size(), g_generic.size());
        g_ready = true;
    }
}

void GameData::start()
{
    if (g_started)
    {
        return;
    }
    g_started = true;
    std::thread(run).detach();
}

bool GameData::ready()
{
    return g_ready;
}

uint32_t GameData::textKey(uint32_t prefix, uint32_t number)
{
    uint32_t h = prefix;
    for (char c : std::to_string(number))
    {
        h = h * 113u + static_cast<uint8_t>(c);
    }
    return h;
}

const std::string& GameData::text(uint32_t key)
{
    if (!g_ready)
    {
        return kEmpty;
    }
    const auto it = g_texts.find(key);
    return it == g_texts.end() ? kEmpty : it->second;
}

const GameData::Type* GameData::type(uint32_t id)
{
    if (!g_ready)
    {
        return nullptr;
    }
    const auto it = g_types.find(id);
    return it == g_types.end() ? nullptr : &it->second;
}

const std::string& GameData::blueprintName(uint32_t id)
{
    if (!g_ready)
    {
        return kEmpty;
    }
    const auto it = g_blueprints.find(id);
    return it == g_blueprints.end() ? kEmpty : it->second;
}

const std::string& GameData::blueprintText(uint32_t id)
{
    return text(textKey(kBlueprintNamePrefix, id));
}

uint32_t GameData::blueprintId(const std::string& name)
{
    if (!g_ready)
    {
        return 0;
    }
    static std::unordered_map<std::string, uint32_t> byName;   // filled once (g_blueprints is not changed after loading)
    if (byName.empty())
    {
        for (const auto& [id, n] : g_blueprints)
        {
            byName.emplace(n, id);
        }
    }
    const auto it = byName.find(name);
    return it == byName.end() ? 0 : it->second;
}

const std::vector<uint32_t>& GameData::followers(uint32_t id)
{
    static const std::vector<uint32_t> none;
    if (!g_ready)
    {
        return none;
    }
    const auto it = g_followers.find(id);
    return it == g_followers.end() ? none : it->second;
}

int GameData::monsterType(uint32_t creatureId)
{
    const auto it = g_ready ? g_monsterTypes.find(creatureId) : g_monsterTypes.end();
    return it == g_monsterTypes.end() ? 0 : it->second;
}

const std::vector<GameData::BossPlace>& GameData::bossPlaces()
{
    static const std::vector<BossPlace> none;
    return g_ready ? g_bossPlaces : none;
}

std::string GameData::job(uint32_t creatureId)
{
    if (!g_ready)
    {
        return {};
    }
    const auto it = g_creatureNames.find(creatureId);
    if (it == g_creatureNames.end())
    {
        return {};
    }
    const std::string& n = it->second;
    const auto has = [&](const char* word) { return n.find(word) != std::string::npos; };
    if (has("combatmaster") || has("combomaster")) return Lang::tr("Kombomeister", "combo master");
    if (has("blacksmith")) return Lang::tr("Schmied", "blacksmith");
    if (has("goldsmith")) return Lang::tr("Goldschmied", "goldsmith");
    if (has("horsetrader") || has("unicorntrader")) return Lang::tr("Pferdehändler", "horse trader");
    if (has("merchant") || has("_trader_")) return Lang::tr("Händler", "merchant");
    return {};
}

bool GameData::questGiver(uint32_t taskId)
{
    return g_ready && taskId && g_givers.contains(taskId);
}

std::string GameData::genericName(const std::string& classification)
{
    if (!g_ready || !classification.starts_with("CLF_"))
    {
        return {};
    }
    const std::string key = classification.substr(4);
    if (const auto it = g_generic.find(key); it != g_generic.end())
    {
        return it->second;
    }
    // The item classes are finer than the name table's: CLF_HELMET_OPEN -> HELMET_..., CLF_ARM_SCALE -> BRACERS_...
    std::string head = key.substr(0, key.find('_'));
    static const std::pair<const char*, const char*> kAlias[] = {{"ARM", "BRACERS"}, {"HEAD", "HELMET"}, {"VOLLHELM", "HELMET"},
        {"KAPPE", "COWL"}, {"MUTZE", "COWL"}, {"REIF", "HELMET"}, {"ROBE", "CHEST"}, {"PLATEMAIL", "CHEST"}, {"SCALEMAIL", "CHEST"},
        {"RINGMAIL", "CHEST"}, {"CHAINMAIL", "CHEST"}, {"LEATHERMAIL", "CHEST"}, {"HORSEBOW", "SHORTBOW"}, {"BATTERY", "BATTERY"},
        {"T", "BRACERS"}};
    for (const auto& [from, to] : kAlias)
    {
        if (head == from)
        {
            head = to;
        }
    }
    for (const auto& [k, v] : g_generic)
    {
        if (k == head || k.starts_with(head + "_"))
        {
            return v;
        }
    }
    return {};
}

const GameData::Quest* GameData::quest(uint32_t id)
{
    if (!g_ready)
    {
        return nullptr;
    }
    const auto it = g_quests.find(id);
    return it == g_quests.end() ? nullptr : &it->second;
}

std::string GameData::questTitle(uint32_t id, uint32_t heroType)
{
    if (!g_ready || !id)
    {
        return {};
    }
    // The key is the hash (h = h * 113 + byte, from 0) of the name the game builds (its builder: +70ebf0).
    const auto lookUp = [](const std::string& name) -> const std::string& {
        uint32_t h = 0;
        for (char c : name)
        {
            h = h * 113u + static_cast<uint8_t>(c);
        }
        return text(h);
    };
    static const char* kClass[] = {"", "SE", "DR", "SW", "IN", "HE", "TG", "DM"};
    const std::string cls = heroType < std::size(kClass) ? kClass[heroType] : "";
    // The quest's log book entry, the quest itself, then the quests it continues (a part of a chain has no title of
    // its own: "Büro Megaquest" stands for some thirty talks), last what follows it.
    std::vector<uint32_t> entries;
    const auto add = [&](uint32_t start) {
        uint32_t at = start;
        for (int hop = 0; hop < 5 && at; ++hop)
        {
            const Quest* q = quest(at);
            if (q && q->bookEntry)
            {
                entries.push_back(q->bookEntry);
            }
            entries.push_back(at);
            at = q ? q->continues : 0;
        }
    };
    add(id);
    for (uint32_t after : followers(id))
    {
        add(after);
    }
    for (uint32_t entry : entries)
    {
        const std::string base = "QUEST_" + std::to_string(entry) + "_TITLE";
        if (const std::string& plain = lookUp(base); !plain.empty())
        {
            return plain;
        }
        if (!cls.empty())
        {
            for (const std::string& name : {base + "_" + cls, base + "_GOOD_" + cls, base + "_BAD_" + cls})
            {
                if (const std::string& t = lookUp(name); !t.empty())
                {
                    return t;
                }
            }
        }
    }
    return {};
}

std::vector<uint32_t> GameData::questsNaming(uint32_t taskId)
{
    std::vector<uint32_t> out;
    if (!g_ready || !taskId)
    {
        return out;
    }
    for (const auto& [id, q] : g_quests)
    {
        if (q.reportTo == taskId || q.giver == taskId || std::find(q.creatures.begin(), q.creatures.end(), taskId) != q.creatures.end())
        {
            out.push_back(id);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool GameData::taskCreaturePlace(uint32_t id, Place& out)
{
    const auto it = g_ready ? g_taskCreatures.find(id) : g_taskCreatures.end();
    if (it == g_taskCreatures.end())
    {
        return false;
    }
    out = it->second;
    return true;
}

bool GameData::taskCreatureAt(double x, double y, double radius, uint32_t& id, Place& out)
{
    if (!g_ready)
    {
        return false;
    }
    double best = radius;
    bool found = false;
    for (const auto& [task, p] : g_taskCreatures)
    {
        const double d = std::hypot(p.x - x, p.y - y);
        if (p.layer == 0 && d < best)
        {
            best = d;
            id = task;
            out = p;
            found = true;
        }
    }
    return found;
}

bool GameData::taskItemPlace(uint32_t id, Place& out)
{
    if (g_ready && g_droppedItems.contains(id))
    {
        return false;   // dropped by an enemy: the tables' position is a placeholder
    }
    const auto it = g_ready ? g_taskItems.find(id) : g_taskItems.end();
    if (it == g_taskItems.end())
    {
        return false;
    }
    out = it->second;
    return true;
}

const std::vector<GameData::Passage>& GameData::passages()
{
    static const std::vector<Passage> none;
    return g_ready ? g_passages : none;
}

const GameData::CreatureQuests* GameData::questsOf(uint32_t taskId)
{
    if (!g_ready || !taskId)
    {
        return nullptr;
    }
    const auto it = g_byCreature.find(taskId);
    return it == g_byCreature.end() ? nullptr : &it->second;
}
