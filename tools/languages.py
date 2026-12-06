"""The one list of Sulekhanee Native Keyboard languages.

Everything per language is generated from this list: key tables, the DLL
identity header, the installer component list, the build list.
GUIDs must never change after a release (users' settings refer to them).
"""

# id: short product id, used in DLL names (SULEKHANEE_<id>64.dll)
# lang: Windows LANGID, tag: BCP-47 tag for the user language list
# name: display name shown by Windows (developer's naming rule, D13)
# english: English name for the installer and docs
# source: ("klc", file) = developer's own layout + DECISIONS.md rules,
#         ("chart", file) = key chart in input/layouts/<file>.tsv
LANGUAGES = [
    dict(id="KN", lang=0x044B, tag="kn-IN", english="Kannada",
         name="ಕನ್ನಡ ಸುಲೇಖನೀ(India)", source=("klc", "Kannada.klc"),
         clsid="C6DFA4E9-8238-4725-A2C9-8C76981EDBB7", profile="39EF67C7-62E2-445D-801D-AAA74C6C7D2E"),
    dict(id="SA", lang=0x044F, tag="sa-IN", english="Sanskrit",
         name="संस्कृतं सुलेखनी(India)", source=("klc", "Sanskrit.klc"),
         clsid="321F08CD-7B06-4D4A-B1C9-B0A2D5A86009", profile="EF500F14-252D-46B6-BD33-83DCE1260A13"),
    dict(id="HI", lang=0x0439, tag="hi-IN", english="Hindi",
         name="हिन्दी सुलेखनी(India)", source=("chart", "dev"),
         clsid="BB224FD4-30A0-4160-BD8C-AD8DAEF1E108", profile="891329E8-2F4F-4C70-98F6-24536C502888"),
    dict(id="MR", lang=0x044E, tag="mr-IN", english="Marathi",
         name="मराठी सुलेखनी(India)", source=("chart", "dev"),
         clsid="0ED31D27-B1B2-47F7-B196-1CB4BCD03B28", profile="A75B2D01-3FAE-49EA-AA39-1E940BFD6B34"),
    dict(id="KOK", lang=0x0457, tag="kok-IN", english="Konkani",
         name="कोंकणी सुलेखनी(India)", source=("chart", "dev"),
         clsid="E5F4E6EE-AD3E-48DC-8AAA-FB361F568189", profile="0EDF5303-A390-4F3D-9B80-2195E85AB68A"),
    dict(id="TE", lang=0x044A, tag="te-IN", english="Telugu",
         name="తెలుగు సులేఖనీ(India)", source=("chart", "tel"),
         clsid="3E92F604-BC99-49BA-9FF2-661F7908BAD3", profile="8D0E53F9-8B33-4FA2-8DF1-BE20BF34E8FE"),
    dict(id="TA", lang=0x0449, tag="ta-IN", english="Tamil",
         name="தமிழ் சுலேகனீ(India)", source=("chart", "tam"),
         clsid="F3F7D1D1-8DA7-43CB-9BD7-1D0177AB2458", profile="3CDD63F0-6517-44F5-9099-7C54D2A26B68"),
    dict(id="ML", lang=0x044C, tag="ml-IN", english="Malayalam",
         name="മലയാളം സുലേഖനീ(India)", source=("chart", "mal"),
         clsid="A47F4294-BE43-4E91-A34B-63A5576258C2", profile="6CEF5539-F48B-4B85-A3D3-7FD970ED3B2D"),
    dict(id="PA", lang=0x0446, tag="pa-IN", english="Punjabi",
         name="ਪੰਜਾਬੀ ਸੁਲੇਖਨੀ(India)", source=("chart", "gur"),
         clsid="5483DD57-E089-441F-B9DF-05F766F088D6", profile="49F79893-3555-49DE-ACF1-42F40FCA0326"),
    dict(id="GU", lang=0x0447, tag="gu-IN", english="Gujarati",
         name="ગુજરાતી સુલેખની(India)", source=("chart", "guj"),
         clsid="ED288189-824F-4E4D-B918-E0CD3287B2D4", profile="0B8EAF75-4341-4504-B103-C7A1B2DA79A9"),
    dict(id="BN", lang=0x0445, tag="bn-IN", english="Bengali",
         name="বাংলা সুলেখনী(India)", source=("chart", "ben"),
         clsid="E23676C5-81EF-4583-9DB0-9EB60C32CFA7", profile="4232FA45-7529-4075-92CF-4DA060B659D7"),
    dict(id="AS", lang=0x044D, tag="as-IN", english="Assamese",
         name="অসমীয়া সুলেখনী(India)", source=("chart", "ben"),
         clsid="F97616F9-337E-47C6-B27D-0BC75C2BAA86", profile="29AC50C3-E929-416F-A55A-BD67D3598167"),
    dict(id="OR", lang=0x0448, tag="or-IN", english="Odia",
         name="ଓଡ଼ିଆ ସୁଲେଖନୀ(India)", source=("chart", "ori"),
         clsid="C2C3DA52-EE38-484B-9A6C-DB5D51D63D6E", profile="2B260FC7-7892-4584-A3CB-58077DA16FEC"),
]

# Keyboard layout DLL (MSKLC style, D16): kbdsul<id>.dll, registered under
# HKLM\SYSTEM\CurrentControlSet\Control\Keyboard Layouts\<klid>. Never change these.
for _i, _l in enumerate(LANGUAGES, start=1):
    _l["klid"] = f"a5{_i:02x}{_l['lang']:04x}"
    _l["layout_id"] = f"0a5{_i:x}"
    _l["kbd_dll"] = f"kbdsul{_l['id'].lower()}.dll"

PRODUCT_NAME = "Sulekhanee Native Keyboard"
PUBLISHER = "Computer Access group"
VERSION = "3.5.3"  # a release tag must be V + this (the build checks it)
