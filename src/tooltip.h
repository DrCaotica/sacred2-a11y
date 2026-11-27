#pragma once
#include <functional>
#include <string>
#include <vector>

namespace Rml { class ElementDocument; }

// The game's tooltips (items_Tooltip, combatArts_Tooltip, caModification_Tooltip ...): documents with a
// #tooltip-panel that the game shows for what the mouse pointer is on. Read as lines: an element holding only a name
// and its value is one line ("Level: 1"); a key's picture is said with the text after it ("N: Benutzen").
namespace Tooltip
{
    // The visible tooltip's lines; empty when that tooltip is not shown.
    std::vector<std::string> lines(const char* title);
    // The lines of one tooltip document (the game shows a second items_Tooltip when comparing); `price`: with the
    // price line.
    std::vector<std::string> lines(Rml::ElementDocument* document, bool price = true);
    // Lines joined with ", ".
    std::string join(const std::vector<std::string>& lines);

    // Waits for a tooltip after the pointer moved: a new text settled for two frames (the same text as before only
    // once it stayed, as for two items of one kind), at most about 1.5 s.
    class Watch
    {
    public:
        // `titles`: the tooltip documents that count. `edit` may change the lines before they are joined.
        void start(std::vector<const char*> titles, std::function<void(std::vector<std::string>&)> edit = {});
        void stop() { m_frames = 0; }
        bool waiting() const { return m_frames > 0; }
        // Once per frame. True when the text is ready (in `out`), or when the wait ran out (`out` empty).
        bool frame(std::string& out);
        // The lines last read (the first is usually the name).
        const std::vector<std::string>& lastLines() const { return m_lines; }

    private:
        std::string current();

        std::vector<const char*> m_titles;
        std::function<void(std::vector<std::string>&)> m_edit;
        int m_frames = 0;
        std::string m_before;
        std::string m_last;
        int m_stable = 0;
        std::vector<std::string> m_lines;
    };
}
