// Declarations that the MinGW-w64 msctf.h does not provide.
#pragma once
#include <windows.h>
#include <msctf.h>

#ifndef TF_CLIENTID_NULL
#define TF_CLIENTID_NULL ((TfClientId)0)
#endif

// {6E4E2102-F9CD-433D-B496-303CE03A6507}
constexpr IID kIID_ITfTextInputProcessorEx = {
    0x6E4E2102, 0xF9CD, 0x433D, {0xB4, 0x96, 0x30, 0x3C, 0xE0, 0x3A, 0x65, 0x07}};

#if !defined(__ITfTextInputProcessorEx_INTERFACE_DEFINED__)
struct ITfTextInputProcessorEx : public ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) = 0;
};
#endif
