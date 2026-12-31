// TSF keyboard text service. No composition is used: every key commits text
// directly inside a synchronous read/write edit session.
//
// TODO-VERIFY (Windows): behaviour in Notepad, Word, Chrome, a 32-bit app,
// Start-menu search (immersive), and after mouse clicks (A1-A6).
#include "textservice.h"

#include <algorithm>
#include <new>
#include <vector>


using sulekhani::KeyInput;
using sulekhani::KeyResult;

#ifdef SULEKHANI_DEBUG
#include <cstdio>
#define DBG(...)                                                             \
    do {                                                                     \
        wchar_t p_[MAX_PATH];                                                \
        GetTempPathW(MAX_PATH, p_);                                          \
        lstrcatW(p_, L"sulekhani_debug.log");                                \
        FILE* f_ = _wfopen(p_, L"a");                                        \
        if (f_) { std::fprintf(f_, __VA_ARGS__); std::fputc('\n', f_); std::fclose(f_); } \
    } while (0)
#else
#define DBG(...) ((void)0)
#endif

namespace {

// Defined here so the DLL does not depend on which GUIDs libuuid carries.
// {71A5B253-1951-466B-9FBC-9C8808FA84F2}
constexpr GUID kCompartmentKeyboardDisabled = {
    0x71A5B253, 0x1951, 0x466B, {0x9F, 0xBC, 0x9C, 0x88, 0x08, 0xFA, 0x84, 0xF2}};
// {D7487DBF-804E-41C5-894D-AD96FD4EEA13}
constexpr GUID kCompartmentEmptyContext = {
    0xD7487DBF, 0x804E, 0x41C5, {0x89, 0x4D, 0xAD, 0x96, 0xFD, 0x4E, 0xEA, 0x13}};

template <class T>
void SafeRelease(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

bool IsModifierVk(WPARAM vk) {
    switch (vk) {
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU: case VK_LMENU: case VK_RMENU:
    case VK_CAPITAL: case VK_NUMLOCK: case VK_SCROLL:
    case VK_LWIN: case VK_RWIN:
    case VK_PACKET:  // Unicode input (ours or an on-screen keyboard): not a caret move
    case VK_PROCESSKEY:  // a key a text service ate (ours): not a caret move
        return true;
    default:
        return false;
    }
}

// Start of a range in ACP units, or -1 if the context is not ACP based.
LONG RangeStartAcp(ITfRange* range) {
    if (!range) return -1;
    ITfRangeACP* acp = nullptr;
    if (FAILED(range->QueryInterface(IID_ITfRangeACP, reinterpret_cast<void**>(&acp))) || !acp)
        return -1;
    LONG start = -1, len = 0;
    if (FAILED(acp->GetExtent(&start, &len))) start = -1;
    acp->Release();
    return start;
}

bool CompartmentIsSet(ITfContext* ctx, REFGUID guid) {
    ITfCompartmentMgr* mgr = nullptr;
    if (FAILED(ctx->QueryInterface(IID_ITfCompartmentMgr, reinterpret_cast<void**>(&mgr))) || !mgr)
        return false;
    bool set = false;
    ITfCompartment* comp = nullptr;
    if (SUCCEEDED(mgr->GetCompartment(guid, &comp)) && comp) {
        VARIANT v;
        VariantInit(&v);
        if (SUCCEEDED(comp->GetValue(&v)) && v.vt == VT_I4 && v.lVal != 0) set = true;
        VariantClear(&v);
        comp->Release();
    }
    mgr->Release();
    return set;
}

class CKeyEditSession final : public ITfEditSession {
public:
    CKeyEditSession(CTextService* svc, ITfContext* ctx, const KeyInput& key, bool preview = false)
        : svc_(svc), ctx_(ctx), key_(key), preview_(preview) {
        svc_->AddRef();
        ctx_->AddRef();
    }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP DoEditSession(TfEditCookie ec) override {
        // preview: eaten_ means "pass the key to the layout" (D19)
        return preview_ ? svc_->PreviewKey(ec, ctx_, key_, &eaten_) : svc_->DoKey(ec, ctx_, key_, &eaten_);
    }
    bool eaten() const { return eaten_; }

private:
    ~CKeyEditSession() {
        ctx_->Release();
        svc_->Release();
    }
    LONG ref_ = 1;
    CTextService* svc_;
    ITfContext* ctx_;
    KeyInput key_;
    bool preview_ = false;
    bool eaten_ = false;
};

}  // namespace

class CEndCompositionSession final : public ITfEditSession {
public:
    explicit CEndCompositionSession(CTextService* svc) : svc_(svc) { svc_->AddRef(); }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP DoEditSession(TfEditCookie ec) override {
        svc_->EndPendingComposition(ec);
        return S_OK;
    }

private:
    ~CEndCompositionSession() { svc_->Release(); }
    LONG ref_ = 1;
    CTextService* svc_;
};

class CBackspaceSession final : public ITfEditSession {
public:
    explicit CBackspaceSession(CTextService* svc) : svc_(svc) { svc_->AddRef(); }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP DoEditSession(TfEditCookie ec) override { return svc_->DoCompositionBackspace(ec); }

private:
    ~CBackspaceSession() { svc_->Release(); }
    LONG ref_ = 1;
    CTextService* svc_;
};

namespace {
// The text service instance of this thread (TSF creates one per UI thread).
thread_local CTextService* t_service = nullptr;
}  // namespace

LRESULT CALLBACK CTextService::MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && t_service) {
        switch (wp) {
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
        case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_MBUTTONDBLCLK: case WM_XBUTTONDBLCLK:
        case WM_NCLBUTTONDOWN: case WM_NCRBUTTONDOWN: case WM_NCMBUTTONDOWN: case WM_NCXBUTTONDOWN:
        case WM_NCLBUTTONDBLCLK: case WM_NCRBUTTONDBLCLK: case WM_NCMBUTTONDBLCLK: case WM_NCXBUTTONDBLCLK:
            DBG("mouse button down");
            t_service->FlushPendingComposition();  // write pending text before the caret moves
            t_service->Disarm();  // R3.3: a click may move the caret
            break;
        default:
            break;
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

// IMM32-based apps do not pass navigation keys (arrows, Home, End, Delete...)
// to the key event sink, so a thread-local message hook sees every key-down
// message once, as the application removes it from the queue.
LRESULT CALLBACK CTextService::GetMsgProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && wp == PM_REMOVE && t_service) {
        const MSG* m = reinterpret_cast<const MSG*>(lp);
        if (m && (m->message == WM_CHAR || (m->message == WM_KEYDOWN && m->wParam == VK_PACKET)))
            DBG("msg %s %04X", m->message == WM_CHAR ? "WM_CHAR" : "KEYDOWN VK_PACKET", (unsigned)m->wParam);
        // D32 / extension key: the app now takes the character of our last injected
        // Backspace, so the text that replaces the removed characters comes right after it.
        if (m && m->message == WM_CHAR && m->wParam == 8 && t_service->injectedBackspaces_ == 0)
            t_service->PostTextAfterBackspace();
        if (m && (m->message == WM_KEYDOWN || m->message == WM_SYSKEYDOWN)) {
            CTextService* s = t_service;
            WPARAM vk = m->wParam;
            // An app that never turned our Backspace into a character: the waiting
            // text still lands before this key does anything.
            if (s->injectedBackspaces_ == 0) s->PostTextAfterBackspace();
            if (!s->cellText_.empty()) {
                ITfContext* c = s->FocusContext();
                s->ResumeInCellEditor(c);
                SafeRelease(c);
            }
            s->UpdateLayoutAssist();
            const KeyInput key = s->MakeKey(vk, m->lParam);
            if (s->passVk_ && vk == s->passVk_) {
                // D19: a vowel key our layout types itself (decided in OnTestKeyDown)
                s->FlushPendingComposition();
                s->CommitPassThrough(key);
            } else if (vk != VK_BACK && !IsModifierVk(vk) && !s->engine_.WouldHandle(key) &&
                s->engine_.LayoutAssist() && !s->engine_.LayoutText(key).empty()) {
                // Typed by our keyboard layout. TSF does not call the key sink's
                // OnKeyDown for keys OnTestKeyDown left alone (seen in the live test),
                // so it is recorded here, where every key-down passes exactly once.
                s->FlushPendingComposition();
                ITfContext* c = s->FocusContext();
                s->RecordTyped(c, s->engine_.LayoutText(key));
                SafeRelease(c);
            } else if (vk == VK_BACK && s->injectedBackspaces_ > 0) {
                --s->injectedBackspaces_;  // our own (extension key); recent_ is already updated
            } else if (vk == VK_BACK && s->OwnsBackspace()) {
                // handled by the key sink inside our open composition
            } else if (!IsModifierVk(vk) && !s->engine_.WouldHandle(key)) {
                DBG("msg hook key vk=%02X", (unsigned)vk);
                s->FlushPendingComposition();  // our text must land before the app handles this key
                if (vk == VK_BACK) s->OnBackspace();
                else s->NoteUnhandledKey(vk);
            }
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

CTextService::CTextService() : engine_(ProductLayout()) { DllAddRef(); }

CTextService::~CTextService() {
    Disarm();
    DllRelease();
}

STDMETHODIMP CTextService::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor) ||
        IsEqualIID(riid, kIID_ITfTextInputProcessorEx))
        *ppv = static_cast<ITfTextInputProcessorEx*>(this);
    else if (IsEqualIID(riid, IID_ITfKeyEventSink))
        *ppv = static_cast<ITfKeyEventSink*>(this);
    else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink))
        *ppv = static_cast<ITfThreadMgrEventSink*>(this);
    else if (IsEqualIID(riid, IID_ITfCompositionSink))
        *ppv = static_cast<ITfCompositionSink*>(this);
    if (!*ppv) return E_NOINTERFACE;
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) CTextService::AddRef() { return InterlockedIncrement(&ref_); }

STDMETHODIMP_(ULONG) CTextService::Release() {
    LONG r = InterlockedDecrement(&ref_);
    if (r == 0) delete this;
    return r;
}

STDMETHODIMP CTextService::Activate(ITfThreadMgr* tm, TfClientId cid) {
    return ActivateEx(tm, cid, 0);
}

STDMETHODIMP CTextService::ActivateEx(ITfThreadMgr* tm, TfClientId cid, DWORD /*flags*/) {
    if (!tm) return E_INVALIDARG;
    threadMgr_ = tm;
    threadMgr_->AddRef();
    clientId_ = cid;

    ITfKeystrokeMgr* ksm = nullptr;
    HRESULT hr = threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&ksm));
    if (SUCCEEDED(hr) && ksm) {
        hr = ksm->AdviseKeyEventSink(clientId_, static_cast<ITfKeyEventSink*>(this), TRUE);
        keySinkAdvised_ = SUCCEEDED(hr);
        ksm->Release();
    }
    if (!keySinkAdvised_) {
        Deactivate();
        return FAILED(hr) ? hr : E_FAIL;
    }

    ITfSource* src = nullptr;
    if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&src))) && src) {
        if (FAILED(src->AdviseSink(IID_ITfThreadMgrEventSink,
                                   static_cast<ITfThreadMgrEventSink*>(this),
                                   &threadMgrSinkCookie_)))
            threadMgrSinkCookie_ = TF_INVALID_COOKIE;  // optional: clicks are still caught by the caret check
        src->Release();
    }
    LoadPreferences();
    LoadMyKeys();
    t_service = this;
    mouseHook_ = SetWindowsHookExW(WH_MOUSE, &CTextService::MouseProc, nullptr, GetCurrentThreadId());
    msgHook_ = SetWindowsHookExW(WH_GETMESSAGE, &CTextService::GetMsgProc, nullptr, GetCurrentThreadId());
    DBG("ActivateEx: mouse hook %p, message hook %p", (void*)mouseHook_, (void*)msgHook_);
    Disarm();
    return S_OK;
}

STDMETHODIMP CTextService::Deactivate() {
    Disarm();
    // End our open word composition cleanly (e.g. Alt+Shift in the middle of a word).
    if (pendingComp_ && pendingCompCtx_) {
        CEndCompositionSession* end = new (std::nothrow) CEndCompositionSession(this);
        if (end) {
            HRESULT hrEnd = E_FAIL;
            pendingCompCtx_->RequestEditSession(clientId_, end, TF_ES_SYNC | TF_ES_READWRITE, &hrEnd);
            end->Release();
        }
    }
    SafeRelease(pendingComp_);
    SafeRelease(pendingCompCtx_);
    if (mouseHook_) {
        UnhookWindowsHookEx(mouseHook_);
        mouseHook_ = nullptr;
    }
    if (msgHook_) {
        UnhookWindowsHookEx(msgHook_);
        msgHook_ = nullptr;
    }
    if (t_service == this) t_service = nullptr;
    if (threadMgr_) {
        if (threadMgrSinkCookie_ != TF_INVALID_COOKIE) {
            ITfSource* src = nullptr;
            if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&src))) && src) {
                src->UnadviseSink(threadMgrSinkCookie_);
                src->Release();
            }
            threadMgrSinkCookie_ = TF_INVALID_COOKIE;
        }
        if (keySinkAdvised_) {
            ITfKeystrokeMgr* ksm = nullptr;
            if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&ksm))) && ksm) {
                ksm->UnadviseKeyEventSink(clientId_);
                ksm->Release();
            }
            keySinkAdvised_ = false;
        }
        SafeRelease(threadMgr_);
    }
    clientId_ = TF_CLIENTID_NULL;
    return S_OK;
}

// ---------------------------------------------------------------------------
// Key handling

KeyInput CTextService::MakeKey(WPARAM wp, LPARAM lp) const {
    KeyInput k;
    k.vk = static_cast<unsigned>(wp);
    k.sc = static_cast<unsigned>((lp >> 16) & 0xFF);
    k.extended = ((lp >> 24) & 1) != 0;
    if (k.sc == 0) k.sc = MapVirtualKeyW(k.vk, MAPVK_VK_TO_VSC);  // injected keys may lack a scan code
    if (GetKeyState(VK_SHIFT) < 0) k.shift |= sulekhani::kShift;
    if (GetKeyState(VK_CONTROL) < 0) k.shift |= sulekhani::kCtrl;
    if (GetKeyState(VK_MENU) < 0) k.shift |= sulekhani::kAlt;
    k.capsLock = (GetKeyState(VK_CAPITAL) & 1) != 0;
    return k;
}

bool CTextService::IsContextUsable(ITfContext* ctx) const {
    if (!ctx) return false;
    if (CompartmentIsSet(ctx, kCompartmentKeyboardDisabled)) return false;
    if (CompartmentIsSet(ctx, kCompartmentEmptyContext)) return false;
    return true;
}

void CTextService::NoteUnhandledKey(WPARAM vk) {
    if (IsModifierVk(vk)) return;
    DBG("unhandled vk=%02X", (unsigned)vk);
    if (vk == VK_BACK) {
        // Counted once, in GetMsgProc. Without the hook, forget everything:
        // a wrong matra is worse than a standalone vowel.
        if (!msgHook_) Disarm();
        return;
    }
    Disarm();  // R3.3: Space, Enter, Tab, arrows, shortcuts end the syllable
    // D37: Space, Enter and Tab put a known word boundary before the caret. Remember
    // it: Chromium apps (Chrome, Edge, Electron) update their TSF document a little
    // later, so right after Space the document could still show the consonant
    // before it, and the next vowel key wrote a matra instead of the vowel.
    if ((vk == VK_SPACE || vk == VK_RETURN || vk == VK_TAB) && GetKeyState(VK_CONTROL) >= 0 &&
        GetKeyState(VK_MENU) >= 0) {
        armedCtx_ = FocusContext();  // AddRef'd (or null)
        armed_ = armedCtx_ != nullptr;
        typedHwnd_ = GetFocus();
        if (armed_) recent_ = u" ";
        DBG("word boundary (vk=%02X)", (unsigned)vk);
    }
}

void CTextService::OnBackspace() {
    if (!armed_) return;
    // The app deletes one character itself. For document-based contexts the
    // caret check in DoKey decides later; for IMM32 apps our memory drops the
    // same character.
    backspaceSeen_ = true;
    engine_.Reset();
    if (!recent_.empty()) recent_.pop_back();
    if (recent_.empty()) Disarm();
}

void CTextService::Disarm() {
    if (armed_) DBG("Disarm");
    armed_ = false;
    SafeRelease(armedCtx_);
    lastAcp_ = runStartAcp_ = -1;
    backspaceSeen_ = false;
    recent_.clear();
    cellText_.clear();
    engine_.Reset();
}

// Excel's own windows: the sheet (EXCEL7), the cell editor (EXCEL6), the formula bar (EXCEL<).
bool CTextService::IsExcelWindow(HWND h) {
    if (!h) return false;
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    return wcsncmp(cls, L"EXCEL", 5) == 0;
}

// D39: the first character typed on an Excel sheet opens the cell editor, another window,
// and the focus moves there with that character. What was typed on the sheet is kept until
// the next key, which either comes to the editor (ResumeInCellEditor) or forgets it. Keys
// that move the caret and clicks forget it too (Disarm). TSF can report the change in
// several steps, so nothing is decided here.
void CTextService::DisarmForFocusChange() {
    std::u16string text;
    HWND root = nullptr;
    if (armed_) {
        wchar_t cls[64] = {};
        if (typedHwnd_) GetClassNameW(typedHwnd_, cls, 64);
        if (lstrcmpW(cls, L"EXCEL7") == 0) {
            text = recent_;
            root = GetAncestor(typedHwnd_, GA_ROOT);
        }
    } else {
        text.swap(cellText_);
        root = cellRoot_;
    }
    Disarm();
    cellText_.swap(text);
    cellRoot_ = root;
}

void CTextService::ResumeInCellEditor(ITfContext* ctx) {
    if (cellText_.empty()) return;
    std::u16string text;
    text.swap(cellText_);
    HWND focus = GetFocus();
    if (armed_ || !IsExcelWindow(focus) || GetAncestor(focus, GA_ROOT) != cellRoot_) return;
    SafeRelease(armedCtx_);
    armedCtx_ = ctx;
    if (armedCtx_) armedCtx_->AddRef();
    armed_ = true;
    recent_ = text;
    typedHwnd_ = focus;
    DBG("resumed in the Excel cell editor: %u chars", (unsigned)recent_.size());
}

bool CTextService::CaretMatches(LONG acp) const {
    if (acp < 0 || lastAcp_ < 0) return true;  // not ACP based: rely on key/focus/mouse events only
    if (!backspaceSeen_) return acp == lastAcp_;
    // after Backspace: caret moved back, but must still follow our own text
    return acp <= lastAcp_ && acp > runStartAcp_;
}

STDMETHODIMP CTextService::OnSetFocus(BOOL foreground) {
    (void)foreground;
    DBG("KeySink OnSetFocus %d", (int)foreground);
    DisarmForFocusChange();
    if (foreground) LoadMyKeys();
    return S_OK;
}

STDMETHODIMP CTextService::OnTestKeyDown(ITfContext* ctx, WPARAM wp, LPARAM lp, BOOL* eaten) {
    if (!eaten) return E_INVALIDARG;
    *eaten = FALSE;
    if (wp == VK_PACKET) {
        DBG("OnTestKeyDown VK_PACKET");
        return S_OK;  // Unicode input passes through untouched
    }
    ResumeInCellEditor(ctx);
    if (!IsContextUsable(ctx)) {
        // D18: with our layout active, a vowel key must not reach it (it would
        // type the matra); OnKeyDown writes it without a context. Fields that
        // disable the keyboard (TSF says so) get the layout alone.
        if (ctx && CompartmentIsSet(ctx, kCompartmentKeyboardDisabled)) return S_OK;
        UpdateLayoutAssist();
        const KeyInput key = MakeKey(wp, lp);
        passVk_ = 0;
        if (engine_.LayoutAssist() && engine_.WouldHandle(key)) {
            // D19: the layout's own keystroke when it types the right thing
            std::u16string before;
            if (!ReadBeforeFromControl(&before) && armed_ && ctx == armedCtx_ && !recent_.empty())
                before = recent_.substr(recent_.size() > 2 ? recent_.size() - 2 : 0);
            if (LayoutGivesSame(key, before)) {
                passVk_ = static_cast<unsigned>(wp);
                passBefore_ = before;
            } else {
                *eaten = TRUE;
            }
        }
        return S_OK;
    }
    UpdateLayoutAssist();
    const KeyInput key = MakeKey(wp, lp);
    passVk_ = 0;
    if (wp == VK_BACK && OwnsBackspace()) {
        *eaten = TRUE;
    } else if (engine_.WouldHandle(key)) {
        *eaten = TRUE;
        if (engine_.LayoutAssist()) {
            // D19: when our layout types exactly what we would write (a matra after
            // a consonant), the key goes to the app as a real keystroke, like an
            // MSKLC keyboard: screen readers echo it once. A read-only session
            // decides; if TSF refuses it, we write the key ourselves as before.
            CKeyEditSession* es = new (std::nothrow) CKeyEditSession(this, ctx, key, true);
            if (es) {
                HRESULT hrSession = E_FAIL;
                HRESULT hr = ctx->RequestEditSession(clientId_, es, TF_ES_SYNC | TF_ES_READ, &hrSession);
                if (SUCCEEDED(hr) && SUCCEEDED(hrSession) && es->eaten()) {
                    *eaten = FALSE;
                    passVk_ = static_cast<unsigned>(wp);
                }
                es->Release();
            }
        }
    } else if (!(engine_.LayoutAssist() && !engine_.LayoutText(key).empty())) {
        NoteUnhandledKey(wp);  // keys our layout types are recorded in OnKeyDown
    }
    return S_OK;
}

// D16: is this language's keyboard layout DLL the active layout?
void CTextService::UpdateLayoutAssist() {
    const HKL h = GetKeyboardLayout(0);
    engine_.SetLayoutAssist(HIWORD(reinterpret_cast<DWORD_PTR>(h)) == ProductLayoutHkl());
}

// A key our keyboard layout types (the app gets it as an ordinary keystroke):
// remember the text for the vowel rule, as if we had written it.
void CTextService::RecordTyped(ITfContext* ctx, const std::u16string& text) {
    engine_.Reset();  // ends an `a` after a consonant
    if (!(armed_ && ctx == armedCtx_)) {
        SafeRelease(armedCtx_);
        armedCtx_ = ctx;  // may be null: a window without a TSF context
        if (armedCtx_) armedCtx_->AddRef();
        recent_.clear();
        runStartAcp_ = -1;
    }
    recent_ += text;
    if (recent_.size() > 8) recent_.erase(0, recent_.size() - 8);
    armed_ = true;
    typedHwnd_ = GetFocus();
    lastAcp_ = -1;  // the app moves the caret itself
    backspaceSeen_ = false;
    DBG("  layout typed %u chars [%04X]", (unsigned)text.size(), text.empty() ? 0u : (unsigned)text[0]);
}

STDMETHODIMP CTextService::OnKeyDown(ITfContext* ctx, WPARAM wp, LPARAM lp, BOOL* eaten) {
    if (!eaten) return E_INVALIDARG;
    *eaten = FALSE;
    if (wp == VK_PACKET) return S_OK;  // Unicode input passes through untouched
    if (passVk_ && wp == passVk_) return S_OK;  // D19: our layout types it; the hook records it
    if (!IsContextUsable(ctx)) {
        // D18: no usable TSF context (some Win32 windows). With our layout active
        // the layout types every key except the vowel keys and `x`; those are
        // written here, from our memory of what the layout typed.
        UpdateLayoutAssist();
        if ((ctx && CompartmentIsSet(ctx, kCompartmentKeyboardDisabled)) || !engine_.LayoutAssist()) {
            Disarm();
            return S_OK;
        }
        const KeyInput key = MakeKey(wp, lp);
        if (engine_.WouldHandle(key)) {
            if (WriteWithoutContext(ctx, key)) *eaten = TRUE;
            else Disarm();
            return S_OK;
        }
        if (engine_.LayoutText(key).empty()) NoteUnhandledKey(wp);
        return S_OK;  // keys our layout types are recorded by the message hook
    }
    if (wp == VK_BACK && OwnsBackspace()) {
        CBackspaceSession* bs = new (std::nothrow) CBackspaceSession(this);
        if (!bs) return E_OUTOFMEMORY;
        HRESULT hrSession = E_FAIL;
        HRESULT hr = ctx->RequestEditSession(clientId_, bs, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
        bs->Release();
        if (SUCCEEDED(hr) && SUCCEEDED(hrSession)) *eaten = TRUE;
        else FlushPendingComposition();  // let the app delete it
        return S_OK;
    }
    UpdateLayoutAssist();
    KeyInput key = MakeKey(wp, lp);
    if (!engine_.WouldHandle(key)) {
        if (!IsModifierVk(wp)) FlushPendingComposition();  // our text is final before the app acts
        // keys our layout types are recorded by the message hook (exactly once)
        if (!(engine_.LayoutAssist() && !engine_.LayoutText(key).empty())) NoteUnhandledKey(wp);
        return S_OK;
    }
    CKeyEditSession* es = new (std::nothrow) CKeyEditSession(this, ctx, key);
    if (!es) return E_OUTOFMEMORY;
    HRESULT hrSession = E_FAIL;
    HRESULT hr = ctx->RequestEditSession(clientId_, es, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    const bool ran = SUCCEEDED(hr) && SUCCEEDED(hrSession);
    if (ran && es->eaten()) *eaten = TRUE;
    es->Release();
    if (!ran) {
        // D18: the app refused the edit (busy, locked) or writing failed. The key
        // must not reach the keyboard layout, which would type the matra even at
        // the start of a word: write it another way.
        DBG("edit session failed hr=%08lX session=%08lX: writing without context",
            (unsigned long)hr, (unsigned long)hrSession);
        if (WriteWithoutContext(ctx, key)) *eaten = TRUE;
    }
    if (!*eaten) Disarm();  // the key goes to the application unchanged
    return S_OK;
}

// Ends the open word composition now (sync), or as soon as TSF allows (async).
void CTextService::FlushPendingComposition() {
    if (!pendingComp_ || !pendingCompCtx_) return;
    ITfContext* ctx = pendingCompCtx_;
    ctx->AddRef();
    CEndCompositionSession* end = new (std::nothrow) CEndCompositionSession(this);
    if (end) {
        HRESULT hrEnd = E_FAIL;
        HRESULT hr = ctx->RequestEditSession(clientId_, end, TF_ES_SYNC | TF_ES_READWRITE, &hrEnd);
        if (FAILED(hr) || pendingComp_) {  // sync refused: let TSF run it when it can
            DBG("flush: sync hr=%08lX, falling back to async", (unsigned long)hr);
            ctx->RequestEditSession(clientId_, end, TF_ES_ASYNC | TF_ES_READWRITE, &hrEnd);
        }
        end->Release();
    }
    ctx->Release();
}

STDMETHODIMP CTextService::OnTestKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) {
    if (eaten) *eaten = FALSE;
    return S_OK;
}

STDMETHODIMP CTextService::OnKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) {
    if (eaten) *eaten = FALSE;
    return S_OK;
}

STDMETHODIMP CTextService::OnPreservedKey(ITfContext*, REFGUID, BOOL* eaten) {
    if (eaten) *eaten = FALSE;
    return S_OK;
}

// Writes text into the open word composition (or starts one), so screen
// readers announce it like IME input.
HRESULT CTextService::WriteAsComposition(TfEditCookie ec, ITfContext* ctx, const std::u16string& text,
                                         ITfRange** caretOut) {
    *caretOut = nullptr;
    // If the caret is still at the end of our open composition, append to it.
    if (pendingComp_ && pendingCompCtx_ == ctx) {
        HRESULT hrx = AppendToComposition(ec, ctx, text, caretOut);
        if (SUCCEEDED(hrx)) return hrx;
    }
    EndPendingComposition(ec);
    ITfInsertAtSelection* ins = nullptr;
    HRESULT hr = ctx->QueryInterface(IID_ITfInsertAtSelection, reinterpret_cast<void**>(&ins));
    if (FAILED(hr) || !ins) return E_FAIL;
    ITfRange* at = nullptr;
    hr = ins->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, &at);
    ins->Release();
    if (FAILED(hr) || !at) return E_FAIL;

    ITfContextComposition* cc = nullptr;
    ITfComposition* comp = nullptr;
    hr = ctx->QueryInterface(IID_ITfContextComposition, reinterpret_cast<void**>(&cc));
    if (SUCCEEDED(hr) && cc) {
        hr = cc->StartComposition(ec, at, static_cast<ITfCompositionSink*>(this), &comp);
        cc->Release();
    }
    at->Release();
    if (FAILED(hr) || !comp) return E_FAIL;

    ITfRange* range = nullptr;
    hr = comp->GetRange(&range);
    if (SUCCEEDED(hr) && range)
        hr = range->SetText(ec, 0, reinterpret_cast<const WCHAR*>(text.data()), static_cast<LONG>(text.size()));
    if (FAILED(hr) || !range) {
        SafeRelease(range);
        comp->EndComposition(ec);
        comp->Release();
        return E_FAIL;
    }
    range->Collapse(ec, TF_ANCHOR_END);
    TF_SELECTION ns = {};
    ns.range = range;
    ns.style.ase = TF_AE_NONE;
    ns.style.fInterimChar = FALSE;
    ctx->SetSelection(ec, 1, &ns);
    pendingComp_ = comp;  // ended by FlushPendingComposition (other keys, clicks, focus)
    SafeRelease(pendingCompCtx_);
    pendingCompCtx_ = ctx;
    pendingCompCtx_->AddRef();
    *caretOut = range;
    DBG("  wrote as composition");
    return S_OK;
}

void CTextService::EndPendingComposition(TfEditCookie ec) {
    if (!pendingComp_) return;
    ITfComposition* c = pendingComp_;
    pendingComp_ = nullptr;
    c->EndComposition(ec);
    c->Release();
    SafeRelease(pendingCompCtx_);
}

STDMETHODIMP CTextService::OnCompositionTerminated(TfEditCookie, ITfComposition* comp) {
    // The app ended our composition itself; the text stays.
    if (comp && comp == pendingComp_) {
        pendingComp_->Release();
        pendingComp_ = nullptr;
        SafeRelease(pendingCompCtx_);
    }
    return S_OK;
}

HRESULT CTextService::AppendToComposition(TfEditCookie ec, ITfContext* ctx, const std::u16string& text,
                                          ITfRange** caretOut) {
    ITfRange* comp = nullptr;
    if (FAILED(pendingComp_->GetRange(&comp)) || !comp) return E_FAIL;
    HRESULT hr = E_FAIL;
    TF_SELECTION sel = {};
    ULONG fetched = 0;
    ITfRange* end = nullptr;
    if (SUCCEEDED(ctx->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) && fetched == 1 &&
        SUCCEEDED(comp->Clone(&end)) && end) {
        end->Collapse(ec, TF_ANCHOR_END);
        BOOL atEnd = FALSE, empty = FALSE;
        sel.range->IsEmpty(ec, &empty);
        sel.range->IsEqualStart(ec, end, TF_ANCHOR_START, &atEnd);
        if (empty && atEnd) {
            hr = end->SetText(ec, 0, reinterpret_cast<const WCHAR*>(text.data()), static_cast<LONG>(text.size()));
            if (SUCCEEDED(hr)) {
                // the composition grows to cover the new text
                pendingComp_->ShiftEnd(ec, end);
                end->Collapse(ec, TF_ANCHOR_END);
                TF_SELECTION ns = {};
                ns.range = end;
                ns.style.ase = TF_AE_NONE;
                ns.style.fInterimChar = FALSE;
                ctx->SetSelection(ec, 1, &ns);
                *caretOut = end;
                end = nullptr;
                DBG("  appended to composition");
            }
        } else {
            hr = E_FAIL;
        }
    }
    SafeRelease(end);
    SafeRelease(sel.range);
    comp->Release();
    return hr;
}

// D12: how text is handed to the app.
//   Plain        TSF insert. IMM32 apps then receive WM_CHAR (screen readers speak).
//   Composition  one open TSF composition per word (WPF: NVDA follows compositions).
//   WmChar       posted WM_CHAR (Chromium: NVDA speaks only WM_CHAR there).
// The user can force one in Sulekhanee Settings (registry OutputMode).
CTextService::WriteMode CTextService::ChooseWriteMode(bool shadowContext, bool chromium) const {
    switch (prefOutputMode_) {
    case 1: return WriteMode::Plain;
    case 2: return shadowContext ? WriteMode::Plain : WriteMode::Composition;
    case 3: return WriteMode::WmChar;
    default: break;
    }
    if (chromium) return WriteMode::WmChar;
    if (shadowContext) return WriteMode::Plain;
    if (IsWmCharWindow(GetFocus())) return WriteMode::WmChar;
    return WriteMode::Composition;
}

// Windows whose own text handling gives screen readers the typed characters
// when they receive WM_CHAR (D12 in docs/DECISIONS.md; Word: TODO-VERIFY with 0.2.0).
bool CTextService::IsWmCharWindow(HWND h) {
    if (!h) return false;
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    return lstrcmpW(cls, L"_WwG") == 0;  // Microsoft Word document window
}

// Removes `count` characters before the caret and types `text`: Backspace
// keystrokes, then - once the app has taken the last one - `text` as WM_CHAR
// (PostTextAfterBackspace). Unicode keystrokes (VK_PACKET) lose their character
// in IMM32 windows (Edit, RichEdit, Scintilla, Word: seen in the live test, D32),
// and a WM_CHAR posted now would arrive before the Backspace.
bool CTextService::InjectReplace(unsigned count, const std::u16string& text, unsigned sc) {
    if (count == 0) return false;
    PostTextAfterBackspace();  // an earlier replacement still waiting: deliver it first
    std::vector<INPUT> in;
    auto add = [&](WORD vk, WORD scan, DWORD flags) {
        INPUT i = {};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = vk;
        i.ki.wScan = scan;
        i.ki.dwFlags = flags;
        in.push_back(i);
    };
    for (unsigned n = 0; n < count; ++n) {
        add(VK_BACK, static_cast<WORD>(MapVirtualKeyW(VK_BACK, MAPVK_VK_TO_VSC)), 0);
        add(VK_BACK, static_cast<WORD>(MapVirtualKeyW(VK_BACK, MAPVK_VK_TO_VSC)), KEYEVENTF_KEYUP);
    }
    injectedBackspaces_ += count;
    UINT sent = SendInput(static_cast<UINT>(in.size()), in.data(), sizeof(INPUT));
    DBG("  injected %u backspace(s), %u chars to follow, sent %u/%u", count, (unsigned)text.size(), sent,
        (unsigned)in.size());
    if (sent != in.size()) {
        injectedBackspaces_ = 0;
        return false;
    }
    afterBackspaceText_ = text;
    afterBackspaceHwnd_ = GetFocus();
    afterBackspaceSc_ = sc;
    return true;
}

void CTextService::PostTextAfterBackspace() {
    if (afterBackspaceText_.empty()) return;
    HWND h = afterBackspaceHwnd_;
    for (char16_t ch : afterBackspaceText_)
        PostMessageW(h, WM_CHAR, static_cast<WPARAM>(ch), 1 | (static_cast<LPARAM>(afterBackspaceSc_) << 16));
    DBG("  posted %u chars after the backspace", (unsigned)afterBackspaceText_.size());
    afterBackspaceText_.clear();
    afterBackspaceHwnd_ = nullptr;
}

ITfContext* CTextService::FocusContext() const {
    if (!threadMgr_) return nullptr;
    ITfDocumentMgr* dm = nullptr;
    if (FAILED(threadMgr_->GetFocus(&dm)) || !dm) return nullptr;
    ITfContext* c = nullptr;
    if (FAILED(dm->GetTop(&c))) c = nullptr;
    dm->Release();
    return c;
}

// D18: a key the engine handles, written without a TSF edit session. The text
// before the caret comes from an Edit/RichEdit control or from our memory (what
// we and our layout typed in this window). The characters are posted as WM_CHAR
// to the focused window: posted messages are read before keystrokes still in
// the queue, so fast typing keeps its order (SendInput would not).
bool CTextService::WriteWithoutContext(ITfContext* ctx, const KeyInput& key) {
    HWND focus = GetFocus();
    if (!focus) return false;
    const bool continues = armed_ && ctx == armedCtx_ && !recent_.empty();
    std::u16string before;
    if (!ReadBeforeFromControl(&before) && continues)
        before = recent_.substr(recent_.size() > 2 ? recent_.size() - 2 : 0);
    const KeyResult res = engine_.OnKey(key, before);
    DBG("WriteWithoutContext sc=%02X before=%u chars [%04X] -> handled=%d out=%u chars [%04X]", key.sc,
        (unsigned)before.size(), before.empty() ? 0u : (unsigned)before.back(), res.handled,
        (unsigned)res.text.size(), res.text.empty() ? 0u : (unsigned)res.text[0]);
    if (!res.handled) return false;
    bool ok = true;
    if (res.deleteBefore) {
        ok = InjectReplace(res.deleteBefore, res.text, key.sc);
    } else {
        for (char16_t ch : res.text)
            if (!PostMessageW(focus, WM_CHAR, static_cast<WPARAM>(ch), 1 | (static_cast<LPARAM>(key.sc) << 16)))
                ok = false;
    }
    if (!ok) {
        engine_.Reset();
        return false;
    }
    if (!continues) {
        SafeRelease(armedCtx_);
        armedCtx_ = ctx;
        if (armedCtx_) armedCtx_->AddRef();
        recent_.clear();
        runStartAcp_ = -1;
    }
    recent_.erase(recent_.size() - std::min<size_t>(res.deleteBefore, recent_.size()));
    recent_ += res.text;
    if (recent_.size() > 8) recent_.erase(0, recent_.size() - 8);
    armed_ = true;
    typedHwnd_ = focus;
    lastAcp_ = -1;  // the app moves the caret itself
    backspaceSeen_ = false;
    return true;
}

void CTextService::LoadPreferences() {
    prefOutputMode_ = 0;
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Sulekhanee\\NativeKeyboard", 0, KEY_READ, &k) ==
        ERROR_SUCCESS) {
        DWORD v = 0, cb = sizeof(v), type = 0;
        if (RegQueryValueExW(k, L"OutputMode", nullptr, &type, reinterpret_cast<BYTE*>(&v), &cb) ==
                ERROR_SUCCESS && type == REG_DWORD && v <= 3)
            prefOutputMode_ = v;
        RegCloseKey(k);
    }
}

// D21: the user's own keys, written by Sulekhanee Settings. Read when the text
// service starts and whenever a window gets the focus, only if the file changed.
void CTextService::LoadMyKeys() {
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    std::wstring path = std::wstring(appdata) + L"\\Sulekhanee\\keys_" + ProductId() + L".txt";
    WIN32_FILE_ATTRIBUTE_DATA fa = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa)) {
        if (myKeysLoaded_) {  // the file was removed: back to the normal keys
            engine_.SetCustomKeys({});
            myKeysLoaded_ = false;
            myKeysTime_ = {};
        }
        return;
    }
    if (myKeysLoaded_ && CompareFileTime(&fa.ftLastWriteTime, &myKeysTime_) == 0) return;
    if (fa.nFileSizeHigh || fa.nFileSizeLow > 256 * 1024) return;  // not ours
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;  // being written: try again at the next focus change
    std::string data(fa.nFileSizeLow, '\0');
    DWORD got = 0;
    BOOL ok = data.empty() || ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr);
    CloseHandle(f);
    if (!ok) return;
    data.resize(got);
    engine_.SetCustomKeys(sulekhani::ParseCustomKeys(data, nullptr));
    myKeysTime_ = fa.ftLastWriteTime;
    myKeysLoaded_ = true;
    DBG("my keys loaded from %ls", path.c_str());
}

bool CTextService::IsChromiumWindow(HWND h) {
    if (!h) return false;
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    return wcsncmp(cls, L"Chrome_", 7) == 0;  // Chrome_WidgetWin_*, Chrome_RenderWidgetHostHWND
}

// Up to two characters before the caret of the focused Edit / RichEdit control
// (IMM32 apps such as Notepad-style editors). False if not such a control or
// if text is selected.
bool CTextService::ReadBeforeFromControl(std::u16string* out) const {
    HWND h = GetFocus();
    if (!h) return false;
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    wchar_t up[64];
    lstrcpynW(up, cls, 64);
    CharUpperBuffW(up, lstrlenW(up));
    const bool rich = wcsstr(up, L"RICHEDIT") != nullptr;
    const bool edit = lstrcmpW(up, L"EDIT") == 0;
    if (!rich && !edit) return false;
    DWORD s = 0, e = 0;
    SendMessageW(h, EM_GETSEL, reinterpret_cast<WPARAM>(&s), reinterpret_cast<LPARAM>(&e));
    if (s != e) return false;
    out->clear();
    if (s == 0) return true;
    wchar_t buf[3] = {};
    if (rich) {
        struct { LONG cpMin, cpMax; LPWSTR text; } tr = {static_cast<LONG>(s >= 2 ? s - 2 : 0), static_cast<LONG>(s), buf};
        LRESULT n = SendMessageW(h, WM_USER + 75 /*EM_GETTEXTRANGE*/, 0, reinterpret_cast<LPARAM>(&tr));
        if (n < 0 || n > 2) return false;
        out->assign(reinterpret_cast<const char16_t*>(buf), static_cast<size_t>(n));
    } else {
        // Edit: read the text up to the caret (s characters)
        std::wstring all(static_cast<size_t>(s) + 1, L'\0');
        int n = GetWindowTextW(h, &all[0], static_cast<int>(s) + 1);
        if (n <= 0) return false;
        size_t from = n >= 2 ? static_cast<size_t>(n) - 2 : 0;
        out->assign(reinterpret_cast<const char16_t*>(all.data() + from), static_cast<size_t>(n) - from);
    }
    DBG("  read before caret from %ls: %u chars", cls, (unsigned)out->size());
    return true;
}

bool CTextService::OwnsBackspace() const {
    // Plain Backspace while our word composition is open (Ctrl/Alt+Backspace go to the app).
    return pendingComp_ && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0;
}

// Backspace inside our open composition: remove its last character, like an
// IME does. Apps may otherwise delete the whole composition (WPF does).
HRESULT CTextService::DoCompositionBackspace(TfEditCookie ec) {
    if (!pendingComp_ || !pendingCompCtx_) return E_FAIL;
    ITfRange* comp = nullptr;
    if (FAILED(pendingComp_->GetRange(&comp)) || !comp) return E_FAIL;
    ITfRange* last = nullptr;
    HRESULT hr = comp->Clone(&last);
    if (SUCCEEDED(hr) && last) {
        last->Collapse(ec, TF_ANCHOR_END);
        LONG moved = 0;
        hr = last->ShiftStart(ec, -1, &moved, nullptr);
        if (SUCCEEDED(hr) && moved == -1) {
            hr = last->SetText(ec, 0, L"", 0);
            last->Collapse(ec, TF_ANCHOR_END);
            TF_SELECTION ns = {};
            ns.range = last;
            ns.style.ase = TF_AE_NONE;
            ns.style.fInterimChar = FALSE;
            pendingCompCtx_->SetSelection(ec, 1, &ns);
            if (!recent_.empty()) recent_.pop_back();
            if (lastAcp_ > 0) --lastAcp_;
            engine_.Reset();
            DBG("  backspace inside composition");
        } else {
            hr = E_FAIL;
        }
    }
    SafeRelease(last);
    BOOL empty = FALSE;
    comp->IsEmpty(ec, &empty);
    comp->Release();
    if (empty || FAILED(hr)) {
        EndPendingComposition(ec);
        if (recent_.empty()) Disarm();
    }
    return hr;
}

HRESULT CTextService::ReadCaret(TfEditCookie ec, ITfContext* ctx, CaretInfo* ci) {
    TF_SELECTION sel = {};
    ULONG fetched = 0;
    HRESULT hr = ctx->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched);
    if (FAILED(hr) || fetched != 1 || !sel.range) {
        SafeRelease(sel.range);
        return FAILED(hr) ? hr : E_FAIL;
    }
    BOOL empty = FALSE;
    if (FAILED(sel.range->IsEmpty(ec, &empty))) empty = FALSE;
    LONG acp = RangeStartAcp(sel.range);

    // What the context shows around the caret.
    std::u16string docBefore;
    bool hasAfter = false;
    {
        ITfRange* r = nullptr;
        if (SUCCEEDED(sel.range->Clone(&r)) && r) {
            LONG moved = 0;
            WCHAR buf[2];
            ULONG cch = 0;
            if (SUCCEEDED(r->ShiftStart(ec, -2, &moved, nullptr)) &&
                SUCCEEDED(r->GetText(ec, 0, buf, 2, &cch)) && cch <= 2)
                docBefore.assign(reinterpret_cast<const char16_t*>(buf), cch);
            r->Release();
        }
        r = nullptr;
        if (SUCCEEDED(sel.range->Clone(&r)) && r) {
            LONG moved = 0;
            if (SUCCEEDED(r->ShiftEnd(ec, 1, &moved, nullptr)) && moved > 0) hasAfter = true;
            r->Release();
        }
    }
    // IMM32-based apps (Notepad, edit controls, most Win32 programs) get the
    // text handed over right after each write, so the context is empty again
    // at the next key. Then only our own memory of what we wrote can tell what
    // is before the caret; mouse clicks and other keys clear that memory.
    // TSF marks such contexts as transitory; an empty real document is not.
    bool transitory = false;
    {
        TF_STATUS st = {};
        if (SUCCEEDED(ctx->GetStatus(&st))) transitory = (st.dwStaticFlags & TF_SS_TRANSITORY) != 0;
    }
    const bool shadowContext = transitory || (docBefore.empty() && !hasAfter && acp < 0);

    // D11: the text actually before the caret decides (a consonant there gives
    // a matra, even after a click or arrow key). Documents: read from TSF.
    // IMM32 apps: read from an Edit/RichEdit control, else our own memory.
    // Chromium windows (Chrome, Edge, Electron apps): NVDA announces only
    // WM_CHAR there, so the text goes as WM_CHAR (D12). Chromium updates its
    // TSF document later, so within a run our own memory gives the text before
    // the caret.
    // (Chromium reports its context as transitory, but it does hold the text.)
    const bool chromium = IsChromiumWindow(GetFocus());
    const bool memoryMode = shadowContext || chromium;
    bool continues = false;  // same run of our own writing
    std::u16string before;
    if (armed_ && ctx == armedCtx_ && empty)
        continues = memoryMode ? !recent_.empty() : CaretMatches(acp);
    if (empty) {
        if (chromium) {
            before = continues ? recent_.substr(recent_.size() > 2 ? recent_.size() - 2 : 0) : docBefore;
        } else if (!shadowContext) {
            before = docBefore;
            // D39: a cell editor that has just opened may not show its first character yet
            if (before.empty() && continues && IsExcelWindow(GetFocus()))
                before = recent_.substr(recent_.size() > 2 ? recent_.size() - 2 : 0);
        } else if (ReadBeforeFromControl(&before)) {
            // Edit / RichEdit control told us
        } else if (continues) {
            before = recent_.substr(recent_.size() > 2 ? recent_.size() - 2 : 0);
        } else {
            before = docBefore;  // empty in IMM32 apps; real text where the context holds it
        }
    }
    ci->sel = sel.range;
    ci->empty = empty;
    ci->acp = acp;
    ci->shadow = shadowContext;
    ci->chromium = chromium;
    ci->continues = continues;
    ci->before = before;
    return S_OK;
}

// D19: would our keyboard layout type exactly what the engine writes here?
bool CTextService::LayoutGivesSame(const KeyInput& key, std::u16string_view before) const {
    sulekhani::Engine trial(engine_);  // a copy: the preview changes no state
    const KeyResult res = trial.OnKey(key, before);
    return res.handled && res.deleteBefore == 0 && res.text == engine_.LayoutText(key);
}

HRESULT CTextService::PreviewKey(TfEditCookie ec, ITfContext* ctx, const KeyInput& key, bool* pass) {
    *pass = false;
    CaretInfo ci;
    HRESULT hr = ReadCaret(ec, ctx, &ci);
    if (FAILED(hr)) return hr;
    ci.sel->Release();
    if (ci.empty && LayoutGivesSame(key, ci.before)) {
        *pass = true;
        passBefore_ = ci.before;
    }
    return S_OK;
}

// D19: the app got the key itself and our layout typed it; remember it like
// our own writing and let the engine see it (inherent `a` state).
void CTextService::CommitPassThrough(const KeyInput& key) {
    ITfContext* c = FocusContext();
    RecordTyped(c, engine_.LayoutText(key));
    SafeRelease(c);
    engine_.OnKey(key, passBefore_);
    passVk_ = 0;
    DBG("  passed to the layout: vk=%02X", key.vk);
}

HRESULT CTextService::DoKey(TfEditCookie ec, ITfContext* ctx, const KeyInput& key, bool* eaten) {
    *eaten = false;
    if (pendingComp_ && pendingCompCtx_ != ctx) EndPendingComposition(ec);
    CaretInfo ci;
    HRESULT hr = ReadCaret(ec, ctx, &ci);
    if (FAILED(hr)) return hr;
    TF_SELECTION sel = {};
    sel.range = ci.sel;
    const BOOL empty = ci.empty;
    (void)empty;  // used by the debug log
    const LONG acp = ci.acp;
    const bool shadowContext = ci.shadow;
    const bool chromium = ci.chromium;
    const bool continues = ci.continues;
    const std::u16string& before = ci.before;
    KeyResult res = engine_.OnKey(key, before);
    DBG("DoKey sc=%02X sh=%u ctx=%p armedCtx=%p armed=%d empty=%d shadow=%d acp=%ld last=%ld run=%ld bs=%d "
        "before=%u chars [%04X %04X] -> handled=%d out=%u chars [%04X]",
        key.sc, key.shift, (void*)ctx, (void*)armedCtx_, armed_, (int)empty, (int)shadowContext, acp,
        lastAcp_, runStartAcp_, backspaceSeen_, (unsigned)before.size(),
        before.size() > 1 ? (unsigned)before[before.size() - 2] : 0u,
        before.empty() ? 0u : (unsigned)before.back(), res.handled, (unsigned)res.text.size(),
        res.text.empty() ? 0u : (unsigned)res.text[0]);
    if (!res.handled) {
        sel.range->Release();
        return S_OK;
    }

    ITfRange* caret = sel.range;  // owns the reference from GetSelection
    ITfRange* composed = nullptr;
    // How the text reaches the app (D12): screen readers announce typed text
    // only in some ways, and apps accept text only in some ways.
    const WriteMode mode = ChooseWriteMode(shadowContext, chromium);
    // Extension key: remove the character it replaces. In a document the TSF
    // range can be edited; in IMM32 / WM_CHAR apps a Backspace keystroke is
    // sent, and the new text follows it as Unicode keystrokes (same queue, so
    // the order is kept).
    bool injected = false;
    if (res.deleteBefore) {
        if (mode == WriteMode::Composition || (mode == WriteMode::Plain && !shadowContext)) {
            ITfRange* del = nullptr;
            LONG moved = 0;
            if (SUCCEEDED(sel.range->Clone(&del)) && del &&
                SUCCEEDED(del->ShiftStart(ec, -static_cast<LONG>(res.deleteBefore), &moved, nullptr)) && moved < 0)
                del->SetText(ec, 0, L"", 0);
            SafeRelease(del);
        } else {
            injected = InjectReplace(res.deleteBefore, res.text, key.sc);
        }
    }
    bool posted = false;
    if (!injected && !res.text.empty() && mode == WriteMode::WmChar) {
        HWND focus = GetFocus();
        posted = focus != nullptr;
        for (char16_t ch : res.text)
            if (!posted || !PostMessageW(focus, WM_CHAR, static_cast<WPARAM>(ch), 1 | (static_cast<LPARAM>(key.sc) << 16)))
                posted = false;
        DBG("  posted %u WM_CHAR ok=%d", (unsigned)res.text.size(), (int)posted);
    }
    if (injected || posted) {
        // The app inserts the characters when it handles the messages.
    } else if (!res.text.empty() && mode == WriteMode::Composition &&
        SUCCEEDED(WriteAsComposition(ec, ctx, res.text, &composed))) {
        caret->Release();
        caret = composed;
    } else if (!res.text.empty()) {
        ITfInsertAtSelection* ins = nullptr;
        hr = ctx->QueryInterface(IID_ITfInsertAtSelection, reinterpret_cast<void**>(&ins));
        ITfRange* inserted = nullptr;
        if (SUCCEEDED(hr) && ins) {
            hr = ins->InsertTextAtSelection(ec, 0, reinterpret_cast<const WCHAR*>(res.text.data()),
                                            static_cast<LONG>(res.text.size()), &inserted);
            ins->Release();
        }
        if (FAILED(hr) || !inserted) {
            SafeRelease(inserted);
            caret->Release();
            engine_.Reset();
            return FAILED(hr) ? hr : E_FAIL;
        }
        caret->Release();
        caret = inserted;
        caret->Collapse(ec, TF_ANCHOR_END);
        TF_SELECTION ns = {};
        ns.range = caret;
        ns.style.ase = TF_AE_NONE;
        ns.style.fInterimChar = FALSE;
        ctx->SetSelection(ec, 1, &ns);
    }

    if (!continues) {  // a new run starts here (engine state is kept: it just ran)
        SafeRelease(armedCtx_);
        armedCtx_ = ctx;
        armedCtx_->AddRef();
        runStartAcp_ = acp;  // caret before this run's first write
        recent_.clear();
    }
    recent_.erase(recent_.size() - std::min<size_t>(res.deleteBefore, recent_.size()));
    recent_ += res.text;
    if (recent_.size() > 8) recent_.erase(0, recent_.size() - 8);
    armed_ = true;
    typedHwnd_ = GetFocus();
    lastAcp_ = RangeStartAcp(caret);
    DBG("  wrote, caret acp now %ld", lastAcp_);
    backspaceSeen_ = false;
    caret->Release();
    *eaten = true;
    return S_OK;
}

// ---------------------------------------------------------------------------
// ITfThreadMgrEventSink: any document focus change ends the syllable (R3.3).

STDMETHODIMP CTextService::OnInitDocumentMgr(ITfDocumentMgr*) { return S_OK; }
STDMETHODIMP CTextService::OnUninitDocumentMgr(ITfDocumentMgr*) { return S_OK; }
STDMETHODIMP CTextService::OnSetFocus(ITfDocumentMgr* f, ITfDocumentMgr* p) {
    (void)f;
    (void)p;
    DBG("ThreadMgr OnSetFocus %p <- %p", (void*)f, (void*)p);
    FlushPendingComposition();
    DisarmForFocusChange();
    LoadMyKeys();  // D21: changes saved in Settings work when a window gets the focus
    return S_OK;
}
STDMETHODIMP CTextService::OnPushContext(ITfContext*) { return S_OK; }
STDMETHODIMP CTextService::OnPopContext(ITfContext*) {
    DisarmForFocusChange();
    return S_OK;
}
