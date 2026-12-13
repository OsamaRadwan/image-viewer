param([switch]$Test, [switch]$Rebuild, [switch]$UsePath, [switch]$Benchmark, [switch]$Setup, [switch]$CameraTest, [switch]$SignUpdate)
if ($SignUpdate) { $Setup = $true }
if ($CameraTest) { $Test = $true }
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
$oldPath = $env:Path
$oldTemp = $env:TEMP
$oldTmp = $env:TMP

function Get-VerifiedPackage($url, $archive, $sha, $expectedPath) {
    if ($sha -notmatch '^[0-9a-f]{64}$') { throw "Invalid SHA-256 value for $archive" }
    if (Test-Path ".build/$expectedPath") { return }
    $file = ".build/$archive"
    if (!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $sha) {
        Write-Host "Downloading $archive"
        curl.exe -fLsS --proto '=https' --proto-redir '=https' --retry 3 --max-time 420 $url -o $file
        if ($LASTEXITCODE -or (Get-FileHash $file).Hash -ne $sha) { throw "Cannot verify $archive" }
    }
    # The Windows archive reader also handles the compiler's 7-Zip self-extractor.
    # A tar executable earlier on PATH may support only plain tar streams.
    & "$env:SystemRoot\System32\tar.exe" -xf $file -C .build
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
    Get-VerifiedPackage 'https://codeload.github.com/mm2/Little-CMS/tar.gz/refs/tags/lcms2.20' 'lcms.tar.gz' '49908a4492fe7fc886517d636474bd953ebe698d38ecd3ee5862dfa308dd43ae' 'Little-CMS-lcms2.20/include/lcms2.h'
    & "$PSScriptRoot\installer\codecs.ps1"
    $options = @('-s','-j4','all')
    if ($Rebuild) {
        # Recreate generated archives in source order, including after changes
        # to the list of object files in the Makefile.
        foreach ($archive in @('.build\codecs.a','.build\thorvg.a')) {
            if (Test-Path -LiteralPath $archive -PathType Leaf) { Remove-Item -LiteralPath $archive }
        }
        $options += '-B'
    }
    if ($Test -or $Benchmark) {
        if (!(Test-Path .build/packages/PIL)) {
            python -m pip install --no-cache-dir --disable-pip-version-check --target .build/packages Pillow==13.0.0
            if ($LASTEXITCODE) { throw 'Test dependency setup failed.' }
        }
        python tests/fixtures.py
        if ($LASTEXITCODE) { throw 'Could not generate test pictures.' }
        python tests/format_fixtures.py
        if ($LASTEXITCODE) { throw 'Could not generate the format matrix.' }
        make.exe -s .build/encode-jxr.exe
        if ($LASTEXITCODE) { throw 'Could not compile the Windows JPEG XR test encoder.' }
        & .build/encode-jxr.exe
        if ($LASTEXITCODE) { throw 'Could not encode the JPEG XR pictures.' }
        $files = Get-ChildItem .build/fixtures -Recurse -File
        $before = $files | Get-FileHash | Sort-Object Path
        $options += '.build/tests.exe','.build/formats.exe','.build/integration.exe','.build/updates.exe','.build/native-dialog.exe'
    }
    make.exe @options
    if ($LASTEXITCODE) { throw 'Build failed.' }
    if ($Test -or $Benchmark) {
        & .build/updates.exe
        if ($LASTEXITCODE) { throw 'Update checks failed.' }
        & .build/native-dialog.exe
        if ($LASTEXITCODE) { throw 'Settings or delete dialog checks failed.' }
        & .build/tests.exe
        if ($LASTEXITCODE) { throw 'Codec or rendering checks failed.' }
        $matrixArgs=@()
        if ($CameraTest) {
            python tests/cameras.py
            if ($LASTEXITCODE) { throw 'Could not verify the optional camera corpus.' }
            $matrixArgs+='--cameras'
        }
        & .build/formats.exe @matrixArgs
        if ($LASTEXITCODE) { throw 'File type or animation checks failed.' }
        if ($CameraTest) {
            & .build/integration.exe cameras
            if ($LASTEXITCODE) { throw 'Camera rendering checks failed.' }
            python tests/cameras.py --verify-only
            if ($LASTEXITCODE) { throw 'A camera original changed.' }
        }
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
    & "$PSScriptRoot\installer\codecs.ps1" -Publish
    Get-ChildItem dist | Format-Table Name,Length
    if ($Setup) {
        & "$PSScriptRoot\installer\build-portable.ps1"
        & "$PSScriptRoot\installer\build-setup.ps1"
        if ($SignUpdate) {
            & "$PSScriptRoot\installer\sign-update.ps1"
            make.exe -s .build/updates.exe
            if ($LASTEXITCODE) { throw 'Could not compile update checks.' }
            & .build/updates.exe --signed
            if ($LASTEXITCODE) { throw 'Signed package checks failed.' }
            if ($Test -or $Benchmark) {
                & .build/native-dialog.exe --signed
                if ($LASTEXITCODE) { throw 'Signed update dialog checks failed.' }
            }
        }
        if ($Test -or $Benchmark) {
            & "$PSScriptRoot\tests\portable.ps1" -CameraTest:$CameraTest
            & "$PSScriptRoot\tests\installer.ps1" -CameraTest:$CameraTest
            & "$PSScriptRoot\tests\update-install.ps1" -Signed:$SignUpdate
        }
    }
} finally {
    $env:Path = $oldPath
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
    Pop-Location
}
