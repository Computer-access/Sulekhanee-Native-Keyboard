# Builds a debug Kannada DLL from the current sources (default flags), points
# the installed profile at it for this user only, runs the Edit, RichEdit and
# WPF typing tests, and prints what NVDA spoke (NVDA log level must be IO).
# The HKCU override is always removed at the end.
param([string]$Product = 'kn', [string]$Extra = '')
$root = Split-Path $PSScriptRoot
Set-Location $root
$clsid = if ($Product -eq 'sa') { '{321F08CD-7B06-4D4A-B1C9-B0A2D5A86009}' } else { '{C6DFA4E9-8238-4725-A2C9-8C76981EDBB7}' }
$define = if ($Product -eq 'sa') { '-DPRODUCT_SA' } else { '-DPRODUCT_KN' }
$lang = if ($Product -eq 'sa') { 'sa-IN' } else { 'kn-IN' }
$key = "HKCU:\Software\Classes\CLSID\$clsid\InprocServer32"
$log = "$env:TEMP\nvda.log"
New-Item -ItemType Directory -Force build\debug | Out-Null
Remove-Item build\debug\check.dll -ErrorAction SilentlyContinue
$p = $env:PATH
$env:PATH = "C:\msys64\mingw64\bin;$p"
$extraArgs = @(); if ($Extra) { $extraArgs = $Extra -split ' ' }
& g++ -std=c++17 -O1 -DSULEKHANI_DEBUG @extraArgs -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -Isrc/engine -Isrc/tsf -Igenerated -shared -static $define src/tsf/dllmain.cpp src/tsf/textservice.cpp src/engine/engine.cpp src/tsf/sulekhani.def -lole32 -loleaut32 -luuid -ladvapi32 -luser32 -o build/debug/check.dll
$env:PATH = $p
if (-not (Test-Path build\debug\check.dll)) { 'build failed'; exit 1 }

function Spoken($from) {
    Get-Content $log -Encoding UTF8 | Select-Object -Skip $from | Select-String '^Speaking \[' |
        ForEach-Object { $_.Line -replace "^Speaking \['", '' -replace "'\]$", '' } |
        Where-Object { $_ -notmatch 'window|Claude|button|document|edit|typing test|Cancellable' }
}
try {
    New-Item -Path $key -Force | Out-Null
    Set-ItemProperty $key '(default)' (Resolve-Path build\debug\check.dll).Path
    Set-ItemProperty $key ThreadingModel Apartment
    foreach ($mode in 'edit', 'rich', 'wpf') {
        $n = (Get-Content $log).Count
        "===== $mode"
        if ($mode -eq 'wpf') {
            & powershell.exe -STA -NoProfile -ExecutionPolicy Bypass -File tests\typing_test_wpf.ps1 -Lang $lang | Select-String 'FAIL|got|want|passed'
        } elseif ($mode -eq 'rich') {
            & .\build\typing_test.exe $Product rich | Select-String 'FAIL|got|want|passed'
        } else {
            & .\build\typing_test.exe $Product | Select-String 'FAIL|got|want|passed'
        }
        Start-Sleep 1
        '  NVDA: ' + ((Spoken $n) -join ' | ')
    }
}
finally {
    Remove-Item (Split-Path $key) -Recurse -Force -ErrorAction SilentlyContinue
    'override removed: ' + (-not (Test-Path (Split-Path $key)))
}
