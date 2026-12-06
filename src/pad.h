#pragma once
// The gamepad as the game sees it (see pad.cpp): its buttons, and the modifier for the mod's own functions. While
// the modifier (R3) is held, every other button goes to the mod alone ([Gamepad] Modifier=1).
namespace Pad
{
    // TheForge's button codes.
    enum Button : int
    {
        Options = 0x2C,     // Start
        Create = 0x2D,      // Select / Share
        DpadLeft = 0x2E,
        DpadRight = 0x2F,
        DpadUp = 0x30,
        DpadDown = 0x31,
        Cross = 0x32,       // A
        Circle = 0x33,      // B
        Square = 0x34,      // X
        Triangle = 0x35,    // Y
        L1 = 0x36,
        R1 = 0x37,
        L2 = 0x38,
        R2 = 0x39,
        L3 = 0x3A,
        R3 = 0x3B,
        Home = 0x3C,
        Touchpad = 0x3D,
        Count = 0x12,
    };

    // When the mod is loaded, before the game registers its input actions.
    void install();
    // How many of the game's actions went through the hook (0: the hook came too late).
    int registered();
    // The game's own callback for an action (`bool f(InputActionContext*)`): the function it registered for this
    // action and for no other - the callbacks the game shares between many actions are not it. Null when there is
    // none or more than one. (The game's function itself, not the mod's code in front of it.)
    void* callbackFor(unsigned actionId);
    // Once per frame, before the buttons are asked for.
    void frame();
    // The button went down while the modifier was held (the game did not get it).
    bool chord(Button b);
    // The same, and again while it stays down (after 450 ms every 110 ms, as a key).
    bool chordRepeated(Button b);
    // The button went down without the modifier (the game got it as well).
    bool pressedAlone(Button b);
    // The same, and again while it stays down (after 450 ms every 110 ms, as a key).
    bool repeatedAlone(Button b);
    bool modifierDown();
    // While true, presses of the D-pad, Cross, Circle, L1 / R1 and L2 / R2 are the mod's alone (pressedAlone, repeatedAlone
    // still see them): for a menu the mod drives itself (the game's settings). A press keeps going where it began.
    void keepForMenu(bool keep);
}
