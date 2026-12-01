#pragma once
// The character window (C, ingame_Attributes with ingame_damageArmorPanel beside it): the attributes with their
// value and tooltip, the points left to spend, damage and armour by kind, the character statistics, the last enemy;
// on the second tab the skills (learned slots, the skills to choose by group).
//
// Left / Right: tab (attributes, skills). Down / Up: next / previous line. Tab / Shift+Tab: next / previous group.
// Home / End: first / last line. Enter or J: left click (spend a point, learn a skill). F6: the line again. The mod
// moves the mouse pointer onto an attribute or skill so the game shows its tooltip.
// G (the gamepad: R3 + Square): the hero's level, experience, what is missing to the next level, and gold - the
// window itself shows none of them.
namespace Attributes
{
    void frame();
    bool active();
    bool sayCurrent();
    // "Stufe 10, Erfahrung 12345, noch 678 bis Stufe 11, Gold 7957".
    void sayHero();
    // What Down / Up and Tab / Shift+Tab do, for other ways in (the gamepad): next / previous line, next / previous
    // group.
    void step(int delta);
    void jump(int delta);
}
