#pragma once
#include <format>
#include <string>
#include <string_view>

// The mod's own words in the player's language.
//
// Every text is written in the code in German and English: Lang::tr("Trank", "Potion"). German and English come from
// there; French, Spanish, Italian, Russian, Polish and Hungarian from the catalogs lang/<code>.po, which the build
// puts into the DLL (src/version.rc) and tools/i18n.py keeps in step with the code (the English text is the key).
// A text missing from a catalog is said in English.
//
// The game itself has texts in German, English, French, Spanish and Italian (locale\xx_XX). Russian, Polish and
// Hungarian are languages Steam offers for it, but the game then shows its English texts: the mod speaks its own
// words in the player's language, the names it reads from the game stay English.
namespace Lang
{
    enum class Id { De, En, Fr, Es, It, Ru, Pl, Hu, Count };

    // Decides the language: [Speech] Language in the ini, else the game's language as Steam keeps it for the game
    // (its manifest, readable before Steam is up), else Windows'. Loads the catalogs. Called once, early.
    void detect();
    // Once Steam is up: its answer for the game's language, if the manifest gave none or another one.
    void confirmWithSteam();

    Id id();                     // the language the mod speaks
    const char* code();          // "de", "en", "fr" ...
    Id gameId();                 // the language of the game's texts (de, en, fr, es, it; others show English)
    const wchar_t* gameLocale(); // the game's text folder: L"de_DE", L"en_UK" ...
    bool german();               // the mod speaks German
    char decimalMark();          // '.' in English, ',' in the others

    // The text in the player's language.
    const char* tr(const char* de, const char* en);
    // The same, for an English text that needs another translation in another place (context: a short word).
    const char* trc(const char* context, const char* de, const char* en);
    // Singular or plural for `n`, in the player's language ({} in the texts stands for n where wanted).
    const char* plural(long long n, const char* deOne, const char* enOne, const char* deMany, const char* enMany);

    // std::format with a format string that is a translation (checked at run time; a broken translation falls back
    // to the bare text, and the log says so). Placeholders {} or {0} {1} (to change their order).
    std::string vformat(std::string_view fmt, std::format_args args);
    template <class... Args>
    std::string format(std::string_view fmt, const Args&... args)
    {
        return vformat(fmt, std::make_format_args(args...));
    }

    // A number with the language's decimal mark ("2,5" / "2.5").
    std::string number(double value, int decimals);
}

// A pair of texts in a table: { "id", L10N("Helm", "Helmet") } - read with Lang::tr(row.de, row.en). The macro marks
// them for tools/i18n.py.
#define L10N(de, en) de, en
