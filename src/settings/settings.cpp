// Sulekhanee Settings: language list, switching hotkeys, per-app keyboards,
// default keyboard and the screen-reader output mode (D12).
// Windows' language settings are changed through the documented PowerShell
// cmdlets (International module); the hotkeys through HKCU\Keyboard Layout\Toggle.
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <wincrypt.h>

#include <string>
#include <vector>

#include "mykeys.h"
#include "resource.h"
#include "settings_languages.h"

namespace {

const wchar_t kPrefsKey[] = L"Software\\Sulekhanee\\NativeKeyboard";

// Hotkey registry values: 1 Alt+Shift, 2 Ctrl+Shift, 3 not assigned, 4 grave accent.
const wchar_t* const kHotkeyNames[] = {L"Left Alt + Shift", L"Ctrl + Shift", L"Grave accent ( ` )", L"Not assigned"};
const wchar_t* const kHotkeyValues[] = {L"1", L"2", L"4", L"3"};
const wchar_t* const kModeNames[] = {L"Automatic (recommended)", L"Plain text (TSF)", L"Composition, as IMEs do",
                                     L"Character messages (WM_CHAR)"};

struct State {
    bool installed[kLangCount] = {};
    bool inList[kLangCount] = {};
    bool perApp = false;
    std::wstring defaultTip;  // empty = Windows decides
    int langHotkey = 0;       // index into kHotkeyValues
    int layoutHotkey = 1;
    DWORD mode = 0;
    bool stray = false;       // D36: a Sulekhanee language also has the bare layout or US
};

State g_loaded;

// D36: shown when a Sulekhanee language also has the bare layout or US
const wchar_t kStrayText[] =
    L"A language in your list has an extra keyboard that types only vowel signs or English letters, "
    L"so Alt+Shift sometimes chooses it. Press OK or Apply to remove it.";

// Reading and saving run PowerShell, which takes seconds; both run on a worker thread so the
// window keeps responding (screen readers, Alt+Tab) while Windows works.
const UINT WM_APP_LOADED = WM_APP + 1;   // lParam: State* (new), the result of LoadState
const UINT WM_APP_SAVED = WM_APP + 2;    // lParam: SaveJob* (new)
const UINT WM_APP_NOTICE = WM_APP + 3;   // show the message that waited for the window to be active

bool g_loading = false;
bool g_saving = false;
State g_pending;                         // what is being saved
bool g_closeAfterSave = false;           // OK (close) or Apply (stay open)
std::wstring g_noticeText;               // a message that waits until the window is active again
UINT g_noticeType = 0;

bool EqualsNoCase(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}

std::wstring Base64Utf16(const std::wstring& s) {
    const BYTE* data = reinterpret_cast<const BYTE*>(s.data());
    DWORD len = static_cast<DWORD>(s.size() * sizeof(wchar_t)), cch = 0;
    CryptBinaryToStringW(data, len, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &cch);
    std::wstring out(cch, L'\0');
    CryptBinaryToStringW(data, len, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &out[0], &cch);
    out.resize(cch);
    return out;
}

// PowerShell writes to a pipe in the OEM code page.
std::wstring FromOem(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_OEMCP, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n > 0 ? n : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_OEMCP, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

// Text inside a single-quoted PowerShell string ('' stands for ').
std::wstring PsQuote(const std::wstring& s) {
    std::wstring out;
    for (wchar_t c : s) {
        out += c;
        if (c == L'\'') out += L'\'';
    }
    return out;
}

// Runs a PowerShell script without a window; returns its exit code (-1 on failure).
int RunPowerShell(const std::wstring& script, std::string* output) {
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring(sys) +
                       L"\\WindowsPowerShell\\v1.0\\powershell.exe\" -NoProfile -NonInteractive "
                       L"-ExecutionPolicy Bypass -EncodedCommand " + Base64Utf16(script);
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi = {};
    BOOL ok = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(wr);
    if (!ok) {
        CloseHandle(rd);
        return -1;
    }
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(rd, buf, sizeof buf, &n, nullptr) && n) {
        if (output) output->append(buf, n);
    }
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(rd);
    return static_cast<int>(code);
}

// The folder of this program (no trailing backslash).
std::wstring ProgramDir() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path);
    return dir.substr(0, dir.find_last_of(L'\\'));
}

std::wstring ReadString(HKEY root, const wchar_t* path, const wchar_t* name) {
    wchar_t buf[512] = {};
    DWORD cb = sizeof(buf), type = 0;
    if (RegGetValueW(root, path, name, RRF_RT_REG_SZ, &type, buf, &cb) != ERROR_SUCCESS) return L"";
    return buf;
}

int HotkeyIndex(const std::wstring& v, int fallback) {
    for (int i = 0; i < 4; ++i)
        if (v == kHotkeyValues[i]) return i;
    return fallback;
}

// D36: "repair,tag,tip,klid;..." for every installed keyboard, for langlist.ps1
std::wstring RepairList(const State& s) {
    std::wstring out;
    for (int i = 0; i < kLangCount; ++i) {
        if (!s.installed[i]) continue;
        if (!out.empty()) out += L';';
        out += std::wstring(L"repair,") + kLangs[i].tag + L"," + kLangs[i].tip + L"," + kLangs[i].klid;
    }
    return out;
}

// langlist.ps1 next to this program, as a PowerShell command, or empty when it is missing
std::wstring LangListCall(const wchar_t* action, const State& s) {
    std::wstring changes = RepairList(s);
    std::wstring ps1 = ProgramDir() + L"\\langlist.ps1";
    if (changes.empty() || GetFileAttributesW(ps1.c_str()) == INVALID_FILE_ATTRIBUTES) return L"";
    return L"& '" + PsQuote(ps1) + L"' -Action " + action + L" -Changes '" + PsQuote(changes) + L"'\n";
}

State LoadState() {
    State s;
    for (int i = 0; i < kLangCount; ++i) {
        // the profile itself: TSF's unregister leaves an empty TIP key behind.
        // tip = "044B:{clsid}{profile}"
        const std::wstring tip = kLangs[i].tip;
        std::wstring key = std::wstring(L"SOFTWARE\\Microsoft\\CTF\\TIP\\") + kLangs[i].clsid +
                           L"\\LanguageProfile\\0x0000" + tip.substr(0, 4) + L"\\" + tip.substr(5 + 38);
        HKEY k = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS) {
            s.installed[i] = true;
            RegCloseKey(k);
        }
    }
    std::string out;
    RunPowerShell(
        L"$l = Get-WinUserLanguageList; for ($i = 0; $i -lt $l.Count; $i++) { foreach ($t in $l[$i].InputMethodTips) "
        L"{ 'TIP=' + $t } }; 'LEGACY=' + (Get-WinLanguageBarOption).IsLegacySwitchMode\n" +
            LangListCall(L"check", s),   // D36: STRAY= lines
        &out);
    size_t pos = 0;
    while (pos < out.size()) {
        size_t end = out.find('\n', pos);
        if (end == std::string::npos) end = out.size();
        std::string line = out.substr(pos, end - pos);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        pos = end + 1;
        if (line.rfind("TIP=", 0) == 0) {
            std::wstring tip(line.begin() + 4, line.end());
            for (int i = 0; i < kLangCount; ++i)
                if (EqualsNoCase(tip, kLangs[i].tip)) s.inList[i] = true;
        } else if (line.rfind("STRAY=", 0) == 0) {
            s.stray = true;
        } else if (line.rfind("LEGACY=", 0) == 0) {
            s.perApp = line.substr(7) == "True";
        }
    }
    s.defaultTip = ReadString(HKEY_CURRENT_USER, L"Control Panel\\International\\User Profile", L"InputMethodOverride");
    s.langHotkey = HotkeyIndex(ReadString(HKEY_CURRENT_USER, L"Keyboard Layout\\Toggle", L"Language Hotkey"), 0);
    s.layoutHotkey = HotkeyIndex(ReadString(HKEY_CURRENT_USER, L"Keyboard Layout\\Toggle", L"Layout Hotkey"), 1);
    DWORD v = 0, cb = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, kPrefsKey, L"OutputMode", RRF_RT_REG_DWORD, nullptr, &v, &cb) == ERROR_SUCCESS &&
        v <= 3)
        s.mode = v;
    return s;
}

void FillDialog(HWND dlg, const State& s) {
    for (int i = 0; i < kLangCount; ++i) {
        HWND cb = GetDlgItem(dlg, IDC_LANG_FIRST + i);
        std::wstring text = std::wstring(kLangs[i].english) + L" - " + kLangs[i].name;
        if (!s.installed[i]) text += L" (not installed)";
        SetWindowTextW(cb, text.c_str());
        EnableWindow(cb, s.installed[i]);
        CheckDlgButton(dlg, IDC_LANG_FIRST + i, s.inList[i] ? BST_CHECKED : BST_UNCHECKED);
    }
    for (int id : {IDC_HOTKEY, IDC_LAYOUTKEY}) {
        HWND c = GetDlgItem(dlg, id);
        SendMessageW(c, CB_RESETCONTENT, 0, 0);
        for (const wchar_t* n : kHotkeyNames) SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
    }
    SendDlgItemMessageW(dlg, IDC_HOTKEY, CB_SETCURSEL, s.langHotkey, 0);
    SendDlgItemMessageW(dlg, IDC_LAYOUTKEY, CB_SETCURSEL, s.layoutHotkey, 0);
    CheckDlgButton(dlg, IDC_PERAPP, s.perApp ? BST_CHECKED : BST_UNCHECKED);

    HWND def = GetDlgItem(dlg, IDC_DEFAULT);
    SendMessageW(def, CB_RESETCONTENT, 0, 0);
    SendMessageW(def, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Windows decides (first in the list)"));
    SendMessageW(def, CB_SETITEMDATA, 0, static_cast<LPARAM>(-1));
    int sel = 0;
    for (int i = 0; i < kLangCount; ++i) {
        if (!s.installed[i]) continue;
        std::wstring text = std::wstring(kLangs[i].english) + L" - " + kLangs[i].name;
        LRESULT idx = SendMessageW(def, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
        SendMessageW(def, CB_SETITEMDATA, idx, i);
        if (EqualsNoCase(s.defaultTip, kLangs[i].tip)) sel = static_cast<int>(idx);
    }
    SendMessageW(def, CB_SETCURSEL, sel, 0);

    HWND mode = GetDlgItem(dlg, IDC_MODE);
    SendMessageW(mode, CB_RESETCONTENT, 0, 0);
    for (const wchar_t* n : kModeNames) SendMessageW(mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
    SendMessageW(mode, CB_SETCURSEL, s.mode, 0);
}

State ReadDialog(HWND dlg) {
    State s = g_loaded;
    for (int i = 0; i < kLangCount; ++i)
        s.inList[i] = s.installed[i] && IsDlgButtonChecked(dlg, IDC_LANG_FIRST + i) == BST_CHECKED;
    s.langHotkey = static_cast<int>(SendDlgItemMessageW(dlg, IDC_HOTKEY, CB_GETCURSEL, 0, 0));
    s.layoutHotkey = static_cast<int>(SendDlgItemMessageW(dlg, IDC_LAYOUTKEY, CB_GETCURSEL, 0, 0));
    s.perApp = IsDlgButtonChecked(dlg, IDC_PERAPP) == BST_CHECKED;
    LRESULT d = SendDlgItemMessageW(dlg, IDC_DEFAULT, CB_GETCURSEL, 0, 0);
    LRESULT li = SendDlgItemMessageW(dlg, IDC_DEFAULT, CB_GETITEMDATA, d, 0);
    s.defaultTip = (li >= 0 && li < kLangCount) ? kLangs[li].tip : L"";
    s.mode = static_cast<DWORD>(SendDlgItemMessageW(dlg, IDC_MODE, CB_GETCURSEL, 0, 0));
    return s;
}

// Saves what is quick (registry) and puts the PowerShell part, if any, in *script.
// Returns an error message, or empty on success.
std::wstring Apply(const State& s, std::wstring* script) {
    script->clear();
    if (s.langHotkey == s.layoutHotkey && s.langHotkey != 3)
        return L"The two switching keys must be different.";

    // Screen-reader output mode (read by the keyboard when an app starts using it)
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kPrefsKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(k, L"OutputMode", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&s.mode), sizeof(s.mode));
        RegCloseKey(k);
    }

    // Switching hotkeys
    if (s.langHotkey != g_loaded.langHotkey || s.layoutHotkey != g_loaded.layoutHotkey) {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Keyboard Layout\\Toggle", 0, nullptr, 0, KEY_WRITE, nullptr, &k,
                            nullptr) == ERROR_SUCCESS) {
            auto set = [&](const wchar_t* name, const wchar_t* v) {
                RegSetValueExW(k, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(v),
                               static_cast<DWORD>((lstrlenW(v) + 1) * sizeof(wchar_t)));
            };
            set(L"Language Hotkey", kHotkeyValues[s.langHotkey]);
            set(L"Hotkey", kHotkeyValues[s.langHotkey]);
            set(L"Layout Hotkey", kHotkeyValues[s.layoutHotkey]);
            RegCloseKey(k);
            SystemParametersInfoW(SPI_SETLANGTOGGLE, 0, nullptr, SPIF_SENDCHANGE);
        }
    }

    // Language list, per-app switching and default keyboard (one PowerShell run)
    std::wstring ps = L"$ErrorActionPreference = 'Stop'\n";
    bool listChanged = false;
    for (int i = 0; i < kLangCount; ++i) {
        if (!s.installed[i] || s.inList[i] == g_loaded.inList[i]) continue;
        listChanged = true;
        std::wstring base = kLangs[i].tag;
        base = base.substr(0, base.find(L'-'));
        ps += std::wstring(L"$todo += ,@('") + (s.inList[i] ? L"add" : L"remove") + L"','" + kLangs[i].tag + L"','" +
              base + L"','" + kLangs[i].tip + L"','" + kLangs[i].klid + L"')\n";
    }
    if (listChanged) {
        ps += L"$list = Get-WinUserLanguageList\n"
              L"foreach ($t in $todo) {\n"
              L"  $i = -1; for ($j = 0; $j -lt $list.Count; $j++) { $g = $list[$j].LanguageTag;"
              L" if ($g -eq $t[2] -or $g.StartsWith($t[2] + '-')) { $i = $j; break } }\n"
              L"  if ($t[0] -eq 'add') {\n"
              L"    if ($i -lt 0) { $list.Add($t[1]); for ($j = 0; $j -lt $list.Count; $j++) { $g = $list[$j].LanguageTag;"
              L" if ($g -eq $t[2] -or $g.StartsWith($t[2] + '-')) { $i = $j } }; $list[$i].InputMethodTips.Clear() }\n"
              L"    if (-not $list[$i].InputMethodTips.Contains($t[3])) { $list[$i].InputMethodTips.Insert(0, $t[3]) }\n"
              L"  } elseif ($i -ge 0) {\n"
              L"    [void]$list[$i].InputMethodTips.Remove($t[3])\n"
              L"    if ($list[$i].InputMethodTips.Count -eq 0) { $list.RemoveAt($i) }\n"
              L"  }\n"
              L"}\n"
              L"Set-WinUserLanguageList $list -Force -WarningAction SilentlyContinue\n"
              // D22: the base layout stays Windows' placeholder (00000409); 2.5 set the
              // Sulekhanee layout there, which made Windows list it as a second keyboard
              L"$sk = 'HKCU:\\Keyboard Layout\\Substitutes'\n"
              L"if (Test-Path $sk) { foreach ($t in $todo) {\n"
              L"  $n = ('0000' + $t[3].Substring(0, 4)).ToLower()\n"
              L"  if ((Get-ItemProperty $sk -Name $n -ErrorAction SilentlyContinue).$n -eq $t[4]) {"
              L" Set-ItemProperty $sk -Name $n -Value '00000409' }\n"
              L"} }\n";
        // D25: an added Sulekhanee keyboard becomes its language's default (Alt+Shift),
        // also when the language already has another keyboard (InScript...)
        ps += L"$cs = '" + PsQuote(ProgramDir()) + L"\\tsfdefault.cs'\n"
              L"if (Test-Path $cs) { try { Add-Type -Path $cs\n"
              L"  foreach ($t in $todo) { if ($t[0] -eq 'add' -and $t[3] -match "
              L"'^([0-9A-Fa-f]{4}):(\\{[0-9A-Fa-f-]{36}\\})(\\{[0-9A-Fa-f-]{36}\\})$') {\n"
              L"    [void][Sulekhanee.TsfDefault]::Set([Convert]::ToUInt16($Matches[1], 16), [Guid]$Matches[2], [Guid]$Matches[3]) } }\n"
              L"} catch { } }\n";
    }
    if (s.perApp != g_loaded.perApp)
        ps += std::wstring(L"$o = Get-WinLanguageBarOption; Set-WinLanguageBarOption -UseLegacySwitchMode:$") +
              (s.perApp ? L"true" : L"false") + L" -UseLegacyLanguageBar:$o.IsLegacyLanguageBar\n";
    if (!EqualsNoCase(s.defaultTip, g_loaded.defaultTip)) {
        if (s.defaultTip.empty())
            ps += L"Remove-ItemProperty 'HKCU:\\Control Panel\\International\\User Profile' -Name InputMethodOverride"
                  L" -ErrorAction SilentlyContinue\n";
        else
            ps += L"Set-WinDefaultInputMethodOverride -InputTip '" + s.defaultTip + L"'\n";
    }
    // D36: remove the bare Sulekhanee layout and US from Sulekhanee languages (Alt+Shift
    // picked them when they were used last), after a list change or when some were found
    const bool repair = listChanged || g_loaded.stray;
    if (repair) ps += LangListCall(L"repair", s);
    if (repair || s.perApp != g_loaded.perApp || !EqualsNoCase(s.defaultTip, g_loaded.defaultTip)) *script = ps;
    return L"";
}

struct SaveJob {
    HWND dlg;
    std::wstring script;
    std::string out;
    int code = -1;
};

DWORD WINAPI SaveThread(LPVOID p) {
    SaveJob* job = static_cast<SaveJob*>(p);
    job->code = RunPowerShell(job->script, &job->out);
    if (!PostMessageW(job->dlg, WM_APP_SAVED, 0, reinterpret_cast<LPARAM>(job))) delete job;
    return 0;
}

DWORD WINAPI LoadThread(LPVOID p) {
    HWND dlg = static_cast<HWND>(p);
    State* s = new State(LoadState());
    if (!PostMessageW(dlg, WM_APP_LOADED, 0, reinterpret_cast<LPARAM>(s))) delete s;
    return 0;
}

// OK, Apply and Edit layout wait while settings are read or saved. Focus never stays on a
// disabled button (a screen reader would then say nothing); it moves to Cancel.
void SetBusy(HWND dlg, bool busy) {
    HWND focus = GetFocus();
    for (int id : {IDOK, IDC_APPLY, IDC_MYKEYS}) {
        HWND c = GetDlgItem(dlg, id);
        if (busy && c == focus) SendMessageW(dlg, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(dlg, IDCANCEL)), TRUE);
        EnableWindow(c, !busy);
    }
}

// A message box shown while the window is in the background can stay hidden behind other
// windows and block this one. So it waits until the window is active; the taskbar button flashes.
void Notice(HWND dlg, const std::wstring& text, UINT type) {
    if (GetForegroundWindow() == dlg) {
        MessageBoxW(dlg, text.c_str(), L"Sulekhanee Settings", type);
        return;
    }
    g_noticeText = text;
    g_noticeType = type;
    FLASHWINFO fi = {};
    fi.cbSize = sizeof(fi);
    fi.hwnd = dlg;
    fi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
    FlashWindowEx(&fi);
}

void OpenHelp(HWND dlg) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path);
    dir = dir.substr(0, dir.find_last_of(L'\\'));
    std::wstring manual = dir + L"\\USER_MANUAL.html";
    if (reinterpret_cast<INT_PTR>(ShellExecuteW(dlg, L"open", manual.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
        MessageBoxW(dlg, L"The user manual (USER_MANUAL.html) was not found next to this program.",
                    L"Sulekhanee Settings", MB_ICONINFORMATION);
}

void Saved(HWND dlg) {
    g_loaded = g_pending;
    g_loaded.stray = false;  // D36: the repair ran with the save
    SetDlgItemTextW(dlg, IDC_STATUS, L"Saved. Apps that are already open use the new output mode after a restart.");
    if (g_closeAfterSave)
        EndDialog(dlg, IDOK);
    else
        Notice(dlg, L"Settings saved.", MB_ICONINFORMATION);
}

// Starts saving; OK closes the window when saving has worked.
void Save(HWND dlg, bool close) {
    if (g_loading || g_saving) return;
    State s = ReadDialog(dlg);
    std::wstring script;
    std::wstring err = Apply(s, &script);
    if (!err.empty()) {
        SetDlgItemTextW(dlg, IDC_STATUS, L"");
        MessageBoxW(dlg, err.c_str(), L"Sulekhanee Settings", MB_ICONWARNING);
        return;
    }
    g_pending = s;
    g_closeAfterSave = close;
    if (script.empty()) {
        Saved(dlg);
        return;
    }
    SaveJob* job = new SaveJob;
    job->dlg = dlg;
    job->script = script;
    HANDLE t = CreateThread(nullptr, 0, SaveThread, job, 0, nullptr);
    if (!t) {
        delete job;
        MessageBoxW(dlg, L"Could not start saving the language settings.", L"Sulekhanee Settings", MB_ICONWARNING);
        return;
    }
    CloseHandle(t);
    g_saving = true;
    SetBusy(dlg, true);
    SetDlgItemTextW(dlg, IDC_STATUS, L"Saving language settings...");
}

INT_PTR CALLBACK DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        std::wstring title = L"Sulekhanee Native Keyboard Settings ";
        title += kVersion;
        SetWindowTextW(dlg, title.c_str());
        SetDlgItemTextW(dlg, IDC_STATUS, L"Reading the current settings...");
        HANDLE t = CreateThread(nullptr, 0, LoadThread, dlg, 0, nullptr);
        if (t) {
            CloseHandle(t);
            g_loading = true;
            SetBusy(dlg, true);
        } else {
            g_loaded = LoadState();
            FillDialog(dlg, g_loaded);
            SetDlgItemTextW(dlg, IDC_STATUS, g_loaded.stray ? kStrayText : L"");
        }
        return TRUE;
    }
    case WM_APP_LOADED: {
        State* s = reinterpret_cast<State*>(lp);
        g_loaded = *s;
        delete s;
        g_loading = false;
        FillDialog(dlg, g_loaded);
        SetBusy(dlg, false);
        SetDlgItemTextW(dlg, IDC_STATUS, g_loaded.stray ? kStrayText : L"");
        if (g_loaded.stray) Notice(dlg, kStrayText, MB_ICONINFORMATION);  // screen readers say it
        return TRUE;
    }
    case WM_APP_SAVED: {
        SaveJob* job = reinterpret_cast<SaveJob*>(lp);
        int code = job->code;
        std::wstring out = FromOem(job->out);
        delete job;
        g_saving = false;
        SetBusy(dlg, false);
        if (code != 0) {
            SetDlgItemTextW(dlg, IDC_STATUS, L"");
            Notice(dlg, L"Windows did not accept the language settings:\n" + out.substr(0, 400), MB_ICONWARNING);
        } else {
            Saved(dlg);
        }
        return TRUE;
    }
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && !g_noticeText.empty()) PostMessageW(dlg, WM_APP_NOTICE, 0, 0);
        break;
    case WM_APP_NOTICE:
        if (!g_noticeText.empty()) {
            std::wstring text = g_noticeText;
            g_noticeText.clear();
            MessageBoxW(dlg, text.c_str(), L"Sulekhanee Settings", g_noticeType);
        }
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDOK:
            Save(dlg, true);
            return TRUE;
        case IDC_APPLY:
            Save(dlg, false);
            return TRUE;
        case IDC_HELPBTN:
            OpenHelp(dlg);
            return TRUE;
        case IDC_MYKEYS:
            if (!g_loading && !g_saving) ShowMyKeys(dlg, g_loaded.installed);  // D21
            return TRUE;
        case IDCANCEL:
            // closing while Windows is still saving would leave it half done without telling
            if (g_saving) {
                SetDlgItemTextW(dlg, IDC_STATUS, L"Saving language settings... Please wait, the window closes or shows the result when Windows is done.");
                return TRUE;
            }
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);
    DialogBoxParamW(inst, MAKEINTRESOURCEW(IDD_SETTINGS), nullptr, DlgProc, 0);
    return 0;
}
