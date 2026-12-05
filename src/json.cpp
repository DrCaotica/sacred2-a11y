#include "json.h"

#include <cstdlib>

namespace
{
    struct Reader
    {
        std::string_view t;
        size_t i = 0;
        int depth = 0;

        void space()
        {
            while (i < t.size() && (t[i] == ' ' || t[i] == '\t' || t[i] == '\n' || t[i] == '\r'))
            {
                ++i;
            }
        }

        bool literal(std::string_view word)
        {
            if (t.substr(i, word.size()) != word)
            {
                return false;
            }
            i += word.size();
            return true;
        }

        static void utf8(std::string& out, unsigned cp)
        {
            if (cp < 0x80)
            {
                out += static_cast<char>(cp);
            }
            else if (cp < 0x800)
            {
                out += static_cast<char>(0xC0 | (cp >> 6));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
            else if (cp < 0x10000)
            {
                out += static_cast<char>(0xE0 | (cp >> 12));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
            else
            {
                out += static_cast<char>(0xF0 | (cp >> 18));
                out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
        }

        bool hex4(unsigned& v)
        {
            if (i + 4 > t.size())
            {
                return false;
            }
            v = 0;
            for (int k = 0; k < 4; ++k)
            {
                const char c = t[i++];
                v <<= 4;
                if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
                else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
                else return false;
            }
            return true;
        }

        bool str(std::string& out)
        {
            if (i >= t.size() || t[i] != '"')
            {
                return false;
            }
            ++i;
            while (i < t.size())
            {
                const char c = t[i++];
                if (c == '"')
                {
                    return true;
                }
                if (c != '\\')
                {
                    out += c;
                    continue;
                }
                if (i >= t.size())
                {
                    return false;
                }
                const char e = t[i++];
                switch (e)
                {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u':
                {
                    unsigned cp = 0;
                    if (!hex4(cp))
                    {
                        return false;
                    }
                    if (cp >= 0xD800 && cp < 0xDC00 && t.substr(i, 2) == "\\u")
                    {
                        i += 2;
                        unsigned lo = 0;
                        if (!hex4(lo) || lo < 0xDC00 || lo > 0xDFFF)
                        {
                            return false;
                        }
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    utf8(out, cp);
                    break;
                }
                default:
                    return false;
                }
            }
            return false;
        }

        bool value(Json::Value& v)
        {
            space();
            if (i >= t.size() || ++depth > 64)
            {
                return false;
            }
            bool ok = false;
            const char c = t[i];
            if (c == '{')
            {
                v.type = Json::Value::Type::Object;
                ++i;
                space();
                if (i < t.size() && t[i] == '}')
                {
                    ++i;
                    ok = true;
                }
                else
                {
                    for (;;)
                    {
                        space();
                        std::string key;
                        if (!str(key))
                        {
                            break;
                        }
                        space();
                        if (i >= t.size() || t[i] != ':')
                        {
                            break;
                        }
                        ++i;
                        Json::Value member;
                        if (!value(member))
                        {
                            break;
                        }
                        v.object.emplace_back(std::move(key), std::move(member));
                        space();
                        if (i < t.size() && t[i] == ',')
                        {
                            ++i;
                            continue;
                        }
                        if (i < t.size() && t[i] == '}')
                        {
                            ++i;
                            ok = true;
                        }
                        break;
                    }
                }
            }
            else if (c == '[')
            {
                v.type = Json::Value::Type::Array;
                ++i;
                space();
                if (i < t.size() && t[i] == ']')
                {
                    ++i;
                    ok = true;
                }
                else
                {
                    for (;;)
                    {
                        Json::Value item;
                        if (!value(item))
                        {
                            break;
                        }
                        v.array.push_back(std::move(item));
                        space();
                        if (i < t.size() && t[i] == ',')
                        {
                            ++i;
                            continue;
                        }
                        if (i < t.size() && t[i] == ']')
                        {
                            ++i;
                            ok = true;
                        }
                        break;
                    }
                }
            }
            else if (c == '"')
            {
                v.type = Json::Value::Type::String;
                ok = str(v.string);
            }
            else if (literal("true"))
            {
                v.type = Json::Value::Type::Bool;
                v.boolean = true;
                ok = true;
            }
            else if (literal("false"))
            {
                v.type = Json::Value::Type::Bool;
                ok = true;
            }
            else if (literal("null"))
            {
                ok = true;
            }
            else if (c == '-' || (c >= '0' && c <= '9'))
            {
                const size_t start = i;
                while (i < t.size() && (t[i] == '-' || t[i] == '+' || t[i] == '.' || t[i] == 'e' || t[i] == 'E' ||
                                        (t[i] >= '0' && t[i] <= '9')))
                {
                    ++i;
                }
                const std::string n(t.substr(start, i - start));
                char* end = nullptr;
                v.type = Json::Value::Type::Number;
                v.number = std::strtod(n.c_str(), &end);
                ok = end && *end == '\0';
            }
            --depth;
            return ok;
        }
    };
}

const Json::Value* Json::Value::get(std::string_view key) const
{
    for (const auto& [k, v] : object)
    {
        if (k == key)
        {
            return &v;
        }
    }
    return nullptr;
}

std::string Json::Value::text(std::string_view key) const
{
    const Value* v = get(key);
    return v && v->type == Type::String ? v->string : std::string();
}

double Json::Value::num(std::string_view key, double def) const
{
    const Value* v = get(key);
    return v && v->type == Type::Number ? v->number : def;
}

bool Json::Value::flag(std::string_view key, bool def) const
{
    const Value* v = get(key);
    return v && v->type == Type::Bool ? v->boolean : def;
}

bool Json::parse(std::string_view text, Value& out)
{
    Reader r{text};
    out = Value{};
    if (!r.value(out))
    {
        return false;
    }
    r.space();
    return r.i == text.size();
}
