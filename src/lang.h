#pragma once
#include <string>

// The mod's own words in the game's language (German or English).
namespace Lang
{
    // Asks Steam for the game's language (once Steam is up); [Speech] Language overrides it.
    void detect();
    bool german();

    // Picks the German or the English text.
    inline const char* tr(const char* de, const char* en) { return german() ? de : en; }
}
