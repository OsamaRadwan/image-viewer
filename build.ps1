param([switch]$Test, [switch]$Rebuild, [switch]$UsePath, [switch]$Benchmark, [switch]$Setup)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
$oldPath = $env:Path
$oldTemp = $env:TEMP
$oldTmp = $env:TMP

function Get-VerifiedPackage($url, $archive, $sha, $expectedPath) {
    if (Test-Path ".build/$expectedPath") { return }
    $file = ".build/$archive"
    if (!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $sha) {
        Write-Host "Downloading $archive"
        curl.exe -fLsS --retry 3 $url -o $file
        if ($LASTEXITCODE -or (Get-FileHash $file).Hash -ne $sha) { throw "Cannot verify $archive" }
    }
    tar.exe -xf $file -C .build
    if ($LASTEXITCODE -or !(Test-Path ".build/$expectedPath")) { throw "Could not extract $archive" }
}

try {
    New-Item -ItemType Directory -Force .build,dist | Out-Null
    $env:TMP = $env:TEMP = (Resolve-Path .build).Path
    if (!$UsePath) {
        Get-VerifiedPackage 'https://github.com/skeeto/w64devkit/releases/download/v2.12.0/w64devkit-x64-2.12.0.7z.exe' 'kit.exe' '1d4842404cc394b15e49978707e8995c8ba29da366bcd2c34561381ddd556d5e' 'w64devkit/bin/g++.exe'
        $env:Path = "$PSScriptRoot\.build\w64devkit\bin;$oldPath"
    }
    Get-VerifiedPackage 'https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz' 'webp.tar.gz' 'e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564' 'libwebp-1.6.0/src/webp/decode.h'
    Get-VerifiedPackage 'https://codeload.github.com/mm2/Little-CMS/tar.gz/refs/tags/lcms2.20' 'lcms.tar.gz' '49908a4492fe7fc886517d636474bd953ebee698d38ecd3ee5862dfa308dd43ae' 'Little-CMS-lcms2.20/include/lcms2.h'
    $options = @('-s','-j4','all')
    if ($Rebuild) { $options += '-B' }
    if ($Test -or $Benchmark) {
        if (!(Test-Path .build/packages/PIL)) {
            python -m pip install --no-cache-dir --disable-pip-version-check --target .build/packages Pillow==13.0.0
            if ($LASTEXITCODE) { throw 'Test dependency setup failed.' }
        }
        python tests/fixtures.py
        if ($LASTEXITCODE) { throw 'Could not generate test pictures.' }
        $files = Get-ChildItem .build/fixtures -Recurse -File
        $before = $files | Get-FileHash | Sort-Object Path
        $options += '.build/tests.exe','.build/integration.exe'
    }
    make.exe @options
    if ($LASTEXITCODE) { throw 'Build failed.' }
    if ($Test -or $Benchmark) {
        & .build/tests.exe
        if ($LASTEXITCODE) { throw 'Codec or rendering checks failed.' }
        & .build/integration.exe
        if ($LASTEXITCODE) { throw 'Integration checks failed.' }
        & .build/integration.exe clipboard
        if ($LASTEXITCODE) { throw 'Clipboard checks failed.' }
        if ($Benchmark) {
            python tests/launch.py
            if ($LASTEXITCODE) { throw 'Launch measurements failed.' }
            & .build/integration.exe perf
            if ($LASTEXITCODE) { throw 'Timing checks failed.' }
            python tests/stress.py
            if ($LASTEXITCODE) { throw 'Directory stress test failed.' }
        }
        $after = Get-ChildItem .build/fixtures -Recurse -File | Get-FileHash | Sort-Object Path
        if (Compare-Object $before $after -Property Path,Hash) { throw 'A test picture changed.' }
        Write-Host "All $($after.Count) original fixture hashes match."
    }
    if (!(Test-Path dist/ImageViewer.exe) -or
        (Get-FileHash dist/ImageViewer.exe).Hash -ne (Get-FileHash .build/ImageViewer.exe).Hash) {
        Copy-Item -LiteralPath .build/ImageViewer.exe -Destination dist/ImageViewer.exe -Force
    }
    @('libwebp 1.6.0', (Get-Content -Raw .build/libwebp-1.6.0/COPYING),
      (Get-Content -Raw .build/libwebp-1.6.0/PATENTS), 'Little CMS 2.20',
      (Get-Content -Raw .build/Little-CMS-lcms2.20/LICENSE), (Get-Content -Raw assets/MinGW-runtime.txt)) |
        Set-Content -Encoding utf8 dist/ThirdPartyNotices.txt
    Get-ChildItem dist | Format-Table Name,Length
    if ($Setup) {
        & "$PSScriptRoot\installer\build-setup.ps1"
        if ($Test -or $Benchmark) { & "$PSScriptRoot\tests\installer.ps1" }
    }
} finally {
    $env:Path = $oldPath
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
    Pop-Location
}
