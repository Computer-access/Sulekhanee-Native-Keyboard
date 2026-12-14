// Sulekhanee Editor resources (D34).
#pragma once
#define IDI_EDITOR          1
#define IDM_MAIN            100

// dialogs
#define IDD_GOTO            200
#define IDC_GOTO_LABEL      201
#define IDC_GOTO_LINE       202
#define IDD_SETTINGS        210
#define IDC_S_START_LABEL   211
#define IDC_S_START         212
#define IDC_S_TOGGLE_LABEL  213
#define IDC_S_TOGGLE        214
#define IDC_S_ENGLISH_LABEL 215
#define IDC_S_ENGLISH       216
#define IDC_S_ENC_LABEL     217
#define IDC_S_ENC           218
#define IDC_S_ANNOUNCE      219
#define IDC_S_ONTOP         220
#define IDC_S_HINT          221
#define IDC_S_SPEECH_LABEL  222
#define IDC_S_SPEECH        223
#define IDC_S_SLOTS         224    // button: the Alt+number keys dialog
#define IDC_S_GROUP_LANG    225
#define IDC_S_GROUP_FILES   226
#define IDC_S_GROUP_SPEECH  227
#define IDD_SLOTS           230    // languages of the Alt+number keys
#define IDC_SL_LIST_LABEL   231
#define IDC_SL_LIST         232
#define IDC_SL_LANG_LABEL   233
#define IDC_SL_LANG         234
#define IDC_SL_DEFAULTS     235
#define IDC_SL_HINT         236

// File
#define IDM_NEW             1000
#define IDM_NEWWINDOW       1001
#define IDM_OPEN            1002
#define IDM_SAVE            1004
#define IDM_SAVEAS          1005
#define IDM_EXPORTDOCX      1006
#define IDM_PRINT           1007
#define IDM_EXIT            1008
#define IDM_ENC_FIRST       1010   // 1010..1014: Encoding (same order as Encoding)
#define IDM_RECENT_FIRST    1020   // 1020..1029: recent files
#define IDM_RECENT_NONE     1030
#define IDM_OPENOLD_FIRST   1040   // 1040..1043: open an old-font file (LegacyFont order)
// Edit
#define IDM_UNDO            1100
#define IDM_REDO            1101
#define IDM_CUT             1102
#define IDM_COPY            1103
#define IDM_PASTE           1104
#define IDM_DELETE          1105
#define IDM_FIND            1106
#define IDM_FINDNEXT        1107
#define IDM_FINDPREV        1108
#define IDM_REPLACE         1109
#define IDM_GOTO            1110
#define IDM_SELECTALL       1111
#define IDM_TIMEDATE        1112
// Format
#define IDM_WORDWRAP        1200
#define IDM_FONT            1201
// View
#define IDM_ZOOMIN          1300
#define IDM_ZOOMOUT         1301
#define IDM_ZOOMRESET       1302
#define IDM_STATUSBAR       1303
#define IDM_ONTOP           1304
#define IDM_WHERE           1305   // say line, column and language
// Language
#define IDM_LANG_TOGGLE     1400
#define IDM_LANG_NEXT       1401
#define IDM_LANG_PREV       1402
#define IDM_LANG_ENGLISH    1410
#define IDM_LANG_FIRST      1411   // 1411..1423: one item per language (kLangs order)
#define IDM_KEYS_EDIT       1440
#define IDM_KEYS_RELOAD     1441
#define IDM_KEYS_PAGE       1442
#define IDM_SLOT_FIRST      1450   // 1450..1459: Alt+1 .. Alt+9, Alt+0 of the current set
#define IDM_LANG_PAGE       1460   // Alt+Minus: the next set of Alt+number keys
#define IDM_SLOTS           1461   // choose the languages of the Alt+number keys
// Tools
#define IDM_CONV_LEGACY     1500   // old font to Unicode, the font chosen by the language
#define IDM_CONV_FIRST      1510   // 1510..1513: Nudi/Baraha, Kruti Dev, Bamini, Bijoy
#define IDM_DIGITS_ASCII    1501
#define IDM_DIGITS_SCRIPT   1502
#define IDM_WORDCOUNT       1503
#define IDM_SETTINGS        1504
// Help
#define IDM_MANUAL          1600
#define IDM_ABOUT           1601
