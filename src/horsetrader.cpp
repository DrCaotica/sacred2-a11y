#include "horsetrader.h"
#include "gamedata.h"
#include "inventory.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "speech.h"
#include "util.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <format>
#include <string>
#include <vector>

namespace
{
    enum Kind { Mount, Buy, Close };

    struct Row
    {
        Kind kind = Close;
        Rml::Element* el = nullptr;   // the button (null for the mount: its arrows are #prev / #next)
        std::string text;
        bool usable = true;           // the buy button: not too expensive
        bool sell = false;            // the button sells the hero's own mount
    };

    bool g_open = false;
    std::string g_said;      // the mount as last said
    std::string g_last;
    int g_stable = 0;
    int g_row = 0;
    int g_jumpFrames = 0;    // after opening: the inventory's area goes to the horse trader
    bool g_introDone = false;
    // A purchase shows in the gold.
    long long g_gold = -1;
    std::string g_wanted;    // the mount shown, for "Bought"
    int g_afterDeal = 0;     // frames after the gold changed: a mount shown then waits for "Bought" / "Sold"
    // With the gamepad: what the game's selection was last said for.
    std::string g_padKey;
    std::string g_padSaid;
    int g_padStable = 0;

    Rml::ElementDocument* doc() { return Rmlx::visibleDocument("trader_horsetrader"); }

    template <class F>
    void walk(Rml::Element* e, F&& f)
    {
        if (!e || Rmlx::isTextNode(e))
        {
            return;
        }
        f(e);
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            walk(e->GetChild(i), f);
        }
    }

    bool within(Rml::Element* e, Rml::Element* box)
    {
        for (; e; e = e->GetParentNode())
        {
            if (e == box)
            {
                return true;
            }
        }
        return false;
    }

    std::string textOf(Rml::ElementDocument* d, const char* id)
    {
        Rml::Element* e = d->GetElementById(id);
        return e ? Util::squeeze(Rmlx::text(e)) : std::string();
    }

    long long digits(const std::string& s)
    {
        long long n = 0;
        bool any = false;
        for (char c : s)
        {
            if (c >= '0' && c <= '9')
            {
                n = n * 10 + (c - '0');
                any = true;
            }
        }
        return any ? n : -1;
    }

    // The mount shown: "Name, Level, value, value ...". Empty while the window is not filled yet.
    std::string mountText(Rml::ElementDocument* d)
    {
        std::string s = textOf(d, "horse-name");
        if (s.empty())
        {
            return {};
        }
        if (const std::string level = textOf(d, "horse-level"); !level.empty())
        {
            s += ", " + Lang::format(Lang::tr("Level {}", "level {}"), level);
        }
        if (Rml::Element* stats = d->GetElementById("dynamic-bonus-stats"))
        {
            for (int i = 0; i < stats->GetNumChildren(false); ++i)
            {
                Rml::Element* c = stats->GetChild(i);
                const std::string t = c && !Rmlx::isTextNode(c) && c->IsVisible(true) ? Util::squeeze(Rmlx::text(c)) : std::string();
                if (!t.empty())
                {
                    s += ", " + t;
                }
            }
        }
        return s;
    }

    // Too expensive: the game marks the price (class too-expensive) or disables the button; the hero's gold tells too.
    bool tooExpensive(Rml::ElementDocument* d)
    {
        for (const char* id : {"horse-price", "buy-sell-message", "buy-button"})
        {
            Rml::Element* e = d->GetElementById(id);
            if (e && (e->IsClassSet("too-expensive") || e->IsPseudoClassSet("disabled")))
            {
                return true;
            }
        }
        long long gold = 0;
        const long long price = digits(textOf(d, "horse-price"));
        return price > 0 && World::heroGold(gold) && gold < price;
    }

    // While the hero owns a mount the button sells it, whichever mount is shown ("Verkaufen 2772 Gold"; seen on
    // 3.12.2026: after a purchase every mount showed the same sell price, after selling they had prices again).
    // The button's word is the game's text: "Verkaufen" / "Sell" / "Vendre" (global.res has it under three keys, the
    // same word in every language), the file's own "1857289789" is "Kaufen" / "Purchase".
    bool selling(Rml::ElementDocument* d)
    {
        const std::string word = textOf(d, "buy-sell-message");
        if (word.empty())
        {
            return false;
        }
        for (const uint32_t key : {816877888u, 1353533368u, 1626887310u})
        {
            // The UI knows only part of the game's texts: else the table itself.
            std::string sell = Rmlx::translate(std::format("{:010}", key));
            if (sell.empty())
            {
                sell = GameData::text(key);
            }
            sell = Util::squeeze(sell);
            if (!sell.empty() && word.find(sell) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    // "Kaufen 12514 Gold" (the button's own word), with ", zu teuer, du hast 3000 Gold" when the gold is short;
    // "Verkaufen: dein Reittier, 2772 Gold" while the hero owns one.
    std::string priceText(Rml::ElementDocument* d, bool& usable)
    {
        usable = true;
        const std::string price = textOf(d, "horse-price");
        if (price.empty())
        {
            usable = false;
            return {};
        }
        const std::string word = textOf(d, "buy-sell-message");
        if (selling(d))
        {
            return Lang::format(Lang::tr("{}: dein eigenes Reittier, {} Gold", "{}: your own mount, {} Gold"), word, price);
        }
        std::string s = word.empty() ? Lang::format(Lang::tr("Kaufen {} Gold", "Buy {} Gold"), price)
                                     : Lang::format(Lang::tr("{} {} Gold", "{} {} Gold"), word, price);   // the button's own word
        if (tooExpensive(d))
        {
            usable = false;
            s += Lang::tr(", zu teuer", ", too expensive");
            long long gold = 0;
            if (World::heroGold(gold))
            {
                s += Lang::format(Lang::tr(", du hast {} Gold", ", you have {} Gold"), gold);
            }
        }
        return s;
    }

    // What is said when another mount is shown: the mount and its price.
    std::string describe(Rml::ElementDocument* d)
    {
        std::string s = mountText(d);
        if (s.empty())
        {
            return {};
        }
        bool usable = true;
        if (const std::string p = priceText(d, usable); !p.empty())
        {
            s += ", " + p;
        }
        return s;
    }

    Rml::Element* closeButton(Rml::ElementDocument* d)
    {
        Rml::Element* text = d->GetElementById("close-button-text");
        return text ? text->GetParentNode() : nullptr;
    }

    std::vector<Row> rows()
    {
        std::vector<Row> out;
        Rml::ElementDocument* d = doc();
        if (!d)
        {
            return out;
        }
        const std::string mount = mountText(d);
        out.push_back({Mount, nullptr, mount.empty() ? std::string(Lang::tr("Reittier: keins", "Mount: none"))
                                                     : Lang::format(Lang::tr("Reittier: {}", "Mount: {}"), mount)});
        Row buy{Buy, d->GetElementById("buy-button")};
        buy.sell = selling(d);
        const std::string p = priceText(d, buy.usable);
        buy.text = p.empty() ? std::string(Lang::tr("Kaufen, kein Preis", "Buy, no price")) : p;
        out.push_back(std::move(buy));
        if (Rml::Element* close = closeButton(d))
        {
            out.push_back({Close, close, std::format("{}, {}", textOf(d, "close-button-text"), Lang::tr("Pferdehändler verlassen", "leave the horse trader"))});
        }
        return out;
    }

    std::string hint(const Row& r)
    {
        const bool pad = World::inputDevice() == 1;
        switch (r.kind)
        {
        case Mount:
            return pad ? Lang::tr("R3 mit L1 und R1 wechselt das Reittier", "R3 with L1 and R1 changes the mount")
                       : Lang::tr("Pfeil links und rechts wechseln das Reittier", "Left and Right change the mount");
        case Buy:
            if (r.sell)
            {
                return pad ? Lang::tr("Kreuz verkauft es, erst danach lässt sich ein anderes kaufen", "Cross sells it, only then another one can be bought")
                           : Lang::tr("Enter verkauft es, erst danach lässt sich ein anderes kaufen", "Enter sells it, only then another one can be bought");
            }
            return r.usable ? (pad ? Lang::tr("Kreuz kauft", "Cross buys") : Lang::tr("Enter kauft", "Enter buys")) : std::string();
        default:
            return {};
        }
    }

    void sayRow(bool interrupt = true, const std::string& suffix = {})
    {
        const std::vector<Row> list = rows();
        if (list.empty())
        {
            return;
        }
        const int n = static_cast<int>(list.size());
        g_row = (g_row % n + n) % n;
        const Row& r = list[static_cast<size_t>(g_row)];
        std::string text = r.text;
        if (!suffix.empty())
        {
            text += ", " + suffix;
        }
        // On an arrow (the gamepad's selection) the suffix already says what Cross does.
        if (const std::string h = suffix.empty() || r.kind != Mount ? hint(r) : std::string(); !h.empty())
        {
            text += ", " + h;
        }
        Speech::say(std::format("{}, {}", text, Lang::format(Lang::tr("{} von {}", "{} of {}"), g_row + 1, n)), interrupt, "horse");
    }

    // The element the game's gamepad selection is on, inside the window (null: elsewhere).
    Rml::Element* padElement()
    {
        Rml::Element* el = nullptr;
        if (Rml::ElementDocument* d = doc())
        {
            for (int i = 0; i < d->GetNumChildren(false); ++i)
            {
                walk(d->GetChild(i), [&](Rml::Element* e) {
                    if (e->IsPseudoClassSet("hover") && e->IsVisible(true) && e->GetTagName() == "button")
                    {
                        el = e;
                    }
                });
            }
        }
        return el;
    }

    void padFollow()
    {
        Rml::ElementDocument* d = doc();
        Rml::Element* el = padElement();
        if (!d || !el)
        {
            g_padStable = 0;
            g_padKey.clear();
            return;
        }
        int at = 0;
        std::string suffix;
        if (el->GetId() == "prev" || el->GetId() == "next")
        {
            suffix = el->GetId() == "prev" ? Lang::tr("Pfeil zurück, Kreuz zeigt das vorige", "arrow back, Cross shows the previous one")
                                           : Lang::tr("Pfeil weiter, Kreuz zeigt das nächste", "arrow on, Cross shows the next one");
        }
        else if (Rml::Element* buy = d->GetElementById("buy-button"); buy && within(el, buy))
        {
            at = 1;
        }
        else if (Rml::Element* close = closeButton(d); close && within(el, close))
        {
            at = 2;
        }
        const std::string key = std::format("{}", static_cast<const void*>(el));
        g_padStable = key == g_padKey ? g_padStable + 1 : 0;
        g_padKey = key;
        if (g_padStable != 2 || key == g_padSaid)
        {
            return;
        }
        g_padSaid = key;
        g_row = at;
        LOG("Horsetrader: the game's selection is on '{}' (line {})", el->GetId(), at);
        sayRow(true, suffix);
    }

    void watchPurchase()
    {
        long long now = -1;
        if (!World::heroGold(now))
        {
            now = -1;
        }
        if (g_gold >= 0 && now >= 0 && now != g_gold)
        {
            LOG("Horsetrader: gold {} -> {} ('{}')", g_gold, now, g_wanted);
            if (now < g_gold)
            {
                Speech::say(Lang::format(Lang::tr("Gekauft: {}, {} Gold, jetzt {} Gold", "Bought: {}, {} Gold, now {} Gold"), g_wanted,
                    g_gold - now, now), true, "horse");
            }
            else
            {
                Speech::say(Lang::format(Lang::tr("Reittier verkauft, {} Gold, jetzt {} Gold", "Mount sold, {} Gold, now {} Gold"),
                    now - g_gold, now), true, "horse");
            }
            g_afterDeal = 60;
        }
        if (now >= 0)
        {
            g_gold = now;
        }
        if (Rml::ElementDocument* d = doc())
        {
            if (const std::string name = textOf(d, "horse-name"); !name.empty())
            {
                g_wanted = name;
            }
        }
    }

    std::string intro()
    {
        if (World::inputDevice() == 1)
        {
            return Lang::tr("Pferdehändler. Das Steuerkreuz geht zu den Pfeilen, Kaufen und Schließen, Kreuz drückt; R3 mit L1 und R1 wechselt das Reittier auch direkt",
                "Horse trader. The D-pad goes to the arrows, buy and close, Cross presses; R3 with L1 and R1 changes the mount directly as well");
        }
        return Lang::tr("Pferdehändler. Pfeil links und rechts wechseln das Reittier, Pfeil runter: Kaufen und Schließen, Tab zum Rucksack",
            "Horse trader. Left and Right change the mount, Down: buy and close, Tab to the backpack");
    }
}

bool Horsetrader::active()
{
    return g_open;
}

bool Horsetrader::padSelected()
{
    return g_open && World::inputDevice() == 1 && padElement() != nullptr;
}

void Horsetrader::enter()
{
    Speech::say(Lang::tr("Pferdehändler", "Horse trader"), true, "area");
    sayRow(false);
}

void Horsetrader::step(int delta)
{
    g_row += delta;
    sayRow();
}

void Horsetrader::choose(int delta)
{
    Rml::ElementDocument* d = doc();
    Rml::Element* b = d ? d->GetElementById(delta < 0 ? "prev" : "next") : nullptr;
    if (!b)
    {
        return;
    }
    LOG("Horsetrader: {} mount", delta < 0 ? "previous" : "next");
    g_row = 0;
    b->Click();   // the new mount is said by frame()
}

void Horsetrader::activate()
{
    const std::vector<Row> list = rows();
    if (g_row < 0 || g_row >= static_cast<int>(list.size()))
    {
        return;
    }
    const Row& r = list[static_cast<size_t>(g_row)];
    if (!r.el || (r.kind == Buy && !r.usable))
    {
        sayRow();
        return;
    }
    LOG("Horsetrader: click on '{}'", r.text);
    r.el->Click();
}

bool Horsetrader::sayCurrent()
{
    if (!g_open)
    {
        return false;
    }
    const bool alone = !Inventory::active();   // the mock-up
    if (World::inputDevice() == 1 ? !(padSelected() || alone) : !(Inventory::atHorsetrader() || alone))
    {
        return false;
    }
    sayRow();
    return true;
}

void Horsetrader::keys()
{
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::repeated(VK_DOWN)) { step(1); }
    else if (Keys::repeated(VK_UP)) { step(-1); }
    else if (Keys::pressed(VK_HOME)) { g_row = 0; sayRow(); }
    else if (Keys::pressed(VK_END)) { g_row = -1; sayRow(); }
    else if (Keys::repeated(VK_LEFT)) { choose(-1); }
    else if (Keys::repeated(VK_RIGHT)) { choose(1); }
    else if (Keys::pressed(VK_RETURN)) { activate(); }
}

void Horsetrader::frame()
{
    Rml::ElementDocument* d = doc();
    if (!d)
    {
        g_open = false;
        g_said.clear();
        g_last.clear();
        g_stable = 0;
        g_gold = -1;
        return;
    }
    if (!g_open)
    {
        g_row = 0;
        g_jumpFrames = 20;
        g_introDone = false;
        g_padKey.clear();
        g_padSaid.clear();
        g_padStable = 0;
        LOG("Horsetrader: opened{}", Inventory::active() ? " beside the inventory" : "");
    }
    g_open = true;
    // The inventory may open a frame after the window: its area goes here for a moment.
    if (g_jumpFrames > 0)
    {
        --g_jumpFrames;
        Inventory::goToHorses();
    }
    if (g_afterDeal > 0)
    {
        --g_afterDeal;
    }
    watchPurchase();
    const std::string now = describe(d);
    g_stable = now == g_last ? g_stable + 1 : 0;
    g_last = now;
    if (!now.empty() && g_stable >= 3 && now != g_said)
    {
        g_said = now;
        LOG("Horsetrader: {}", now);
        if (!g_introDone)
        {
            // When it opens: what the window is and how to use it, then the mount.
            g_introDone = true;
            Speech::say(std::format("{}. {}", intro(), now), true, "horse");
        }
        else
        {
            Speech::say(now, g_afterDeal == 0, "horse");   // after "Bought" / "Sold", not over it
        }
        g_padSaid = g_padKey;   // the selection's line reads differently now, but it was just said
    }
    if (World::inputDevice() == 1)
    {
        padFollow();
        return;
    }
    g_padSaid.clear();
}

void Horsetrader::mock()
{
    static Rml::ElementDocument* mockDoc = nullptr;
    static int shown = 0;
    Rml::Context* ctx = Rml::GetContext(0);
    if (!ctx)
    {
        return;
    }
    // First "p" shows it, the second another mount, the third closes it.
    if (mockDoc && shown >= 2)
    {
        mockDoc->Close();
        mockDoc = nullptr;
        shown = 0;
        LOG("Horsetrader: mock-up closed");
        return;
    }
    if (!mockDoc)
    {
        mockDoc = ctx->LoadDocument("ui/Ingame/trader_horsetrader.rml");
        if (!mockDoc)
        {
            LOG("Horsetrader: mock-up: the document did not load");
            return;
        }
    }
    ++shown;
    const auto set = [&](const char* id, const char* rml) {
        if (Rml::Element* e = mockDoc->GetElementById(id))
        {
            e->SetInnerRML(rml);
        }
    };
    set("horse-name", shown == 1 ? "Testpferd" : "Zweites Testpferd");
    set("horse-level", shown == 1 ? "5" : "9");
    set("dynamic-bonus-stats",
        shown == 1
            ? "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Laufgeschwindigkeit</div><div class=\"stat-value\">+ 60 %</div></div>"
              "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Angriffswert</div><div class=\"stat-value\">+ 10</div></div>"
            : "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Laufgeschwindigkeit</div><div class=\"stat-value\">+ 80 %</div></div>");
    set("horse-price", shown == 1 ? "1500" : "4200");
    mockDoc->Show();
    LOG("Horsetrader: mock-up shown ({})", shown);
}
