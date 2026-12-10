# Build the LensText Windows bundle folder.
#
#   pwsh -File scripts/package-windows.ps1 -BuildDir build -VcpkgInstalled <vcpkg>\installed\x64-windows -OutDir bundle\LensText-1.2.0-windows-x64
#
# The bundle holds: the real Tesseract-backed lenstext.dll, every
# non-system DLL it needs (found by a dumpbin dependency walk), the
# import library, the header, the CLI and the packaged-test tool, the
# English model, licenses, a README, and SHA256SUMS.txt.
param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$VcpkgInstalled,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [string]$TessdataDir = "models\tessdata"
)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$release = Join-Path $BuildDir "Release"
$binDir = Join-Path $VcpkgInstalled "bin"
$shareDir = Join-Path $VcpkgInstalled "share"

# Windows DLLs that ship with the operating system and never go in a
# bundle. api-ms-win-* and ext-ms-* are also system (matched by prefix).
$systemDlls = @(
    "kernel32.dll","user32.dll","gdi32.dll","advapi32.dll","shell32.dll",
    "ole32.dll","oleaut32.dll","ws2_32.dll","msvcrt.dll","ntdll.dll",
    "rpcrt4.dll","secur32.dll","crypt32.dll","bcrypt.dll","winmm.dll",
    "imm32.dll","comdlg32.dll","shlwapi.dll","psapi.dll","dbghelp.dll",
    "normaliz.dll","ucrtbase.dll","iphlpapi.dll","xmllite.dll"
)
# The Visual C++ runtime DLLs (msvcp140, vcruntime140,
# vcruntime140_1, concrt140) are NOT part of Windows. They are not in
# the system list: the closure walk copies them from System32, so the
# bundle runs on a machine with no Visual C++ redistributable.

function Get-Dependents([string]$File) {
    $out = & dumpbin /dependents $File 2>$null
    $names = @()
    foreach ($line in $out) {
        if ($line -match '^\s+([A-Za-z0-9_.\-]+\.dll)\s*$') { $names += $Matches[1] }
    }
    return $names
}

if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
New-Item -ItemType Directory -Force $OutDir | Out-Null
New-Item -ItemType Directory -Force (Join-Path $OutDir "tessdata") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $OutDir "licenses") | Out-Null

# Core files.
Copy-Item (Join-Path $release "lenstext.dll") $OutDir
Copy-Item (Join-Path $release "lenstext.lib") $OutDir
Copy-Item (Join-Path $release "lenstext-cli.exe") $OutDir
Copy-Item (Join-Path $release "test_packaged.exe") $OutDir
Copy-Item (Join-Path $root "include\lenstext.h") $OutDir
Copy-Item (Join-Path $TessdataDir "eng.traineddata") (Join-Path $OutDir "tessdata")

# Dependency closure: walk dumpbin dependents from the shipped
# binaries. Where a DLL is found decides how the walk treats it:
# - A DLL in the vcpkg bin folder is copied AND queued, so the walk
#   follows its own dependents. Those can be other vcpkg DLLs.
# - A DLL found only in System32 (the Visual C++ runtime set) is
#   copied but NOT queued. Its own dependents are part of Windows.
#   The walk must not follow them: it would pull in the whole
#   Windows DLL tree and fail on deep DLLs that ship with Windows
#   and must not go in the bundle.
# - A DLL found in neither place and not a system DLL fails the
#   package step.
$queue = @("lenstext.dll", "lenstext-cli.exe", "test_packaged.exe")
$seen = @{}
$missing = @()
while ($queue.Count -gt 0) {
    $cur = $queue[0]; $queue = $queue[1..($queue.Count)] 2>$null
    if ($null -eq $queue) { $queue = @() }
    $path = Join-Path $OutDir $cur
    if (-not (Test-Path $path)) { continue }
    foreach ($dep in Get-Dependents $path) {
        $low = $dep.ToLower()
        if ($seen.ContainsKey($low)) { continue }
        $seen[$low] = $true
        if ($systemDlls -contains $low) { continue }
        if ($low.StartsWith("api-ms-") -or $low.StartsWith("ext-ms-")) { continue }
        $src = Join-Path $binDir $dep
        if (Test-Path $src) {
            Copy-Item $src $OutDir
            $queue += $dep
            Write-Host "bundled dependency: $dep"
            continue
        }
        $src = Join-Path $env:SystemRoot "System32\$dep"
        if (Test-Path $src) {
            Copy-Item $src $OutDir
            Write-Host "bundled dependency (System32, not walked): $dep"
            continue
        }
        $missing += $dep
    }
}
if ($missing.Count -gt 0) {
    throw "Unresolved non-system DLL dependencies: $($missing -join ', ')"
}

# Licenses: LensText, the model note, and the real copyright file of
# every vcpkg port whose DLL sits in the bundle.
Copy-Item (Join-Path $root "LICENSE") (Join-Path $OutDir "licenses\LensText-LICENSE.txt")
$modelHash = (Get-FileHash (Join-Path $OutDir "tessdata\eng.traineddata") -Algorithm SHA256).Hash.ToLower()
@"
English model: eng.traineddata from tesseract-ocr/tessdata_fast.
Licence: Apache License 2.0 (full text in Tesseract-LICENSE.txt when
shipped, and at https://www.apache.org/licenses/LICENSE-2.0).
SHA-256: $modelHash
"@ | Set-Content -Encoding utf8 (Join-Path $OutDir "licenses\tessdata-NOTICE.txt")

$portByDll = @{
    "tesseract55.dll" = "tesseract"; "tesseract.dll" = "tesseract"
    "leptonica-1.87.0.dll" = "leptonica"; "leptonica.dll" = "leptonica"
    "libpng16.dll" = "libpng"; "zlib1.dll" = "zlib"; "jpeg62.dll" = "libjpeg-turbo"
    "tiff.dll" = "tiff"; "webp.dll" = "libwebp"; "openjp2.dll" = "openjpeg"
    "gif.dll" = "giflib"; "lzma.dll" = "xz-utils"; "zstd.dll" = "zstd"
    "archive.dll" = "libarchive"; "curl.dll" = "curl"; "libssl-3-x64.dll" = "openssl"
    "libcrypto-3-x64.dll" = "openssl"; "icuuc.dll" = "icu"; "icudt.dll" = "icu"
}
foreach ($file in Get-ChildItem $OutDir -Filter *.dll) {
    $port = $portByDll[$file.Name.ToLower()]
    if ($port) {
        $copy = Join-Path $shareDir "$port\copyright"
        if (Test-Path $copy) {
            Copy-Item $copy (Join-Path $OutDir "licenses\$port-LICENSE.txt")
        } else {
            Write-Warning "no vcpkg copyright file for port $port"
        }
    }
}
# Tesseract and Leptonica licenses are required even if a future build
# renames their DLLs.
foreach ($port in @("tesseract", "leptonica")) {
    $copy = Join-Path $shareDir "$port\copyright"
    $dest = Join-Path $OutDir "licenses\$port-LICENSE.txt"
    if ((Test-Path $copy) -and -not (Test-Path $dest)) { Copy-Item $copy $dest }
}

@"
# LensText Windows bundle

Real offline OCR. No install, no network, no developer tools needed.

Contents:
- lenstext.dll - the OCR library (Tesseract backend, C ABI in lenstext.h)
- Its runtime DLLs, the CLI (lenstext-cli.exe), and test_packaged.exe
- tessdata\eng.traineddata - the English model
- licenses\ - the license for every part of this bundle
- SHA256SUMS.txt - a checksum for every file in this bundle

Quick proof that the bundle works:
  test_packaged.exe recognize lenstext.dll tessdata

Use from your program: load lenstext.dll, set LenstextConfig.model_dir
to the tessdata folder, and call lenstext_ocr_rgba. See
docs/INTEGRATION.md in the source repo.
"@ | Set-Content -Encoding utf8 (Join-Path $OutDir "README.md")

# Checksums cover every other file in the bundle.
# $OutDir is a relative path, but the file list below carries absolute
# paths. Resolve the absolute output path first, and cut the relative
# path from it, so the sums name paths from the bundle root.
$outAbs = (Resolve-Path $OutDir).Path
Push-Location $OutDir
try {
    $lines = Get-ChildItem -Recurse -File |
        Where-Object { $_.Name -ne "SHA256SUMS.txt" } |
        Sort-Object FullName |
        ForEach-Object {
            $rel = $_.FullName.Substring($outAbs.Length + 1) -replace '\\', '/'
            "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $rel
        }
    $lines | Set-Content -Encoding utf8 "SHA256SUMS.txt"
} finally { Pop-Location }
Write-Host "Bundle ready: $OutDir"
