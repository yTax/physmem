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

# 0. 64-bit NVIDIA control-panel helper, embedded (XOR) in the x86 provider.
& (Join-Path $PSScriptRoot "build-nvcp-helper.ps1")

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
$setup = Join-Path $bin "RTSSSetup.exe"
foreach ($p in @($runtime, $stub, $stage1, $loader, $setup)) {
    if (-not (Test-Path $p)) { throw "missing artifact $p" }
}

# 1b. RTSSSetup must not carry the plugin as a resource or a second PE.
$setupSize = (Get-Item $setup).Length
if ($setupSize -ge 614400) {
    throw "RTSSSetup.exe is $setupSize bytes; expected < 600 KB after removing the embedded plugin"
}
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class TitanPeCheck {
    [DllImport("kernel32", SetLastError = true, CharSet = CharSet.Unicode)]
    public static extern IntPtr LoadLibraryExW(string path, IntPtr file, uint flags);
    [DllImport("kernel32", SetLastError = true)]
    public static extern IntPtr FindResourceW(IntPtr module, IntPtr name, IntPtr type);
    [DllImport("kernel32", SetLastError = true)]
    public static extern bool FreeLibrary(IntPtr module);

    // Whole-image containment. The DOS headers of two MSVC PE files share the
    // same first 96 bytes, so a header slice is not a usable signature.
    public static bool Contains(byte[] hay, byte[] needle) {
        if (needle == null || needle.Length == 0 || hay == null ||
            hay.Length < needle.Length) return false;
        int last = hay.Length - needle.Length;
        for (int i = 0; i <= last; i++) {
            if (hay[i] != needle[0]) continue;
            int j = 1;
            while (j < needle.Length && hay[i + j] == needle[j]) j++;
            if (j == needle.Length) return true;
        }
        return false;
    }
}
'@
$module = [TitanPeCheck]::LoadLibraryExW($setup, [IntPtr]::Zero, 0x2)
if ($module -eq [IntPtr]::Zero) { throw "LoadLibraryExW failed for RTSSSetup.exe" }
try {
    $resource = [TitanPeCheck]::FindResourceW($module, [IntPtr]101, [IntPtr]10)
    if ($resource -ne [IntPtr]::Zero) { throw "RTSSSetup.exe still contains RCDATA 101" }
}
finally {
    [void][TitanPeCheck]::FreeLibrary($module)
}
$setupBytes = [IO.File]::ReadAllBytes($setup)
$embedded = 0
for ($i = 1; $i -lt $setupBytes.Length - 0x40; $i++) {
    if ($setupBytes[$i] -ne 0x4D -or $setupBytes[$i + 1] -ne 0x5A) { continue }
    $lfanew = [BitConverter]::ToUInt32($setupBytes, $i + 0x3c)
    if ($lfanew -lt 0x40 -or $i + $lfanew + 24 -ge $setupBytes.Length) { continue }
    $pe = $i + [int]$lfanew
    if ($setupBytes[$pe] -eq 0x50 -and $setupBytes[$pe + 1] -eq 0x45 -and
        $setupBytes[$pe + 2] -eq 0 -and $setupBytes[$pe + 3] -eq 0) {
        $embedded++
    }
}
if ($embedded -ne 0) {
    throw "RTSSSetup.exe contains $embedded embedded PE image(s)"
}

# The exact stub build must not appear anywhere in the installer. Check the
# full image: the DOS header alone is shared by every MSVC PE file.
$stubBytes = [IO.File]::ReadAllBytes($stub)
if ([TitanPeCheck]::Contains($setupBytes, $stubBytes)) {
    throw "RTSSSetup.exe contains the rtss-stub image"
}
Write-Host "INSTALLER GATE PASS size=$setupSize bytes, no RCDATA 101, no embedded PE"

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
