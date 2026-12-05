"""Generate everything per language from tools/languages.py.

    python tools/gen_tables.py

Writes (all in generated/, never edit by hand):
  tables_<id>.h      key tables for the engine
  product_<ID>.h     identity of one DLL (LANGID, CLSID, profile, display name)
  product_select.h   picks product_<ID>.h from -DPRODUCT_<ID>
  languages.cmd      "set LANGS=KN SA ..." for build.cmd
  languages.nsh      installer sections (one per language)
"""
from __future__ import annotations

import os
import sys
import unicodedata

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import klc2table as klc  # noqa: E402
import capslayer  # noqa: E402
from languages import LANGUAGES, PRODUCT_NAME, PUBLISHER, VERSION  # noqa: E402

ROOT = klc.ROOT
GEN = os.path.join(ROOT, "generated")

KLC_RULES = {"Kannada.klc": "kannada", "Sanskrit.klc": "sanskrit"}

# Scan codes of the KLC virtual-key names (US positions).
SC = {
    "1": 0x02, "2": 0x03, "3": 0x04, "4": 0x05, "5": 0x06, "6": 0x07, "7": 0x08,
    "8": 0x09, "9": 0x0A, "0": 0x0B, "OEM_MINUS": 0x0C, "OEM_PLUS": 0x0D,
    "Q": 0x10, "W": 0x11, "E": 0x12, "R": 0x13, "T": 0x14, "Y": 0x15, "U": 0x16,
    "I": 0x17, "O": 0x18, "P": 0x19, "OEM_4": 0x1A, "OEM_6": 0x1B,
    "A": 0x1E, "S": 0x1F, "D": 0x20, "F": 0x21, "G": 0x22, "H": 0x23, "J": 0x24,
    "K": 0x25, "L": 0x26, "OEM_1": 0x27, "OEM_7": 0x28, "OEM_3": 0x29, "OEM_5": 0x2B,
    "Z": 0x2C, "X": 0x2D, "C": 0x2E, "V": 0x2F, "B": 0x30, "N": 0x31, "M": 0x32,
    "OEM_COMMA": 0x33, "OEM_PERIOD": 0x34, "OEM_2": 0x35, "SPACE": 0x39, "DECIMAL": 0x53,
}
EXT_KEY = "X"  # the nukta / extension key: unshifted x

# Same for every chart script (chart: "punctuation keys produce the same
# punctuation"). (plain, shift); Shift+8 is the script's candrabindu.
CHART_COMMON = {
    "1": ("1", "!"), "2": ("2", "₹"), "3": ("3", "#"), "4": ("4", "$"), "5": ("5", "%"),
    "6": ("6", "‌"), "7": ("7", "‍"), "8": ("8", None), "9": ("9", "("), "0": ("0", ")"),
    "OEM_MINUS": ("-", "_"), "OEM_PLUS": ("=", "+"), "OEM_4": ("[", "{"), "OEM_6": ("]", "}"),
    "OEM_5": ("\\", "|"), "OEM_1": (";", ":"), "OEM_7": ("'", '"'), "OEM_3": ("`", "~"),
    "OEM_COMMA": (",", "<"), "OEM_PERIOD": (".", ">"), "OEM_2": ("/", "?"),
    "SPACE": (" ", " "), "DECIMAL": (".", "."),
}
# ASCII symbols the chart replaces (Shift+2 = rupee, Shift+6/7 = ZWNJ/ZWJ,
# Shift+8 = candrabindu) stay reachable with Caps Lock + Shift (D27; not AltGr,
# whose combinations clash with shortcuts of other programs).
CHART_CAPS = {"2": "@", "6": "^", "7": "&", "8": "*"}


def nfc(s):
    return None if s is None else unicodedata.normalize("NFC", s)


def read_chart(chart: str) -> dict:
    path = os.path.join(ROOT, "input", "layouts", f"{chart}.tsv")
    sections: dict = {"keys": [], "vowels": [], "extension": [], "settings": []}
    cur = None
    with open(path, encoding="utf-8") as f:
        for raw in f:
            line = raw.rstrip("\r\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            if line.startswith("["):
                cur = line.strip("[] ")
                continue
            sections[cur].append(line.split("\t"))
    settings = {r[0]: r[1] for r in sections["settings"]}
    nukta = nfc(settings.get("nukta"))
    candrabindu = nfc(settings.get("candrabindu"))

    rows: dict = {}  # name -> by_state[8]
    capsrow: dict = {}  # name -> [Caps Lock, Caps Lock+Shift] (D27)
    layout_vowel: dict = {}  # (name, shift) -> what the layout types for a vowel key (matra)
    for name, (plain, shift) in CHART_COMMON.items():
        st = [None] * 8
        st[0] = plain
        st[1] = candrabindu if name == "8" else shift
        if name in CHART_CAPS:
            capsrow[name] = [None, CHART_CAPS[name]]
        rows[name] = st
    for r in sections["keys"]:
        name, plain, shift = r[0], r[1], r[2]
        st = rows.setdefault(name, [None] * 8)
        st[0] = None if plain == "-" else nfc(plain)
        st[1] = None if shift == "-" else nfc(shift)
        # optional columns 4 and 5: the Caps Lock row (Caps Lock, Caps Lock+Shift), D27.
        # Not AltGr: AltGr combinations clash with shortcuts of other programs.
        if len(r) > 3:
            capsrow.setdefault(name, [None, None])[0] = None if r[3] == "-" else nfc(r[3])
        if len(r) > 4:
            capsrow.setdefault(name, [None, None])[1] = None if r[4] == "-" else nfc(r[4])
    # D26: the extension key may be Shift+X (KaGaPa style) instead of x
    ext_shift = 1 if settings.get("extension", "x").lower() == "shift+x" else 0
    if ext_shift and nukta:
        rows.setdefault(EXT_KEY, [None] * 8)[1] = nukta  # where the text service is off
    vowels = []
    for r in sections["vowels"]:
        name, sh, alone = r[0], int(r[1]), nfc(r[2])
        matra = nfc(r[3]) if len(r) > 3 else ""
        vowels.append((SC[name], sh, alone, matra))
        if sh >= 2:  # D27: a vowel on the Caps Lock row (the layout types its matra)
            capsrow.setdefault(name, [None, None])[sh - 2] = matra or alone
            continue
        layout_vowel[(name, sh)] = matra or alone
        st = rows.setdefault(name, [None] * 8)
        st[sh] = alone
    # every letter key belongs to the layout, even when a level is empty
    for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ":
        rows.setdefault(c, [None] * 8)
    keys = []
    for name, st in rows.items():
        vk = klc.VK_NAMES[name]
        caps = None
        if name in capsrow:  # SGCap key: a level without its own Caps Lock letter repeats the normal one
            c = capsrow[name]
            caps = [c[i] if c[i] is not None else layout_vowel.get((name, i), st[i]) for i in (0, 1)]
        keys.append({"sc": SC[name], "vk": vk, "cap": klc.SGCAP if caps else 0, "by_state": st, "caps": caps})
    keys.sort(key=lambda k: k["sc"])
    ext = [(nfc(a), nfc(b)) for a, b in sections["extension"]]
    return {"keys": keys, "vowels": vowels, "avagraha": None, "ext": ext,
            "ext_sc": SC[EXT_KEY], "ext_shift": ext_shift, "nukta": nukta, "ligatures": []}


def read_klc(file: str) -> dict:
    rules = KLC_RULES[file]
    data = klc.parse_klc(os.path.join(ROOT, "input", file))
    klc.apply_overrides(rules, data)
    data["vowels"] = klc.VOWELS[rules]
    data["avagraha"] = klc.AVAGRAHA[rules]
    ext = klc.EXT.get(rules)  # D20
    data["ext"] = list(ext["ext"]) if ext else []
    data["ext_sc"] = ext["sc"] if ext else 0
    data["ext_shift"] = ext["shift"] if ext else 0
    data["nukta"] = ext["nukta"] if ext else None
    data["rules"] = rules
    return data


def load(lang: dict) -> dict:
    kind, src = lang["source"]
    data = read_klc(src) if kind == "klc" else read_chart(src)
    return capslayer.apply(data)  # D28: Caps Lock layer instead of AltGr / Ctrl


cstr = klc.cstr


def emit_table(lang: dict, data: dict) -> str:
    ns = "t_" + lang["id"].lower()
    kind, src = lang["source"]
    origin = f"input/{src}" if kind == "klc" else f"input/layouts/{src}.tsv"
    out = [
        f"// GENERATED by tools/gen_tables.py from {origin}. Do not edit by hand.",
        "#pragma once",
        '#include "layout.h"',
        "",
        f"namespace sulekhani::{ns} {{",
        "",
        "inline const KeyDef kKeys[] = {",
    ]
    for k in data["keys"]:
        outs = ", ".join(cstr(x) for x in k["by_state"])
        caps = ((k["caps"] or []) + [None, None])[:2]
        out.append(f"    {{0x{k['sc']:02X}, 0x{k['vk']:02X}, {k['cap']}, {{{outs}}}, "
                   f"{{{cstr(caps[0])}, {cstr(caps[1])}}}}},")
    out += ["};", "", "inline const VowelDef kVowels[] = {"]
    for sc, sh, alone, matra in data["vowels"]:
        out.append(f"    {{0x{sc:02X}, {sh}, {cstr(alone)}, {cstr(matra)}}},")
    out += ["};", ""]
    if data["ext"]:
        out.append("inline const ExtDef kExt[] = {")
        for a, b in data["ext"]:
            out.append(f"    {{{cstr(a)}, {cstr(b)}}},")
        out += ["};", ""]
    ava, after = data["avagraha"] or (None, None)
    out += [
        "inline const LayoutDef kLayout = {",
        "    kKeys, sizeof(kKeys) / sizeof(kKeys[0]),",
        "    kVowels, sizeof(kVowels) / sizeof(kVowels[0]),",
        f"    {cstr(ava)}, {cstr(after)},",
        ("    kExt, sizeof(kExt) / sizeof(kExt[0]),") if data["ext"] else "    nullptr, 0,",
        f"    0x{data['ext_sc']:02X}, {cstr(data['nukta'])}, {data.get('ext_shift', 0)},",
        "};",
        "",
        f"}}  // namespace sulekhani::{ns}",
        "",
    ]
    return "\n".join(out)


def guid_init(g: str) -> str:
    p = g.split("-")
    b = p[3] + p[4]
    bytes_ = ", ".join(f"0x{b[i:i + 2]}" for i in range(0, 16, 2))
    return f"{{0x{p[0]}, 0x{p[1]}, 0x{p[2]}, {{{bytes_}}}}}"


def wstr(s: str) -> str:
    return 'L"' + "".join(f"\\u{ord(c):04X}" if ord(c) > 0x7E else c for c in s) + '"'


def emit_product(lang: dict) -> str:
    ns = "t_" + lang["id"].lower()
    return "\n".join([
        f"// GENERATED by tools/gen_tables.py from tools/languages.py ({lang['english']}).",
        "#pragma once",
        "#include <windows.h>",
        f'#include "tables_{lang["id"].lower()}.h"',
        "namespace product {",
        f"constexpr LANGID kLangId = 0x{lang['lang']:04X};  // {lang['tag']}",
        f"// {{{lang['clsid']}}}",
        f"constexpr CLSID kClsid = {guid_init(lang['clsid'])};",
        f"// {{{lang['profile']}}}",
        f"constexpr GUID kProfile = {guid_init(lang['profile'])};",
        f"constexpr wchar_t kDescription[] = {wstr(lang['name'])};",
        f"constexpr wchar_t kId[] = L\"{lang['id']}\";",
        f"// keyboard layout DLL {lang['kbd_dll']} (D16): KLID and the high word of its HKL",
        f"constexpr wchar_t kKlid[] = L\"{lang['klid']}\";",
        f"constexpr unsigned kLayoutHkl = 0x{0xF000 | int(lang['layout_id'], 16):04X};",
        f"inline const sulekhani::LayoutDef& Layout() {{ return sulekhani::{ns}::kLayout; }}",
        "}  // namespace product",
        "",
    ])


def emit_version() -> str:
    """Product name and version for the version resources of every DLL and program (all signed
    files must carry the same product name and version)."""
    parts = [int(p) for p in VERSION.split(".")][:4]
    parts += [0] * (4 - len(parts))
    return "\n".join([
        "// GENERATED by tools/gen_tables.py from tools/languages.py. Do not edit by hand.",
        "#pragma once",
        f"#define SK_VERSION_NUM {','.join(str(p) for p in parts)}",
        f'#define SK_VERSION_STR "{VERSION}"',
        f'#define SK_PRODUCT_NAME "{PRODUCT_NAME}"',
        f'#define SK_PUBLISHER "{PUBLISHER}"',
        "",
    ])


def emit_select() -> str:
    out = ["// GENERATED by tools/gen_tables.py. Build with -DPRODUCT_<ID>.", "#pragma once"]
    for i, lang in enumerate(LANGUAGES):
        out.append(f"#{'if' if i == 0 else 'elif'} defined(PRODUCT_{lang['id']})")
        out.append(f'#include "product_{lang["id"]}.h"')
    out += ["#else", '#error "Define PRODUCT_<ID>, see tools/languages.py"', "#endif", ""]
    return "\n".join(out)


def emit_cmd() -> str:
    ids = " ".join(l["id"] for l in LANGUAGES)
    lines = [
        "@rem GENERATED by tools/gen_tables.py from tools/languages.py",
        f"set \"LANGS={ids}\"",
        f"set \"SULEKHANEE_VERSION={VERSION}\"",
    ]
    lines += [f"set \"CLSID_{l['id']}={{{l['clsid']}}}\"" for l in LANGUAGES]
    lines.append("")
    return "\r\n".join(lines)


def emit_nsh() -> str:
    """Per-language parts of installer/sulekhanee.nsi (standard check boxes page)."""
    def tip(l):
        return f"{l['lang']:04X}:{{{l['clsid']}}}{{{l['profile']}}}"

    out = [
        "; GENERATED by tools/gen_tables.py from tools/languages.py. Do not edit by hand.",
        f'!define PRODUCT_NAME "{PRODUCT_NAME}"',
        f'!define PUBLISHER "{PUBLISHER}"',
        f'!define VERSION "{VERSION}"',
        f"!define LANG_COUNT {len(LANGUAGES)}",
        "",
        "!macro DeclareLanguageVars",
    ]
    for l in LANGUAGES:
        out.append(f"  Var CB_{l['id']}")
        out.append(f"  Var SEL_{l['id']}")
        out.append(f"  Var HAS_{l['id']}")
    out += ["!macroend", "",
            "; sets HAS_<ID> = 1 when any part of the keyboard is installed (text service,",
            "; layout registry key or one of its DLLs), so a partly installed one is removed too",
            "!macro DetectLanguages",
            "  SetRegView 64"]
    for l in LANGUAGES:
        i = l["id"]
        out += [f"  StrCpy $HAS_{i} 0",
                # the profile itself (TSF's unregister leaves an empty TIP key behind)
                f'  ReadRegStr $0 HKLM "SOFTWARE\\Microsoft\\CTF\\TIP\\{{{l["clsid"]}}}\\LanguageProfile\\0x{l["lang"]:08x}\\{{{l["profile"]}}}" "Description"',
                f'  ReadRegStr $1 HKLM "SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts\\{l["klid"]}" "Layout File"',
                '  ${If} $0 != ""',
                "  ${OrIf} $1 != \"\"",
                f'  ${{OrIf}} ${{FileExists}} "$WINDIR\\Sysnative\\SULEKHANEE_{i}64.dll"',
                f'  ${{OrIf}} ${{FileExists}} "$SYSDIR\\SULEKHANEE_{i}32.dll"',
                f'  ${{OrIf}} ${{FileExists}} "$WINDIR\\Sysnative\\{l["kbd_dll"]}"',
                f'  ${{OrIf}} ${{FileExists}} "$SYSDIR\\{l["kbd_dll"]}"',
                f"    StrCpy $HAS_{i} 1",
                "  ${EndIf}"]
    out += ["  SetRegView default", "!macroend", "",
            "; two columns of standard check boxes (screen readers read their state)",
            "!macro CreateLanguageCheckboxes"]
    for i, l in enumerate(LANGUAGES):
        col, row = divmod(i, 7)
        x, y = 0 if col == 0 else 52, 22 + row * 11
        out += [f'  ${{NSD_CreateCheckbox}} {x}% {y}u 48% 10u "{l["english"]} - {l["name"]}"',
                f"  Pop $CB_{l['id']}",
                f'  ${{If}} $HAS_{l["id"]} == 1',
                f'  ${{AndIf}} $LIST_{l["id"]} == 1',
                f"    ${{NSD_Check}} $CB_{l['id']}",
                "  ${EndIf}"]
    out += ["!macroend", "",
            "; $REMOVING = English names of installed keyboards that are not ticked",
            "!macro ReadLanguageCheckboxes", "  StrCpy $SELCOUNT 0", '  StrCpy $REMOVING ""']
    for l in LANGUAGES:
        out += [f"  ${{NSD_GetState}} $CB_{l['id']} $0",
                f"  StrCpy $SEL_{l['id']} 0",
                "  ${If} $0 == ${BST_CHECKED}",
                f"    StrCpy $SEL_{l['id']} 1",
                "    IntOp $SELCOUNT $SELCOUNT + 1",
                f'  ${{ElseIf}} $HAS_{l["id"]} == 1',
                f'    StrCpy $REMOVING "$REMOVING$\\r$\\n  {l["english"]}"',
                "  ${EndIf}"]
    out += ["!macroend", "", "; install ticked keyboards, remove unticked installed ones",
            "!macro ApplyLanguages"]
    for l in LANGUAGES:
        out += [f'  ${{If}} $SEL_{l["id"]} == 1',
                f'    !insertmacro InstallLanguage "{l["id"]}" "{l["tag"]}" "{tip(l)}" "{l["klid"]}" "{l["layout_id"]}" "{l["kbd_dll"]}" "Sulekhanee {l["english"]}"',
                f'  ${{ElseIf}} $HAS_{l["id"]} == 1',
                f'    !insertmacro UninstallLanguage "{l["id"]}" "{l["tag"]}" "{tip(l)}" "{l["klid"]}" "{l["layout_id"]}" "{l["kbd_dll"]}" "Sulekhanee {l["english"]}"',
                "  ${EndIf}",
                f'  ${{If}} $SEL_{l["id"]} != 1',
                "    ; not installed now: remove the empty key TSF leaves behind",
                "    SetRegView 64",
                f'    DeleteRegKey HKLM "SOFTWARE\\Microsoft\\CTF\\TIP\\{{{l["clsid"]}}}"',
                "    SetRegView default",
                "  ${EndIf}"]
    # ---- Alt+Shift list page
    out += ["!macroend", "", "!macro DeclareListVars"]
    for l in LANGUAGES:
        out += [f"  Var CBL_{l['id']}", f"  Var LIST_{l['id']}"]
    out += ["!macroend", "",
            "; LIST_<ID> = 1 when the keyboard is in the user's list now (from $LISTOUT),",
            "; or when it is being installed for the first time",
            "!macro DetectListMembership"]
    for l in LANGUAGES:
        out += [f"  StrCpy $LIST_{l['id']} 0",
                f'  ${{StrStr}} $0 $LISTOUT "{{{l["clsid"]}}}"',
                '  ${If} $0 != ""',
                f"    StrCpy $LIST_{l['id']} 1",
                f'  ${{ElseIf}} $HAS_{l["id"]} != 1',
                f"    StrCpy $LIST_{l['id']} 1",
                "  ${EndIf}"]
    out += ["!macroend", "", "!macro CreateListCheckboxes"]
    for i, l in enumerate(LANGUAGES):
        col, row = divmod(i, 7)
        x, y = 0 if col == 0 else 52, 22 + row * 11
        out += [f'  ${{If}} $SEL_{l["id"]} == 1',
                f'    ${{NSD_CreateCheckbox}} {x}% {y}u 48% 10u "{l["english"]} - {l["name"]}"',
                "  ${Else}",
                f'    ${{NSD_CreateCheckbox}} {x}% {y}u 48% 10u "{l["english"]} (not installed)"',
                "  ${EndIf}",
                f"  Pop $CBL_{l['id']}",
                f'  ${{If}} $SEL_{l["id"]} != 1',
                f"    EnableWindow $CBL_{l['id']} 0",
                f'  ${{ElseIf}} $LIST_{l["id"]} == 1',
                f"    ${{NSD_Check}} $CBL_{l['id']}",
                "  ${EndIf}"]
    out += ["!macroend", "", "; writes the changes for langlist.ps1 -ChangesFile (too long for one NSIS string)", "!macro ReadListCheckboxes",
            '  StrCpy $LISTCHANGES "$PLUGINSDIR\\listchanges.txt"', '  FileOpen $9 $LISTCHANGES w']
    for l in LANGUAGES:
        out += [f'  ${{If}} $SEL_{l["id"]} == 1',
                f"    ${{NSD_GetState}} $CBL_{l['id']} $0",
                "    ${If} $0 == ${BST_CHECKED}",
                f'      FileWrite $9 "add,{l["tag"]},{tip(l)},{l["klid"]}$\\r$\\n"',
                "    ${Else}",
                f'      FileWrite $9 "remove,{l["tag"]},{tip(l)},{l["klid"]}$\\r$\\n"',
                "    ${EndIf}",
                "  ${EndIf}"]
    out += ["  FileClose $9", "!macroend", ""]
    # ---- silent install (/S, as the Microsoft Store installs): the pages above do not run
    out += ["; silent install: the keyboards named in /LANGS=kn,sa,... are installed (all keyboards when it is",
            "; not given); installed keyboards are always kept, never removed. /LIST=kn,... also adds keyboards",
            "; to the Alt+Shift list (none when not given). $SILENT_LANGS and $SILENT_LIST are \",kn,sa,\" or \"\".",
            "!macro SilentSelection",
            "  StrCpy $SELCOUNT 0", '  StrCpy $REMOVING ""',
            '  StrCpy $LISTCHANGES "$PLUGINSDIR\\listchanges.txt"', "  FileOpen $9 $LISTCHANGES w",
            "  StrCpy $8 0"]
    for l in LANGUAGES:
        code = l["tag"].split("-")[0].lower()
        out += [f'  ${{StrStr}} $0 $SILENT_LANGS ",{code},"',
                f"  StrCpy $SEL_{l['id']} 0",
                '  ${If} $SILENT_LANGS == ""',
                '  ${OrIf} $0 != ""',
                f'  ${{OrIf}} $HAS_{l["id"]} == 1',
                f"    StrCpy $SEL_{l['id']} 1",
                "    IntOp $SELCOUNT $SELCOUNT + 1",
                f'    ${{StrStr}} $0 $SILENT_LIST ",{code},"',
                '    ${If} $0 != ""',
                f'      FileWrite $9 "add,{l["tag"]},{tip(l)},{l["klid"]}$\\r$\\n"',
                "      IntOp $8 $8 + 1",
                "    ${EndIf}",
                "  ${EndIf}"]
    out += ["  FileClose $9",
            "  ${If} $8 == 0",
            '    StrCpy $LISTCHANGES ""   ; nothing to add: the Alt+Shift list stays as it is',
            "  ${EndIf}",
            "!macroend", "", "!macro UninstallAllLanguages"]
    for l in LANGUAGES:
        out.append(f'  !insertmacro UninstallLanguage "{l["id"]}" "{l["tag"]}" "{tip(l)}" "{l["klid"]}" "{l["layout_id"]}" "{l["kbd_dll"]}" "Sulekhanee {l["english"]}"')
        out += ["  SetRegView 64", f'  DeleteRegKey HKLM "SOFTWARE\\Microsoft\\CTF\\TIP\\{{{l["clsid"]}}}"',
                "  SetRegView default"]
    out += ["!macroend", ""]
    return "\n".join(out)


def emit_settings_langs() -> str:
    out = [
        "// GENERATED by tools/gen_tables.py from tools/languages.py. Do not edit by hand.",
        "#pragma once",
        "struct SettingsLang {",
        "    const wchar_t* id;", "    const wchar_t* english;", "    const wchar_t* name;",
        "    const wchar_t* tag;", "    const wchar_t* tip;", "    const wchar_t* clsid;",
        "    const wchar_t* klid;",
        "};",
        "inline const SettingsLang kLangs[] = {",
    ]
    for l in LANGUAGES:
        tip = f"{l['lang']:04X}:{{{l['clsid']}}}{{{l['profile']}}}"
        out.append(f"    {{L\"{l['id']}\", L\"{l['english']}\", {wstr(l['name'])}, L\"{l['tag']}\", "
                   f"L\"{tip}\", L\"{{{l['clsid']}}}\", L\"{l['klid']}\"}},")
    out += ["};", f"constexpr int kLangCount = {len(LANGUAGES)};",
            f'constexpr wchar_t kVersion[] = L"{VERSION}";', ""]
    # D21: the key tables, so the key editor can show what each key normally types
    out += [f'#include "tables_{l["id"].lower()}.h"' for l in LANGUAGES]
    out += ["inline const sulekhani::LayoutDef* const kLayoutDefs[] = {"]
    out += [f"    &sulekhani::t_{l['id'].lower()}::kLayout," for l in LANGUAGES]
    out += ["};", ""]
    return "\n".join(out)


KEY_LABEL = {"OEM_MINUS": "-", "OEM_PLUS": "=", "OEM_4": "[", "OEM_6": "]", "OEM_5": "\\",
             "OEM_1": ";", "OEM_7": "'", "OEM_3": "`", "OEM_COMMA": ",", "OEM_PERIOD": ".",
             "OEM_2": "/", "SPACE": "Space", "DECIMAL": "Num ."}


def show(s) -> str:
    import html
    if s is None:
        return ""
    names = {"‌": "ZWNJ", "‍": "ZWJ", " ": "space"}
    parts = []
    for c in s:
        if c in names:
            parts.append(names[c])
        elif unicodedata.category(c) in ("Mn", "Mc"):
            parts.append("◌" + c)  # dotted circle shows a sign alone
        else:
            parts.append(c)
    return html.escape("".join(parts))


def emit_keyboards_html() -> str:
    """docs/KEYBOARDS.html: every key of every keyboard (generated, always matches the DLLs)."""
    vk_name = {v: n for n, v in klc.VK_NAMES.items()}
    out = ['<!doctype html>', '<html lang="en"><head><meta charset="utf-8">',
           f"<title>{PRODUCT_NAME} - keys of every keyboard</title>",
           "<style>body{font-family:'Segoe UI',sans-serif;max-width:60em;margin:1em auto;padding:0 1em}"
           "table{border-collapse:collapse;margin-bottom:2em}th,td{border:1px solid #888;padding:.2em .6em}"
           "td{font-size:1.25em}caption{text-align:left;font-weight:bold}</style></head><body>",
           f"<h1>{PRODUCT_NAME} {VERSION}: keys of every keyboard</h1>",
           "<p>Generated from the same data as the keyboards. In the vowel table, the first "
           "character is typed alone, the second after a consonant (a dotted circle ◌ shows "
           "where the consonant goes). The <kbd>a</kbd> key after a consonant types nothing "
           "(the inherent a).</p>", "<ul>"]
    for l in LANGUAGES:
        out.append(f'<li><a href="#{l["id"]}">{l["english"]} - {l["name"]}</a></li>')
    out.append("</ul>")
    for l in LANGUAGES:
        data = load(l)
        out.append(f'<h2 id="{l["id"]}">{l["english"]} - {l["name"]}</h2>')
        out.append("<table><caption>Vowel keys</caption><tr><th scope='col'>Key</th>"
                   "<th scope='col'>Alone</th><th scope='col'>After a consonant</th></tr>")
        sc_name = {v: k for k, v in SC.items()}
        for sc, sh, alone, matra in data["vowels"]:
            key = KEY_LABEL.get(sc_name[sc], sc_name[sc])
            key = ("Shift+" + key) if sh & 1 else key.lower()
            if sh >= 2:
                key = "Caps Lock+" + key  # D27
            out.append(f"<tr><th scope='row'>{show(key)}</th><td>{show(alone)}</td>"
                       f"<td>{show(matra) if matra else '(nothing)'}</td></tr>")
        out.append("</table>")
        vowel_keys = {(sc, sh) for sc, sh, _, _ in data["vowels"]}
        out.append("<table><caption>Other keys</caption><tr><th scope='col'>Key</th>"
                   "<th scope='col'>Alone</th><th scope='col'>Shift</th><th scope='col'>Caps Lock</th>"
                   "<th scope='col'>Caps Lock+Shift</th><th scope='col'>AltGr</th>"
                   "<th scope='col'>Shift+AltGr</th><th scope='col'>Ctrl</th></tr>")
        for k in data["keys"]:
            name = vk_name.get(k["vk"], "?")
            if name == "SPACE":
                continue
            st = k["by_state"]
            caps = ((k["caps"] or []) + [None, None])[:2] if k["cap"] & klc.SGCAP else [None, None]
            # a Caps Lock letter is shown only where it differs from the normal key
            capcells = [None if ((k["sc"], 2 + i) in vowel_keys or (k["sc"], i) in vowel_keys or caps[i] == st[i])
                        else caps[i] for i in (0, 1)]
            cells = ([None if (k["sc"], i) in vowel_keys else st[i] for i in (0, 1)] + capcells +
                     [st[6], st[7], st[2]])
            if not any(cells):
                continue
            label = KEY_LABEL.get(name, name.lower() if len(name) == 1 else name)
            out.append(f"<tr><th scope='row'>{show(label)}</th>" +
                       "".join(f"<td>{show(c)}</td>" for c in cells) + "</tr>")
        out.append("</table>")
        if data["ext"] or data["nukta"]:
            xk = "Shift+X" if data.get("ext_shift") else "x"
            out.append(f"<p>Extension key <kbd>{xk}</kbd>: ")
            parts = [f"{show(a)} {xk} = {show(b)}" for a, b in data["ext"]]
            if data["nukta"]:
                parts.append(f"after any other consonant it adds the nukta {show(data['nukta'])}")
            out.append("; ".join(parts) + ".</p>")
    out.append("</body></html>")
    return "\n".join(out)


# ---- keyboard layout DLL (MSKLC style, D16) --------------------------------
# Everything except the context rule is typed by this layout, like an MSKLC
# keyboard. Vowel keys give the matra (as in the developer's original KLC);
# the text service replaces them with the standalone vowel when no consonant
# is before the caret.
KBD_COLS = (0, 1, 2, 3, 6, 7)   # base, Shift, Ctrl, Shift+Ctrl, AltGr, Shift+AltGr
WCH_NONE = "WCH_NONE"


def kbd_tables(data: dict):
    """Returns (rows, numpad, ligatures) for the layout DLL."""
    vowels = {(sc, sh): (alone, matra) for sc, sh, alone, matra in data["vowels"]}
    rows, ligs, numpad = [], [], []

    def cell(vk, col, s):
        if not s:
            return WCH_NONE
        if len(s) == 1:
            return f"0x{ord(s):04X}"
        if len(s) > 4:
            raise ValueError(f"ligature longer than 4 characters on VK 0x{vk:02X}")
        ligs.append((vk, col, [f"0x{ord(c):04X}" for c in s] + [WCH_NONE] * (4 - len(s))))
        return "WCH_LGTR"

    seen = set()
    for k in data["keys"]:
        vk = k["vk"]
        if vk == 0x6E:                      # numeric keypad '.'
            numpad.append((0x6E, k["by_state"][0] or "."))
            continue
        st = list(k["by_state"])
        for sh in (0, 1):
            if (k["sc"], sh) in vowels:
                alone, matra = vowels[(k["sc"], sh)]
                st[sh] = matra or alone
        if st[2] is None and 0x41 <= vk <= 0x5A:
            st[2] = chr(vk - 0x40)          # Ctrl+letter = control character
        ctrl_defaults = {0xDB: (0x1B, None), 0xDD: (0x1D, None), 0xDC: (0x1C, None),
                         0x32: (None, 0x00), 0x36: (None, 0x1E), 0xBD: (None, 0x1F)}
        if vk in ctrl_defaults:
            c2, c3 = ctrl_defaults[vk]
            if st[2] is None and c2 is not None:
                st[2] = chr(c2)
            if st[3] is None and c3 is not None:
                st[3] = chr(c3)
        attr = []
        if k["cap"] & klc.SGCAP:
            attr.append("SGCAPS")
        if k["cap"] & klc.CAPLOK:
            attr.append("CAPLOK")
        cells = []
        for i, s in enumerate(st[c] for c in KBD_COLS):
            if s == "\x00":
                cells.append("0x0000")
            else:
                cells.append(cell(vk, i, s))
        rows.append((vk, "|".join(attr) or "0", cells))
        if k["cap"] & klc.SGCAP:
            caps = ((k["caps"] or []) + [None, None])[:2]
            capcells = [f"0x{ord(c):04X}" if c and len(c) == 1 else WCH_NONE for c in caps]
            rows.append((0xFF, "0", capcells + [WCH_NONE] * 4))
        seen.add(vk)
    # keys every layout has (as in MSKLC output)
    std = {0x08: ("\b", "\b", "\x7f"), 0x1B: ("\x1b", "\x1b", "\x1b"), 0x0D: ("\r", "\r", "\n"),
           0x03: ("\x03", "\x03", "\x03"), 0x09: ("\t", "\t", None), 0x6B: ("+", "+", None),
           0x6F: ("/", "/", None), 0x6A: ("*", "*", None), 0x6D: ("-", "-", None)}
    for vk, (a, b, c) in std.items():
        if vk not in seen:
            rows.append((vk, "0", [f"0x{ord(x):04X}" if x else WCH_NONE for x in (a, b, c)] + [WCH_NONE] * 3))
    numpad = [(0x60 + d, str(d)) for d in range(10)] + numpad
    return rows, numpad, ligs


def emit_kbd(lang: dict, data: dict) -> str:
    rows, numpad, ligs = kbd_tables(data)
    out = [f"/* GENERATED by tools/gen_tables.py: keyboard layout DLL {lang['kbd_dll']} "
           f"({lang['english']}, KLID {lang['klid']}). Do not edit by hand. */",
           '#include "kbdtables.h"', "",
           "static KDATA VK_TO_WCHARS6 aVkToWch6[] = {"]
    for vk, attr, cells in rows:
        out.append(f"    {{0x{vk:02X}, {attr}, {{{', '.join(cells)}}}}},")
    out += ["    {0, 0, {0}}", "};", "", "static KDATA VK_TO_WCHARS1 aVkToWchNum[] = {"]
    for vk, ch in numpad:
        out.append(f"    {{0x{vk:02X}, 0, {{0x{ord(ch):04X}}}}},")
    out += ["    {0, 0, {0}}", "};", "", "static KDATA LIGATURE4 aLigature[] = {"]
    for vk, col, chars in ligs:
        out.append(f"    {{0x{vk:02X}, {col}, {{{', '.join(chars)}}}}},")
    out += ["    {0, 0, {0}}", "};", "", '#include "kbd_common.inc"', ""]
    return "\n".join(out)


def write(name: str, text: str, newline: str = "\n") -> None:
    with open(os.path.join(GEN, name), "w", encoding="utf-8", newline=newline) as f:
        f.write(text)


def main() -> int:
    os.makedirs(GEN, exist_ok=True)
    for lang in LANGUAGES:
        data = load(lang)
        write(f"tables_{lang['id'].lower()}.h", emit_table(lang, data))
        write(f"product_{lang['id']}.h", emit_product(lang))
        write(f"kbd_{lang['id'].lower()}.c", emit_kbd(lang, data))
        print(f"{lang['id']:4} {lang['english']:10} {len(data['keys'])} keys, "
              f"{len(data['vowels'])} vowel keys, {len(data['ext'])} x-combinations")
    # D28: what moved to / was added on the Caps Lock layer, for review
    rep = []
    for lang in LANGUAGES:
        rep.append(f"== {lang['english']} ({lang['id']})")
        rep += ["   " + line for line in load(lang)["caps_report"]]
    write("caps_layer_report.txt", "\n".join(rep) + "\n")
    write("product_select.h", emit_select())
    write("version.h", emit_version())
    write("settings_languages.h", emit_settings_langs())
    with open(os.path.join(ROOT, "docs", "KEYBOARDS.html"), "w", encoding="utf-8", newline="\n") as f:
        f.write(emit_keyboards_html())
    with open(os.path.join(GEN, "languages.cmd"), "w", encoding="ascii", newline="") as f:
        f.write(emit_cmd())
    # NSIS reads UTF-8 with BOM reliably
    with open(os.path.join(GEN, "languages.nsh"), "w", encoding="utf-8-sig", newline="\r\n") as f:
        f.write(emit_nsh())
    return 0


if __name__ == "__main__":
    sys.exit(main())
