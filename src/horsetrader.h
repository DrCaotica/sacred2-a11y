#pragma once
// The horse trader (trader_horsetrader): one mount is shown at a time - its name (#horse-name), level (#horse-level)
// and values (#dynamic-bonus-stats) - with the buttons #prev and #next (OnPrevHorse / OnNextHorse), the buy button
// (#buy-button: its word and #horse-price) and the close button (OnCloseTrader).
//
// The game shows the window beside the inventory (ingame_Inventory, tab "Kaufen"; seen at the horse trader of
// Thylysium on 3.12.2026), so the window is an area of the inventory, like the rune exchange: Tab goes to it and back,
// and it is the area at once when the window opens. A list of three lines: the mount, the buy button with its price,
// the close button. Up / Down the line, Home / End, Left / Right the previous / next mount on every line, Enter the
// line's button, F6 the line again. The mount shown is said whenever it changes.
//
// With the gamepad the game's own selection is followed when it is on one of the window's buttons; besides that
// R3 + L1 / R1 choose the mount, R3 + L2 / R2 go through the lines, R3 + Cross presses the line's button.
namespace Horsetrader
{
    // Once per frame on the game's thread.
    void frame();
    // True while the horse trader's window is shown.
    bool active();
    // With the gamepad: the game's selection is on a button of the window (the inventory then says nothing).
    bool padSelected();
    // For the inventory's area "horse trader": said when Tab comes here, and its keys once per frame.
    void enter();
    void keys();
    // What Up / Down do, for other ways in (the gamepad).
    void step(int delta);
    // Previous (-1) / next (1) mount.
    void choose(int delta);
    // The current line's button (Enter).
    void activate();
    // F6: the current line again; false when the horse trader's area does not have the keys.
    bool sayCurrent();
    // For tests: shows / closes the game's window filled with made-up values.
    void mock();
}
