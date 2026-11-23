#pragma once
namespace Rml { class Context; }

namespace A11y
{
    // After each Rml::Context::Update, on the game's thread.
    void onContextUpdated(Rml::Context* context);
    // Before the game passes a key to RmlUi (Rml::Context::ProcessKeyDown): true when the mod takes it.
    bool takeKeyDown(Rml::Context* context, int key, int modifiers);
}
