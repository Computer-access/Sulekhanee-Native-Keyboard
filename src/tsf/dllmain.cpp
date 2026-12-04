// COM entry points, class factory and self-registration (Step 4).
#include <windows.h>
#include <msctf.h>
#include <olectl.h>

#include <new>

#include "product.h"
#include "textservice.h"

namespace {

HINSTANCE g_hInst = nullptr;
LONG g_dllRefs = 0;  // module lock count (required by COM)

// TSF category GUIDs, defined locally so registration does not depend on libuuid.
// {34745C63-B2F0-4784-8B67-5E12C8701A31} GUID_TFCAT_TIP_KEYBOARD
constexpr GUID kCatTipKeyboard = {0x34745C63, 0xB2F0, 0x4784, {0x8B, 0x67, 0x5E, 0x12, 0xC8, 0x70, 0x1A, 0x31}};
// {13A016DF-560B-46CD-947A-4C3AF1E0E35D} GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT
constexpr GUID kCatImmersive = {0x13A016DF, 0x560B, 0x46CD, {0x94, 0x7A, 0x4C, 0x3A, 0xF1, 0xE0, 0xE3, 0x5D}};
// {25504FB4-7BAB-4BC1-9C69-CF81890F0EF5} GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT
constexpr GUID kCatSystray = {0x25504FB4, 0x7BAB, 0x4BC1, {0x9C, 0x69, 0xCF, 0x81, 0x89, 0x0F, 0x0E, 0xF5}};
// {49D2F9CF-1F5E-11D7-A6D3-00065B84435C} GUID_TFCAT_TIPCAP_UIELEMENTENABLED
constexpr GUID kCatUiElement = {0x49D2F9CF, 0x1F5E, 0x11D7, {0xA6, 0xD3, 0x00, 0x06, 0x5B, 0x84, 0x43, 0x5C}};

const GUID* const kCategories[] = {&kCatTipKeyboard, &kCatImmersive, &kCatSystray, &kCatUiElement};

class CClassFactory final : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppv = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { DllAddRef(); return 2; }   // static object
    STDMETHODIMP_(ULONG) Release() override { DllRelease(); return 1; }
    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        *ppv = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        CTextService* svc = new (std::nothrow) CTextService();
        if (!svc) return E_OUTOFMEMORY;
        HRESULT hr = svc->QueryInterface(riid, ppv);
        svc->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL lock) override {
        if (lock) DllAddRef(); else DllRelease();
        return S_OK;
    }
};

CClassFactory g_factory;

// ---- registration helpers --------------------------------------------------

// out must hold at least 64 characters ("Software\Classes\CLSID\" + 38).
bool ClsidKeyPath(wchar_t* out, size_t cch) {
    wchar_t guid[40];
    if (cch < 64 || !StringFromGUID2(product::kClsid, guid, 40)) return false;
    wsprintfW(out, L"Software\\Classes\\CLSID\\%s", guid);
    return true;
}

LONG SetStringValue(HKEY key, const wchar_t* name, const wchar_t* value) {
    return RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value),
                          static_cast<DWORD>((lstrlenW(value) + 1) * sizeof(wchar_t)));
}

HRESULT RegisterComServer() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_hInst, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return HRESULT_FROM_WIN32(GetLastError());
    wchar_t keyPath[128];
    if (!ClsidKeyPath(keyPath, 128)) return E_FAIL;

    HKEY clsidKey = nullptr, inproc = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, keyPath, 0, nullptr, 0, KEY_WRITE, nullptr,
                              &clsidKey, nullptr);
    if (rc != ERROR_SUCCESS) return HRESULT_FROM_WIN32(rc);
    rc = SetStringValue(clsidKey, nullptr, product::kDescription);
    if (rc == ERROR_SUCCESS)
        rc = RegCreateKeyExW(clsidKey, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr,
                             &inproc, nullptr);
    if (rc == ERROR_SUCCESS) rc = SetStringValue(inproc, nullptr, path);
    if (rc == ERROR_SUCCESS) rc = SetStringValue(inproc, L"ThreadingModel", L"Apartment");
    if (inproc) RegCloseKey(inproc);
    RegCloseKey(clsidKey);
    return rc == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(rc);
}

void UnregisterComServer() {
    wchar_t keyPath[128];
    if (ClsidKeyPath(keyPath, 128)) RegDeleteTreeW(HKEY_LOCAL_MACHINE, keyPath);
}

HRESULT RegisterProfile() {
    ITfInputProcessorProfileMgr* mgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&mgr));
    if (FAILED(hr)) return hr;
    // D16: our keyboard layout DLL (installed before this registration) replaces
    // the US layout while this keyboard is active, so every key is typed by a
    // real Windows layout, as with MSKLC. Without it: no substitute (as 0.2.0).
    HKL hkl = LoadKeyboardLayoutW(product::kKlid, KLF_NOTELLSHELL);
    if (hkl && HIWORD(reinterpret_cast<DWORD_PTR>(hkl)) != product::kLayoutHkl) hkl = nullptr;
    // No icon yet: Windows shows the language abbreviation in the input indicator.
    hr = mgr->RegisterProfile(product::kClsid, product::kLangId, product::kProfile,
                              product::kDescription, lstrlenW(product::kDescription),
                              nullptr, 0, 0, hkl, 0, TRUE, 0);
    mgr->Release();
    return hr;
}

void UnregisterProfile() {
    ITfInputProcessorProfileMgr* mgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfInputProcessorProfileMgr,
                                   reinterpret_cast<void**>(&mgr)))) {
        mgr->UnregisterProfile(product::kClsid, product::kLangId, product::kProfile, 0);
        mgr->Release();
    }
}

HRESULT RegisterCategories() {
    ITfCategoryMgr* cat = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfCategoryMgr, reinterpret_cast<void**>(&cat));
    if (FAILED(hr)) return hr;
    for (const GUID* g : kCategories) {
        hr = cat->RegisterCategory(product::kClsid, *g, product::kClsid);
        if (FAILED(hr)) break;
    }
    cat->Release();
    return hr;
}

void UnregisterCategories() {
    ITfCategoryMgr* cat = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfCategoryMgr, reinterpret_cast<void**>(&cat)))) {
        for (const GUID* g : kCategories)
            cat->UnregisterCategory(product::kClsid, *g, product::kClsid);
        cat->Release();
    }
}

// TSF's unregister functions leave empty keys (Category, LanguageProfile\0x....)
// under HKLM\SOFTWARE\Microsoft\CTF\TIP\{clsid}; the installer would then think
// the keyboard is still installed. Remove the whole key (64-bit view).
void RemoveTipKey() {
    wchar_t clsid[40];
    if (!StringFromGUID2(product::kClsid, clsid, 40)) return;
    wchar_t path[96] = L"SOFTWARE\\Microsoft\\CTF\\TIP\\";
    lstrcatW(path, clsid);
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS) {
        RegDeleteTreeW(k, nullptr);
        RegCloseKey(k);
    }
    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, path, KEY_WOW64_64KEY, 0);
}

void UnregisterAll() {
    UnregisterCategories();
    UnregisterProfile();
    UnregisterComServer();
    RemoveTipKey();
}

struct ComInit {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComInit() { if (SUCCEEDED(hr)) CoUninitialize(); }
};

}  // namespace

const sulekhani::LayoutDef& ProductLayout() { return product::Layout(); }
unsigned ProductLayoutHkl() { return product::kLayoutHkl; }
const wchar_t* ProductId() { return product::kId; }

void DllAddRef() { InterlockedIncrement(&g_dllRefs); }
void DllRelease() { InterlockedDecrement(&g_dllRefs); }

extern "C" BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = inst;
        DisableThreadLibraryCalls(inst);
    }
    return TRUE;
}

extern "C" HRESULT __stdcall DllGetClassObject(REFCLSID clsid, REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (!IsEqualCLSID(clsid, product::kClsid)) return CLASS_E_CLASSNOTAVAILABLE;
    return g_factory.QueryInterface(riid, ppv);
}

extern "C" HRESULT __stdcall DllCanUnloadNow() { return g_dllRefs == 0 ? S_OK : S_FALSE; }

extern "C" HRESULT __stdcall DllRegisterServer() {
    ComInit com;
    HRESULT hr = RegisterComServer();
    if (SUCCEEDED(hr)) hr = RegisterProfile();
    if (SUCCEEDED(hr)) hr = RegisterCategories();
    if (FAILED(hr)) {
        UnregisterAll();
        return SELFREG_E_CLASS;
    }
    return S_OK;
}

extern "C" HRESULT __stdcall DllUnregisterServer() {
    ComInit com;
    UnregisterAll();
    return S_OK;
}
