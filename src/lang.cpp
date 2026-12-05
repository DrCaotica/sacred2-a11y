#include "lang.h"
#include "config.h"
#include "log.h"
#include "util.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    using Id = Lang::Id;
    constexpr int kCount = static_cast<int>(Id::Count);

    struct Info
    {
        const char* code;
        const char* steam;      // Steam's name of the language
        const wchar_t* locale;  // the game's text folder (the game has five)
        const char* resource;   // the catalog in the DLL (src/version.rc)
    };
    constexpr std::array<Info, kCount> kInfo{{
        {"de", "german", L"de_DE", nullptr},
        {"en", "english", L"en_UK", nullptr},
        {"fr", "french", L"fr_FR", "LANG_FR"},
        {"es", "spanish", L"es_ES", "LANG_ES"},
        {"it", "italian", L"it_IT", "LANG_IT"},
        {"ru", "russian", L"en_UK", "LANG_RU"},
        {"pl", "polish", L"en_UK", "LANG_PL"},
        {"hu", "hungarian", L"en_UK", "LANG_HU"},
    }};

    std::atomic<int> g_mod{static_cast<int>(Id::De)};
    std::atomic<int> g_game{static_cast<int>(Id::De)};
    bool g_fromIni = false;
    bool g_fromSteam = false;   // the game's language came from Steam (manifest or API)
    bool g_detected = false;

    // key (context \x04 English) -> the forms (one; or one per plural form)
    using Catalog = std::unordered_map<std::string, std::vector<std::string>>;
    std::array<Catalog, kCount> g_catalogs;

    std::mutex g_missingMutex;
    std::unordered_set<std::string> g_missing;

    const Info& info(Id i) { return kInfo[static_cast<size_t>(i)]; }

    bool byCode(std::string_view code, Id& out)
    {
        for (int i = 0; i < kCount; ++i)
        {
            if (code == kInfo[static_cast<size_t>(i)].code)
            {
                out = static_cast<Id>(i);
                return true;
            }
        }
        return false;
    }

    // Steam's language names: the eight the game knows; "latam" is Spanish too, anything else English.
    Id bySteam(std::string_view name)
    {
        for (int i = 0; i < kCount; ++i)
        {
            if (name == kInfo[static_cast<size_t>(i)].steam)
            {
                return static_cast<Id>(i);
            }
        }
        return name == "latam" ? Id::Es : Id::En;
    }

    Id byWindows()
    {
        switch (PRIMARYLANGID(GetUserDefaultUILanguage()))
        {
        case LANG_GERMAN: return Id::De;
        case LANG_FRENCH: return Id::Fr;
        case LANG_SPANISH: return Id::Es;
        case LANG_ITALIAN: return Id::It;
        case LANG_RUSSIAN: return Id::Ru;
        case LANG_POLISH: return Id::Pl;
        case LANG_HUNGARIAN: return Id::Hu;
        default: return Id::En;
        }
    }

    // ..\..\appmanifest_<app>.acf beside the game's folder (steamapps\common\<game>): "UserConfig" { "language" "german" }.
    bool fromManifest(Id& out, std::string& name)
    {
        const std::wstring dir = Util::gameDir();
        const size_t common = dir.find_last_of(L"\\/");
        if (common == std::wstring::npos)
        {
            return false;
        }
        const size_t apps = dir.find_last_of(L"\\/", common - 1);
        if (apps == std::wstring::npos)
        {
            return false;
        }
        std::string text;
        if (Util::readFile(dir.substr(0, apps) + L"\\appmanifest_3906660.acf", text) != Util::Read::Ok)
        {
            return false;
        }
        size_t at = text.find("\"UserConfig\"");
        if (at == std::string::npos)
        {
            at = 0;
        }
        at = text.find("\"language\"", at);
        if (at == std::string::npos)
        {
            return false;
        }
        const size_t open = text.find('"', at + 10);
        const size_t close = open == std::string::npos ? open : text.find('"', open + 1);
        if (close == std::string::npos)
        {
            return false;
        }
        name = text.substr(open + 1, close - open - 1);
        out = bySteam(name);
        return !name.empty();
    }

    // ---- The catalogs ----------------------------------------------------------------------------------------

    std::string unquote(std::string_view s)
    {
        const size_t a = s.find('"');
        const size_t b = s.rfind('"');
        if (a == std::string_view::npos || b <= a)
        {
            return {};
        }
        std::string out;
        for (size_t i = a + 1; i < b; ++i)
        {
            char c = s[i];
            if (c == '\\' && i + 1 < b)
            {
                const char n = s[++i];
                c = n == 'n' ? '\n' : n == 't' ? '\t' : n;
            }
            out += c;
        }
        return out;
    }

    void parse(std::string_view text, Catalog& out)
    {
        std::string ctx, id, plural, field;
        std::vector<std::string> forms;
        auto flush = [&] {
            if (!id.empty() && !forms.empty())
            {
                bool all = true;
                for (const std::string& f : forms)
                {
                    all = all && !f.empty();
                }
                if (all)
                {
                    out[ctx + '\x04' + id] = forms;
                }
            }
            ctx.clear();
            id.clear();
            plural.clear();
            forms.clear();
            field.clear();
        };
        for (const std::string& raw : Util::lines(text))
        {
            std::string_view l = raw;
            if (l.empty() || l.find_first_not_of(" \t") == std::string_view::npos)
            {
                flush();
                continue;
            }
            if (l[0] == '#')
            {
                continue;
            }
            if (l[0] == '"')
            {
                const std::string more = unquote(l);
                if (field == "msgctxt") ctx += more;
                else if (field == "msgid") id += more;
                else if (field == "msgid_plural") plural += more;
                else if (field.starts_with("msgstr") && !forms.empty()) forms.back() += more;
                continue;
            }
            const size_t space = l.find(' ');
            const std::string key(l.substr(0, space));
            const std::string value = unquote(l.substr(space == std::string_view::npos ? l.size() : space));
            if (key == "msgctxt" || (key == "msgid" && !forms.empty()))
            {
                if (!forms.empty())
                {
                    flush();
                }
            }
            field = key;
            if (key == "msgctxt") ctx = value;
            else if (key == "msgid") id = value;
            else if (key == "msgid_plural") plural = value;
            else if (key.starts_with("msgstr")) forms.push_back(value);
        }
        flush();
    }

    HMODULE self()
    {
        HMODULE m = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&self), &m);
        return m;
    }

    void loadCatalogs()
    {
        const HMODULE m = self();
        for (int i = 0; i < kCount; ++i)
        {
            const Info& in = kInfo[static_cast<size_t>(i)];
            if (!in.resource)
            {
                continue;
            }
            const HRSRC r = FindResourceA(m, in.resource, MAKEINTRESOURCEA(10));   // RT_RCDATA
            const HGLOBAL h = r ? LoadResource(m, r) : nullptr;
            const char* data = h ? static_cast<const char*>(LockResource(h)) : nullptr;
            if (!data)
            {
                LOG("Language: no catalog {} in the DLL", in.code);
                continue;
            }
            parse(std::string_view(data, SizeofResource(m, r)), g_catalogs[static_cast<size_t>(i)]);
        }
    }

    // The plural form's index, as the catalogs have them (lang/*.po; CLDR rules for whole numbers).
    size_t pluralIndex(Id lang, long long n)
    {
        const long long a = n < 0 ? -n : n;
        const long long d = a % 10;
        const long long h = a % 100;
        switch (lang)
        {
        case Id::Fr:
            return a <= 1 ? 0 : 1;
        case Id::Ru:
            return d == 1 && h != 11 ? 0 : d >= 2 && d <= 4 && (h < 12 || h > 14) ? 1 : 2;
        case Id::Pl:
            return a == 1 ? 0 : d >= 2 && d <= 4 && (h < 12 || h > 14) ? 1 : 2;
        default:
            return a == 1 ? 0 : 1;
        }
    }

    const std::vector<std::string>* lookup(const char* context, const char* en)
    {
        const Id lang = static_cast<Id>(g_mod.load());
        const Catalog& c = g_catalogs[static_cast<size_t>(lang)];
        std::string key = context ? context : "";
        key += '\x04';
        key += en;
        const auto it = c.find(key);
        if (it != c.end())
        {
            return &it->second;
        }
        if (Config::settings.logLevel >= 1)
        {
            std::scoped_lock lock(g_missingMutex);
            if (g_missing.insert(key).second)
            {
                LOG("Language: no {} text for '{}'", info(lang).code, en);
            }
        }
        return nullptr;
    }

    void setGame(Id id, bool fromSteam)
    {
        g_game = static_cast<int>(id == Id::De || id == Id::Fr || id == Id::Es || id == Id::It ? id : Id::En);
        g_fromSteam = fromSteam;
    }
}

void Lang::detect()
{
    if (g_detected)
    {
        return;
    }
    g_detected = true;
    loadCatalogs();
    std::string name;
    Id game = Id::En;
    if (fromManifest(game, name))
    {
        setGame(game, true);
        LOG("Language: Steam's manifest says '{}'", name);
    }
    else
    {
        game = byWindows();
        setGame(game, false);
        LOG("Language: no Steam manifest, Windows -> {}", info(game).code);
    }
    Id mod = game;   // Russian, Polish, Hungarian: the mod speaks them although the game shows English
    const std::string& wanted = Config::settings.languageCode;
    if (!wanted.empty() && byCode(wanted, mod))
    {
        g_fromIni = true;
    }
    g_mod = static_cast<int>(mod);
    LOG("Language: the mod speaks {}{}, the game's texts are {}", info(mod).code, g_fromIni ? " (ini)" : "",
        info(gameId()).code);
}

void Lang::confirmWithSteam()
{
    HMODULE steam = GetModuleHandleW(L"steam_api64.dll");
    if (!steam)
    {
        return;
    }
    using AppsFn = void*(__cdecl*)();
    using LangFn = const char*(__cdecl*)(void*);
    auto apps = reinterpret_cast<AppsFn>(GetProcAddress(steam, "SteamAPI_SteamApps_v008"));
    auto lang = reinterpret_cast<LangFn>(GetProcAddress(steam, "SteamAPI_ISteamApps_GetCurrentGameLanguage"));
    void* a = apps ? apps() : nullptr;
    const char* l = a && lang ? lang(a) : nullptr;
    if (!l || !*l)
    {
        return;
    }
    const Id steamId = bySteam(l);
    const Id before = static_cast<Id>(g_mod.load());
    setGame(steamId, true);
    if (!g_fromIni && steamId != before)
    {
        g_mod = static_cast<int>(steamId);
        LOG("Language: Steam says '{}': the mod speaks {} now", l, info(steamId).code);
    }
    else
    {
        LOG("Language: Steam says '{}'", l);
    }
}

Lang::Id Lang::id()
{
    return static_cast<Id>(g_mod.load());
}

const char* Lang::code()
{
    return info(id()).code;
}

Lang::Id Lang::gameId()
{
    return static_cast<Id>(g_game.load());
}

const wchar_t* Lang::gameLocale()
{
    return info(gameId()).locale;
}

bool Lang::german()
{
    return id() == Id::De;
}

char Lang::decimalMark()
{
    return id() == Id::En ? '.' : ',';
}

const char* Lang::tr(const char* de, const char* en)
{
    return trc(nullptr, de, en);
}

const char* Lang::trc(const char* context, const char* de, const char* en)
{
    switch (id())
    {
    case Id::De: return de;
    case Id::En: return en;
    default: break;
    }
    const std::vector<std::string>* forms = lookup(context, en);
    return forms && !forms->empty() ? (*forms)[0].c_str() : en;
}

const char* Lang::plural(long long n, const char* deOne, const char* enOne, const char* deMany, const char* enMany)
{
    switch (id())
    {
    case Id::De: return n == 1 || n == -1 ? deOne : deMany;
    case Id::En: return n == 1 || n == -1 ? enOne : enMany;
    default: break;
    }
    const std::vector<std::string>* forms = lookup(nullptr, enOne);
    const size_t i = pluralIndex(id(), n);
    if (forms && i < forms->size())
    {
        return (*forms)[i].c_str();
    }
    return n == 1 || n == -1 ? enOne : enMany;
}

std::string Lang::vformat(std::string_view fmt, std::format_args args)
{
    try
    {
        return std::vformat(fmt, args);
    }
    catch (const std::format_error& e)
    {
        LOG("Language: broken text '{}': {}", fmt, e.what());
        return std::string(fmt);
    }
}

std::string Lang::number(double value, int decimals)
{
    std::string s = std::vformat("{:.{}f}", std::make_format_args(value, decimals));
    if (decimalMark() != '.')
    {
        if (const size_t dot = s.find('.'); dot != std::string::npos)
        {
            s[dot] = decimalMark();
        }
    }
    return s;
}
