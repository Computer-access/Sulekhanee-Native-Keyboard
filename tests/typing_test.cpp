// Live typing test for an INSTALLED (registered) Sulekhani profile.
// Opens a window with an edit control, activates the profile for this process
// only, types key sequences with SendInput, and checks the edit text.
//   typing_test.exe kn|sa [edit|rich|plain|cells|bar] [layout|mykeys]
// layout: the Sulekhanee keyboard layout types the consonants and the text service only
// the vowels (D16, D19), as on a computer where Windows was signed in to after the
// installation. Windows does not put the layout under the text service before that, so
// the test does: the text service is told that the layout is on, and the message loop
// types with it.
// cells / bar: made-up windows that behave like Microsoft Excel (D39): the first
// character typed in a cell opens the cell editor, another window (in the cell, or
// the formula bar), which gets the focus and the character.
// Needs an interactive desktop; the test window takes the foreground, and the
// test stops at once if it loses the foreground (it never types elsewhere).
#include <windows.h>
#include <msctf.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef TF_IPPMF_FORPROCESS
#define TF_IPPMF_FORPROCESS 0x10000000
#endif
#ifndef TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE
#define TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE 0x00000004
#endif

namespace {

struct Product {
    LANGID lang;
    CLSID clsid;
    GUID profile;
    const wchar_t* klid;
};

const Product kKn = {0x044B,
                     {0xC6DFA4E9, 0x8238, 0x4725, {0xA2, 0xC9, 0x8C, 0x76, 0x98, 0x1E, 0xDB, 0xB7}},
                     {0x39EF67C7, 0x62E2, 0x445D, {0x80, 0x1D, 0xAA, 0xA7, 0x4C, 0x6C, 0x7D, 0x2E}},
                     L"a501044b"};
const Product kSa = {0x044F,
                     {0x321F08CD, 0x7B06, 0x4D4A, {0xB1, 0xC9, 0xB0, 0xA2, 0xD5, 0xA8, 0x60, 0x09}},
                     {0xEF500F14, 0x252D, 0x46B6, {0xBD, 0x33, 0x83, 0xDC, 0xE1, 0x26, 0x0A, 0x13}},
                     L"a502044f"};

HWND g_edit = nullptr;
bool g_plain = false;      // "plain": a window that only receives WM_CHAR (no Edit control)
std::wstring g_plainText;  // what the plain window received
HWND g_cellEditor = nullptr;  // "cells" / "bar": the window a cell is edited in
bool g_editing = false;       // a cell is being edited
HWND g_main = nullptr;
int g_keyDelay = 60;  // ms after each key (RichEdit needs more)
int g_fail = 0;

// "layout" (see the top)
HKL g_layout = nullptr;      // the Sulekhanee keyboard layout
HKL g_realLayout = nullptr;  // what GetKeyboardLayout gives everyone but the text service

HKL WINAPI LayoutForTextService(DWORD) {
    HMODULE m = nullptr;
    wchar_t path[MAX_PATH] = {};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)__builtin_return_address(0), &m))
        GetModuleFileNameW(m, path, MAX_PATH);
    const wchar_t* name = wcsrchr(path, L'\\');
    return name && _wcsnicmp(name + 1, L"SULEKHANEE_", 11) == 0 ? g_layout : g_realLayout;
}

// This process only: GetKeyboardLayout jumps to LayoutForTextService.
bool PutLayoutUnderTextService(const wchar_t* klid) {
    g_layout = LoadKeyboardLayoutW(klid, KLF_NOTELLSHELL);
    g_realLayout = GetKeyboardLayout(0);
    BYTE* f = (BYTE*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetKeyboardLayout");
    BYTE jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};  // mov rax, address; jmp rax
    void* to = (void*)&LayoutForTextService;
    memcpy(jump + 2, &to, 8);
    DWORD old = 0;
    if (!g_layout || !f || !VirtualProtect(f, sizeof jump, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(f, jump, sizeof jump);
    VirtualProtect(f, sizeof jump, old, &old);
    FlushInstructionCache(GetCurrentProcess(), f, sizeof jump);
    return true;
}

void Translate(const MSG& m) {
    if (!g_layout || m.message != WM_KEYDOWN || m.wParam == VK_PACKET || m.wParam == VK_PROCESSKEY) {
        TranslateMessage(&m);
        return;
    }
    BYTE keys[256];
    WCHAR out[8];
    GetKeyboardState(keys);
    const int n = ToUnicodeEx((UINT)m.wParam, (m.lParam >> 16) & 0xFF, keys, out, 8, 0, g_layout);
    for (int i = 0; i < n; ++i) PostMessageW(m.hwnd, WM_CHAR, out[i], m.lParam);
}

void Pump(int ms) {
    DWORD end = GetTickCount() + ms;
    MSG m;
    while ((LONG)(end - GetTickCount()) > 0) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            Translate(m);
            DispatchMessageW(&m);
        }
        Sleep(5);
    }
}

void RequireForeground() {
    if (GetForegroundWindow() != g_main) {
        std::printf("ABORT: test window lost the foreground\n");
        ExitProcess(3);
    }
}

// One step: a key (virtual key + shift) or a mouse click.
struct Step {
    enum Kind { Key, Click } kind;
    WORD vk;
    bool shift;
};

Step K(char c) {
    bool shift = c >= 'A' && c <= 'Z';
    char up = (c >= 'a' && c <= 'z') ? char(c - 32) : c;
    WORD vk = (up == ' ') ? VK_SPACE : (up == ';') ? VK_OEM_1 : (up == '.') ? VK_OEM_PERIOD : (WORD)up;
    return {Step::Key, vk, shift};
}

// Keys: letters as typed (capital = Shift), ' ' space, ';' semicolon,
// '|' mouse click, '<' Backspace, '>' Right arrow, '\n' Enter.
std::vector<Step> Keys(const char* s) {
    std::vector<Step> v;
    for (; *s; ++s) {
        if (*s == '|') v.push_back({Step::Click, 0, false});
        else if (*s == '<') v.push_back({Step::Key, VK_BACK, false});
        else if (*s == '>') v.push_back({Step::Key, VK_RIGHT, false});
        else if (*s == '\n') v.push_back({Step::Key, VK_RETURN, false});
        else if (*s == '&') v.push_back({Step::Key, '7', true});  // Shift+7
        else v.push_back(K(*s));
    }
    return v;
}

void SendKey(WORD vk, bool shift) {
    RequireForeground();  // never type into another window
    std::vector<INPUT> in;
    auto add = [&](WORD v, bool up) {
        INPUT i = {};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = v;
        i.ki.wScan = (WORD)MapVirtualKeyW(v, MAPVK_VK_TO_VSC);
        i.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
        if (v >= VK_PRIOR && v <= VK_DOWN) i.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
        in.push_back(i);
    };
    if (shift) add(VK_LSHIFT, false);
    add(vk, false);
    add(vk, true);
    if (shift) add(VK_LSHIFT, true);
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
    Pump(g_keyDelay);
}

// A real left click to the right of the text: the caret lands at the end.
void Click() {
    RequireForeground();
    Pump(GetDoubleClickTime() + 100);  // two clicks must not become a double-click
    POINT old;
    GetCursorPos(&old);
    POINT pt = {400, 10};
    ClientToScreen(g_edit, &pt);
    SetCursorPos(pt.x, pt.y);
    INPUT in[2] = {};
    in[0].type = in[1].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, in, sizeof(INPUT));
    Pump(100);
    SetCursorPos(old.x, old.y);
}

std::wstring EditText() {
    if (g_plain) return g_plainText;
    int n = GetWindowTextLengthW(g_edit);
    std::wstring s(n, L'\0');
    GetWindowTextW(g_edit, &s[0], n + 1);
    return s;
}

std::string Hex(const std::wstring& s) {
    std::string out;
    char b[8];
    for (wchar_t c : s) {
        std::snprintf(b, sizeof b, "%04X ", (unsigned)c);
        out += b;
    }
    return out;
}

void Run(const char* name, const std::vector<Step>& steps, const std::wstring& want) {
    SetWindowTextW(g_edit, L"");
    g_plainText.clear();
    g_editing = false;
    SetForegroundWindow(g_main);
    SetFocus(g_edit);
    Pump(100);
    std::vector<Step> all;
    all.push_back({Step::Click, 0, false});  // start like a user: click into the box
    all.insert(all.end(), steps.begin(), steps.end());
    for (const Step& s : all) {
        if (s.kind == Step::Key) SendKey(s.vk, s.shift);
        else Click();
    }
    Pump(150 + g_keyDelay * 2);
    std::wstring got = EditText();
    // RichEdit ends lines with \r, Edit with \r\n
    auto noLf = [](std::wstring s) {
        s.erase(std::remove(s.begin(), s.end(), L'\n'), s.end());
        return s;
    };
    if (noLf(got) == noLf(want)) {
        std::printf("ok   %s\n", name);
    } else {
        ++g_fail;
        std::printf("FAIL %s\n  got:  %s\n  want: %s\n", name, Hex(got).c_str(), Hex(want).c_str());
    }
}

// The plain window: keeps the characters it receives (Backspace removes one).
LRESULT CALLBACK PlainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CHAR) {
        if (w == 8) {
            if (!g_plainText.empty()) g_plainText.pop_back();
        } else if (w == 13) {
            g_plainText += L"\r\n";
        } else {
            g_plainText += (wchar_t)w;
        }
        return 0;
    }
    if (m == WM_LBUTTONDOWN) SetFocus(h);
    return DefWindowProcW(h, m, w, l);
}

// Like Excel: g_edit is the sheet (class EXCEL7) and g_cellEditor the cell editor
// (EXCEL6) or the formula bar (EXCEL<). Every cell ends with '/' in g_plainText.
void LeaveCell() {
    g_plainText += L'/';
    g_editing = false;
    SetFocus(g_edit);
}

LRESULT CALLBACK CellsProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CHAR:
        if (w == 8) {
            if (g_editing && !g_plainText.empty()) g_plainText.pop_back();
        } else if (w >= 32) {
            if (!g_editing) {
                g_editing = true;
                SetFocus(g_cellEditor);
            }
            g_plainText += (wchar_t)w;
        }
        return 0;
    case WM_KEYDOWN:
        if (w == VK_RIGHT || w == VK_RETURN) LeaveCell();
        break;
    case WM_LBUTTONDOWN:  // a click on the sheet: another cell
        if (g_editing) LeaveCell();
        else SetFocus(g_edit);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SIZE && g_edit) MoveWindow(g_edit, 0, 0, LOWORD(l), HIWORD(l), TRUE);
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}

void SanskritTests() {
    Run("ka e", Keys("ke"), L"के");
    Run("ka i", Keys("ki"), L"कि");
    Run("i alone", Keys("i"), L"इ");
    Run("ka space i", Keys("k i"), L"क इ");
    if (!g_plain) Run("ka click i", Keys("k|i"), L"कि");  // D11: consonant before caret
    Run("ka ka e", Keys("kke"), L"कके");
    Run("ka a i", Keys("kai"), L"कइ");
    Run("e a avagraha", Keys("ea"), L"एऽ");
    Run("ka E", Keys("kE"), L"कॆ");  // D9: short e
    Run("ka e bksp o", Keys("ke<o"), L"को");
    Run("ka bksp i", Keys("k<i"), L"इ");
    if (!g_plain) Run("ka arrow i", Keys("k>i"), L"कि");  // D11 (needs readable text)
    Run("word kamala", Keys("kmlA"), L"कमला");
    Run("ka ki ku", Keys("ka ki ku"), L"क कि कु");
    Run("ka enter i", Keys("k\ni"), L"क\r\nइ");
    Run("ka Y", Keys("kY"), L"कै");
    Run("ka V", Keys("kV"), L"कौ");
    Run("ka ; i", Keys("k;i"), L"क;इ");
    Run("ka e bksp bksp i", Keys("ke<<i"), L"इ");
    Run("space twice", Keys("k  i"), L"क  इ");
    // D32: . once = danda, right after it again = double danda
    Run("ka danda", Keys("k."), L"क।");
    Run("ka double danda", Keys("k.."), L"क॥");
    Run("double danda alone", Keys(".."), L"॥");
    Run("ka space double danda", Keys("k .."), L"क ॥");
}

void KannadaTests() {
    Run("E ka = word start (D18)", Keys("Ek"), L"ಏಕ");
    Run("ka space E ka (D18)", Keys("k Ek"), L"ಕ ಏಕ");
    Run("ka e", Keys("ke"), L"ಕೆ");
    Run("ka i", Keys("ki"), L"ಕಿ");
    Run("i alone", Keys("i"), L"ಇ");
    Run("ka space i", Keys("k i"), L"ಕ ಇ");
    if (!g_plain) Run("ka click i", Keys("k|i"), L"ಕಿ");  // D11: consonant before caret
    Run("ka ka e", Keys("kke"), L"ಕಕೆ");
    Run("ka a i", Keys("kai"), L"ಕಇ");
    Run("ka e a avagraha", Keys("kea"), L"ಕೆಽ");
    Run("ka V", Keys("kV"), L"ಕೌ");
    Run("ka Y", Keys("kY"), L"ಕೈ");
    Run("V alone", Keys("V"), L"ಔ");
    Run("Y alone", Keys("Y"), L"ಐ");
    Run("ka e bksp o", Keys("ke<o"), L"ಕೊ");
    Run("ka bksp i", Keys("k<i"), L"ಇ");
    if (!g_plain) Run("ka arrow i", Keys("k>i"), L"ಕಿ");  // D11 (needs readable text)
    Run("ka enter i", Keys("k\ni"), L"ಕ\r\nಇ");
    Run("ka ; i", Keys("k;i"), L"ಕ;ಇ");
    Run("ja Z A = ja nga-aa (D17: Shift+Z = nga)", Keys("jZA"), L"\u0C9C\u0C99\u0CBE");
    Run("ka F e = visible halant (D17)", Keys("kFe"), L"\u0C95\u0CCD\u200C\u0C8E");
    Run("word kamala", Keys("kmlA"), L"ಕಮಲಾ");
    Run("space twice", Keys("k  i"), L"ಕ  ಇ");
}

// D39: the first letters of a cell. kn and sa share the keys used here.
void CellTests(bool sa) {
    auto T = [sa](const wchar_t* kn, const wchar_t* dev) { return std::wstring(sa ? dev : kn); };
    Run("cell: kaadu", Keys("kAwu"), T(L"ಕಾಡು", L"काडु"));
    Run("cell: right arrow, kaadu", Keys("kAwu>kAwu"), T(L"ಕಾಡು/ಕಾಡು", L"काडु/काडु"));
    Run("cell: enter, ki", Keys("kA\nki"), T(L"ಕಾ/ಕಿ", L"का/कि"));
    Run("cell: click, ku", Keys("kA|ku"), T(L"ಕಾ/ಕು", L"का/कु"));
    Run("cell: ka a i", Keys("kai"), T(L"ಕಇ", L"कइ"));
    Run("cell: ka ka aa", Keys("kkA"), T(L"ಕಕಾ", L"कका"));
    Run("cell: vowel first", Keys("Aw"), T(L"ಆಡ", L"आड"));
    Run("cell: ka, next cell, vowel", Keys("k>A"), T(L"ಕ/ಆ", L"क/आ"));
    Run("cell: ka, enter, vowel", Keys("k\nA"), T(L"ಕ/ಆ", L"क/आ"));
    Run("cell: ka, click, vowel", Keys("k|A"), T(L"ಕ/ಆ", L"क/आ"));
    Run("cell: ka, backspace, vowel", Keys("k<A"), T(L"ಆ", L"आ"));
    Run("cell: ka, space, vowel", Keys("k A"), T(L"ಕ ಆ", L"क आ"));
    Run("cell: ka ; vowel", Keys("k;A"), T(L"ಕ;ಆ", L"क;आ"));
    Run("cell: two words", Keys("kA kA"), T(L"ಕಾ ಕಾ", L"का का"));
    if (sa) {
        Run("cell: avagraha", Keys("ea"), L"एऽ");
        Run("cell: ka nukta i", Keys("kXi"), L"\u0915\u093C\u093F");
        Run("cell: double danda", Keys(".."), L"॥");
    } else {
        Run("cell: avagraha", Keys("ea"), L"ಎಽ");
        Run("cell: E ka", Keys("Ek"), L"ಏಕ");
    }
}

}  // namespace

int main(int argc, char** argv) {
    bool sa = argc > 1 && std::string(argv[1]) == "sa";
    Product p = sa ? kSa : kKn;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (sa && getenv("GITHUB_ACTIONS")) {
        // Windows puts the Sanskrit language itself on only after signing in again; until then
        // it turns the keyboard off when another window gets the focus. So on the build
        // computer the Sanskrit keyboard runs under the Kannada language, registered by
        // "typing_test.exe sa register" (the next start of the test sees it).
        p.lang = kKn.lang;
        if (argc > 2 && std::string(argv[2]) == "register") {
            ITfInputProcessorProfileMgr* rm = nullptr;
            HRESULT hrReg = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                             IID_ITfInputProcessorProfileMgr, (void**)&rm);
            if (SUCCEEDED(hrReg))
                hrReg = rm->RegisterProfile(p.clsid, p.lang, p.profile, L"Sanskrit test", 13, nullptr, 0, 0,
                                            nullptr, 0, TRUE, 0);
            std::printf("RegisterProfile hr=0x%08lX\n", (unsigned long)hrReg);
            return FAILED(hrReg) ? 2 : 0;
        }
    }

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"SulekhaniTypingTest";
    RegisterClassW(&wc);
    g_main = CreateWindowW(wc.lpszClassName, L"Sulekhani typing test", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                           100, 100, 600, 200, nullptr, nullptr, wc.hInstance, nullptr);
    // "rich" = RichEdit 5; default = classic EDIT. Both use the IMM32 path.
    bool rich = argc > 2 && std::string(argv[2]) == "rich";
    const bool bar = argc > 2 && std::string(argv[2]) == "bar";
    const bool cells = bar || (argc > 2 && std::string(argv[2]) == "cells");
    g_plain = cells || (argc > 2 && std::string(argv[2]) == "plain");
    if (cells) {
        WNDCLASSW pc = {};
        pc.lpfnWndProc = CellsProc;
        pc.hInstance = wc.hInstance;
        pc.lpszClassName = L"EXCEL7";
        RegisterClassW(&pc);
        pc.lpszClassName = bar ? L"EXCEL<" : L"EXCEL6";
        RegisterClassW(&pc);
        g_cellEditor = CreateWindowW(pc.lpszClassName, L"", WS_CHILD | WS_VISIBLE, 0, 140, 600, 30, g_main,
                                     nullptr, wc.hInstance, nullptr);
    } else if (g_plain) {
        WNDCLASSW pc = {};
        pc.lpfnWndProc = PlainProc;
        pc.hInstance = wc.hInstance;
        pc.lpszClassName = L"SulekhaniPlain";
        RegisterClassW(&pc);
    }
    if (rich) {
        LoadLibraryW(L"msftedit.dll");
        g_keyDelay = 400;  // RichEdit shows the text a little later
    }
    g_edit = CreateWindowW(cells ? L"EXCEL7" : g_plain ? L"SulekhaniPlain" : rich ? L"RICHEDIT50W" : L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0,
                           600, 200, g_main, nullptr, wc.hInstance, nullptr);
    if (rich) SendMessageW(g_edit, WM_USER + 204 /*EM_SETEDITSTYLE*/, 0x00000008 /*SES_USECTF*/, 0x00000008);
    std::printf("control: %s\n", bar ? "sheet and formula bar, like Excel" : cells ? "sheet and cell editor, like Excel" : g_plain ? "plain window (WM_CHAR only)" : rich ? "RichEdit" : "Edit");
    SendMessageW(g_edit, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    SetForegroundWindow(g_main);
    SetFocus(g_edit);
    Pump(300);

    ITfInputProcessorProfileMgr* pm = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr, (void**)&pm);
    if (SUCCEEDED(hr))
        hr = pm->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, p.lang, p.clsid, p.profile, nullptr,
                                 TF_IPPMF_FORPROCESS | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
    std::printf("ActivateProfile hr=0x%08lX\n", (unsigned long)hr);
    if (FAILED(hr)) return 2;
    Pump(500);
    if (argc > 3 && std::string(argv[3]) == "layout") {
        if (!PutLayoutUnderTextService(p.klid)) return 2;
        std::printf("typing with the layout %08lX\n", (unsigned long)(DWORD_PTR)g_layout);
    }
    std::printf("foreground ok: %d, layout %08lX\n", GetForegroundWindow() == g_main,
                (unsigned long)(DWORD_PTR)GetKeyboardLayout(0));

    if (argc > 3 && std::string(argv[3]) == "mykeys") {
        // D21: run with %APPDATA%\Sulekhanee\keys_KN.txt containing "Shift+7 = ಐ / U+0CC8"
        Run("my key Shift+7 alone = ai", Keys("&"), L"ಐ");
        Run("my key ka Shift+7 = kai", Keys("k&"), L"ಕೈ");
        Run("other keys unchanged", Keys("ke"), L"ಕೆ");
    } else if (cells) {
        CellTests(sa);
    } else if (sa) {
        SanskritTests();
    } else {
        KannadaTests();
    }

    pm->Release();
    DestroyWindow(g_main);
    std::printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
