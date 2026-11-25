#pragma once
#include <cstdint>
// The game's interaction hint (ingame_InteractPrompt: "Cross / R1: Öffnen"), shown when the hero stands close to
// something to use. Said when it appears or its word changes, with what is closest to the hero ("Öffnen: Truhe").
namespace Prompt
{
    void frame();
    // While the hint is shown: the creature it is about (the nearest friendly one close to the hero), for J. False
    // when the hint is not shown or it is about a thing (then J's own fallback takes the nearest thing).
    bool subject(uint32_t& creatureRef);
}
