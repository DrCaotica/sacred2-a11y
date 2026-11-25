#pragma once
// Reading the game's RmlUi element tree (rmlui.dll, RmlUi 6.1-dev). Only exported functions are called, so a
// header detail that differs from the game's build can't misread an object.
#include <RmlUi/Core.h>

#include <string>
#include <vector>

namespace Rmlx
{
    // The game's visible document with this title (in the first context), null when none is shown.
    Rml::ElementDocument* visibleDocument(const std::string& title);
    // All visible documents with this title (some are shown twice, as the two action slot bars).
    std::vector<Rml::ElementDocument*> visibleDocuments(const std::string& title);
    // All contexts of the game's RmlUi.
    std::vector<Rml::Context*> contexts();
    // An attribute as text ("" when missing or not convertible).
    std::string attr(const Rml::Element* e, const std::string& name);
    // The text an element shows: its visible text nodes, joined with spaces. Skips hidden children.
    std::string text(Rml::Element* e, bool visibleOnly = true);
    // The text of the element itself and the first visible text in its children.
    bool visible(Rml::Element* e);
    // tag#id.class1.class2
    std::string describeNode(Rml::Element* e);
    // The path from the document down to the element, for logs.
    std::string path(Rml::Element* e);
    bool isTextNode(Rml::Element* e);
    // The game's text for a key as the UI uses it ("2559934480"), through its SystemInterface::TranslateString;
    // empty when the game has no text for it (the key comes back unchanged).
    std::string translate(const std::string& key);
    // Writes the whole tree of every context into `out`.
    void dumpAll(std::string& out);
}
