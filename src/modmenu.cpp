#include "modmenu.h"
#include "audio.h"
#include "config.h"
#include "lang.h"
#include "log.h"
#include "rml.h"
#include "util.h"
#include "world.h"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

namespace
{
    constexpr const wchar_t* kSection = L"A11y.Volumes";
    constexpr const char* kButtonId = "a11y-button";
    constexpr const char* kPanelId = "options-panel-a11y";
    // The game's four categories: their buttons and panels.
    constexpr const char* kGameButtons[] = {"graphics-button", "gameplay-button", "sound-button", "controls-button"};
    constexpr const char* kGamePanels[] = {"options-panel-graphics", "options-panel-gameplay", "options-panel-sound",
        "options-panel-controls"};

    using Cue = Cues::Cue;

    // A sound of the glossary: its name and what it means.
    struct Sound
    {
        Cue cue;
        const char* de;
        const char* en;
        const char* deText;
        const char* enText;
    };
    struct Group
    {
        const char* de;
        const char* en;
        std::vector<Sound> sounds;
    };

    const std::vector<Group>& groups()
    {
        static const std::vector<Group> list = {
            {L10N("Gegner", "Enemies"),
                {
                    {Cue::Enemy, L10N("Gegner", "Enemy"),
                        L10N("Ein Gegner bis 40 Meter entfernt, aus seiner Richtung; je näher, desto schneller.",
                            "An enemy up to 40 metres away, from its direction; the nearer, the faster.")},
                    {Cue::EnemyInRange, L10N("Gegner in Reichweite", "Enemy in range"),
                        L10N("Zwei aufsteigende Töne: ein Gegner, den die Fernwaffe des Helden von hier aus erreicht.",
                            "Two rising notes: an enemy the hero's ranged weapon reaches from here.")},
                }},
            {L10N("Figuren und Orte", "Characters and places"),
                {
                    {Cue::Npc, L10N("Figur", "Character"),
                        L10N("Eine Figur, die man ansprechen kann, dazu der Trägersklave, Pferde und Reittiere.",
                            "A character you can talk to, also the Carrier Imp, horses and mounts.")},
                    {Cue::QuestNpc, L10N("Figur mit Quest", "Character with a quest"),
                        L10N("Eine Figur, die jetzt eine Quest vergibt oder bei der eine Quest abzugeben ist.",
                            "A character who gives a quest now, or to whom a quest is to be handed in.")},
                    {Cue::Container, L10N("Truhen und Behälter", "Chests and containers"),
                        L10N("Eine noch nicht geöffnete Truhe, ein Fass, eine Kiste, ein Sarg, ein Korb oder ein Krug.",
                            "A chest not yet opened, a barrel, a box, a coffin, a basket or a jug.")},
                    {Cue::Door, L10N("Tür", "Door"),
                        L10N("Eine Haustür, die sich öffnen lässt.", "A house door that can be opened.")},
                    {Cue::Soulstone, L10N("Seelenstein", "Resurrection Monolith"),
                        L10N("Dauerklang: ein Seelenstein, aktiviert oder nicht.",
                            "Continuous sound: a Resurrection Monolith, activated or not.")},
                }},
            {L10N("Gegenstände am Boden", "Items on the ground"),
                {
                    {Cue::Gold, L10N("Gold", "Gold"),
                        L10N("Dauerklang: Gold am Boden.", "Continuous sound: gold on the ground.")},
                    {Cue::Potion, L10N("Trank", "Potion"),
                        L10N("Dauerklang: ein Trank am Boden.", "Continuous sound: a potion on the ground.")},
                    {Cue::ItemNormal, L10N("Gegenstand, gewöhnlich", "Item, common"),
                        L10N("Dauerklang: ein gewöhnlicher Gegenstand am Boden (weißer Name).",
                            "Continuous sound: a common item on the ground (white name).")},
                    {Cue::ItemMagic, L10N("Gegenstand, magisch", "Item, magic"),
                        L10N("Dauerklang: ein magischer Gegenstand am Boden (blauer Name).",
                            "Continuous sound: a magic item on the ground (blue name).")},
                    {Cue::ItemRare, L10N("Gegenstand, selten", "Item, rare"),
                        L10N("Dauerklang: ein seltener Gegenstand am Boden (gelber Name).",
                            "Continuous sound: a rare item on the ground (yellow name).")},
                    {Cue::ItemLegendary, L10N("Gegenstand, einzigartig oder Set", "Item, unique or set"),
                        L10N("Dauerklang: ein einzigartiger Gegenstand (oranger Name) oder Teil eines Sets (grüner Name) am Boden.",
                            "Continuous sound: a unique item (orange name) or a set item (green name) on the ground.")},
                }},
            {L10N("Führung", "Guidance"),
                {
                    {Cue::Guide, L10N("Leitton", "Guide tone"),
                        L10N("Kurzer Ton aus der Richtung des Weges zum gesetzten Ziel; tiefer, wenn der Weg hinter dem Helden liegt, schneller, je näher das Ziel.",
                            "A short tone from the direction of the way to the target; lower when the way lies behind the hero, faster the nearer the target.")},
                    {Cue::Arrive, L10N("Angekommen", "Arrived"),
                        L10N("Dreiklang: das Ziel ist erreicht, oder näher geht es nicht.",
                            "A chord: the target is reached, or it gets no nearer.")},
                    {Cue::Bend, L10N("Umkehr in der Höhle", "Turning back in a cave"),
                        L10N("Beim Erkunden einer Höhle: dieser Gang ist fertig, der Weg kehrt um.",
                            "Exploring a cave: this passage is done, the way turns back.")},
                    {Cue::Wall, L10N("Wände", "Walls"),
                        L10N("Leises Rauschen aus der Richtung naher Wände (etwa 2,5 Meter, im Haus 1 Meter), hinter dem Helden eine Oktave tiefer. Die Taste V schaltet es ebenfalls an und aus.",
                            "A quiet wind from the direction of walls close by (about 2.5 metres, 1 metre in a house), an octave lower behind the hero. The key V turns it on and off as well.")},
                }},
            {L10N("Kampf", "Combat"),
                {
                    {Cue::Ready, L10N("Kampfkunst bereit", "Combat art ready"),
                        L10N("Glockenklang: eine Kampfkunst hat sich wieder aufgeladen.",
                            "A chime: a combat art has recharged.")},
                }},
        };
        return list;
    }

    const Sound* soundOf(Cue cue)
    {
        for (const Group& g : groups())
        {
            for (const Sound& s : g.sounds)
            {
                if (s.cue == cue)
                {
                    return &s;
                }
            }
        }
        return nullptr;
    }

    // The objects' sounds: [Sound] ObjectVolume is their starting volume.
    bool isObject(Cue cue)
    {
        switch (cue)
        {
        case Cue::Npc: case Cue::QuestNpc: case Cue::Container: case Cue::Door: case Cue::Gold: case Cue::Potion:
        case Cue::ItemNormal: case Cue::ItemMagic: case Cue::ItemRare: case Cue::ItemLegendary: case Cue::Soulstone:
            return true;
        default:
            return false;
        }
    }

    std::string key(Cue cue)
    {
        return Util::utf8(Cues::cueKey(cue));
    }

    // ---- Rows ----------------------------------------------------------------------------------------------

    enum class RowType { All, Master, On, Volume };
    struct Row
    {
        RowType type;
        Cue cue = Cue::Count;
    };

    std::string rowId(const Row& r)
    {
        switch (r.type)
        {
        case RowType::All: return "a11y-all";
        case RowType::Master: return "a11y-master";
        case RowType::On: return "a11y-on-" + key(r.cue);
        case RowType::Volume: return "a11y-vol-" + key(r.cue);
        }
        return {};
    }

    // The row an element belongs to (the row itself or one of its arrows / its value).
    bool rowOf(Rml::Element* e, Row& out, Rml::Element** rowElement = nullptr)
    {
        for (int depth = 0; e && depth < 2; ++depth, e = e->GetParentNode())
        {
            const std::string& id = e->GetId();
            if (!id.starts_with("a11y-") || id == kButtonId || id.ends_with("-value"))
            {
                continue;
            }
            if (rowElement)
            {
                *rowElement = e;
            }
            if (id == "a11y-all")
            {
                out = {RowType::All};
                return true;
            }
            if (id == "a11y-master")
            {
                out = {RowType::Master};
                return true;
            }
            const bool on = id.starts_with("a11y-on-");
            const bool vol = id.starts_with("a11y-vol-");
            if (!on && !vol)
            {
                return false;
            }
            const std::string k = id.substr(on ? 8 : 9);
            for (int c = 0; c < static_cast<int>(Cue::Count); ++c)
            {
                if (key(static_cast<Cue>(c)) == k)
                {
                    out = {on ? RowType::On : RowType::Volume, static_cast<Cue>(c)};
                    return true;
                }
            }
            return false;
        }
        return false;
    }

    int percent(float v)
    {
        return static_cast<int>(std::lround(v * 100.0f));
    }

    std::string onOff(bool on)
    {
        return on ? Lang::tr("an", "on") : Lang::tr("aus", "off");
    }

    std::string percentText(int p)
    {
        return Lang::format(Lang::tr("{} %", "{}%"), p);
    }

    std::string valueText(const Row& r)
    {
        switch (r.type)
        {
        case RowType::All: return onOff(Cues::allOn());
        case RowType::Master: return percentText(percent(Cues::master()));
        case RowType::On: return onOff(Cues::enabled(r.cue));
        case RowType::Volume: return percentText(percent(Cues::gain(r.cue)));
        }
        return {};
    }

    std::string captionText(const Row& r)
    {
        const Sound* s = soundOf(r.cue);
        switch (r.type)
        {
        case RowType::All: return Lang::tr("Alle Klänge der Mod", "All of the mod's sounds");
        case RowType::Master: return Lang::tr("Gesamtlautstärke der Mod", "Overall volume of the mod");
        case RowType::On: return s ? Lang::tr(s->de, s->en) : std::string();
        case RowType::Volume:
            return s ? Lang::format(Lang::tr("{}, Lautstärke", "{}, volume"), Lang::tr(s->de, s->en)) : std::string();
        }
        return {};
    }

    std::string escape(const std::string& text)
    {
        std::string out;
        for (char c : text)
        {
            switch (c)
            {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
            }
        }
        return out;
    }

    std::string rowRml(const Row& r)
    {
        const std::string id = rowId(r);
        return std::format("<li id=\"{0}\" class=\"option-container\"><label class=\"option-caption\">{1}</label>"
                           "<button class=\"button-previous\"></button><label id=\"{0}-value\" class=\"value-label\">{2}</label>"
                           "<button class=\"button-next\"></button></li>",
            id, escape(captionText(r)), escape(valueText(r)));
    }

    std::vector<Row> allRows()
    {
        std::vector<Row> rows = {{RowType::All}, {RowType::Master}};
        for (const Group& g : groups())
        {
            for (const Sound& s : g.sounds)
            {
                rows.push_back({RowType::On, s.cue});
                rows.push_back({RowType::Volume, s.cue});
            }
        }
        return rows;
    }

    std::string panelRml()
    {
        std::string rml = std::format("<div class=\"category-caption\"><span>{}</span></div>",
            escape(Lang::tr("Barrierefreiheit", "Accessibility")));
        rml += "<div id=\"options-panel-a11y-scroll-container\" class=\"scrollable\"><ul>";
        rml += rowRml({RowType::All});
        rml += rowRml({RowType::Master});
        for (const Group& g : groups())
        {
            rml += std::format("<li class=\"sub-category-caption\"><div class=\"ornament-left\"></div>"
                               "<label class=\"option-sub-element\">{}</label><div class=\"ornament-right\"></div></li>",
                escape(Lang::tr(g.de, g.en)));
            for (const Sound& s : g.sounds)
            {
                rml += rowRml({RowType::On, s.cue});
                rml += rowRml({RowType::Volume, s.cue});
            }
        }
        rml += "</ul></div>";
        return rml;
    }

    // ---- State ---------------------------------------------------------------------------------------------

    bool g_loaded = false;
    bool g_active = false;              // our panel is shown (in place of the game's)
    Rml::Element* g_shownPanel = nullptr;   // the game's panel that was shown before ours (its place)

    void previewCue(Cue cue)
    {
        const float level = Cues::gain(cue) * Cues::master();
        if (cue == Cue::Guide)
        {
            Audio::ping(0.0f, 1.0f, 1.0f, Audio::kPingLevel * level);
        }
        else if (cue == Cue::Arrive)
        {
            Audio::arrive(Audio::kArriveLevel * level);
        }
        else
        {
            Cues::preview(cue);
        }
    }

    // A property as text: the element's own (style="..." or SetProperty) or, with `computed`, as it applies.
    std::string prop(Rml::Element* e, const std::string& name, bool computed)
    {
        const Rml::Property* p = computed ? e->GetProperty(name) : e->GetLocalProperty(name);
        return p ? p->ToString() : std::string("-");
    }

    // A game panel the game shows now (it hides the others with display: none).
    bool displayed(Rml::Element* p)
    {
        return prop(p, "display", true) != "none";
    }

    Rml::ElementDocument* settingsDocument()
    {
        return Rmlx::visibleDocument("shared_gameSettings");
    }

    void refresh(Rml::ElementDocument* doc)
    {
        if (!doc)
        {
            return;
        }
        for (const Row& r : allRows())
        {
            if (Rml::Element* v = doc->GetElementById(rowId(r) + "-value"))
            {
                v->SetInnerRML(escape(valueText(r)));
            }
        }
    }

    void showPanel(Rml::ElementDocument* doc)
    {
        Rml::Element* panel = doc ? doc->GetElementById(kPanelId) : nullptr;
        if (!panel)
        {
            return;
        }
        // The game's panels keep their own display (the game switches them); hidden only while ours is in their place.
        g_shownPanel = nullptr;
        for (const char* id : kGamePanels)
        {
            if (Rml::Element* p = doc->GetElementById(id))
            {
                LOG("ModMenu: {} display {} (own {}), visibility {} (own {})", id, prop(p, "display", true),
                    prop(p, "display", false), prop(p, "visibility", true), prop(p, "visibility", false));
                if (displayed(p))
                {
                    g_shownPanel = p;
                }
                p->SetProperty("visibility", "hidden");
            }
        }
        refresh(doc);
        panel->SetProperty("display", "flex");
        g_active = true;
        LOG("ModMenu: panel shown (in place of {})", g_shownPanel ? g_shownPanel->GetId() : std::string("none"));
        if (Rml::Element* first = doc->GetElementById("a11y-all"))
        {
            first->Focus(true);
            first->ScrollIntoView(false);
        }
    }

    void hidePanel(Rml::ElementDocument* doc, const char* why)
    {
        if (!g_active)
        {
            return;
        }
        g_active = false;
        g_shownPanel = nullptr;
        if (!doc)
        {
            LOG("ModMenu: panel gone ({})", why);
            return;
        }
        if (Rml::Element* panel = doc->GetElementById(kPanelId))
        {
            panel->SetProperty("display", "none");
        }
        for (const char* id : kGamePanels)
        {
            if (Rml::Element* p = doc->GetElementById(id))
            {
                p->RemoveProperty("visibility");
            }
        }
        LOG("ModMenu: panel hidden ({})", why);
    }

    // The settings document, visible or not (the game keeps it loaded).
    Rml::ElementDocument* anySettingsDocument()
    {
        if (Rml::ElementDocument* d = settingsDocument())
        {
            return d;
        }
        Rml::Context* ctx = Rml::GetContext(0);
        for (int i = 0; ctx && i < ctx->GetNumDocuments(); ++i)
        {
            Rml::ElementDocument* d = ctx->GetDocument(i);
            if (d && d->GetTitle() == "shared_gameSettings")
            {
                return d;
            }
        }
        return nullptr;
    }

    void change(const Row& r, bool forward)
    {
        switch (r.type)
        {
        case RowType::All:
            Cues::setAllOn(!Cues::allOn());
            Config::writeInt(kSection, L"All", Cues::allOn() ? 1 : 0);
            break;
        case RowType::Master:
        {
            const int p = std::clamp(percent(Cues::master()) + (forward ? 10 : -10), 0, 100);
            Cues::setMaster(p / 100.0f);
            Config::writeInt(kSection, L"Master", p);
            Audio::arrive(Audio::kArriveLevel * Cues::master());   // the new volume, heard
            break;
        }
        case RowType::On:
            ModMenu::setEnabled(r.cue, !Cues::enabled(r.cue));
            if (Cues::enabled(r.cue))
            {
                previewCue(r.cue);
            }
            break;
        case RowType::Volume:
        {
            const int p = std::clamp(percent(Cues::gain(r.cue)) + (forward ? 10 : -10), 0, 200);
            Cues::setGain(r.cue, p / 100.0f);
            Config::writeInt(kSection, Cues::cueKey(r.cue), p);
            previewCue(r.cue);
            break;
        }
        }
        refresh(anySettingsDocument());
    }

    // ---- Events --------------------------------------------------------------------------------------------

    // One listener for all: the button, the game's category buttons, our rows and their arrows. Never deleted
    // (the elements it hangs on come and go with the game's documents).
    class Listener : public Rml::EventListener
    {
    public:
        void ProcessEvent(Rml::Event& event) override
        {
            Rml::Element* current = event.GetCurrentElement();
            if (!current)
            {
                return;
            }
            const std::string& id = current->GetId();
            if (id == kButtonId)
            {
                if (Rml::ElementDocument* doc = settingsDocument())
                {
                    showPanel(doc);
                }
                return;
            }
            if (id == "exit-settings-button" || std::find(std::begin(kGameButtons), std::end(kGameButtons), id) != std::end(kGameButtons))
            {
                hidePanel(anySettingsDocument(), id.c_str());
                return;
            }
            Row r;
            Rml::Element* rowElement = nullptr;
            if (!rowOf(current, r, &rowElement))
            {
                return;
            }
            if (current->IsClassSet("button-previous") || current->IsClassSet("button-next"))
            {
                change(r, current->IsClassSet("button-next"));
            }
            else if (current == rowElement && event.GetTargetElement() == rowElement)
            {
                // The row itself (the gamepad's Cross, a click beside the arrows): the sound, or the switch.
                if (!ModMenu::preview(rowElement))
                {
                    change(r, true);
                }
            }
        }
    };
    void listen(Rml::Element* e)
    {
        static Listener* listener = new Listener();
        if (e)
        {
            e->AddEventListener("click", listener);
        }
    }

    // Our button among the game's category buttons, before "Zurück".
    void injectButton(Rml::ElementDocument* doc)
    {
        Rml::Element* buttons = doc->GetElementById("settings-buttons");
        if (!buttons || doc->GetElementById(kButtonId))
        {
            return;
        }
        Rml::Element* exit = doc->GetElementById("exit-settings-button");
        Rml::Element* controls = doc->GetElementById("controls-button");
        // In the main menu a spacer stands before "Zurück": ours goes before the spacer.
        Rml::Element* before = exit;
        if (exit)
        {
            const int n = buttons->GetNumChildren(false);
            for (int i = 1; i < n; ++i)
            {
                if (buttons->GetChild(i) == exit && buttons->GetChild(i - 1)->IsClassSet("vertical-spacer"))
                {
                    before = buttons->GetChild(i - 1);
                }
            }
        }
        Rml::ElementPtr button = doc->CreateElement("button");
        if (!button)
        {
            return;
        }
        button->SetId(kButtonId);
        button->SetInnerRML(escape(Lang::tr("Barrierefreiheit", "Accessibility")));
        button->SetProperty("nav-up", "#controls-button");
        button->SetProperty("nav-down", "#exit-settings-button");
        Rml::Element* added = before ? buttons->InsertBefore(std::move(button), before) : buttons->AppendChild(std::move(button));
        if (controls)
        {
            controls->SetProperty("nav-down", std::string("#") + kButtonId);
        }
        if (exit)
        {
            exit->SetProperty("nav-up", std::string("#") + kButtonId);
        }
        listen(added);
        for (const char* id : kGameButtons)
        {
            listen(doc->GetElementById(id));
        }
        listen(exit);
        LOG("ModMenu: button put into {}", doc->GetTitle());
    }

    // Our panel beside the game's four, hidden until its button is pressed.
    void injectPanel(Rml::ElementDocument* doc)
    {
        Rml::Element* options = doc->GetElementById("options-panel");
        if (!options || doc->GetElementById(kPanelId))
        {
            return;
        }
        Rml::ElementPtr panel = doc->CreateElement("div");
        if (!panel)
        {
            return;
        }
        panel->SetId(kPanelId);
        panel->SetClass("options-sub-panel", true);
        // In the game's panels' place (they stay laid out, hidden, while ours is shown).
        panel->SetProperty("display", "none");
        panel->SetProperty("position", "absolute");
        panel->SetProperty("top", "0px");
        panel->SetProperty("left", "0px");
        panel->SetProperty("width", "100%");
        panel->SetProperty("height", "100%");
        panel->SetInnerRML(panelRml());
        options->SetProperty("position", "relative");
        Rml::Element* added = options->AppendChild(std::move(panel));
        for (const Row& r : allRows())
        {
            Rml::Element* row = added->GetElementById(rowId(r));
            if (!row)
            {
                continue;
            }
            listen(row);
            const int n = row->GetNumChildren(false);
            for (int i = 0; i < n; ++i)
            {
                Rml::Element* c = row->GetChild(i);
                if (c && (c->IsClassSet("button-previous") || c->IsClassSet("button-next")))
                {
                    listen(c);
                }
            }
        }
        g_active = false;
        LOG("ModMenu: panel put into {}", doc->GetTitle());
    }
}

void ModMenu::load()
{
    const float master = Config::has(kSection, L"Master")
        ? std::clamp(Config::readInt(kSection, L"Master", 80), 0, 100) / 100.0f
        : Config::settings.soundVolume;
    Cues::setMaster(master);
    Cues::setAllOn(Config::readInt(kSection, L"All", 1) != 0);
    for (int c = 0; c < static_cast<int>(Cue::Count); ++c)
    {
        const Cue cue = static_cast<Cue>(c);
        // The old settings are the starting values: ObjectVolume, WallVolume, WallSounds.
        int volume = 100;
        bool on = true;
        if (isObject(cue))
        {
            volume = percent(Config::settings.objectVolume);
        }
        if (cue == Cue::Wall)
        {
            volume = percent(Config::settings.wallVolume);
            on = Config::settings.wallSounds;
        }
        const std::wstring k = Cues::cueKey(cue);
        Cues::setGain(cue, std::clamp(Config::readInt(kSection, k.c_str(), volume), 0, 200) / 100.0f);
        Cues::setEnabled(cue, Config::readInt(kSection, (k + L".On").c_str(), on ? 1 : 0) != 0);
    }
    g_loaded = true;
    LOG("ModMenu: settings read (master {} %, all {})", percent(Cues::master()), Cues::allOn() ? "on" : "off");
}

void ModMenu::setEnabled(Cue cue, bool on)
{
    Cues::setEnabled(cue, on);
    Config::writeInt(kSection, (std::wstring(Cues::cueKey(cue)) + L".On").c_str(), on ? 1 : 0);
    refresh(anySettingsDocument());
}

void ModMenu::frame()
{
    if (!g_loaded || !Rml::GetContext(0))
    {
        return;
    }
    for (const char* title : {"mainMenu_main", "ingame_Options"})
    {
        for (Rml::ElementDocument* doc : Rmlx::visibleDocuments(title))
        {
            injectButton(doc);
        }
    }
    Rml::ElementDocument* settings = anySettingsDocument();
    if (settings)
    {
        injectPanel(settings);
    }
    if (!g_active)
    {
        return;
    }
    // The settings closed, or the game showed one of its panels by itself (it got one of its own buttons' clicks
    // in another way): ours makes way.
    if (!settings || !settings->IsVisible())
    {
        hidePanel(settings, "the settings closed");
        return;
    }
    Rml::Element* panel = settings->GetElementById(kPanelId);
    if (!panel)
    {
        g_active = false;
        return;
    }
    for (const char* id : kGamePanels)
    {
        Rml::Element* p = settings->GetElementById(id);
        if (p && p != g_shownPanel && displayed(p))
        {
            hidePanel(settings, "the game showed another panel");
            return;
        }
    }
}

namespace
{
    // The document with the category buttons beside the settings (main menu or pause menu).
    Rml::ElementDocument* sideDocument()
    {
        for (const char* title : {"mainMenu_main", "ingame_Options"})
        {
            for (Rml::ElementDocument* d : Rmlx::visibleDocuments(title))
            {
                if (d->GetElementById("settings-buttons"))
                {
                    return d;
                }
            }
        }
        return nullptr;
    }
}

bool ModMenu::exitSettings()
{
    Rml::ElementDocument* side = settingsDocument() ? sideDocument() : nullptr;
    Rml::Element* exit = side ? side->GetElementById("exit-settings-button") : nullptr;
    if (!exit)
    {
        return false;
    }
    LOG("ModMenu: the settings closed by the gamepad's Circle");
    exit->Click();
    return true;
}

std::string ModMenu::switchCategory(int delta)
{
    Rml::ElementDocument* settings = settingsDocument();
    if (!settings)
    {
        return {};
    }
    // The category buttons beside the settings (the game hides their panel when the gamepad drives, and the
    // buttons it does not offer then with display: none of their own).
    Rml::ElementDocument* side = sideDocument();
    if (!side)
    {
        return {};
    }
    struct Category
    {
        Rml::Element* button;
        Rml::Element* panel;   // null: ours
    };
    std::vector<Category> list;
    int at = -1;
    for (size_t i = 0; i < std::size(kGameButtons); ++i)
    {
        Rml::Element* b = side->GetElementById(kGameButtons[i]);
        Rml::Element* p = settings->GetElementById(kGamePanels[i]);
        if (!b || !p || prop(b, "display", true) == "none")
        {
            continue;
        }
        if (!g_active && displayed(p))
        {
            at = static_cast<int>(list.size());
        }
        list.push_back({b, p});
    }
    if (Rml::Element* b = side->GetElementById(kButtonId))
    {
        if (g_active)
        {
            at = static_cast<int>(list.size());
        }
        list.push_back({b, nullptr});
    }
    if (list.empty())
    {
        return {};
    }
    const int n = static_cast<int>(list.size());
    const int to = at < 0 ? 0 : ((at + delta) % n + n) % n;
    Rml::Element* button = list[static_cast<size_t>(to)].button;
    LOG("ModMenu: category {} -> {}", at, button->GetId());
    button->Click();
    return Rmlx::text(button, false);   // the buttons are hidden when the gamepad drives
}

std::string ModMenu::glossary(Rml::Element* e)
{
    Row r;
    Rml::Element* rowElement = nullptr;
    if (!e || !rowOf(e, r, &rowElement) || rowElement != e || r.type != RowType::On)
    {
        return {};
    }
    const Sound* s = soundOf(r.cue);
    if (!s)
    {
        return {};
    }
    const char* how = World::inputDevice() == 1 ? Lang::tr("Kreuz spielt den Klang.", "Cross plays the sound.")
                                               : Lang::tr("Enter spielt den Klang.", "Enter plays the sound.");
    return std::string(Lang::tr(s->deText, s->enText)) + " " + how;
}

bool ModMenu::preview(Rml::Element* e)
{
    Row r;
    if (!e || !rowOf(e, r) || (r.type != RowType::On && r.type != RowType::Volume))
    {
        return false;
    }
    previewCue(r.cue);
    return true;
}
