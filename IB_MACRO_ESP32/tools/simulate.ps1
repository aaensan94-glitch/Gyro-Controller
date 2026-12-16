$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$compiler = Get-Command g++ -ErrorAction SilentlyContinue
if ($compiler) {
    $env:PATH = (Split-Path -Parent $compiler.Source) + ";" + $env:PATH
}
$platformio = Get-Command pio -ErrorAction SilentlyContinue
if ($platformio) {
    & $platformio.Source run -e native_sim
} else {
    $platformioExe = Join-Path $env:USERPROFILE ".platformio\penv\Scripts\platformio.exe"
    if (-not (Test-Path $platformioExe)) {
        throw "PlatformIO wurde nicht gefunden. Installiere die PlatformIO-Erweiterung oder CLI."
    }
    & $platformioExe run -e native_sim
}
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$program = Join-Path $root ".pio\build\native_sim\program.exe"
if (-not (Test-Path $program)) {
    $program = Join-Path $root ".pio\build\native_sim\program"
}
if (-not (Test-Path $program)) { throw "Simulator wurde nicht gebaut: $program" }
& $program @args
exit $LASTEXITCODE
