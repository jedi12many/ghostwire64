# Downloads the Raylib build the Makefile links against. Run once per clone.
$ErrorActionPreference = 'Stop'

$name = 'raylib-6.2_win64_mingw-w64'
$url = "https://github.com/raysan5/raylib/releases/download/6.2/$name.zip"
$sha256 = '48ba378d100fe7e13fc2c35d708764b855b815596f3b0a31746e37259283961f'

$dir = Join-Path $PSScriptRoot 'third_party\raylib'
$zip = Join-Path $dir "$name.zip"

New-Item -ItemType Directory -Force $dir | Out-Null
Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing

if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha256) {
    Remove-Item $zip
    throw 'Raylib download does not match the expected checksum.'
}

Expand-Archive $zip -DestinationPath $dir -Force
Write-Host "Raylib ready in $dir"
