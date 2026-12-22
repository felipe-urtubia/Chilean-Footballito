param(
    [string]$Version = ''
)

# Creates a clean Windows package without personal saves or build artifacts.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$header = Get-Content -LiteralPath (Join-Path $root 'include\app_version.h') -Raw -Encoding UTF8
if ([string]::IsNullOrWhiteSpace($Version)) {
    $match = [regex]::Match($header, 'kVersion\[\]\s*=\s*"(v[^"\\]+)"')
    if (!$match.Success) { throw 'No se pudo leer la version desde include/app_version.h.' }
    $Version = $match.Groups[1].Value
}
if ($Version -notmatch '^v[0-9]+(?:\.[0-9]+){2,3}(?:-[A-Za-z0-9.]+)?$') {
    throw "Version invalida: $Version"
}

$packageName = "Chilean-Footballito-$Version"
$stage = Join-Path (Join-Path $root 'build-ci') ("release-" + $Version)
$package = Join-Path $stage $packageName
$zip = Join-Path $stage ($packageName + '.zip')

if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $package 'saves') -Force | Out-Null

foreach ($required in @('FootballManager.exe', 'assets', 'data', 'LEEME.txt')) {
    if (!(Test-Path -LiteralPath (Join-Path $root $required))) {
        throw "Falta el elemento requerido para el paquete: $required"
    }
}

Copy-Item -LiteralPath (Join-Path $root 'FootballManager.exe') -Destination (Join-Path $package 'FootballManager.exe')
Copy-Item -LiteralPath (Join-Path $root 'assets') -Destination (Join-Path $package 'assets') -Recurse
$packageData = Join-Path $package 'data'
New-Item -ItemType Directory -Path $packageData -Force | Out-Null
Get-ChildItem -LiteralPath (Join-Path $root 'data') -Force |
    Where-Object { $_.Name -ne 'LigaChilena_respaldos' } |
    ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $packageData -Recurse -Force
    }
Copy-Item -LiteralPath (Join-Path $root 'saves\.gitkeep') -Destination (Join-Path $package 'saves\.gitkeep')
Copy-Item -LiteralPath (Join-Path $root 'LEEME.txt') -Destination (Join-Path $package 'LEEME.txt')

$expectedEntries = @('assets', 'data', 'saves', 'FootballManager.exe', 'LEEME.txt')
$actualEntries = @(Get-ChildItem -LiteralPath $package -Force | ForEach-Object { $_.Name } | Sort-Object)
if ((Compare-Object $expectedEntries $actualEntries).Count -gt 0) {
    throw "El paquete contiene elementos inesperados: $($actualEntries -join ', ')"
}
$savedFiles = @(Get-ChildItem -LiteralPath (Join-Path $package 'saves') -File -Force |
    Where-Object { $_.Name -ne '.gitkeep' })
if ($savedFiles.Count -gt 0) {
    throw 'El paquete no puede contener partidas personales en saves.'
}
$backupSnapshots = @(Get-ChildItem -LiteralPath (Join-Path $package 'data') -Recurse -Force -Directory |
    Where-Object { $_.Name -eq 'LigaChilena_respaldos' })
if ($backupSnapshots.Count -gt 0) {
    throw 'El paquete no puede contener snapshots de desarrollo en data/LigaChilena_respaldos.'
}
$leeme = Get-Content -LiteralPath (Join-Path $package 'LEEME.txt') -Raw -Encoding UTF8
if ($leeme -notmatch [regex]::Escape($Version)) {
    throw 'LEEME.txt no coincide con la version del paquete.'
}
if ((Get-Item -LiteralPath (Join-Path $package 'FootballManager.exe')).Length -le 0) {
    throw 'FootballManager.exe esta vacio.'
}

Compress-Archive -LiteralPath $package -DestinationPath $zip -CompressionLevel Optimal
$hash = Get-FileHash -LiteralPath $zip -Algorithm SHA256

Write-Host "Paquete creado: $zip"
Write-Host "Tamano: $((Get-Item -LiteralPath $zip).Length) bytes"
Write-Host "SHA-256: $($hash.Hash)"
