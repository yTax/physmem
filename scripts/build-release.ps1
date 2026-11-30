param(
    [switch]$SkipSeed,
    [string]$ClangBin = "C:\llvm-clang-20\clang+llvm-20.1.8-x86_64-pc-windows-msvc\bin",
    [string]$AmiceDll = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$ytxw = (Resolve-Path "$root\..\ytxWatch").Path
$workspace = (Resolve-Path "$root\..").Path

# 1. Clang 20 + Amice gate objects. A fresh seed rotates every XOR label, the
#    watermark slot ids stay stable, and C aliases change per release.
$gateArgs = @{ Config = "Release"; ClangBin = $ClangBin }
if (-not $SkipSeed) { $gateArgs["NewSeed"] = $true }
if ($AmiceDll) { $gateArgs["AmiceDllPath"] = $AmiceDll }
$gateLog = & (Join-Path $ytxw "scripts\build-gate.ps1") @gateArgs 2>&1
$gateLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "build-gate failed" }

$build = Join-Path $root "build-release"
$configure = & cmake -S $root -B $build -G "Visual Studio 17 2022" -A x64 `
    -DYTXW_AMICE_GATE=ON -DYTXW_BUILD_RUNTIME_DEV=OFF 2>&1
$configure | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

$buildLog = & cmake --build $build --config Release --target `
    rtss-stub stage1-loader titan-runtime standalone-loader installer rtss_map_smoke -- /m /v:m 2>&1
$buildLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "build-release failed" }

$bin = Join-Path $build "bin"
$runtime = Join-Path $bin "titan-runtime.dll"
$stub = Join-Path $bin "rtss-stub.dll"
$stage1 = Join-Path $bin "stage1-loader.dll"
$loader = Join-Path $bin "TitanLoader.exe"
$setup = Join-Path $bin "LoaderSetup.exe"
foreach ($p in @($runtime, $stub, $stage1, $loader, $setup)) {
    if (-not (Test-Path $p)) { throw "missing artifact $p" }
}

# 2. Watermark layout via the real Go delivery scanner.
Push-Location (Join-Path $workspace "ytaxinfra")
try {
    $scan = & go run "$root\tests\scan_pe_layout.go" $runtime 2>&1
    $scan | ForEach-Object { Write-Host $_ }
    if ($LASTEXITCODE -ne 0) { throw "ScanPEWatermarkLayout failed" }
}
finally { Pop-Location }

# 3. Manual-map 3x with header-wiped .text, worker join, and sub-second panic.
$smoke = Join-Path $build "tools\rtss_map_smoke.exe"
$smokeLog = & $smoke $runtime 2>&1
$smokeLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "rtss_map_smoke failed" }

# 4. Stub import surface: KERNEL32, bcrypt, CRYPT32, WINHTTP, USER32 only.
$dumpbin = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC" -Directory |
    Sort-Object Name -Descending | Select-Object -First 1 |
    ForEach-Object { Join-Path $_.FullName "bin\Hostx64\x64\dumpbin.exe" }
if (-not (Test-Path $dumpbin)) { throw "dumpbin not found" }
$imports = & $dumpbin /nologo /imports $stub
$modules = $imports | Select-String -Pattern "^    ([A-Za-z0-9_.-]+\.dll)" |
    ForEach-Object { $_.Matches[0].Groups[1].Value }
$allowed = @("KERNEL32.dll", "bcrypt.dll", "CRYPT32.dll", "WINHTTP.dll", "USER32.dll")
$extra = $modules | Where-Object { $allowed -notcontains $_ }
if ($extra) {
    $extra | ForEach-Object { Write-Host "unexpected import: $_" }
    throw "rtss-stub import surface too wide"
}
Write-Host "DUMPBIN PASS imports: $($modules -join ', ')"

# 5. Zero brand/wire strings across every release artifact.
$scanLog = & powershell -NoProfile -ExecutionPolicy Bypass `
    -File (Join-Path $ytxw "scripts\scan-clean.ps1") -BinDir $bin 2>&1
$scanLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "scan-clean failed" }

Write-Host "BUILD RELEASE PASS -> $bin"
