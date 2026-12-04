// "My keys" editor (D21): change what a key types, per language, without
// rebuilding anything. Writes %APPDATA%\Sulekhanee\keys_<id>.txt (format in
// src/engine/customkeys.h); the keyboard reads it when a window gets the focus.
// Standard controls only (screen readers): combo boxes, edit boxes, buttons.
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <string>
#include <vector>

#include "customkeys.h"
#include "mykeys.h"
#include "resource.h"
#include "settings_languages.h"

using sulekhani::CustomKey;

namespace {

const uint8_t kStates[] = {0, 1, 6, 7};

struct Editor {
    const bool* installed = nullptr;
    std::vector<int> langs;          // indexes into kLangs shown in the combo
    int lang = -1;                   // current language (index into kLangs)
    std::vector<CustomKey> keys;     // my keys of the current language
};
Editor g_ed;

std::wstring W(const std::string& utf8) {
    std::u16string u = sulekhani::FromUtf8(utf8);
    return std::wstring(u.begin(), u.end());
}
std::string Utf8(const std::wstring& w) { return sulekhani::ToUtf8(std::u16string(w.begin(), w.end())); }

std::wstring KeyFile(int lang, bool createDir) {
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    std::wstring dir = std::wstring(appdata) + L"\\Sulekhanee";
    if (createDir) CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\keys_" + kLangs[lang].id + L".txt";
}

bool ReadFileUtf8(const std::wstring& path, std::string* out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    GetFileSizeEx(f, &size);
    if (size.QuadPart > 256 * 1024) {
        CloseHandle(f);
        return false;
    }
    out->assign(static_cast<size_t>(size.QuadPart), '\0');
    DWORD got = 0;
    BOOL ok = out->empty() || ReadFile(f, &(*out)[0], static_cast<DWORD>(out->size()), &got, nullptr);
    CloseHandle(f);
    out->resize(got);
    return ok != FALSE;
}

// Written to a temporary file first, then moved over the old one: the keyboard
// never reads half a file.
bool WriteFileUtf8(const std::wstring& path, const std::string& data) {
    std::wstring tmp = path + L".new";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    BOOL ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &put, nullptr);
    CloseHandle(f);
    if (!ok || put != data.size()) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

const sulekhani::KeyDef* FindKeyDef(const sulekhani::LayoutDef& l, uint8_t sc) {
    for (size_t i = 0; i < l.keyCount; ++i)
        if (l.keys[i].sc == sc) return &l.keys[i];
    return nullptr;
}

// What the key types without my keys, in the file notation.
std::wstring NormalText(int lang, uint8_t sc, uint8_t st) {
    const sulekhani::LayoutDef& l = *kLayoutDefs[lang];
    if (l.extSc == sc && l.extShift == st) {
        std::wstring s = L"Special key: nukta after a consonant " +
                         W(sulekhani::FormatValue(l.nukta ? std::u16string(l.nukta) : std::u16string()));
        for (size_t i = 0; i < l.extCount; ++i)
            s += L"; " + W(sulekhani::FormatValue(l.ext[i].before)) + L" becomes " +
                 W(sulekhani::FormatValue(l.ext[i].after));
        return s;
    }
    if (st <= 1) {
        for (size_t i = 0; i < l.vowelCount; ++i) {
            const sulekhani::VowelDef& v = l.vowels[i];
            if (v.sc == sc && v.shift == st)
                return L"Vowel " + W(sulekhani::FormatValue(v.standalone)) + L", matra " +
                       (v.matra[0] ? W(sulekhani::FormatValue(v.matra)) : std::wstring(L"none"));
        }
    }
    const sulekhani::KeyDef* k = FindKeyDef(l, sc);
    if (!k || !k->out[st] || !k->out[st][0]) return L"nothing";
    return W(sulekhani::FormatValue(k->out[st]));
}

const CustomKey* FindMine(uint8_t sc, uint8_t st) {
    for (const CustomKey& k : g_ed.keys)
        if (k.sc == sc && k.state == st) return &k;
    return nullptr;
}

std::wstring MineText(const CustomKey& k) {
    std::wstring s = W(sulekhani::FormatValue(k.text));
    if (k.vowel) s = L"Vowel " + s + L", matra " + W(sulekhani::FormatValue(k.matra));
    return s;
}

void SetStatus(HWND dlg, const std::wstring& s) { SetDlgItemTextW(dlg, IDC_MK_STATUS, s.c_str()); }

void LoadLanguage(HWND dlg) {
    g_ed.keys.clear();
    std::string data;
    std::vector<std::string> errors;
    if (ReadFileUtf8(KeyFile(g_ed.lang, false), &data)) g_ed.keys = sulekhani::ParseCustomKeys(data, &errors);
    if (!errors.empty()) {
        std::wstring s = L"Some lines in the layout file are not valid and are ignored: ";
        for (size_t i = 0; i < errors.size() && i < 3; ++i) s += (i ? L"; " : L"") + W(errors[i]);
        SetStatus(dlg, s);
    } else {
        SetStatus(dlg, g_ed.keys.empty() ? L"No keys changed."
                                         : std::to_wstring(g_ed.keys.size()) + L" key(s) changed.");
    }
}

void FillKeys(HWND dlg, int keepSel) {
    HWND c = GetDlgItem(dlg, IDC_MK_KEY);
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < sulekhani::kEditableKeyCount; ++i) {
        for (uint8_t st : kStates) {
            const uint8_t sc = sulekhani::kEditableKeys[i].sc;
            std::wstring item = W(sulekhani::KeyName(sc, st)) + L"  -  ";
            if (const CustomKey* m = FindMine(sc, st)) item += MineText(*m) + L" (changed)";
            else item += NormalText(g_ed.lang, sc, st);
            LRESULT idx = SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
            SendMessageW(c, CB_SETITEMDATA, idx, (sc << 8) | st);
        }
    }
    SendMessageW(c, CB_SETCURSEL, keepSel < 0 ? 0 : keepSel, 0);
}

bool SelectedKey(HWND dlg, uint8_t* sc, uint8_t* st) {
    LRESULT i = SendDlgItemMessageW(dlg, IDC_MK_KEY, CB_GETCURSEL, 0, 0);
    if (i < 0) return false;
    LRESULT d = SendDlgItemMessageW(dlg, IDC_MK_KEY, CB_GETITEMDATA, i, 0);
    *sc = static_cast<uint8_t>(d >> 8);
    *st = static_cast<uint8_t>(d & 0xFF);
    return true;
}

void UpdateMatraEnabled(HWND dlg) {
    const bool vowel = IsDlgButtonChecked(dlg, IDC_MK_VOWEL) == BST_CHECKED;
    EnableWindow(GetDlgItem(dlg, IDC_MK_MATRA), vowel);
    EnableWindow(GetDlgItem(dlg, IDC_MK_MATRA_LABEL), vowel);
}

// Shows the selected key: what it normally types, and my change (or the normal
// letters as a starting point).
void ShowKey(HWND dlg) {
    uint8_t sc = 0, st = 0;
    if (!SelectedKey(dlg, &sc, &st)) return;
    SetDlgItemTextW(dlg, IDC_MK_NORMAL, NormalText(g_ed.lang, sc, st).c_str());
    std::wstring text, matra;
    bool vowel = false;
    if (const CustomKey* m = FindMine(sc, st)) {
        vowel = m->vowel;
        text = m->text.empty() ? L"" : W(sulekhani::FormatValue(m->text));
        matra = m->matra.empty() ? L"" : W(sulekhani::FormatValue(m->matra));
    } else {
        const sulekhani::LayoutDef& l = *kLayoutDefs[g_ed.lang];
        bool found = false;
        if (st <= 1 && !(l.extSc == sc && l.extShift == st)) {
            for (size_t i = 0; i < l.vowelCount && !found; ++i) {
                const sulekhani::VowelDef& v = l.vowels[i];
                if (v.sc == sc && v.shift == st) {
                    vowel = found = true;
                    text = W(sulekhani::FormatValue(v.standalone));
                    matra = v.matra[0] ? W(sulekhani::FormatValue(v.matra)) : L"";
                }
            }
        }
        if (!found) {
            const sulekhani::KeyDef* k = FindKeyDef(l, sc);
            if (k && k->out[st] && k->out[st][0]) text = W(sulekhani::FormatValue(k->out[st]));
        }
    }
    CheckDlgButton(dlg, IDC_MK_VOWEL, vowel ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemTextW(dlg, IDC_MK_TEXT, text.c_str());
    SetDlgItemTextW(dlg, IDC_MK_MATRA, matra.c_str());
    UpdateMatraEnabled(dlg);
}

std::wstring GetText(HWND dlg, int id) {
    int n = GetWindowTextLengthW(GetDlgItem(dlg, id));
    std::wstring s(static_cast<size_t>(n) + 1, L'\0');
    GetDlgItemTextW(dlg, id, &s[0], n + 1);
    s.resize(static_cast<size_t>(n));
    return s;
}

// Empty = nothing. False if the letters cannot be read.
bool ReadValue(HWND dlg, int id, std::u16string* out) {
    std::wstring w = GetText(dlg, id);
    size_t a = w.find_first_not_of(L' ');
    if (a == std::wstring::npos) {
        out->clear();
        return true;
    }
    return sulekhani::ParseValue(Utf8(w), out);
}

bool SaveFile(HWND dlg) {
    std::wstring path = KeyFile(g_ed.lang, true);
    std::string data = sulekhani::FormatCustomKeys(g_ed.keys, Utf8(kLangs[g_ed.lang].english));
    if (path.empty() || !WriteFileUtf8(path, data)) {
        MessageBoxW(dlg, (L"Could not save the file:\n" + path).c_str(), L"Edit layout", MB_ICONWARNING);
        return false;
    }
    return true;
}

void SaveKey(HWND dlg) {
    uint8_t sc = 0, st = 0;
    if (!SelectedKey(dlg, &sc, &st)) return;
    CustomKey k;
    k.sc = sc;
    k.state = st;
    k.vowel = IsDlgButtonChecked(dlg, IDC_MK_VOWEL) == BST_CHECKED;
    if (!ReadValue(dlg, IDC_MK_TEXT, &k.text) || (k.vowel && !ReadValue(dlg, IDC_MK_MATRA, &k.matra))) {
        MessageBoxW(dlg,
                    L"This is not a valid letter. Type a letter, or a code such as U+0CBC.",
                    L"Edit layout", MB_ICONWARNING);
        SetFocus(GetDlgItem(dlg, IDC_MK_TEXT));
        return;
    }
    std::vector<CustomKey> old = g_ed.keys;
    g_ed.keys.erase(std::remove_if(g_ed.keys.begin(), g_ed.keys.end(),
                                   [&](const CustomKey& o) { return o.sc == sc && o.state == st; }),
                    g_ed.keys.end());
    g_ed.keys.push_back(k);
    if (!SaveFile(dlg)) {
        g_ed.keys = old;
        return;
    }
    int sel = static_cast<int>(SendDlgItemMessageW(dlg, IDC_MK_KEY, CB_GETCURSEL, 0, 0));
    FillKeys(dlg, sel);
    SetStatus(dlg, L"Saved. " + W(sulekhani::KeyName(sc, st)) + L": " + MineText(k) + L".");
    SetFocus(GetDlgItem(dlg, IDC_MK_KEY));
}

void ResetKey(HWND dlg) {
    uint8_t sc = 0, st = 0;
    if (!SelectedKey(dlg, &sc, &st)) return;
    if (!FindMine(sc, st)) {
        SetStatus(dlg, W(sulekhani::KeyName(sc, st)) + L" is not changed.");
        return;
    }
    std::vector<CustomKey> old = g_ed.keys;
    g_ed.keys.erase(std::remove_if(g_ed.keys.begin(), g_ed.keys.end(),
                                   [&](const CustomKey& o) { return o.sc == sc && o.state == st; }),
                    g_ed.keys.end());
    if (!SaveFile(dlg)) {
        g_ed.keys = old;
        return;
    }
    int sel = static_cast<int>(SendDlgItemMessageW(dlg, IDC_MK_KEY, CB_GETCURSEL, 0, 0));
    FillKeys(dlg, sel);
    ShowKey(dlg);
    SetStatus(dlg, W(sulekhani::KeyName(sc, st)) + L" is reset.");
    SetFocus(GetDlgItem(dlg, IDC_MK_KEY));
}

void OpenFile(HWND dlg) {
    std::wstring path = KeyFile(g_ed.lang, true);
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES && !SaveFile(dlg)) return;
    if (reinterpret_cast<INT_PTR>(ShellExecuteW(dlg, L"open", L"notepad.exe", (L"\"" + path + L"\"").c_str(), nullptr,
                                                SW_SHOWNORMAL)) <= 32)
        MessageBoxW(dlg, (L"The file is here:\n" + path).c_str(), L"Edit layout", MB_ICONINFORMATION);
    else
        SetStatus(dlg, L"The file is open in Notepad. After saving it, choose the language again.");
}

INT_PTR CALLBACK EditorProc(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    switch (msg) {
    case WM_INITDIALOG: {
        HWND c = GetDlgItem(dlg, IDC_MK_LANG);
        g_ed.langs.clear();
        for (int pass = 0; pass < 2 && g_ed.langs.empty(); ++pass)
            for (int i = 0; i < kLangCount; ++i)
                if (pass == 1 || (g_ed.installed && g_ed.installed[i])) g_ed.langs.push_back(i);
        for (int i : g_ed.langs) {
            std::wstring t = std::wstring(kLangs[i].english) + L" - " + kLangs[i].name;
            SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t.c_str()));
        }
        SendMessageW(c, CB_SETCURSEL, 0, 0);
        g_ed.lang = g_ed.langs[0];
        LoadLanguage(dlg);
        FillKeys(dlg, 0);
        ShowKey(dlg);
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_MK_LANG:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                LRESULT i = SendDlgItemMessageW(dlg, IDC_MK_LANG, CB_GETCURSEL, 0, 0);
                if (i >= 0 && i < static_cast<LRESULT>(g_ed.langs.size())) {
                    g_ed.lang = g_ed.langs[static_cast<size_t>(i)];
                    int sel = static_cast<int>(SendDlgItemMessageW(dlg, IDC_MK_KEY, CB_GETCURSEL, 0, 0));
                    LoadLanguage(dlg);
                    FillKeys(dlg, sel);
                    ShowKey(dlg);
                }
            }
            return TRUE;
        case IDC_MK_KEY:
            if (HIWORD(wp) == CBN_SELCHANGE) ShowKey(dlg);
            return TRUE;
        case IDC_MK_VOWEL:
            UpdateMatraEnabled(dlg);
            return TRUE;
        case IDC_MK_SAVE:
            SaveKey(dlg);
            return TRUE;
        case IDC_MK_RESET:
            ResetKey(dlg);
            return TRUE;
        case IDC_MK_OPENFILE:
            OpenFile(dlg);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

}  // namespace

void ShowMyKeys(HWND parent, const bool* installed) {
    g_ed = Editor();
    g_ed.installed = installed;
    DialogBoxParamW(reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(parent, GWLP_HINSTANCE)),
                    MAKEINTRESOURCEW(IDD_MYKEYS), parent, EditorProc, 0);
}
