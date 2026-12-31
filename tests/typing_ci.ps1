# Live typing tests on a computer nobody uses (GitHub's build computer): installs the
# installer in output\, then types real keys with tests\typing_test.cpp.
# It INSTALLS Kannada and Sanskrit for the computer: do not run it on your own computer
# (there, install as usual and run typing_test.exe).
param([string]$Lang = 'kn')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
if (-not $env:GITHUB_ACTIONS) { throw 'Only for the build computer: this script installs keyboards.' }

New-Item -ItemType Directory -Force build | Out-Null
& g++ -std=c++17 -Wall -Wextra -O1 -static -DUNICODE -D_UNICODE tests/typing_test.cpp -lole32 -luuid -luser32 -lgdi32 -o build/typing_test.exe
if ($LASTEXITCODE) { throw 'typing_test did not compile' }

$setup = Get-Item output\SulekhaneeNativeKeyboard-Setup-*.exe | Select-Object -First 1
$p = Start-Process $setup.FullName -ArgumentList '/S', '/LANGS=kn,sa', '/LIST=kn,sa' -Wait -PassThru
"installer exit code: $($p.ExitCode)"
if ($p.ExitCode) { throw 'the installer failed' }

if ($Lang -eq 'sa') {
    & build\typing_test.exe sa register
    if ($LASTEXITCODE) { throw 'the Sanskrit test keyboard could not be registered' }
    Start-Sleep 2
}
$failed = @()
foreach ($mode in 'service', 'layout') {
    foreach ($window in 'edit', 'rich', 'plain', 'cells', 'bar') {
        "== $Lang $window $mode"
        # the start of a window can miss the foreground on a busy computer: try twice
        foreach ($try in 1, 2) {
            & build\typing_test.exe $Lang $window $mode
            $code = $LASTEXITCODE
            if ($code -ne 3) { break }
            Start-Sleep 3
        }
        if ($code) { $failed += "$Lang $window $mode ($code)" }
    }
}
if ($failed) { throw "failed: $($failed -join ', ')" }
'all typing tests passed'
