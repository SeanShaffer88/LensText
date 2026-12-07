# Download eng.traineddata (tessdata_fast) into models\tessdata\.
# The binary is NOT committed to the repo (see .gitignore); this script
# is the supported way to fetch it. Licence: Apache-2.0 (Tesseract).
$ErrorActionPreference = "Stop"
$url = "https://github.com/tesseract-ocr/tessdata_fast/raw/main/eng.traineddata"
$sha256 = "7d4322bd2a7749724879683fc3912cb542f19906c83bcc1a52132556427170b2"
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root "models\tessdata"
$dest = Join-Path $dir "eng.traineddata"
New-Item -ItemType Directory -Force $dir | Out-Null
$tmp = "$dest.tmp"
Invoke-WebRequest -Uri $url -OutFile $tmp -TimeoutSec 300
$actual = (Get-FileHash $tmp -Algorithm SHA256).Hash.ToLower()
if ($actual -ne $sha256) {
    Remove-Item $tmp
    throw "SHA256 mismatch for eng.traineddata: expected $sha256, got $actual"
}
Move-Item -Force $tmp $dest
Write-Host "Installed $dest"
