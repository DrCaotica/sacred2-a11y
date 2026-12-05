#include "colors.h"
#include "lang.h"

#include <algorithm>
#include <cmath>

namespace
{
    // fx/gradients/skincolor.dds (textures.zip): 32 tones per row. Rows 0-6 are the hero classes in the order of the
    // class buttons, row 7 the chest carrier (checked in the game: Seraphim, Dryad, High Elf, chest carrier).
    // Row 5 (Temple Guardian) has one tone only.
    const uint32_t kSkin[8][32] = {
        {0xdcb4a0, 0xe9c7b7, 0xbc906a, 0xac805d, 0x9b6d4e, 0x885a40, 0x794c35, 0x583326, 0x372121, 0x3b2625, 0x684d37, 0xa68253, 0xd6b26f, 0xdbc988, 0xaac8a2, 0x5fc8bb, 0x1ac0cf, 0x00b6d5, 0x00add2, 0x11a1c7, 0x2895b9, 0x3787aa, 0x3c7698, 0x3f6284, 0x415370, 0x444e64, 0x48505f, 0x4b545b, 0x4e5b58, 0x526456, 0x556b55, 0x587154},
        {0xbe734b, 0x9b6d4e, 0x906546, 0x80583a, 0x6c492c, 0x59391e, 0x482c12, 0x3e220a, 0x3d1808, 0x441309, 0x52130f, 0x601313, 0x70210f, 0x854202, 0x906000, 0x876c14, 0x737239, 0x5b7252, 0x517053, 0x476b4a, 0x3d663d, 0x346030, 0x2b5923, 0x23541a, 0x1e5219, 0x194f19, 0x164d1b, 0x124c20, 0x104b24, 0x0d4929, 0x0b492d, 0x084830},
        {0x825f4b, 0x9d7c66, 0x93735f, 0x826652, 0x705746, 0x5f4938, 0x503d30, 0x48382c, 0x483a2f, 0x4e4338, 0x584f45, 0x645d54, 0x716c62, 0x7c786e, 0x858076, 0x8b8276, 0x8c826e, 0x8c7f61, 0x8c7954, 0x8c734c, 0x876f4c, 0x7c6a53, 0x6f655e, 0x60606a, 0x505c74, 0x415977, 0x365776, 0x2a576a, 0x1f5a56, 0x165e3e, 0x0d6225, 0x066510},
        {0x8c8278, 0xb5aa9e, 0xa49c94, 0x8c8784, 0x6f6f72, 0x52575f, 0x3c434f, 0x2e3742, 0x2d363b, 0x363c36, 0x454736, 0x575536, 0x696336, 0x796e36, 0x837636, 0x85773a, 0x847343, 0x7e6b4e, 0x76625b, 0x6d5a66, 0x665470, 0x635375, 0x605377, 0x5e5479, 0x5c567a, 0x5a587c, 0x585a7c, 0x575c7d, 0x555f7d, 0x54627d, 0x53647d, 0x51667d},
        {0xd7aa82, 0xf1dac6, 0xe9cdb4, 0xddba9a, 0xcfa580, 0xc0946b, 0xae845a, 0x9b754a, 0x8c673d, 0x875a33, 0x8b4a33, 0x984234, 0xa84234, 0xbe5a31, 0xdf8b32, 0xefb832, 0xe7c538, 0xc4c152, 0x95b374, 0x64a093, 0x3f8fa8, 0x3681ab, 0x36709f, 0x36618a, 0x3f5575, 0x444e64, 0x474e5b, 0x4b5554, 0x4b5d4e, 0x4b6446, 0x406a31, 0x2b6f18},
        {0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301, 0x231301},
        {0xb89a80, 0xefece9, 0xcfc4ba, 0xa08b77, 0x795c41, 0x715338, 0x715342, 0x716059, 0x757070, 0x7f7e7f, 0x8a8880, 0x9a9577, 0xada169, 0xbfac5b, 0xcdb150, 0xd2b04d, 0xd2a74f, 0xd29953, 0xd28959, 0xd27a5f, 0xd16f65, 0xcb6a6a, 0xbf6f6d, 0xb07c6f, 0x9d8d70, 0x8b9d72, 0x7ba976, 0x6eac7e, 0x64a989, 0x5ba097, 0x5496a5, 0x4e8cb1},
        {0x6c2007, 0x6c2007, 0x87200e, 0xad2018, 0xcf2125, 0xe03a30, 0xe7643d, 0xe7944b, 0xe7be56, 0xe6d55c, 0xcfd45a, 0xabc451, 0x84ad47, 0x609847, 0x4a8f49, 0x4a9464, 0x4aa28d, 0x4aafb4, 0x4ab2cc, 0x4ba0cc, 0x4d81bc, 0x5363a8, 0x5f539b, 0x6f498d, 0x824280, 0x943f79, 0xae4888, 0xca6ec7, 0xa65aa5, 0x441e44, 0x010001, 0xffffff},
    };

    struct Word { const char* de; const char* en; };

    std::string word(const Word& w) { return Lang::tr(w.de, w.en); }

    // A shade of a base colour as a template: German writes "dunkelrot" (the base words are lowercase), English
    // "dark red", French "rouge foncé".
    std::string dark(const Word& base) { return Lang::format(Lang::tr("dunkel{}", "dark {}"), word(base)); }
    std::string light(const Word& base) { return Lang::format(Lang::tr("hell{}", "light {}"), word(base)); }
}

std::string Colors::name(uint32_t rgb, bool hair)
{
    const double r = ((rgb >> 16) & 0xff) / 255.0;
    const double g = ((rgb >> 8) & 0xff) / 255.0;
    const double b = (rgb & 0xff) / 255.0;
    const double mx = std::max({r, g, b});
    const double mn = std::min({r, g, b});
    const double l = (mx + mn) / 2;
    const double d = mx - mn;
    const double s = d == 0 ? 0 : d / (1 - std::abs(2 * l - 1));
    double h = 0;
    if (d > 0)
    {
        if (mx == r)
        {
            h = std::fmod((g - b) / d, 6.0);
        }
        else if (mx == g)
        {
            h = (b - r) / d + 2;
        }
        else
        {
            h = (r - g) / d + 4;
        }
        h *= 60;
        if (h < 0)
        {
            h += 360;
        }
    }

    if (mx < 0.13)
    {
        return Lang::tr("schwarz", "black");
    }
    if (s < 0.12 || d < 0.06)
    {
        if (l > 0.9) return Lang::tr("weiß", "white");
        if (l > 0.65) return Lang::tr("hellgrau", "light grey");
        if (l > 0.35) return Lang::tr("grau", "grey");
        return Lang::tr("dunkelgrau", "dark grey");
    }

    // Orange hues: browns, beige, blond.
    if (h >= 8 && h < 50)
    {
        if (l < 0.5)
        {
            if (l < 0.22) return Lang::tr("dunkelbraun", "dark brown");
            if (h < 40 || s < 0.5) return Lang::tr("braun", "brown");
            if (h >= 45) return Lang::tr("oliv", "olive");
            return Lang::tr("goldbraun", "golden brown");
        }
        if (l > 0.8 || (s < 0.55 && l > 0.6))
        {
            if (hair) return l > 0.78 ? Lang::tr("hellblond", "light blond") : Lang::tr("blond", "blond");
            return l > 0.78 ? Lang::tr("hellbeige", "light beige") : Lang::tr("beige", "beige");
        }
        if (h < 40)
        {
            if (s < 0.6) return hair ? Lang::tr("dunkelblond", "dark blond") : Lang::tr("hellbraun", "light brown");
            return Lang::tr("orange", "orange");
        }
        return hair ? Lang::tr("goldblond", "golden blond") : Lang::tr("goldgelb", "golden yellow");
    }

    Word base;
    if (h >= 50 && h < 70)
    {
        if (l < 0.4) return Lang::tr("oliv", "olive");
        if (hair && l > 0.6) return Lang::tr("hellblond", "light blond");
        base = {L10N("gelb", "yellow")};
    }
    else if (h >= 70 && h < 160)
    {
        base = s < 0.3 ? Word{L10N("graugrün", "grey green")} : Word{L10N("grün", "green")};
    }
    else if (h >= 160 && h < 195)
    {
        base = {L10N("türkis", "turquoise")};
    }
    else if (h >= 195 && h < 250)
    {
        base = s < 0.3 ? Word{L10N("graublau", "grey blue")} : Word{L10N("blau", "blue")};
    }
    else if (h >= 250 && h < 290)
    {
        base = {L10N("violett", "violet")};
    }
    else if (h >= 290 && h < 340)
    {
        base = l > 0.5 ? Word{L10N("pink", "pink")} : Word{L10N("purpur", "purple")};
    }
    else
    {
        base = {L10N("rot", "red")};
    }
    if (l < 0.3)
    {
        return dark(base);
    }
    if (l > 0.7)
    {
        return light(base);
    }
    return word(base);
}

std::string Colors::skin(int row, int index)
{
    if (row < 0 || row >= 8 || index < 1 || index > 32)
    {
        return {};
    }
    return name(kSkin[row][index - 1]);
}

std::string Colors::hair(int red, int green, int blue)
{
    // 16 steps from 0 to 255 per channel (checked in the game: red 16 is bright red, 8 dark red).
    auto channel = [](int v) { return static_cast<uint32_t>(std::clamp(v, 1, 16) - 1) * 17; };
    return name(channel(red) << 16 | channel(green) << 8 | channel(blue), true);
}
