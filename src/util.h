#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace Util
{
    std::string utf8(std::wstring_view text);
    std::wstring wide(std::string_view utf8);
    // The folder of the game's exe, without a trailing backslash.
    const std::wstring& gameDir();
    // Collapses runs of white space to one space and trims.
    std::string squeeze(std::string_view text);

    // A whole file. Missing: there is none; Failed: it is there but could not be read (locked by a virus scanner,
    // say) - then nothing may be written over it, or the player's data would be lost.
    enum class Read { Ok, Missing, Failed };
    Read readFile(const std::wstring& path, std::string& out);
    // Writes the file through a temporary one beside it and replaces the old one only when all was written.
    bool writeFileSafely(const std::wstring& path, std::string_view data);
    // The lines of a text, without their line ends.
    std::vector<std::string> lines(std::string_view text);
}
