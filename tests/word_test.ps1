# Live test in Microsoft Word (new blank document, closed without saving).
# NOTE: Office ignores the HKCU CLSID override, so Word always uses the
# INSTALLED DLL; use -OutputMode to compare modes of the installed version.
# Builds a debug DLL, points the installed profile at it (HKCU, removed at the
# end), optionally forces an output mode (HKCU\Software\Sulekhanee\NativeKeyboard
# OutputMode, removed at the end), switches the session keyboard (restored at the
# end), types, reads the document text through Word's object model, and prints
# what NVDA spoke (NVDA log level must be IO).
#   powershell -File tests\word_test.ps1 [-Product kn] [-OutputMode 0..3]
param([string]$Product = 'kn', [int]$OutputMode = 0)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Set-Location $root
if (Get-Process WINWORD -ErrorAction SilentlyContinue) { 'Word is already running - close it first.'; exit 2 }
. (Join-Path $PSScriptRoot 'live_common.ps1')

$dll = Build-DebugDll $Product 'word'
$saved = Save-Keyboard
$word = $null
$fail = 0
try {
    Set-Override $Product $dll
    Set-OutputMode $OutputMode
    $word = New-Object -ComObject Word.Application
    $word.Visible = $true
    $doc = $word.Documents.Add()
    $word.Options.AutoFormatAsYouTypeReplaceQuotes = $false
    Start-Sleep 3
    $h = [IntPtr]$word.ActiveWindow.Hwnd
    if ($h -eq [IntPtr]::Zero) { $h = [Live]::FindByClassPrefix('OpusApp') }
    [void][Live]::SetForegroundWindow($h)
    Start-Sleep 2
    Switch-Keyboard $Product
    Start-Sleep 1

    function Run($name, $keys, [int[]]$want) {
        $doc.Content.Text = ''
        Start-Sleep -Milliseconds 300
        Send-Keys $h $keys
        Start-Sleep -Milliseconds 800
        $got = (($doc.Content.Text.TrimEnd("`r").ToCharArray()) | ForEach-Object { '{0:x4}' -f [int]$_ }) -join ' '
        $w = ($want | ForEach-Object { '{0:x4}' -f $_ }) -join ' '
        if ($got -eq $w) { "ok   $name" } else { $script:fail++; "FAIL $name`n  got:  $got`n  want: $w" }
    }

    $n = Get-NvdaLine
    Invoke-StandardRuns $Product
    Start-Sleep 1
    '  NVDA: ' + (Get-NvdaSpeech $n)

    # Speed: 30 fast keystrokes (30 ms apart), then the time until Word shows them all.
    function Measure-Typing([string]$keys, [int]$wantLen) {
        $doc.Content.Text = ''
        Start-Sleep -Milliseconds 500
        $sw = [Diagnostics.Stopwatch]::StartNew()
        foreach ($c in $keys.ToCharArray()) {
            if (-not [Live]::IsFront($h)) { throw 'ABORT: the test window lost the foreground' }
            if ($c -eq ' ') { [Live]::Key(0x20, $false, $false) } else { [Live]::Key([uint16][char]::ToUpper($c), [char]::IsUpper($c), $false) }
            Start-Sleep -Milliseconds 30
        }
        $typed = $sw.ElapsedMilliseconds
        while ($sw.ElapsedMilliseconds -lt 15000 -and $doc.Content.Text.TrimEnd("`r").Length -lt $wantLen) { Start-Sleep -Milliseconds 10 }
        $text = $doc.Content.Text.TrimEnd("`r")
        "  {0,-10} keys sent in {1,5} ms, all text in Word after {2,5} ms ({3} chars, want {4})" -f $script:speedLabel, $typed, $sw.ElapsedMilliseconds, $text.Length, $wantLen
    }
    $burst = 'kmlA kmlA kmlA kmlA kmlA kmlA'   # 29 keys
    $script:speedLabel = 'Sulekhanee'
    Measure-Typing $burst 29
    & (Join-Path $LiveRoot 'build\tsf_switch.exe') restore $saved[0] $saved[1] $saved[2] $saved[3] $saved[4] | Out-Null
    Start-Sleep 1
    $script:speedLabel = 'English'
    Measure-Typing $burst 29
}
finally {
    if ($word) {
        $wpid = (Get-Process WINWORD -ErrorAction SilentlyContinue | Select-Object -First 1).Id
        try { $word.ActiveDocument.Close(0) } catch {}; try { $word.Quit(0) } catch {}
        [void][Runtime.InteropServices.Marshal]::ReleaseComObject($word)
        Start-Sleep 2
        # the test's own Word (none ran before the test) must not stay behind
        if ($wpid) { Stop-Process -Id $wpid -Force -ErrorAction SilentlyContinue }
    }
    Restore-Everything $Product $saved
}
if ($fail) { "$fail FAILED"; exit 1 } else { 'all passed' }
