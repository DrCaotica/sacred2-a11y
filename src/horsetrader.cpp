#include "horsetrader.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "speech.h"
#include "util.h"

#include <RmlUi/Core.h>

#include <format>
#include <string>

namespace
{
    bool g_open = false;
    std::string g_said;
    std::string g_last;
    int g_stable = 0;

    Rml::ElementDocument* doc() { return Rmlx::visibleDocument("trader_horsetrader"); }

    std::string textOf(Rml::ElementDocument* d, const char* id)
    {
        Rml::Element* e = d->GetElementById(id);
        return e ? Util::squeeze(Rmlx::text(e)) : std::string();
    }

    // The mount shown: "Name, Level, value, value ..., Kaufen 1500 Gold".
    std::string describe(Rml::ElementDocument* d)
    {
        std::string s = textOf(d, "horse-name");
        if (s.empty())
        {
            return {};   // not filled yet
        }
        if (const std::string level = textOf(d, "horse-level"); !level.empty())
        {
            s += ", " + level;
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
        const std::string price = textOf(d, "horse-price");
        if (!price.empty())
        {
            const std::string word = textOf(d, "buy-sell-message");
            s += std::format(", {} {} Gold", word.empty() ? std::string(Lang::tr("Preis", "Price")) : word, price);
            Rml::Element* buy = d->GetElementById("buy-button");
            if (buy && buy->IsPseudoClassSet("disabled"))
            {
                s += Lang::tr(", nicht verfügbar", ", not available");
            }
        }
        return s;
    }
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
        return;
    }
    const bool opened = !g_open;
    g_open = true;
    const std::string now = describe(d);
    g_stable = now == g_last ? g_stable + 1 : 0;
    g_last = now;
    if (now.empty() || g_stable < 3 || now == g_said)
    {
        return;
    }
    // After the window's name when it just opened; at once when another mount is shown.
    const bool first = g_said.empty();
    g_said = now;
    LOG("Horsetrader: {}", now);
    Speech::say(now, !first && !opened, "horse");
}

bool Horsetrader::sayCurrent()
{
    Rml::ElementDocument* d = doc();
    const std::string now = d ? describe(d) : std::string();
    if (now.empty())
    {
        return false;
    }
    Speech::say(now, true, "horse");
    return true;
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
    set("horse-level", shown == 1 ? "LVL 5" : "LVL 9");
    set("dynamic-bonus-stats",
        shown == 1
            ? "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Laufgeschwindigkeit</div><div class=\"stat-value\">+ 60 %</div></div>"
              "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Angriffswert</div><div class=\"stat-value\">+ 10</div></div>"
            : "<div class=\"bonus-stat-container\"><div class=\"stat-name\">Laufgeschwindigkeit</div><div class=\"stat-value\">+ 80 %</div></div>");
    set("horse-price", shown == 1 ? "1500" : "4200");
    mockDoc->Show();
    LOG("Horsetrader: mock-up shown ({})", shown);
}
