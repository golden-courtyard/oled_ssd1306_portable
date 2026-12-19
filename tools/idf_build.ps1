# Build the project for an ESP-IDF target using the current IDF environment.
# Usage:
#   $env:IDF_PATH='<path-to-esp-idf>'
#   $env:IDF_TOOLS_PATH='<path-to-espressif-tools>'
#   .\tools\idf_build.ps1 -Target esp32c3
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('esp32s3', 'esp32c3', 'esp32p4')]
    [string]$Target,
    [string]$BuildDir = ''
)
$ErrorActionPreference = 'Stop'
# The target is selected by -Target; clear any stale environment override.
Remove-Item Env:IDF_TARGET -ErrorAction SilentlyContinue
if (-not $env:IDF_PATH) { throw 'IDF_PATH is not set' }
if (-not $env:IDF_TOOLS_PATH) {
    $env:IDF_TOOLS_PATH = Join-Path (Split-Path (Split-Path $env:IDF_PATH -Parent) -Parent) ''
}
if (-not $BuildDir) { $BuildDir = "build_$Target" }
. (Join-Path $env:IDF_PATH 'export.ps1')
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    & idf.py -B $BuildDir set-target $Target
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & idf.py -B $BuildDir build
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
