#pragma once
#include "fmt.h"

#include <string_view>

// Timestamped lines in Sacred2A11y.log next to the game, from any thread. The two previous runs' logs are kept.
namespace Log
{
    void init(const std::wstring& path);
    void write(std::string_view line);

    template <class... Args>
    void info(std::format_string<std::decay_t<Args>...> fmt, Args&&... args)
    {
        write(Fmt::vformat(fmt.get(), std::make_format_args(args...)));
    }
}

#define LOG(...) ::Log::info(__VA_ARGS__)
