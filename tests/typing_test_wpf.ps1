# Live typing test in a WPF TextBox (full TSF document context, like Word,
# Chrome and the Windows 11 Notepad). Needs the Sanskrit or Kannada product
# installed and in the user's language list.
#   powershell -STA -File tests\typing_test_wpf.ps1 -Lang sa-IN
param([string]$Lang = 'sa-IN')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class Inp {
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit, Size = 40)] struct INPUT { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KEYBDINPUT ki; }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] i, int cb);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint type);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    static INPUT K(ushort vk, bool up) {
        var i = new INPUT(); i.type = 1; i.ki.wVk = vk; i.ki.wScan = (ushort)MapVirtualKey(vk, 0);
        i.ki.dwFlags = (up ? 2u : 0u) | ((vk >= 0x21 && vk <= 0x28) ? 1u : 0u); return i;
    }
    public static void Key(ushort vk, bool shift) {
        var l = new System.Collections.Generic.List<INPUT>();
        if (shift) l.Add(K(0xA0, false));
        l.Add(K(vk, false)); l.Add(K(vk, true));
        if (shift) l.Add(K(0xA0, true));
        SendInput((uint)l.Count, l.ToArray(), Marshal.SizeOf(typeof(INPUT)));
    }
}
'@

function Pump([int]$ms) {
    $end = [DateTime]::Now.AddMilliseconds($ms)
    while ([DateTime]::Now -lt $end) {
        $frame = New-Object System.Windows.Threading.DispatcherFrame
        [void][System.Windows.Threading.Dispatcher]::CurrentDispatcher.BeginInvoke(
            [System.Windows.Threading.DispatcherPriority]::Background,
            [Action]{ $frame.Continue = $false })
        [System.Windows.Threading.Dispatcher]::PushFrame($frame)
        Start-Sleep -Milliseconds 10
    }
}

$win = New-Object System.Windows.Window
$win.Title = 'Sulekhani WPF typing test'; $win.Width = 600; $win.Height = 200
$box = New-Object System.Windows.Controls.TextBox
$box.AcceptsReturn = $true; $box.FontSize = 20
$win.Content = $box
$win.Show(); [void]$win.Activate(); [void]$box.Focus()
[System.Windows.Input.InputLanguageManager]::SetInputLanguage($box, [Globalization.CultureInfo]::new($Lang))
[System.Windows.Input.InputLanguageManager]::Current.CurrentInputLanguage = [Globalization.CultureInfo]::new($Lang)
Pump 2500
$hwnd = (New-Object System.Windows.Interop.WindowInteropHelper $win).Handle
"input language: " + [System.Windows.Input.InputLanguageManager]::Current.CurrentInputLanguage

$fail = 0
function Run($name, $keys, $want) {
    $box.Text = ''; [void]$win.Activate(); [void]$box.Focus(); Pump 150
    # End key = caret moves (like a click), so each test starts a fresh syllable
    foreach ($k in (@('END') + $keys)) {
        if ([Inp]::GetForegroundWindow() -ne $hwnd) { 'ABORT: lost foreground'; exit 3 }
        switch -CaseSensitive ($k) {
            'END' { [Inp]::Key(0x23, $false) }
            'BS'  { [Inp]::Key(0x08, $false) }
            'RIGHT' { [Inp]::Key(0x27, $false) }
            'LEFT' { [Inp]::Key(0x25, $false) }
            default {
                $c = [char]$k
                $vk = [uint16][char]::ToUpper($c)
                if ($c -eq ' ') { $vk = 0x20 }
                [Inp]::Key($vk, [char]::IsUpper($c))
            }
        }
        Pump 300
    }
    Pump 1200
    $got = $box.Text
    if ($got -ceq $want) { "ok   $name" }
    else {
        $script:fail++
        "FAIL $name`n  got:  " + (($got.ToCharArray() | ForEach-Object { '{0:X4}' -f [int]$_ }) -join ' ') +
        "`n  want: " + (($want.ToCharArray() | ForEach-Object { '{0:X4}' -f [int]$_ }) -join ' ')
    }
}
function S([int[]]$cps) { -join ($cps | ForEach-Object { [char]$_ }) }

if ($Lang -like 'sa*') {
    Run 'ka e'         @('k','e')          (S 0x915,0x947)
    Run 'ka i'         @('k','i')          (S 0x915,0x93F)
    Run 'i alone'      @('i')              (S 0x907)
    Run 'ka space i'   @('k',' ','i')      (S 0x915,0x20,0x907)
    Run 'ka ka e'      @('k','k','e')      (S 0x915,0x915,0x947)
    Run 'ka a i'       @('k','a','i')      (S 0x915,0x907)
    Run 'e a avagraha' @('e','a')          (S 0x90F,0x93D)
    Run 'ka e bksp o'  @('k','e','BS','o') (S 0x915,0x94B)
    Run 'ka bksp i'    @('k','BS','i')     (S 0x907)
    Run 'ka left i'    @('k','LEFT','i')   (S 0x907,0x915)
    Run 'kamala'       @('k','m','l','A')  (S 0x915,0x92E,0x932,0x93E)
} else {
    Run 'ka e'         @('k','e')          (S 0xC95,0xCC6)
    Run 'ka i'         @('k','i')          (S 0xC95,0xCBF)
    Run 'i alone'      @('i')              (S 0xC87)
    Run 'ka space i'   @('k',' ','i')      (S 0xC95,0x20,0xC87)
    Run 'ka e bksp o'  @('k','e','BS','o') (S 0xC95,0xCCA)
    Run 'ka left i'    @('k','LEFT','i')   (S 0xC87,0xC95)
}
$win.Close()
if ($fail) { "$fail FAILED"; exit 1 } else { 'all passed' }
