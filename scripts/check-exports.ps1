# Fail if the DLL's exported lenstext_* symbols differ from
# scripts/expected-exports.txt. Usage: check-exports.ps1 <lenstext.dll>
# Locates dumpbin.exe itself: PATH first (e.g. an MSVC dev prompt), then
# via vswhere.exe (installed with Visual Studio / Build Tools).
param([Parameter(Mandatory = $true)][string]$Dll)
$ErrorActionPreference = "Stop"

function Find-Dumpbin {
    $onPath = Get-Command dumpbin.exe -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $installPath = & $vswhere -latest -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath
        if ($installPath) {
            $binDir = Join-Path $installPath "VC\Tools\MSVC"
            $version = Get-ChildItem $binDir -Directory -ErrorAction SilentlyContinue |
                Sort-Object Name -Descending | Select-Object -First 1
            if ($version) {
                $candidate = Join-Path $version.FullName "bin\Hostx64\x64\dumpbin.exe"
                if (Test-Path $candidate) { return $candidate }
            }
        }
    }
    return $null
}

$dumpbin = Find-Dumpbin
if (-not $dumpbin) {
    Write-Error "check-exports: dumpbin.exe not found on PATH and vswhere.exe could not locate a Visual C++ Tools installation. Run from an MSVC developer prompt or install the Visual Studio C++ build tools."
    exit 1
}
Write-Host "check-exports: using dumpbin at $dumpbin"

$expected = @(Get-Content (Join-Path $PSScriptRoot "expected-exports.txt") |
    Where-Object { $_ -match '\S' } | Sort-Object)
$dump = & $dumpbin /exports $Dll
$actual = @()
foreach ($line in $dump) {
    # dumpbin /exports lines end right after the symbol name, so the name
    # must be allowed to be followed by end-of-line as well as whitespace.
    if ($line -match '^\s*\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(lenstext_\w+)(?:\s|$)') {
        $actual += $Matches[1]
    }
}
$actual = @($actual | Sort-Object)
if ($actual.Count -eq 0) {
    Write-Error "check-exports: no lenstext_* exports parsed from dumpbin output for $Dll. Check that the DLL path is correct and that dumpbin can read it."
    exit 1
}
$diff = Compare-Object $expected $actual
if ($diff) {
    Write-Error "EXPORT SURFACE CHANGED:`n$($diff | Out-String)`nUpdate the ABI deliberately, then update scripts/expected-exports.txt in the same commit."
    exit 1
}
Write-Host "check-exports: export surface matches expected-exports.txt"
