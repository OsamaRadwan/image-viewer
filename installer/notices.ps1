# build.ps1 writes the base (WebP, Little CMS and runtime) notices first.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$build=Join-Path $root '.build'
$notices=Join-Path $root 'dist\ThirdPartyNotices.txt'
$components=[ordered]@{
    'ImageMagick 7.1.2-36 / https://github.com/ImageMagick/ImageMagick/tree/7.1.2-36'='magick-src\LICENSE'
    'ImageMagick notices'='magick-src\NOTICE'
    'LibRaw 0.22.3 / https://github.com/LibRaw/LibRaw/tree/0.22.3'='raw-src\LICENSE.LGPL'
    'JPEG XL 0.13.0 / https://github.com/libjxl/libjxl/tree/v0.13.0'='jxl-bundle\x64-windows\licenses\LICENSE.libjxl'
    'skcms'='jxl-bundle\x64-windows\licenses\LICENSE.skcms'
    'PhotoSauce.NativeCodecs.Libheif 1.23.5-preview1 / https://github.com/saucecontrol/PhotoSauce/tree/3f419c14390c3c2e7cd29a271450ed1ce2daafac'='heif-native\license'
    'PhotoSauce notices'='heif-native\third-party-notices'
    'libheif 1.23.5 / https://github.com/strukturag/libheif/tree/v1.23.5'='heif235-src\COPYING'
    'resvg 0.51.0 / https://github.com/linebender/resvg/tree/v0.51.0'='resvg-msys\ucrt64\share\licenses\resvg\LICENSE-MIT'
    'resvg / Apache'='resvg-msys\ucrt64\share\licenses\resvg\LICENSE-APACHE'
    'libmng 2.0.3 / https://sourceforge.net/projects/libmng/'='mng-msys\ucrt64\share\doc\mng-2.0\LICENSE'
    'zlib 1.4 / https://github.com/madler/zlib'='zlib-msys\ucrt64\share\licenses\zlib\LICENSE'
    'libjpeg-turbo 3.2.1 / https://github.com/libjpeg-turbo/libjpeg-turbo/tree/3.2.1'='libjpeg-msys\ucrt64\share\licenses\libjpeg-turbo\LICENSE.md'
    'Independent JPEG Group'='libjpeg-msys\ucrt64\share\licenses\libjpeg-turbo\README.ijg'
    'miniz / https://github.com/syoyo/tinyexr/tree/v1.0.12/deps/miniz'='tinyexr-src\deps\miniz\LICENSE'
    'ThorVG 1.1.0 / https://github.com/thorvg/thorvg/tree/v1.1.0'='thorvg-src\LICENSE'
    'RapidJSON via ThorVG'='thorvg-src\src\loaders\lottie\rapidjson\LICENSE'
}
$sections=@(
    'Image Viewer uses independent, dynamically linked image readers in the codecs folder.',
    'Native library packages and build recipes',
    'https://github.com/libvips/build-win64-mxe/releases/tag/v8.19.0',
    'https://github.com/msys2/MINGW-packages',
    'https://www.nuget.org/packages/PhotoSauce.NativeCodecs.Libheif/1.23.5-preview1',
    'TinyEXR 1.0.12 / https://github.com/syoyo/tinyexr/tree/v1.0.12',
    ((Get-Content -Encoding utf8 -LiteralPath "$build\tinyexr-src\tinyexr.h" -TotalCount 66 | Select-Object -Skip 2) -join [Environment]::NewLine),
    'JPEG SIMD routines',
    ((Get-Content -Encoding utf8 -LiteralPath "$build\libjpeg-msys\ucrt64\share\licenses\libjpeg-turbo\simd\jsimdext.inc" -TotalCount 28) -join [Environment]::NewLine)
)
foreach ($entry in $components.GetEnumerator()) {
    $sections+=$entry.Key
    $sections+=[IO.File]::ReadAllText((Join-Path $build $entry.Value))
}
$sections+=[IO.File]::ReadAllText("$PSScriptRoot\licenses.txt")
$break=[Environment]::NewLine+[Environment]::NewLine
[IO.File]::AppendAllText($notices,$break+($sections -join $break))
