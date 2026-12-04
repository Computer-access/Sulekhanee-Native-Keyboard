# Live test in real Google Chrome (separate temporary profile).
# Builds a debug DLL, points the installed profile at it (HKCU, removed at the
# end), switches the session keyboard to Sulekhani (restored at the end), opens
# a local page with a text box, types, and reads the text from the window title
# (the page writes the character codes there). Prints what NVDA spoke.
#   powershell -File tests\chrome_test.ps1 [-Product kn|sa]
param([string]$Product = 'kn', [string]$Chrome = "$env:ProgramFiles\Google\Chrome\Application\chrome.exe")
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Set-Location $root
$sa = $Product -eq 'sa'
$clsid = if ($sa) { '{321F08CD-7B06-4D4A-B1C9-B0A2D5A86009}' } else { '{C6DFA4E9-8238-4725-A2C9-8C76981EDBB7}' }
$key = "HKCU:\Software\Classes\CLSID\$clsid\InprocServer32"
$log = "$env:TEMP\nvda.log"
$work = Join-Path $env:TEMP 'sulekhani_chrome_test'
New-Item -ItemType Directory -Force $work, build\debug | Out-Null

# --- debug DLL
Remove-Item build\debug\chrome.dll -ErrorAction SilentlyContinue
$p = $env:PATH; $env:PATH = "C:\msys64\mingw64\bin;$p"
$def = if ($sa) { '-DPRODUCT_SA' } else { '-DPRODUCT_KN' }
& g++ -std=c++17 -O1 -DSULEKHANI_DEBUG -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -Isrc/engine -Isrc/tsf -Igenerated -shared -static $def src/tsf/dllmain.cpp src/tsf/textservice.cpp src/engine/engine.cpp src/tsf/sulekhani.def -lole32 -loleaut32 -luuid -ladvapi32 -luser32 -o build/debug/chrome.dll
$env:PATH = $p
if (-not (Test-Path build\debug\chrome.dll)) { 'build failed'; exit 1 }

# --- test page
$page = Join-Path $work 'page.html'
@'
<!doctype html><meta charset="utf-8"><title>T:</title>
<textarea id="t" autofocus style="width:90%;height:200px"></textarea>
<script>
const t = document.getElementById('t');
t.addEventListener('input', () => {
  document.title = 'T:' + Array.from(t.value).map(c => c.charCodeAt(0).toString(16).padStart(4, '0')).join(' ');
});
// refocus after NVDA has loaded the page, so it switches to focus mode
setTimeout(() => { t.blur(); t.focus(); }, 2500);
</script>
'@ | Set-Content -Encoding utf8 $page

Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class CT {
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit, Size = 40)] struct INPUT { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KEYBDINPUT ki; }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] i, int cb);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint type);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc f, IntPtr l);
    public static string Title(IntPtr h) { var s = new StringBuilder(4096); GetWindowText(h, s, 4096); return s.ToString(); }
    public static IntPtr Find() {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => {
            var c = new StringBuilder(64); GetClassName(h, c, 64);
            if (c.ToString().StartsWith("Chrome_WidgetWin") && Title(h).StartsWith("T:")) { found = h; return false; }
            return true;
        }, IntPtr.Zero);
        return found;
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

$saved = (& .\build\tsf_switch.exe get).Trim() -split ' '
$proc = $null
$fail = 0
try {
    New-Item -Path $key -Force | Out-Null
    Set-ItemProperty $key '(default)' (Resolve-Path build\debug\chrome.dll).Path
    Set-ItemProperty $key ThreadingModel Apartment

    $proc = Start-Process $Chrome -ArgumentList "--user-data-dir=`"$work\profile`"", '--no-first-run', '--no-default-browser-check', '--new-window', "`"file:///$($page -replace '\\','/')`"" -PassThru
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 60 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 500; $h = [CT]::Find() }
    if ($h -eq [IntPtr]::Zero) { 'Chrome window not found'; exit 1 }
    [void][CT]::SetForegroundWindow($h)
    Start-Sleep 2
    & .\build\tsf_switch.exe set $Product | Out-Null
    Start-Sleep 1

    function Send-Keys([string]$keys) {
        foreach ($c in $keys.ToCharArray()) {
            if ([CT]::GetForegroundWindow() -ne $h) { throw 'ABORT: Chrome test window lost the foreground' }
            switch -CaseSensitive ($c) {
                '<' { [CT]::Key(0x08, $false, $false) }
                '[' { [CT]::Key(0x25, $false, $false) }   # Left
                ']' { [CT]::Key(0x27, $false, $false) }   # Right
                ' ' { [CT]::Key(0x20, $false, $false) }
                default { [CT]::Key([uint16][char]::ToUpper($c), [char]::IsUpper($c), $false) }
            }
            Start-Sleep -Milliseconds 250
        }
    }
    function Run($name, $keys, [int[]]$want) {
        if ([CT]::GetForegroundWindow() -ne $h) { throw 'ABORT: Chrome test window lost the foreground' }
        [CT]::Key(0x41, $false, $true); Start-Sleep -Milliseconds 150   # Ctrl+A
        [CT]::Key(0x2E, $false, $false); Start-Sleep -Milliseconds 300  # Delete
        Send-Keys $keys
        Start-Sleep -Milliseconds 600
        $got = ([CT]::Title($h) -replace ' - Google Chrome$', '') -replace '^T:', ''
        $w = ($want | ForEach-Object { '{0:x4}' -f $_ }) -join ' '
        if ($got -eq $w) { "ok   $name" } else { $script:fail++; "FAIL $name`n  got:  $got`n  want: $w" }
    }

    # warm-up: NVDA may still be in browse mode for the first keys (not counted)
    Start-Sleep 3
    Run 'warm-up' 'kk' 0 | Out-Null
    $script:fail = 0
    $n = (Get-Content $log).Count
    if ($sa) {
        Run 'ka e'        'ke'    0x915,0x947
        Run 'ka i'        'ki'    0x915,0x93F
        Run 'i alone'     'i'     0x907
        Run 'ka space i'  'k i'   0x915,0x20,0x907
        Run 'ka a i'      'kai'   0x915,0x907
        Run 'ka e bksp o' 'ke<o'  0x915,0x94B
        Run 'ka left right i' 'k[]i' 0x915,0x93F
        Run 'kamala'      'kmlA'  0x915,0x92E,0x932,0x93E
    } else {
        Run 'ka e'        'ke'    0xC95,0xCC6
        Run 'ka i'        'ki'    0xC95,0xCBF
        Run 'i alone'     'i'     0xC87
        Run 'ka space i'  'k i'   0xC95,0x20,0xC87
        Run 'ka a i'      'kai'   0xC95,0xC87
        Run 'ka e bksp o' 'ke<o'  0xC95,0xCCA
        Run 'ka left right i' 'k[]i' 0xC95,0xCBF
        Run 'kamala'      'kmlA'  0xC95,0xCAE,0xCB2,0xCBE
    }
    Start-Sleep 1
    '  NVDA: ' + ((Get-Content $log -Encoding UTF8 | Select-Object -Skip $n | Select-String '^Speaking \[' |
        ForEach-Object { $_.Line -replace "^Speaking \[CharacterModeCommand\(True\), '([^']*)'.*", '$1' -replace "^Speaking \['", '' -replace "'\]$", '' } |
        Where-Object { $_ -notmatch 'Chrome|window|document|Cancellable' }) -join ' | ')
}
finally {
    & .\build\tsf_switch.exe restore $saved[0] $saved[1] $saved[2] $saved[3] $saved[4] | Out-Null
    if ($proc) { Get-CimInstance Win32_Process -Filter "Name='chrome.exe'" | Where-Object { $_.CommandLine -like "*sulekhani_chrome_test*" } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue } }
    Remove-Item (Split-Path $key) -Recurse -Force -ErrorAction SilentlyContinue
    'cleanup: override removed=' + (-not (Test-Path (Split-Path $key))) + ', keyboard now: ' + (& .\build\tsf_switch.exe get)
}
if ($fail) { "$fail FAILED"; exit 1 } else { 'all passed' }
