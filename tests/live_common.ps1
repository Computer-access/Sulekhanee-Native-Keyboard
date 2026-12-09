# Shared helpers for the live tests (word_test.ps1, notepad_test.ps1, ...).
# Dot-source it. Every change it makes is undone by Restore-Everything.

Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class Live {
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit, Size = 40)] struct INPUT { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KEYBDINPUT ki; }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] i, int cb);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint type);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetAncestor(IntPtr h, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    public static IntPtr FindByClassPrefix(string prefix) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => {
            var c = new StringBuilder(64); GetClassName(h, c, 64);
            if (IsWindowVisible(h) && c.ToString().StartsWith(prefix)) { found = h; return false; }
            return true;
        }, IntPtr.Zero);
        return found;
    }
    // true when the foreground window is h or belongs to the same top-level window
    public static bool IsFront(IntPtr h) {
        IntPtr f = GetForegroundWindow();
        return f == h || GetAncestor(f, 2) == GetAncestor(h, 2);
    }
    static INPUT K(ushort vk, bool up) {
        var i = new INPUT(); i.type = 1; i.ki.wVk = vk; i.ki.wScan = (ushort)MapVirtualKey(vk, 0);
        i.ki.dwFlags = (up ? 2u : 0u) | ((vk >= 0x21 && vk <= 0x2E) ? 1u : 0u); return i;
    }
    public static void Key(ushort vk, bool shift, bool ctrl) {
        var l = new System.Collections.Generic.List<INPUT>();
        if (ctrl) l.Add(K(0xA2, false));
        if (shift) l.Add(K(0xA0, false));
        l.Add(K(vk, false)); l.Add(K(vk, true));
        if (shift) l.Add(K(0xA0, true));
        if (ctrl) l.Add(K(0xA2, true));
        SendInput((uint)l.Count, l.ToArray(), Marshal.SizeOf(typeof(INPUT)));
    }
}
'@

$script:LiveRoot = Split-Path $PSScriptRoot
$script:NvdaLog = "$env:TEMP\nvda.log"
$script:Clsids = @{ kn = '{C6DFA4E9-8238-4725-A2C9-8C76981EDBB7}'; sa = '{321F08CD-7B06-4D4A-B1C9-B0A2D5A86009}';
                    hi = '{BB224FD4-30A0-4160-BD8C-AD8DAEF1E108}' }
$script:Prefs = 'HKCU:\Software\Sulekhanee\NativeKeyboard'

function Build-DebugDll([string]$product, [string]$tag) {
    $out = Join-Path $LiveRoot "build\debug\$tag.dll"
    New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
    Remove-Item $out -ErrorAction SilentlyContinue
    $p = $env:PATH; $env:PATH = "C:\msys64\mingw64\bin;$p"
    Push-Location $LiveRoot
    & g++ -std=c++17 -O1 -DSULEKHANI_DEBUG -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -Isrc/engine -Isrc/tsf -Igenerated -shared -static "-DPRODUCT_$($product.ToUpper())" src/tsf/dllmain.cpp src/tsf/textservice.cpp src/engine/engine.cpp src/engine/customkeys.cpp src/tsf/sulekhanee.def -lole32 -loleaut32 -luuid -ladvapi32 -luser32 -o $out
    Pop-Location
    $env:PATH = $p
    if (-not (Test-Path $out)) { throw 'debug DLL build failed' }
    return $out
}

function Save-Keyboard { return ((& (Join-Path $LiveRoot 'build\tsf_switch.exe') get).Trim() -split ' ') }
function Switch-Keyboard([string]$product) { & (Join-Path $LiveRoot 'build\tsf_switch.exe') set $product | Out-Null }

function Set-Override([string]$product, [string]$dll) {
    $key = "HKCU:\Software\Classes\CLSID\$($Clsids[$product])\InprocServer32"
    New-Item -Path $key -Force | Out-Null
    Set-ItemProperty $key '(default)' $dll
    Set-ItemProperty $key ThreadingModel Apartment
}

$script:PrefsExisted = Test-Path $Prefs
$script:OldMode = $null
function Set-OutputMode([int]$mode) {
    if (Test-Path $Prefs) { $script:OldMode = (Get-ItemProperty $Prefs -Name OutputMode -ErrorAction SilentlyContinue).OutputMode }
    if ($mode -eq 0) { return }
    New-Item -Path $Prefs -Force | Out-Null
    Set-ItemProperty $Prefs OutputMode $mode -Type DWord
}

function Restore-Everything([string]$product, $saved) {
    & (Join-Path $LiveRoot 'build\tsf_switch.exe') restore $saved[0] $saved[1] $saved[2] $saved[3] $saved[4] | Out-Null
    Remove-Item "HKCU:\Software\Classes\CLSID\$($Clsids[$product])" -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path $Prefs) {
        if ($null -ne $OldMode) { Set-ItemProperty $Prefs OutputMode $OldMode -Type DWord }
        else { Remove-ItemProperty $Prefs -Name OutputMode -ErrorAction SilentlyContinue }
        if (-not $PrefsExisted) { Remove-Item $Prefs -Recurse -Force -ErrorAction SilentlyContinue }
    }
    'cleanup: override removed=' + (-not (Test-Path "HKCU:\Software\Classes\CLSID\$($Clsids[$product])")) +
        ', keyboard: ' + (& (Join-Path $LiveRoot 'build\tsf_switch.exe') get)
}

# keys: letters as typed (capital = Shift); ' ' Space; '<' Backspace; '[' Left; ']' Right
function Send-Keys([IntPtr]$h, [string]$keys) {
    foreach ($c in $keys.ToCharArray()) {
        if (-not [Live]::IsFront($h)) { throw 'ABORT: the test window lost the foreground' }
        switch -CaseSensitive ($c) {
            '<' { [Live]::Key(0x08, $false, $false) }
            '[' { [Live]::Key(0x25, $false, $false) }
            ']' { [Live]::Key(0x27, $false, $false) }
            ' ' { [Live]::Key(0x20, $false, $false) }
            '.' { [Live]::Key(0xBE, $false, $false) }   # the full-stop key (ToUpper would give VK_DELETE)
            default { [Live]::Key([uint16][char]::ToUpper($c), [char]::IsUpper($c), $false) }
        }
        Start-Sleep -Milliseconds 250
    }
}

function Get-NvdaLine { return (Get-Content $NvdaLog).Count }
function Get-NvdaSpeech([int]$from) {
    (Get-Content $NvdaLog -Encoding UTF8 | Select-Object -Skip $from | Select-String '^Speaking \[' |
        ForEach-Object { $_.Line -replace "^Speaking \[CharacterModeCommand\(True\), '([^']*)'.*", '$1' -replace "^Speaking \['", '' -replace "'\]$", '' } |
        Where-Object { $_ -notmatch 'Word|window|Document|Cancellable|Ribbon|Notepad|Search' }) -join ' | '
}

# Same key sequences for every app. `Run name keys codepoints` is defined by the caller.
function Invoke-StandardRuns([string]$product) {
    if ($product -eq 'sa') {
        Run 'ka e'        'ke'    0x915,0x947
        Run 'ka i'        'ki'    0x915,0x93F
        Run 'i alone'     'i'     0x907
        Run 'ka space i'  'k i'   0x915,0x20,0x907
        Run 'ka a i'      'kai'   0x915,0x907
        Run 'ka e bksp o' 'ke<o'  0x915,0x94B
        Run 'ka left right i' 'k[]i' 0x915,0x93F
        Run 'kamala space'  'kmlA ' 0x915,0x92E,0x932,0x93E,0x20
        # D32: . once = danda, twice = double danda
        Run 'ka danda'        'k.'    0x915,0x964
        Run 'ka double danda' 'k..'   0x915,0x965
        Run 'double danda alone' '..' 0x965
        Run 'space double danda' 'k ..' 0x915,0x20,0x965
    } else {
        Run 'ka e'        'ke'    0xC95,0xCC6
        Run 'ka i'        'ki'    0xC95,0xCBF
        Run 'i alone'     'i'     0xC87
        Run 'ka space i'  'k i'   0xC95,0x20,0xC87
        Run 'ka a i'      'kai'   0xC95,0xC87
        Run 'ka e bksp o' 'ke<o'  0xC95,0xCCA
        Run 'ka left right i' 'k[]i' 0xC95,0xCBF
        Run 'kamala space'  'kmlA ' 0xC95,0xCAE,0xCB2,0xCBE,0x20
    }
}
