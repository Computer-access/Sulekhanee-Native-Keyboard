# Live test of "Edit layout" (D21): drives the editor in build\SulekhaneeSettings.exe
# with window messages (Kannada, Shift+7 = vowel ಐ / ೈ), checks the key file it
# writes, then types with the debug text service (typing_test.exe ... mykeys).
# Restores the user's key file (or removes the test file) and the keyboard.
#   powershell -File tests\mykeys_test.ps1
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
. (Join-Path $PSScriptRoot 'live_common.ps1')
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class Dlg {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr d, int id);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, string l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, StringBuilder l);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    public static string ItemText(IntPtr combo, int i) {
        int n = (int)SendMessage(combo, 0x0149, (IntPtr)i, IntPtr.Zero);   // CB_GETLBTEXTLEN
        var sb = new StringBuilder(n + 1); SendMessage(combo, 0x0148, (IntPtr)i, sb); return sb.ToString();
    }
    public static string Text(IntPtr h) { var sb = new StringBuilder(512); SendMessage(h, 0x000D, (IntPtr)512, sb); return sb.ToString(); }
}
'@
$CB_GETCOUNT = 0x0146; $CB_SETCURSEL = 0x014E; $WM_COMMAND = 0x0111; $WM_SETTEXT = 0x000C; $BM_CLICK = 0x00F5
$BM_SETCHECK = 0x00F1; $CBN_SELCHANGE = 1
$IDC_MYKEYS = 292; $IDC_MK_KEY = 303; $IDC_MK_NORMAL = 305; $IDC_MK_VOWEL = 306; $IDC_MK_TEXT = 308
$IDC_MK_MATRA = 310; $IDC_MK_SAVE = 312; $IDC_MK_STATUS = 315

$file = "$env:APPDATA\Sulekhanee\keys_KN.txt"
$backup = $null
if (Test-Path $file) { $backup = [IO.File]::ReadAllBytes($file) }
$settings = $null
$fail = 0
$saved = Save-Keyboard
try {
    if (Test-Path $file) { Remove-Item $file }
    $settings = Start-Process (Resolve-Path build\SulekhaneeSettings.exe) -PassThru
    $main = [IntPtr]::Zero
    for ($i = 0; $i -lt 120 -and $main -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $main = [Dlg]::FindWindow('#32770', "Sulekhanee Native Keyboard Settings $((Select-String generated\settings_languages.h -Pattern 'kVersion\[\] = L"([^"]+)"').Matches[0].Groups[1].Value)") }
    if ($main -eq [IntPtr]::Zero) { throw 'Settings window not found' }
    Start-Sleep 3   # the dialog reads the language list first
    [void][Dlg]::PostMessage([Dlg]::GetDlgItem($main, $IDC_MYKEYS), $BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero)
    $ed = [IntPtr]::Zero
    for ($i = 0; $i -lt 40 -and $ed -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $ed = [Dlg]::FindWindow('#32770', 'Edit layout') }
    if ($ed -eq [IntPtr]::Zero) { throw 'Edit layout window not found' }
    "language: " + [Dlg]::Text([Dlg]::GetDlgItem($ed, 301))
    $combo = [Dlg]::GetDlgItem($ed, $IDC_MK_KEY)
    $n = [int][Dlg]::SendMessage($combo, $CB_GETCOUNT, [IntPtr]::Zero, [IntPtr]::Zero)
    "keys offered: $n"
    $idx = -1
    for ($i = 0; $i -lt $n; $i++) { if ([Dlg]::ItemText($combo, $i).StartsWith('Shift+7 ')) { $idx = $i; break } }
    if ($idx -lt 0) { throw 'Shift+7 not in the key list' }
    "before: " + [Dlg]::ItemText($combo, $idx)
    [void][Dlg]::SendMessage($combo, $CB_SETCURSEL, [IntPtr]$idx, [IntPtr]::Zero)
    [void][Dlg]::SendMessage($ed, $WM_COMMAND, [IntPtr](($CBN_SELCHANGE -shl 16) -bor $IDC_MK_KEY), $combo)
    "normally: " + [Dlg]::Text([Dlg]::GetDlgItem($ed, $IDC_MK_NORMAL))
    $vowel = [Dlg]::GetDlgItem($ed, $IDC_MK_VOWEL)
    [void][Dlg]::SendMessage($vowel, $BM_SETCHECK, [IntPtr]1, [IntPtr]::Zero)
    [void][Dlg]::SendMessage($ed, $WM_COMMAND, [IntPtr]$IDC_MK_VOWEL, $vowel)
    [void][Dlg]::SendMessage([Dlg]::GetDlgItem($ed, $IDC_MK_TEXT), $WM_SETTEXT, [IntPtr]::Zero, [string][char]0x0C90)   # ಐ
    [void][Dlg]::SendMessage([Dlg]::GetDlgItem($ed, $IDC_MK_MATRA), $WM_SETTEXT, [IntPtr]::Zero, 'U+0CC8')
    [void][Dlg]::PostMessage([Dlg]::GetDlgItem($ed, $IDC_MK_SAVE), $BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep 1
    "status: " + [Dlg]::Text([Dlg]::GetDlgItem($ed, $IDC_MK_STATUS))
    "after: " + [Dlg]::ItemText($combo, $idx)
    $content = [IO.File]::ReadAllText($file, [Text.Encoding]::UTF8)
    $line = ($content -split "`n" | Where-Object { $_ -match '^Shift\+7 = ' }) -join ''
    "file line: $line"
    if ($line.Trim() -ne ("Shift+7 = " + [char]0x0C90 + " / U+0CC8")) { $fail++; 'FAIL file line' } else { 'ok   file line' }
    [void][Dlg]::PostMessage($ed, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)    # WM_CLOSE: My keys
    Start-Sleep -Milliseconds 500
    [void][Dlg]::PostMessage($main, 0x0111, [IntPtr]2, [IntPtr]::Zero)      # IDCANCEL: Settings (nothing applied)
    Start-Sleep 1

    # type with the file in place (debug text service, HKCU override for this test)
    $dll = Build-DebugDll 'kn' 'kn_dbg'
    Set-Override 'kn' $dll
    & .\build\typing_test.exe kn plain mykeys
    if ($LASTEXITCODE -ne 0) { $fail++ }
    & .\build\typing_test.exe kn edit mykeys
    if ($LASTEXITCODE -ne 0) { $fail++ }
}
finally {
    if ($settings -and -not $settings.HasExited) { Stop-Process -Id $settings.Id -Force -ErrorAction SilentlyContinue }
    Restore-Everything 'kn' $saved
    if ($backup) { [IO.File]::WriteAllBytes($file, $backup); 'key file restored' }
    elseif (Test-Path $file) { Remove-Item $file; 'test key file removed' }
}
if ($fail) { "$fail FAILED"; exit 1 } else { 'all passed' }
