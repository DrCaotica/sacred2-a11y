#pragma once
#include <string>
#include <vector>

// Switching weapons (F1-F5 or the game's switch key): the new weapon slot is said with the weapon's name ("Waffe 2:
// Aufspießer"). The name comes from the game's tooltip: the mod moves the pointer onto the slot of the HUD's weapon
// bar for a moment and puts it back.
//
// With the gamepad (L2) the mod sends no mouse events and the game shows no tooltip in the world. The names said
// then are the ones the mod has seen for the items in that slot: in the tooltip of the weapon slot in the inventory,
// from the item that was put into the slot, or in the tooltip of a switch with the keyboard. They are kept in
// Sacred2A11y-weapons.txt, so they are known after a new start. An item the mod never saw a name of is said with a
// general word for its kind ("Großhammer").
namespace Weapons
{
    void frame();
    // The name of the item with this picture (an icon's "src") in a weapon slot (0-4). Ignored when the slot does
    // not hold that picture.
    void learn(int slot, const std::string& picture, const std::string& name);
    // The same from the item tooltips shown now (each has its item's picture), for the slot they belong to.
    void learnFromTooltips(int slot);
    // The pictures of the items in a weapon slot.
    std::vector<std::string> pictures(int slot);
    // What a weapon slot holds, by the names known ("Turmschild und Prügel"), "leer" when empty.
    std::string contents(int slot);
    // The name known for an item with this picture in any weapon slot of this hero, or a general word for its kind.
    std::string nameOf(const std::string& picture);
}
