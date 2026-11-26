#pragma once
// The large region the hero is in ("Tyr Lysia", "Artamark" ...), said on entering it and once after loading.
// Source: scripts\client\poidata.txt, mgr.addRegionData { area = "POI_REGION_…", startx, starty, endx, endy } in
// world sectors; the name's text key is the hash (h * 113 + byte) of the area's id. Smaller places ("Brigantenlager")
// the game shows itself in hud_FadingText, which Hud already says.
namespace Region
{
    void frame();
}
