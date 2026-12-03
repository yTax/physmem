param(
    [ValidateSet("x64", "x86")]
    [string]$Arch = "x64",
    [switch]$SkipSeed,
    [switch]$AllowTestKeys,
    [string]$ProvisionedKeysHeader = "",
    [string]$ClangBin = "C:\llvm-clang-20\clang+llvm-20.1.8-x86_64-pc-windows-msvc\bin",
    [string]$AmiceDll = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$ytxw = (Resolve-Path "$root\..\ytxWatch").Path
$workspace = (Resolve-Path "$root\..").Path

# Owner keys are injected at compile time. Production builds fail closed unless
# a real non-zero header is present; -AllowTestKeys opts into ephemeral staging
# material for CI and smoke builds only.
$generated = Join-Path $root "build-release\generated"
New-Item -ItemType Directory -Force -Path $generated | Out-Null
if ($ProvisionedKeysHeader) {
    $keysHeader = (Resolve-Path $ProvisionedKeysHeader).Path
}
elseif ($AllowTestKeys) {
    $keysHeader = Join-Path $generated "provisioned_keys.h"
    & (Join-Path $PSScriptRoot "gen-staging-keys.ps1") -OutPath $keysHeader -Force
    if ($LASTEXITCODE -ne 0) { throw "staging key generation failed" }
}
else {
    $keysHeader = Join-Path $root "host\provisioned_keys.h"
    if (-not (Test-Path $keysHeader)) {
        throw "production build requires host\provisioned_keys.h (or -ProvisionedKeysHeader / -AllowTestKeys)"
    }
}

$keyText = Get-Content $keysHeader -Raw
if (($keyText -match "TITAN_PROVISIONED_KEYS_TEST") -and -not $AllowTestKeys) {
    throw "test provisioning keys are not allowed in a production release"
}
$nonZero = [regex]::Matches($keyText, "0x[0-9A-Fa-f]{1,2}|\b\d{1,3}\b") |
    Where-Object { $_.Value -notmatch "^0x0{1,2}$" -and $_.Value -ne "0" }
if (-not $nonZero) { throw "provisioned_keys.h contains no non-zero key material" }
$keysDir = Split-Path -Parent $keysHeader
Write-Host "PROVISIONED KEYS -> $keysHeader"

# 1. Clang 20 + Amice gate objects. A fresh seed rotates every XOR label, the
#    watermark slot ids stay stable, and C aliases change per release.
$gateArgs = @{ Config = "Release"; ClangBin = $ClangBin; Arch = $Arch }
if (-not $SkipSeed) { $gateArgs["NewSeed"] = $true }
if ($AmiceDll) { $gateArgs["AmiceDllPath"] = $AmiceDll }
$gateLog = & (Join-Path $ytxw "scripts\build-gate.ps1") @gateArgs 2>&1
$gateLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "build-gate failed" }

$build = if ($Arch -eq "x86") { Join-Path $root "build-release-x86" } else { Join-Path $root "build-release" }
$platform = if ($Arch -eq "x86") { "Win32" } else { "x64" }
$bin = Join-Path $build "bin"
# Remove stale artifact names from earlier layouts so the clean-binary scan
# only sees this build's shipping set.
if (Test-Path $bin) {
    Get-ChildItem $bin -File | Remove-Item -Force
}
$configure = & cmake -S $root -B $build -G "Visual Studio 17 2022" -A $platform `
    -DYTXW_AMICE_GATE=ON -DYTXW_BUILD_RUNTIME_DEV=OFF `
    "-DTITAN_PROVISIONED_KEYS_DIR=$keysDir" 2>&1
$configure | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

$buildLog = & cmake --build $build --config Release --target `
    rtss-stub stage1-loader titan-runtime standalone-loader installer rtss_map_smoke -- /m /v:m 2>&1
$buildLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "build-release failed" }

$runtime = Join-Path $bin "runtime.dll"
$stub = Join-Path $bin "rtss-stub.dll"
$stage1 = Join-Path $bin "provider.dll"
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

# 4b. RTSS client ABI: cdecl exports must be undecorated.
$exports = & $dumpbin /nologo /exports $stub
$exportNames = $exports | Select-String -Pattern "^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(\S+)$" |
    ForEach-Object { $_.Matches[0].Groups[1].Value }
foreach ($required in @("Setup", "Start", "Stop")) {
    if ($exportNames -notcontains $required) {
        throw "rtss-stub is missing the $required export"
    }
}
Write-Host "DUMPBIN PASS exports: $($exportNames -join ', ')"

# 5. Zero brand/wire strings across every release artifact.
$scanLog = & powershell -NoProfile -ExecutionPolicy Bypass `
    -File (Join-Path $ytxw "scripts\scan-clean.ps1") -BinDir $bin 2>&1
$scanLog | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE -ne 0) { throw "scan-clean failed" }

Write-Host "BUILD RELEASE PASS -> $bin"
