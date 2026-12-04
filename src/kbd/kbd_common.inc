/* Windows reads layout tables from the .data section (MSKLC: ALLOC_SECTION_LDATA),
 * so every table is a writable object placed there. */
/* Shared part of every Sulekhanee layout DLL (included by generated/kbd_<id>.c,
 * after its own tables aVkToWch6, aVkToWchNum and aLigature). US key positions,
 * as MSKLC uses them for these layouts. */

#define T(vk) ((USHORT)(vk))
static KDATA USHORT ausVK[] = {
    /* 00 */ 0xFF, 0x1B, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', 0xBD, 0xBB, 0x08, 0x09,
    /* 10 */ 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', 0xDB, 0xDD, 0x0D, 0xA2, 'A', 'S',
    /* 20 */ 'D', 'F', 'G', 'H', 'J', 'K', 'L', 0xBA, 0xDE, 0xC0, 0xA0, 0xDC, 'Z', 'X', 'C', 'V',
    /* 30 */ 'B', 'N', 'M', 0xBC, 0xBE, 0xBF, 0xA1 | KBDEXT, 0x6A | KBDMULTIVK, 0xA4, 0x20, 0x14,
             0x70, 0x71, 0x72, 0x73, 0x74,
    /* 40 */ 0x75, 0x76, 0x77, 0x78, 0x79, 0x90 | KBDEXT | KBDMULTIVK, 0x91 | KBDMULTIVK,
             0x24 | KBDSPECIAL | KBDNUMPAD, 0x26 | KBDSPECIAL | KBDNUMPAD, 0x21 | KBDSPECIAL | KBDNUMPAD,
             0x6D, 0x25 | KBDSPECIAL | KBDNUMPAD, 0x0C | KBDSPECIAL | KBDNUMPAD,
             0x27 | KBDSPECIAL | KBDNUMPAD, 0x6B, 0x23 | KBDSPECIAL | KBDNUMPAD,
    /* 50 */ 0x28 | KBDSPECIAL | KBDNUMPAD, 0x22 | KBDSPECIAL | KBDNUMPAD, 0x2D | KBDSPECIAL | KBDNUMPAD,
             0x2E | KBDSPECIAL | KBDNUMPAD, 0x2C, 0xFF, 0xE2, 0x7A, 0x7B, 0x0C, 0xEE, 0xF1, 0xEA, 0xF9,
             0xF5, 0xF3,
    /* 60 */ 0xFF, 0xFF, 0xFB, 0x2F, 0x7C, 0x7D, 0x7E, 0x7F, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85,
             0x86, 0xED,
    /* 70 */ 0xFF, 0xE9, 0xFF, 0xC1, 0xFF, 0xFF, 0x87, 0xFF, 0xFF, 0xFF, 0xFF, 0xEB, 0x09, 0xFF,
             0xC2, 0xEC,
};

static KDATA VSC_VK aE0VscToVk[] = {
    {0x10, 0xB1 | KBDEXT}, {0x19, 0xB0 | KBDEXT}, {0x1D, 0xA3 | KBDEXT}, {0x20, 0xAD | KBDEXT},
    {0x21, 0xB7 | KBDEXT}, {0x22, 0xB3 | KBDEXT}, {0x24, 0xB2 | KBDEXT}, {0x2E, 0xAE | KBDEXT},
    {0x30, 0xAF | KBDEXT}, {0x32, 0xAC | KBDEXT}, {0x35, 0x6F | KBDEXT}, {0x37, 0x2C | KBDEXT},
    {0x38, 0xA5 | KBDEXT}, {0x47, 0x24 | KBDEXT}, {0x48, 0x26 | KBDEXT}, {0x49, 0x21 | KBDEXT},
    {0x4B, 0x25 | KBDEXT}, {0x4D, 0x27 | KBDEXT}, {0x4F, 0x23 | KBDEXT}, {0x50, 0x28 | KBDEXT},
    {0x51, 0x22 | KBDEXT}, {0x52, 0x2D | KBDEXT}, {0x53, 0x2E | KBDEXT}, {0x5B, 0x5B | KBDEXT},
    {0x5C, 0x5C | KBDEXT}, {0x5D, 0x5D | KBDEXT}, {0x5F, 0x5F | KBDEXT}, {0x65, 0xAA | KBDEXT},
    {0x66, 0xAB | KBDEXT}, {0x67, 0xA8 | KBDEXT}, {0x68, 0xA9 | KBDEXT}, {0x69, 0xA7 | KBDEXT},
    {0x6A, 0xA6 | KBDEXT}, {0x6B, 0xB6 | KBDEXT}, {0x6C, 0xB4 | KBDEXT}, {0x6D, 0xB5 | KBDEXT},
    {0x1C, 0x0D | KBDEXT}, {0x46, 0x03 | KBDEXT}, {0, 0}};

static KDATA VSC_VK aE1VscToVk[] = {{0x1D, 0x13}, {0, 0}};

static KDATA VK_TO_BIT aVkToBits[] = {{0x10, KBDSHIFT}, {0x11, KBDCTRL}, {0x12, KBDALT}, {0, 0}};

/* columns: 0 base, 1 Shift, 2 Ctrl, 3 Shift+Ctrl, 4 AltGr (Ctrl+Alt), 5 Shift+AltGr */
static KDATA MODIFIERS CharModifiers = {
    {aVkToBits}, 7, {0, 1, 2, 3, SHFT_INVALID, SHFT_INVALID, 4, 5}};

static KDATA VK_TO_WCHAR_TABLE aVkToWcharTable[] = {
    {{aVkToWch6}, KBD_COLUMNS, sizeof(VK_TO_WCHARS6)},
    {{aVkToWchNum}, 1, sizeof(VK_TO_WCHARS1)},   /* numeric keypad: must be last */
    {{0}, 0, 0}};

#define KN(s) {(WCHAR[]){L##s}}
static KDATA VSC_LPWSTR aKeyNames[] = {
    {0x01, KN("Esc")}, {0x0e, KN("Backspace")}, {0x0f, KN("Tab")}, {0x1c, KN("Enter")},
    {0x1d, KN("Ctrl")}, {0x2a, KN("Shift")}, {0x36, KN("Right Shift")}, {0x37, KN("Num *")},
    {0x38, KN("Alt")}, {0x39, KN("Space")}, {0x3a, KN("Caps Lock")}, {0x3b, KN("F1")},
    {0x3c, KN("F2")}, {0x3d, KN("F3")}, {0x3e, KN("F4")}, {0x3f, KN("F5")}, {0x40, KN("F6")},
    {0x41, KN("F7")}, {0x42, KN("F8")}, {0x43, KN("F9")}, {0x44, KN("F10")}, {0x45, KN("Pause")},
    {0x46, KN("Scroll Lock")}, {0x47, KN("Num 7")}, {0x48, KN("Num 8")}, {0x49, KN("Num 9")},
    {0x4a, KN("Num -")}, {0x4b, KN("Num 4")}, {0x4c, KN("Num 5")}, {0x4d, KN("Num 6")},
    {0x4e, KN("Num +")}, {0x4f, KN("Num 1")}, {0x50, KN("Num 2")}, {0x51, KN("Num 3")},
    {0x52, KN("Num 0")}, {0x53, KN("Num Del")}, {0x54, KN("Sys Req")}, {0x57, KN("F11")},
    {0x58, KN("F12")}, {0, {0}}};

static KDATA VSC_LPWSTR aKeyNamesExt[] = {
    {0x1c, KN("Num Enter")}, {0x1d, KN("Right Ctrl")}, {0x35, KN("Num /")}, {0x37, KN("Prnt Scrn")},
    {0x38, KN("Right Alt")}, {0x45, KN("Num Lock")}, {0x46, KN("Break")}, {0x47, KN("Home")},
    {0x48, KN("Up")}, {0x49, KN("Page Up")}, {0x4b, KN("Left")}, {0x4d, KN("Right")}, {0x4f, KN("End")},
    {0x50, KN("Down")}, {0x51, KN("Page Down")}, {0x52, KN("Insert")}, {0x53, KN("Delete")},
    {0x56, KN("Help")}, {0x5b, KN("Left Windows")}, {0x5c, KN("Right Windows")},
    {0x5d, KN("Application")}, {0, {0}}};

static KDATA DEADKEY aDeadKey[] = {{0, 0, 0}};

static KDATA KBDTABLES KbdTables = {
    {&CharModifiers},
    {aVkToWcharTable},
    {aDeadKey},
    {aKeyNames},
    {aKeyNamesExt},
    {0},
    {ausVK},
    sizeof(ausVK) / sizeof(ausVK[0]),
    {aE0VscToVk},
    {aE1VscToVk},
    (KLLF_ALTGR | KLLF_LRM_RLM) | (KBD_VERSION << 16),
    KBD_LIG_MAX,
    sizeof(LIGATURE4),
    {aLigature},
    4, /* KEYBOARD_TYPE_GENERIC_101 */
    0};

/* The one export (see kbd.def). __stdcall matters only for the x86/WOW64 builds. */
const KBDTABLES* __attribute__((stdcall)) KbdLayerDescriptor(void) { return &KbdTables; }

/* No CRT: this entry point is all the DLL needs. */
int __attribute__((stdcall)) KbdDllEntry(void* inst, DWORD reason, void* reserved) {
    (void)inst; (void)reason; (void)reserved;
    return 1;
}
