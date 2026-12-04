/* Keyboard layout DLL tables (MSKLC-compatible), D16.
 * Same layout as the Windows DDK kbd.h; written here because MinGW has no kbd.h.
 * Build variants:
 *   x64   - 64-bit DLL, native 64-bit pointers (System32 on 64-bit Windows)
 *   WOW64 - 32-bit DLL whose pointers are 64 bits wide (SysWOW64), -DKBD_WOW64
 *   x86   - 32-bit DLL for 32-bit Windows
 * The kernel (win32k) reads these tables; the DLL has no imports and no CRT.
 */
#pragma once
#include <stddef.h>

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned short USHORT;
typedef unsigned int DWORD;   /* 32 bits on every MinGW target */
typedef unsigned short WCHAR;

/* A pointer as the kernel expects it: 64-bit wide on x64 and WOW64. */
#if defined(KBD_WOW64)
#define KPTR(T) union { T p; unsigned long long w; } __attribute__((aligned(8)))
#else
#define KPTR(T) union { T p; }
#endif

/* every table goes to .data, where Windows looks for it */
#define KDATA __attribute__((section(".data")))

#define KBDSHIFT 1
#define KBDCTRL 2
#define KBDALT 4
#define SHFT_INVALID 0x0F

#define CAPLOK 0x01
#define SGCAPS 0x02
#define CAPLOKALTGR 0x04

#define WCH_NONE 0xF000
#define WCH_DEAD 0xF001
#define WCH_LGTR 0xF002

#define KBDEXT 0x100
#define KBDMULTIVK 0x200
#define KBDSPECIAL 0x400
#define KBDNUMPAD 0x800

#define KLLF_ALTGR 0x0001
#define KLLF_LRM_RLM 0x0004
#define KBD_VERSION 1

typedef struct { BYTE Vk; BYTE ModBits; } VK_TO_BIT;

typedef struct {
    KPTR(const VK_TO_BIT*) pVkToBit;
    WORD wMaxModBits;
    BYTE ModNumber[8];
} MODIFIERS;

/* six columns: base, Shift, Ctrl, Shift+Ctrl, AltGr, Shift+AltGr */
#define KBD_COLUMNS 6
typedef struct { BYTE VirtualKey; BYTE Attributes; WCHAR wch[KBD_COLUMNS]; } VK_TO_WCHARS6;
typedef struct { BYTE VirtualKey; BYTE Attributes; WCHAR wch[1]; } VK_TO_WCHARS1;

typedef struct {
    KPTR(const void*) pVkToWchars;
    BYTE nModifications;
    BYTE cbSize;
} VK_TO_WCHAR_TABLE;

typedef struct { DWORD dwBoth; WCHAR wchComposed; USHORT uFlags; } DEADKEY;
typedef struct { BYTE vsc; KPTR(const WCHAR*) pwsz; } VSC_LPWSTR;
typedef struct { BYTE Vsc; USHORT Vk; } VSC_VK;

/* ligature: up to 4 characters per key */
#define KBD_LIG_MAX 4
typedef struct { BYTE VirtualKey; WCHAR ModificationNumber; WCHAR wch[KBD_LIG_MAX]; } LIGATURE4;

typedef struct {
    KPTR(const MODIFIERS*) pCharModifiers;
    KPTR(const VK_TO_WCHAR_TABLE*) pVkToWcharTable;
    KPTR(const DEADKEY*) pDeadKey;
    KPTR(const VSC_LPWSTR*) pKeyNames;
    KPTR(const VSC_LPWSTR*) pKeyNamesExt;
    KPTR(const void*) pKeyNamesDead;
    KPTR(const USHORT*) pusVSCtoVK;
    BYTE bMaxVSCtoVK;
    KPTR(const VSC_VK*) pVSCtoVK_E0;
    KPTR(const VSC_VK*) pVSCtoVK_E1;
    DWORD fLocaleFlags;
    BYTE nLgMax;
    BYTE cbLgEntry;
    KPTR(const LIGATURE4*) pLigature;
    DWORD dwType;
    DWORD dwSubType;
} KBDTABLES;
