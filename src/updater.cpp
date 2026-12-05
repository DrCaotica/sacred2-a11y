#include "updater.h"
#include "config.h"
#include "json.h"
#include "lang.h"
#include "log.h"
#include "speech.h"
#include "util.h"
#include "version.h"
#include "world.h"

#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <winhttp.h>
#include <detours/detours.h>
#include <miniz.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

namespace
{
    constexpr const char* kApi = "https://api.github.com/repos/DrCaotica/sacred2-a11y/releases?per_page=20";
    constexpr const char* kAsset = "Sacred2A11y-Mod.zip";
    constexpr size_t kMaxZip = 50u << 20;
    constexpr ULONGLONG kWaitAtStart = 8000;   // ms after the DLL was loaded, at most, before the game's window
    constexpr const char* kSteamAppId = "3906660";

    // ---- Versions ---------------------------------------------------------------------------------------------

    using Version = std::array<int, 3>;

    // "v0.2.0", "0.2", "1.0.3-beta" -> {0,2,0} ...; false when it does not start with a number.
    bool parseVersion(std::string_view s, Version& v)
    {
        v = {0, 0, 0};
        if (!s.empty() && (s[0] == 'v' || s[0] == 'V'))
        {
            s.remove_prefix(1);
        }
        size_t i = 0;
        for (int part = 0; part < 3; ++part)
        {
            if (i >= s.size() || s[i] < '0' || s[i] > '9')
            {
                return part > 0;
            }
            int n = 0;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9' && n < 100000)
            {
                n = n * 10 + (s[i++] - '0');
            }
            v[static_cast<size_t>(part)] = n;
            if (i >= s.size() || s[i] != '.')
            {
                return true;
            }
            ++i;
        }
        return true;
    }

    std::string text(const Version& v) { return std::format("{}.{}.{}", v[0], v[1], v[2]); }

    const Version kOwn{S2A11Y_VERSION_MAJOR, S2A11Y_VERSION_MINOR, S2A11Y_VERSION_PATCH};

    // ---- Files ------------------------------------------------------------------------------------------------

    std::wstring updateDir() { return Util::gameDir() + L"\\Sacred2A11y\\update"; }

    bool exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

    void makeDirsFor(const std::wstring& file)
    {
        for (size_t at = file.find(L'\\', 3); at != std::wstring::npos; at = file.find(L'\\', at + 1))
        {
            CreateDirectoryW(file.substr(0, at).c_str(), nullptr);
        }
    }

    void removeTree(const std::wstring& dir)
    {
        WIN32_FIND_DATAW f;
        HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                const std::wstring name = f.cFileName;
                if (name == L"." || name == L"..")
                {
                    continue;
                }
                const std::wstring p = dir + L"\\" + name;
                if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    removeTree(p);
                }
                else
                {
                    SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
                    DeleteFileW(p.c_str());
                }
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
        RemoveDirectoryW(dir.c_str());
    }

    // Files named *.old (the DLLs that were loaded while an update replaced them), in a folder and below.
    void removeOld(const std::wstring& dir, bool deep)
    {
        WIN32_FIND_DATAW f;
        HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE)
        {
            return;
        }
        do
        {
            const std::wstring name = f.cFileName;
            if (name == L"." || name == L"..")
            {
                continue;
            }
            const std::wstring p = dir + L"\\" + name;
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (deep && name != L"update")
                {
                    removeOld(p, true);
                }
            }
            else if (name.size() > 4 && name.ends_with(L".old"))
            {
                if (DeleteFileW(p.c_str()))
                {
                    LOG("Updater: removed {}", Util::utf8(p));
                }
            }
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }

    // ---- HTTP -------------------------------------------------------------------------------------------------

    struct Handle
    {
        HINTERNET h = nullptr;
        ~Handle()
        {
            if (h)
            {
                WinHttpCloseHandle(h);
            }
        }
    };

    // GET with redirects (GitHub's assets lie elsewhere). https only, unless the ini's test address is used.
    bool get(const std::string& url, std::string& out, size_t maxBytes, std::string& error)
    {
        out.clear();
        const std::wstring wurl = Util::wide(url);
        URL_COMPONENTS c{};
        c.dwStructSize = sizeof(c);
        wchar_t host[256] = {};
        wchar_t path[2048] = {};
        c.lpszHostName = host;
        c.dwHostNameLength = 255;
        c.lpszUrlPath = path;
        c.dwUrlPathLength = 2047;
        wchar_t extra[2048] = {};
        c.lpszExtraInfo = extra;
        c.dwExtraInfoLength = 2047;
        if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &c))
        {
            error = "bad address";
            return false;
        }
        const bool secure = c.nScheme == INTERNET_SCHEME_HTTPS;
        if (!secure && Config::settings.updateUrl.empty())
        {
            error = "not https";
            return false;
        }
        const std::wstring agent = Util::wide(std::format("Sacred2A11y-Updater/{}", S2A11Y_VERSION));
        Handle session{WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
        if (!session.h)
        {
            error = std::format("WinHttpOpen {}", GetLastError());
            return false;
        }
        WinHttpSetTimeouts(session.h, 3000, 4000, 4000, 8000);
        Handle connect{WinHttpConnect(session.h, host, c.nPort, 0)};
        if (!connect.h)
        {
            error = std::format("connect {}", GetLastError());
            return false;
        }
        const std::wstring object = std::wstring(path) + extra;
        Handle request{WinHttpOpenRequest(connect.h, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            secure ? WINHTTP_FLAG_SECURE : 0)};
        if (!request.h)
        {
            error = std::format("request {}", GetLastError());
            return false;
        }
        const wchar_t* headers = L"Accept: application/vnd.github+json, application/octet-stream\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
        if (!WinHttpSendRequest(request.h, headers, static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(request.h, nullptr))
        {
            error = std::format("no answer ({})", GetLastError());
            return false;
        }
        DWORD status = 0;
        DWORD size = sizeof(status);
        WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
            WINHTTP_NO_HEADER_INDEX);
        if (status != 200)
        {
            error = std::format("HTTP {}", status);
            return false;
        }
        for (;;)
        {
            DWORD available = 0;
            if (!WinHttpQueryDataAvailable(request.h, &available))
            {
                error = std::format("read {}", GetLastError());
                return false;
            }
            if (available == 0)
            {
                return true;
            }
            if (out.size() + available > maxBytes)
            {
                error = "too large";
                return false;
            }
            const size_t at = out.size();
            out.resize(at + available);
            DWORD read = 0;
            if (!WinHttpReadData(request.h, out.data() + at, available, &read))
            {
                error = std::format("read {}", GetLastError());
                return false;
            }
            out.resize(at + read);
        }
    }

    std::string sha256(const std::string& data)
    {
        BCRYPT_ALG_HANDLE alg = nullptr;
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        {
            return {};
        }
        unsigned char hash[32] = {};
        const bool ok = BCryptHash(alg, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()),
                            hash, sizeof(hash)) == 0;
        BCryptCloseAlgorithmProvider(alg, 0);
        if (!ok)
        {
            return {};
        }
        std::string hex;
        for (unsigned char b : hash)
        {
            hex += std::format("{:02x}", b);
        }
        return hex;
    }

    std::string lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    // ---- The check --------------------------------------------------------------------------------------------

    struct Release
    {
        Version version{};
        std::string tag;
        std::string date;       // "2026-12-05"
        std::string body;
        std::string zipUrl;
        size_t zipSize = 0;
        std::string zipSha;     // from GitHub's "digest" of the asset (sha256:...)
        std::string shaUrl;     // or a Sacred2A11y-Mod.zip.sha256 beside it
    };

    std::mutex g_mutex;
    std::condition_variable g_doneCv;
    bool g_done = false;                 // the check has an answer (or gave up)
    std::vector<Release> g_newer;        // newer than this DLL, newest first
    ULONGLONG g_loadedAt = 0;
    DWORD g_mainThread = 0;
    std::atomic<bool> g_offered{false};  // the dialog was shown (or the chance passed for this start)
    std::string g_updatedTo;             // after an update: the version, to be said once
    bool g_updatedSaid = false;

    std::wstring skipFile() { return updateDir() + L"\\skip.txt"; }

    std::string skippedVersion()
    {
        std::string s;
        Util::readFile(skipFile(), s);
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' '))
        {
            s.pop_back();
        }
        return s;
    }

    void check()
    {
        const std::string url = Config::settings.updateUrl.empty() ? std::string(kApi) : Config::settings.updateUrl;
        std::string answer;
        std::string error;
        std::vector<Release> newer;
        if (!get(url, answer, 4u << 20, error))
        {
            LOG("Updater: no answer from {}: {}", url, error);
        }
        else
        {
            Json::Value list;
            if (!Json::parse(answer, list) || list.type != Json::Value::Type::Array)
            {
                LOG("Updater: the answer is no list of releases ({} bytes)", answer.size());
            }
            for (const Json::Value& r : list.array)
            {
                if (r.flag("draft") || r.flag("prerelease"))
                {
                    continue;
                }
                Release rel;
                rel.tag = r.text("tag_name");
                if (!parseVersion(rel.tag, rel.version) || rel.version <= kOwn)
                {
                    continue;
                }
                rel.date = r.text("published_at").substr(0, 10);
                rel.body = r.text("body");
                if (const Json::Value* assets = r.get("assets"))
                {
                    for (const Json::Value& a : assets->array)
                    {
                        const std::string name = a.text("name");
                        if (name == kAsset)
                        {
                            rel.zipUrl = a.text("browser_download_url");
                            rel.zipSize = static_cast<size_t>(a.num("size"));
                            const std::string digest = a.text("digest");
                            if (digest.starts_with("sha256:"))
                            {
                                rel.zipSha = lower(digest.substr(7));
                            }
                        }
                        else if (name == std::string(kAsset) + ".sha256")
                        {
                            rel.shaUrl = a.text("browser_download_url");
                        }
                    }
                }
                if (rel.zipUrl.empty())
                {
                    LOG("Updater: release {} has no {}", rel.tag, kAsset);
                    continue;
                }
                newer.push_back(std::move(rel));
            }
            std::sort(newer.begin(), newer.end(), [](const Release& a, const Release& b) { return a.version > b.version; });
            if (newer.empty())
            {
                LOG("Updater: version {} is the newest", S2A11Y_VERSION);
            }
            else if (text(newer.front().version) == skippedVersion())
            {
                LOG("Updater: version {} is there, but the player chose not to be offered it", text(newer.front().version));
                newer.clear();
            }
            else
            {
                LOG("Updater: version {} is there (this is {})", text(newer.front().version), S2A11Y_VERSION);
            }
        }
        {
            std::scoped_lock lock(g_mutex);
            g_newer = std::move(newer);
            g_done = true;
        }
        g_doneCv.notify_all();
    }

    DWORD WINAPI checkThread(void*)
    {
        check();
        return 0;
    }

    // ---- What is new --------------------------------------------------------------------------------------------

    // A release's text in the player's language: sections start with <!-- lang:xx -->; else English, else German,
    // else all of it. Markdown's signs are left out (the screen reader would read them).
    std::string notesOf(const std::string& body)
    {
        std::vector<std::pair<std::string, std::string>> sections;
        std::string head;
        size_t at = 0;
        const std::string marker = "<!-- lang:";
        for (;;)
        {
            const size_t m = body.find(marker, at);
            const std::string part = body.substr(at, m == std::string::npos ? std::string::npos : m - at);
            if (sections.empty())
            {
                head += part;
            }
            else
            {
                sections.back().second += part;
            }
            if (m == std::string::npos)
            {
                break;
            }
            const size_t end = body.find("-->", m);
            if (end == std::string::npos)
            {
                break;
            }
            std::string code = body.substr(m + marker.size(), end - m - marker.size());
            code.erase(std::remove(code.begin(), code.end(), ' '), code.end());
            sections.emplace_back(code, std::string());
            at = end + 3;
        }
        std::string chosen = head;
        for (const char* want : {Lang::code(), "en", "de"})
        {
            const auto it = std::find_if(sections.begin(), sections.end(), [&](const auto& s) { return s.first == want; });
            if (it != sections.end())
            {
                chosen = it->second;
                break;
            }
        }
        std::string out;
        for (std::string line : Util::lines(chosen))
        {
            size_t start = line.find_first_not_of(" \t#");
            line = start == std::string::npos ? std::string() : line.substr(line.find_first_of('#') == 0 ? start : 0);
            for (const char* sign : {"**", "__", "`"})
            {
                for (size_t p = line.find(sign); p != std::string::npos; p = line.find(sign))
                {
                    line.erase(p, std::strlen(sign));
                }
            }
            if (line.starts_with("* "))
            {
                line[0] = '-';
            }
            if (line.empty() && (out.empty() || out.ends_with("\r\n\r\n")))
            {
                continue;
            }
            out += line + "\r\n";
        }
        while (out.ends_with("\r\n"))
        {
            out.resize(out.size() - 2);
        }
        return out;
    }

    std::string allNotes(const std::vector<Release>& newer)
    {
        std::string out;
        for (const Release& r : newer)
        {
            if (!out.empty())
            {
                out += "\r\n\r\n";
            }
            out += r.date.empty() ? Lang::format(Lang::tr("Version {}", "Version {}"), text(r.version))
                                  : Lang::format(Lang::tr("Version {} vom {}", "Version {} of {}"), text(r.version), r.date);
            const std::string notes = notesOf(r.body);
            out += "\r\n" + (notes.empty() ? std::string(Lang::tr("Keine Beschreibung.", "No description.")) : notes);
        }
        return out;
    }

    // ---- Dialogs ------------------------------------------------------------------------------------------------

    HMODULE self()
    {
        HMODULE m = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&self), &m);
        return m;
    }

    // Common controls 6 (the look of the buttons) through the DLL's own manifest (S2A11Y_UPDATER_MANIFEST in version.rc).
    struct ActCtx
    {
        HANDLE ctx = INVALID_HANDLE_VALUE;
        ULONG_PTR cookie = 0;
        ActCtx()
        {
            ACTCTXW a{};
            a.cbSize = sizeof(a);
            a.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
            a.hModule = self();
            a.lpResourceName = L"S2A11Y_UPDATER_MANIFEST";
            ctx = CreateActCtxW(&a);
            if (ctx != INVALID_HANDLE_VALUE && !ActivateActCtx(ctx, &cookie))
            {
                ReleaseActCtx(ctx);
                ctx = INVALID_HANDLE_VALUE;
            }
        }
        ~ActCtx()
        {
            if (ctx != INVALID_HANDLE_VALUE)
            {
                DeactivateActCtx(0, cookie);
                ReleaseActCtx(ctx);
            }
        }
    };

    std::wstring title() { return Util::wide(Lang::tr("Sacred 2 Barrierefreiheit", "Sacred 2 accessibility")); }

    // The notes in a read-only text field with two buttons; returns true for "Install".
    struct NewsData
    {
        std::wstring label;
        std::wstring notes;
        std::wstring install;
        std::wstring back;
        std::wstring caption;
    };

    INT_PTR CALLBACK newsProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_INITDIALOG:
        {
            const NewsData* d = reinterpret_cast<const NewsData*>(lp);
            SetWindowTextW(dlg, d->caption.c_str());
            SetDlgItemTextW(dlg, 100, d->label.c_str());
            SendDlgItemMessageW(dlg, 101, EM_SETLIMITTEXT, 0, 0);
            SetDlgItemTextW(dlg, 101, d->notes.c_str());
            SetDlgItemTextW(dlg, IDOK, d->install.c_str());
            SetDlgItemTextW(dlg, IDCANCEL, d->back.c_str());
            SetWindowPos(dlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetForegroundWindow(dlg);
            HWND edit = GetDlgItem(dlg, 101);
            SetFocus(edit);
            SendMessageW(edit, EM_SETSEL, 0, 0);
            return FALSE;   // the focus was set here
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)
            {
                EndDialog(dlg, LOWORD(wp) == IDOK ? 1 : 0);
                return TRUE;
            }
            break;
        default:
            break;
        }
        return FALSE;
    }

    // A dialog template in memory: label, text field, two buttons.
    struct Template
    {
        std::vector<WORD> w;
        void align()
        {
            if (w.size() % 2)
            {
                w.push_back(0);
            }
        }
        void dword(DWORD v)
        {
            w.push_back(LOWORD(v));
            w.push_back(HIWORD(v));
        }
        void str(const wchar_t* s)
        {
            for (; *s; ++s)
            {
                w.push_back(static_cast<WORD>(*s));
            }
            w.push_back(0);
        }
        void item(DWORD style, short x, short y, short cx, short cy, WORD id, WORD cls)
        {
            align();
            dword(style | WS_CHILD | WS_VISIBLE);
            dword(0);
            w.push_back(static_cast<WORD>(x));
            w.push_back(static_cast<WORD>(y));
            w.push_back(static_cast<WORD>(cx));
            w.push_back(static_cast<WORD>(cy));
            w.push_back(id);
            w.push_back(0xFFFF);
            w.push_back(cls);
            w.push_back(0);   // no text (set in WM_INITDIALOG)
            w.push_back(0);   // no creation data
        }
    };

    bool showNews(HWND owner, const std::vector<Release>& newer)
    {
        ActCtx act;
        NewsData d;
        d.caption = Util::wide(Lang::tr("Neuerungen", "What is new"));
        d.label = Util::wide(Lang::format(Lang::tr("Neuerungen bis Version {}:", "What is new up to version {}:"), text(newer.front().version)));
        d.notes = Util::wide(allNotes(newer));
        d.install = Util::wide(Lang::tr("Installieren", "Install"));
        d.back = Util::wide(Lang::tr("Zurück", "Back"));
        Template t;
        t.dword(DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU);
        t.dword(0);
        t.w.push_back(4);       // items
        t.w.push_back(0);
        t.w.push_back(0);
        t.w.push_back(320);
        t.w.push_back(240);
        t.w.push_back(0);       // no menu
        t.w.push_back(0);       // the standard class
        t.w.push_back(0);       // no caption (set later)
        t.w.push_back(9);       // font size
        t.str(L"Segoe UI");
        t.item(SS_LEFT, 7, 7, 306, 10, 100, 0x0082);
        t.item(ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP | WS_BORDER, 7, 20, 306, 192, 101, 0x0081);
        t.item(BS_DEFPUSHBUTTON | WS_TABSTOP, 180, 219, 64, 14, IDOK, 0x0080);
        t.item(BS_PUSHBUTTON | WS_TABSTOP, 249, 219, 64, 14, IDCANCEL, 0x0080);
        t.align();
        return DialogBoxIndirectParamW(self(), reinterpret_cast<LPCDLGTEMPLATEW>(t.w.data()), owner, newsProc,
                   reinterpret_cast<LPARAM>(&d)) == 1;
    }

    // A dialog whose text stands in a read-only text field that has the focus when it opens: NVDA reads it at once
    // and line by line with the arrows. (The TaskDialog of Windows showed NVDA its buttons only, not its text, not
    // even with the object navigation: tried in the game on 5.12.2026.) Buttons in a row, an optional check box;
    // with `done` set (a job at work), no button closes it and it ends by itself once *done is true.
    struct TextDialog
    {
        std::wstring caption;
        std::wstring text;
        std::vector<std::pair<WORD, std::wstring>> buttons;   // id, label; the first is the default
        std::wstring check;                                   // empty: no check box
        bool checked = false;
        const std::atomic<bool>* done = nullptr;
    };
    constexpr WORD kTextId = 101;
    constexpr WORD kCheckId = 104;

    INT_PTR CALLBACK textProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
    {
        TextDialog* d = reinterpret_cast<TextDialog*>(GetWindowLongPtrW(dlg, DWLP_USER));
        switch (msg)
        {
        case WM_INITDIALOG:
        {
            d = reinterpret_cast<TextDialog*>(lp);
            SetWindowLongPtrW(dlg, DWLP_USER, lp);
            SetWindowTextW(dlg, d->caption.c_str());
            SendDlgItemMessageW(dlg, kTextId, EM_SETLIMITTEXT, 0, 0);
            SetDlgItemTextW(dlg, kTextId, d->text.c_str());
            for (const auto& [id, label] : d->buttons)
            {
                SetDlgItemTextW(dlg, id, label.c_str());
            }
            if (!d->check.empty())
            {
                SetDlgItemTextW(dlg, kCheckId, d->check.c_str());
            }
            if (d->done)
            {
                SetTimer(dlg, 1, 200, nullptr);
            }
            SetWindowPos(dlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetForegroundWindow(dlg);
            HWND edit = GetDlgItem(dlg, kTextId);
            SetFocus(edit);
            SendMessageW(edit, EM_SETSEL, 0, 0);
            return FALSE;   // the focus was set here
        }
        case WM_TIMER:
            if (d && d->done && d->done->load())
            {
                KillTimer(dlg, 1);
                EndDialog(dlg, 0);
            }
            return TRUE;
        case WM_COMMAND:
        {
            const WORD id = LOWORD(wp);
            if (!d || id == kTextId || id == kCheckId)
            {
                break;
            }
            if (d->done)
            {
                return TRUE;   // not closed while files are being replaced (Escape, Alt+F4)
            }
            const bool known = id == IDCANCEL || std::any_of(d->buttons.begin(), d->buttons.end(), [&](const auto& b) { return b.first == id; });
            if (known)
            {
                d->checked = !d->check.empty() && IsDlgButtonChecked(dlg, kCheckId) == BST_CHECKED;
                EndDialog(dlg, id);
                return TRUE;
            }
            break;
        }
        default:
            break;
        }
        return FALSE;
    }

    INT_PTR showText(HWND owner, TextDialog& d)
    {
        ActCtx act;
        const short width = 300;
        const short textHeight = d.done ? 40 : 70;
        short y = 7 + textHeight + 6;
        Template t;
        const WORD items = static_cast<WORD>(1 + d.buttons.size() + (d.check.empty() ? 0 : 1));
        t.dword(DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | (d.done ? 0 : WS_SYSMENU));
        t.dword(0);
        t.w.push_back(items);
        t.w.push_back(0);
        t.w.push_back(0);
        t.w.push_back(width);
        t.w.push_back(0);   // the height, below
        const size_t heightAt = t.w.size() - 1;
        t.w.push_back(0);   // no menu
        t.w.push_back(0);   // the standard class
        t.w.push_back(0);   // no caption (set later)
        t.w.push_back(9);   // font size
        t.str(L"Segoe UI");
        t.item(ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP | WS_BORDER, 7, 7, width - 14, textHeight, kTextId, 0x0081);
        if (!d.check.empty())
        {
            t.item(BS_AUTOCHECKBOX | WS_TABSTOP, 7, y, width - 14, 12, kCheckId, 0x0080);
            y += 18;
        }
        const short bw = 80;
        short x = static_cast<short>(width - 7 - static_cast<short>(d.buttons.size()) * (bw + 5) + 5);
        for (size_t i = 0; i < d.buttons.size(); ++i, x += bw + 5)
        {
            t.item((i == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON) | WS_TABSTOP, x, y, bw, 14, d.buttons[i].first, 0x0080);
        }
        if (!d.buttons.empty())
        {
            y += 14 + 7;
        }
        t.w[heightAt] = static_cast<WORD>(y);
        t.align();
        return DialogBoxIndirectParamW(self(), reinterpret_cast<LPCDLGTEMPLATEW>(t.w.data()), owner, textProc, reinterpret_cast<LPARAM>(&d));
    }

    // A message with one button (OK).
    void message(HWND owner, const std::string& main, const std::string& content, bool)
    {
        TextDialog d;
        d.caption = title();
        d.text = Util::wide(main + ".\r\n" + content);
        d.buttons = {{IDOK, Util::wide(Lang::tr("OK", "OK"))}};
        showText(owner, d);
    }

    enum Choice { Install = IDOK, ShowNews = 102, Later = IDCANCEL };

    Choice offer(HWND owner, const Release& newest, bool& skip)
    {
        TextDialog d;
        d.caption = title();
        d.text = Util::wide(Lang::format(Lang::tr("Neue Version der Mod: {}", "New version of the mod: {}"), text(newest.version)) + ".\r\n" +
                            Lang::format(Lang::tr("Installiert ist Version {}. Das Update kommt von GitHub; deine Einstellungen bleiben erhalten.",
                                             "Version {} is installed. The update comes from GitHub; your settings are kept."),
                                S2A11Y_VERSION));
        d.buttons = {{IDOK, Util::wide(Lang::tr("Installieren", "Install"))},
            {ShowNews, Util::wide(Lang::tr("Neuerungen anzeigen", "Show what is new"))},
            {IDCANCEL, Util::wide(Lang::tr("Später", "Later"))}};
        d.check = Util::wide(Lang::tr("Diese Version nicht mehr anbieten", "Do not offer this version again"));
        const INT_PTR r = showText(owner, d);
        skip = d.checked;
        return r == IDOK ? Install : r == ShowNews ? ShowNews : Later;
    }

    // ---- Installing -------------------------------------------------------------------------------------------

    // Which paths of the zip may be written: the two DLLs and the mod's folder, nothing above the game's folder.
    bool allowed(std::string& name)
    {
        std::replace(name.begin(), name.end(), '\\', '/');
        if (name.empty() || name.front() == '/' || name.find(':') != std::string::npos)
        {
            return false;
        }
        size_t at = 0;
        while (at <= name.size())
        {
            const size_t end = std::min(name.find('/', at), name.size());
            const std::string part = name.substr(at, end - at);
            if (part == ".." || part == ".")
            {
                return false;
            }
            at = end + 1;
        }
        const std::string l = lower(name);
        return l == "dinput8.dll" || l == "nvdacontrollerclient.dll" || l.starts_with("sacred2a11y/");
    }

    struct Applied
    {
        std::wstring target;
        std::wstring backup;
        std::wstring old;     // the loaded file, renamed (empty: replaced directly)
        bool hadTarget = false;
    };

    void rollback(std::vector<Applied>& done)
    {
        for (auto it = done.rbegin(); it != done.rend(); ++it)
        {
            if (!it->old.empty())
            {
                DeleteFileW(it->target.c_str());
                MoveFileExW(it->old.c_str(), it->target.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
            else if (it->hadTarget)
            {
                CopyFileW(it->backup.c_str(), it->target.c_str(), FALSE);
            }
            else
            {
                DeleteFileW(it->target.c_str());
            }
            LOG("Updater: put back {}", Util::utf8(it->target));
        }
        done.clear();
    }

    struct Job
    {
        Release release;
        std::atomic<bool> finished{false};
        bool ok = false;
        std::string reason;     // for the player (translated)
    };

    bool install(Job& job)
    {
        const Release& r = job.release;
        std::string zip;
        std::string error;
        if (!get(r.zipUrl, zip, kMaxZip, error) || zip.empty())
        {
            LOG("Updater: download of {} failed: {}", r.zipUrl, error);
            job.reason = Lang::tr("Das Paket konnte nicht geladen werden", "the package could not be downloaded");
            return false;
        }
        if (r.zipSize && zip.size() != r.zipSize)
        {
            LOG("Updater: {} bytes instead of {}", zip.size(), r.zipSize);
            job.reason = Lang::tr("Das Paket kam unvollständig an", "the package arrived incomplete");
            return false;
        }
        std::string want = r.zipSha;
        if (want.empty() && !r.shaUrl.empty())
        {
            std::string sum;
            if (get(r.shaUrl, sum, 4096, error))
            {
                want = lower(sum.substr(0, std::min<size_t>(64, sum.find_first_of(" \t\r\n"))));
            }
        }
        if (want.size() != 64)
        {
            LOG("Updater: no SHA-256 for the package");
            job.reason = Lang::tr("GitHub nennt keine Prüfsumme für das Paket", "GitHub gives no checksum for the package");
            return false;
        }
        const std::string got = sha256(zip);
        if (got != want)
        {
            LOG("Updater: SHA-256 {} instead of {}", got, want);
            job.reason = Lang::tr("Die Prüfsumme des Pakets stimmt nicht", "the package's checksum does not match");
            return false;
        }
        LOG("Updater: {} bytes, SHA-256 checked", zip.size());

        // Unpacked into update\staging first: nothing is replaced unless all of it is there.
        const std::wstring staging = updateDir() + L"\\staging";
        removeTree(staging);
        mz_zip_archive a{};
        if (!mz_zip_reader_init_mem(&a, zip.data(), zip.size(), 0))
        {
            job.reason = Lang::tr("Das Paket ist beschädigt", "the package is damaged");
            return false;
        }
        std::vector<std::pair<std::wstring, std::wstring>> files;   // staged, target
        bool ok = true;
        bool hasDll = false;
        const mz_uint n = mz_zip_reader_get_num_files(&a);
        for (mz_uint i = 0; i < n && ok; ++i)
        {
            mz_zip_archive_file_stat st{};
            if (!mz_zip_reader_file_stat(&a, i, &st))
            {
                ok = false;
                break;
            }
            if (mz_zip_reader_is_file_a_directory(&a, i))
            {
                continue;
            }
            std::string name = st.m_filename;
            if (!allowed(name))
            {
                LOG("Updater: the package's file '{}' is not taken", st.m_filename);
                continue;
            }
            hasDll = hasDll || lower(name) == "dinput8.dll";
            std::wstring rel = Util::wide(name);
            std::replace(rel.begin(), rel.end(), L'/', L'\\');
            const std::wstring staged = staging + L"\\" + rel;
            makeDirsFor(staged);
            size_t size = 0;
            void* data = mz_zip_reader_extract_to_heap(&a, i, &size, 0);
            if (!data)
            {
                ok = false;
                break;
            }
            ok = Util::writeFileSafely(staged, std::string_view(static_cast<const char*>(data), size));
            mz_free(data);
            files.emplace_back(staged, Util::gameDir() + L"\\" + rel);
        }
        mz_zip_reader_end(&a);
        if (!ok || !hasDll)
        {
            LOG("Updater: unpacking failed (dinput8.dll there: {})", hasDll);
            job.reason = Lang::tr("Das Paket ist beschädigt", "the package is damaged");
            removeTree(staging);
            return false;
        }

        // In place, the old files kept in update\backup-<this version>.
        const std::wstring backup = updateDir() + L"\\backup-" + Util::wide(S2A11Y_VERSION);
        {
            WIN32_FIND_DATAW f;
            HANDLE h = FindFirstFileW((updateDir() + L"\\backup-*").c_str(), &f);
            if (h != INVALID_HANDLE_VALUE)
            {
                do
                {
                    removeTree(updateDir() + L"\\" + f.cFileName);   // only the last version's files are kept
                } while (FindNextFileW(h, &f));
                FindClose(h);
            }
        }
        std::vector<Applied> done;
        for (const auto& [staged, target] : files)
        {
            Applied ap;
            ap.target = target;
            ap.backup = backup + target.substr(Util::gameDir().size());
            ap.hadTarget = exists(target);
            makeDirsFor(target);
            if (ap.hadTarget)
            {
                makeDirsFor(ap.backup);
                if (!CopyFileW(target.c_str(), ap.backup.c_str(), FALSE))
                {
                    LOG("Updater: backup of {} failed ({})", Util::utf8(target), GetLastError());
                    ok = false;
                    break;
                }
            }
            if (!MoveFileExW(staged.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            {
                // Loaded (dinput8.dll, the NVDA client): a loaded file can be renamed, not replaced.
                const std::wstring old = target + L".old";
                DeleteFileW(old.c_str());
                if (!ap.hadTarget || !MoveFileExW(target.c_str(), old.c_str(), 0))
                {
                    LOG("Updater: {} could not be replaced ({})", Util::utf8(target), GetLastError());
                    ok = false;
                    break;
                }
                if (!MoveFileExW(staged.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH))
                {
                    LOG("Updater: {} could not be put in place ({})", Util::utf8(target), GetLastError());
                    MoveFileExW(old.c_str(), target.c_str(), 0);
                    ok = false;
                    break;
                }
                ap.old = old;
            }
            done.push_back(ap);
        }
        removeTree(staging);
        if (!ok)
        {
            rollback(done);
            job.reason = Lang::tr("Die Dateien konnten nicht ersetzt werden", "the files could not be replaced");
            return false;
        }
        Util::writeFileSafely(updateDir() + L"\\updated.txt", text(r.version));
        DeleteFileW(skipFile().c_str());
        LOG("Updater: version {} installed, {} files", text(r.version), done.size());
        return true;
    }

    DWORD WINAPI installThread(void* p)
    {
        Job& job = *static_cast<Job*>(p);
        job.ok = install(job);
        job.finished = true;
        return 0;
    }

    // Downloads and installs with a waiting dialog; true when installed.
    bool runInstall(HWND owner, const Release& r)
    {
        Job job;
        job.release = r;
        HANDLE t = CreateThread(nullptr, 0, installThread, &job, 0, nullptr);
        if (!t)
        {
            return false;
        }
        {
            TextDialog d;
            d.caption = title();
            d.text = Util::wide(Lang::format(Lang::tr("Update auf Version {}", "Updating to version {}"), text(r.version)) + ".\r\n" +
                                Lang::tr("Das Update wird geladen und installiert. Bitte warten.", "Downloading and installing the update. Please wait."));
            d.done = &job.finished;
            showText(owner, d);
        }
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        if (!job.ok)
        {
            message(owner, Lang::tr("Das Update ist fehlgeschlagen", "The update failed"),
                Lang::format(Lang::tr("Grund: {}. Das Spiel startet mit der bisherigen Version.", "Reason: {}. The game starts with the version it had."),
                    job.reason),
                true);
        }
        return job.ok;
    }

    // Starts the game again once this process has ended (through Steam when it came from there), and ends it.
    [[noreturn]] void restart()
    {
        auto quote = [](std::wstring s) {
            for (size_t p = s.find(L'\''); p != std::wstring::npos; p = s.find(L'\'', p + 2))
            {
                s.insert(p, 1, L'\'');
            }
            return L"'" + s + L"'";
        };
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        const bool steam = exists(Util::gameDir() + L"\\steam_api64.dll");
        const std::wstring start = steam ? L"Start-Process " + quote(Util::wide(std::format("steam://rungameid/{}", kSteamAppId)))
                                         : L"Start-Process -FilePath " + quote(exe) + L" -WorkingDirectory " + quote(Util::gameDir());
        std::wstring cmd = std::format(L"powershell.exe -NoProfile -NonInteractive -WindowStyle Hidden -Command \"Wait-Process -Id {} "
                                       L"-ErrorAction SilentlyContinue; Start-Sleep -Seconds 1; {}\"",
            GetCurrentProcessId(), start);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            LOG("Updater: the game restarts ({})", steam ? "through Steam" : "directly");
        }
        else
        {
            LOG("Updater: restart helper not started ({}); the game ends", GetLastError());
        }
        ExitProcess(0);
    }

    // The whole conversation: offer, notes, install, restart.
    void converse(HWND owner, std::vector<Release> newer)
    {
        const Release& newest = newer.front();
        for (;;)
        {
            bool skip = false;
            Choice c = offer(owner, newest, skip);
            if (c == ShowNews)
            {
                if (!showNews(owner, newer))
                {
                    continue;   // back to the question
                }
                c = Install;
            }
            if (c == Later)
            {
                if (skip)
                {
                    makeDirsFor(skipFile());
                    Util::writeFileSafely(skipFile(), text(newest.version));
                    LOG("Updater: version {} is not offered again", text(newest.version));
                }
                else
                {
                    LOG("Updater: later");
                }
                return;
            }
            LOG("Updater: installing {}", text(newest.version));
            makeDirsFor(updateDir() + L"\\x");
            if (runInstall(owner, newest))
            {
                message(owner, Lang::format(Lang::tr("Update auf Version {} installiert", "Updated to version {}"), text(newest.version)),
                    Lang::tr("Das Spiel startet jetzt neu.", "The game restarts now."), false);
                restart();
            }
            return;
        }
    }

    // Waits for the check's answer, at most until kWaitAtStart after loading; false when there is none yet.
    bool answer(std::vector<Release>& newer, ULONGLONG waitUntil)
    {
        std::unique_lock lock(g_mutex);
        const ULONGLONG now = GetTickCount64();
        if (!g_done && waitUntil > now)
        {
            g_doneCv.wait_for(lock, std::chrono::milliseconds(waitUntil - now), [] { return g_done; });
        }
        if (!g_done)
        {
            return false;
        }
        newer = g_newer;
        return true;
    }

    // ---- The moment before the game's window ------------------------------------------------------------------

    using CreateWindowFn = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
    CreateWindowFn g_createWindow = nullptr;

    HWND WINAPI createWindowHook(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu,
        HINSTANCE inst, LPVOID param)
    {
        if (!g_offered && GetCurrentThreadId() == g_mainThread && !parent && !(style & WS_CHILD))
        {
            bool expected = false;
            if (g_offered.compare_exchange_strong(expected, true))
            {
                std::vector<Release> newer;
                if (answer(newer, g_loadedAt + kWaitAtStart))
                {
                    if (!newer.empty())
                    {
                        LOG("Updater: asking before the game's first window");
                        converse(nullptr, std::move(newer));
                    }
                }
                else
                {
                    LOG("Updater: no answer before the game's window; asked in the main menu if one comes");
                    g_offered = false;   // Updater::frame asks later
                    g_mainThread = 0;    // not again here
                }
            }
        }
        return g_createWindow(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
    }
}

void Updater::start()
{
    g_loadedAt = GetTickCount64();
    g_mainThread = GetCurrentThreadId();
    // What the last update left: the renamed DLLs, the unpacked files, and the note to say it.
    {
        std::string done;
        if (Util::readFile(updateDir() + L"\\updated.txt", done) == Util::Read::Ok)
        {
            g_updatedTo = done.substr(0, 20);
            DeleteFileW((updateDir() + L"\\updated.txt").c_str());
            LOG("Updater: updated to {} at the last start", g_updatedTo);
            Version v{};
            if (!parseVersion(g_updatedTo, v) || v != kOwn)
            {
                // The release's DLL is not the version its tag says: not offered again and again.
                LOG("Updater: but this DLL is {}; {} is not offered again", S2A11Y_VERSION, g_updatedTo);
                Util::writeFileSafely(skipFile(), g_updatedTo);
                g_updatedTo.clear();
            }
        }
        removeOld(Util::gameDir(), false);
        removeOld(Util::gameDir() + L"\\Sacred2A11y", true);
        removeTree(updateDir() + L"\\staging");
    }
    if (!Config::settings.updateCheck)
    {
        LOG("Updater: off ([Update] Check=0)");
        g_offered = true;
        return;
    }
    if (HANDLE t = CreateThread(nullptr, 0, checkThread, nullptr, 0, nullptr))
    {
        CloseHandle(t);
    }
    g_createWindow = reinterpret_cast<CreateWindowFn>(DetourFindFunction("user32.dll", "CreateWindowExW"));
    if (g_createWindow)
    {
        DetourTransactionBegin();
        DetourUpdateThread(GetCurrentThread());
        DetourAttach(reinterpret_cast<PVOID*>(&g_createWindow), reinterpret_cast<PVOID>(createWindowHook));
        const LONG err = DetourTransactionCommit();
        LOG("Updater: CreateWindowExW hook {}", err == NO_ERROR ? "installed" : "failed");
        // The game's window made before this DLL came (as with Sacred 2 Remaster): asked in the main menu.
        DWORD pid = GetCurrentProcessId();
        EnumWindows([](HWND h, LPARAM p) -> BOOL {
            DWORD owner = 0;
            GetWindowThreadProcessId(h, &owner);
            if (owner == static_cast<DWORD>(p) && IsWindowVisible(h))
            {
                g_mainThread = 0;   // the hook waits for no answer then
                return FALSE;
            }
            return TRUE;
        }, static_cast<LPARAM>(pid));
        if (!g_mainThread)
        {
            LOG("Updater: the game's window was there before the mod; the question comes with the main menu");
        }
    }
}

void Updater::frame()
{
    if (!g_updatedTo.empty() && !g_updatedSaid)
    {
        g_updatedSaid = true;
        Speech::say(Lang::format(Lang::tr("Mod aktualisiert auf Version {}", "Mod updated to version {}"), g_updatedTo), false, "update");
    }
    // The answer came after the game's window was made (slow network): asked once over the game, in the menu.
    // Not while a hero is in the world: installing ends the game, and what was not saved would be lost.
    if (g_offered || World::hero())
    {
        return;
    }
    std::vector<Release> newer;
    if (!answer(newer, 0))
    {
        return;
    }
    g_offered = true;
    if (!newer.empty())
    {
        LOG("Updater: asking over the game's window");
        converse(GetActiveWindow(), std::move(newer));
    }
}
