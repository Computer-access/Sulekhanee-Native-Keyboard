# Unit test of the language-list repair in installer\langlist.ps1 (D36) on a made-up list,
# plus a read-only check that installer\tsfdefault.cs compiles and reads TSF's keyboards.
# Changes nothing on the computer. The GitHub build runs it.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tests\langlist_test.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
. (Join-Path $root 'installer\langlist.ps1') -Action functions

$script:fail = 0; $script:pass = 0
function Expect([string]$name, $got, $want) {
    $g = ($got | ForEach-Object { "$_" }) -join ' '
    $w = ($want | ForEach-Object { "$_" }) -join ' '
    if ($g -ceq $w) { $script:pass++ } else { $script:fail++; Write-Output "FAIL $name`n  got:  $g`n  want: $w" }
}

$knTip = '044B:{C6DFA4E9-8238-4725-A2C9-8C76981EDBB7}{39EF67C7-62E2-445D-801D-AAA74C6C7D2E}'
$knKlid = 'a501044b'
$saTip = '044F:{321F08CD-7B06-4D4A-B1C9-B0A2D5A86009}{EF500F14-252D-46B6-BD33-83DCE1260A13}'
$saKlid = 'a502044f'

# a list shaped like Get-WinUserLanguageList: LanguageTag + InputMethodTips
function New-List([object[]]$langs) {
    $l = New-Object System.Collections.ArrayList
    foreach ($x in $langs) {
        $tips = New-Object 'System.Collections.Generic.List[string]'
        foreach ($t in $x[1]) { $tips.Add($t) }
        [void]$l.Add([pscustomobject]@{ LanguageTag = $x[0]; InputMethodTips = $tips })
    }
    return ,$l
}
function Tips($list, [string]$tag) {
    $i = Find-LangIndex $list $tag
    if ($i -lt 0) { return '(no language)' }
    return @($list[$i].InputMethodTips)
}

# 1. the bare Sulekhanee layout next to the text service: removed (it types only matras)
$l = New-List @(@('en-US', @('0409:00000409')), @('kn', @($knTip, '044B:A501044B')))
Expect 'bare layout: changed' (Repair-Language $l 'kn-IN' $knTip $knKlid) $true
Expect 'bare layout: removed' (Tips $l 'kn-IN') @($knTip)
Expect 'bare layout: English untouched' (Tips $l 'en-US') @('0409:00000409')

# 2. the US placeholder under Kannada, next to the text service: removed (types English)
$l = New-List @(, @('kn-IN', @('044B:00000409', $knTip)))
Expect 'US under Kannada: changed' (Repair-Language $l 'kn-IN' $knTip $knKlid) $true
Expect 'US under Kannada: removed' (Tips $l 'kn-IN') @($knTip)

# 3. US under Kannada without the text service: the user's own choice, kept
$l = New-List @(, @('kn-IN', @('044B:00000409')))
Expect 'US alone: unchanged' (Repair-Language $l 'kn-IN' $knTip $knKlid) $false
Expect 'US alone: kept' (Tips $l 'kn-IN') @('044B:00000409')

# 4. Windows' own Kannada keyboard (InScript) is another keyboard the user may want: kept (D25)
$l = New-List @(, @('kn-IN', @($knTip, '044B:0000044B')))
Expect 'InScript: unchanged' (Repair-Language $l 'kn-IN' $knTip $knKlid) $false
Expect 'InScript: kept' (Tips $l 'kn-IN') @($knTip, '044B:0000044B')

# 5. only the bare layout: the language goes from the list
$l = New-List @(@('en-US', @('0409:00000409')), @('kn-IN', @('044B:A501044B')))
Expect 'only bare: changed' (Repair-Language $l 'kn-IN' $knTip $knKlid) $true
Expect 'only bare: language removed' (Tips $l 'kn-IN') '(no language)'

# 6. letters in another case still match
$l = New-List @(, @('kn-IN', @($knTip.ToLower(), '044b:a501044b', '044b:00000409')))
Expect 'lower case: changed' (Repair-Language $l 'kn-IN' $knTip $knKlid) $true
Expect 'lower case: removed' (Tips $l 'kn-IN') @($knTip.ToLower())

# 7. Sanskrit stored as sa-Deva-IN; the Kannada layout in Sanskrit is not Sanskrit's
$l = New-List @(, @('sa-Deva-IN', @($saTip, '044F:A502044F', '044F:A501044B')))
Expect 'Sanskrit: changed' (Repair-Language $l 'sa-IN' $saTip $saKlid) $true
Expect 'Sanskrit: removed' (Tips $l 'sa-IN') @($saTip, '044F:A501044B')

# 8. a language that is not in the list, and a clean list: nothing changes
$l = New-List @(@('en-US', @('0409:00000409')), @('kn-IN', @($knTip)))
Expect 'not in list' (Repair-Language $l 'sa-IN' $saTip $saKlid) $false
Expect 'clean list' (Repair-Language $l 'kn-IN' $knTip $knKlid) $false
Expect 'stray list empty' (@(Get-StrayTips $l[1].InputMethodTips $knTip $knKlid).Count) 0
Expect 'has tip ignores case' (Test-HasTip $l[1].InputMethodTips $knTip.ToLower()) $true

# 9. tsfdefault.cs compiles and reads TSF without changing anything
Add-Type -Path (Join-Path $root 'installer\tsfdefault.cs')
$en = @([Sulekhanee.TsfDefault]::EnabledLayouts(0x0409))
Write-Output ("enabled layouts of English (US): " + ($en -join ' '))
Expect 'enabled layouts are HKLs' (@($en | Where-Object { $_ -notmatch '^[0-9A-F]{8}$' }).Count) 0
Expect 'English (US) keyboard enabled' ($en -contains '04090409') $true
Expect 'no layouts for an unused language' (@([Sulekhanee.TsfDefault]::EnabledLayouts(0x0482)).Count) 0

Write-Output "langlist_test: $script:pass passed, $script:fail failed"
if ($script:fail) { exit 1 }
