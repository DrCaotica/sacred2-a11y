#include "speech.h"
#include "config.h"
#include "lang.h"
#include "log.h"
#include "util.h"

#include <windows.h>
#include <sapi.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace
{
    // nvdaControllerClient (NV Access, LGPL-2.1).
    using TestIfRunningFn = unsigned long(__stdcall*)();
    using SpeakTextFn = unsigned long(__stdcall*)(const wchar_t*);
    using CancelSpeechFn = unsigned long(__stdcall*)();
    using BrailleMessageFn = unsigned long(__stdcall*)(const wchar_t*);

    struct Nvda
    {
        HMODULE dll = nullptr;
        TestIfRunningFn testIfRunning = nullptr;
        SpeakTextFn speakText = nullptr;
        CancelSpeechFn cancelSpeech = nullptr;
        BrailleMessageFn brailleMessage = nullptr;

        bool load()
        {
            dll = LoadLibraryW((Util::gameDir() + L"\\nvdaControllerClient.dll").c_str());
            if (!dll)
            {
                return false;
            }
            testIfRunning = reinterpret_cast<TestIfRunningFn>(GetProcAddress(dll, "nvdaController_testIfRunning"));
            speakText = reinterpret_cast<SpeakTextFn>(GetProcAddress(dll, "nvdaController_speakText"));
            cancelSpeech = reinterpret_cast<CancelSpeechFn>(GetProcAddress(dll, "nvdaController_cancelSpeech"));
            brailleMessage = reinterpret_cast<BrailleMessageFn>(GetProcAddress(dll, "nvdaController_brailleMessage"));
            return testIfRunning && speakText && cancelSpeech;
        }

        bool running() const { return speakText && testIfRunning() == 0; }
    };

    struct Item
    {
        std::wstring text;
        bool interrupt;
        bool silence;
    };

    Nvda g_nvda;
    bool g_nvdaLoaded = false;
    std::atomic<const char*> g_backend{"none"};
    std::mutex g_mutex;
    std::condition_variable g_wake;
    std::deque<Item> g_queue;
    std::string g_lastText;
    ULONGLONG g_lastTick = 0;
    std::once_flag g_started;

    // A Windows voice of the mod's language (SAPI's attribute Language, hex LCIDs), if one is installed; otherwise
    // the voice stays the one Windows has chosen.
    void chooseVoice(ISpVoice* voice, Lang::Id id)
    {
        static const wchar_t* kLcids[] = {L"407", L"409;809", L"40c", L"c0a;40a", L"410", L"419", L"415", L"40e"};
        const size_t i = static_cast<size_t>(id);
        if (!voice || i >= std::size(kLcids))
        {
            return;
        }
        ISpObjectTokenCategory* category = nullptr;
        if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&category))))
        {
            return;
        }
        bool chosen = false;
        if (SUCCEEDED(category->SetId(SPCAT_VOICES, FALSE)))
        {
            std::wstring lcids = kLcids[i];
            for (size_t at = 0; at <= lcids.size() && !chosen;)
            {
                const size_t end = std::min(lcids.find(L';', at), lcids.size());
                const std::wstring want = L"Language=" + lcids.substr(at, end - at);
                at = end + 1;
                IEnumSpObjectTokens* tokens = nullptr;
                if (SUCCEEDED(category->EnumTokens(want.c_str(), nullptr, &tokens)) && tokens)
                {
                    ISpObjectToken* token = nullptr;
                    if (tokens->Next(1, &token, nullptr) == S_OK && token)
                    {
                        chosen = SUCCEEDED(voice->SetVoice(token));
                        token->Release();
                    }
                    tokens->Release();
                }
            }
        }
        category->Release();
        LOG("Speech: Windows voice for '{}' {}", Lang::code(), chosen ? "chosen" : "not installed, the default voice speaks");
    }

    void run()
    {
        using Config::Backend;
        const Backend backend = Config::settings.backend;
        if (backend == Backend::Auto || backend == Backend::Nvda)
        {
            g_nvdaLoaded = g_nvda.load();
            LOG("Speech: NVDA controller client {}", g_nvdaLoaded ? "loaded" : "not found (nvdaControllerClient.dll)");
        }
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ISpVoice* voice = nullptr;
        if ((backend == Backend::Auto || backend == Backend::Sapi) &&
            FAILED(CoCreateInstance(__uuidof(SpVoice), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&voice))))
        {
            voice = nullptr;
            LOG("Speech: SAPI voice not available");
        }
        const char* last = "";
        int voiceLang = -1;
        for (;;)
        {
            Item item;
            {
                std::unique_lock lock(g_mutex);
                g_wake.wait(lock, [] { return !g_queue.empty(); });
                item = std::move(g_queue.front());
                g_queue.pop_front();
            }
            if (backend == Backend::Log)
            {
                continue;
            }
            const bool nvda = g_nvdaLoaded && g_nvda.running();
            const char* now = nvda ? "nvda" : voice ? "sapi" : "none";
            if (std::string_view(now) != last)
            {
                LOG("Speech: speaking through {}", now);
                g_backend = now;
                last = now;
            }
            if (nvda)
            {
                if (item.interrupt || item.silence)
                {
                    g_nvda.cancelSpeech();
                }
                if (!item.text.empty())
                {
                    g_nvda.speakText(item.text.c_str());
                    if (g_nvda.brailleMessage)
                    {
                        g_nvda.brailleMessage(item.text.c_str());
                    }
                }
            }
            else if (voice)
            {
                if (voiceLang != static_cast<int>(Lang::id()))
                {
                    voiceLang = static_cast<int>(Lang::id());
                    chooseVoice(voice, Lang::id());
                }
                DWORD flags = SPF_ASYNC | SPF_IS_NOT_XML;
                if (item.interrupt || item.silence)
                {
                    flags |= SPF_PURGEBEFORESPEAK;
                }
                voice->Speak(item.text.c_str(), flags, nullptr);
            }
        }
    }
}

void Speech::start()
{
    std::call_once(g_started, [] {
        if (Config::settings.backend == Config::Backend::Log)
        {
            g_backend = "log";
        }
        std::thread(run).detach();
    });
}

void Speech::say(std::string_view text, bool interrupt, const char* reason)
{
    if (text.empty())
    {
        return;
    }
    {
        std::scoped_lock lock(g_mutex);
        const ULONGLONG now = GetTickCount64();
        if (text == g_lastText && now - g_lastTick < 300 && std::string_view(reason) != "typed")
        {
            return;
        }
        g_lastText.assign(text);
        g_lastTick = now;
        if (interrupt)
        {
            g_queue.clear();
        }
        g_queue.push_back({Util::wide(text), interrupt, false});
    }
    g_wake.notify_one();
    if (Config::settings.logLevel >= 1)
    {
        LOG("say[{}] {}: \"{}\"", interrupt ? "int" : "queue", reason, text);
    }
}

void Speech::silence()
{
    {
        std::scoped_lock lock(g_mutex);
        g_queue.clear();
        g_queue.push_back({L"", true, true});
        g_lastText.clear();
    }
    g_wake.notify_one();
}

const char* Speech::backend()
{
    return g_backend.load();
}
