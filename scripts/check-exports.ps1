# Fail if the DLL's exported lenstext_* symbols differ from
# scripts/expected-exports.txt. Usage: check-exports.ps1 <lenstext.dll>
# Requires dumpbin (Visual Studio command prompt / CI windows image).
param([Parameter(Mandatory = $true)][string]$Dll)
$ErrorActionPreference = "Stop"
$expected = Get-Content (Join-Path $PSScriptRoot "expected-exports.txt") |
    Where-Object { $_ -match '\S' } | Sort-Object
$dump = & dumpbin /exports $Dll
$actual = @()
foreach ($line in $dump) {
    if ($line -match '^\s*\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(lenstext_\w+)\s') {
        $actual += $Matches[1]
    }
}
$actual = $actual | Sort-Object
$diff = Compare-Object $expected $actual
if ($diff) {
    Write-Error "EXPORT SURFACE CHANGED:`n$($diff | Out-String)`nUpdate the ABI deliberately, then update scripts/expected-exports.txt in the same commit."
    exit 1
}
Write-Host "check-exports: export surface matches expected-exports.txt"
