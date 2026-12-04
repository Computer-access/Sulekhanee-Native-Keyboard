# What NVDA says in the Windows 11 Notepad while typing words and Space
# (installed keyboard; packaged apps ignore the HKCU override). Types the same
# sentence with the Sulekhanee keyboard and with English for comparison, prints
# every NVDA speech line with the key it followed. Clears the text, closes
# Notepad, restores the keyboard.
#   powershell -File tests\notepad_space_test.ps1 [-Product kn] [-Keys "Ek kmlA ikkw "]
param([string]$Product = 'kn', [string]$Keys = 'Ek kmlA ide ', [string]$English = 'ek kamala ide ',
      [int]$OutputMode = 0, [switch]$NoEnglish,
      [string]$PlainKlid = '')   # also type with a plain keyboard layout (e.g. 0000044b, Windows' Kannada), loaded for the test only
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
if (Get-Process Notepad -ErrorAction SilentlyContinue) { 'Notepad is already running - close it first.'; exit 2 }
. (Join-Path $PSScriptRoot 'live_common.ps1')
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
$saved = Save-Keyboard
$proc = $null
try {
    Set-OutputMode $OutputMode
    Start-Process notepad.exe
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 40 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $h = [Live]::FindByClassPrefix('Notepad') }
    if ($h -eq [IntPtr]::Zero) { throw 'Notepad window not found' }
    $proc = Get-Process Notepad | Select-Object -First 1
    Start-Sleep 3
    [void][Live]::SetForegroundWindow($h)
    Start-Sleep 1
    $root = [Windows.Automation.AutomationElement]::FromHandle($h)
    $cond = New-Object Windows.Automation.PropertyCondition ([Windows.Automation.AutomationElement]::ControlTypeProperty), ([Windows.Automation.ControlType]::Document)
    $tp = $root.FindFirst([Windows.Automation.TreeScope]::Descendants, $cond).GetCurrentPattern([Windows.Automation.TextPattern]::Pattern)
    function Clear-Text {
        if (-not [Live]::IsFront($h)) { throw 'ABORT: Notepad lost the foreground' }
        [Live]::Key(0x41, $false, $true); Start-Sleep -Milliseconds 150
        [Live]::Key(0x2E, $false, $false); Start-Sleep -Milliseconds 500
    }
    function Run-Typing([string]$label, [string]$keys) {
        Clear-Text
        "== $label"
        $n = Get-NvdaLine
        Send-Keys $h $keys
        Start-Sleep -Milliseconds 1200
        $lines = Get-Content $NvdaLog -Encoding UTF8 | Select-Object -Skip $n
        foreach ($l in $lines) {
            if ($l -match '^Input: kb\(desktop\):(.*)') { $key = $Matches[1] }
            elseif ($l -match '^Speaking (.*)') { "   after [$key]: $($Matches[1])" }
            elseif ($l -match '^typed word') { "   after [$key]: $l" }
        }
        '   text: ' + $tp.DocumentRange.GetText(-1).TrimEnd("`r", "`n")
    }
    Switch-Keyboard $Product
    Start-Sleep 1
    Run-Typing "Sulekhanee $Product (output mode $OutputMode)" $Keys
    Add-Type -Namespace LiveNp -Name U -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern System.IntPtr LoadKeyboardLayout(string k, uint f);
[DllImport("user32.dll")] public static extern bool UnloadKeyboardLayout(System.IntPtr h);
[DllImport("user32.dll")] public static extern int GetKeyboardLayoutList(int n, System.IntPtr[] l);
'@
    if ($PlainKlid) {
        $list = New-Object IntPtr[] 64
        $cnt = [LiveNp.U]::GetKeyboardLayoutList(64, $list)
        $before = $list[0..($cnt - 1)]
        $hkl = [LiveNp.U]::LoadKeyboardLayout($PlainKlid, 0x80)
        try {
            [void][LiveNp.U]::PostMessage($h, 0x0050, [IntPtr]0, $hkl)
            Start-Sleep 1
            Run-Typing ("plain layout {0} (HKL {1:X8})" -f $PlainKlid, ($hkl.ToInt64() -band 0xFFFFFFFF)) $Keys
            [void][LiveNp.U]::PostMessage($h, 0x0050, [IntPtr]0, [IntPtr]0x40094009)
            Start-Sleep 1
        } finally {
            if ($before -notcontains $hkl) { "   unloaded test layout: " + [LiveNp.U]::UnloadKeyboardLayout($hkl) }
        }
    }
    if ($NoEnglish) { Clear-Text; return }
    # English in Notepad itself: ask its window for the English (India) layout
    [void][LiveNp.U]::PostMessage($h, 0x0050, [IntPtr]0, [IntPtr]0x40094009)   # WM_INPUTLANGCHANGEREQUEST
    Start-Sleep 1
    & (Join-Path $LiveRoot 'build\tsf_switch.exe') restore $saved[0] $saved[1] $saved[2] $saved[3] $saved[4] | Out-Null
    Start-Sleep 1
    Run-Typing 'English' $English
    Clear-Text
}
finally {
    if ($proc) {
        [void]$proc.CloseMainWindow(); Start-Sleep 2
        if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }
    }
    Restore-Everything $Product $saved
}
