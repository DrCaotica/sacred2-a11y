#pragma once
// A gamepad for tests ([Debug] TestPad=1; off unless asked for): see testpad.cpp.
namespace TestPad
{
    // Before the game starts asking for its gamepads.
    void install();
    // Once per frame: takes the next commands from the file.
    void frame();
    // A dump was asked for through the file (once).
    bool takeDumpRequest();
    // The blacksmith's mock-up was asked for through the file (once).
    bool takeMockRequest();
    // The same for the horse trader's.
    bool takeHorseMockRequest();
}
