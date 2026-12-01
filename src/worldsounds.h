#pragma once
// What is on the screen around the hero, heard, each from its place (panned to its side, lower when it lies below
// the hero on the screen, i.e. behind him, quieter and slower the farther): only what the camera shows counts (the
// player's view), on the hero's level.
//
// - People one can talk to (task creatures, the carrier slave, horses): Objects\NPC.wav; those who give a quest
//   (quest.txt questgiver): NPC-Quest.wav. Animals say nothing.
// - Enemies: Objects\Enemy.wav. With a ranged weapon in the hero's hand (bow, blowgun, throwing weapon, mage staff),
//   an enemy the weapon reaches from where he stands (he shoots without a step): two rising notes instead (or
//   Objects\Enemy_InRange.wav).
// - Chests and barrels not opened yet: Objects\Chest.wav.
// - Items on the ground, looped: Gold.wav, Potion_loop.wav, Item_Loop_Normal / Magic / Rare / Legendary.wav (by the
//   item's blueprint: "_magic", "_rare", unique / set / legendary).
// - Picking an item up says it ("Aufgehoben: Kriegsklinge").
// - The carrier slave (X) is said when he comes and becomes the target of J (a click opens the player chest).
//
// Shift+V turns these sounds on and off ([Sound] WorldSounds in the ini).
#include "world.h"

#include <string>

namespace WorldSounds
{
    void frame();
    // An item's name: from the game's label when one was seen, its blueprint's name, a generic word for its kind.
    // True when the hero's ranged weapon reaches this enemy from where he stands: within `reach` (World::weaponReach;
    // 0, a melee weapon: never), on his level.
    bool inReach(const World::Vec3& hero, int layer, const World::Creature& c, double reach);
    // True when a thing (a chest, an item on the ground, a door, a soul stone) is near enough and near enough the
    // hero's height to be made out by a seeing player: up to 40 m, within 3 m of his height plus a quarter of the
    // distance. Being on the screen is asked besides.
    bool thingInView(const World::Vec3& hero, const World::Vec3& at);
    std::string itemName(const World::GroundItem& item);
    // True when this person (quest.txt task creature id) has a quest to give now ("?") or one to report to ("!"),
    // as the game's quest states say: the one who sounds as NPC-Quest.wav.
    bool hasQuest(uint32_t taskId);
    // A soul stone (resurrection monolith), activated or not: Objects\Soulstone.wav, looped.
    bool isSoulStone(const World::WorldObject& o);
    // A word for a thing of the world list one can use, by its type: "Seelenstein", "Portal", "Spielertruhe",
    // "Runenstein", "Altar", "Buch", "Konsole", "Schalter". Empty for everything else.
    std::string landmarkName(uint32_t type);
    // A chest or barrel not opened yet (a container that still holds something).
    bool isContainer(const World::WorldObject& o);
    // "Truhe" / "Fass".
    std::string containerName(const World::WorldObject& o);
}
