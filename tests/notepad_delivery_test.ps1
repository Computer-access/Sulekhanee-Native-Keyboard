# Which way of delivering a character does NVDA echo once in the Windows 11
# Notepad? No Sulekhanee keyboard involved (English layout). Opens Notepad (none
# may be running), sends characters three ways, prints NVDA speech, clears the
# text and closes Notepad.
#   powershell -File tests\notepad_delivery_test.ps1
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
if (Get-Process Notepad -ErrorAction SilentlyContinue) { 'Notepad is already running - close it first.'; exit 2 }
. (Join-Path $PSScriptRoot 'live_common.ps1')
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class Dlv {
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit, Size = 40)] struct INPUT { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KEYBDINPUT ki; }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] i, int cb);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [StructLayout(LayoutKind.Sequential)] public struct GUITHREADINFO { public int cbSize, flags; public IntPtr active, focus, capture, menuOwner, moveSize, caret; public int l, t, r, b; }
    [DllImport("user32.dll")] public static extern bool GetGUIThreadInfo(uint tid, ref GUITHREADINFO g);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr pid);
    public static void Unicode(char c) {
        var a = new INPUT[2];
        a[0].type = a[1].type = 1;
        a[0].ki.wScan = a[1].ki.wScan = c;
        a[0].ki.dwFlags = 4; a[1].ki.dwFlags = 4 | 2;   // KEYEVENTF_UNICODE (| KEYUP)
        SendInput(2, a, Marshal.SizeOf(typeof(INPUT)));
    }
    public static IntPtr Focus(IntPtr top) {
        var g = new GUITHREADINFO(); g.cbSize = Marshal.SizeOf(g);
        GetGUIThreadInfo(GetWindowThreadProcessId(top, IntPtr.Zero), ref g);
        return g.focus;
    }
}
'@
$proc = $null
try {
    Start-Process notepad.exe
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 40 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $h = [Live]::FindByClassPrefix('Notepad') }
    if ($h -eq [IntPtr]::Zero) { throw 'Notepad window not found' }
    $proc = Get-Process Notepad | Select-Object -First 1
    Start-Sleep 3
    [void][Live]::SetForegroundWindow($h)
    Start-Sleep 1
    $focus = [Dlv]::Focus($h)
    $sb = New-Object Text.StringBuilder 64; [void][Live]::GetClassName($focus, $sb, 64)
    "focus window class: $sb"
    function Clear-Text {
        if (-not [Live]::IsFront($h)) { throw 'ABORT: Notepad lost the foreground' }
        [Live]::Key(0x41, $false, $true); Start-Sleep -Milliseconds 150
        [Live]::Key(0x2E, $false, $false); Start-Sleep -Milliseconds 400
    }
    foreach ($way in 'unicode-keystroke', 'posted-wm-char') {
        Clear-Text
        $n = Get-NvdaLine
        foreach ($c in [char]0x0C8F, [char]0x0C95, [char]0x0CC6) {   # ಏ ಕ ೆ
            if (-not [Live]::IsFront($h)) { throw 'ABORT: Notepad lost the foreground' }
            if ($way -eq 'unicode-keystroke') { [Dlv]::Unicode($c) }
            else { [void][Dlv]::PostMessage($focus, 0x0102, [IntPtr][int]$c, [IntPtr]1) }
            Start-Sleep -Milliseconds 400
        }
        [Live]::Key(0x20, $false, $false)   # Space
        Start-Sleep -Milliseconds 800
        "$way : " + ((Get-Content $NvdaLog -Encoding UTF8 | Select-Object -Skip $n | Select-String '^Speaking |typed word' | ForEach-Object { $_.Line }) -join ' || ')
    }
    Clear-Text
}
finally {
    if ($proc) {
        [void]$proc.CloseMainWindow(); Start-Sleep 2
        if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }
    }
}
