# Image Viewer

**[Download ImageViewer-Setup.exe](https://github.com/OsamaRadwan/image-viewer/releases/latest/download/ImageViewer-Setup.exe)** · [Download page](https://osamaradwan.github.io/image-viewer/) · [Release notes and portable ZIP](https://github.com/OsamaRadwan/image-viewer/releases/latest)

Image Viewer runs on Windows 11 x64. Choose the setup file or the portable version. Both work offline without a .NET runtime or a background service.

## Install

Run **ImageViewer-Setup.exe**. It installs for your Windows account in **%LOCALAPPDATA%\Programs\Image Viewer** by default. You can select a different folder. The default location needs no administrator privileges.

Starting with setup 1.2.2, leave **Add Open in Image Viewer for all 100 supported file types** checked. Right-click a supported picture in File Explorer and choose **Show more options → Open in Image Viewer**. This works across all registered types, even if another app opens them on double-click. Setup also adds the viewer to **Open with**. The Start menu shortcut is selected by default and the desktop shortcut is optional.

To change double-click behavior, select **Choose double-click defaults in Windows Settings** when setup finishes, or open **Settings → Default apps** in Image Viewer. [Windows controls default app choices](https://learn.microsoft.com/en-us/windows/apps/develop/windows-integration/default-apps-platform) and may ask you to select individual extensions. If you previously picked a development copy that has since been deleted, setup repairs that missing launch path for the same viewer.

Run setup again to repair the installation. To remove it, go to **Settings → Apps → Installed apps → Image Viewer → Uninstall**. The uninstaller leaves pictures and your delete confirmation preference alone. Windows may show an unknown publisher because setup has no Authenticode certificate. The viewer checks a separate signature for in-app updates.

## Portable version

Extract the portable Windows ZIP, then run **ImageViewer.exe**. Keep the **codecs** folder and **ThirdPartyNotices.txt** beside the executable. The extra image readers load when you open a format that needs them. You can also run **dist\ImageViewer.exe** after a build. Use setup to register the File Explorer commands.

## Update Image Viewer

Versions 1.2.1 and later check for updates over HTTPS without Git or a GitHub account. If you have 1.1.0 or earlier, run the new setup once, or extract the new portable ZIP.

1. Open **Settings** from the empty window or **More → Settings** while viewing a picture. **Ctrl+,** works in either view. Your installed version appears under Image Viewer.
2. Select **Update app** to check for a newer version. The viewer contacts GitHub only when you ask. It sends no picture data or local file paths.
3. When a newer version appears, close any other viewer windows and choose **Install and restart**. **Not now** dismisses the offer. You can cancel a check or download. The viewer stays open if it cannot verify or start the installer.

For an offline update, choose **From file…** and select a signed **.ivupdate** file supplied with a newer release. You can use this option without Git or a GitHub sign-in. Only a newer signed package can install. Setup updates the current folder and restarts Image Viewer. Portable copies stay portable and need a writable folder.

## Viewing

| Action | Mouse or keyboard |
| --- | --- |
| Open | Drop a picture, click Open or press Ctrl+O |
| Browse the current folder | Previous and Next or Left and Right |
| Zoom around a detail | Scroll over it. Ctrl+Plus and Ctrl+Minus zoom around the center |
| Fit without enlarging | Fit or Ctrl+0 |
| One image pixel per screen pixel | 100% or Ctrl+1 |
| Toggle Fit and 100% | Double-click a detail |
| Pan | Drag or use Shift and the arrow keys |
| Full screen | F11. Move the pointer or press Tab to reveal the toolbar |
| Rotate clockwise for this visit | More → Rotate view or Ctrl+R |
| File details | More → File details or Ctrl+I |
| Transparency | More → Solid background or Checkerboard background |
| Select the current picture in Explorer | More → Show in folder |
| Animation | Play and Pause, or Space with focus on the picture |
| Copy the picture | Copy button or Ctrl+C |
| Delete the current picture | Delete button or Delete key. Enter confirms and Esc cancels |
| Settings and app updates | Settings on the empty window, More → Settings or Ctrl+, |
| Help | More → Shortcuts or F1 |
| Move between controls | Tab and Shift+Tab, then Enter. The menu also accepts Up and Down |
| Close the menu, leave full screen or close the viewer | Esc |

The file list is a snapshot of the current folder, sorted by natural filename order. Reopen a picture to refresh the list after external folder changes. A damaged file stays in sequence. The viewer reads local disk files and skips network paths and offline placeholders.

Version 1.2.3 can open and browse local pictures whose paths exceed 259 characters, including pictures in deeply nested folders. It works with the Windows long-path setting turned off. If File Explorer supplies a short filename, the viewer matches it to the full name so the picture appears once at the correct position.

**Copy** places the entire picture on the Windows clipboard at its original resolution, including the current rotation. Zoom and pan do not crop the copy. For animation, the viewer captures the displayed frame. Apps that accept PNG can keep transparent areas. Wait for the checkmark or **Copied**, then press **Ctrl+V** in the destination app.

When the view has no temporary rotation and the local file is still available, you can also paste the original file into File Explorer. This keeps its name, metadata and any animation. After a temporary rotation, the clipboard contains only the rotated image. The viewer prepares large pictures in the background and leaves a newer clipboard item alone if you copy something else first.

**Delete confirmation** opens from the toolbar or the Delete key. The popup uses the viewer’s dark theme and shows a thumbnail, filename and folder. It uses the current view rotation and reads no additional image data from disk. Hover over a shortened name or folder to see the full text. **Confirm Delete** starts focused, so pressing Enter confirms. Esc, Cancel and the window close button dismiss the prompt.

**Don't show this again** is unchecked by default. Check it and confirm a successful move to skip future prompts for this Windows user, including after reopening the app. To turn prompts back on, open a picture and select **More → Restore delete prompt**. That action is available while prompts are off. The viewer stores a single preference named **SkipDeleteConfirmation** under **HKEY_CURRENT_USER\Software\ImageViewer.Native**. It saves no filenames in this preference.

**Delete is the only action that moves an original.** Holding Delete does not approve repeated actions. The viewer rechecks the file identity, modification time and size, then requests recycling from the Windows shell. It has no permanent-delete fallback. Restore the item from the Windows Recycle Bin if needed. The viewer advances to the next entry, goes back one if the final entry was removed, or shows Open image when the folder is empty. Delete stays disabled until the selection is known and is unavailable for missing files.

## Pictures and animation

The viewer recognizes [100 tested filename extensions](FORMAT_TESTS.md). The Open dialog, folder navigation and optional Explorer registrations use [the same list](src/formats.hpp). The installer and portable ZIP include readers for HEIC, AVIF and JPEG XL. A PNG downloaded with a **.jpg** name opens as PNG without being renamed or rewritten. **Ctrl+I** shows the detected format.

| Content | Supported extensions |
| --- | --- |
| Photos and web images | jpg, jpeg, jpe, jfif, jif, jfi, png, apng, gif, webp, mng, jng, mjpeg, mjpg, mpo |
| AVIF, HEIF and JPEG XL | avif, avifs, heic, heif, hif, heics, heifs, jxl |
| TIFF, JPEG XR and JPEG 2000 | tif, tiff, jxr, wdp, hdp, jp2, j2k, j2c, jpc |
| Bitmaps, icons and cursors | bmp, dib, ico, cur, ani, icns |
| Vector drawings and animations | svg, svgz, lot, lottie, tgs |
| Artwork and textures | psd, psb, xcf, kra, ora, dds, tga, targa, qoi |
| Floating-point and high dynamic range | exr, hdr, rgbe, pfm |
| Portable maps | pbm, pgm, ppm, pnm, pam |
| Other rasters | pcx, xbm, xpm, sgi, rgb, rgba, bw, ras, sun, ff, farbfeld |
| Camera RAW | dng, 3fr, arw, cr2, cr3, crw, dcr, erf, fff, iiq, kdc, mdc, mos, mrw, nef, nrw, orf, ori, pef, raf, raw, rw2, rwl, sr2, srf, srw |
| Embedded JPEG previews | cam, x3f |

**Play and Pause** work with GIF, animated WebP, APNG (including animated .png), AVIF and HEIF image sequences, animated JPEG XL, ANI, simple MNG, Motion JPEG, Lottie and Telegram stickers. Press **Space** while the picture has focus. Playback pauses on minimize and starts paused when Windows reduces motion. A copied animation frame keeps its current rotation.

**What the viewer displays**

- TIFF and MPO show the first picture. HEIF collections show the primary image. Timed sequences play. Raw concatenated Motion JPEG frames use 25 fps. Separate video and audio files are outside this viewer.
- Photoshop files use their composite. Krita and OpenRaster use the saved merged PNG. The XCF reader combines supported 8-bit layers. Complex layer effects, masks and editing features can differ from the source editor. ICNS needs a PNG representation.
- SVG and SVGZ render a static image. The viewer rejects external image references and DTDs. Lottie and TGS support self-contained vector animations. The reader uses the selected or first animation from dotLottie packages. Scripts, external assets and expressions are disabled. You can open Lottie JSON directly via **All files** without registering general JSON files as pictures.
- RAW support depends on the camera and compression. **Embedded JPEG preview** in File details means the file supplied a preview, whose dimensions may be smaller than the sensor image. GoPro GPR and ARRI RAW are unsupported. OpenEXR supports ordinary single-part images. The display and clipboard use 8 bits per color channel.

## Size and resource limits

- Fit uses reduced pixel data. Zoom requests detail asynchronously. For large photos the viewer requests a region around the visible area. If you move the source externally, the already decoded view remains available, but higher detail may require reopening it.
- A single reduced JPEG neighbor can be held in memory after a short pause. There is no on-disk thumbnail cache, catalog or viewer history. The Windows file picker is opened with the do-not-add-to-recent flag.
- The file size ceiling is 128 MiB. JPEG is limited to 200 megapixels, other stills to 64 megapixels and each dimension to 100,000 pixels. Animations allow up to 96 MiB and 12 megapixels per canvas, including 3840 × 2160. Individual readers can apply lower memory and format limits. SVG and Lottie documents are capped at 16 MiB.
- See [Validation](VALIDATION.md) for test coverage, measured results and remaining acceptance checks.

<details>
<summary>Developer instructions for building and publishing</summary>

## Build

From this folder in PowerShell 7 on Windows 11 x64, run the following commands as needed.

~~~powershell
.\build.ps1
.\build.ps1 -Setup
.\build.ps1 -Setup -Test
.\build.ps1 -Setup -CameraTest
.\build.ps1 -Test
.\build.ps1 -Benchmark
~~~

The first build downloads hash-pinned versions of [w64devkit](https://github.com/skeeto/w64devkit/releases/tag/v2.12.0), [libwebp](https://developers.google.com/speed/webp/download), [Little CMS](https://github.com/mm2/Little-CMS/releases/tag/lcms2.20) and [the additional reader libraries](installer/codecs.ps1) into **.build**. Allow several GiB of free space for a full build and test run. Use **-UsePath** with a compatible MinGW-w64 compiler, GNU make, windres, gendef and dlltool. Use **-Rebuild** to force compilation. Close a running copy before replacing an existing build.

**-Setup** creates the offline installer and a verified portable ZIP in the project root. The first run verifies and extracts [Inno Setup 6.7.4](https://github.com/jrsoftware/issrc/releases/tag/is-6_7_4) in portable mode under **.build**. If **dist** is current, you can also run **.\installer\build-setup.ps1** and **.\installer\build-portable.ps1** directly.

**-CameraTest** includes **-Test** plus 27 hash-verified camera originals from [raw.pixls.us](https://raw.pixls.us/). These use about 350 MiB of local cache. The build excludes the originals from the installer and ZIP. See [test instructions](tests/README.md) and [validation results](VALIDATION.md).

**-Setup -Test** also tests installation, repair, launch and removal in disposable project folders. A test build redirects shortcut and file association destinations to private locations. The real package test temporarily creates an Installed apps entry with shortcuts and associations disabled. It skips that step if Image Viewer is already installed.

**-Test** also needs Python 3.12 with pip. It installs the pinned Pillow test dependency locally in **.build**, generates synthetic fixtures, runs codec and application tests, and checks the SHA-256 hashes of the originals. **-Benchmark** includes those checks plus launch, idle and directory tests. It uses local NTFS hard links to simulate a large directory. The benchmark runs for several minutes. It does not reboot the machine, change settings or automate a user's open window.

The native dialog tests run as part of **-Test**. To repeat them separately, run **make.exe test-native-dialog** with the toolchain on your PATH as shown below. They verify focus, keyboard navigation, confirmation and update states, and save off-screen renders under **.build**.

The optional shell test is deliberately separate. After a test build, run the following in a PowerShell session from the project directory to move one newly generated, disposable PNG copy into the Recycle Bin. No personal photos are used.

~~~powershell
$env:Path = "$PWD\.build\w64devkit\bin;$env:Path"
make.exe test-recycle
~~~

## Publishing an update

Change the numeric and text versions in **assets/viewer.rc** together. On the signing machine, run **.\build.ps1 -SignUpdate -CameraTest** from PowerShell 7. This includes setup, the portable ZIP, a signed **ImageViewer.update** manifest and a self-contained **.ivupdate** file. A regular **-Setup** build does not sign or publish an update.

For the online channel, commit **ImageViewer.update** and its exact **ImageViewer-VERSION-Setup-x64.exe** together on **main**. The setup file is normally ignored, so add the chosen installer explicitly with **git add -f**. Keep the manifest's LF bytes intact. If you rebuild the installer, sign the new output again before release. Attach the very same executable as **ImageViewer-Setup.exe** to the GitHub release, together with the portable ZIP and the **.ivupdate** file. Update the version, hashes and sizes under **docs** for the download page.

The viewer verifies the ECDSA P-256 signature with the public key in **assets/update_key.h**, checks the installer length and SHA-256 digest, and checks the embedded product version. It fetches the versioned setup over HTTPS and checks that its bytes match the signed manifest before launch. One verified installer can remain in **%TEMP%\ImageViewer.Native.Updates** until the next update or Windows temporary-file cleanup.

The non-exportable signing key **ImageViewer.Native.Update.P256.v1** belongs to the Windows account that initialized it in Microsoft Software Key Storage Provider. Only the public key is in the source tree. If the private key is lost, existing copies need a manual installation to trust a replacement key.

</details>

## Source

- **src/main.cpp** handles window events, file opening, selection, zoom and playback.
- **src/ui.cpp** draws the interface and lays out accessible native controls.
- **src/settings.cpp** provides Settings and handles update choices. **src/update.cpp** verifies signed updates and starts setup. **src/update_http.cpp** uses Windows HTTPS support to read the public update channel.
- **src/clipboard.cpp** prepares full-size bitmaps, transparent PNGs and file references for Windows clipboard consumers.
- **src/decode.cpp** decodes stills and animations and applies embedded profiles.
- **src/paths.cpp** resolves short filenames and prepares extended paths for Windows file access.
- **src/containers.cpp** handles frame tables, icons and merged previews. **src/codecs** builds the on-demand image readers.
- **src/view.cpp** handles orientation, physical pixels, interpolation and transparency.
- **src/workers.cpp** and **src/prefetch.cpp** manage asynchronous requests and the one-neighbor limit.
- **src/delete_dialog.cpp** displays the confirmation using the viewer’s shared drawing helpers in **src/style.hpp**. **src/delete_action.cpp** handles preferences and selection changes. **src/recycle.cpp** contains the shell operation.
- **assets** contains the app manifest, version metadata, notices and the icon. The checked-in icon can be regenerated with Python using **assets/icon.py**.
- **installer** contains the Inno Setup definition and packaging script.
- **tests** contains the fixture generator, tests and measurement tools.
