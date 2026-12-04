# Live test: typing delay in the Start-menu search box (installed keyboard).
# Opens Start (Ctrl+Esc), types, measures after every key how long until the
# search box shows the new text (UI Automation), compares with the English
# keyboard, closes Start with Esc. Never presses Enter. Restores the keyboard.
#   powershell -STA -File tests\start_test.ps1 [-Product kn]
param([string]$Product = 'kn')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'live_common.ps1')
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Fg {
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  public static string ProcessName() { uint pid; GetWindowThreadProcessId(GetForegroundWindow(), out pid);
    try { return System.Diagnostics.Process.GetProcessById((int)pid).ProcessName; } catch { return ""; } }
}
'@

function SearchText {
    try {
        $e = [System.Windows.Automation.AutomationElement]::FocusedElement
        $vp = $e.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern)
        return $vp.Current.Value
    } catch { return $null }
}
function StartIsFront { return ([Fg]::ProcessName()) -match 'SearchHost|StartMenuExperienceHost|SearchApp' }

# types $keys; returns per-key delay in ms (time until the search text changed)
function Type-Measured([string]$keys) {
    $res = @()
    foreach ($c in $keys.ToCharArray()) {
        if (-not (StartIsFront)) { throw "ABORT: Start is not in front ($([Fg]::ProcessName()))" }
        $before = SearchText
        $sw = [Diagnostics.Stopwatch]::StartNew()
        [Live]::Key([uint16][char]::ToUpper($c), [char]::IsUpper($c), $false)
        $now = $before
        while ($sw.ElapsedMilliseconds -lt 3000) {
            $now = SearchText
            if ($now -ne $before) { break }
            Start-Sleep -Milliseconds 5
        }
        $res += [pscustomobject]@{ key = $c; ms = $sw.ElapsedMilliseconds; text = $now }
        Start-Sleep -Milliseconds 300
    }
    return $res
}
function Show($label, $rows) {
    "  $label"
    foreach ($r in $rows) {
        $codes = if ($r.text) { ($r.text.ToCharArray() | ForEach-Object { '{0:x4}' -f [int]$_ }) -join ' ' } else { '' }
        "    key {0}: {1,5} ms   text now: {2}" -f $r.key, $r.ms, $codes
    }
}
function Open-Start { [Live]::Key(0x1B, $false, $true); Start-Sleep -Milliseconds 1500 }   # Ctrl+Esc
function Close-Start { if (StartIsFront) { [Live]::Key(0x1B, $false, $false) }; Start-Sleep -Milliseconds 800 }

$saved = Save-Keyboard
try {
    "== English keyboard (baseline)"
    Open-Start
    if (-not (StartIsFront)) { throw "Start did not open ($([Fg]::ProcessName()))" }
    Show 'typing "kei":' (Type-Measured 'kei')
    Close-Start

    "== Sulekhanee $Product"
    Switch-Keyboard $Product
    Start-Sleep 1
    Open-Start
    if (-not (StartIsFront)) { throw "Start did not open ($([Fg]::ProcessName()))" }
    Show 'typing "kei" (want ka + e-sign + i):' (Type-Measured 'kei')
    Close-Start
}
finally {
    Close-Start
    & (Join-Path $LiveRoot 'build\tsf_switch.exe') restore $saved[0] $saved[1] $saved[2] $saved[3] $saved[4] | Out-Null
    'keyboard restored: ' + (& (Join-Path $LiveRoot 'build\tsf_switch.exe') get)
}
