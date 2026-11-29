#pragma once
#include <string>
// The blacksmith (trader_blacksmith): the item to work on, its sockets, the three forge arts, the item's values, the
// forge button with its price. Built from the game's files and code (see docs/Welt.md "Schmied"); not seen in a
// running game when it was written.
//
// A list: Up / Down next / previous line, Home / End first / last, Enter or J the game's left click on the line's
// element (the mod moves the mouse pointer there, so the game also shows the tooltip of the item in the slot or in a
// socket), F6 the line again. Tab goes to the backpack and back when the game shows it beside the blacksmith (the
// inventory's areas).
//
// How the game works there (from its code): an item carried at the pointer and a click on the item slot puts it in;
// a click on the filled slot with nothing carried takes it back. A click on a forge art buys it (it then hangs at
// the pointer); a click on a socket with something carried forges that in; a click on a filled socket with nothing
// carried takes the socket's item out again (the other sockets' items are lost, says the game's own help text), so
// the mod asks for Enter twice there. The forge button carries the work out for the price shown.
namespace Smith
{
    // Once per frame on the game's thread: what changes in the window is said; with the gamepad the game's own
    // selection is followed.
    void frame();
    // True while the blacksmith's window is shown.
    bool active();
    // With the gamepad: the game's selection is on one of the blacksmith's lines (the inventory then says nothing).
    bool padSelected();
    // What hangs at the pointer when it is one of the three forge arts ("Schmiedekunst Schärfen"), else "".
    std::string carriedArtName();
    // True while the blacksmith has the arrows without the inventory beside it.
    bool alone();
    // For the inventory's area "blacksmith": said when Tab comes here, and its keys once per frame.
    void enter();
    void keys();
    // What Up / Down do, for other ways in (the gamepad).
    void step(int delta);
    // F6: the current line again; false when the blacksmith is not shown.
    bool sayCurrent();
    // For tests without a blacksmith ([Debug] TestPad): loads the game's own window file and fills it the way the
    // game's code does (an item, three sockets, two values, a price); called again it closes it. The game's logic
    // is not behind it: clicks do nothing useful there.
    void mock();
}
