param(
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$ytxw = Resolve-Path "$root\..\ytxWatch"
$seed = Join-Path $ytxw "include\ytxw\ytxw_seed.h"
if (-not (Test-Path $seed)) {
    & (Join-Path $ytxw "scripts\gen-seed.ps1") -OutPath $seed
}

$build = Join-Path $root "build-dev"
if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }

$configure = & cmake -S $root -B $build -G "Visual Studio 17 2022" -A x64 `
    -DYTXW_BUILD_RUNTIME_DEV=ON -DYTXW_AMICE_GATE=OFF 2>&1
$configure | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

$buildLog = & cmake --build $build --config Release --target `
    titan-dev-exe titan-dev-dll host_flow_smoke plugin_delivery_smoke hung_worker_dll -- /m /v:m 2>&1
$buildLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "build-dev failed" }

$warnings = $buildLog | Select-String -Pattern "warning [CL][0-9]{4}|warning LNK[0-9]{4}"
if ($warnings) {
    $warnings | ForEach-Object { Write-Host $_ }
    throw "build-dev produced warnings"
}

foreach ($name in @("titan-dev.exe", "titan-dev.dll")) {
    $path = Join-Path $build "bin\$name"
    if (-not (Test-Path $path)) { throw "missing $name" }
}

$smoke = Join-Path $build "tools\host_flow_smoke.exe"
$worker = Join-Path $build "tools\worker.dll"
if (-not (Test-Path $smoke)) { throw "missing host_flow_smoke.exe" }
if (-not (Test-Path $worker)) { throw "missing worker.dll" }
$smokeLog = & $smoke $worker 2>&1
$smokeLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "host_flow_smoke failed" }

$pluginSmoke = Join-Path $build "tools\plugin_delivery_smoke.exe"
if (-not (Test-Path $pluginSmoke)) { throw "missing plugin_delivery_smoke.exe" }
$pluginLog = & $pluginSmoke 2>&1
$pluginLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "plugin_delivery_smoke failed" }

Write-Host "BUILD DEV PASS -> $build\bin\titan-dev.exe, titan-dev.dll"
Write-Host "HOST FLOW PASS -> $smoke"
Write-Host "PLUGIN DELIVERY SMOKE PASS -> $pluginSmoke"
