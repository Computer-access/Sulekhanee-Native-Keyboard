# The current user's language list (Alt+Shift / Win+Space) for Sulekhanee.
#   langlist.ps1 -Action list                                  prints the {CLSID} of each TSF keyboard
#   langlist.ps1 -Action add    -Tag kn-IN -Tip "044B:{CLSID}{PROFILE}"
#   langlist.ps1 -Action remove -Tag kn-IN -Tip "044B:{CLSID}{PROFILE}"
#   langlist.ps1 -Action apply  -Changes "add,kn-IN,<tip>;remove,hi-IN,<tip>"
#   langlist.ps1 -Action apply  -ChangesFile changes.txt       (one change per line)
#   langlist.ps1 -Action repair -Changes "repair,kn-IN,<tip>,<klid>"   removes stray keyboards (D36)
#   langlist.ps1 -Action check  -Changes "repair,kn-IN,<tip>,<klid>"   prints STRAY=<keyboard>, changes nothing
# Windows may store a language as "kn", "kn-IN", "sa", "sa-Deva", "sa-Deva-IN"...
# so a language matches when its tag starts with the base tag ("kn" / "sa").
# Note: in Windows PowerShell 5 the list must be indexed; piping it passes the
# whole list as one object.
param(
    [Parameter(Mandatory)][ValidateSet('list', 'add', 'remove', 'apply', 'repair', 'check', 'functions')][string]$Action,
    [string]$Tag,
    [string]$Tip,
    [string]$Changes,
    [string]$ChangesFile,   # one "add|remove|repair,tag,tip[,klid]" per line (used by the installer)
    [string]$Klid           # Sulekhanee layout of the language (D16), for add / remove
)
$ErrorActionPreference = 'Stop'

function Find-LangIndex($list, [string]$tag) {
    $base = ($tag -split '-')[0]
    for ($i = 0; $i -lt $list.Count; $i++) {
        $t = $list[$i].LanguageTag
        if ($t -eq $tag -or $t -eq $base -or $t.StartsWith("$base-")) { return $i }
    }
    return -1
}

# Returns $true when the list changed.
function Edit-List($list, [string]$what, [string]$tag, [string]$tip) {
    if ($what -ne 'add' -and $what -ne 'remove') { return $false }   # repair: Repair-Language
    $i = Find-LangIndex $list $tag
    if ($what -eq 'add') {
        $isNew = $i -lt 0
        if ($isNew) {
            $list.Add($tag)
            $i = Find-LangIndex $list $tag
            if ($i -lt 0) { throw "Could not add language $tag" }
            # a new language brings Windows' default keyboard; keep only ours
            $list[$i].InputMethodTips.Clear()
        }
        if ($list[$i].InputMethodTips.Contains($tip) -and -not $isNew) {
            if ($list[$i].InputMethodTips[0] -eq $tip) { return $false }
            [void]$list[$i].InputMethodTips.Remove($tip)
        }
        $list[$i].InputMethodTips.Insert(0, $tip)   # first = default keyboard of the language
        return $true
    }
    if ($i -ge 0 -and $list[$i].InputMethodTips.Contains($tip)) {
        [void]$list[$i].InputMethodTips.Remove($tip)
        if ($list[$i].InputMethodTips.Count -eq 0) { $list.RemoveAt($i) }
        return $true
    }
    return $false
}

# D22: the language's base layout stays what Windows sets (Substitutes 0000044b =
# 00000409): Windows hides that placeholder. Version 2.5 (D16) pointed it at the
# Sulekhanee layout; Windows then listed the bare layout as a second keyboard
# (Ctrl+Shift), which types only matras. Such an entry is set back here.
# The Sulekhanee layout is still used: it is the text service's substitute layout.
function Set-BaseLayout([string]$tip, [string]$klid, [bool]$ours) {
    if (-not $klid -or $tip -notmatch '^([0-9A-Fa-f]{4}):') { return }
    $name = ('0000' + $Matches[1]).ToLower()
    $key = 'HKCU:\Keyboard Layout\Substitutes'
    if (-not (Test-Path $key)) { return }
    $now = (Get-ItemProperty $key -Name $name -ErrorAction SilentlyContinue).$name
    if ($now -eq $klid) { Set-ItemProperty $key -Name $name -Value '00000409' }
}

# D25: the language's default keyboard in TSF (what Alt+Shift switches to). Being
# first in the language list is not enough when the language already has another
# keyboard (for example Windows' InScript): TSF keeps its own default per language.
function Set-DefaultKeyboard([string]$tip) {
    if ($tip -notmatch '^([0-9A-Fa-f]{4}):(\{[0-9A-Fa-f-]{36}\})(\{[0-9A-Fa-f-]{36}\})$') { return }
    $lang = [Convert]::ToUInt16($Matches[1], 16); $clsid = [Guid]$Matches[2]; $profile = [Guid]$Matches[3]
    try {
        if (-not ('Sulekhanee.TsfDefault' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'tsfdefault.cs') }
        $hr = [Sulekhanee.TsfDefault]::Set($lang, $clsid, $profile)
        if ($hr -ne 0) { Write-Output ('default keyboard not set for {0}: 0x{1:X8}' -f $Matches[1], $hr) }
    } catch { Write-Output "default keyboard not set: $($_.Exception.Message)" }
}

# D36: keyboards of a Sulekhanee language that are not the text service, in the order of
# the list: the bare Sulekhanee layout ("044B:A501044B"), which types only matras, and,
# when the text service is in the language, the US placeholder ("044B:00000409"), which
# types English letters under the language's name. Either one is what Alt+Shift selects
# when it was the language's last keyboard, so Alt+Shift seemed to work only sometimes.
function Test-HasTip($tips, [string]$tip) {
    for ($j = 0; $j -lt $tips.Count; $j++) { if ($tips[$j] -eq $tip) { return $true } }   # -eq ignores case
    return $false
}

function Get-StrayTips($tips, [string]$tip, [string]$klid) {
    if ($tip -notmatch '^([0-9A-Fa-f]{4}):') { return }
    $lang = $Matches[1]
    $hasOurs = Test-HasTip $tips $tip
    for ($j = 0; $j -lt $tips.Count; $j++) {
        $t = $tips[$j]
        if ($klid -and $t -eq "${lang}:$klid") { $t }
        elseif ($hasOurs -and $t -eq "${lang}:00000409") { $t }
    }
}

# Removes the stray keyboards of one language from the list; $true when the list changed.
function Repair-Language($list, [string]$tag, [string]$tip, [string]$klid) {
    $i = Find-LangIndex $list $tag
    if ($i -lt 0) { return $false }
    $stray = @(Get-StrayTips $list[$i].InputMethodTips $tip $klid)
    if ($stray.Count -eq 0) { return $false }
    foreach ($t in $stray) { [void]$list[$i].InputMethodTips.Remove($t); Write-Host "removed $t" }
    # a language left with no keyboard (it had only the bare layout) goes from the list
    if ($list[$i].InputMethodTips.Count -eq 0) { $list.RemoveAt($i) }
    return $true
}

# True when HKCU\Keyboard Layout\Preload loads the Sulekhanee layout itself (directly, or
# through a substitute): Set-WinUserLanguageList then writes Preload again from the list.
function Test-PreloadHasLayout([string]$klid) {
    if (-not $klid) { return $false }
    $pre = Get-ItemProperty 'HKCU:\Keyboard Layout\Preload' -ErrorAction SilentlyContinue
    $sub = Get-ItemProperty 'HKCU:\Keyboard Layout\Substitutes' -ErrorAction SilentlyContinue
    if (-not $pre) { return $false }
    foreach ($p in $pre.PSObject.Properties) {
        if ($p.Name -notmatch '^\d+$') { continue }
        $v = [string]$p.Value
        if ($v -eq $klid) { return $true }
        if ($sub -and $sub.PSObject.Properties[$v] -and [string]$sub.$v -eq $klid) { return $true }
    }
    return $false
}

# D36: TSF can keep the bare layout (HKL F???LLLL) or the US placeholder (0409LLLL) enabled
# as a keyboard of the language even when the language list does not show it. Such an
# enabled layout is uninstalled from the user's keyboards (InstallLayoutOrTip). The text
# service still runs on the Sulekhanee layout: TSF loads it as the substitute layout.
# -Check only prints what would be removed.
function Repair-TsfLayouts($list, [string]$tag, [string]$tip, [string]$klid, [bool]$check) {
    if ($tip -notmatch '^([0-9A-Fa-f]{4}):') { return }
    $lang = $Matches[1]
    $i = Find-LangIndex $list $tag
    $hasOurs = $i -ge 0 -and (Test-HasTip $list[$i].InputMethodTips $tip)
    $hi = ''
    $id = (Get-ItemProperty "HKLM:\SYSTEM\CurrentControlSet\Control\Keyboard Layouts\$klid" -Name 'Layout Id' -ErrorAction SilentlyContinue).'Layout Id'
    if ($id) { $hi = '{0:X4}' -f (0xF000 -bor [Convert]::ToInt32($id, 16)) }
    try {
        if (-not ('Sulekhanee.TsfDefault' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'tsfdefault.cs') }
        $enabled = @([Sulekhanee.TsfDefault]::EnabledLayouts([Convert]::ToUInt16($lang, 16)))
    } catch { Write-Output "keyboards not checked: $($_.Exception.Message)"; return }
    foreach ($h in $enabled) {
        $what = $null
        if ($hi -and $h.Substring(0, 4) -eq $hi) { $what = "${lang}:$klid" }
        elseif ($hasOurs -and $h.Substring(0, 4) -eq '0409') { $what = "${lang}:00000409" }
        if (-not $what) { continue }
        if ($check) { Write-Output "STRAY=$what"; continue }
        if ([Sulekhanee.TsfDefault]::Uninstall($what)) { Write-Output "removed $what"; $script:tsfRemoved = $true }
        else { Write-Output "could not remove $what" }
    }
}

if ($Action -eq 'functions') { return }   # tests\langlist_test.ps1 dot-sources the functions

$list = Get-WinUserLanguageList
switch ($Action) {
    'list' {
        # only the {CLSID} of TSF keyboards: short enough for the installer (1024 chars)
        for ($i = 0; $i -lt $list.Count; $i++) {
            foreach ($t in $list[$i].InputMethodTips) {
                if ($t -match '^[0-9A-Fa-f]{4}:(\{[^}]+\})') { Write-Output $Matches[1] }
            }
        }
        exit 0
    }
    'check' {
        # what repair would remove; changes nothing (Sulekhanee Settings)
        $items = @($Changes -split ';') | Where-Object { $_ -and $_.Trim() }
        foreach ($c in $items) {
            $f = $c -split ','
            $i = Find-LangIndex $list $f[1]
            if ($i -ge 0) { foreach ($t in @(Get-StrayTips $list[$i].InputMethodTips $f[2] $f[3])) { Write-Output "STRAY=$t" } }
            if ($f.Count -gt 3) { Repair-TsfLayouts $list $f[1] $f[2] $f[3] $true }
        }
        exit 0
    }
    { $_ -in 'apply', 'repair' } {
        $changed = $false
        $items = @($Changes -split ';')
        if ($ChangesFile) { $items += @(Get-Content -LiteralPath $ChangesFile) }
        $base = @()
        foreach ($c in ($items | Where-Object { $_ -and $_.Trim() })) {
            $f = $c -split ','
            if (Edit-List $list $f[0] $f[1] $f[2]) { $changed = $true; Write-Output "$($f[0]) $($f[2])" }
            # D36: every listed language loses its stray keyboards, also when nothing is added
            if ($f.Count -gt 3) {
                if (Repair-Language $list $f[1] $f[2] $f[3]) { $changed = $true }
                if (Test-PreloadHasLayout $f[3]) { $changed = $true }
                $i = Find-LangIndex $list $f[1]
                $keep = $f[0] -eq 'add' -or ($f[0] -eq 'repair' -and $i -ge 0 -and (Test-HasTip $list[$i].InputMethodTips $f[2]))
                $base += ,@($f[2], $f[3], $keep, $f[1])
            }
        }
    }
    default {
        $changed = Edit-List $list $Action $Tag $Tip
        if ($changed) { Write-Output "$Action $Tip" }
        if ($Klid -and (Repair-Language $list $Tag $Tip $Klid)) { $changed = $true }
        $base = @(,@($Tip, $Klid, ($Action -eq 'add'), $Tag))
    }
}
foreach ($b in $base) { Set-BaseLayout $b[0] $b[1] $b[2] }   # before the list is written (Preload)
if ($changed) { Set-WinUserLanguageList $list -Force -WarningAction SilentlyContinue }
$script:tsfRemoved = $false
foreach ($b in $base) { if ($b[1]) { Repair-TsfLayouts $list $b[3] $b[0] $b[1] $false } }
# an uninstalled layout may take the language's Preload entry with it: write the (clean)
# list once more so every language and its text service stay
if ($script:tsfRemoved) { Set-WinUserLanguageList $list -Force -WarningAction SilentlyContinue }
foreach ($b in $base) {
    if ($b[2]) { Set-DefaultKeyboard $b[0] }   # added (or kept): Sulekhanee is the language's default
}
