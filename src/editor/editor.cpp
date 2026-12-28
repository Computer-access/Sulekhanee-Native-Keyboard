// Sulekhanee Editor (D34): a plain text editor for every Sulekhanee language, for
// screen reader users and sighted users alike.
//
// The editor types with its own copy of the Sulekhanee typing engine: keys pressed in
// its text box are turned into text here, in the message loop, before Windows'
// keyboard sees them. So the editor's language, keys and settings belong to the editor
// alone. It does not use, change or depend on the Sulekhanee keyboards installed in
// Windows (text service and layout DLLs), registers no system-wide hot key and installs
// no keyboard hook, so its keys never clash with other programs.
//
// The text box is a RichEdit 5 control in plain text mode (what WordPad and many
// accessible editors use): NVDA, JAWS and Narrator read it like Notepad. Typed letters
// are delivered as WM_CHAR messages, the way a keyboard delivers them, so screen readers
// echo them as usual.
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <imm.h>
#include <richedit.h>
#include <shellapi.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <memory>
#include <string>
#include <vector>

#include "customkeys.h"
#include "docx.h"
#include "engine.h"
#include "legacy.h"
#include "resource.h"
#include "settings_languages.h"
#include "textfile.h"

using sulekhani::editor::Encoding;

namespace {

const wchar_t kAppName[] = L"Sulekhanee Editor";
const wchar_t kWndClass[] = L"SulekhaneeEditorWindow";
const int kMaxRecent = 8;

// ---------------------------------------------------------------------------
// Small helpers

std::wstring W(std::u16string_view s) { return std::wstring(s.begin(), s.end()); }
std::u16string U(std::wstring_view s) { return std::u16string(s.begin(), s.end()); }

std::wstring NativeName(int lang) {  // "ಕನ್ನಡ" from "ಕನ್ನಡ ಸುಲೇಖನೀ(India)"
    std::wstring n = kLangs[lang].name;
    size_t sp = n.find(L' ');
    return sp == std::wstring::npos ? n : n.substr(0, sp);
}

std::wstring LangLabel(int lang) {  // "Kannada" or "English"
    return lang < 0 ? std::wstring(L"English") : std::wstring(kLangs[lang].english);
}

std::wstring ExeDir() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path, n);
    size_t p = dir.find_last_of(L'\\');
    return p == std::wstring::npos ? dir : dir.substr(0, p);
}

std::wstring FileNameOf(const std::wstring& path) {
    size_t p = path.find_last_of(L"\\/");
    return p == std::wstring::npos ? path : path.substr(p + 1);
}

std::wstring WithoutExtension(const std::wstring& name) {
    size_t p = name.find_last_of(L'.');
    return p == std::wstring::npos || p == 0 ? name : name.substr(0, p);
}

bool ReadAll(const std::wstring& path, std::string* out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart < 512LL * 1024 * 1024;
    if (ok) {
        out->resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        ok = out->empty() || (ReadFile(f, &(*out)[0], static_cast<DWORD>(out->size()), &got, nullptr) &&
                              got == out->size());
    }
    CloseHandle(f);
    return ok;
}

// Writes to a temporary file first and then replaces the old file, so a failed save
// never leaves a half-written document behind.
bool WriteAll(const std::wstring& path, const std::string& data) {
    std::wstring tmp = path + L".sulekhanee-tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        // A folder where we may not create other files: write in place.
        f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD put = 0;
        bool ok = data.empty() || (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &put, nullptr) &&
                                   put == data.size());
        CloseHandle(f);
        return ok;
    }
    DWORD put = 0;
    bool ok = data.empty() ||
              (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &put, nullptr) && put == data.size());
    ok = FlushFileBuffers(f) && ok;
    CloseHandle(f);
    if (ok) ok = MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(tmp.c_str());
    return ok;
}

FILETIME FileTime(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA d = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d)) return FILETIME{};
    return d.ftLastWriteTime;
}

// ---------------------------------------------------------------------------
// Settings: %APPDATA%\Sulekhanee\Editor\editor.ini, the editor's own (D34).

struct ToggleKey {
    UINT vk;
    BYTE mods;  // FCONTROL ...
    const wchar_t* name;
};
const ToggleKey kToggleKeys[] = {
    {VK_F12, 0, L"F12"}, {VK_F11, 0, L"F11"}, {VK_F9, 0, L"F9"}, {VK_F8, 0, L"F8"},
    {VK_SPACE, FCONTROL, L"Ctrl+Space"}, {0, 0, L"No shortcut (use the Language menu)"},
};
const int kToggleKeyCount = sizeof(kToggleKeys) / sizeof(kToggleKeys[0]);

const wchar_t* const kEncodingNames[] = {L"UTF-8", L"UTF-8 with BOM", L"UTF-16 LE", L"UTF-16 BE", L"ANSI"};

// Alt+1 .. Alt+9, Alt+0 choose languages; Alt+Minus moves to the next set of ten (D35).
const int kSlotSets = 2;
const int kSlots = 10;      // slot 0 is Alt+1 ... slot 8 Alt+9, slot 9 Alt+0
const int kSlotNone = -2;   // a key with no language; -1 English; 0.. kLangs

// Old (pre-Unicode) font encodings the editor converts to Unicode.
enum LegacyFont { kNudi = 0, kKrutiDev, kBamini, kBijoy, kLegacyFontCount };
const wchar_t* const kLegacyFontNames[] = {L"Nudi / Baraha", L"Kruti Dev", L"Bamini", L"Bijoy"};
const wchar_t* const kLegacyFontScripts[] = {L"Kannada", L"Devanagari", L"Tamil", L"Bengali"};

struct Settings {
    int startLang = -2;     // -2 the language used last, -1 English, 0.. kLangs
    int lastLang = -1;      // language when the editor closed
    int lastIndian = 0;     // the language F12 switches to
    int toggleKey = 0;
    int englishWindows = 0; // 0: the editor's own US English keys, 1: the Windows keyboard
    int newEncoding = 0;
    bool announce = true;
    int speech = 0;         // 0: the running screen reader (NVDA, JAWS), else Windows; 1: Windows only
    int slots[kSlotSets][kSlots];
    int legacyFont = kNudi; // Ctrl+Shift+U in a language with no old font of its own
    bool onTop = false;
    bool wordWrap = true;
    bool statusBar = true;
    std::wstring fontFace = L"Nirmala UI";
    int fontTenths = 140;   // font size in tenths of a point
    int zoom = 100;
    std::vector<std::wstring> recent;
    RECT place = {CW_USEDEFAULT, CW_USEDEFAULT, 0, 0};
    bool maximized = false;
    Settings();
};

int LangIndex(const wchar_t* id) {
    for (int i = 0; i < kLangCount; ++i)
        if (lstrcmpiW(kLangs[i].id, id) == 0) return i;
    return kSlotNone;
}

// The usual Alt+number keys: the first nine languages on Alt+1..Alt+9, the other four in
// the second set, and English on Alt+0 in both sets.
void DefaultSlots(int (&slots)[kSlotSets][kSlots]) {
    for (int set = 0; set < kSlotSets; ++set)
        for (int k = 0; k < kSlots; ++k) {
            int lang = set * 9 + k;
            slots[set][k] = k == 9 ? -1 : (lang < kLangCount ? lang : kSlotNone);
        }
}

Settings::Settings() { DefaultSlots(slots); }

std::wstring SlotsToString(const int (&row)[kSlots]) {  // "KN,SA,...,EN" ("-" no language)
    std::wstring t;
    for (int k = 0; k < kSlots; ++k) {
        if (k) t += L',';
        int v = row[k];
        t += v == kSlotNone ? std::wstring(L"-") : v < 0 ? std::wstring(L"EN") : std::wstring(kLangs[v].id);
    }
    return t;
}

void SlotsFromString(const std::wstring& t, int (&row)[kSlots]) {
    if (t.empty()) return;  // keep the usual keys
    size_t pos = 0;
    for (int k = 0; k < kSlots; ++k) {
        size_t comma = t.find(L',', pos);
        std::wstring item = t.substr(pos, comma == std::wstring::npos ? std::wstring::npos : comma - pos);
        row[k] = lstrcmpiW(item.c_str(), L"EN") == 0 ? -1 : LangIndex(item.c_str());
        if (comma == std::wstring::npos) {
            for (++k; k < kSlots; ++k) row[k] = kSlotNone;
            break;
        }
        pos = comma + 1;
    }
}

std::wstring DataDir(bool create) {
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    std::wstring dir = std::wstring(appdata) + L"\\Sulekhanee";
    if (create) CreateDirectoryW(dir.c_str(), nullptr);
    dir += L"\\Editor";
    if (create) CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::wstring IniPath(bool create) {
    std::wstring d = DataDir(create);
    if (d.empty()) return L"";
    std::wstring p = d + L"\\editor.ini";
    if (create && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) {
        // A UTF-16 file: the profile functions then keep file names in any script.
        HANDLE f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            const unsigned char bom[2] = {0xFF, 0xFE};
            DWORD put = 0;
            WriteFile(f, bom, 2, &put, nullptr);
            CloseHandle(f);
        }
    }
    return p;
}

int IniInt(const std::wstring& ini, const wchar_t* key, int def) {
    return static_cast<int>(GetPrivateProfileIntW(L"Editor", key, def, ini.c_str()));
}
std::wstring IniStr(const std::wstring& ini, const wchar_t* sec, const wchar_t* key) {
    wchar_t buf[2048] = {};
    GetPrivateProfileStringW(sec, key, L"", buf, 2048, ini.c_str());
    return buf;
}
void IniPut(const std::wstring& ini, const wchar_t* sec, const wchar_t* key, const std::wstring& v) {
    WritePrivateProfileStringW(sec, key, v.c_str(), ini.c_str());
}

int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

Settings LoadSettings() {
    Settings s;
    std::wstring ini = IniPath(false);
    if (ini.empty() || GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES) return s;
    s.startLang = Clamp(IniInt(ini, L"StartLanguage", -2), -2, kLangCount - 1);
    s.lastLang = Clamp(IniInt(ini, L"LastLanguage", -1), -1, kLangCount - 1);
    s.lastIndian = Clamp(IniInt(ini, L"LastIndianLanguage", 0), 0, kLangCount - 1);
    s.toggleKey = Clamp(IniInt(ini, L"ToggleKey", 0), 0, kToggleKeyCount - 1);
    s.englishWindows = Clamp(IniInt(ini, L"EnglishUsesWindowsKeyboard", 0), 0, 1);
    s.newEncoding = Clamp(IniInt(ini, L"NewFileEncoding", 0), 0, sulekhani::editor::kEncodingCount - 1);
    s.announce = IniInt(ini, L"Announce", 1) != 0;
    s.speech = Clamp(IniInt(ini, L"Speech", 0), 0, 1);
    s.legacyFont = Clamp(IniInt(ini, L"OldFont", kNudi), 0, kLegacyFontCount - 1);
    for (int set = 0; set < kSlotSets; ++set)
        SlotsFromString(IniStr(ini, L"Editor", (L"AltKeys" + std::to_wstring(set + 1)).c_str()), s.slots[set]);
    s.onTop = IniInt(ini, L"AlwaysOnTop", 0) != 0;
    s.wordWrap = IniInt(ini, L"WordWrap", 1) != 0;
    s.statusBar = IniInt(ini, L"StatusBar", 1) != 0;
    std::wstring face = IniStr(ini, L"Editor", L"Font");
    if (!face.empty() && face.size() < LF_FACESIZE) s.fontFace = face;
    s.fontTenths = Clamp(IniInt(ini, L"FontSize", 140), 60, 1440);
    s.zoom = Clamp(IniInt(ini, L"Zoom", 100), 10, 500);
    s.place.left = IniInt(ini, L"Left", CW_USEDEFAULT);
    s.place.top = IniInt(ini, L"Top", CW_USEDEFAULT);
    s.place.right = IniInt(ini, L"Width", 0);
    s.place.bottom = IniInt(ini, L"Height", 0);
    s.maximized = IniInt(ini, L"Maximized", 0) != 0;
    for (int i = 0; i < kMaxRecent; ++i) {
        std::wstring p = IniStr(ini, L"Recent", (L"File" + std::to_wstring(i + 1)).c_str());
        if (!p.empty()) s.recent.push_back(p);
    }
    return s;
}

bool g_noSave = false;  // set by the self-test (D34)

// Each change is written at once, and only the keys it changes (D35): an editor window
// that stays open never writes back old values over what another window saved.
void SaveInt(const wchar_t* key, int v) {
    if (g_noSave) return;
    std::wstring ini = IniPath(true);
    if (!ini.empty()) IniPut(ini, L"Editor", key, std::to_wstring(v));
}
void SaveStr(const wchar_t* key, const std::wstring& v) {
    if (g_noSave) return;
    std::wstring ini = IniPath(true);
    if (!ini.empty()) IniPut(ini, L"Editor", key, v);
}

void SaveSlots(const Settings& s) {
    for (int set = 0; set < kSlotSets; ++set)
        SaveStr((L"AltKeys" + std::to_wstring(set + 1)).c_str(), SlotsToString(s.slots[set]));
}

void SaveRecent(const std::vector<std::wstring>& recent) {
    if (g_noSave) return;
    std::wstring ini = IniPath(true);
    if (ini.empty()) return;
    WritePrivateProfileStringW(L"Recent", nullptr, nullptr, ini.c_str());  // rewrite the list
    for (size_t i = 0; i < recent.size() && i < static_cast<size_t>(kMaxRecent); ++i)
        IniPut(ini, L"Recent", (L"File" + std::to_wstring(i + 1)).c_str(), recent[i]);
}

// ---------------------------------------------------------------------------
// Application state (one document per window; New window starts another process)

Settings g_set;
bool g_selfTest = false;   // --selftest: no settings are read or written
HINSTANCE g_inst = nullptr;
HWND g_main = nullptr;
HWND g_edit = nullptr;
HWND g_status = nullptr;
HWND g_find = nullptr;     // Find / Replace dialog (modeless) or null
HACCEL g_accel = nullptr;
UINT g_findMsg = 0;
FINDREPLACEW g_fr = {};
wchar_t g_findWhat[256] = {};
wchar_t g_replaceWith[256] = {};

std::wstring g_path;       // empty: untitled
Encoding g_encoding = Encoding::Utf8;
int g_lang = -1;           // -1 English, else kLangs index

std::unique_ptr<sulekhani::Engine> g_engines[kLangCount];
FILETIME g_keysTime[kLangCount] = {};
bool g_keysLoaded[kLangCount] = {};

// Where our last typed text ended, to know whether the next key continues it (the
// engine's "inherent a" memory is kept only then).
HWND g_lastHwnd = nullptr;
DWORD g_lastCaret = 0;
bool g_eatAltUp = false;   // AltGr letter typed: the Alt release must not open the menu
int g_slotSet = 0;         // the set of Alt+number keys in use (Alt+Minus moves on)

// ---------------------------------------------------------------------------
// Speech (D35). A message goes to one place only, so that it is never spoken twice:
//  1. NVDA, through nvdaControllerClient.dll (or nvdaControllerClient64.dll) when that
//     file sits next to the editor and NVDA is running;
//  2. JAWS, through its FSAPI COM object, when JAWS is running;
//  3. otherwise a UI Automation notification (Windows 10 1709 and later), which NVDA,
//     Narrator and recent JAWS speak.
// The "Spoken messages" setting can keep it to 3. The status bar shows the same text.

typedef HRESULT(WINAPI* HostProviderFn)(HWND, IUnknown**);
typedef HRESULT(WINAPI* NotifyFn)(IUnknown*, int, int, BSTR, BSTR);
typedef unsigned long(__stdcall* NvdaTestFn)();
typedef unsigned long(__stdcall* NvdaSpeakFn)(const wchar_t*);
typedef unsigned long(__stdcall* NvdaCancelFn)();

bool SayThroughNvda(const std::wstring& text) {
    static NvdaTestFn test = nullptr;
    static NvdaSpeakFn speak = nullptr;
    static NvdaCancelFn cancel = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        for (const wchar_t* name : {L"nvdaControllerClient64.dll", L"nvdaControllerClient.dll"}) {
            std::wstring path = ExeDir() + L"\\" + name;
            if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            if (HMODULE m = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) {
                test = reinterpret_cast<NvdaTestFn>(reinterpret_cast<void*>(GetProcAddress(m, "nvdaController_testIfRunning")));
                speak = reinterpret_cast<NvdaSpeakFn>(reinterpret_cast<void*>(GetProcAddress(m, "nvdaController_speakText")));
                cancel = reinterpret_cast<NvdaCancelFn>(reinterpret_cast<void*>(GetProcAddress(m, "nvdaController_cancelSpeech")));
                if (test && speak) break;
                test = nullptr;
                speak = nullptr;
            }
        }
    }
    if (!test || !speak || test() != 0) return false;
    if (cancel) cancel();
    return speak(text.c_str()) == 0;
}

bool SayThroughJaws(const std::wstring& text) {
    if (!FindWindowW(L"JFWUI2", nullptr)) return false;  // JAWS is not running
    static IDispatch* jaws = nullptr;
    static DISPID sayString = 0;
    if (!jaws) {
        CLSID clsid;
        if (FAILED(CLSIDFromProgID(L"FreedomSci.JawsApi", &clsid))) return false;
        IDispatch* d = nullptr;
        if (FAILED(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER | CLSCTX_LOCAL_SERVER, IID_IDispatch,
                                    reinterpret_cast<void**>(&d))) || !d)
            return false;
        LPOLESTR name = const_cast<LPOLESTR>(L"SayString");
        if (FAILED(d->GetIDsOfNames(IID_NULL, &name, 1, LOCALE_USER_DEFAULT, &sayString))) {
            d->Release();
            return false;
        }
        jaws = d;
    }
    VARIANT args[2];  // in reverse order: bFlush, then the text
    VariantInit(&args[0]);
    VariantInit(&args[1]);
    args[0].vt = VT_BOOL;
    args[0].boolVal = VARIANT_TRUE;
    args[1].vt = VT_BSTR;
    args[1].bstrVal = SysAllocString(text.c_str());
    DISPPARAMS dp = {args, nullptr, 2, 0};
    VARIANT result;
    VariantInit(&result);
    HRESULT hr = jaws->Invoke(sayString, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &dp, &result, nullptr, nullptr);
    VariantClear(&args[1]);
    VariantClear(&result);
    return SUCCEEDED(hr);
}

void SayThroughUia(const std::wstring& text) {
    static HostProviderFn host = nullptr;
    static NotifyFn notify = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        if (HMODULE m = LoadLibraryW(L"uiautomationcore.dll")) {
            host = reinterpret_cast<HostProviderFn>(reinterpret_cast<void*>(GetProcAddress(m, "UiaHostProviderFromHwnd")));
            notify = reinterpret_cast<NotifyFn>(reinterpret_cast<void*>(GetProcAddress(m, "UiaRaiseNotificationEvent")));
        }
    }
    if (!host || !notify || !g_main) return;
    IUnknown* p = nullptr;
    if (FAILED(host(g_edit ? g_edit : g_main, &p)) || !p) return;
    BSTR t = SysAllocString(text.c_str());
    BSTR id = SysAllocString(L"SulekhaneeEditor");
    notify(p, 2 /*NotificationKind_ActionCompleted*/, 3 /*NotificationProcessing_MostRecent*/, t, id);
    SysFreeString(t);
    SysFreeString(id);
    p->Release();
}

void Say(const std::wstring& text) {
    // (the self-test never talks to a screen reader)
    if (!g_selfTest && g_set.speech == 0 && (SayThroughNvda(text) || SayThroughJaws(text))) return;
    SayThroughUia(text);
}

void ShowNote(const std::wstring& text) {
    if (g_status) SendMessageW(g_status, SB_SETTEXTW, 4, reinterpret_cast<LPARAM>(text.c_str()));
}

void Tell(const std::wstring& text) {  // a short note: status bar and speech
    ShowNote(text);
    Say(text);
}

int Message(const std::wstring& text, UINT type) {
    HWND owner = g_find && IsWindowVisible(g_find) && GetForegroundWindow() == g_find ? g_find : g_main;
    return MessageBoxW(owner, text.c_str(), kAppName, type);
}

// ---------------------------------------------------------------------------
// The text box

LONG TextLength() {
    GETTEXTLENGTHEX gl = {GTL_NUMCHARS | GTL_PRECISE, 1200};
    return static_cast<LONG>(SendMessageW(g_edit, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&gl), 0));
}

// The whole text; line breaks as CR LF when crlf, else CR (RichEdit's own).
std::u16string GetAllText(bool crlf) {
    GETTEXTLENGTHEX gl = {static_cast<DWORD>(GTL_NUMCHARS | GTL_PRECISE | (crlf ? GTL_USECRLF : 0)), 1200};
    LRESULT n = SendMessageW(g_edit, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&gl), 0);
    if (n <= 0) return u"";
    std::wstring buf(static_cast<size_t>(n) + 1, L'\0');
    GETTEXTEX gt = {};
    gt.cb = static_cast<DWORD>(buf.size() * sizeof(wchar_t));
    gt.flags = crlf ? GT_USECRLF : GT_DEFAULT;
    gt.codepage = 1200;
    LRESULT got = SendMessageW(g_edit, EM_GETTEXTEX, reinterpret_cast<WPARAM>(&gt), reinterpret_cast<LPARAM>(&buf[0]));
    buf.resize(static_cast<size_t>(got > 0 ? got : 0));
    return U(buf);
}

std::u16string GetRange(LONG from, LONG to) {
    if (to <= from) return u"";
    std::wstring buf(static_cast<size_t>(to - from) + 1, L'\0');
    TEXTRANGEW tr = {{from, to}, &buf[0]};
    LRESULT n = SendMessageW(g_edit, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&tr));
    buf.resize(static_cast<size_t>(n > 0 ? n : 0));
    return U(buf);
}

CHARRANGE GetSel() {
    CHARRANGE cr = {};
    SendMessageW(g_edit, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cr));
    return cr;
}

void SetSel(LONG a, LONG b) {
    CHARRANGE cr = {a, b};
    SendMessageW(g_edit, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&cr));
}

// Replaces the selection as one Undo step (EM_REPLACESEL would record the removal and
// the new text separately, and one Ctrl+Z would leave the text empty).
// One Undo step. EM_REPLACESEL would record the deletion and the insertion as two steps.
// RichEdit's automatic font choice (IMF_AUTOFONT) is off while the text goes in: when it
// picks a font for script text that replaces other text, the deleted text is lost from
// the Undo record and Ctrl+Z leaves the document empty (seen on Windows Server 2025).
// The editor's own font, Nirmala UI by default, already covers every language it types.
void ReplaceSel(const std::u16string& text) {
    std::wstring w = W(text);
    LRESULT lang = SendMessageW(g_edit, EM_GETLANGOPTIONS, 0, 0);
    if (lang & IMF_AUTOFONT) SendMessageW(g_edit, EM_SETLANGOPTIONS, 0, lang & ~IMF_AUTOFONT);
    SETTEXTEX st = {ST_SELECTION | ST_KEEPUNDO | ST_UNICODE, 1200};
    SendMessageW(g_edit, EM_SETTEXTEX, reinterpret_cast<WPARAM>(&st), reinterpret_cast<LPARAM>(w.c_str()));
    if (lang & IMF_AUTOFONT) SendMessageW(g_edit, EM_SETLANGOPTIONS, 0, lang);
}

void SetAllText(const std::u16string& text) {
    std::wstring w = W(text);
    SETTEXTEX st = {ST_DEFAULT, 1200};  // ST_DEFAULT also empties the undo list
    SendMessageW(g_edit, EM_SETTEXTEX, reinterpret_cast<WPARAM>(&st), reinterpret_cast<LPARAM>(w.c_str()));
    SendMessageW(g_edit, EM_EMPTYUNDOBUFFER, 0, 0);  // Undo never empties a newly opened document
    SendMessageW(g_edit, EM_SETMODIFY, FALSE, 0);
    SetSel(0, 0);
}

void ApplyFont() {
    CHARFORMAT2W cf = {};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_BOLD | CFM_ITALIC;
    cf.yHeight = g_set.fontTenths * 2;  // twips: tenths of a point * 20 / 10
    cf.bCharSet = DEFAULT_CHARSET;
    lstrcpynW(cf.szFaceName, g_set.fontFace.c_str(), LF_FACESIZE);
    SendMessageW(g_edit, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&cf));
    SendMessageW(g_edit, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&cf));
}

void ApplyZoom() {
    if (g_set.zoom == 100)
        SendMessageW(g_edit, EM_SETZOOM, 0, 0);
    else
        SendMessageW(g_edit, EM_SETZOOM, static_cast<WPARAM>(g_set.zoom), 100);
}

void ApplyWrap() { SendMessageW(g_edit, EM_SETTARGETDEVICE, 0, g_set.wordWrap ? 0 : 1); }

// Line and column as Notepad counts them (lines end at line breaks, not where the
// text wraps on screen).
void LineCol(LONG cp, LONG* line, LONG* col) {
    std::u16string before = GetRange(0, cp);
    LONG l = 1;
    size_t lastBreak = std::u16string::npos;
    for (size_t i = 0; i < before.size(); ++i)
        if (before[i] == u'\r' || before[i] == u'\n') {
            if (before[i] == u'\r' && i + 1 < before.size() && before[i + 1] == u'\n') ++i;
            ++l;
            lastBreak = i;
        }
    *line = l;
    *col = static_cast<LONG>(lastBreak == std::u16string::npos ? before.size() : before.size() - lastBreak - 1) + 1;
}

// ---------------------------------------------------------------------------
// Window title, menus and status bar

bool Modified() { return SendMessageW(g_edit, EM_GETMODIFY, 0, 0) != 0; }

std::wstring DocName() { return g_path.empty() ? std::wstring(L"Untitled") : FileNameOf(g_path); }

bool g_titleModified = false;

void UpdateTitle() {
    g_titleModified = Modified();
    std::wstring t = (Modified() ? L"*" : L"") + DocName() + L" - " + kAppName + L" - " + LangLabel(g_lang);
    SetWindowTextW(g_main, t.c_str());
}

void UpdateStatusPos() {
    if (!g_status || !IsWindowVisible(g_status)) return;
    CHARRANGE cr = GetSel();
    LONG line = 0, col = 0;
    LineCol(cr.cpMax, &line, &col);
    std::wstring s = L"Ln " + std::to_wstring(line) + L", Col " + std::to_wstring(col);
    SendMessageW(g_status, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(s.c_str()));
}

void UpdateStatus() {
    if (!g_status) return;
    std::wstring lang = g_lang < 0 ? std::wstring(L"English") : LangLabel(g_lang) + L" " + NativeName(g_lang);
    SendMessageW(g_status, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(lang.c_str()));
    SendMessageW(g_status, SB_SETTEXTW, 2, reinterpret_cast<LPARAM>(kEncodingNames[static_cast<int>(g_encoding)]));
    std::wstring z = std::to_wstring(g_set.zoom) + L"%";
    SendMessageW(g_status, SB_SETTEXTW, 3, reinterpret_cast<LPARAM>(z.c_str()));
    UpdateStatusPos();
}

HMENU SubMenuByCommand(HMENU menu, UINT cmd) {  // the popup that holds this command
    int n = GetMenuItemCount(menu);
    for (int i = 0; i < n; ++i) {
        HMENU sub = GetSubMenu(menu, i);
        if (!sub) continue;
        if (GetMenuState(sub, cmd, MF_BYCOMMAND) != static_cast<UINT>(-1)) {
            // the command may sit in a deeper popup
            int m = GetMenuItemCount(sub);
            for (int j = 0; j < m; ++j) {
                HMENU deeper = GetSubMenu(sub, j);
                if (deeper && GetMenuState(deeper, cmd, MF_BYCOMMAND) != static_cast<UINT>(-1)) return deeper;
            }
            return sub;
        }
    }
    return nullptr;
}

std::wstring SlotKeyName(int k) { return L"Alt+" + std::to_wstring(k == 9 ? 0 : k + 1); }

// The Alt+number key of a language, as the menu shows it: "Alt+3", or "Set 2, Alt+1"
// when it is in another set than the one in use. Empty when no key has the language.
std::wstring SlotKeyOf(int lang) {
    for (int pass = 0; pass < kSlotSets; ++pass) {
        int set = (g_slotSet + pass) % kSlotSets;
        for (int k = 0; k < kSlots; ++k)
            if (g_set.slots[set][k] == lang)
                return pass == 0 ? SlotKeyName(k) : L"Page " + std::to_wstring(set + 1) + L", " + SlotKeyName(k);
    }
    return L"";
}

HMENU LanguageSubMenu() { return SubMenuByCommand(GetMenu(g_main), IDM_LANG_ENGLISH); }

// The "Select language" submenu: English, then every language, each with its Alt+number
// key. Access keys: E for English, 1-9 and then A-D for the languages (unique there).
void UpdateLanguageMenuText() {
    HMENU sub = LanguageSubMenu();
    if (!sub) return;
    std::wstring key = SlotKeyOf(-1);
    std::wstring t = L"&English" + (key.empty() ? L"" : L"\t" + key);
    ModifyMenuW(sub, IDM_LANG_ENGLISH, MF_BYCOMMAND | MF_STRING, IDM_LANG_ENGLISH, t.c_str());
    for (int i = 0; i < kLangCount; ++i) {
        wchar_t ak = i < 9 ? static_cast<wchar_t>(L'1' + i) : static_cast<wchar_t>(L'A' + (i - 9));
        key = SlotKeyOf(i);
        t = std::wstring(L"&") + ak + L" " + kLangs[i].english + L" - " + NativeName(i) + (key.empty() ? L"" : L"\t" + key);
        ModifyMenuW(sub, IDM_LANG_FIRST + i, MF_BYCOMMAND | MF_STRING, IDM_LANG_FIRST + i, t.c_str());
    }
}

void BuildLanguageMenu() {
    HMENU sub = LanguageSubMenu();
    if (!sub) return;
    for (int i = 0; i < kLangCount; ++i) AppendMenuW(sub, MF_STRING, IDM_LANG_FIRST + i, kLangs[i].english);
    UpdateLanguageMenuText();
}

void UpdateToggleMenuText() {
    HMENU menu = GetMenu(g_main);
    const ToggleKey& k = kToggleKeys[g_set.toggleKey];
    std::wstring t = L"&Switch between English and the last language";
    if (k.vk) t += std::wstring(L"\t") + k.name;
    ModifyMenuW(menu, IDM_LANG_TOGGLE, MF_BYCOMMAND | MF_STRING, IDM_LANG_TOGGLE, t.c_str());
}

void BuildRecentMenu() {
    HMENU file = GetSubMenu(GetMenu(g_main), 0);
    HMENU recent = nullptr;
    for (int i = 0, n = GetMenuItemCount(file); i < n; ++i) {
        HMENU sub = GetSubMenu(file, i);
        if (sub && (GetMenuState(sub, IDM_RECENT_NONE, MF_BYCOMMAND) != static_cast<UINT>(-1) ||
                    GetMenuState(sub, IDM_RECENT_FIRST, MF_BYCOMMAND) != static_cast<UINT>(-1)))
            recent = sub;
    }
    if (!recent) return;
    while (GetMenuItemCount(recent) > 0) DeleteMenu(recent, 0, MF_BYPOSITION);
    if (g_set.recent.empty()) {
        AppendMenuW(recent, MF_STRING | MF_GRAYED, IDM_RECENT_NONE, L"(none)");
        return;
    }
    for (size_t i = 0; i < g_set.recent.size() && i < static_cast<size_t>(kMaxRecent); ++i) {
        std::wstring t = L"&" + std::to_wstring(i + 1) + L" " + g_set.recent[i];
        // a & in a file name would become an access key
        for (size_t p = 2; (p = t.find(L'&', p)) != std::wstring::npos; p += 2) t.insert(p, 1, L'&');
        AppendMenuW(recent, MF_STRING, IDM_RECENT_FIRST + static_cast<UINT>(i), t.c_str());
    }
}

std::vector<std::wstring> LoadRecent() {
    std::vector<std::wstring> r;
    std::wstring ini = IniPath(false);
    if (g_noSave || ini.empty()) return g_set.recent;
    for (int i = 0; i < kMaxRecent; ++i) {
        std::wstring p = IniStr(ini, L"Recent", (L"File" + std::to_wstring(i + 1)).c_str());
        if (!p.empty()) r.push_back(p);
    }
    return r;
}

void AddRecent(const std::wstring& path) {
    g_set.recent = LoadRecent();  // another editor window may have added files
    auto& r = g_set.recent;
    r.erase(std::remove_if(r.begin(), r.end(), [&](const std::wstring& p) { return lstrcmpiW(p.c_str(), path.c_str()) == 0; }),
            r.end());
    r.insert(r.begin(), path);
    if (r.size() > static_cast<size_t>(kMaxRecent)) r.resize(kMaxRecent);
    BuildRecentMenu();
    SaveRecent(g_set.recent);
}

void CheckMenus(HMENU menu) {
    CheckMenuItem(menu, IDM_WORDWRAP, MF_BYCOMMAND | (g_set.wordWrap ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, IDM_STATUSBAR, MF_BYCOMMAND | (g_set.statusBar ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, IDM_ONTOP, MF_BYCOMMAND | (g_set.onTop ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(menu, IDM_ENC_FIRST, IDM_ENC_FIRST + 4, IDM_ENC_FIRST + static_cast<int>(g_encoding), MF_BYCOMMAND);
    if (HMENU sub = LanguageSubMenu())
        CheckMenuRadioItem(sub, IDM_LANG_ENGLISH, IDM_LANG_FIRST + kLangCount - 1,
                           g_lang < 0 ? IDM_LANG_ENGLISH : IDM_LANG_FIRST + g_lang, MF_BYCOMMAND);
    CHARRANGE cr = GetSel();
    UINT sel = cr.cpMin != cr.cpMax ? MF_ENABLED : MF_GRAYED;
    EnableMenuItem(menu, IDM_CUT, MF_BYCOMMAND | sel);
    EnableMenuItem(menu, IDM_COPY, MF_BYCOMMAND | sel);
    EnableMenuItem(menu, IDM_DELETE, MF_BYCOMMAND | sel);
    EnableMenuItem(menu, IDM_UNDO, MF_BYCOMMAND | (SendMessageW(g_edit, EM_CANUNDO, 0, 0) ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, IDM_REDO, MF_BYCOMMAND | (SendMessageW(g_edit, EM_CANREDO, 0, 0) ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, IDM_PASTE, MF_BYCOMMAND | (SendMessageW(g_edit, EM_CANPASTE, CF_UNICODETEXT, 0) ? MF_ENABLED : MF_GRAYED));
}

// The menu of the Applications key, Shift+F10 and the right click in the text. The texts, with
// their keys, come from the menu bar; an access key that would repeat here gets another letter.
std::wstring FreeAccessKey(std::wstring text, std::wstring& used) {
    size_t p = text.find(L'&');
    if (p != std::wstring::npos && p + 1 < text.size() && used.find(static_cast<wchar_t>(towlower(text[p + 1]))) == std::wstring::npos) {
        used += static_cast<wchar_t>(towlower(text[p + 1]));
        return text;
    }
    if (p != std::wstring::npos) text.erase(p, 1);
    size_t end = std::min(text.find(L'\t'), text.size());
    for (size_t i = 0; i < end; ++i) {
        wchar_t k = static_cast<wchar_t>(towlower(text[i]));
        if (!iswalnum(k) || used.find(k) != std::wstring::npos) continue;
        used += k;
        return text.insert(i, 1, L'&');
    }
    return text;
}

HMENU BuildTextMenu() {
    HMENU bar = GetMenu(g_main);
    HMENU menu = CreatePopupMenu();
    std::wstring used;
    auto add = [&](UINT id) {
        if (!id) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            return;
        }
        wchar_t text[256] = {};
        GetMenuStringW(bar, id, text, 256, MF_BYCOMMAND);
        AppendMenuW(menu, MF_STRING, id, FreeAccessKey(text, used).c_str());
    };
    auto addMenu = [&](UINT idInside, const wchar_t* text) {  // a submenu of the menu bar, shared
        if (HMENU sub = SubMenuByCommand(bar, idInside))
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), FreeAccessKey(text, used).c_str());
    };
    for (UINT id : {IDM_UNDO, IDM_REDO, 0, IDM_CUT, IDM_COPY, IDM_PASTE, IDM_DELETE, IDM_SELECTALL, 0, IDM_FIND, IDM_REPLACE,
                    IDM_GOTO, 0})
        add(static_cast<UINT>(id));
    addMenu(IDM_LANG_ENGLISH, L"Select lan&guage");
    add(IDM_LANG_TOGGLE);
    add(0);
    addMenu(IDM_CONV_LEGACY, L"Con&vert old-font (ANSI) text to Unicode");
    for (UINT id : {IDM_DIGITS_ASCII, IDM_DIGITS_SCRIPT, IDM_WORDCOUNT, IDM_WHERE}) add(static_cast<UINT>(id));
    CheckMenus(menu);
    return menu;
}

void FreeTextMenu(HMENU menu) {
    // the submenus belong to the menu bar: take them out, so that they are not destroyed
    for (int i = GetMenuItemCount(menu) - 1; i >= 0; --i)
        if (GetSubMenu(menu, i)) RemoveMenu(menu, static_cast<UINT>(i), MF_BYPOSITION);
    DestroyMenu(menu);
}

// x and y: the mouse on the screen, or -1 and -1 from the keyboard (then the menu opens at the caret)
void ShowTextMenu(int x, int y) {
    RECT rc;
    GetClientRect(g_edit, &rc);
    POINT p = {x, y};
    if (x == -1 && y == -1) {
        GUITHREADINFO gui = {};
        gui.cbSize = sizeof(gui);
        p = {rc.left + 8, rc.top + 8};
        if (GetGUIThreadInfo(GetCurrentThreadId(), &gui) && gui.hwndCaret == g_edit) {
            POINT caret = {gui.rcCaret.left, gui.rcCaret.bottom};
            if (PtInRect(&rc, caret)) p = caret;
        }
        ClientToScreen(g_edit, &p);
    } else {
        // a right click outside the selected text first puts the caret there
        POINT c = p;
        ScreenToClient(g_edit, &c);
        POINTL at = {c.x, c.y};
        LONG pos = static_cast<LONG>(SendMessageW(g_edit, EM_CHARFROMPOS, 0, reinterpret_cast<LPARAM>(&at)));
        CHARRANGE cr = GetSel();
        if (PtInRect(&rc, c) && pos >= 0 && (cr.cpMin == cr.cpMax || pos < cr.cpMin || pos > cr.cpMax)) SetSel(pos, pos);
    }
    HMENU menu = BuildTextMenu();
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, p.x, p.y, 0, g_main, nullptr);  // sends WM_COMMAND
    FreeTextMenu(menu);
}

// The text box. Rich edit may keep the right click to itself, so the menu is opened here when it does.
LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    static bool shown = false;
    if (msg == WM_CONTEXTMENU) {
        POINT p = {static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
        RECT rc;
        GetClientRect(hwnd, &rc);
        POINT c = p;
        ScreenToClient(hwnd, &c);
        if ((p.x != -1 || p.y != -1) && !PtInRect(&rc, c)) return DefSubclassProc(hwnd, msg, wp, lp);  // the scroll bars' menu
        shown = true;
        ShowTextMenu(p.x, p.y);
        return 0;
    }
    if (msg == WM_RBUTTONUP) {
        shown = false;
        LRESULT r = DefSubclassProc(hwnd, msg, wp, lp);
        if (!shown) {
            POINT p = {static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
            ClientToScreen(hwnd, &p);
            ShowTextMenu(p.x, p.y);
        }
        return r;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void ApplyOnTop() {
    SetWindowPos(g_main, g_set.onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Layout() {
    RECT rc;
    GetClientRect(g_main, &rc);
    int sh = 0;
    if (g_status && g_set.statusBar) {
        SendMessageW(g_status, WM_SIZE, 0, 0);
        RECT sr;
        GetWindowRect(g_status, &sr);
        sh = sr.bottom - sr.top;
        int w = rc.right;
        int parts[5] = {w - 520 > 120 ? w - 520 : 120, 0, 0, 0, -1};
        parts[1] = parts[0] + 170;
        parts[2] = parts[1] + 110;
        parts[3] = parts[2] + 60;
        SendMessageW(g_status, SB_SETPARTS, 5, reinterpret_cast<LPARAM>(parts));
    }
    MoveWindow(g_edit, 0, 0, rc.right, rc.bottom - sh, TRUE);
}

// ---------------------------------------------------------------------------
// Languages and the editor's own keys

std::wstring KeysPath(int lang, bool create) {
    std::wstring d = DataDir(create);
    return d.empty() ? L"" : d + L"\\keys_" + kLangs[lang].id + L".txt";
}

// Loads (or reloads, when the file changed) the editor's own key changes for a language.
// Returns the problems found in the file, if any.
std::vector<std::string> LoadKeys(int lang, bool force) {
    std::vector<std::string> errors;
    std::wstring path = g_selfTest ? std::wstring() : KeysPath(lang, false);
    if (path.empty()) {
        g_keysLoaded[lang] = true;
        return errors;
    }
    FILETIME t = FileTime(path);
    if (!force && g_keysLoaded[lang] && CompareFileTime(&t, &g_keysTime[lang]) == 0) return errors;
    g_keysLoaded[lang] = true;
    g_keysTime[lang] = t;
    std::string data;
    std::vector<sulekhani::CustomKey> keys;
    if (ReadAll(path, &data)) keys = sulekhani::ParseCustomKeys(data, &errors);
    g_engines[lang]->SetCustomKeys(std::move(keys));
    return errors;
}

sulekhani::Engine* EngineFor(int lang) {
    if (lang < 0) return nullptr;
    if (!g_engines[lang]) g_engines[lang] = std::make_unique<sulekhani::Engine>(*kLayoutDefs[lang]);
    if (!g_keysLoaded[lang]) LoadKeys(lang, true);
    return g_engines[lang].get();
}

// While an editor language types, Windows' own keyboards and input methods are switched
// off for the editor's text boxes (only there), so they cannot type over our letters.
void ApplyImeState(HWND h) {
    if (!h) return;
    bool own = g_lang >= 0 || !g_set.englishWindows;
    ImmAssociateContextEx(h, nullptr, own ? 0 : IACE_DEFAULT);
}

void ApplyImeAll() {
    ApplyImeState(g_edit);
    if (g_find) {
        HWND c = GetWindow(g_find, GW_CHILD);
        for (; c; c = GetWindow(c, GW_HWNDNEXT)) {
            wchar_t cls[16] = {};
            GetClassNameW(c, cls, 16);
            if (lstrcmpiW(cls, L"Edit") == 0) ApplyImeState(c);
        }
    }
}

void SetLanguage(int lang, bool announce) {
    g_lang = lang;
    if (lang >= 0) {
        g_set.lastIndian = lang;
        if (sulekhani::Engine* e = EngineFor(lang)) {
            LoadKeys(lang, false);  // the key file may have changed
            e->Reset();
        }
    }
    g_lastHwnd = nullptr;
    ApplyImeAll();
    UpdateTitle();
    UpdateStatus();
    if (announce && g_set.announce) Tell(lang < 0 ? std::wstring(L"English") : LangLabel(lang) + L" " + NativeName(lang));
}

void ToggleLanguage() { SetLanguage(g_lang < 0 ? g_set.lastIndian : -1, true); }

void StepLanguage(int dir) {  // -1 English, 0..n-1 in a ring
    int l = g_lang + dir;
    if (l >= kLangCount) l = -1;
    if (l < -1) l = kLangCount - 1;
    SetLanguage(l, true);
}

// Alt+1 .. Alt+0: the language of that key in the set in use.
void ChooseSlot(int k) {
    int lang = g_set.slots[g_slotSet][k];
    if (lang == kSlotNone) {
        Tell(SlotKeyName(k) + L" has no language on page " + std::to_wstring(g_slotSet + 1) +
             L". To give it one: Language menu, Set up language shortcuts.");
        return;
    }
    SetLanguage(lang, true);
    if (!g_set.announce) ShowNote(LangLabel(lang));
}

std::wstring SlotSetSummary(int set) {  // "Set 2: Alt+1 Gujarati, Alt+2 Bengali, ..."
    std::wstring t = L"Language shortcuts, page " + std::to_wstring(set + 1) + L":";
    bool any = false;
    for (int k = 0; k < kSlots; ++k) {
        int lang = g_set.slots[set][k];
        if (lang == kSlotNone) continue;
        t += std::wstring(any ? L", " : L" ") + SlotKeyName(k) + L" " + LangLabel(lang);
        any = true;
    }
    if (!any) t += L" no languages yet";
    return t;
}

// Alt+Minus: the next set of Alt+number keys (the language stays as it is).
void NextSlotSet() {
    g_slotSet = (g_slotSet + 1) % kSlotSets;
    UpdateLanguageMenuText();
    Tell(SlotSetSummary(g_slotSet));
}

// ---------------------------------------------------------------------------
// Typing (D34). Runs for key presses in the editor's text box and in the text boxes of
// its Find / Replace window, before TranslateMessage. Ctrl and Alt shortcuts are never
// touched; AltGr (right Alt, or Ctrl+Alt) types the layout's AltGr letters.

enum class Box { None, Rich, Edit };

Box BoxKind(HWND h) {
    if (!h) return Box::None;
    if (h == g_edit) return Box::Rich;
    if (g_find && GetParent(h) == g_find) {
        wchar_t cls[16] = {};
        GetClassNameW(h, cls, 16);
        if (lstrcmpiW(cls, L"Edit") == 0) return Box::Edit;
    }
    return Box::None;
}

// Caret position, and the up to two characters before it (empty when text is selected).
DWORD CaretAndBefore(HWND h, Box kind, std::u16string* before) {
    before->clear();
    DWORD s = 0, e = 0;
    SendMessageW(h, EM_GETSEL, reinterpret_cast<WPARAM>(&s), reinterpret_cast<LPARAM>(&e));
    if (kind == Box::Rich) {
        CHARRANGE cr = GetSel();
        s = static_cast<DWORD>(cr.cpMin);
        e = static_cast<DWORD>(cr.cpMax);
    }
    if (s != e || s == 0) return e;
    if (kind == Box::Rich) {
        *before = GetRange(static_cast<LONG>(s >= 2 ? s - 2 : 0), static_cast<LONG>(s));
    } else {
        int len = GetWindowTextLengthW(h);
        std::wstring all(static_cast<size_t>(len) + 1, L'\0');
        int n = GetWindowTextW(h, &all[0], len + 1);
        all.resize(static_cast<size_t>(n > 0 ? n : 0));
        if (s <= all.size()) {
            size_t from = s >= 2 ? s - 2 : 0;
            *before = U(all.substr(from, s - from));
        }
    }
    return e;
}

// US English keys by scan code (the editor's own English, independent of the Windows
// keyboard): unshifted, shifted.
const char* const kUsKeys[0x36][2] = {
    {nullptr, nullptr}, {nullptr, nullptr},
    {"1", "!"}, {"2", "@"}, {"3", "#"}, {"4", "$"}, {"5", "%"}, {"6", "^"}, {"7", "&"}, {"8", "*"},
    {"9", "("}, {"0", ")"}, {"-", "_"}, {"=", "+"}, {nullptr, nullptr}, {nullptr, nullptr},
    {"q", "Q"}, {"w", "W"}, {"e", "E"}, {"r", "R"}, {"t", "T"}, {"y", "Y"}, {"u", "U"}, {"i", "I"},
    {"o", "O"}, {"p", "P"}, {"[", "{"}, {"]", "}"}, {nullptr, nullptr}, {nullptr, nullptr},
    {"a", "A"}, {"s", "S"}, {"d", "D"}, {"f", "F"}, {"g", "G"}, {"h", "H"}, {"j", "J"}, {"k", "K"},
    {"l", "L"}, {";", ":"}, {"'", "\""}, {"`", "~"}, {nullptr, nullptr}, {"\\", "|"},
    {"z", "Z"}, {"x", "X"}, {"c", "C"}, {"v", "V"}, {"b", "B"}, {"n", "N"}, {"m", "M"},
    {",", "<"}, {".", ">"}, {"/", "?"},
};

wchar_t UsEnglishChar(const MSG& m, bool shift, bool caps) {
    const UINT vk = static_cast<UINT>(m.wParam);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return static_cast<wchar_t>(L'0' + (vk - VK_NUMPAD0));
    switch (vk) {
        case VK_MULTIPLY: return L'*';
        case VK_ADD: return L'+';
        case VK_SUBTRACT: return L'-';
        case VK_DECIMAL: return L'.';
        case VK_DIVIDE: return L'/';
        default: break;
    }
    const unsigned sc = (m.lParam >> 16) & 0xFF;
    const bool ext = ((m.lParam >> 24) & 1) != 0;
    if (ext) return 0;
    if (sc == 0x39) return L' ';
    if (sc == 0x56) return shift ? L'|' : L'\\';  // the extra key of 102-key keyboards
    if (sc >= 0x36 || !kUsKeys[sc][0]) return 0;
    bool letter = kUsKeys[sc][0][0] >= 'a' && kUsKeys[sc][0][0] <= 'z';
    bool up = letter ? (shift != caps) : shift;
    return static_cast<wchar_t>(kUsKeys[sc][up ? 1 : 0][0]);
}

void PostText(HWND h, const std::u16string& text, unsigned sc) {
    for (char16_t ch : text)
        PostMessageW(h, WM_CHAR, static_cast<WPARAM>(ch), 1 | (static_cast<LPARAM>(sc) << 16));
}

// True when the key was turned into text here (the message is then eaten).
bool HandleTypingKey(const MSG& m) {
    if (m.message == WM_SYSKEYUP || m.message == WM_KEYUP) {
        if (g_eatAltUp && (m.wParam == VK_MENU || m.wParam == VK_RMENU || m.wParam == VK_LMENU)) {
            g_eatAltUp = false;
            return true;
        }
        return false;
    }
    if (m.message != WM_KEYDOWN && m.message != WM_SYSKEYDOWN) return false;
    const Box kind = BoxKind(m.hwnd);
    if (kind == Box::None) return false;
    const UINT vk = static_cast<UINT>(m.wParam);
    if (vk == VK_PROCESSKEY || vk == VK_PACKET) return false;
    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LSHIFT || vk == VK_RSHIFT ||
        vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_LMENU || vk == VK_RMENU || vk == VK_CAPITAL)
        return false;

    const bool shift = GetKeyState(VK_SHIFT) < 0;
    const bool rAlt = GetKeyState(VK_RMENU) < 0;
    const bool ctrl = GetKeyState(VK_CONTROL) < 0;
    const bool alt = GetKeyState(VK_MENU) < 0;
    const bool altGr = rAlt || (ctrl && alt);
    if (!altGr && (ctrl || alt)) return false;  // shortcuts and menus stay as they are
    const bool caps = (GetKeyState(VK_CAPITAL) & 1) != 0;

    sulekhani::KeyInput key;
    key.sc = (m.lParam >> 16) & 0xFF;
    key.extended = ((m.lParam >> 24) & 1) != 0;
    key.vk = vk;
    key.shift = (shift ? sulekhani::kShift : 0) | (altGr ? sulekhani::kCtrl | sulekhani::kAlt : 0);
    key.capsLock = caps;

    if (g_lang >= 0) {
        sulekhani::Engine* e = EngineFor(g_lang);
        std::u16string before;
        DWORD caret = CaretAndBefore(m.hwnd, kind, &before);
        if (m.hwnd != g_lastHwnd || caret != g_lastCaret) e->Reset();
        sulekhani::KeyResult r = e->OnKey(key, before);
        if (r.handled) {
            std::u16string text = r.text;
            if (r.deleteBefore > 0) {
                DWORD from = caret >= r.deleteBefore ? caret - r.deleteBefore : 0;
                DWORD selFrom = from;
                if (kind == Box::Rich) {
                    // RichEdit keeps a selection out of the middle of a letter cluster (it
                    // would select the whole of ಕೃ to replace only ೃ). Whatever it selected
                    // before the part to replace is written again in front of the new text.
                    // So: the nearest start at or before `from` that RichEdit keeps as it is.
                    LONG start = static_cast<LONG>(from);
                    const LONG lowest = start > 8 ? start - 8 : 0;
                    for (;; --start) {
                        SetSel(start, static_cast<LONG>(caret));
                        CHARRANGE got = GetSel();
                        if (got.cpMax == static_cast<LONG>(caret) && got.cpMin <= static_cast<LONG>(from)) {
                            start = got.cpMin;
                            break;
                        }
                        if (start <= lowest) {
                            start = -1;
                            break;
                        }
                    }
                    if (start < 0) {  // cannot replace exactly: leave the text alone
                        g_lastHwnd = nullptr;
                        SetSel(static_cast<LONG>(caret), static_cast<LONG>(caret));
                        return true;
                    }
                    selFrom = static_cast<DWORD>(start);
                    if (selFrom < from) text = GetRange(start, static_cast<LONG>(from)) + text;
                } else {
                    SendMessageW(m.hwnd, EM_SETSEL, from, caret);
                }
                if (text.empty()) SendMessageW(m.hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
                caret = selFrom;
            }
            PostText(m.hwnd, text, key.sc);
            g_lastHwnd = m.hwnd;
            g_lastCaret = caret + static_cast<DWORD>(text.size());
            if (altGr && rAlt) g_eatAltUp = true;
            return true;
        }
    }
    g_lastHwnd = nullptr;
    if (g_lang < 0 && g_set.englishWindows) return false;  // the Windows keyboard types
    if (altGr) {
        // AltGr letter the layout does not have: type nothing (the Windows keyboard
        // must not type its own letter here), and keep the menu closed.
        if (rAlt && UsEnglishChar(m, shift, caps)) {
            g_eatAltUp = true;
            return true;
        }
        return false;
    }
    wchar_t ch = UsEnglishChar(m, shift, caps);
    if (!ch) return false;
    PostText(m.hwnd, std::u16string(1, static_cast<char16_t>(ch)), key.sc);
    return true;
}

// ---------------------------------------------------------------------------
// Files

const wchar_t kTextFilter[] = L"Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0";

bool AskFileName(bool save, std::wstring* path, const wchar_t* filter, const wchar_t* defExt, const wchar_t* title,
                 const std::wstring& suggest) {
    wchar_t buf[MAX_PATH * 4] = {};
    lstrcpynW(buf, suggest.c_str(), MAX_PATH * 4);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 4;
    ofn.lpstrDefExt = defExt;
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_EXPLORER | OFN_HIDEREADONLY | OFN_ENABLESIZING |
                (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST);
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok) return false;
    *path = buf;
    return true;
}

bool Save(bool askName);

// Unsaved changes: ask before they are thrown away. False = stop (Cancel).
bool ConfirmDiscard() {
    if (!Modified()) return true;
    std::wstring q = L"Do you want to save the changes to " + DocName() + L"?";
    int r = MessageBoxW(g_main, q.c_str(), kAppName, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDCANCEL) return false;
    if (r == IDYES) return Save(false);
    return true;
}

void SetDocument(const std::u16string& text, const std::wstring& path, Encoding enc) {
    SetAllText(text);
    g_path = path;
    g_encoding = enc;
    g_lastHwnd = nullptr;
    UpdateTitle();
    UpdateStatus();
}

void NewDocument() {
    if (!ConfirmDiscard()) return;
    SetDocument(u"", L"", static_cast<Encoding>(g_set.newEncoding));
    Tell(L"New document");
}

bool OpenPath(const std::wstring& path) {
    std::string bytes;
    if (!ReadAll(path, &bytes)) {
        Message(L"Cannot open " + path + L".", MB_ICONWARNING);
        return false;
    }
    Encoding enc = sulekhani::editor::DetectEncoding(bytes);
    std::u16string text;
    if (enc == Encoding::Ansi) {
        int n = MultiByteToWideChar(CP_ACP, 0, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
        std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
        if (n > 0) MultiByteToWideChar(CP_ACP, 0, bytes.data(), static_cast<int>(bytes.size()), &w[0], n);
        text = U(w);
    } else {
        sulekhani::editor::Decode(bytes, enc, &text);
    }
    SetDocument(text, path, enc);
    AddRecent(path);
    Tell(L"Opened " + FileNameOf(path));
    return true;
}

void OpenFile() {
    if (!ConfirmDiscard()) return;
    std::wstring path;
    if (AskFileName(false, &path, kTextFilter, L"txt", L"Open", L"")) OpenPath(path);
}

// Old (pre-Unicode) font text to Unicode (D34, D35).
std::u16string ConvertOldFont(int font, std::u16string_view text) {
    switch (font) {
        case kKrutiDev: return sulekhani::editor::KrutiDevToUnicode(text);
        case kBamini: return sulekhani::editor::BaminiToUnicode(text);
        case kBijoy: return sulekhani::editor::BijoyToUnicode(text);
        default: return sulekhani::editor::KannadaLegacyToUnicode(text);
    }
}

// The old font that goes with a language, or -1.
int OldFontOf(int lang) {
    if (lang < 0) return -1;
    const std::wstring id = kLangs[lang].id;
    if (id == L"KN") return kNudi;
    if (id == L"HI" || id == L"MR" || id == L"SA" || id == L"KOK") return kKrutiDev;
    if (id == L"TA") return kBamini;
    if (id == L"BN" || id == L"AS") return kBijoy;
    return -1;
}

void RememberOldFont(int font) {
    g_set.legacyFont = font;
    SaveInt(L"OldFont", font);
}

// A text file written with an old font, converted to Unicode into a new document (the
// original file stays as it is).
void OpenOldFontFile(int font) {
    if (!ConfirmDiscard()) return;
    std::wstring path;
    std::wstring title = std::wstring(L"Open ") + kLegacyFontNames[font] + L" file";
    if (!AskFileName(false, &path, kTextFilter, L"txt", title.c_str(), L"")) return;
    std::string bytes;
    if (!ReadAll(path, &bytes)) {
        Message(L"Cannot open " + path + L".", MB_ICONWARNING);
        return;
    }
    std::u16string text;
    Encoding enc = sulekhani::editor::DetectEncoding(bytes);
    if (enc == Encoding::Ansi)
        text = sulekhani::editor::Cp1252ToUnicode(bytes);
    else
        sulekhani::editor::Decode(bytes, enc, &text);  // old-font text kept in a Unicode file
    text = ConvertOldFont(font, text);
    RememberOldFont(font);
    SetDocument(text, L"", Encoding::Utf8);
    SendMessageW(g_edit, EM_SETMODIFY, TRUE, 0);
    UpdateTitle();
    Tell(L"Converted " + FileNameOf(path) + L" from " + kLegacyFontNames[font] + L" to Unicode " +
         kLegacyFontScripts[font] + L". Save it under a new name.");
}

bool WriteDocument(const std::wstring& path, Encoding enc) {
    std::u16string text = GetAllText(true);
    std::string bytes;
    if (enc == Encoding::Ansi) {
        std::wstring w = W(text);
        BOOL lost = FALSE;
        int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                    nullptr, &lost);
        if (lost) {
            int r = MessageBoxW(g_main,
                                L"Some letters of this document cannot be saved in ANSI and would be "
                                L"lost. Save it as UTF-8 instead?",
                                kAppName, MB_YESNOCANCEL | MB_ICONWARNING);
            if (r == IDCANCEL) return false;
            if (r == IDYES) {
                enc = Encoding::Utf8;
                return WriteDocument(path, enc);
            }
        }
        bytes.resize(static_cast<size_t>(n > 0 ? n : 0));
        if (n > 0)
            WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w.data(), static_cast<int>(w.size()), &bytes[0], n,
                                nullptr, nullptr);
    } else {
        bytes = sulekhani::editor::Encode(text, enc);
    }
    if (!WriteAll(path, bytes)) {
        Message(L"Cannot save " + path + L". The folder may be read-only, or another program may be using the file.",
                MB_ICONWARNING);
        return false;
    }
    g_path = path;
    g_encoding = enc;
    SendMessageW(g_edit, EM_SETMODIFY, FALSE, 0);
    // keys files of the editor take effect at once
    for (int i = 0; i < kLangCount; ++i)
        if (g_engines[i] && lstrcmpiW(KeysPath(i, false).c_str(), path.c_str()) == 0) LoadKeys(i, true);
    return true;
}

bool Save(bool askName) {
    std::wstring path = g_path;
    if (askName || path.empty()) {
        std::wstring suggest = g_path.empty() ? std::wstring(L"Untitled.txt") : FileNameOf(g_path);
        if (!AskFileName(true, &path, kTextFilter, L"txt", L"Save as", suggest)) return false;
    }
    if (!WriteDocument(path, g_encoding)) return false;
    AddRecent(g_path);
    UpdateTitle();
    UpdateStatus();
    Tell(L"Saved " + FileNameOf(g_path));
    return true;
}

void ExportDocx() {
    std::wstring base = g_path.empty() ? std::wstring(L"Untitled") : WithoutExtension(FileNameOf(g_path));
    std::wstring path;
    if (!AskFileName(true, &path, L"Word document (*.docx)\0*.docx\0", L"docx", L"Export to Word", base + L".docx"))
        return;
    sulekhani::editor::DocxOptions opt;
    opt.font = U(g_set.fontFace);
    opt.halfPoints = Clamp((g_set.fontTenths + 2) / 5, 8, 400);
    {
        std::wstring tag = kLangs[g_lang >= 0 ? g_lang : g_set.lastIndian].tag;
        opt.lang.assign(tag.begin(), tag.end());
    }
    opt.title = U(base);
    SYSTEMTIME st;
    GetLocalTime(&st);
    FILETIME ft;
    SystemTimeToFileTime(&st, &ft);
    WORD dosDate = 0x21, dosTime = 0;
    FileTimeToDosDateTime(&ft, &dosDate, &dosTime);
    std::string bytes = sulekhani::editor::MakeDocx(GetAllText(true), opt, dosTime, dosDate);
    if (!WriteAll(path, bytes)) {
        Message(L"Cannot write " + path + L". If the file is open in Word, close it and try again.", MB_ICONWARNING);
        return;
    }
    Tell(L"Exported " + FileNameOf(path));
}

void PrintDocument() {
    PRINTDLGW pd = {};
    pd.lStructSize = sizeof(pd);
    pd.hwndOwner = g_main;
    pd.Flags = PD_RETURNDC | PD_NOPAGENUMS | PD_NOSELECTION | PD_USEDEVMODECOPIESANDCOLLATE;
    if (!PrintDlgW(&pd)) return;
    HDC dc = pd.hDC;
    DOCINFOW di = {};
    di.cbSize = sizeof(di);
    std::wstring name = DocName();
    di.lpszDocName = name.c_str();
    int pw = GetDeviceCaps(dc, PHYSICALWIDTH), ph = GetDeviceCaps(dc, PHYSICALHEIGHT);
    int dx = GetDeviceCaps(dc, LOGPIXELSX), dy = GetDeviceCaps(dc, LOGPIXELSY);
    int offx = GetDeviceCaps(dc, PHYSICALOFFSETX), offy = GetDeviceCaps(dc, PHYSICALOFFSETY);
    auto twipsX = [&](int px) { return MulDiv(px, 1440, dx); };
    auto twipsY = [&](int px) { return MulDiv(px, 1440, dy); };
    FORMATRANGE fr = {};
    fr.hdc = fr.hdcTarget = dc;
    fr.rcPage = {0, 0, twipsX(pw), twipsY(ph)};
    // one inch margins, measured from the paper's edge
    fr.rc = {1440 - twipsX(offx), 1440 - twipsY(offy), twipsX(pw) - 1440 - twipsX(offx), twipsY(ph) - 1440 - twipsY(offy)};
    LONG len = TextLength();
    bool ok = StartDocW(dc, &di) > 0;
    LONG cp = 0;
    int pages = 0;
    while (ok && cp < len) {
        ok = StartPage(dc) > 0;
        if (!ok) break;
        fr.chrg = {cp, -1};
        RECT keep = fr.rc;
        LONG next = static_cast<LONG>(SendMessageW(g_edit, EM_FORMATRANGE, TRUE, reinterpret_cast<LPARAM>(&fr)));
        fr.rc = keep;
        ok = EndPage(dc) > 0;
        ++pages;
        if (next <= cp) break;
        cp = next;
    }
    SendMessageW(g_edit, EM_FORMATRANGE, FALSE, 0);
    if (ok)
        EndDoc(dc);
    else
        AbortDoc(dc);
    DeleteDC(dc);
    if (pd.hDevMode) GlobalFree(pd.hDevMode);
    if (pd.hDevNames) GlobalFree(pd.hDevNames);
    Tell(ok ? L"Sent " + std::to_wstring(pages) + L" pages to the printer" : std::wstring(L"Printing failed"));
}

// ---------------------------------------------------------------------------
// Find and replace

bool FindNext(bool down, bool quiet) {
    if (!g_findWhat[0]) return false;
    DWORD flags = (g_fr.Flags & (FR_MATCHCASE | FR_WHOLEWORD)) | (down ? FR_DOWN : 0);
    CHARRANGE sel = GetSel();
    FINDTEXTEXW ft = {};
    ft.lpstrText = g_findWhat;
    ft.chrg = down ? CHARRANGE{sel.cpMax, -1} : CHARRANGE{sel.cpMin, 0};
    LRESULT pos = SendMessageW(g_edit, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&ft));
    bool wrapped = false;
    if (pos < 0) {  // continue from the other end
        ft.chrg = down ? CHARRANGE{0, -1} : CHARRANGE{TextLength(), 0};
        pos = SendMessageW(g_edit, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&ft));
        wrapped = pos >= 0;
    }
    if (pos < 0) {
        if (!quiet) Message(std::wstring(L"Cannot find \"") + g_findWhat + L"\".", MB_ICONINFORMATION);
        return false;
    }
    SetSel(ft.chrgText.cpMin, ft.chrgText.cpMax);
    SendMessageW(g_edit, EM_SCROLLCARET, 0, 0);
    if (wrapped) Tell(down ? L"Continued from the top" : L"Continued from the bottom");
    return true;
}

bool SelectionMatches() {
    CHARRANGE sel = GetSel();
    std::u16string s = GetRange(sel.cpMin, sel.cpMax);
    std::wstring w = W(s);
    if (g_fr.Flags & FR_MATCHCASE) return w == g_findWhat;
    return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, w.c_str(), static_cast<int>(w.size()), g_findWhat,
                           -1, nullptr, nullptr, 0) == CSTR_EQUAL;
}

// All matches found first, then the whole text replaced once: one Undo step.
void ReplaceAll() {
    if (!g_findWhat[0]) return;
    DWORD flags = (g_fr.Flags & (FR_MATCHCASE | FR_WHOLEWORD)) | FR_DOWN;
    const LONG len = TextLength();
    const std::u16string all = GetRange(0, len);
    const std::u16string with = U(g_replaceWith);
    std::u16string out;
    LONG cp = 0, copied = 0;
    int count = 0;
    for (;;) {
        FINDTEXTEXW ft = {};
        ft.lpstrText = g_findWhat;
        ft.chrg = {cp, -1};
        LRESULT pos = SendMessageW(g_edit, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&ft));
        if (pos < 0 || ft.chrgText.cpMax <= ft.chrgText.cpMin) break;
        out += all.substr(static_cast<size_t>(copied), static_cast<size_t>(ft.chrgText.cpMin - copied));
        out += with;
        copied = cp = ft.chrgText.cpMax;
        ++count;
    }
    if (count > 0) {
        out += all.substr(static_cast<size_t>(copied));
        CHARRANGE keep = GetSel();
        SendMessageW(g_edit, EM_STOPGROUPTYPING, 0, 0);
        SetSel(0, -1);
        ReplaceSel(out);
        SendMessageW(g_edit, EM_STOPGROUPTYPING, 0, 0);
        LONG n = TextLength();
        SetSel(std::min(keep.cpMin, n), std::min(keep.cpMin, n));
    }
    Tell(std::to_wstring(count) + (count == 1 ? L" replacement" : L" replacements"));
}

void OpenFind(bool replace) {
    if (g_find) DestroyWindow(g_find);
    CHARRANGE sel = GetSel();
    if (sel.cpMax > sel.cpMin && sel.cpMax - sel.cpMin < 200) {
        std::u16string s = GetRange(sel.cpMin, sel.cpMax);
        if (s.find(u'\r') == std::u16string::npos) lstrcpynW(g_findWhat, W(s).c_str(), 256);
    }
    // keep Match case, Match whole word and the direction from the last search
    DWORD keep = g_fr.lStructSize ? (g_fr.Flags & (FR_MATCHCASE | FR_WHOLEWORD | FR_DOWN)) : FR_DOWN;
    g_fr = FINDREPLACEW{};
    g_fr.lStructSize = sizeof(g_fr);
    g_fr.hwndOwner = g_main;
    g_fr.lpstrFindWhat = g_findWhat;
    g_fr.wFindWhatLen = 256;
    g_fr.lpstrReplaceWith = g_replaceWith;
    g_fr.wReplaceWithLen = 256;
    g_fr.Flags = keep;
    g_find = replace ? ReplaceTextW(&g_fr) : FindTextW(&g_fr);
    ApplyImeAll();
}

void OnFindMessage(FINDREPLACEW* fr) {
    if (fr->Flags & FR_DIALOGTERM) {
        g_find = nullptr;
        return;
    }
    if (fr->Flags & FR_FINDNEXT) {
        FindNext((fr->Flags & FR_DOWN) != 0, false);
    } else if (fr->Flags & FR_REPLACE) {
        if (SelectionMatches()) ReplaceSel(U(g_replaceWith));
        FindNext(true, false);
    } else if (fr->Flags & FR_REPLACEALL) {
        ReplaceAll();
    }
}

// ---------------------------------------------------------------------------
// Dialogs

INT_PTR CALLBACK GotoProc(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    switch (msg) {
        case WM_INITDIALOG: {
            CHARRANGE cr = GetSel();
            LONG line = 0, col = 0;
            LineCol(cr.cpMax, &line, &col);
            SetDlgItemInt(dlg, IDC_GOTO_LINE, static_cast<UINT>(line), FALSE);
            SendDlgItemMessageW(dlg, IDC_GOTO_LINE, EM_SETSEL, 0, -1);
            return TRUE;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDOK) {
                BOOL ok = FALSE;
                UINT line = GetDlgItemInt(dlg, IDC_GOTO_LINE, &ok, FALSE);
                if (!ok || line == 0) {
                    MessageBoxW(dlg, L"Type a line number.", L"Go to line", MB_ICONINFORMATION);
                    return TRUE;
                }
                std::u16string text = GetAllText(false);
                UINT l = 1;
                size_t cp = 0;
                for (; cp < text.size() && l < line; ++cp)
                    if (text[cp] == u'\r') ++l;
                if (l < line) {
                    std::wstring t = L"The document has " + std::to_wstring(l) + L" lines.";
                    MessageBoxW(dlg, t.c_str(), L"Go to line", MB_ICONINFORMATION);
                    return TRUE;
                }
                EndDialog(dlg, IDOK);
                SetSel(static_cast<LONG>(cp), static_cast<LONG>(cp));
                SendMessageW(g_edit, EM_SCROLLCARET, 0, 0);
                return TRUE;
            }
            if (LOWORD(wp) == IDCANCEL) {
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            }
            break;
    }
    return FALSE;
}

void AddItem(HWND combo, const std::wstring& text) {
    SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
}

// The languages of the Alt+number keys (D35): a list of the 20 keys, and the language of
// the selected key below it.
int g_slotsEdit[kSlotSets][kSlots];

std::wstring SlotTargetName(int lang) {
    if (lang == kSlotNone) return L"(no language)";
    if (lang < 0) return L"English";
    return std::wstring(kLangs[lang].english) + L" - " + NativeName(lang);
}

std::wstring SlotRowText(int row) {
    int set = row / kSlots, k = row % kSlots;
    return L"Page " + std::to_wstring(set + 1) + L", " + SlotKeyName(k) + L": " + SlotTargetName(g_slotsEdit[set][k]);
}

void FillSlotList(HWND dlg, int select) {
    HWND list = GetDlgItem(dlg, IDC_SL_LIST);
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (int row = 0; row < kSlotSets * kSlots; ++row)
        SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(SlotRowText(row).c_str()));
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    SendMessageW(list, LB_SETCURSEL, static_cast<WPARAM>(select), 0);
}

void ShowSlotLanguage(HWND dlg) {  // the combo box follows the selected key
    int row = static_cast<int>(SendDlgItemMessageW(dlg, IDC_SL_LIST, LB_GETCURSEL, 0, 0));
    if (row < 0) return;
    int lang = g_slotsEdit[row / kSlots][row % kSlots];
    SendDlgItemMessageW(dlg, IDC_SL_LANG, CB_SETCURSEL, static_cast<WPARAM>(lang == kSlotNone ? 0 : lang + 2), 0);
}

INT_PTR CALLBACK SlotsProc(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    switch (msg) {
        case WM_INITDIALOG: {
            std::copy(&g_set.slots[0][0], &g_set.slots[0][0] + kSlotSets * kSlots, &g_slotsEdit[0][0]);
            HWND combo = GetDlgItem(dlg, IDC_SL_LANG);
            AddItem(combo, SlotTargetName(kSlotNone));
            AddItem(combo, SlotTargetName(-1));
            for (int i = 0; i < kLangCount; ++i) AddItem(combo, SlotTargetName(i));
            FillSlotList(dlg, g_slotSet * kSlots);
            ShowSlotLanguage(dlg);
            return TRUE;
        }
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case IDC_SL_LIST:
                    if (HIWORD(wp) == LBN_SELCHANGE) ShowSlotLanguage(dlg);
                    return TRUE;
                case IDC_SL_LANG:
                    if (HIWORD(wp) == CBN_SELCHANGE) {
                        HWND list = GetDlgItem(dlg, IDC_SL_LIST);
                        int row = static_cast<int>(SendMessageW(list, LB_GETCURSEL, 0, 0));
                        int pick = static_cast<int>(SendDlgItemMessageW(dlg, IDC_SL_LANG, CB_GETCURSEL, 0, 0));
                        if (row < 0 || pick < 0) return TRUE;
                        g_slotsEdit[row / kSlots][row % kSlots] = pick == 0 ? kSlotNone : pick - 2;
                        // change only that row, so the list keeps its place for screen readers
                        SendMessageW(list, LB_DELETESTRING, static_cast<WPARAM>(row), 0);
                        SendMessageW(list, LB_INSERTSTRING, static_cast<WPARAM>(row),
                                     reinterpret_cast<LPARAM>(SlotRowText(row).c_str()));
                        SendMessageW(list, LB_SETCURSEL, static_cast<WPARAM>(row), 0);
                    }
                    return TRUE;
                case IDC_SL_DEFAULTS: {
                    DefaultSlots(g_slotsEdit);
                    int row = static_cast<int>(SendDlgItemMessageW(dlg, IDC_SL_LIST, LB_GETCURSEL, 0, 0));
                    FillSlotList(dlg, row < 0 ? 0 : row);
                    ShowSlotLanguage(dlg);
                    Say(L"Default shortcuts restored. Press OK to keep them.");
                    return TRUE;
                }
                case IDOK:
                    std::copy(&g_slotsEdit[0][0], &g_slotsEdit[0][0] + kSlotSets * kSlots, &g_set.slots[0][0]);
                    SaveSlots(g_set);  // before the main window, coming back to the front, reads the file
                    EndDialog(dlg, IDOK);
                    return TRUE;
                case IDCANCEL:
                    EndDialog(dlg, IDCANCEL);
                    return TRUE;
                default:
                    break;
            }
            break;
    }
    return FALSE;
}

bool ChooseSlots(HWND owner) {
    if (DialogBoxW(g_inst, MAKEINTRESOURCEW(IDD_SLOTS), owner, SlotsProc) != IDOK) return false;
    UpdateLanguageMenuText();
    return true;
}

void SaveOptions();

INT_PTR CALLBACK SettingsProc(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    switch (msg) {
        case WM_INITDIALOG: {
            HWND start = GetDlgItem(dlg, IDC_S_START);
            AddItem(start, L"The language I used last");
            AddItem(start, L"English");
            for (int i = 0; i < kLangCount; ++i) AddItem(start, std::wstring(kLangs[i].english) + L" - " + NativeName(i));
            SendMessageW(start, CB_SETCURSEL, static_cast<WPARAM>(g_set.startLang + 2), 0);
            HWND toggle = GetDlgItem(dlg, IDC_S_TOGGLE);
            for (const ToggleKey& k : kToggleKeys) AddItem(toggle, k.name);
            SendMessageW(toggle, CB_SETCURSEL, static_cast<WPARAM>(g_set.toggleKey), 0);
            HWND eng = GetDlgItem(dlg, IDC_S_ENGLISH);
            AddItem(eng, L"US English (built into the editor)");
            AddItem(eng, L"The keyboard layout that is on in Windows");
            SendMessageW(eng, CB_SETCURSEL, static_cast<WPARAM>(g_set.englishWindows), 0);
            HWND enc = GetDlgItem(dlg, IDC_S_ENC);
            for (const wchar_t* n : kEncodingNames) AddItem(enc, n);
            SendMessageW(enc, CB_SETCURSEL, static_cast<WPARAM>(g_set.newEncoding), 0);
            HWND speech = GetDlgItem(dlg, IDC_S_SPEECH);
            AddItem(speech, L"My screen reader (NVDA or JAWS), else Windows");
            AddItem(speech, L"Windows only");
            SendMessageW(speech, CB_SETCURSEL, static_cast<WPARAM>(g_set.speech), 0);
            CheckDlgButton(dlg, IDC_S_ANNOUNCE, g_set.announce ? BST_CHECKED : BST_UNCHECKED);
            CheckDlgButton(dlg, IDC_S_ONTOP, g_set.onTop ? BST_CHECKED : BST_UNCHECKED);
            return TRUE;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDC_S_SLOTS) {
                ChooseSlots(dlg);  // saved at once, whatever happens to this dialog
                return TRUE;
            }
            if (LOWORD(wp) == IDOK) {
                auto sel = [&](int id) { return static_cast<int>(SendDlgItemMessageW(dlg, id, CB_GETCURSEL, 0, 0)); };
                g_set.startLang = Clamp(sel(IDC_S_START) - 2, -2, kLangCount - 1);
                g_set.toggleKey = Clamp(sel(IDC_S_TOGGLE), 0, kToggleKeyCount - 1);
                g_set.englishWindows = Clamp(sel(IDC_S_ENGLISH), 0, 1);
                g_set.newEncoding = Clamp(sel(IDC_S_ENC), 0, sulekhani::editor::kEncodingCount - 1);
                g_set.speech = Clamp(sel(IDC_S_SPEECH), 0, 1);
                g_set.announce = IsDlgButtonChecked(dlg, IDC_S_ANNOUNCE) == BST_CHECKED;
                g_set.onTop = IsDlgButtonChecked(dlg, IDC_S_ONTOP) == BST_CHECKED;
                SaveOptions();  // before the main window, coming back to the front, reads the file
                EndDialog(dlg, IDOK);
                return TRUE;
            }
            if (LOWORD(wp) == IDCANCEL) {
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            }
            break;
    }
    return FALSE;
}

void BuildAccelerators();

void SaveOptions() {
    SaveInt(L"StartLanguage", g_set.startLang);
    SaveInt(L"ToggleKey", g_set.toggleKey);
    SaveInt(L"EnglishUsesWindowsKeyboard", g_set.englishWindows);
    SaveInt(L"NewFileEncoding", g_set.newEncoding);
    SaveInt(L"Speech", g_set.speech);
    SaveInt(L"Announce", g_set.announce);
    SaveInt(L"AlwaysOnTop", g_set.onTop);
}

void OpenSettings() {
    if (DialogBoxW(g_inst, MAKEINTRESOURCEW(IDD_SETTINGS), g_main, SettingsProc) != IDOK) return;
    BuildAccelerators();
    UpdateToggleMenuText();
    ApplyOnTop();
    ApplyImeAll();
    Tell(L"Settings saved");
}

void ChooseEditorFont() {
    LOGFONTW lf = {};
    HDC dc = GetDC(g_main);
    lf.lfHeight = -MulDiv(g_set.fontTenths, GetDeviceCaps(dc, LOGPIXELSY), 720);
    ReleaseDC(g_main, dc);
    lstrcpynW(lf.lfFaceName, g_set.fontFace.c_str(), LF_FACESIZE);
    CHOOSEFONTW cf = {};
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner = g_main;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOVERTFONTS;
    if (!ChooseFontW(&cf)) return;
    g_set.fontFace = lf.lfFaceName;
    g_set.fontTenths = Clamp(cf.iPointSize, 60, 1440);
    ApplyFont();
    SaveStr(L"Font", g_set.fontFace);
    SaveInt(L"FontSize", g_set.fontTenths);
}

// ---------------------------------------------------------------------------
// Tools

// The selection, or the whole text when nothing is selected, replaced by f(text) as one
// step that Undo takes back.
template <class F>
bool TransformSelection(F f, const wchar_t* what) {
    CHARRANGE sel = GetSel();
    bool all = sel.cpMin == sel.cpMax;
    if (all) sel = {0, TextLength()};
    std::u16string in = GetRange(sel.cpMin, sel.cpMax);
    std::u16string out = f(in);
    if (out == in) {
        Tell(std::wstring(L"Nothing to change in the ") + (all ? L"document" : L"selection"));
        return false;
    }
    SendMessageW(g_edit, EM_STOPGROUPTYPING, 0, 0);  // one Undo step of its own
    SetSel(sel.cpMin, sel.cpMax);
    ReplaceSel(out);
    SendMessageW(g_edit, EM_STOPGROUPTYPING, 0, 0);
    if (!all) SetSel(sel.cpMin, sel.cpMin + static_cast<LONG>(out.size()));
    Tell(std::wstring(what) + (all ? L" in the whole document" : L" in the selection") + L". Ctrl+Z undoes it.");
    return true;
}

void ConvertOldFontText(int font) {
    std::wstring what = std::wstring(L"Converted ") + kLegacyFontNames[font] + L" text to Unicode " + kLegacyFontScripts[font];
    TransformSelection([font](const std::u16string& t) { return ConvertOldFont(font, t); }, what.c_str());
    RememberOldFont(font);
}

char16_t DigitZero(int lang) {
    const std::wstring id = kLangs[lang].id;
    if (id == L"KN") return 0x0CE6;
    if (id == L"TE") return 0x0C66;
    if (id == L"TA") return 0x0BE6;
    if (id == L"ML") return 0x0D66;
    if (id == L"PA") return 0x0A66;
    if (id == L"GU") return 0x0AE6;
    if (id == L"BN" || id == L"AS") return 0x09E6;
    if (id == L"OR") return 0x0B66;
    return 0x0966;  // Devanagari: Sanskrit, Hindi, Marathi, Konkani
}

void WordCount() {
    std::u16string t = GetAllText(false);
    CHARRANGE sel = GetSel();
    bool inSel = sel.cpMin != sel.cpMax;
    if (inSel) t = GetRange(sel.cpMin, sel.cpMax);
    long words = 0, chars = 0, nonSpace = 0, lines = t.empty() ? 0 : 1;
    bool inWord = false;
    for (char16_t c : t) {
        bool space = c == u' ' || c == u'\t' || c == u'\r' || c == u'\n' || c == 0x00A0 || c == 0x3000;
        if (c == u'\r') ++lines;
        if (c != u'\r' && c != u'\n') ++chars;
        if (!space) ++nonSpace;
        if (!space && !inWord) ++words;
        inWord = !space;
    }
    std::wstring s = std::wstring(inSel ? L"Selection" : L"Document") + L":\n" + std::to_wstring(words) + L" words\n" +
                     std::to_wstring(chars) + L" characters\n" + std::to_wstring(nonSpace) +
                     L" characters without spaces\n" + std::to_wstring(lines) + L" lines";
    MessageBoxW(g_main, s.c_str(), L"Word count", MB_ICONINFORMATION);
}

void InsertTimeDate() {
    wchar_t t[64] = {}, d[64] = {};
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, nullptr, t, 64);
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, nullptr, nullptr, d, 64, nullptr);
    ReplaceSel(U(std::wstring(t) + L" " + d));
}

void SayWhere() {
    CHARRANGE cr = GetSel();
    LONG line = 0, col = 0;
    LineCol(cr.cpMax, &line, &col);
    Say(L"Line " + std::to_wstring(line) + L", column " + std::to_wstring(col) + L", " +
        (g_lang < 0 ? std::wstring(L"English") : LangLabel(g_lang)));
}

void OpenBeside(const wchar_t* file) {
    std::wstring p = ExeDir() + L"\\" + file;
    if (reinterpret_cast<INT_PTR>(ShellExecuteW(g_main, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
        Message(std::wstring(file) + L" was not found next to this program.", MB_ICONINFORMATION);
}

void StartEditor(const std::wstring& args) {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    ShellExecuteW(g_main, L"open", exe, args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
}

// The editor's own key changes for the current language: a small text file (the same
// format as Sulekhanee's "my keys", D21), opened in a new editor window. After it is saved
// there, each editor window reads it again when it comes to the front or switches to that
// language (Reload my keys does it at once); nothing outside the editor changes.
void EditKeys() {
    int lang = g_lang >= 0 ? g_lang : g_set.lastIndian;
    std::wstring path = KeysPath(lang, true);
    if (path.empty()) return;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wstring en = kLangs[lang].english;
        std::string header = sulekhani::FormatCustomKeys({}, std::string(en.begin(), en.end()) + " (Sulekhanee Editor only)");
        if (!WriteAll(path, header)) {
            Message(L"Cannot create " + path + L".", MB_ICONWARNING);
            return;
        }
    }
    StartEditor(L"\"" + path + L"\"");
    Tell(L"The keyboard layout file of " + std::wstring(kLangs[lang].english) +
         L" is open in a new window. Change it, save it, and come back here to use it.");
}

void ReloadKeys() {
    int lang = g_lang >= 0 ? g_lang : g_set.lastIndian;
    EngineFor(lang);
    std::vector<std::string> errors = LoadKeys(lang, true);
    if (errors.empty()) {
        Tell(L"Keyboard layout of " + std::wstring(kLangs[lang].english) + L" reloaded");
        return;
    }
    std::wstring t = L"Some lines of the keyboard layout file could not be read:\n";
    for (size_t i = 0; i < errors.size() && i < 10; ++i) t += W(sulekhani::FromUtf8(errors[i])) + L"\n";
    Message(t, MB_ICONWARNING);
}

void About() {
    std::wstring t = std::wstring(kAppName) + L" " + kVersion +
                     L"\nPart of Sulekhanee Native Keyboard (GPL-3.0-or-later).\n\n"
                     L"Types every Sulekhanee language with its own keyboard layouts and settings.\n"
                     L"Nudi / Baraha conversion is based on ASCII2Unicode by Aravinda VK (GPL-3.0-or-later).\n"
                     L"Kruti Dev, Bamini and Bijoy conversion is ported from legacy-fonts-to-unicode (MIT), "
                     L"which builds on BharatType, aril and bijoy2unicode (MIT).";
    MessageBoxW(g_main, t.c_str(), L"About Sulekhanee Editor", MB_ICONINFORMATION);
}

// ---------------------------------------------------------------------------
// Commands

void BuildAccelerators() {
    std::vector<ACCEL> a;
    auto add = [&](BYTE mods, WORD key, WORD cmd) { a.push_back(ACCEL{static_cast<BYTE>(mods | FVIRTKEY), key, cmd}); };
    add(FCONTROL, 'N', IDM_NEW);
    add(FCONTROL | FSHIFT, 'N', IDM_NEWWINDOW);
    add(FCONTROL, 'O', IDM_OPEN);
    add(FCONTROL, 'S', IDM_SAVE);
    add(FCONTROL | FSHIFT, 'S', IDM_SAVEAS);
    add(FCONTROL | FSHIFT, 'E', IDM_EXPORTDOCX);
    add(FCONTROL, 'P', IDM_PRINT);
    add(FCONTROL, 'F', IDM_FIND);
    add(0, VK_F3, IDM_FINDNEXT);
    add(FSHIFT, VK_F3, IDM_FINDPREV);
    add(FCONTROL, 'H', IDM_REPLACE);
    add(FCONTROL, 'G', IDM_GOTO);
    add(0, VK_F5, IDM_TIMEDATE);
    add(FCONTROL, VK_OEM_PLUS, IDM_ZOOMIN);
    add(FCONTROL | FSHIFT, VK_OEM_PLUS, IDM_ZOOMIN);
    add(FCONTROL, VK_ADD, IDM_ZOOMIN);
    add(FCONTROL, VK_OEM_MINUS, IDM_ZOOMOUT);
    add(FCONTROL, VK_SUBTRACT, IDM_ZOOMOUT);
    add(FCONTROL, '0', IDM_ZOOMRESET);
    add(FCONTROL, VK_NUMPAD0, IDM_ZOOMRESET);
    add(FCONTROL | FSHIFT, 'T', IDM_ONTOP);
    add(FCONTROL | FSHIFT, 'W', IDM_WHERE);
    add(FCONTROL, VK_F12, IDM_LANG_NEXT);
    add(FCONTROL | FSHIFT, VK_F12, IDM_LANG_PREV);
    add(FCONTROL | FSHIFT, 'U', IDM_CONV_LEGACY);
    add(FCONTROL | FSHIFT, 'C', IDM_WORDCOUNT);
    add(0, VK_F1, IDM_MANUAL);
    // Alt+1 .. Alt+9, Alt+0 and Alt+Minus (D35). The menus' access keys are letters, so
    // these never clash with them; AltGr (Ctrl+Alt) does not match an Alt accelerator.
    for (int k = 0; k < kSlots; ++k) add(FALT, static_cast<WORD>(k == 9 ? '0' : '1' + k), static_cast<WORD>(IDM_SLOT_FIRST + k));
    add(FALT, VK_OEM_MINUS, IDM_LANG_PAGE);
    add(FALT, VK_SUBTRACT, IDM_LANG_PAGE);
    const ToggleKey& k = kToggleKeys[g_set.toggleKey];
    if (k.vk) add(k.mods, static_cast<WORD>(k.vk), IDM_LANG_TOGGLE);
    if (g_accel) DestroyAcceleratorTable(g_accel);
    g_accel = CreateAcceleratorTableW(a.data(), static_cast<int>(a.size()));
}

void SetZoom(int z) {
    g_set.zoom = Clamp(z, 10, 500);
    SaveInt(L"Zoom", g_set.zoom);
    ApplyZoom();
    UpdateStatus();
    Tell(L"Zoom " + std::to_wstring(g_set.zoom) + L"%");
}

void OnCommand(UINT id) {
    if (id >= IDM_LANG_FIRST && id < IDM_LANG_FIRST + static_cast<UINT>(kLangCount)) {
        SetLanguage(static_cast<int>(id - IDM_LANG_FIRST), true);
        return;
    }
    if (id >= IDM_SLOT_FIRST && id < IDM_SLOT_FIRST + static_cast<UINT>(kSlots)) {
        ChooseSlot(static_cast<int>(id - IDM_SLOT_FIRST));
        return;
    }
    if (id >= IDM_OPENOLD_FIRST && id < IDM_OPENOLD_FIRST + static_cast<UINT>(kLegacyFontCount)) {
        OpenOldFontFile(static_cast<int>(id - IDM_OPENOLD_FIRST));
        return;
    }
    if (id >= IDM_CONV_FIRST && id < IDM_CONV_FIRST + static_cast<UINT>(kLegacyFontCount)) {
        ConvertOldFontText(static_cast<int>(id - IDM_CONV_FIRST));
        return;
    }
    if (id >= IDM_ENC_FIRST && id < IDM_ENC_FIRST + 5) {
        g_encoding = static_cast<Encoding>(id - IDM_ENC_FIRST);
        if (!g_path.empty()) SendMessageW(g_edit, EM_SETMODIFY, TRUE, 0);  // saved in the new encoding next time
        UpdateTitle();
        UpdateStatus();
        Tell(std::wstring(L"Encoding ") + kEncodingNames[id - IDM_ENC_FIRST]);
        return;
    }
    if (id >= IDM_RECENT_FIRST && id < IDM_RECENT_FIRST + static_cast<UINT>(kMaxRecent)) {
        size_t i = id - IDM_RECENT_FIRST;
        if (i >= g_set.recent.size() || !ConfirmDiscard()) return;
        std::wstring p = g_set.recent[i];
        if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) {
            Message(p + L" no longer exists. It is taken off the list.", MB_ICONINFORMATION);
            g_set.recent.erase(g_set.recent.begin() + static_cast<long>(i));
            BuildRecentMenu();
            SaveRecent(g_set.recent);
            return;
        }
        OpenPath(p);
        return;
    }
    switch (id) {
        case IDM_NEW: NewDocument(); break;
        case IDM_NEWWINDOW: StartEditor(L""); break;
        case IDM_OPEN: OpenFile(); break;
        case IDM_SAVE: Save(false); break;
        case IDM_SAVEAS: Save(true); break;
        case IDM_EXPORTDOCX: ExportDocx(); break;
        case IDM_PRINT: PrintDocument(); break;
        case IDM_EXIT: PostMessageW(g_main, WM_CLOSE, 0, 0); break;
        case IDM_UNDO: SendMessageW(g_edit, EM_UNDO, 0, 0); break;
        case IDM_REDO: SendMessageW(g_edit, EM_REDO, 0, 0); break;
        case IDM_CUT: SendMessageW(g_edit, WM_CUT, 0, 0); break;
        case IDM_COPY: SendMessageW(g_edit, WM_COPY, 0, 0); break;
        case IDM_PASTE: SendMessageW(g_edit, EM_PASTESPECIAL, CF_UNICODETEXT, 0); break;
        case IDM_DELETE: SendMessageW(g_edit, WM_CLEAR, 0, 0); break;
        case IDM_FIND: OpenFind(false); break;
        case IDM_REPLACE: OpenFind(true); break;
        case IDM_FINDNEXT:
        case IDM_FINDPREV:
            if (!g_findWhat[0])
                OpenFind(false);
            else
                FindNext(id == IDM_FINDNEXT, false);
            break;
        case IDM_GOTO: DialogBoxW(g_inst, MAKEINTRESOURCEW(IDD_GOTO), g_main, GotoProc); break;
        case IDM_SELECTALL: SetSel(0, -1); break;
        case IDM_TIMEDATE: InsertTimeDate(); break;
        case IDM_WORDWRAP:
            g_set.wordWrap = !g_set.wordWrap;
            SaveInt(L"WordWrap", g_set.wordWrap);
            ApplyWrap();
            Tell(g_set.wordWrap ? L"Word wrap on" : L"Word wrap off");
            break;
        case IDM_FONT: ChooseEditorFont(); break;
        case IDM_ZOOMIN: SetZoom(g_set.zoom + 10); break;
        case IDM_ZOOMOUT: SetZoom(g_set.zoom - 10); break;
        case IDM_ZOOMRESET: SetZoom(100); break;
        case IDM_STATUSBAR:
            g_set.statusBar = !g_set.statusBar;
            SaveInt(L"StatusBar", g_set.statusBar);
            ShowWindow(g_status, g_set.statusBar ? SW_SHOW : SW_HIDE);
            Layout();
            UpdateStatus();
            break;
        case IDM_ONTOP:
            g_set.onTop = !g_set.onTop;
            SaveInt(L"AlwaysOnTop", g_set.onTop);
            ApplyOnTop();
            Tell(g_set.onTop ? L"Always on top" : L"Not on top");
            break;
        case IDM_WHERE: SayWhere(); break;
        case IDM_LANG_TOGGLE: ToggleLanguage(); break;
        case IDM_LANG_NEXT: StepLanguage(1); break;
        case IDM_LANG_PREV: StepLanguage(-1); break;
        case IDM_LANG_ENGLISH: SetLanguage(-1, true); break;
        case IDM_LANG_PAGE: NextSlotSet(); break;
        case IDM_SLOTS:
            if (ChooseSlots(g_main)) Tell(SlotSetSummary(g_slotSet));
            break;
        case IDM_KEYS_EDIT: EditKeys(); break;
        case IDM_KEYS_RELOAD: ReloadKeys(); break;
        case IDM_KEYS_PAGE: OpenBeside(L"KEYBOARDS.html"); break;
        case IDM_CONV_LEGACY: {
            int font = OldFontOf(g_lang >= 0 ? g_lang : g_set.lastIndian);
            ConvertOldFontText(font >= 0 ? font : g_set.legacyFont);
            break;
        }
        case IDM_DIGITS_ASCII:
            TransformSelection([](const std::u16string& s) { return sulekhani::editor::IndicDigitsToAscii(s); },
                               L"Digits changed to 0-9");
            break;
        case IDM_DIGITS_SCRIPT: {
            char16_t zero = DigitZero(g_lang >= 0 ? g_lang : g_set.lastIndian);
            TransformSelection(
                [zero](const std::u16string& s) {
                    return sulekhani::editor::AsciiDigitsToScript(sulekhani::editor::IndicDigitsToAscii(s), zero);
                },
                L"Digits changed");
            break;
        }
        case IDM_WORDCOUNT: WordCount(); break;
        case IDM_SETTINGS: OpenSettings(); break;
        case IDM_MANUAL: OpenBeside(L"USER_MANUAL.html"); break;
        case IDM_ABOUT: About(); break;
        default: break;
    }
}


// ---------------------------------------------------------------------------
// Self-test (build.cmd runs it on Windows): the real window, RichEdit control and typing
// path, with key presses fed in as messages. Writes PASS / FAIL lines to `out`.

struct TestKey {
    unsigned sc;
    bool shift;
    bool caps;
};

void PumpPending() {
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

void FeedKey(const TestKey& k) {
    BYTE ks[256] = {};
    if (k.shift) ks[VK_SHIFT] = ks[VK_LSHIFT] = 0x80;
    if (k.caps) ks[VK_CAPITAL] = 0x01;
    SetKeyboardState(ks);
    MSG m = {};
    m.hwnd = g_edit;
    m.message = WM_KEYDOWN;
    m.wParam = MapVirtualKeyW(k.sc, MAPVK_VSC_TO_VK);
    m.lParam = 1 | (static_cast<LPARAM>(k.sc) << 16);
    if (!HandleTypingKey(m)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    PumpPending();
    BYTE none[256] = {};
    SetKeyboardState(none);
}

std::string HexOf(const std::u16string& s) {
    std::string out;
    char b[8];
    for (char16_t c : s) {
        wsprintfA(b, "%04X ", static_cast<unsigned>(c));
        out += b;
    }
    return out;
}

int RunSelfTest(const std::wstring& out) {
    std::string log;
    int fail = 0, pass = 0;
    auto expect = [&](const char* name, const std::u16string& got, const std::u16string& want) {
        if (got == want) {
            ++pass;
            log += std::string("PASS ") + name + "\r\n";
        } else {
            ++fail;
            log += std::string("FAIL ") + name + "\r\n  got:  " + HexOf(got) + "\r\n  want: " + HexOf(want) + "\r\n";
        }
    };
    auto typed = [&](int lang, std::initializer_list<TestKey> keys) {
        SetAllText(u"");
        SetLanguage(lang, false);
        for (const TestKey& k : keys) FeedKey(k);
        return GetAllText(false);
    };
    int kn = -1, sa = -1;
    for (int i = 0; i < kLangCount; ++i) {
        if (std::wstring(kLangs[i].id) == L"KN") kn = i;
        if (std::wstring(kLangs[i].id) == L"SA") sa = i;
    }
    const unsigned A = 0x1E, E = 0x12, I = 0x17, K = 0x25, R = 0x13, X = 0x2D, H = 0x23, SP = 0x39, DOT = 0x34;
    expect("kn k e", typed(kn, {{K, 0, 0}, {E, 0, 0}}), u"ಕೆ");
    expect("kn k a i (inherent a, then a standalone vowel)", typed(kn, {{K, 0, 0}, {A, 0, 0}, {I, 0, 0}}), u"ಕಇ");
    expect("kn k Shift+a", typed(kn, {{K, 0, 0}, {A, 1, 0}}), u"ಕಾ");
    expect("kn k Space e (Space typed by the editor)", typed(kn, {{K, 0, 0}, {SP, 0, 0}, {E, 0, 0}}), u"ಕ ಎ");
    expect("kn k Shift+r Shift+x (replaces the letter before the caret)", typed(kn, {{K, 0, 0}, {R, 1, 0}, {X, 1, 0}}),
           u"ಕೄ");
    expect("kn Caps k e", typed(kn, {{K, 0, 1}, {E, 0, 0}}), u"ಕ್ஷೆ" == std::u16string() ? u"" : u"ಕ್ಷೆ");
    expect("sa . . (double danda)", typed(sa, {{DOT, 0, 0}, {DOT, 0, 0}}), u"॥");
    expect("English Shift+h i", typed(-1, {{H, 1, 0}, {I, 0, 0}}), u"Hi");
    expect("English Caps h", typed(-1, {{H, 0, 1}}), u"H");

    // a matra after text that was already there (the editor reads the text before the caret)
    SetAllText(u"ಕ");
    SetSel(1, 1);
    SetLanguage(kn, false);
    FeedKey({E, 0, 0});
    expect("kn e after an existing ka", GetAllText(false), u"ಕೆ");

    // Alt+number keys (D35): the accelerators, then what the keys do
    {
        int n = CopyAcceleratorTableW(g_accel, nullptr, 0);
        std::vector<ACCEL> acc(static_cast<size_t>(n > 0 ? n : 0));
        if (n > 0) CopyAcceleratorTableW(g_accel, acc.data(), n);
        auto cmdOf = [&](BYTE mods, WORD key) {
            for (const ACCEL& a : acc)
                if ((a.fVirt & (FVIRTKEY | FSHIFT | FCONTROL | FALT)) == (mods | FVIRTKEY) && a.key == key) return static_cast<int>(a.cmd);
            return -1;
        };
        bool ok = cmdOf(FALT, '1') == IDM_SLOT_FIRST && cmdOf(FALT, '9') == IDM_SLOT_FIRST + 8 &&
                  cmdOf(FALT, '0') == IDM_SLOT_FIRST + 9 && cmdOf(FALT, VK_OEM_MINUS) == IDM_LANG_PAGE &&
                  cmdOf(FCONTROL | FALT, '1') == -1;
        expect("Alt+1..Alt+0 and Alt+Minus keys (not Ctrl+Alt)", ok ? u"yes" : u"no", u"yes");
    }
    {
        // every menu's access keys are unique, and none of the menu bar's is a digit or a
        // minus, so Alt+number and Alt+Minus never open a menu instead
        std::wstring clash;
        HMENU textMenu = BuildTextMenu();
        std::vector<HMENU> todo = {GetMenu(g_main), textMenu};
        while (!todo.empty()) {
            HMENU m = todo.back();
            todo.pop_back();
            std::wstring seen;
            for (int i = 0, n = GetMenuItemCount(m); i < n; ++i) {
                if (HMENU sub = GetSubMenu(m, i)) todo.push_back(sub);
                wchar_t text[256] = {};
                GetMenuStringW(m, static_cast<UINT>(i), text, 256, MF_BYPOSITION);
                for (const wchar_t* p = text; *p; ++p) {
                    if (*p != L'&') continue;
                    if (p[1] == L'&') {
                        ++p;
                        continue;
                    }
                    wchar_t k = static_cast<wchar_t>(towlower(p[1]));
                    if (seen.find(k) != std::wstring::npos) clash += std::wstring(L" ") + text;
                    if (m == GetMenu(g_main) && (iswdigit(k) || k == L'-')) clash += std::wstring(L" ") + text;
                    seen += k;
                    break;
                }
            }
        }
        expect("menu access keys are unique", clash.empty() ? u"" : U(clash), u"");
        bool full = GetMenuItemCount(textMenu) >= 20;
        for (int i = 0, n = GetMenuItemCount(textMenu); i < n; ++i) {
            wchar_t text[256] = {};
            GetMenuStringW(textMenu, static_cast<UINT>(i), text, 256, MF_BYPOSITION);
            bool line = GetMenuState(textMenu, static_cast<UINT>(i), MF_BYPOSITION) & MF_SEPARATOR;
            if (!line && !std::wcschr(text, L'&')) full = false;
        }
        FreeTextMenu(textMenu);
        expect("the menu of the Applications key has its commands", full ? u"yes" : u"no", u"yes");
        HMENU sub = LanguageSubMenu();
        expect("Select language submenu", sub && GetMenuItemCount(sub) == kLangCount + 1 ? u"yes" : u"no", u"yes");
    }
    {
        int hi = -1, gu = -1;
        for (int i = 0; i < kLangCount; ++i) {
            if (std::wstring(kLangs[i].id) == L"HI") hi = i;
            if (std::wstring(kLangs[i].id) == L"GU") gu = i;
        }
        g_slotSet = 0;
        OnCommand(IDM_SLOT_FIRST + 2);
        expect("Alt+3 is Hindi", U(LangLabel(g_lang)), U(LangLabel(hi)));
        OnCommand(IDM_SLOT_FIRST + 9);
        expect("Alt+0 is English", U(LangLabel(g_lang)), u"English");
        OnCommand(IDM_LANG_PAGE);
        OnCommand(IDM_SLOT_FIRST + 0);
        expect("Alt+Minus, then Alt+1 is Gujarati", U(LangLabel(g_lang)), U(LangLabel(gu)));
        OnCommand(IDM_SLOT_FIRST + 6);  // no language on set 2's Alt+7: nothing changes
        expect("an Alt+number key with no language", U(LangLabel(g_lang)), U(LangLabel(gu)));
        OnCommand(IDM_LANG_PAGE);
        expect("Alt+Minus again is set 1", g_slotSet == 0 ? u"yes" : u"no", u"yes");
        int row[kSlots];
        std::copy(g_set.slots[0], g_set.slots[0] + kSlots, row);
        expect("Alt keys saved as text", U(SlotsToString(g_set.slots[0])), u"KN,SA,HI,MR,KOK,TE,TA,ML,PA,EN");
        SlotsFromString(L"TA,-,EN", row);
        expect("Alt keys read from text", U(SlotsToString(row)), u"TA,-,EN,-,-,-,-,-,-,-");

        // Kruti Dev text with Hindi on: Ctrl+Shift+U picks Kruti Dev; Undo takes it back
        SetAllText(u"fdlku");
        SetLanguage(hi, false);
        OnCommand(IDM_CONV_LEGACY);
        expect("Kruti Dev to Unicode (font of the language)", GetAllText(false), u"किसान");
        SendMessageW(g_edit, EM_UNDO, 0, 0);
        expect("Undo of the Kruti Dev conversion", GetAllText(false), u"fdlku");
    }

    // Nudi / Baraha conversion of the whole text, then Undo
    SetAllText(u"ªÀµÀð");
    TransformSelection([](const std::u16string& t) { return sulekhani::editor::KannadaLegacyToUnicode(t); }, L"Converted");
    expect("Nudi to Unicode", GetAllText(false), u"ವರ್ಷ");
    SendMessageW(g_edit, EM_UNDO, 0, 0);
    expect("Undo of the conversion", GetAllText(false), u"ªÀµÀð");

    // Replace all, then one Undo
    SetAllText(u"\u0C95 b \u0C95");
    lstrcpynW(g_findWhat, L"\u0C95", 256);
    lstrcpynW(g_replaceWith, L"\u0C96\u0CBE", 256);
    g_fr.Flags = FR_DOWN;
    ReplaceAll();
    expect("Replace all", GetAllText(false), u"\u0C96\u0CBE b \u0C96\u0CBE");
    SendMessageW(g_edit, EM_UNDO, 0, 0);
    expect("Undo of replace all", GetAllText(false), u"\u0C95 b \u0C95");
    SetAllText(u"a b a");
    lstrcpynW(g_findWhat, L"a", 256);
    lstrcpynW(g_replaceWith, L"\u0C95", 256);
    ReplaceAll();
    expect("Replace all, English to Kannada", GetAllText(false), u"\u0C95 b \u0C95");
    SendMessageW(g_edit, EM_UNDO, 0, 0);
    expect("Undo of replace all, English to Kannada", GetAllText(false), u"a b a");
    g_findWhat[0] = g_replaceWith[0] = 0;

    // saving: UTF-8, CR LF line ends
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    std::wstring file = std::wstring(tmp) + L"sulekhanee_editor_selftest.txt";
    SetAllText(u"ಕನ್ನಡ\rline");
    bool saved = WriteDocument(file, Encoding::Utf8);
    std::string bytes;
    ReadAll(file, &bytes);
    DeleteFileW(file.c_str());
    expect("save UTF-8", saved ? sulekhani::editor::FromUtf8Lenient(bytes) : u"(not saved)", u"ಕನ್ನಡ\r\nline");

    log += "editor selftest: " + std::to_string(pass) + " passed, " + std::to_string(fail) + " failed\r\n";
    WriteAll(out, log);
    return fail == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Main window

// What only this window knows, written when it closes.
void SaveSession() {
    SaveInt(L"LastLanguage", g_set.lastLang);
    SaveInt(L"LastIndianLanguage", g_set.lastIndian);
    SaveInt(L"Left", g_set.place.left);
    SaveInt(L"Top", g_set.place.top);
    SaveInt(L"Width", g_set.place.right);
    SaveInt(L"Height", g_set.place.bottom);
    SaveInt(L"Maximized", g_set.maximized);
}

// Settings another editor window may have changed, read again when this one comes to the
// front (D35).
void ReloadSharedSettings() {
    if (g_selfTest) return;
    Settings n = LoadSettings();
    bool keys = n.toggleKey != g_set.toggleKey;
    bool ime = n.englishWindows != g_set.englishWindows;
    g_set.startLang = n.startLang;
    g_set.toggleKey = n.toggleKey;
    g_set.englishWindows = n.englishWindows;
    g_set.newEncoding = n.newEncoding;
    g_set.announce = n.announce;
    g_set.speech = n.speech;
    g_set.legacyFont = n.legacyFont;
    std::copy(&n.slots[0][0], &n.slots[0][0] + kSlotSets * kSlots, &g_set.slots[0][0]);
    if (n.recent != g_set.recent) {
        g_set.recent = n.recent;
        BuildRecentMenu();
    }
    if (keys) {
        BuildAccelerators();
        UpdateToggleMenuText();
    }
    if (ime) ApplyImeAll();
    UpdateLanguageMenuText();
}

void RememberPlacement() {
    WINDOWPLACEMENT wp = {};
    wp.length = sizeof(wp);
    if (!GetWindowPlacement(g_main, &wp)) return;
    RECT r = wp.rcNormalPosition;
    g_set.place = {r.left, r.top, r.right - r.left, r.bottom - r.top};
    g_set.maximized = wp.showCmd == SW_SHOWMAXIMIZED;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_findMsg && g_findMsg) {
        OnFindMessage(reinterpret_cast<FINDREPLACEW*>(lp));
        return 0;
    }
    switch (msg) {
        case WM_CREATE: {
            g_main = hwnd;
            g_edit = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                                     WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_WANTRETURN |
                                         ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL | ES_SAVESEL,
                                     0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(1), g_inst, nullptr);
            if (!g_edit) return -1;
            SetWindowSubclass(g_edit, EditProc, 1, 0);
            SendMessageW(g_edit, EM_SETTEXTMODE, TM_PLAINTEXT | TM_MULTILEVELUNDO | TM_MULTICODEPAGE, 0);
            SendMessageW(g_edit, EM_EXLIMITTEXT, 0, 0x7FFFFFFE);
            SendMessageW(g_edit, EM_SETUNDOLIMIT, 1000, 0);
            SendMessageW(g_edit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_DROPFILES);
            SendMessageW(g_edit, EM_AUTOURLDETECT, FALSE, 0);
            DragAcceptFiles(g_edit, TRUE);
            ApplyFont();
            ApplyZoom();
            ApplyWrap();
            g_status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | SBARS_SIZEGRIP | (g_set.statusBar ? WS_VISIBLE : 0),
                                       0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(2), g_inst, nullptr);
            BuildLanguageMenu();
            BuildRecentMenu();
            UpdateToggleMenuText();
            return 0;
        }
        case WM_SIZE:
            Layout();
            return 0;
        case WM_SETFOCUS:
            SetFocus(g_edit);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wp) != WA_INACTIVE) {
                ReloadSharedSettings();
                if (g_lang >= 0 && g_engines[g_lang]) LoadKeys(g_lang, false);  // the key file may have been saved elsewhere
                g_lastHwnd = nullptr;
                g_eatAltUp = false;
            }
            break;
        case WM_INITMENUPOPUP:
            CheckMenus(GetMenu(hwnd));
            return 0;
        case WM_COMMAND:
            if (reinterpret_cast<HWND>(lp) == g_edit) {
                // the title changes only when the * appears (screen readers may read title changes)
                if (HIWORD(wp) == EN_CHANGE && Modified() != g_titleModified) UpdateTitle();
                return 0;
            }
            OnCommand(LOWORD(wp));
            return 0;
        case WM_NOTIFY: {
            NMHDR* h = reinterpret_cast<NMHDR*>(lp);
            if (h->hwndFrom == g_edit && h->code == EN_SELCHANGE) {
                UpdateStatusPos();
                return 0;
            }
            if (h->hwndFrom == g_edit && h->code == EN_DROPFILES) {
                ENDROPFILES* d = reinterpret_cast<ENDROPFILES*>(lp);
                wchar_t file[MAX_PATH * 4] = {};
                if (DragQueryFileW(static_cast<HDROP>(d->hDrop), 0, file, MAX_PATH * 4) && ConfirmDiscard()) OpenPath(file);
                return 0;  // opened here; the control itself must not insert the file
            }
            break;
        }
        case WM_CLOSE:
            if (!ConfirmDiscard()) return 0;
            RememberPlacement();
            g_set.lastLang = g_lang;
            SaveSession();
            DestroyWindow(hwnd);
            return 0;
        case WM_DROPFILES: {
            wchar_t file[MAX_PATH * 4] = {};
            if (DragQueryFileW(reinterpret_cast<HDROP>(wp), 0, file, MAX_PATH * 4) && ConfirmDiscard()) OpenPath(file);
            DragFinish(reinterpret_cast<HDROP>(wp));
            return 0;
        }
        case WM_QUERYENDSESSION:
            return ConfirmDiscard() ? TRUE : FALSE;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool InOurWindows(HWND h) {
    for (; h; h = GetParent(h))
        if (h == g_main || (g_find && h == g_find)) return true;
    return false;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    g_inst = inst;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);  // JAWS speech (FSAPI) is a COM object
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring selfTestOut;
    if (argv && argc > 2 && lstrcmpW(argv[1], L"--selftest") == 0) {
        g_selfTest = g_noSave = true;
        selfTestOut = argv[2];
    }
    if (!g_selfTest) g_set = LoadSettings();
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    if (!LoadLibraryW(L"Msftedit.dll")) {
        MessageBoxW(nullptr, L"Windows' RichEdit control (Msftedit.dll) is missing.", kAppName, MB_ICONERROR);
        return 1;
    }
    g_findMsg = RegisterWindowMessageW(FINDMSGSTRINGW);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszMenuName = MAKEINTRESOURCEW(IDM_MAIN);
    wc.lpszClassName = kWndClass;
    RegisterClassExW(&wc);

    int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = CW_USEDEFAULT, h = CW_USEDEFAULT;
    if (g_set.place.right > 200 && g_set.place.bottom > 150) {
        RECT r = {g_set.place.left, g_set.place.top, g_set.place.left + g_set.place.right,
                  g_set.place.top + g_set.place.bottom};
        if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) {  // still on a screen
            x = r.left;
            y = r.top;
            w = g_set.place.right;
            h = g_set.place.bottom;
        }
    }
    // A normal top-level window with a taskbar button: it is never owned by, hidden by
    // or disabled by another program's windows, and Alt+Tab always reaches it.
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_ACCEPTFILES, kWndClass, kAppName, WS_OVERLAPPEDWINDOW, x, y, w, h,
                                nullptr, nullptr, inst, nullptr);
    if (!hwnd) return 1;
    BuildAccelerators();

    int lang = g_set.startLang == -2 ? g_set.lastLang : g_set.startLang;
    g_encoding = static_cast<Encoding>(g_set.newEncoding);

    if (g_selfTest) {
        int r = RunSelfTest(selfTestOut);
        DestroyWindow(hwnd);
        if (argv) LocalFree(argv);
        return r;
    }
    bool opened = false;
    if (argv && argc > 1) opened = OpenPath(argv[1]);
    if (argv) LocalFree(argv);
    if (!opened) {
        SetDocument(u"", L"", g_encoding);
    }
    SetLanguage(lang, false);
    ShowWindow(hwnd, g_set.maximized ? SW_SHOWMAXIMIZED : show);
    UpdateWindow(hwnd);
    ApplyOnTop();
    Layout();
    UpdateStatus();
    SetFocus(g_edit);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (InOurWindows(m.hwnd) && (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) &&
            TranslateAcceleratorW(g_main, g_accel, &m))
            continue;
        if (HandleTypingKey(m)) continue;
        if (g_find && IsDialogMessageW(g_find, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (g_accel) DestroyAcceleratorTable(g_accel);
    return static_cast<int>(m.wParam);
}
