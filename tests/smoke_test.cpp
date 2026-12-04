// COM smoke test without registration: loads a DLL, creates the text service
// through DllGetClassObject, activates it on a real TSF thread manager (key
// sink advise), deactivates it, and checks DllCanUnloadNow.
//   smoke_test.exe build\SULEKHANI_KN64.dll
#include <windows.h>
#include <msctf.h>

#include <cstdio>

#include "../src/tsf/tsf_compat.h"

typedef HRESULT(__stdcall* GetClassObjectFn)(REFCLSID, REFIID, void**);
typedef HRESULT(__stdcall* CanUnloadFn)();

static int fail(const char* what, HRESULT hr) {
    std::printf("FAIL %s (hr=0x%08lX)\n", what, static_cast<unsigned long>(hr));
    return 1;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::printf("usage: smoke_test <dll> <clsid>\n");
        return 2;
    }
    CLSID clsid;
    if (FAILED(CLSIDFromString(argv[2], &clsid))) return fail("CLSIDFromString", E_INVALIDARG);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) return fail("LoadLibrary", HRESULT_FROM_WIN32(GetLastError()));
    auto getCo = reinterpret_cast<GetClassObjectFn>(GetProcAddress(dll, "DllGetClassObject"));
    auto canUnload = reinterpret_cast<CanUnloadFn>(GetProcAddress(dll, "DllCanUnloadNow"));
    if (!getCo || !canUnload || !GetProcAddress(dll, "DllRegisterServer") ||
        !GetProcAddress(dll, "DllUnregisterServer"))
        return fail("exports", E_FAIL);

    IClassFactory* cf = nullptr;
    GUID wrong = {};
    if (getCo(wrong, IID_IClassFactory, reinterpret_cast<void**>(&cf)) != CLASS_E_CLASSNOTAVAILABLE)
        return fail("wrong CLSID rejected", E_FAIL);
    HRESULT hr = getCo(clsid, IID_IClassFactory, reinterpret_cast<void**>(&cf));
    if (FAILED(hr)) return fail("DllGetClassObject", hr);

    ITfTextInputProcessorEx* tip = nullptr;
    hr = cf->CreateInstance(nullptr, kIID_ITfTextInputProcessorEx, reinterpret_cast<void**>(&tip));
    cf->Release();
    if (FAILED(hr)) return fail("CreateInstance(ITfTextInputProcessorEx)", hr);

    ITfKeyEventSink* ks = nullptr;
    hr = tip->QueryInterface(IID_ITfKeyEventSink, reinterpret_cast<void**>(&ks));
    if (FAILED(hr)) return fail("QI ITfKeyEventSink", hr);
    ITfThreadMgrEventSink* ts = nullptr;
    hr = tip->QueryInterface(IID_ITfThreadMgrEventSink, reinterpret_cast<void**>(&ts));
    if (FAILED(hr)) return fail("QI ITfThreadMgrEventSink", hr);
    ts->Release();

    ITfThreadMgr* tm = nullptr;
    hr = CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgr,
                          reinterpret_cast<void**>(&tm));
    if (FAILED(hr)) return fail("CoCreate ThreadMgr", hr);
    TfClientId appCid = 0;
    hr = tm->Activate(&appCid);
    if (FAILED(hr)) return fail("ThreadMgr Activate", hr);
    // A client id bound to the TIP's CLSID, as TSF gives a registered TIP.
    ITfClientId* cidMgr = nullptr;
    hr = tm->QueryInterface(IID_ITfClientId, reinterpret_cast<void**>(&cidMgr));
    if (FAILED(hr)) return fail("QI ITfClientId", hr);
    TfClientId cid = 0;
    hr = cidMgr->GetClientId(clsid, &cid);
    cidMgr->Release();
    if (FAILED(hr)) return fail("GetClientId", hr);

    // Unregistered TIPs: TSF refuses the key sink (E_INVALIDARG). Report and
    // stop here; the registered DLL is tested on Windows (A1-A6).
    {
        ITfKeystrokeMgr* ksm = nullptr;
        tm->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&ksm));
        HRESULT direct = ksm ? ksm->AdviseKeyEventSink(cid, ks, TRUE) : E_FAIL;
        if (SUCCEEDED(direct)) ksm->UnadviseKeyEventSink(cid);
        if (ksm) ksm->Release();
        if (FAILED(direct)) {
            std::printf("note: TSF refuses key sink for an unregistered CLSID (hr=0x%08lX)\n",
                        static_cast<unsigned long>(direct));
            hr = tip->ActivateEx(tm, cid, 0);
            if (hr != direct) return fail("ActivateEx should report the same error", hr);
            tip->Deactivate();  // must be safe after a failed activation
            tm->Deactivate();
            tm->Release();
            ks->Release();
            tip->Release();
            if (canUnload() != S_OK) return fail("DllCanUnloadNow after release", S_FALSE);
            FreeLibrary(dll);
            CoUninitialize();
            std::printf("OK (partial) %ls\n", argv[1]);
            return 0;
        }
    }
    hr = tip->ActivateEx(tm, cid, 0);
    if (FAILED(hr)) return fail("TIP ActivateEx", hr);

    // No focused context: keys must not be eaten.
    BOOL eaten = TRUE;
    hr = ks->OnTestKeyDown(nullptr, 'K', (0x25 << 16) | 1, &eaten);
    if (FAILED(hr) || eaten) return fail("OnTestKeyDown(null ctx) not eaten", hr);

    hr = tip->Deactivate();
    if (FAILED(hr)) return fail("TIP Deactivate", hr);
    // Activate twice to check re-activation after Deactivate.
    hr = tip->ActivateEx(tm, cid, 0);
    if (FAILED(hr)) return fail("TIP re-ActivateEx", hr);
    tip->Deactivate();
    tm->Deactivate();
    tm->Release();
    ks->Release();
    tip->Release();

    if (canUnload() != S_OK) return fail("DllCanUnloadNow after release", S_FALSE);
    FreeLibrary(dll);
    CoUninitialize();
    std::printf("OK %ls\n", argv[1]);
    return 0;
}
