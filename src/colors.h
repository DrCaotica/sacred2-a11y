#pragma once
#include <cstdint>
#include <string>

// Names for the colours of the hero customisation (the game shows only numbers).
namespace Colors
{
    // A rough name for a colour ("dunkelbraun", "türkis"). For hair, light yellows are called blond.
    std::string name(uint32_t rgb, bool hair = false);

    // Skin tone `index` (1-based, as the game shows it) of a hero class (0 = Seraphim ... 6 = Dragon Mage, in the order
    // of the class buttons) or of the chest carrier (row 7). Empty if out of range.
    std::string skin(int row, int index);

    // Hair colour from the three channels (1..16 each, as the game shows them).
    std::string hair(int red, int green, int blue);

    constexpr int kChestCarrierRow = 7;
}
