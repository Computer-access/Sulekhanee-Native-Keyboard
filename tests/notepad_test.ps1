# Live test in the Windows 11 Notepad (packaged app: it ignores the HKCU CLSID
# override, so it always uses the INSTALLED DLL; use -OutputMode to compare the
# ways text is sent). Opens Notepad (none may be running), switches the session
# keyboard (restored at the end), types, reads the text through UI Automation,
# prints what NVDA spoke (NVDA log level must be IO), clears the text and closes
# Notepad.
#   powershell -File tests\notepad_test.ps1 [-Product kn] [-OutputMode 0..3]
param([string]$Product = 'kn', [int]$OutputMode = 0)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Set-Location $root
if (Get-Process Notepad -ErrorAction SilentlyContinue) { 'Notepad is already running - close it first.'; exit 2 }
. (Join-Path $PSScriptRoot 'live_common.ps1')
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes

$saved = Save-Keyboard
$proc = $null
$fail = 0
try {
    Set-OutputMode $OutputMode
    Start-Process notepad.exe
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 40 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $h = [Live]::FindByClassPrefix('Notepad') }
    if ($h -eq [IntPtr]::Zero) { throw 'Notepad window not found' }
    $proc = Get-Process Notepad | Select-Object -First 1
    Start-Sleep 2
    [void][Live]::SetForegroundWindow($h)
    Start-Sleep 1
    $root = [Windows.Automation.AutomationElement]::FromHandle($h)
    $cond = New-Object Windows.Automation.PropertyCondition ([Windows.Automation.AutomationElement]::ControlTypeProperty), ([Windows.Automation.ControlType]::Document)
    $docEl = $root.FindFirst([Windows.Automation.TreeScope]::Descendants, $cond)
    if (-not $docEl) { throw 'Notepad document not found' }
    $tp = $docEl.GetCurrentPattern([Windows.Automation.TextPattern]::Pattern)
    Switch-Keyboard $Product
    Start-Sleep 1
    "layout: " + (& (Join-Path $LiveRoot 'build\tsf_switch.exe') get)

    function Clear-Text {
        if (-not [Live]::IsFront($h)) { throw 'ABORT: Notepad lost the foreground' }
        [Live]::Key(0x41, $false, $true); Start-Sleep -Milliseconds 150   # Ctrl+A
        [Live]::Key(0x2E, $false, $false); Start-Sleep -Milliseconds 300  # Delete
    }
    function Run($name, $keys, [int[]]$want) {
        Clear-Text
        $n = Get-NvdaLine
        Send-Keys $h $keys
        Start-Sleep -Milliseconds 900
        $text = $tp.DocumentRange.GetText(-1).TrimEnd("`r", "`n")
        $got = (($text.ToCharArray()) | ForEach-Object { '{0:x4}' -f [int]$_ }) -join ' '
        $w = ($want | ForEach-Object { '{0:x4}' -f $_ }) -join ' '
        if ($got -eq $w) { "ok   $name" } else { $script:fail++; "FAIL $name`n  got:  $got`n  want: $w" }
        '     NVDA: ' + (Get-NvdaSpeech $n)
    }
    Run 'E ka (word start)' 'Ek'  0xC8F,0xC95
    Run 'ka space E ka'     'k Ek' 0xC95,0x20,0xC8F,0xC95
    Invoke-StandardRuns $Product
    Clear-Text
}
finally {
    if ($proc) {
        Start-Sleep -Milliseconds 300
        [void]$proc.CloseMainWindow()
        Start-Sleep 2
        if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }
    }
    Restore-Everything $Product $saved
}
if ($fail) { "$fail FAILED"; exit 1 } else { 'all passed' }
