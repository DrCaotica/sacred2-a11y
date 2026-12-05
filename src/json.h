#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A small JSON reader (for the updater's answers from GitHub): objects, arrays, strings with \u escapes, numbers,
// true/false/null. Nesting is limited, a broken text gives false.
namespace Json
{
    struct Value
    {
        enum class Type { Null, Bool, Number, String, Array, Object };
        Type type = Type::Null;
        bool boolean = false;
        double number = 0;
        std::string string;
        std::vector<Value> array;
        std::vector<std::pair<std::string, Value>> object;

        // A member of an object (null when there is none or this is no object).
        const Value* get(std::string_view key) const;
        // A member as text / number / flag, with a default when missing or of another type.
        std::string text(std::string_view key) const;
        double num(std::string_view key, double def = 0) const;
        bool flag(std::string_view key, bool def = false) const;
    };

    bool parse(std::string_view text, Value& out);
}
