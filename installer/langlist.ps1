# The current user's language list (Alt+Shift / Win+Space) for Sulekhanee.
#   langlist.ps1 -Action list                                  prints the {CLSID} of each TSF keyboard
#   langlist.ps1 -Action add    -Tag kn-IN -Tip "044B:{CLSID}{PROFILE}"
#   langlist.ps1 -Action remove -Tag kn-IN -Tip "044B:{CLSID}{PROFILE}"
#   langlist.ps1 -Action apply  -Changes "add,kn-IN,<tip>;remove,hi-IN,<tip>"
#   langlist.ps1 -Action apply  -ChangesFile changes.txt       (one change per line)
# Windows may store a language as "kn", "kn-IN", "sa", "sa-Deva", "sa-Deva-IN"...
# so a language matches when its tag starts with the base tag ("kn" / "sa").
# Note: in Windows PowerShell 5 the list must be indexed; piping it passes the
# whole list as one object.
param(
    [Parameter(Mandatory)][ValidateSet('list', 'add', 'remove', 'apply')][string]$Action,
    [string]$Tag,
    [string]$Tip,
    [string]$Changes,
    [string]$ChangesFile,   # one "add|remove,tag,tip[,klid]" per line (used by the installer)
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
    'apply' {
        $changed = $false
        $items = @($Changes -split ';')
        if ($ChangesFile) { $items += @(Get-Content -LiteralPath $ChangesFile) }
        $base = @()
        foreach ($c in ($items | Where-Object { $_ -and $_.Trim() })) {
            $f = $c -split ','
            if (Edit-List $list $f[0] $f[1] $f[2]) { $changed = $true; Write-Output "$($f[0]) $($f[2])" }
            if ($f.Count -gt 3) { $base += ,@($f[2], $f[3], ($f[0] -eq 'add')) }
        }
    }
    default {
        $changed = Edit-List $list $Action $Tag $Tip
        if ($changed) { Write-Output "$Action $Tip" }
        $base = @(,@($Tip, $Klid, ($Action -eq 'add')))
    }
}
if ($changed) { Set-WinUserLanguageList $list -Force -WarningAction SilentlyContinue }
foreach ($b in $base) {
    Set-BaseLayout $b[0] $b[1] $b[2]
    if ($b[2]) { Set-DefaultKeyboard $b[0] }   # added (or kept): Sulekhanee is the language's default
}
