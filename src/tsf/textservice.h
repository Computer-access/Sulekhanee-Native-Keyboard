#pragma once
#include <windows.h>
#include <msctf.h>

#include "engine.h"
#include "tsf_compat.h"

// Module lock count (COM requirement for DllCanUnloadNow).
void DllAddRef();
void DllRelease();
// The key table of this DLL's language (defined in dllmain.cpp, per product).
const sulekhani::LayoutDef& ProductLayout();
// High word of the HKL of this language's keyboard layout DLL (D16).
unsigned ProductLayoutHkl();
// Language id of this DLL ("KN"), for the "my keys" file (D21).
const wchar_t* ProductId();

class CTextService final : public ITfTextInputProcessorEx,
                           public ITfKeyEventSink,
                           public ITfThreadMgrEventSink,
                           public ITfCompositionSink {
public:
    CTextService();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfTextInputProcessor(Ex)
    STDMETHODIMP Activate(ITfThreadMgr* tm, TfClientId cid) override;
    STDMETHODIMP ActivateEx(ITfThreadMgr* tm, TfClientId cid, DWORD flags) override;
    STDMETHODIMP Deactivate() override;

    // ITfKeyEventSink
    STDMETHODIMP OnSetFocus(BOOL foreground) override;
    STDMETHODIMP OnTestKeyDown(ITfContext* ctx, WPARAM wp, LPARAM lp, BOOL* eaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext* ctx, WPARAM wp, LPARAM lp, BOOL* eaten) override;
    STDMETHODIMP OnKeyDown(ITfContext* ctx, WPARAM wp, LPARAM lp, BOOL* eaten) override;
    STDMETHODIMP OnKeyUp(ITfContext* ctx, WPARAM wp, LPARAM lp, BOOL* eaten) override;
    STDMETHODIMP OnPreservedKey(ITfContext* ctx, REFGUID guid, BOOL* eaten) override;

    // ITfThreadMgrEventSink
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr* dim) override;
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr* dim) override;
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* focus, ITfDocumentMgr* prev) override;
    STDMETHODIMP OnPushContext(ITfContext* ctx) override;
    STDMETHODIMP OnPopContext(ITfContext* ctx) override;

    // ITfCompositionSink
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ec, ITfComposition* comp) override;

    // What is around the caret (read inside an edit session).
    struct CaretInfo {
        ITfRange* sel = nullptr;  // the selection; the caller releases it
        BOOL empty = FALSE;       // selection is a caret (nothing selected)
        LONG acp = -1;
        bool shadow = false;      // IMM32-style context: the text is not kept there
        bool chromium = false;
        bool continues = false;   // same run of our own writing
        std::u16string before;    // up to two characters before the caret
    };
    HRESULT ReadCaret(TfEditCookie ec, ITfContext* ctx, CaretInfo* ci);

    // Called from edit sessions (inside a read/write edit cookie).
    HRESULT DoKey(TfEditCookie ec, ITfContext* ctx, const sulekhani::KeyInput& key, bool* eaten);
    // D19 (read-only session): *pass = true when our keyboard layout types exactly
    // what the engine would write, so the key can go to the app as a real keystroke.
    HRESULT PreviewKey(TfEditCookie ec, ITfContext* ctx, const sulekhani::KeyInput& key, bool* pass);
    bool LayoutGivesSame(const sulekhani::KeyInput& key, std::u16string_view before) const;
    void CommitPassThrough(const sulekhani::KeyInput& key);
    unsigned passVk_ = 0;          // key let through to the layout (D19), committed by the hook
    std::u16string passBefore_;    // the text before the caret it was decided with
    void EndPendingComposition(TfEditCookie ec);
    HRESULT DoCompositionBackspace(TfEditCookie ec);
    bool OwnsBackspace() const;
    bool ReadBeforeFromControl(std::u16string* out) const;
    static bool IsChromiumWindow(HWND h);
    static bool IsWmCharWindow(HWND h);
    void UpdateLayoutAssist();
    void RecordTyped(ITfContext* ctx, const std::u16string& text);

    enum class WriteMode { Plain, Composition, WmChar };
    WriteMode ChooseWriteMode(bool shadowContext, bool chromium) const;
    bool InjectReplace(unsigned count, const std::u16string& text, unsigned sc);
    // The text that replaces what our injected Backspaces remove: posted as WM_CHAR once
    // the app has taken the last of them (a Unicode keystroke loses its character in
    // IMM32 windows such as Edit, RichEdit, Scintilla and Word).
    void PostTextAfterBackspace();
    std::u16string afterBackspaceText_;
    HWND afterBackspaceHwnd_ = nullptr;
    unsigned afterBackspaceSc_ = 0;
    // D18: writes a key the engine handles without a TSF edit (no usable context,
    // or the edit session was refused), so it never reaches the keyboard layout.
    bool WriteWithoutContext(ITfContext* ctx, const sulekhani::KeyInput& key);
    // The context that has the keyboard focus (AddRef'd), or null.
    ITfContext* FocusContext() const;
    void LoadPreferences();
    // D21: reads %APPDATA%\Sulekhanee\keys_<id>.txt when it changed (cheap check).
    void LoadMyKeys();
    FILETIME myKeysTime_ = {};
    bool myKeysLoaded_ = false;
    DWORD prefOutputMode_ = 0;        // 0 auto, 1 plain, 2 composition, 3 WM_CHAR (Settings)
    unsigned injectedBackspaces_ = 0; // our own Backspace keystrokes still to come

private:
    ~CTextService();
    sulekhani::KeyInput MakeKey(WPARAM wp, LPARAM lp) const;
    bool IsContextUsable(ITfContext* ctx) const;
    void NoteUnhandledKey(WPARAM vk);
    void Disarm();
    // D39: Excel's cell editor is another window than the sheet.
    static bool IsExcelWindow(HWND h);
    void DisarmForFocusChange();
    void ResumeInCellEditor(ITfContext* ctx);
    bool CaretMatches(LONG acp) const;
    static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK GetMsgProc(int code, WPARAM wp, LPARAM lp);
    HRESULT WriteAsComposition(TfEditCookie ec, ITfContext* ctx, const std::u16string& text, ITfRange** caretOut);
    HRESULT AppendToComposition(TfEditCookie ec, ITfContext* ctx, const std::u16string& text, ITfRange** caretOut);
    void OnBackspace();

    LONG ref_ = 1;
    ITfThreadMgr* threadMgr_ = nullptr;
    TfClientId clientId_ = TF_CLIENTID_NULL;
    DWORD threadMgrSinkCookie_ = TF_INVALID_COOKIE;
    bool keySinkAdvised_ = false;
    sulekhani::Engine engine_;

    // "Armed" = the text before the caret was written by this service and the
    // caret has not been moved by anything else. Only then may a vowel key
    // write a matra (R3.2 / R3.3).
    bool armed_ = false;
    ITfContext* armedCtx_ = nullptr;  // AddRef'd
    LONG lastAcp_ = -1;               // caret after our last write (-1 = unknown)
    LONG runStartAcp_ = -1;           // caret before the first write of this run
    bool backspaceSeen_ = false;      // app-handled Backspace since our last write
    std::u16string recent_;           // last characters we wrote in this run (max 8)
    HWND typedHwnd_ = nullptr;        // the window that had the focus at our last write
    std::u16string cellText_;         // D39: typed in an Excel sheet just before the focus moved
    HWND cellRoot_ = nullptr;         // the Excel window it was typed in
    HHOOK mouseHook_ = nullptr;       // thread-local: a click moves the caret
    HHOOK msgHook_ = nullptr;         // thread-local: keys the sink never sees, Backspace
    ITfComposition* pendingComp_ = nullptr;  // open word composition (document-based apps)
    ITfContext* pendingCompCtx_ = nullptr;
    void FlushPendingComposition();
};
