# Exercise a freshly extracted archive with only system directories on PATH.
param([switch]$CameraTest)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$build=(Resolve-Path -LiteralPath "$root\.build").Path
$version=(Get-Item -LiteralPath "$root\dist\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
$zip=Join-Path $root "ImageViewer-$version-win-x64.zip"
$temp=Join-Path $build ("portable test "+[guid]::NewGuid().ToString('N'))
if (Test-Path -LiteralPath $temp) { throw 'Test directory is already in use.' }
$log="$build\portable-formats.log"
$oldPath=$env:Path
$files=@('ImageViewer.exe','ThirdPartyNotices.txt')
$files+=(& "$root\installer\runtime.ps1" | ForEach-Object { "codecs\$_" })
$probe=Join-Path $temp 'formats.exe'
Push-Location $root
try {
    [IO.Compression.ZipFile]::ExtractToDirectory($zip,$temp)
    if ((Get-ChildItem -LiteralPath $temp -File -Recurse).Count -ne $files.Count) {
        throw 'Unexpected files in the portable package.'
    }
    foreach ($file in $files) {
        if ((Get-FileHash -LiteralPath "$root\dist\$file").Hash -ne (Get-FileHash -LiteralPath "$temp\$file").Hash) {
            throw "Mismatched portable file $file"
        }
    }
    Copy-Item -LiteralPath "$build\formats.exe" -Destination $probe
    $env:Path="$env:SystemRoot\System32;$env:SystemRoot"
    $arguments=@()
    if ($CameraTest) { $arguments+='--cameras' }
    & $probe @arguments *> $log
    if ($LASTEXITCODE) { throw "Portable reader checks failed. See $log" }
    Write-Host "Portable ZIP with system PATH only. $(Get-Content -LiteralPath $log -Tail 1)"
} finally {
    $env:Path=$oldPath
    Pop-Location
    if ((Test-Path -LiteralPath $temp) -and (Resolve-Path -LiteralPath $temp).Path -eq $temp -and
        (Split-Path -Parent $temp) -eq $build) {
        foreach ($file in $files+@('formats.exe')) {
            $candidate=Join-Path $temp $file
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { Remove-Item -LiteralPath $candidate }
        }
        if (Test-Path -LiteralPath "$temp\codecs") { [IO.Directory]::Delete("$temp\codecs",$false) }
        [IO.Directory]::Delete($temp,$false)
    }
}
