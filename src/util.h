#pragma once
#include <string>
#include <string_view>

namespace Util
{
    std::string utf8(std::wstring_view text);
    std::wstring wide(std::string_view utf8);
    // The folder of the game's exe, without a trailing backslash.
    const std::wstring& gameDir();
    // Collapses runs of white space to one space and trims.
    std::string squeeze(std::string_view text);
}
