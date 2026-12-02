<#
.SYNOPSIS
    Compila (y opcionalmente sube) un proyecto de ESP32-S3/ con arduino-cli.

.EXAMPLE
    .\build_upload.ps1 -Project web_server
    .\build_upload.ps1 -Project web_server -Upload -Port COM7
    .\build_upload.ps1 -Project web_server -Clean -Upload
#>
param(
    [Parameter(Mandatory = $true)]
    [string]$Project,

    [string]$Port = "COM7",

    [switch]$Upload,

    [switch]$Clean
)

$ErrorActionPreference = "Stop"

$cli = Join-Path $env:LOCALAPPDATA "Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
if (-not (Test-Path $cli)) {
    throw "No se encontro arduino-cli en: $cli"
}

# PSRAM deshabilitada: obligatorio en esta unidad (la PSRAM no inicializa)
$fqbn = "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=disabled,FlashMode=dio,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=default"

$root   = Split-Path -Parent $PSScriptRoot
$sketch = Join-Path $root $Project
$build  = Join-Path $sketch "build"

if (-not (Test-Path $sketch)) {
    throw "No existe el proyecto: $sketch"
}

# Util al mover/renombrar carpetas: evita reutilizar artefactos de otra configuracion.
if ($Clean -and (Test-Path $build)) {
    Write-Host "== Limpiando $build ==" -ForegroundColor Yellow
    Remove-Item $build -Recurse -Force
}

Write-Host "== Compilando $Project ==" -ForegroundColor Cyan
& $cli compile -b $fqbn --output-dir $build $sketch
if ($LASTEXITCODE -ne 0) { throw "Fallo la compilacion" }

if ($Upload) {
    Write-Host "== Subiendo a $Port ==" -ForegroundColor Cyan
    & $cli upload -b $fqbn -p $Port --input-dir $build $sketch
    if ($LASTEXITCODE -ne 0) { throw "Fallo la subida" }
    Write-Host "== Listo. Pulsa RESET si el sketch no arranca solo. ==" -ForegroundColor Green
} else {
    Write-Host "== Compilado. Usa -Upload para grabarlo. ==" -ForegroundColor Green
}
