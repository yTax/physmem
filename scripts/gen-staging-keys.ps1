param(
    [string]$OutPath = "",
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not $OutPath) {
    $OutPath = Join-Path $root "build-release\generated\provisioned_keys.h"
}
$OutPath = [IO.Path]::GetFullPath($OutPath)
if ((Test-Path $OutPath) -and -not $Force) {
    $existing = Get-Content $OutPath -Raw
    if ($existing -notmatch "TITAN_PROVISIONED_KEYS_TEST") {
        throw "refusing to overwrite a non-test provisioned_keys.h at $OutPath (pass -Force)"
    }
}

New-Item -ItemType Directory -Force -Path (Split-Path -Parent $OutPath) | Out-Null
$temp = Join-Path ([IO.Path]::GetTempPath()) ("titan-staging-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $temp | Out-Null

function New-RandomKey {
    $bytes = New-Object byte[] 32
    $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
    try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
    return $bytes
}

function Get-Sha256([byte[]]$bytes) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return $sha.ComputeHash($bytes) } finally { $sha.Dispose() }
}

$openssl = (Get-Command openssl -ErrorAction SilentlyContinue).Source
if (-not $openssl) {
    $candidate = "C:\msys64\ucrt64\bin\openssl.exe"
    if (Test-Path $candidate) { $openssl = $candidate }
}

$primary = $null
$backup = $null
$manifest = $null
$receipt = $null

if ($openssl) {
    try {
        function Invoke-OpenSsl([string[]]$opensslArgs) {
            $quoted = ($opensslArgs | ForEach-Object { '"' + $_ + '"' }) -join ' '
            cmd /c ('"' + $openssl + '" ' + $quoted + ' 2>nul') | Out-Null
            return $LASTEXITCODE -eq 0
        }

        if (-not (Invoke-OpenSsl @("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", "$temp\primary.pem"))) { throw "ecparam primary" }
        if (-not (Invoke-OpenSsl @("ec", "-in", "$temp\primary.pem", "-pubout", "-outform", "DER", "-out", "$temp\primary.der"))) { throw "ec primary" }
        if (-not (Invoke-OpenSsl @("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", "$temp\backup.pem"))) { throw "ecparam backup" }
        if (-not (Invoke-OpenSsl @("ec", "-in", "$temp\backup.pem", "-pubout", "-outform", "DER", "-out", "$temp\backup.der"))) { throw "ec backup" }
        if (-not (Invoke-OpenSsl @("genpkey", "-algorithm", "ED25519", "-out", "$temp\manifest.pem"))) { throw "ed25519 manifest" }
        if (-not (Invoke-OpenSsl @("pkey", "-in", "$temp\manifest.pem", "-pubout", "-outform", "DER", "-out", "$temp\manifest.der"))) { throw "pkey manifest" }
        if (-not (Invoke-OpenSsl @("genpkey", "-algorithm", "ED25519", "-out", "$temp\receipt.pem"))) { throw "ed25519 receipt" }
        if (-not (Invoke-OpenSsl @("pkey", "-in", "$temp\receipt.pem", "-pubout", "-outform", "DER", "-out", "$temp\receipt.der"))) { throw "pkey receipt" }

        $primary = Get-Sha256 ([IO.File]::ReadAllBytes("$temp\primary.der"))
        $backup = Get-Sha256 ([IO.File]::ReadAllBytes("$temp\backup.der"))
        $manifestDer = [IO.File]::ReadAllBytes("$temp\manifest.der")
        $receiptDer = [IO.File]::ReadAllBytes("$temp\receipt.der")
        if ($manifestDer.Length -lt 32 -or $receiptDer.Length -lt 32) {
            throw "unexpected Ed25519 SPKI length"
        }
        $manifest = $manifestDer[($manifestDer.Length - 32)..($manifestDer.Length - 1)]
        $receipt = $receiptDer[($receiptDer.Length - 32)..($receiptDer.Length - 1)]
    }
    catch {
        Write-Warning "openssl key generation failed; using random staging keys: $_"
        $primary = $null
    }
}

if (-not $primary) {
    $primary = New-RandomKey
    $backup = New-RandomKey
    $manifest = New-RandomKey
    $receipt = New-RandomKey
}

function Format-Array([byte[]]$bytes) {
    $parts = for ($i = 0; $i -lt 32; $i++) { "0x{0:x2}" -f [int]$bytes[$i] }
    return ($parts -join ", ")
}

$content = @"
// Generated staging keys. Never ships with a production release.
#pragma once
#define TITAN_PROVISIONED_KEYS_TEST 1

namespace titan_provisioned {
inline constexpr unsigned char primary_spki[32] = { $(Format-Array $primary) };
inline constexpr unsigned char backup_spki[32] = { $(Format-Array $backup) };
inline constexpr unsigned char manifest_key[32] = { $(Format-Array $manifest) };
inline constexpr unsigned char receipt_key[32] = { $(Format-Array $receipt) };
}
"@

Set-Content -Path $OutPath -Value $content -Encoding Ascii
Remove-Item -Recurse -Force $temp -ErrorAction SilentlyContinue
Write-Host "STAGING KEYS -> $OutPath"
