# Developer install: dry-runs the plugin with the mod loader's symtest.exe (if found), then copies the mod (mod\) and the
# freshly built plugin into mods_upload\eras_ui_enhancements, the folder the in-game Mods menu lists local mods from.
# The dk2ml loader itself (dk2ml.dll + dbghelp.dll, 1.0 or newer) comes from the mod loader repo.
# Also removes the dev installs under this mod's old names (Equipment Picker, Era's UI Improvements: two copies would
# both load), and warns about HUD Support Gear (its hud.xml adds the same tooltip items).
# A published mod.xml (the game writes the Workshop id, ugcId, into it) holding another id than mod\mod.xml is never
# replaced or deleted: without its id, the Mods menu would publish a new item instead of updating.
# Uninstall: .\install.ps1 -Uninstall
param(
    [switch]$Uninstall,
    [string]$GameDir = 'C:\Program Files (x86)\Steam\steamapps\common\DoorKickers2',
    [string]$SymTest = (Join-Path $PSScriptRoot '..\doorkickers-modloader\build\symtest.exe')
)

$ErrorActionPreference = 'Stop'
$root = Join-Path $env:LOCALAPPDATA 'KillHouseGames\DoorKickers2'
$modDir = Join-Path $root 'mods_upload\eras_ui_enhancements'

if (Get-Process DoorKickers2 -ErrorAction SilentlyContinue) { throw 'Door Kickers 2 is running; close it first (the plugin DLL is locked)' }

if ($Uninstall) {
    if (Test-Path $modDir) { Remove-Item $modDir -Recurse -Force }
    Write-Host "era's UI Enhancements removed."
    return
}

$plugin = Join-Path $PSScriptRoot 'build\dk2_eras_ui_enhancements.dll'
if (-not (Test-Path $plugin)) { throw 'Build first: .\build.ps1' }

# the dry run: its init against the real PDB, nothing hooked (exit 0 = clean; 100 = a call the loader would refuse)
if (Test-Path $SymTest) {
    $out = & $SymTest $GameDir $plugin
    if ($LASTEXITCODE -ne 0) { $out | Write-Host; throw "symtest dry run failed (exit code $LASTEXITCODE)" }
    Write-Host 'symtest: dry run clean'
} else {
    Write-Warning "symtest.exe not found ($SymTest): skipping the dry run"
}

function Get-UgcId($path) {
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    $m = [regex]::Match((Get-Content -LiteralPath $path -Raw), 'ugcId="(\d+)"')
    if ($m.Success) { $m.Groups[1].Value } else { $null }
}
$repoModXml = Join-Path $PSScriptRoot 'mod\mod.xml'
$repoId = Get-UgcId $repoModXml

$olds = @{ 'mods_upload\equipment_picker' = 'Equipment Picker'; 'mods_upload\eras_ui_improvements' = "Era's UI Improvements" }
foreach ($dir in $olds.Keys) {
    $old = Join-Path $root $dir
    if (-not (Test-Path $old)) { continue }
    $oldId = Get-UgcId (Join-Path $old 'mod.xml')
    if ($oldId -and $oldId -ne $repoId) {
        Write-Warning "$old kept: its mod.xml holds Workshop id $oldId. Put ugcId=`"$oldId`" in mod\mod.xml, or remove that folder by hand (both copies load)."
        continue
    }
    Remove-Item $old -Recurse -Force
    Write-Host "Removed the old $($olds[$dir]) dev install ($old)."
}
foreach ($dir in 'mods_upload\hud_support_gear', 'mods_upload\hud_support_gear_deluke') {
    $p = Join-Path $root $dir
    if (Test-Path $p) {
        Write-Warning "HUD Support Gear is installed ($p). Its support gear row is part of this mod now (without replacing hud.xml): disable it in the Mods menu."
    }
}

# a published mod.xml with another Workshop id survives the clean install
$targetModXml = Join-Path $modDir 'mod.xml'
$publishedId = Get-UgcId $targetModXml
$keptModXml = if ($publishedId -and $publishedId -ne $repoId) { Get-Content -LiteralPath $targetModXml -Raw } else { $null }

# start clean, so files removed from mod\ (eg. an old gui\*.xml, which the game would still load) don't linger
if (Test-Path $modDir) { Remove-Item $modDir -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $modDir 'native') | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'mod\*') $modDir -Recurse -Force
Copy-Item $plugin (Join-Path $modDir 'native') -Force
if ($keptModXml) {
    [IO.File]::WriteAllText($targetModXml, $keptModXml)
    Write-Warning "mods_upload\eras_ui_enhancements\mod.xml kept: it holds Workshop id $publishedId. Put ugcId=`"$publishedId`" in mod\mod.xml."
}

Write-Host "Installed to $modDir. Enable `"era's UI Enhancements`" in the in-game Mods menu (needs the dk2ml loader)."
