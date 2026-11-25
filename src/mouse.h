#pragma once
namespace Rml { class Element; }

// The real mouse, moved and clicked as if by hand (SendInput): the game's interface follows only real mouse input
// (SetCursorPos does not hover anything in its windows).
namespace Mouse
{
    // Moves the pointer to a point of the game's interface (RmlUi context pixels = the window's client area).
    bool moveToUi(float x, float y);
    // Moves the pointer onto the middle of an element.
    bool moveToElement(Rml::Element* e);
    // A left or right click where the pointer is (0 left, 1 right): down now, up a few frames later (the game misses
    // a press and release within one frame).
    void click(int button);
    // Once per frame: lets go of a click's button.
    void frame();
    // The button alone (for dragging: down, move, up).
    void button(int button, bool down);
    // Drags with the left button from the middle of `from` to the middle of `to`, slowly over some frames (press,
    // move in steps so the interface sees the motion, let go). A new drag or click replaces one under way.
    void drag(Rml::Element* from, Rml::Element* to);
    // True while a drag is under way.
    bool dragging();
}
