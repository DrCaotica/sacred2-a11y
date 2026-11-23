#pragma once
#include <string_view>

// Speech through NVDA (nvdaControllerClient.dll, 64-bit, next to the game) or Windows' voices (SAPI), on a thread of
// its own: say() returns at once and may be called from any thread. Everything said goes into the log.
namespace Speech
{
    void start();
    // `interrupt`: stops what is being said first (focus changes); else queued after it. `reason` is for the log.
    // Identical text within 300 ms is said once.
    void say(std::string_view utf8, bool interrupt, const char* reason);
    void silence();
    const char* backend();
}
