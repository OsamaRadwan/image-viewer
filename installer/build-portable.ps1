# Produce a self-contained ZIP and verify every entry before replacing the output.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$dist=Join-Path $root 'dist'
$version=(Get-Item -LiteralPath "$dist\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
if ($version -notmatch '^\d+\.\d+\.\d+(\.\d+)?$') { throw 'Missing product version.' }
$files=@('ImageViewer.exe','ThirdPartyNotices.txt')
$files+=(& "$PSScriptRoot\runtime.ps1" | ForEach-Object { "codecs/$_" })
$archive="$root\ImageViewer-$version-win-x64.zip"
$temp=Join-Path "$root\.build" ("portable-"+[guid]::NewGuid().ToString('N')+".zip")
try {
    $zip=[IO.Compression.ZipFile]::Open($temp,[IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in $files) {
            $null=[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,"$dist\$file",$file,
                [IO.Compression.CompressionLevel]::Optimal)
        }
    } finally { $zip.Dispose() }
    $zip=[IO.Compression.ZipFile]::OpenRead($temp)
    try {
        if ($zip.Entries.Count -ne $files.Count) { throw 'Unexpected ZIP entry count.' }
        foreach ($file in $files) {
            $stream=$zip.GetEntry($file).Open()
            try { $actual=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
            finally { $stream.Dispose() }
            if ($actual -ne (Get-FileHash -LiteralPath "$dist\$file").Hash) { throw "ZIP entry mismatch for $file" }
        }
    } finally { $zip.Dispose() }
    Copy-Item -LiteralPath $temp -Destination $archive -Force
    if ((Get-FileHash -LiteralPath $temp).Hash -ne (Get-FileHash -LiteralPath $archive).Hash) {
        throw 'Portable ZIP verification failed.'
    }
    Write-Host "Verified $($files.Count) portable files in $archive"
    Write-Host "SHA-256 $((Get-FileHash -LiteralPath $archive).Hash)"
} finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
}
