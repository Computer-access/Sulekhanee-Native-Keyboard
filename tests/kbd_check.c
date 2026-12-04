/* Reads a keyboard layout DLL with the structures of src/kbd/kbdtables.h and
 * prints what a key produces. Run it on Windows' own kbdus.dll first: if that
 * comes out right, the structures match the kernel's.
 *   kbd_check <dll> [VK ...]        VK as hex, e.g. 4B (K)
 * Build twice: 64-bit (x64 DLLs) and 32-bit with -DKBD_WOW64 (SysWOW64 DLLs).
 */
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#undef WCH_NONE
#define BYTE KBYTE
#define WORD KWORD
#define DWORD KDWORD
#define USHORT KUSHORT
#define WCHAR KWCHAR
#include "../src/kbd/kbdtables.h"
#undef BYTE
#undef WORD
#undef DWORD
#undef USHORT
#undef WCHAR

typedef const KBDTABLES* (__stdcall* DescFn)(void);

static void show(unsigned short c) {
    if (c == WCH_NONE) printf("  -   ");
    else if (c == WCH_LGTR) printf(" LGTR ");
    else if (c == WCH_DEAD) printf(" DEAD ");
    else printf("%04X  ", c);
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    HMODULE m = LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!m) { printf("cannot load %s (%lu)\n", argv[1], GetLastError()); return 1; }
    DescFn f = (DescFn)GetProcAddress(m, "KbdLayerDescriptor");
    if (!f) { printf("no KbdLayerDescriptor\n"); return 1; }
    const KBDTABLES* t = f();
    const MODIFIERS* mod = t->pCharModifiers.p;
    printf("sizeof(KBDTABLES)=%u  wMaxModBits=%u  ModNumber:", (unsigned)sizeof(KBDTABLES), mod->wMaxModBits);
    for (int i = 0; i <= mod->wMaxModBits; ++i) printf(" %u", mod->ModNumber[i]);
    printf("\nbMaxVSCtoVK=%u  fLocaleFlags=%08X  nLgMax=%u  cbLgEntry=%u  dwType=%u\n", t->bMaxVSCtoVK,
           t->fLocaleFlags, t->nLgMax, t->cbLgEntry, t->dwType);
    printf("VSC 0x25 -> VK %04X, VSC 0x10 -> VK %04X\n", t->pusVSCtoVK.p[0x25], t->pusVSCtoVK.p[0x10]);
    const VK_TO_WCHAR_TABLE* tab = t->pVkToWcharTable.p;
    for (int i = 0; tab[i].pVkToWchars.p; ++i)
        printf("table %d: %u columns, entry %u bytes\n", i, tab[i].nModifications, tab[i].cbSize);
    for (int a = 2; a < argc; ++a) {
        unsigned vk = (unsigned)strtoul(argv[a], NULL, 16);
        for (int i = 0; tab[i].pVkToWchars.p; ++i) {
            const BYTE* p = (const BYTE*)tab[i].pVkToWchars.p;
            for (; p[0]; p += tab[i].cbSize) {
                if (p[0] != vk) continue;
                const unsigned short* w = (const unsigned short*)(p + 2);
                printf("VK %02X attr %u:", vk, p[1]);
                for (int c = 0; c < tab[i].nModifications; ++c) show(w[c]);
                printf("\n");
                if (p[1] & SGCAPS) {
                    const unsigned short* w2 = (const unsigned short*)(p + tab[i].cbSize + 2);
                    printf("   caps:");
                    for (int c = 0; c < tab[i].nModifications; ++c) show(w2[c]);
                    printf("\n");
                }
            }
        }
        if (t->pLigature.p && t->cbLgEntry) {
            const BYTE* l = (const BYTE*)t->pLigature.p;
            for (; l[0]; l += t->cbLgEntry) {
                if (l[0] != vk) continue;
                const unsigned short* w = (const unsigned short*)(l + 2);
                printf("   ligature column %u:", w[0]);
                for (int c = 1; c <= t->nLgMax; ++c) show(w[c]);
                printf("\n");
            }
        }
    }
    return 0;
}
