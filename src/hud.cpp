#include "hud.h"
#include "world.h"
#include "menu.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "speech.h"
#include "util.h"

#include <windows.h>

#include <string>
#include <unordered_map>

namespace
{
    std::unordered_map<Rml::Element*, std::string> g_fading;   // document -> text said
    std::string g_lastMessage;
    ULONGLONG g_lastMessageAt = 0;
    bool g_loading = false;
    bool g_cutscene = false;
    int g_cutsceneFrames = 0;

    Rml::ElementDocument* document(Rml::Context* ctx, const char* title, std::vector<Rml::ElementDocument*>* all = nullptr)
    {
        Rml::ElementDocument* found = nullptr;
        for (int i = 0; i < ctx->GetNumDocuments(); ++i)
        {
            Rml::ElementDocument* d = ctx->GetDocument(i);
            if (d && d->GetTitle() == title)
            {
                if (all)
                {
                    all->push_back(d);
                }
                found = d;
            }
        }
        return found;
    }

    void watchFadingTexts(Rml::Context* ctx)
    {
        std::vector<Rml::ElementDocument*> docs;
        document(ctx, "hud_FadingText", &docs);
        for (Rml::ElementDocument* d : docs)
        {
            std::string& said = g_fading[d];
            if (!d->IsVisible(false))
            {
                said.clear();
                continue;
            }
            const std::string text = Rmlx::text(d);
            if (!text.empty() && text != said)
            {
                said = text;
                g_lastMessage = text;
                g_lastMessageAt = GetTickCount64();
                Speech::say(text, false, "message");
            }
        }
    }

    void watchLoading(Rml::Context* ctx)
    {
        Rml::ElementDocument* d = document(ctx, "loadingScreen");
        const bool loading = d && d->IsVisible(false);
        if (loading != g_loading)
        {
            g_loading = loading;
            LOG("Hud: loading screen {}", loading ? "shown" : "gone");
            if (loading)
            {
                Speech::say(Lang::tr("Lädt", "Loading"), true, "loading");
            }
        }
    }

    // The black bars of a cut scene; said once they stayed for a moment (they also blink during fades).
    void watchCutscene(Rml::Context* ctx)
    {
        bool bars = false;
        if (Rml::ElementDocument* d = document(ctx, "fadeScreen"))
        {
            if (Rml::Element* b = d->GetElementById("blackbars"))
            {
                bars = d->IsVisible(false) && b->IsVisible(false);
            }
        }
        g_cutsceneFrames = bars ? g_cutsceneFrames + 1 : 0;
        const bool cutscene = g_cutsceneFrames > 20;
        if (bars && cutscene != g_cutscene)
        {
            g_cutscene = true;
            LOG("Hud: cut scene");
            Speech::say(Lang::tr("Zwischensequenz. Escape überspringt.", "Cut scene. Escape skips."), true, "cutscene");
        }
        else if (!bars && g_cutscene)
        {
            g_cutscene = false;
            LOG("Hud: cut scene over");
        }
    }
}

namespace
{
    bool g_quiet = false;

    // Watching rather than playing (see Hud::quiet).
    void watchQuiet(Rml::Context* ctx)
    {
        bool bars = false;
        bool fade = false;
        bool loading = false;
        bool hudShown = false;
        if (Rml::ElementDocument* d = document(ctx, "fadeScreen"))
        {
            Rml::Element* b = d->GetElementById("blackbars");
            Rml::Element* o = d->GetElementById("overlay");
            bars = d->IsVisible(false) && b && b->IsVisible(false);
            fade = d->IsVisible(false) && o && o->IsVisible(false);
        }
        if (Rml::ElementDocument* d = document(ctx, "loadingScreen"))
        {
            loading = d->IsVisible(false);
        }
        // The hero's portrait and the task bar: shown while one plays, hidden in cut scenes (and behind windows).
        for (const char* title : {"hud_characterDetails", "hud_taskBarCenter"})
        {
            if (Rml::ElementDocument* d = document(ctx, title))
            {
                hudShown |= d->IsVisible(false);
            }
        }
        const bool hudHidden = World::hero() && !hudShown && !Menu::active();
        const bool quiet = bars || fade || loading || hudHidden;
        if (quiet != g_quiet)
        {
            g_quiet = quiet;
            LOG("Hud: {} (bars {}, fade {}, loading {}, hud hidden {})", quiet ? "quiet" : "play", bars, fade, loading, hudHidden);
        }
    }
}

bool Hud::quiet()
{
    return g_quiet;
}

void Hud::frame()
{
    Rml::Context* ctx = Rml::GetContext(0);
    if (!ctx)
    {
        return;
    }
    watchQuiet(ctx);
    watchLoading(ctx);
    watchCutscene(ctx);
    watchFadingTexts(ctx);
}

bool Hud::saidLately(const std::string& text)
{
    return GetTickCount64() - g_lastMessageAt < 2000 && g_lastMessage.find(text) != std::string::npos;
}

void Hud::sayLastMessage()
{
    Speech::say(g_lastMessage.empty() ? Lang::tr("Keine Meldung", "No message") : g_lastMessage, true, "repeat message");
}
