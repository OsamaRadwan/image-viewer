# Image Viewer 1.2.0 format tests

Windows 11 x64 · 14 December 2026

**100 of 100 registered extensions passed.** Each sample opened through the viewer’s decoder and rendered in the Windows application test window. The same 100 examples passed with the extracted portable readers and both installer test configurations. A separate test rejected a damaged file under every registered extension and cleared the previous animation.

The extension count includes aliases. Several names share a reader and sample encoding. These results apply to the tested files. Individual compression, camera and document variants can still differ.

## Playback

The decoder tests checked nine frames for each of 15 cases, including timing and repeat boundaries. The window tests checked reduced motion, Play, Pause and Resume. Ctrl+C captured the displayed frame using an in-memory clipboard.

| Format | Playback cases | Result |
| --- | --- | --- |
| GIF | Timed frames and finite and continuous loops | Pass |
| WebP | Timed frames and 3840 × 2160 restart | Pass |
| APNG | .png and .apng, misleading .jpg, poster exclusion, transparency, partial updates, disposal and 3840 × 2160 restart | Pass |
| AVIF | .avif and .avifs sequences | Pass |
| HEIF | Timed HEVC sequence, finite playback and replay | Pass |
| JPEG XL | Timed color changes and replay | Pass |
| Animated cursor | Sequence order and per-step delays | Pass |
| MNG | Frame delays including the final frame and restart | Pass |
| Motion JPEG | 25 fps stream with a nested thumbnail | Pass |
| Lottie | .lot, directly opened .json, dotLottie v1 and v2 packages | Pass |
| Telegram sticker | 512 × 512 gzip-compressed TGS with 60 fps timing | Pass |

## Extension results

Generated still samples check dimensions, known colors or grayscale, fitting and a full-resolution crop. Animated extension samples check the first and next frames. The playback table above covers further animation checks. The camera originals come from [raw.pixls.us](https://raw.pixls.us/). Their hash, dimensions, color variation and fitted view were checked. Camera IDs refer to the [sample manifest](tests/camera-samples.json).

### Photos

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .jpg | JPEG | 96 × 64 | Still, fit and crop | Pass |
| .jpeg | JPEG | 96 × 64 | Still, fit and crop | Pass |
| .jpe | JPEG | 96 × 64 | Still, fit and crop | Pass |
| .jfif | JPEG | 96 × 64 | Still, fit and crop | Pass |
| .jif | JPEG | 96 × 64 | Still, fit and crop | Pass |
| .jfi | JPEG | 96 × 64 | Still, fit and crop | Pass |
| .png | PNG | 96 × 64 | Still, fit and crop | Pass |
| .apng | APNG | 96 × 64 | Timed frames | Pass |
| .webp | WebP | 96 × 64 | Still, fit and crop | Pass |
| .gif | GIF | 96 × 64 | Still, fit and crop | Pass |
| .mng | MNG | 96 × 64 | Timed frames | Pass |
| .jng | JNG | 96 × 64 | Still, fit and crop | Pass |
| .mjpeg | Motion JPEG | 96 × 64 | Timed frames | Pass |
| .mjpg | Motion JPEG | 96 × 64 | Timed frames | Pass |
| .mpo | MPO | 96 × 64 | First picture | Pass |
| .avif | AVIF | 96 × 64 | Still, fit and crop | Pass |
| .avifs | AVIF | 96 × 64 | Timed frames | Pass |
| .heic | HEIC | 96 × 64 | Still, fit and crop | Pass |
| .heif | HEIC | 96 × 64 | Still, fit and crop | Pass |
| .hif | HEIC | 96 × 64 | Still, fit and crop | Pass |
| .heics | HEIC | 96 × 64 | Timed frames | Pass |
| .heifs | HEIC | 96 × 64 | Timed frames | Pass |
| .jxl | JPEG XL | 96 × 64 | Still, fit and crop | Pass |
| .tif | TIFF | 96 × 64 | Still, fit and crop | Pass |
| .tiff | TIFF | 96 × 64 | First page, Deflate | Pass |
| .jxr | JPEG XR | 96 × 64 | Still, fit and crop | Pass |
| .wdp | JPEG XR | 96 × 64 | Still, fit and crop | Pass |
| .hdp | JPEG XR | 96 × 64 | Still, fit and crop | Pass |
| .jp2 | JPEG 2000 | 96 × 64 | Still, fit and crop | Pass |
| .j2k | JPEG 2000 | 96 × 64 | Still, fit and crop | Pass |
| .j2c | JPEG 2000 | 96 × 64 | Still, fit and crop | Pass |
| .jpc | JPEG 2000 | 96 × 64 | Still, fit and crop | Pass |

### Windows images and icons

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .bmp | BMP | 96 × 64 | Still, fit and crop | Pass |
| .dib | BMP | 96 × 64 | Still, fit and crop | Pass |
| .ico | ICO | 64 × 64 | Largest representation | Pass |
| .cur | CUR | 64 × 64 | Largest representation | Pass |
| .ani | ANI | 64 × 64 | Timed frames | Pass |
| .icns | ICNS | 64 × 64 | Largest representation | Pass |

### Artwork

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .svg | SVG | 96 × 64 | Static vector rendering | Pass |
| .svgz | SVG | 96 × 64 | Static vector rendering | Pass |
| .lot | Lottie | 96 × 64 | Timed frames | Pass |
| .lottie | Lottie | 96 × 64 | Timed frames | Pass |
| .tgs | Telegram sticker | 512 × 512 | Timed frames | Pass |
| .psd | PSD | 96 × 64 | Saved composite | Pass |
| .psb | PSD | 96 × 64 | Saved composite | Pass |
| .xcf | GIMP | 96 × 64 | Two layers with an offset | Pass |
| .kra | Krita | 96 × 64 | Saved composite | Pass |
| .ora | OpenRaster | 96 × 64 | Saved composite | Pass |
| .dds | DDS | 96 × 64 | Still, fit and crop | Pass |
| .tga | TGA | 96 × 64 | Still, fit and crop | Pass |
| .targa | TGA | 96 × 64 | Still, fit and crop | Pass |
| .qoi | QOI | 96 × 64 | Still, fit and crop | Pass |

### High dynamic range

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .exr | OpenEXR | 96 × 64 | Still, fit and crop | Pass |
| .hdr | HDR | 96 × 64 | Still, fit and crop | Pass |
| .rgbe | HDR | 96 × 64 | Still, fit and crop | Pass |
| .pfm | PFM | 96 × 64 | Still, fit and crop | Pass |

### Portable maps

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .pbm | PBM | 96 × 64 | Still, fit and crop | Pass |
| .pgm | PGM | 96 × 64 | Still, fit and crop | Pass |
| .ppm | PPM | 96 × 64 | Still, fit and crop | Pass |
| .pnm | PPM | 96 × 64 | Still, fit and crop | Pass |
| .pam | PAM | 96 × 64 | Still, fit and crop | Pass |

### Other images

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .pcx | PCX | 96 × 64 | Still, fit and crop | Pass |
| .xbm | XBM | 96 × 64 | Still, fit and crop | Pass |
| .xpm | XPM | 96 × 64 | Still, fit and crop | Pass |
| .sgi | SGI | 96 × 64 | Still, fit and crop | Pass |
| .rgb | SGI | 96 × 64 | Still, fit and crop | Pass |
| .rgba | SGI | 96 × 64 | Still, fit and crop | Pass |
| .bw | SGI | 96 × 64 | Still, fit and crop | Pass |
| .ras | SUN | 96 × 64 | Still, fit and crop | Pass |
| .sun | SUN | 96 × 64 | Still, fit and crop | Pass |
| .ff | Farbfeld | 96 × 64 | Still, fit and crop | Pass |
| .farbfeld | Farbfeld | 96 × 64 | Still, fit and crop | Pass |

### Camera images

| Extension | Detected image | Pixels | Sample checked | Result |
| --- | --- | ---: | --- | --- |
| .dng | Camera RAW | 96 × 64 | Generated Bayer RAW | Pass |
| .3fr | Camera RAW | 7247 × 5444 | Hasselblad #2851 | Pass |
| .arw | Camera RAW | 2784 × 1872 | Sony #1582 | Pass |
| .cr2 | Camera RAW | 1944 × 1296 | Canon #2102 | Pass |
| .cr3 | Camera RAW | 3407 × 2271 | Canon #4659 | Pass |
| .crw | Camera RAW | 2088 × 1550 | Canon #2073 | Pass |
| .dcr | Camera RAW | 3040 × 2016 | Kodak #1347 | Pass |
| .erf | Camera RAW | 3040 × 2024 | Epson #2680 | Pass |
| .fff | Camera RAW | 7327 × 5502 | Hasselblad #1640 | Pass |
| .iiq | Camera RAW | 3658 × 2740 | Phase One #8010 | Pass |
| .kdc | Camera RAW | 1301 × 976 | Kodak #2338 | Pass |
| .mdc | Camera RAW | 1534 × 986 | Minolta #4510 | Pass |
| .mos | Camera RAW | 5344 × 4008 | Leaf #3196 | Pass |
| .mrw | Camera RAW | 2056 × 1544 | Minolta #7795 | Pass |
| .nef | Camera RAW | 2482 × 1648 | Nikon #5227 | Pass |
| .nrw | Camera RAW | 4624 × 3470 | Nikon #3381 | Pass |
| .orf | Camera RAW | 2256 × 1684 | Olympus #5424 | Pass |
| .ori | Camera RAW | 4640 × 3472 | Olympus #2857 | Pass |
| .pef | Camera RAW | 3896 × 2616 | Pentax #2239 | Pass |
| .raf | Camera RAW | 2012 × 1521 | Fujifilm #2726 | Pass |
| .raw | Camera RAW | 3096 × 2319 | Panasonic #2282 | Pass |
| .rw2 | Camera RAW | 1384 × 1384 | Panasonic #7008 | Pass |
| .rwl | Camera RAW | 2752 × 2754 | Leica #2811 | Pass |
| .sr2 | Camera RAW | 3925 × 2608 | Sony #3221 | Pass |
| .srf | Camera RAW | 3287 × 2460 | Sony #1351 | Pass |
| .srw | Camera RAW | 6496 × 4336 | Samsung #3668 | Pass |
| .cam | Embedded JPEG preview | 1280 × 960 | Casio #4141 | Pass |
| .x3f | Embedded JPEG preview | 2640 × 1760 | Sigma #1116 | Pass |

## Additional checks

- A previously reported PNG stored with a .jpg filename rendered all 40,000 pixels correctly. Its SHA-256 hash was unchanged.
- Tests covered malformed headers, sizes over the limit, broken frame indices, PNG CRCs, missing composite images, incomplete archives and external SVG links.
- A separate source build passed the generated corpus. All 27 camera originals retained their SHA-256 hashes.
- The optional Open with registration matched all 100 extensions in isolated registry keys. Install, repair, launch and uninstall passed. The ZIP contained the expected 27 files and passed with only Windows system folders on PATH.

## Limits observed

The tested CAM and X3F files use embedded JPEG previews. The GPR and ARRI RAW samples did not decode and are excluded from the supported list. SVG renders a static image. The viewer shows the first TIFF page and the first MPO picture. Lottie and TGS playback requires self-contained vector artwork. See [format details](README.md#pictures-and-animation) and [test instructions](tests/README.md).

## Files tested in 1.2.0

| Artifact | SHA-256 |
| --- | --- |
| ImageViewer-1.2.0-Setup-x64.exe | `4F01BC24341EF5E97455EB24A77397B8A0FDE7536B8882CFC5C1EFE695908FEE` |
| ImageViewer-1.2.0-win-x64.zip | `698D7624DA6B6426BF9DD49A518D5F862572EEBEE8501780E6361A4F990100D9` |
| ImageViewer.update | `B9591CA7AE94ADFEDF8C4A9DF794E1B200949B5C8919B9047C5373FCD50B556F` |
| ImageViewer-1.2.0.ivupdate | `D77AEBD3A72D66734A7919D716B8BDE12B0B2A94EA7B401EC222C7204C15099B` |
| dist/ImageViewer.exe | `8D89A4AC010A99B1DDDABBC9479328F83A8F79D0F80E2A13FC95DD9548BCF24D` |
| dist/codecs/ViewerFormats.dll | `99DB5FA3A61F7D83542EB20F6B006F325036E3000700C75D3ED2AB5234EEDDC3` |
