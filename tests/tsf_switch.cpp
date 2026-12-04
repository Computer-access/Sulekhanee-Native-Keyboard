// Test helper: read or switch the active keyboard for the whole session.
//   tsf_switch.exe get                 -> prints "type lang {clsid} {profile} hkl"
//   tsf_switch.exe set kn|sa           -> activates the Sulekhani profile
//   tsf_switch.exe restore <5 fields>  -> activates a profile printed by "get"
#include <windows.h>
#include <msctf.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef TF_IPPMF_FORSESSION
#define TF_IPPMF_FORSESSION 0x20000000
#endif
#ifndef TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE
#define TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE 0x00000004
#endif

static const GUID kTipKeyboard = {0x34745C63, 0xB2F0, 0x4784, {0x8B, 0x67, 0x5E, 0x12, 0xC8, 0x70, 0x1A, 0x31}};

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ITfInputProcessorProfileMgr* pm = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr, (void**)&pm);
    if (FAILED(hr)) return 1;
    std::wstring cmd = argv[1];
    if (cmd == L"get") {
        TF_INPUTPROCESSORPROFILE p = {};
        hr = pm->GetActiveProfile(kTipKeyboard, &p);
        if (FAILED(hr)) return 1;
        wchar_t c[40], g[40];
        StringFromGUID2(p.clsid, c, 40);
        StringFromGUID2(p.guidProfile, g, 40);
        std::wprintf(L"%lu %u %ls %ls %p\n", p.dwProfileType, p.langid, c, g, (void*)p.hkl);
        return 0;
    }
    DWORD type = TF_PROFILETYPE_INPUTPROCESSOR;
    LANGID lang = 0;
    CLSID clsid = {};
    GUID prof = {};
    HKL hkl = nullptr;
    if (cmd == L"set" && argc >= 3) {
        bool sa = std::wstring(argv[2]) == L"sa";
        lang = sa ? 0x044F : 0x044B;
        CLSIDFromString(sa ? L"{321F08CD-7B06-4D4A-B1C9-B0A2D5A86009}" : L"{C6DFA4E9-8238-4725-A2C9-8C76981EDBB7}", &clsid);
        CLSIDFromString(sa ? L"{EF500F14-252D-46B6-BD33-83DCE1260A13}" : L"{39EF67C7-62E2-445D-801D-AAA74C6C7D2E}", &prof);
    } else if (cmd == L"restore" && argc >= 7) {
        type = wcstoul(argv[2], nullptr, 10);
        lang = (LANGID)wcstoul(argv[3], nullptr, 10);
        CLSIDFromString(argv[4], &clsid);
        CLSIDFromString(argv[5], &prof);
        hkl = (HKL)(UINT_PTR)wcstoull(argv[6], nullptr, 16);
    } else {
        return 2;
    }
    hr = pm->ActivateProfile(type, lang, clsid, prof, hkl, TF_IPPMF_FORSESSION | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
    std::printf("ActivateProfile hr=0x%08lX\n", (unsigned long)hr);
    pm->Release();
    return FAILED(hr) ? 1 : 0;
}
