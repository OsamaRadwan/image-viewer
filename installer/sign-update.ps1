# Requires PowerShell 7. The private key stays in the current user's Windows
# key store. Initialization and signing are separate, explicit operations.
param([switch]$InitializeKey)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$keyName = 'ImageViewer.Native.Update.P256.v1'
$header = "$root\assets\update_key.h"
$exists = [Security.Cryptography.CngKey]::Exists($keyName)
if (!$exists) {
    if (!$InitializeKey -or (Test-Path -LiteralPath $header)) {
        throw "The Image Viewer release key is unavailable for this account. A normal unsigned setup can still be built with -Setup."
    }
    $params = [Security.Cryptography.CngKeyCreationParameters]::new()
    $params.KeyUsage = [Security.Cryptography.CngKeyUsages]::Signing
    $params.ExportPolicy = [Security.Cryptography.CngExportPolicies]::None
    $key = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256,$keyName,$params)
} else {
    $key = [Security.Cryptography.CngKey]::Open($keyName)
}
try {
    $public = $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)
    $hex = [Convert]::ToHexString($public).ToLowerInvariant()
    $source = 'inline constexpr char updatePublicKey[] = "' + $hex + '";'
    if ($InitializeKey -and !(Test-Path -LiteralPath $header)) {
        @('#pragma once','// Windows BCRYPT_ECCPUBLIC_BLOB, ECDSA P-256. Public key only.', $source) |
            Set-Content -LiteralPath $header -Encoding ascii
    }
    if (!(Get-Content -LiteralPath $header).Contains($source)) {
        throw 'The Windows signing key does not match the public key pinned in Image Viewer.'
    }
    if ($InitializeKey) {
        Write-Host 'Verified the public key for Image Viewer updates.'
        return
    }
    $version = (Get-Item -LiteralPath "$root\dist\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
    if ($version -cnotmatch '^(0|[1-9][0-9]{0,4})(\.(0|[1-9][0-9]{0,4})){2,3}$' -or
        (($version.Split('.') | Where-Object { [int]$_ -gt 65535 }))) { throw 'Invalid viewer version.' }
    $setup = Get-Item -LiteralPath "$root\ImageViewer-$version-Setup-x64.exe"
    if ($setup.VersionInfo.ProductVersion.Trim() -cne $version -or $setup.VersionInfo.ProductName.Trim() -cne 'Image Viewer' -or
        $setup.VersionInfo.FileDescription.Trim() -cne 'Image Viewer Setup' -or $setup.Length -gt 128MB) {
        throw 'Unexpected Image Viewer setup file.'
    }
    $digest = (Get-FileHash -Algorithm SHA256 -LiteralPath $setup.FullName).Hash.ToLowerInvariant()
    $lf = [char]10
    $body = [Text.Encoding]::ASCII.GetBytes((@('ImageViewer-Windows-x64-v1',$version,$setup.Length,$digest,'') -join $lf))
    $signer = [Security.Cryptography.ECDsaCng]::new($key)
    try {
        $algo = [Security.Cryptography.HashAlgorithmName]::SHA256
        $format = [Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation
        $sig = $signer.SignData($body,$algo,$format)
        if ($sig.Length -ne 64 -or !$signer.VerifyData($body,$sig,$algo,$format)) { throw 'Signature self-check failed.' }
    } finally { $signer.Dispose() }
    [byte[]]$manifest = $body + [Text.Encoding]::ASCII.GetBytes([Convert]::ToHexString($sig).ToLowerInvariant() + $lf)
    $bundle = "$root\ImageViewer-$version.ivupdate"
    $stream = [IO.File]::Create($bundle)
    try {
        $stream.Write($manifest,0,$manifest.Length)
        $inputFile = $setup.OpenRead()
        try { $inputFile.CopyTo($stream) } finally { $inputFile.Dispose() }
    } finally { $stream.Dispose() }
    [IO.File]::WriteAllBytes("$root\ImageViewer.update",$manifest)
    Write-Host "Signed the update manifest and created $bundle"
} finally {
    $key.Dispose()
}
