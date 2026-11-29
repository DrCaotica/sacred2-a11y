#include "logbook.h"
#include "questguide.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "pad.h"
#include "speech.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <format>
#include <string>
#include <vector>

namespace
{
    enum Tab { Quests, Books, Stats, TabCount };

    struct Entry
    {
        Rml::Element* el = nullptr;   // what a click opens (null: nothing to open)
        std::string text;
        bool opens = false;           // a quest or book whose page is read after the click
        std::string title;            // a quest's title alone ("Michel, der Schmiedelehrling")
    };

    bool g_open = false;
    int g_index = -1;
    Tab g_lastTab = Quests;
    int g_readIn = 0;                 // frames until the opened page is read

    Rml::ElementDocument* logDocument()
    {
        Rml::Context* ctx = Rml::GetContext(0);
        if (!ctx)
        {
            return nullptr;
        }
        for (int i = 0; i < ctx->GetNumDocuments(); ++i)
        {
            Rml::ElementDocument* d = ctx->GetDocument(i);
            if (d && d->IsVisible() && d->GetTitle() == "ingame_Logbook")
            {
                return d;
            }
        }
        return nullptr;
    }

    Rml::Element* byId(const char* id)
    {
        Rml::ElementDocument* d = logDocument();
        return d ? d->GetElementById(id) : nullptr;
    }

    const char* tabIds[] = {"quests-tab", "books-tab", "stats-tab"};

    Tab currentTab()
    {
        for (int i = 0; i < TabCount; ++i)
        {
            Rml::Element* t = byId(tabIds[i]);
            if (t && t->IsPseudoClassSet("selected"))
            {
                return static_cast<Tab>(i);
            }
        }
        return Quests;
    }

    const char* tabName(Tab t)
    {
        switch (t)
        {
        case Quests: return Lang::tr("Quests", "Quests");
        case Books: return Lang::tr("Bücher", "Books");
        case Stats: return Lang::tr("Statistik", "Statistics");
        default: return "";
        }
    }

    bool hasChildClass(Rml::Element* e, const char* cls)
    {
        if (e->IsClassSet(cls))
        {
            return true;
        }
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            Rml::Element* c = e->GetChild(i);
            if (c && !Rmlx::isTextNode(c) && hasChildClass(c, cls))
            {
                return true;
            }
        }
        return false;
    }

    std::vector<Entry> entries(Tab tab)
    {
        std::vector<Entry> out;
        auto children = [](Rml::Element* list, auto&& each) {
            if (!list)
            {
                return;
            }
            for (int i = 0; i < list->GetNumChildren(false); ++i)
            {
                Rml::Element* c = list->GetChild(i);
                if (c && !Rmlx::isTextNode(c) && c->IsVisible(false))
                {
                    each(c);
                }
            }
        };
        if (tab == Quests)
        {
            children(byId("chapter-button-list"), [&](Rml::Element* c) {
                std::string t = std::format("{} {}", Lang::tr("Kapitel", "Chapter"), Rmlx::text(c));
                if (c->IsClassSet("current-chapter"))
                {
                    t += Lang::tr(", gewählt", ", chosen");
                }
                out.push_back({c, t, false});
            });
            // Between the quests stand the headings of quest chains (li.intended without a click, "Leidige
            // Piraten"); the quests below one are indented (class "intended"). A heading is no entry: it is said
            // with its quests.
            std::string chain;
            children(byId("active-quests-list"), [&](Rml::Element* c) {
                if (!c->IsClassSet("active-quest-list-item"))
                {
                    chain = Rmlx::text(c);
                    return;
                }
                std::string t = Rmlx::text(c);
                const std::string title = t;
                if (!c->IsClassSet("intended"))
                {
                    chain.clear();
                }
                if (hasChildClass(c, "quest-list-icon-main"))
                {
                    t += Lang::tr(", Hauptquest", ", main quest");
                }
                if (hasChildClass(c, "quest-list-icon-won"))
                {
                    t += Lang::tr(", gelöst", ", solved");
                }
                if (hasChildClass(c, "quest-list-icon-lost"))
                {
                    t += Lang::tr(", gescheitert", ", failed");
                }
                if (c->IsPseudoClassSet("checked"))
                {
                    t += Lang::tr(", geöffnet", ", opened");
                }
                if (!chain.empty())
                {
                    t += std::format(", {}: {}", Lang::tr("Questreihe", "quest chain"), chain);
                }
                out.push_back({c, t, true, title});
            });
        }
        else if (tab == Books)
        {
            std::string category;
            children(byId("books-list"), [&](Rml::Element* c) {
                if (hasChildClass(c, "book-category") && !hasChildClass(c, "book-title"))
                {
                    category = Rmlx::text(c);
                    return;
                }
                std::string t = Rmlx::text(c);
                if (!category.empty())
                {
                    t += ", " + category;
                }
                out.push_back({c, t, true});
            });
        }
        else
        {
            children(byId("stats-list"), [&](Rml::Element* c) {
                std::string title;
                std::string value;
                for (int i = 0; i < c->GetNumChildren(false); ++i)
                {
                    Rml::Element* part = c->GetChild(i);
                    if (part && part->IsClassSet("stats-list-title")) title = Rmlx::text(part);
                    if (part && part->IsClassSet("stats-list-content")) value = Rmlx::text(part);
                }
                out.push_back({nullptr, value.empty() ? title : title + ": " + value, false});
            });
            children(byId("achievement-list"), [&](Rml::Element* c) {
                if (c->GetTagName() != "li")
                {
                    return;
                }
                std::string caption, description, points;
                bool locked = false;
                std::vector<Rml::Element*> stack{c};
                while (!stack.empty())
                {
                    Rml::Element* e = stack.back();
                    stack.pop_back();
                    if (e->IsClassSet("achievement-caption")) caption = Rmlx::text(e);
                    else if (e->IsClassSet("achievement-description")) description = Rmlx::text(e);
                    else if (e->IsClassSet("achievement-points")) points = Rmlx::text(e);
                    if (e->IsClassSet("achievement-icon"))
                    {
                        locked = Rmlx::attr(e, "src").find("locked") != std::string::npos;
                    }
                    for (int i = 0; i < e->GetNumChildren(false); ++i)
                    {
                        Rml::Element* k = e->GetChild(i);
                        if (k && !Rmlx::isTextNode(k)) stack.push_back(k);
                    }
                }
                std::string t = std::format("{}: {}, {}", Lang::tr("Erfolg", "Achievement"), caption, description);
                if (!points.empty())
                {
                    t += std::format(", {} {}", points, Lang::tr("Punkte", "points"));
                }
                if (locked)
                {
                    t += Lang::tr(", nicht erreicht", ", not achieved");
                }
                out.push_back({nullptr, t, false});
            });
        }
        return out;
    }

    // The quest page: title, difficulty, rewards, story, goals.
    std::string questPage()
    {
        std::vector<std::string> parts;
        if (Rml::Element* t = byId("quest-title"))
        {
            parts.push_back(Rmlx::text(t));
        }
        if (Rml::Element* stars = byId("quest-difficulty-stars"))
        {
            int n = 0;
            for (int i = 0; i < stars->GetNumChildren(false); ++i)
            {
                Rml::Element* s = stars->GetChild(i);
                n += s && s->IsVisible(false) && s->IsClassSet("star");
            }
            if (n > 0)
            {
                parts.push_back(std::format("{}: {} {}", Lang::tr("Schwierigkeit", "Difficulty"), n,
                    n == 1 ? Lang::tr("Stern", "star") : Lang::tr("Sterne", "stars")));
            }
        }
        if (Rml::Element* gold = byId("quest-reward-gold-text"))
        {
            const std::string g = Rmlx::text(gold);
            if (!g.empty() && g != "0")
            {
                parts.push_back(std::format("{}: {} Gold", Lang::tr("Belohnung", "Reward"), g));
            }
        }
        if (Rml::Element* d = byId("quest-description"))
        {
            parts.push_back(Rmlx::text(d));
        }
        if (Rml::Element* tasks = byId("quest-task-list"))
        {
            for (int i = 0; i < tasks->GetNumChildren(false); ++i)
            {
                Rml::Element* li = tasks->GetChild(i);
                if (!li || Rmlx::isTextNode(li) || !li->IsVisible(false))
                {
                    continue;
                }
                std::string label, counter;
                std::vector<Rml::Element*> stack{li};
                while (!stack.empty())
                {
                    Rml::Element* e = stack.back();
                    stack.pop_back();
                    if (e->IsClassSet("quest-task-list-item-label")) label = Rmlx::text(e);
                    else if (e->IsClassSet("task-counter")) counter = Rmlx::text(e);
                    for (int k = 0; k < e->GetNumChildren(false); ++k)
                    {
                        Rml::Element* c = e->GetChild(k);
                        if (c && !Rmlx::isTextNode(c)) stack.push_back(c);
                    }
                }
                std::string t = std::format("{}: {}", Lang::tr("Ziel", "Goal"), label);
                if (!counter.empty())
                {
                    t += std::format(", {} {}", counter, Lang::tr("übrig", "left"));
                }
                if (hasChildClass(li, "quest-list-icon-won"))
                {
                    t += Lang::tr(", erledigt", ", done");
                }
                else if (hasChildClass(li, "quest-list-icon-lost"))
                {
                    t += Lang::tr(", gescheitert", ", failed");
                }
                parts.push_back(t);
            }
        }
        std::string out;
        for (const std::string& p : parts)
        {
            if (p.empty())
            {
                continue;
            }
            if (!out.empty())
            {
                const char last = out.back();
                out += (last == '.' || last == '!' || last == '?') ? " " : ". ";
            }
            out += p;
        }
        return out;
    }

    std::string pageText()
    {
        const Tab tab = currentTab();
        if (tab == Quests)
        {
            return questPage();
        }
        if (tab == Books)
        {
            if (Rml::Element* c = byId("book-content"))
            {
                return Rmlx::text(c);
            }
        }
        return {};
    }

    void readPage()
    {
        const std::string page = pageText();
        if (!page.empty())
        {
            Speech::say(page, false, "logbook");
        }
    }

    void sayEntry(bool open)
    {
        const std::vector<Entry> list = entries(currentTab());
        if (list.empty())
        {
            g_index = -1;
            Speech::say(Lang::tr("Leer", "Empty"), true, "logbook");
            return;
        }
        const int n = static_cast<int>(list.size());
        g_index = (g_index % n + n) % n;
        const Entry& e = list[static_cast<size_t>(g_index)];
        Speech::say(std::format("{}, {} {} {}", e.text, g_index + 1, Lang::tr("von", "of"), n), true, "logbook");
        if (e.el && (open || e.opens))
        {
            e.el->Click();
            if (e.opens)
            {
                g_readIn = 4;
            }
        }
    }

    // The goals of the quest page in their order: true for those marked as done. Empty when the page shown is not
    // this quest's (it changes some frames after the click).
    std::vector<bool> goalsDone(const std::string& title)
    {
        std::vector<bool> out;
        Rml::Element* shown = byId("quest-title");
        Rml::Element* tasks = byId("quest-task-list");
        if (!shown || !tasks || Rmlx::text(shown) != title)
        {
            return out;
        }
        for (int i = 0; i < tasks->GetNumChildren(false); ++i)
        {
            Rml::Element* li = tasks->GetChild(i);
            if (li && !Rmlx::isTextNode(li) && li->IsVisible(false))
            {
                out.push_back(hasChildClass(li, "quest-list-icon-won"));
            }
        }
        return out;
    }

    // Enter on a quest: the guide follows it. The entry's click is "OnQuestClick(entry, step)".
    void trackQuest()
    {
        const std::vector<Entry> list = entries(currentTab());
        if (g_index < 0 || g_index >= static_cast<int>(list.size()) || !list[static_cast<size_t>(g_index)].el)
        {
            return;
        }
        const Entry& e = list[static_cast<size_t>(g_index)];
        const std::string on = Rmlx::attr(e.el, "onclick");
        const size_t open = on.find("OnQuestClick(");
        if (open == std::string::npos)
        {
            return;
        }
        char* next = nullptr;
        const uint32_t entry = static_cast<uint32_t>(std::strtoul(on.c_str() + open + 13, &next, 10));
        while (next && (*next == ',' || *next == ' '))
        {
            ++next;
        }
        const uint32_t step = next ? static_cast<uint32_t>(std::strtoul(next, nullptr, 10)) : 0;
        // The title: the entry's text up to its first comma ("Ende einer Reise - Beginn einer Reise, Hauptquest").
        // The title: the quest's own (it may hold a comma: "Michel, der Schmiedelehrling").
        const std::string title = e.title.empty() ? e.text.substr(0, e.text.find(", ")) : e.title;
        if (!QuestGuide::track(entry, step, title, goalsDone(title)))
        {
            Speech::say(Lang::tr("Für diese Quest kennt die Mod kein Ziel", "The mod knows no target for this quest"), false, "logbook");
        }
    }

    void switchTab(int delta)
    {
        const Tab next = static_cast<Tab>(((currentTab() + delta) % TabCount + TabCount) % TabCount);
        if (Rml::Element* t = byId(tabIds[next]))
        {
            t->Click();
        }
        g_index = -1;
        g_lastTab = next;
        const size_t n = entries(next).size();
        Speech::say(std::format("{}, {} {}", tabName(next), n, n == 1 ? Lang::tr("Eintrag", "entry") : Lang::tr("Einträge", "entries")),
            true, "logbook");
    }

    // ---- With the gamepad -----------------------------------------------------------------------------------
    //
    // L2 / R2 change the tab. In the quests (and books) the game has a selection of its own, moved with the D-pad;
    // it marks the entry with the class "hover". The page beside the list stays the one of the entry last opened
    // (":checked") until Cross opens the selected one (the game's click). The statistics have no selection: they
    // are read with the mod's own list.
    std::string g_padSaid;
    std::string g_padKey;
    int g_padStable = 0;
    int g_padTabStable = 0;
    bool g_padFirst = true;
    int g_pageWait = 0;           // after Cross: frames left for the page to change
    bool g_trackLater = false;    // ... and then the guide follows the quest
    std::string g_pageBefore;

    void padFollow()
    {
        const Tab tab = currentTab();
        if (tab != g_lastTab)
        {
            if (++g_padTabStable < 2)
            {
                return;
            }
            g_lastTab = tab;
            g_index = -1;
            g_readIn = 0;
            g_padSaid.clear();
            g_padFirst = true;   // the entry chosen there is said after the tab's name
            const size_t n = entries(tab).size();
            Speech::say(std::format("{}, {} {}", tabName(tab), n, n == 1 ? Lang::tr("Eintrag", "entry") : Lang::tr("Einträge", "entries")),
                true, "logbook");
        }
        g_padTabStable = 0;
        const std::vector<Entry> list = entries(tab);
        int at = -1;
        for (size_t i = 0; i < list.size() && at < 0; ++i)
        {
            Rml::Element* e = list[i].el;
            if (e && list[i].opens && (e->IsClassSet("hover") || e->IsPseudoClassSet("hover")))
            {
                at = static_cast<int>(i);
            }
        }
        if (at < 0)
        {
            g_padStable = 0;
            g_padKey.clear();
            g_pageWait = 0;
            return;
        }
        const Entry& e = list[static_cast<size_t>(at)];
        // The entry by what it opens: its text changes when it is opened, and the game builds the list anew then.
        const std::string key = std::format("{} {}", e.el->GetId(), Rmlx::attr(e.el, "onclick"));
        g_padStable = key == g_padKey ? g_padStable + 1 : 0;
        g_padKey = key;
        if (g_padStable == 2 && key != g_padSaid)
        {
            const bool interrupt = !g_padFirst;
            g_padFirst = false;
            g_padSaid = key;
            g_index = at;
            Speech::say(std::format("{}, {} {} {}", e.text, at + 1, Lang::tr("von", "of"), list.size()), interrupt, "logbook");
            // The page beside the list is the opened entry's (the one last chosen with Cross), not the selected
            // one's: it is read only when the selection is on that entry.
            g_readIn = e.el->IsPseudoClassSet("checked") ? 4 : 0;
        }
        // Cross on a quest: the game opens it (its page is shown now), and the guide follows it as with Enter.
        if (Pad::pressedAlone(Pad::Cross))
        {
            g_index = at;
            // The guide follows it once its page is shown (the page tells which goals are done already).
            g_trackLater = tab == Quests;
            if (g_trackLater && e.el->IsPseudoClassSet("checked"))
            {
                LOG("Logbook: Cross on a quest: the guide follows it");
                g_trackLater = false;
                trackQuest();
            }
            // The new page comes some frames later (not at all when the entry was open already).
            g_readIn = 0;
            g_pageBefore = pageText();
            g_pageWait = 60;
        }
        if (g_pageWait > 0 && (--g_pageWait == 0 || pageText() != g_pageBefore))
        {
            g_pageWait = 0;
            g_readIn = 3;
            if (g_trackLater)
            {
                LOG("Logbook: Cross on a quest: the guide follows it");
                g_trackLater = false;
                trackQuest();
            }
        }
    }
}

bool Logbook::active()
{
    return g_open;
}

void Logbook::step(int delta)
{
    if (delta > 0)
    {
        ++g_index;
    }
    else
    {
        g_index = g_index < 0 ? -1 : g_index - 1;
    }
    sayEntry(false);
}

void Logbook::switchTab(int delta)
{
    ::switchTab(delta);
}

void Logbook::activate()
{
    if (g_index >= 0)
    {
        sayEntry(true);
        trackQuest();
    }
}

bool Logbook::sayCurrent()
{
    if (!g_open || g_index < 0)
    {
        return false;
    }
    sayEntry(false);
    if (currentTab() != Stats)
    {
        g_readIn = 2;
    }
    return true;
}

void Logbook::frame()
{
    const bool open = logDocument() != nullptr;
    if (open && !g_open)
    {
        g_index = -1;
        g_lastTab = currentTab();
        g_padSaid.clear();
        g_padFirst = true;
        const size_t n = entries(g_lastTab).size();
        Speech::say(std::format("{}, {} {}", tabName(g_lastTab), n, n == 1 ? Lang::tr("Eintrag", "entry") : Lang::tr("Einträge", "entries")),
            false, "logbook");
    }
    g_open = open;
    if (!open)
    {
        g_readIn = 0;
        return;
    }
    if (g_readIn > 0 && --g_readIn == 0)
    {
        readPage();
    }
    if (World::inputDevice() == 1)
    {
        padFollow();
    }
    else
    {
        g_padSaid.clear();
        g_padTabStable = 0;
    }
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::pressed(VK_RIGHT)) switchTab(1);
    else if (Keys::pressed(VK_LEFT)) switchTab(-1);
    else if (Keys::repeated(VK_DOWN)) { step(1); }
    else if (Keys::repeated(VK_UP)) { step(-1); }
    else if (Keys::pressed(VK_HOME)) { g_index = 0; sayEntry(false); }
    else if (Keys::pressed(VK_END)) { g_index = -1; sayEntry(false); }
    else if (Keys::pressed(VK_RETURN))
    {
        activate();
    }
}
