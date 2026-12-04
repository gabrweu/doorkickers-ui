# Formats the plugin's sources (src\**\*.cpp, *.h) with clang-format and the repo's .clang-format.
# -Check: changes nothing, lists the files that aren't formatted and exits 1 if there are any.
# Never touches dk2ml\ (the loader's public headers, copied as they are).
param(
    [switch]$Check,
    [string]$ClangFormat = "C:\Program Files\LLVM\bin\clang-format.exe"
)
$ErrorActionPreference = 'Stop'

if (-not (Test-Path $ClangFormat)) {
    $found = Get-Command clang-format -ErrorAction SilentlyContinue
    if (-not $found) { throw "clang-format not found (install LLVM, or pass -ClangFormat <path>)" }
    $ClangFormat = $found.Source
}

$root = Split-Path $PSScriptRoot -Parent
$files = Get-ChildItem (Join-Path $root 'src') -Recurse -File -Include *.cpp, *.h | ForEach-Object FullName

if ($Check) {
    $bad = @()
    $ErrorActionPreference = 'Continue' # clang-format reports on stderr, which Windows PowerShell would turn into errors
    foreach ($f in $files) {
        & $ClangFormat --dry-run --Werror "--style=file:$root\.clang-format" $f 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) { $bad += $f.Substring($root.Length + 1) }
    }
    $ErrorActionPreference = 'Stop'
    if ($bad.Count) {
        Write-Host "not formatted (run tools\format.ps1):"
        $bad | ForEach-Object { Write-Host "  $_" }
        exit 1
    }
    Write-Host "all $($files.Count) files formatted"
    exit 0
}

& $ClangFormat -i "--style=file:$root\.clang-format" @files
if ($LASTEXITCODE -ne 0) { throw "clang-format failed ($LASTEXITCODE)" }
Write-Host "formatted $($files.Count) files"
