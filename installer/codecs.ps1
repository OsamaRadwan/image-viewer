# Build-time SDKs and native runtime libraries. Used by build.ps1.
param([switch]$Publish)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$build=Join-Path $root '.build'
$codec=Join-Path $build 'codecs'
$vips=Join-Path $build 'vips-bundle\vips-dev-8.19'
$heif=Join-Path $build 'heif-native'
$jxl=Join-Path $build 'jxl-bundle\x64-windows'
$svg=Join-Path $build 'resvg-msys\ucrt64'
$import=Join-Path $build 'imports'

function Get-CodecPackage($id,$url,$sha,$expected,[switch]$Source) {
    $name=if ($Source) { "$id-src.tar.gz" } else { [IO.Path]::GetFileName($url) }
    $archive=Join-Path $build $name
    $folder=Join-Path $build $(if ($Source) { "$id-src" } else { $id })
    if (!(Test-Path -LiteralPath $archive) -or (Get-FileHash -LiteralPath $archive).Hash -ne $sha) {
        Write-Host "Downloading $name"
        curl.exe --proto '=https' --proto-redir '=https' -fsSL --max-time 420 --retry 3 -o $archive $url
        if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $archive).Hash -ne $sha) {throw "Cannot verify $name"}
    }
    $stamp=Join-Path $folder '.viewer-digest'
    if ((Test-Path -LiteralPath $stamp) -and (Get-Content -LiteralPath $stamp) -eq $sha -and
            (Test-Path -LiteralPath (Join-Path $folder $expected))) {return}
    New-Item -Path $folder -ItemType Directory -Force | Out-Null
    $argsList=@('-xf',$archive,'-C',$folder)
    if ($Source) {$argsList+='--strip-components=1'}
    & "$env:SystemRoot\System32\tar.exe" @argsList
    if ($LASTEXITCODE -or !(Test-Path -LiteralPath (Join-Path $folder $expected))) {throw "Cannot unpack $name"}
    Set-Content -LiteralPath $stamp -Value $sha -Encoding ascii
}

function Copy-CodecFile($path,$to) {
    if (!(Test-Path -LiteralPath $to) -or (Get-FileHash -LiteralPath $path).Hash -ne (Get-FileHash -LiteralPath $to).Hash) {
        Copy-Item -LiteralPath $path -Destination $to -Force
    }
}

$runtime=& "$PSScriptRoot\runtime.ps1"
if ($Publish) {
    $dest=Join-Path $root 'dist\codecs'
    New-Item -Path $dest -ItemType Directory -Force | Out-Null
    foreach ($file in $runtime) {
        Copy-CodecFile "$codec\$file" "$dest\$file"
    }
    & "$PSScriptRoot\notices.ps1"
    return
}
New-Item -Path $codec,$import -ItemType Directory -Force | Out-Null
Get-CodecPackage 'mng-msys' 'https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-libmng-2.0.3-7-any.pkg.tar.zst' '140a618c256624d86d01207e769e44bce5cfe6150492ae04bf4e3e9e258499c8' 'ucrt64/bin/libmng-2.dll'
Get-CodecPackage 'libjpeg-msys' 'https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-libjpeg-turbo-3.2.1-1-any.pkg.tar.zst' '8eed77c1e0d6de7f8822687f7b1dfa32cda09394806ef67b23399e63de1a92a6' 'ucrt64/bin/libjpeg-8.dll'
Get-CodecPackage 'zlib-msys' 'https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-zlib-1.4-3-any.pkg.tar.zst' '6fdf77245cf360cb487e5494178092fc6108fdc6271f8c058af84cf679be9356' 'ucrt64/bin/zlib1.dll'
Get-CodecPackage 'vips-bundle' 'https://github.com/libvips/build-win64-mxe/releases/download/v8.19.0/vips-dev-x64-all-8.19.0.zip' '93ec360ed025340fc50772a1cf708713c2b2f0031f79aaa56887073ec9ca49e9' 'vips-dev-8.19/bin/libjxl.dll'
Get-CodecPackage 'jxl-bundle' 'https://github.com/libjxl/libjxl/releases/download/v0.13.0/jxl-x64-windows.7z' 'e5be5a7c4e187c1c6f7e3ca656dd79ca6895658b159c45565f00ae0465de1126' 'x64-windows/include/jxl/decode.h'
Get-CodecPackage 'heif-native' 'https://api.nuget.org/v3-flatcontainer/photosauce.nativecodecs.libheif/1.23.5-preview1/photosauce.nativecodecs.libheif.1.23.5-preview1.nupkg' '4a37165c54541142016d042f753e7385b00e0f9871558497f75a46a6075936cc' 'runtimes/win-x64/native/heif.dll'
Get-CodecPackage 'resvg-msys' 'https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-resvg-0.51.0-1-any.pkg.tar.zst' 'd7023318cfdd596ab2196b6a1ccb96aa83c36fa8283d29df582af04ef7c93b1e' 'ucrt64/bin/libresvg.dll'
Get-CodecPackage 'magick' 'https://codeload.github.com/ImageMagick/ImageMagick/tar.gz/refs/tags/7.1.2-36' '5ba807e38a6bcb7c3c96a166485e270c5017aaa6b166f0440dc4b2badf6e6167' 'MagickCore/MagickCore.h' -Source
Get-CodecPackage 'heif235' 'https://codeload.github.com/strukturag/libheif/tar.gz/refs/tags/v1.23.5' '3be49950c75d3fd9318ba775e8253248dd9e08c61ea955fca81b6b89c02d6b2b' 'libheif/api/libheif/heif.h' -Source
Get-CodecPackage 'raw' 'https://codeload.github.com/LibRaw/LibRaw/tar.gz/refs/tags/0.22.3' '7edf96c5b70cff88980a02ab0fc8af125cb6a4a377985573c654439d9d02355c' 'libraw/libraw.h' -Source
Get-CodecPackage 'tinyexr' 'https://codeload.github.com/syoyo/tinyexr/tar.gz/refs/tags/v1.0.12' 'e3383703d6eaf175a3f36dfc23ec5c8a22e61ddc3acd05dd442cb33ce7af0d39' 'tinyexr.h' -Source
Get-CodecPackage 'thorvg' 'https://codeload.github.com/thorvg/thorvg/tar.gz/refs/tags/v1.1.0' '73943bcf918c9ffdf11acc53052ba5cb60a7047b1cfb2067afeb62e0c4d9417d' 'inc/thorvg.h' -Source
Copy-CodecFile "$PSScriptRoot\thorvg-config.h" "$build\thorvg-src\config.h"

foreach ($file in $runtime) {
    if ($file -in 'ViewerFormats.dll','libresvg.dll','heif.dll','libmng-2.dll','libjpeg-8.dll','zlib1.dll') { continue }
    Copy-CodecFile "$vips\bin\$file" "$codec\$file"
}
Copy-CodecFile "$heif\runtimes\win-x64\native\heif.dll" "$codec\heif.dll"
Copy-CodecFile "$svg\bin\libresvg.dll" "$codec\libresvg.dll"
Copy-CodecFile "$build\mng-msys\ucrt64\bin\libmng-2.dll" "$codec\libmng-2.dll"
Copy-CodecFile "$build\libjpeg-msys\ucrt64\bin\libjpeg-8.dll" "$codec\libjpeg-8.dll"
Copy-CodecFile "$build\zlib-msys\ucrt64\bin\zlib1.dll" "$codec\zlib1.dll"

# Derive GNU import libraries from the pinned DLL exports. Use the vendor's
# definitions where supplied. No dependencies are added to the system PATH.
Push-Location $import
try {
    foreach ($name in 'libMagickCore-7.Q16HDRI','libraw_r','libjxl','heif') {
        $def="$vips\lib\$name.def"
        $lib="$import\$name.a"
        if ($name -eq 'heif') {
            $def="$import\heif.def"
            if (!(Test-Path -LiteralPath $def) -or (Get-Item $def).LastWriteTime -lt (Get-Item "$codec\heif.dll").LastWriteTime) {
                gendef.exe "$codec\heif.dll"
                if ($LASTEXITCODE) {throw 'Cannot inspect libheif'}
            }
        }
        if (!(Test-Path -LiteralPath $lib) -or (Get-Item $lib).LastWriteTime -lt (Get-Item $def).LastWriteTime) {
            dlltool.exe -d $def -l $lib
            if ($LASTEXITCODE) {throw "Cannot import $name"}
        }
    }
} finally {Pop-Location}

$config="$build\heif235-src\libheif\api\libheif\heif_version.h"
if (!(Test-Path -LiteralPath $config)) {
    (Get-Content -Raw -LiteralPath "$config.in").Replace('@PROJECT_VERSION_MAJOR@','1').Replace('@PROJECT_VERSION_MINOR@','23').Replace('@PROJECT_VERSION_PATCH@','5').Replace('@PLUGIN_DIRECTORY@','') |
        Set-Content -LiteralPath $config -Encoding ascii
}
if (!(Test-Path -LiteralPath "$build\magick-src\MagickCore\version.h")) {
    Copy-Item -LiteralPath "$build\magick-src\MagickCore\version.h.in" -Destination "$build\magick-src\MagickCore\version.h"
}
Copy-CodecFile "$PSScriptRoot\magick-baseconfig.h" "$build\magick-src\MagickCore\magick-baseconfig.h"
