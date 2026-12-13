# Image Viewer 1.0.6

Image Viewer runs on Windows 11 x64. Choose the setup file or the portable version. Both work offline without a .NET runtime or a background service.

## Install

Run **ImageViewer-1.0.6-Setup-x64.exe**. It installs for your Windows account in **%LOCALAPPDATA%\Programs\Image Viewer** by default. You can select a different folder. The default location needs no administrator privileges.

Setup offers a Start menu shortcut, an optional desktop shortcut and **Open with** integration. The Start menu and **Open with** options are selected by default. Your existing photo defaults stay unchanged. To choose Image Viewer as your default later, use **Settings → Apps → Default apps**.

Run setup again to repair the installation. To remove it, go to **Settings → Apps → Installed apps → Image Viewer → Uninstall**. The uninstaller leaves pictures and your delete confirmation preference alone. This local build is unsigned.

## Portable version

Run **dist\ImageViewer.exe** or drop a picture on the executable. Keep **ThirdPartyNotices.txt** beside the executable when copying it. You can also extract the two files from **ImageViewer-1.0.6-win-x64.zip**. To open a photo from Explorer, choose **Open with** and browse to the executable.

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
| Help | More → Shortcuts or F1 |
| Move between controls | Tab and Shift+Tab, then Enter. The menu also accepts Up and Down |
| Close the menu, leave full screen or close the viewer | Esc |

The file list is a snapshot of the current folder, sorted by natural filename order. Reopen a picture to refresh the list after external folder changes. A damaged file stays in sequence. The viewer reads local disk files and skips network paths and offline placeholders.

**Copy** places the entire picture on the Windows clipboard at its original resolution, including the current rotation. Zoom and pan do not crop the copy. For animation, the viewer captures the displayed frame. Apps that accept PNG can keep transparent areas. Wait for the checkmark or **Copied**, then press **Ctrl+V** in the destination app.

When the view has no temporary rotation and the local file is still available, you can also paste the original file into File Explorer. This keeps its name, metadata and any animation. After a temporary rotation, the clipboard contains only the rotated image. The viewer prepares large pictures in the background and leaves a newer clipboard item alone if you copy something else first.

**Delete confirmation** opens from the toolbar or the Delete key. The popup uses the viewer’s dark theme and shows a thumbnail, filename and folder. It uses the current view rotation and reads no additional image data from disk. Hover over a shortened name or folder to see the full text. **Confirm Delete** starts focused, so pressing Enter confirms. Esc, Cancel and the window close button dismiss the prompt.

**Don't show this again** is unchecked by default. Check it and confirm a successful move to skip future prompts for this Windows user, including after reopening the app. To turn prompts back on, open a picture and select **More → Restore delete prompt**. That action is available while prompts are off. The viewer stores a single preference named **SkipDeleteConfirmation** under **HKEY_CURRENT_USER\Software\ImageViewer.Native**. It saves no filenames in this preference.

**Delete is the only action that moves an original.** Holding Delete does not approve repeated actions. The viewer rechecks the file identity, modification time and size, then requests recycling from the Windows shell. It has no permanent-delete fallback. Restore the item from the Windows Recycle Bin if needed. The viewer advances to the next entry, goes back one if the final entry was removed, or shows Open image when the folder is empty. Delete stays disabled until the selection is known and is unavailable for missing files.

## Formats and limits

- JPEG, PNG, BMP, GIF and WebP are supported locally. GIF and animated WebP support loop counts, frame delays, pause on minimize and Windows reduced motion.
- The viewer checks the contents of files with supported picture extensions. A PNG downloaded as **.jpg** opens directly, and **File details** shows PNG. The filename and file contents stay unchanged.
- HEIC, HEIF and AVIF use a compatible installed Windows codec. The app reports when it cannot decode them. TIFF, SVG and camera RAW are outside this version.
- Fit uses reduced pixel data. Zoom requests detail asynchronously. For large photos the viewer requests a region around the visible area. If you move the source externally, the already decoded view remains available, but higher detail may require reopening it.
- A single reduced JPEG neighbor can be held in memory after a short pause. There is no on-disk thumbnail cache, catalog or viewer history. The Windows file picker is opened with the do-not-add-to-recent flag.
- Encoded input is limited to 128 MiB. JPEG dimensions are capped at 200 megapixels, other still images at 64 megapixels and each dimension at 100,000 pixels. GIF and animated WebP are limited to 48 MiB of encoded data and 6 megapixels per canvas. Large or invalid files report an error in the viewer.
- This is an unsigned local build. See [Validation](VALIDATION.md) for the test hardware, measured results and remaining acceptance checks.

## Build

From this folder in PowerShell 7 on Windows 11 x64, run the following commands as needed.

~~~powershell
.\build.ps1
.\build.ps1 -Setup
.\build.ps1 -Setup -Test
.\build.ps1 -Test
.\build.ps1 -Benchmark
~~~

The first build downloads hash-pinned versions of [w64devkit](https://github.com/skeeto/w64devkit/releases/tag/v2.12.0), [libwebp](https://developers.google.com/speed/webp/download) and [Little CMS](https://github.com/mm2/Little-CMS/releases/tag/lcms2.20) into **.build**. Allow about 1 GiB for temporary compiler files. Use **-UsePath** with an existing compatible MinGW-w64 compiler, GNU make and windres. Use **-Rebuild** to force compilation. Close a running copy before replacing an existing build.

**-Setup** creates a single offline installer in the project root. The first run verifies and extracts [Inno Setup 6.7.4](https://github.com/jrsoftware/issrc/releases/tag/is-6_7_4) in portable mode under **.build**. The package contains the viewer, third-party notices and uninstall support. If **dist** is already current, run **.\installer\build-setup.ps1** to package it directly.

**-Setup -Test** also tests installation, repair, launch and removal in disposable project folders. A test build redirects shortcut and file association destinations to private locations. The real package test temporarily creates an Installed apps entry with shortcuts and associations disabled. It skips that step if Image Viewer is already installed.

**-Test** also needs Python 3.12 with pip. It installs the pinned Pillow test dependency locally in **.build**, generates synthetic fixtures, runs codec and application tests, and checks the SHA-256 hashes of the originals. **-Benchmark** includes those checks plus launch, idle and directory tests. It uses local NTFS hard links to simulate a large directory. The benchmark runs for several minutes. It does not reboot the machine, change settings or automate a user's open window.

To check the native popup after a test build, run **make.exe test-native-dialog** with the toolchain on your PATH as shown below. The check uses the real dialog off screen with a synthetic image. It verifies focus, Enter, Esc, the action buttons and checkbox behavior, then saves sample renders under **.build** at three display scales.

The optional shell test is deliberately separate. After a test build, run the following in a PowerShell session from the project directory to move one newly generated, disposable PNG copy into the Recycle Bin. No personal photos are used.

~~~powershell
$env:Path = "$PWD\.build\w64devkit\bin;$env:Path"
make.exe test-recycle
~~~

## Source

- **src/main.cpp** handles window events, file opening, selection, zoom and playback.
- **src/ui.cpp** draws the interface and lays out accessible native controls.
- **src/clipboard.cpp** prepares full-size bitmaps, transparent PNGs and file references for Windows clipboard consumers.
- **src/decode.cpp** decodes stills and animations and applies embedded profiles.
- **src/view.cpp** handles orientation, physical pixels, interpolation and transparency.
- **src/workers.cpp** and **src/prefetch.cpp** manage asynchronous requests and the one-neighbor limit.
- **src/delete_dialog.cpp** displays the confirmation using the viewer’s shared drawing helpers in **src/style.hpp**. **src/delete_action.cpp** handles preferences and selection changes. **src/recycle.cpp** contains the shell operation.
- **assets** contains the app manifest, version metadata, notices and the icon. The checked-in icon can be regenerated with Python using **assets/icon.py**.
- **installer** contains the Inno Setup definition and packaging script.
- **tests** contains the fixture generator, tests and measurement tools.
