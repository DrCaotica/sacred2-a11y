#pragma once
#include <string>

// Directions and distances as the mod says them, relative to the camera: "vorn" is where W walks.
namespace Directions
{
    // A ground offset (world units) split along the camera: forward (W) and right (O). Without a camera, the
    // map's own axes (y up).
    void relative(double dx, double dy, double& forward, double& right);
    // Eight words: vorn, rechts vorn, rechts, ... (in the mod's language).
    std::string word(double forward, double right);
    // "hier" below 2 m, exact metres below 20, then steps of 5 (10 above 200 m, kilometres from 1 km).
    std::string distance(double units);
    // Eight compass words for a ground offset (world x east, y north): Norden, Nordosten, ...
    std::string compass(double dx, double dy);
    // The direction of a ground offset as the player chose ([World] Directions): compass (default) or camera.
    std::string of(double dx, double dy);
    // Where the camera looks, as a compass word ("Nordosten"); empty while unknown.
    std::string facing();
    // Direction and distance together ("rechts vorn, 12 Meter"; "hier" alone when close).
    std::string place(double dx, double dy);
}
