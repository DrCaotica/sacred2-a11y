#pragma once
#include <string>

// The names of the skills by their pictures. The game shows a skill in many places as a picture only (the skills to
// choose from, the bonus of an item that needs a skill); its name stands in the skill's tooltip and in an item's
// line "Modifiziert durch: Fernkämpfer". No table of the game gives the name for a picture (the texts of
// SKILL_... are other, shorter words), so the mod keeps every pair it sees, also over a new start
// (Sacred2A11y-skills.txt in the game's folder, per language).
namespace SkillNames
{
    // `sprite`: the picture's name as the UI has it ("icon-skill-sword-lore_do_sq", "icon-skill-sword-lore_do").
    void learn(const std::string& sprite, const std::string& name);
    // Empty when the mod has not seen the skill's name yet.
    std::string name(const std::string& sprite);
}
