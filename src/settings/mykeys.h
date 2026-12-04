#pragma once
#include <windows.h>

// "My keys" editor (D21). `installed`: kLangCount flags, which languages to offer.
void ShowMyKeys(HWND parent, const bool* installed);
