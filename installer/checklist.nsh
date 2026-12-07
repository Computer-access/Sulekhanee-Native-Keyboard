; Sulekhanee Native Keyboard - a list of check boxes for nsDialogs pages.
; Included by sulekhanee.nsi (needs nsDialogs.nsh, LogicLib.nsh, WinMessages.nsh).
Var LV            ; the list of check boxes on the current page
Var LVROW         ; the number of rows in it

; A list of check boxes (a standard list view with LVS_EX_CHECKBOXES): one tab stop,
; Up / Down move, Space ticks; screen readers read each row with "checked".
!define /ifndef LVM_GETITEMCOUNT 0x1004
!define /ifndef LVM_SETCOLUMNWIDTH 0x101E
!define /ifndef LVM_SETITEMSTATE 0x102B
!define /ifndef LVM_GETITEMSTATE 0x102C
!define /ifndef LVM_SETEXTENDEDLISTVIEWSTYLE 0x1036
!define /ifndef LVM_INSERTITEMW 0x104D
!define /ifndef LVM_INSERTCOLUMNW 0x1061

!macro LV_Create
  ; LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER
  nsDialogs::CreateControl "SysListView32" ${WS_CHILD}|${WS_VISIBLE}|${WS_TABSTOP}|0x400D ${WS_EX_CLIENTEDGE} 0 22u 100% 98u ""
  Pop $LV
  SendMessage $LV ${LVM_SETEXTENDEDLISTVIEWSTYLE} 0x24 0x24   ; check boxes, full row select
  System::Call '*(i 0, i 0, i 0, p 0, i 0, i 0) p .r0'        ; one column
  SendMessage $LV ${LVM_INSERTCOLUMNW} 0 $0
  System::Free $0
  StrCpy $LVROW 0
!macroend

; sets the check box of row ROW: ON = 1 ticked, 0 not ticked
!macro LV_SetCheck ROW ON
  IntOp $2 ${ON} + 1
  IntOp $2 $2 << 12
  System::Call '*(i 0, i 0, i 0, i r2, i 0xF000, p 0, i 0, i 0, p 0) p .r0'
  SendMessage $LV ${LVM_SETITEMSTATE} ${ROW} $0
  System::Free $0
!macroend

; OUT = 1 when row ROW is ticked, else 0
!macro LV_GetCheck ROW OUT
  SendMessage $LV ${LVM_GETITEMSTATE} ${ROW} 0xF000 ${OUT}
  IntOp ${OUT} ${OUT} >> 12
  IntOp ${OUT} ${OUT} - 1
  ${If} ${OUT} < 0
    StrCpy ${OUT} 0
  ${EndIf}
!macroend

; adds a row with TEXT, ticked when CHECKED is 1
!macro LV_Add TEXT CHECKED
  StrCpy $1 "${TEXT}"
  System::Call '*(i 1, i $LVROW, i 0, i 0, i 0, t r1, i 0, i 0, p 0) p .r0'   ; LVIF_TEXT
  SendMessage $LV ${LVM_INSERTITEMW} 0 $0
  System::Free $0
  ${If} ${CHECKED} == 1
    !insertmacro LV_SetCheck $LVROW 1
  ${EndIf}
  IntOp $LVROW $LVROW + 1
!macroend

; after the rows: full width, the first row selected, focus in the list, and the
; buttons that tick or untick every row
!macro LV_Done
  SendMessage $LV ${LVM_SETCOLUMNWIDTH} 0 -2
  System::Call '*(i 0, i 0, i 0, i 3, i 3, p 0, i 0, i 0, p 0) p .r0'   ; focused + selected
  SendMessage $LV ${LVM_SETITEMSTATE} 0 $0
  System::Free $0
  ${NSD_CreateButton} 0 124u 30% 14u "Tick &all"
  Pop $0
  ${NSD_OnClick} $0 LV_TickAll
  ${NSD_CreateButton} 32% 124u 30% 14u "&Untick all"
  Pop $0
  ${NSD_OnClick} $0 LV_UntickAll
  ${NSD_SetFocus} $LV
!macroend

Function LV_SetAll   ; $3 = 1 tick, 0 untick
  SendMessage $LV ${LVM_GETITEMCOUNT} 0 0 $4
  StrCpy $5 0
  ${While} $5 < $4
    !insertmacro LV_SetCheck $5 $3
    IntOp $5 $5 + 1
  ${EndWhile}
FunctionEnd

Function LV_TickAll
  Pop $0
  StrCpy $3 1
  Call LV_SetAll
FunctionEnd

Function LV_UntickAll
  Pop $0
  StrCpy $3 0
  Call LV_SetAll
FunctionEnd
