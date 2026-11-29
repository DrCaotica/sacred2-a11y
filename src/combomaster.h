#pragma once
// The combo master's rune exchange (trader_combomaster, in the game "Runentausch"): up to four of the hero's runes
// are put into the four rune slots, the rune wanted is chosen by hero class, aspect and combat art, and bought for a
// price that falls with the number of runes given (one rune: 125000 gold; seen in the game on 29.11.2026, see
// docs/Welt.md "Kombomeister").
//
// A list: the four rune slots, class, aspect, combat art, the buy button with its price, the close button. Up / Down
// next / previous line, Home / End, Left / Right on class, aspect and combat art choose the previous / next one,
// Enter or J the game's click on the line (a carried rune goes into the slot, a slot's rune comes back to the
// pointer, the buy button buys), F6 the line again. Tab goes to the backpack and back (the inventory's areas).
//
// With the gamepad the game's own selection is followed (D-pad; Cross on an empty slot jumps to the backpack, Cross
// on a rune there takes it up and jumps back, Cross on the slot puts it in).
namespace Combomaster
{
    // Once per frame on the game's thread.
    void frame();
    // True while the rune exchange is shown.
    bool active();
    // With the gamepad: the game's selection is on something of the rune exchange (the inventory then says nothing).
    bool padSelected();
    // For the inventory's area "rune exchange": said when Tab comes here, and its keys once per frame.
    void enter();
    void keys();
    // What Up / Down do, for other ways in (the gamepad).
    void step(int delta);
    // F6: the current line again; false when the rune exchange is not shown.
    bool sayCurrent();
}
