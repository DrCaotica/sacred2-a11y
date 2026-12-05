#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The game's own tables, read once on a thread of their own (ready() tells when):
// - locale\<language>\global.res: every text by its key (docs/Welt.md "Namen"); the UI's TranslateString knows only
//   part of them.
// - scripts\shared\itemtype.txt: per type id its subfamily and classification ("SUBFAM_LIFE_ANIMAL", "CLF_POTION").
// - scripts\server\blueprint.txt: per blueprint id its name ("Sword_2h_normal", "unique_axe_1h_Kaldur"); an item
//   instance keeps its blueprint at +0x164.
// - scripts\server\quest.txt: the task creatures that give a quest (questgiver.taskcreature).
// - locale\<language>\Itemnames.csv: a generic name per item class (NGCLF_2H_SWORD -> "Bihänder").
namespace GameData
{
    void start();
    bool ready();

    // The game's text for a key; empty when there is none.
    const std::string& text(uint32_t key);
    // h = h * 113 + byte over the decimal number, from a prefix's hash (the game's text keys).
    uint32_t textKey(uint32_t prefixHash, uint32_t number);

    struct Type
    {
        std::string subfamily;
        std::string classification;
        std::string flags;          // "FLAG_ISENTERABLE + ..." ("0" when none)
        float box[6] = {};          // logicBox: min x, y, z, max x, y, z (object coordinates)
        bool hasBox = false;
    };
    // Null when unknown (or not loaded yet).
    const Type* type(uint32_t id);

    // The blueprint's name in the tables ("Sword_2h_normal"); empty when unknown.
    const std::string& blueprintName(uint32_t id);
    // The blueprint's own item name, for named items (sets, uniques, potions); empty for generated names.
    const std::string& blueprintText(uint32_t id);
    // The id of the blueprint of that name ("rune_dr_nm_rindenhaut"); 0 when there is none. Game thread only.
    uint32_t blueprintId(const std::string& name);

    bool questGiver(uint32_t taskId);
    // What a person does for the hero, by the creature's id (creatures.txt, the creature's name there:
    // "Helf_interact_combatmaster"): "Kombomeister", "Schmied", "Goldschmied", "Pferdehändler", "Händler". Empty for
    // everybody else.
    std::string job(uint32_t creatureId);
    // The quests a task creature gives (as questgiver) and those reported to it (reportcompletion_to, or the giver
    // when the quest names nobody else).
    struct CreatureQuests
    {
        std::vector<uint32_t> gives;
        std::vector<uint32_t> takes;
    };
    const CreatureQuests* questsOf(uint32_t taskId);

    // A place in world coordinates (x east, y north as the mod uses them; z the height, 0 when the table has none).
    struct Place
    {
        double x = 0;
        double y = 0;
        double z = 0;
        int layer = 0;
    };
    // What a quest (one step of a log book entry) points at, from quest.txt.
    struct Quest
    {
        std::vector<uint32_t> creatures;   // task creatures to kill, rescue or take a drop from
        std::vector<uint32_t> items;       // task items to collect
        std::vector<Place> areas;          // places to reach (questReach stations, target_area)
        uint32_t reportTo = 0;             // the task creature to report to (reportcompletion_to)
        uint32_t giver = 0;                // the quest giver (questgiver.taskcreature)
        bool rescue = false;               // the creatures are victims to find (and to bring back)
        uint32_t bookEntry = 0;            // the log book entry this step belongs to (continues_bookentry), 0: itself
        uint32_t continues = 0;            // the quest this one continues (continues_quest_id), 0: none
    };
    // Null when the quest is unknown.
    const Quest* quest(uint32_t id);
    // The quest's title as the log book and the map show it ("Die streunende Katze"): the text QUEST_<n>_TITLE of
    // its log book entry, for some quests with the hero's class behind it (QUEST_1287_TITLE_SW "Zurück!").
    // `heroType`: the hero's item type (+0xB0: 1 Seraphim, 2 Dryad, 3 Shadow Warrior, 4 Inquisitor, 5 High Elf,
    // 6 Temple Guardian, 7 Dragon Mage; 0 unknown). Empty when the game has no title for it.
    std::string questTitle(uint32_t id, uint32_t heroType);
    // The quests that name a task creature: as the one to report to, the giver, or one to go to, kill or rescue.
    std::vector<uint32_t> questsNaming(uint32_t taskId);
    // The quests that come after this one: those that name it as a precondition (precond_quest: quest_dbid).
    const std::vector<uint32_t>& followers(uint32_t id);
    // Where a task creature / task item is placed by the tables (createTaskCreature / createTaskItem). False for a
    // task item that enemies drop (questCollect droppers): its position in the tables is only a placeholder.
    bool taskCreaturePlace(uint32_t id, Place& out);
    bool taskItemPlace(uint32_t id, Place& out);
    // The task creature the tables place nearest to a point of the surface, within `radius` (a quest symbol of the
    // map stands on its figure's place, and the map has no heights).
    bool taskCreatureAt(double x, double y, double radius, uint32_t& id, Place& out);

    // A way from one layer to another (a cave's mouth, its way out, stairs between cave levels): stepping on `from`
    // puts the hero at `to` (scripts\server\triggervolumes.txt, the volumes with "teleport:").
    struct Passage
    {
        Place from;
        Place to;
        double radius = 0;   // the volume reaches this far around `from` on the ground (its box's half diagonal)
        double height = 0;   // ... and this far up and down from it (0: not known)
    };
    const std::vector<Passage>& passages();

    // What a creature is (creatures.txt monstertype): 0 an ordinary one, 1 an elite, 2 a boss.
    int monsterType(uint32_t creatureId);
    // Where the tables put a boss under the ground (quest.txt createTaskCreature with a creature of monstertype 2).
    // Whether it stands there depends on the quests; the place's height is 0 in some.
    struct BossPlace
    {
        Place at;
        uint32_t creature = 0;
    };
    const std::vector<BossPlace>& bossPlaces();

    // A generic word for an item classification ("CLF_2H_SWORD" -> "Bihänder"); empty when none.
    std::string genericName(const std::string& classification);
}
