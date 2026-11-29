#pragma once
#include <string>
// The inventory window (I): the backpack as a grid, cell by cell, and the equipment slots, each read with the game's
// own tooltip (name, values, bonuses, set, price, what the mouse buttons do).
//
// Tab / Shift+Tab: area (backpack, equipment, buttons and filters). In the backpack the arrows move cell by cell
// (over an item's other cells in one step); in the equipment Up/Down go through the slots. Home / End: first / last.
// The mod moves the real mouse pointer onto the cell, so the game shows its tooltip and J or Enter (left click: pick
// up, put down) and N (right click: use, equip) act there. F6 says the tooltip again.
namespace Inventory
{
    // Once per frame on the game's thread.
    void frame();
    // True while the inventory is shown: Tab is its.
    bool active();
    // True while one of its own areas has the arrows, Home, End and Enter (not in the buttons area, which the menu
    // reads).
    bool ownsArrows();
    // F6: the current cell or slot with its tooltip again. False when the inventory does not have the keys.
    bool sayCurrent();
    // True while Tab is on the area "blacksmith" (smith.cpp has the keys then).
    bool atSmith();
    // The same for the area "rune exchange" (combomaster.cpp).
    bool atCombomaster();
    // The name of the item at the pointer, as its tooltip gave it when it was picked up ("" when unknown).
    std::string carriedName();
}
