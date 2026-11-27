#pragma once
// The combat arts' and the divine gift's recharging, from the game's own gauges (hud_taskBarActionSlots
// progress#slot-N-gauge, hud_taskBarCenter progress#god-spell-gauge): when one is ready again, a chime and its name
// ("Schlaghagel bereit"). B says all of them: what still recharges with the seconds left, what is ready.
namespace Timers
{
    void frame();
    // Health, shield, buffs, combat arts recharging and ready (the key B).
    void sayStatus();
}
