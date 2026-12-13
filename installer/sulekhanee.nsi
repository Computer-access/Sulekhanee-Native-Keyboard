; Sulekhanee Native Keyboard - universal installer (all languages, user picks).
; Build with build_installer.cmd (needs the DLLs and the settings program in build\).
;
; Accessibility: only standard Windows controls (MUI2 pages plus two nsDialogs
; pages with a list of check boxes: arrows move, Space ticks, screen readers say
; "checked"), every control has text, no images that carry information, keyboard
; access everywhere.
Unicode true
ManifestDPIAware true
!include MUI2.nsh
!include nsDialogs.nsh
!include LogicLib.nsh
!include x64.nsh
!include WinMessages.nsh
!include WinVer.nsh
!include StrFunc.nsh
!include FileFunc.nsh
!include "..\generated\languages.nsh"
${StrStr}

!ifndef OUTDIR
  !define OUTDIR "..\output"
!endif
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SulekhaneeNativeKeyboard"
!define PREFS_KEY "Software\Sulekhanee\NativeKeyboard"

Name "${PRODUCT_NAME}"
Caption "${PRODUCT_NAME} ${VERSION} Setup"
OutFile "${OUTDIR}\SulekhaneeNativeKeyboard-Setup-${VERSION}.exe"
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\Sulekhanee Native Keyboard"
BrandingText "${PRODUCT_NAME} ${VERSION}"
ShowInstDetails show
ShowUninstDetails show
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "${PRODUCT_NAME} Setup"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "GPL-3.0-or-later, ${PUBLISHER}"

Var SELCOUNT
Var REMOVING      ; installed keyboards that are not ticked (names, one per line)
Var LISTOUT       ; the user's language list before installing (TIP= lines)
Var LISTCHANGES   ; changes for the Alt+Shift list, for langlist.ps1 -Action apply
Var SILENT_LANGS  ; silent install: ",kn,sa," from /LANGS=kn,sa ("" = all keyboards)
Var SILENT_LIST   ; silent install: ",kn," from /LIST=kn (keyboards to add to the Alt+Shift list)
!include "checklist.nsh"
!insertmacro DeclareLanguageVars
!insertmacro DeclareListVars

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\SulekhaneeSettings.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open Sulekhanee Settings"
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\USER_MANUAL.html"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Show the user manual"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!define MUI_FINISHPAGE_TEXT "The keyboards are installed. Press Alt+Shift or Win+Space to switch to them.$\r$\n$\r$\nApps that were already open may need a restart. If a keyboard does not appear, sign out and sign in again."

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
Page custom LanguagesPage LanguagesPageLeave
Page custom ListPage ListPageLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; ---------------------------------------------------------------------------
; Copy a system DLL that may be loaded by running apps: rename the old one
; (allowed while it is in use) and delete it at the next restart.
!macro PutDll SRC DEST
  ${If} ${FileExists} "${DEST}"
    Delete "${DEST}.old"
    Rename "${DEST}" "${DEST}.old"
    Delete /REBOOTOK "${DEST}.old"
  ${EndIf}
  File "/oname=${DEST}" "${SRC}"
!macroend

!macro RegSvr EXE DLL
  ExecWait '"${EXE}" /s "${DLL}"' $0
  ${If} $0 != 0
    MessageBox MB_ICONSTOP "Could not register ${DLL} (error $0)." /SD IDOK
    Abort
  ${EndIf}
!macroend

!macro UnRegDll EXE DLL
  ${If} ${FileExists} "${DLL}"
    ExecWait '"${EXE}" /u /s "${DLL}"'
    Delete /REBOOTOK "${DLL}"
  ${EndIf}
  Delete /REBOOTOK "${DLL}.old"
!macroend

!define KL_KEY "SYSTEM\CurrentControlSet\Control\Keyboard Layouts"

!macro InstallLanguage ID TAG TIP KLID LID KBD TEXT
  DetailPrint "Installing keyboard ${ID}"
  ; 1. the keyboard layout DLL (MSKLC style, D16) - before the text service,
  ;    which registers it as its layout
  ${If} ${RunningX64}
    ${DisableX64FSRedirection}
    !insertmacro PutDll "..\build\kbd\x64\${KBD}" "$WINDIR\System32\${KBD}"
    ${EnableX64FSRedirection}
    !insertmacro PutDll "..\build\kbd\wow64\${KBD}" "$WINDIR\SysWOW64\${KBD}"
  ${Else}
    !insertmacro PutDll "..\build\kbd\x86\${KBD}" "$SYSDIR\${KBD}"
  ${EndIf}
  SetRegView 64
  WriteRegStr HKLM "${KL_KEY}\${KLID}" "Layout File" "${KBD}"
  WriteRegStr HKLM "${KL_KEY}\${KLID}" "Layout Text" "${TEXT}"
  WriteRegStr HKLM "${KL_KEY}\${KLID}" "Layout Id" "${LID}"
  SetRegView default
  ; D22: the base layout stays Windows' placeholder (00000409), which Windows
  ; hides. A Sulekhanee layout there (written by 2.5) is listed as a second
  ; keyboard that types only matras: set it back (sign-in screen settings).
  StrCpy $1 "${KLID}" "" 4
  ReadRegStr $2 HKU ".DEFAULT\Keyboard Layout\Substitutes" "0000$1"
  ${If} $2 == "${KLID}"
    WriteRegStr HKU ".DEFAULT\Keyboard Layout\Substitutes" "0000$1" "00000409"
  ${EndIf}
  ; 2. the text service (vowel rule)
  ${If} ${RunningX64}
    ${DisableX64FSRedirection}
    !insertmacro PutDll "..\build\SULEKHANEE_${ID}64.dll" "$WINDIR\System32\SULEKHANEE_${ID}64.dll"
    !insertmacro RegSvr "$WINDIR\System32\regsvr32.exe" "$WINDIR\System32\SULEKHANEE_${ID}64.dll"
    ${EnableX64FSRedirection}
    !insertmacro PutDll "..\build\SULEKHANEE_${ID}32.dll" "$WINDIR\SysWOW64\SULEKHANEE_${ID}32.dll"
    !insertmacro RegSvr "$WINDIR\SysWOW64\regsvr32.exe" "$WINDIR\SysWOW64\SULEKHANEE_${ID}32.dll"
  ${Else}
    !insertmacro PutDll "..\build\SULEKHANEE_${ID}32.dll" "$SYSDIR\SULEKHANEE_${ID}32.dll"
    !insertmacro RegSvr "$SYSDIR\regsvr32.exe" "$SYSDIR\SULEKHANEE_${ID}32.dll"
  ${EndIf}
!macroend

!macro UninstallLanguage ID TAG TIP KLID LID KBD TEXT
  DetailPrint "Removing keyboard ${ID}"
  ${If} ${FileExists} "$INSTDIR\langlist.ps1"
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\langlist.ps1" -Action remove -Tag ${TAG} -Tip "${TIP}" -Klid ${KLID}'
    Pop $0
  ${EndIf}
  ${If} ${RunningX64}
    ${DisableX64FSRedirection}
    !insertmacro UnRegDll "$WINDIR\System32\regsvr32.exe" "$WINDIR\System32\SULEKHANEE_${ID}64.dll"
    ${EnableX64FSRedirection}
    !insertmacro UnRegDll "$WINDIR\SysWOW64\regsvr32.exe" "$WINDIR\SysWOW64\SULEKHANEE_${ID}32.dll"
  ${Else}
    !insertmacro UnRegDll "$SYSDIR\regsvr32.exe" "$SYSDIR\SULEKHANEE_${ID}32.dll"
  ${EndIf}
  ; the keyboard layout DLL, after the text service that uses it
  SetRegView 64
  DeleteRegKey HKLM "${KL_KEY}\${KLID}"
  SetRegView default
  StrCpy $1 "${KLID}" "" 4
  ReadRegStr $2 HKU ".DEFAULT\Keyboard Layout\Substitutes" "0000$1"
  ${If} $2 == "${KLID}"
    WriteRegStr HKU ".DEFAULT\Keyboard Layout\Substitutes" "0000$1" "00000409"
  ${EndIf}
  ${If} ${RunningX64}
    ${DisableX64FSRedirection}
    Delete /REBOOTOK "$WINDIR\System32\${KBD}"
    Delete /REBOOTOK "$WINDIR\System32\${KBD}.old"
    ${EnableX64FSRedirection}
    Delete /REBOOTOK "$WINDIR\SysWOW64\${KBD}"
    Delete /REBOOTOK "$WINDIR\SysWOW64\${KBD}.old"
  ${Else}
    Delete /REBOOTOK "$SYSDIR\${KBD}"
    Delete /REBOOTOK "$SYSDIR\${KBD}.old"
  ${EndIf}
!macroend

; Versions up to 0.1.5 were called "Sulekhani" (one installer per language).
; They use the same CLSIDs, so they are unregistered before the new DLLs.
!macro RemoveOldSulekhani
  ${If} ${RunningX64}
    ${DisableX64FSRedirection}
    !insertmacro UnRegDll "$WINDIR\System32\regsvr32.exe" "$WINDIR\System32\SULEKHANI_KN64.dll"
    !insertmacro UnRegDll "$WINDIR\System32\regsvr32.exe" "$WINDIR\System32\SULEKHANI_SA64.dll"
    ${EnableX64FSRedirection}
    !insertmacro UnRegDll "$WINDIR\SysWOW64\regsvr32.exe" "$WINDIR\SysWOW64\SULEKHANI_KN32.dll"
    !insertmacro UnRegDll "$WINDIR\SysWOW64\regsvr32.exe" "$WINDIR\SysWOW64\SULEKHANI_SA32.dll"
  ${Else}
    !insertmacro UnRegDll "$SYSDIR\regsvr32.exe" "$SYSDIR\SULEKHANI_KN32.dll"
    !insertmacro UnRegDll "$SYSDIR\regsvr32.exe" "$SYSDIR\SULEKHANI_SA32.dll"
  ${EndIf}
  SetRegView 64
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SulekhaniKN"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SulekhaniSA"
  SetRegView default
  RMDir /r "$PROGRAMFILES64\Sulekhani"
!macroend

; ---------------------------------------------------------------------------
Function .onInit
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "${PRODUCT_NAME} needs Windows 10 or Windows 11." /SD IDOK
    Abort
  ${EndIf}
  !insertmacro DetectLanguages
  ; old Sulekhani keyboards count as installed: keep them ticked
  ${If} ${FileExists} "$WINDIR\Sysnative\SULEKHANI_KN64.dll"
  ${OrIf} ${FileExists} "$SYSDIR\SULEKHANI_KN32.dll"
    StrCpy $HAS_KN 1
  ${EndIf}
  ${If} ${FileExists} "$WINDIR\Sysnative\SULEKHANI_SA64.dll"
  ${OrIf} ${FileExists} "$SYSDIR\SULEKHANI_SA32.dll"
    StrCpy $HAS_SA 1
  ${EndIf}
  ; read the user's language list once, for the Alt+Shift page
  InitPluginsDir
  File "/oname=$PLUGINSDIR\langlist.ps1" "langlist.ps1"
  nsExec::ExecToStack 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$PLUGINSDIR\langlist.ps1" -Action list'
  Pop $0
  Pop $LISTOUT
  !insertmacro DetectListMembership
  ${If} ${Silent}
    ; Microsoft Store and other silent installs: no pages, so choose here. Never removes a keyboard.
    ${GetParameters} $1
    ${GetOptions} $1 "/LANGS=" $2
    ${If} ${Errors}
      StrCpy $SILENT_LANGS ""
    ${Else}
      StrCpy $SILENT_LANGS ",$2,"
    ${EndIf}
    ClearErrors
    ${GetOptions} $1 "/LIST=" $2
    ${If} ${Errors}
      StrCpy $SILENT_LIST ""
    ${Else}
      StrCpy $SILENT_LIST ",$2,"
    ${EndIf}
    ClearErrors
    !insertmacro SilentSelection
  ${EndIf}
FunctionEnd

Function LanguagesPage
  !insertmacro MUI_HEADER_TEXT "Choose keyboards" "Tick only the languages you want. Installed ones that are not ticked are removed."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 20u "&Keyboards to keep or install (arrow keys move, Space ticks). Ticked at the start: the keyboards in your Alt+Shift list. An installed keyboard that is not ticked is removed."
  Pop $0
  !insertmacro CreateLanguageList
  nsDialogs::Show
FunctionEnd

Function LanguagesPageLeave
  !insertmacro ReadLanguageCheckboxes
  ${If} $SELCOUNT == 0
    MessageBox MB_YESNO|MB_ICONQUESTION "No keyboard is ticked. All installed keyboards will be removed. Continue?" IDYES +2
    Abort
  ${ElseIf} $REMOVING != ""
    MessageBox MB_YESNO|MB_ICONQUESTION "These installed keyboards are not ticked and will be removed:$REMOVING$\r$\n$\r$\nContinue?" IDYES +2
    Abort
  ${EndIf}
FunctionEnd

Function ListPage
  ${If} $SELCOUNT == 0
    Abort   ; nothing to install: skip this page
  ${EndIf}
  !insertmacro MUI_HEADER_TEXT "Alt+Shift list" "Choose the keyboards that Alt+Shift and Win+Space switch to."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 20u "&Keyboards in your language list (arrow keys move, Space ticks). Unticked ones stay installed; you can add them later in Sulekhanee Settings."
  Pop $0
  !insertmacro CreateListList
  nsDialogs::Show
FunctionEnd

Function ListPageLeave
  !insertmacro ReadListCheckboxes
FunctionEnd

Section "Install"
  SetOutPath "$INSTDIR"
  File "langlist.ps1"
  File "tsfdefault.cs"   ; D25: makes Sulekhanee the language's default keyboard
  File "..\build\SulekhaneeSettings.exe"
  File "..\build\SulekhaneeEditor.exe"   ; D34: the editor with its own keys and settings
  File "/oname=USER_MANUAL.html" "..\docs\USER_MANUAL.html"
  File "/oname=KEYBOARDS.html" "..\docs\KEYBOARDS.html"
  File "/oname=LICENSE.txt" "..\LICENSE"
  File "/oname=CHANGELOG.txt" "..\CHANGELOG.md"

  !insertmacro RemoveOldSulekhani
  !insertmacro ApplyLanguages
  ${If} $LISTCHANGES != ""
    DetailPrint "Updating the Alt+Shift list"
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\langlist.ps1" -Action apply -ChangesFile "$LISTCHANGES"'
    Pop $0
    ${If} $0 != 0
      MessageBox MB_ICONEXCLAMATION "The Alt+Shift list could not be updated. Open Sulekhanee Settings to choose the keyboards." /SD IDOK
    ${EndIf}
  ${EndIf}

  CreateDirectory "$SMPROGRAMS\${PRODUCT_NAME}"
  CreateShortcut "$SMPROGRAMS\${PRODUCT_NAME}\Sulekhanee Settings.lnk" "$INSTDIR\SulekhaneeSettings.exe"
  CreateShortcut "$SMPROGRAMS\${PRODUCT_NAME}\Sulekhanee Editor.lnk" "$INSTDIR\SulekhaneeEditor.exe"
  CreateShortcut "$SMPROGRAMS\${PRODUCT_NAME}\User manual.lnk" "$INSTDIR\USER_MANUAL.html"
  CreateShortcut "$SMPROGRAMS\${PRODUCT_NAME}\Keys of every keyboard.lnk" "$INSTDIR\KEYBOARDS.html"
  CreateShortcut "$SMPROGRAMS\${PRODUCT_NAME}\Uninstall.lnk" "$INSTDIR\Uninstall.exe"

  WriteUninstaller "$INSTDIR\Uninstall.exe"
  SetRegView 64
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${PRODUCT_NAME}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\SulekhaneeSettings.exe"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UNINST_KEY}" "ModifyPath" '"$EXEPATH"'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  SetRegView default
SectionEnd

Section "Uninstall"
  !insertmacro UninstallAllLanguages
  Delete "$INSTDIR\langlist.ps1"
  Delete "$INSTDIR\tsfdefault.cs"
  Delete "$INSTDIR\SulekhaneeSettings.exe"
  Delete "$INSTDIR\SulekhaneeEditor.exe"
  Delete "$INSTDIR\USER_MANUAL.html"
  Delete "$INSTDIR\KEYBOARDS.html"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\CHANGELOG.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  RMDir /r "$SMPROGRAMS\${PRODUCT_NAME}"
  DeleteRegKey HKCU "${PREFS_KEY}"
  DeleteRegKey /ifempty HKCU "Software\Sulekhanee"
  SetRegView 64
  DeleteRegKey HKLM "${UNINST_KEY}"
  SetRegView default
  ${If} ${RebootFlag}
    MessageBox MB_YESNO "Restart Windows now to finish removing ${PRODUCT_NAME}?" /SD IDNO IDNO +2
    Reboot
  ${EndIf}
SectionEnd
