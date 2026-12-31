# Testing Image Viewer

Run these commands from the project root in PowerShell 7 on Windows 11 x64. Test builds use Python 3.12 and install Pillow 13.0.0 inside **.build/packages**.

| Command | What runs |
| --- | --- |
| **.\build.ps1 -Test** | Codec, pixel, folder, native window, animation, update logic, Settings, Delete dialog behavior and clipboard tests for the generated samples |
| **.\build.ps1 -CameraTest** | All of the above plus hash-verified camera files and rendering in the viewer |
| **.\build.ps1 -Setup -CameraTest** | Full tests, portable ZIP validation, installer, repair, launch, associations and removal |
| **.\build.ps1 -SignUpdate -CameraTest** | All package tests plus update signing, tamper rejection and the real setup handoff in a disposable folder |
| **.\build.ps1 -Benchmark** | Regular tests, 30 timed launches, a 60-second idle measurement and a directory stress test |

## Coverage

[The format list](../src/formats.hpp) supplies every test extension. The main checks open the files through the production decoder. A second pass runs the app with its real workers, playback timer, controls and off-screen Windows drawing surface. The copy tests use a private in-memory clipboard to preserve the user's clipboard. The Delete tests simulate the shell action.

- **format_fixtures.py** creates quadrants, monochrome pictures, transparency, timed frames, compositing patches and malformed inputs. **encode_jxr.cpp** uses Windows Imaging Component to encode the JPEG XR variants.
- **formats.cpp** verifies dimensions, file identification, colors, fit, crops, frame order, durations, loop boundaries and recovery. Every registered extension has a malformed-file test. Animation cases include an embedded JPEG thumbnail, APNG disposal, a separate PNG poster and 3840 × 2160 APNG and WebP.
- **integration.cpp** browses every generated extension, renders each camera sample on the optional run and tests Play, Pause, Resume and reduced motion. **clipboard.cpp** compares each copied animation frame to the one on screen.
- **camera-samples.json** identifies 27 CC0 originals from [raw.pixls.us](https://raw.pixls.us/). **cameras.py** caches about 350 MiB under **.build/camera-originals** and verifies SHA-256 before and after testing. The extension, original dimensions and preview status must match the manifest. The generated DNG test runs without this download.
- **portable.ps1** extracts the ZIP and reruns the decoder tests with only system directories on PATH. **installer.ps1** compares every installed runtime file against the build, reruns the decoder checks with the installed readers and tests file associations in an isolated registry location. If an existing installation is detected, the test preserves it and exercises only the isolated package.

## Update checks

The installer test uses an isolated registry tree. It checks the default Explorer integration for every extension, verifies both command paths and simulates a missing development executable. It also checks that uninstall removes the registered commands. The native dialog test intercepts Windows Settings launches to verify the per-user deep link and the portable fallback without changing default apps.

- **.\build.ps1 -Test** includes version ordering, malformed input, the public update channel, cancellation, Settings entry points and native dialog rendering. The Settings test covers 96, 120, 144 and 192 DPI, contrast colors, focus, keyboard input, failure states and dismissal. Opening Settings starts no network request.
- **.\build.ps1 -Setup -Test** adds installed and portable upgrades. Both tests use **tests/reference/ImageViewer-1.1.0-win-x64.zip** as the previous version in disposable folders. The isolated setup waits for the old test process to exit, restarts a hidden viewer, verifies shell preferences and removes the test installation.
- With a signed build, **.\.build\updates.exe --signed** verifies the manifest and offline bundle. It tries changing each metadata byte and modifying, truncating and extending the payload. **.\.build\updates.exe --snapshot** serves the signed setup from a local test source to exercise a newer and an equal version. These commands do not publish a release.
- **.\build.ps1 -SignUpdate -Test** also exercises the handoff to the actual installer in a temporary portable copy. The probe uses the production validation and launch path with setup UI and final relaunch suppressed. It verifies every installed file after setup replaces the running test executable.
- **.\.build\updates.exe --live** checks the public update manifest over anonymous HTTPS. **--live-download** downloads and verifies the published version using a simulated older client, without executing the installer. Both are opt-in checks.
- **.\.build\native-dialog.exe --signed --live** exercises the actual Settings worker, signed file check, offer dismissal and online button. Omit **--live** to run without a network request.

## Repeating individual checks

For a read-only navigation check, pass one picture and the expected number of supported files in its folder. For example, after a test build, run this in PowerShell.

~~~powershell
.\.build\integration.exe browse "$PWD\.build\fixtures\standard\Photo3.jpg" 6
~~~

The off-screen viewer opens the chosen file and traverses the whole folder in both directions. It checks image data, the current filename, the position and the Previous and Next buttons. It prints counts without logging filenames. This mode expects every picture to be readable. It never copies or deletes them.

The standard tests also generate a folder with a Unicode name whose full path exceeds 260 characters. They check long directory searches, plain and extended paths, relative components, short aliases when available, arrow keys, animated images and copying the full file path to a private clipboard.

After a full build, use **.\.build\formats.exe --cameras** or **.\.build\integration.exe cameras**. Without the optional camera files, use **.\.build\formats.exe**. Run **.\.build\integration.exe clipboard** for copy behavior. The browser uses the generated **.build/fixtures/formats** directory. If modifying the registry, keep the fixture generator, reference files and camera manifest in sync.

## Regenerating the four binary references

The tiny files in [reference](reference) contain generated color blocks. They keep the standard tests independent of additional encoders. The viewer ships with readers only. The following is optional and is needed only to recreate those files.

After **.\build.ps1 -Test**, run the following in the project root with 64-bit Python 3.12. The build has already unpacked **cjxl.exe** from libjxl 0.13.0.

~~~powershell
$wheel = '.build\pillow_heif-1.9.0-cp312-cp312-win_amd64.whl'
$url = 'https://files.pythonhosted.org/packages/29/2b/fbe5feca1819436ee8bba7ab5cc3418e391150ac730c00d4dc02fd3e49e6/pillow_heif-1.9.0-cp312-cp312-win_amd64.whl'
curl.exe -fsSL --proto '=https' --proto-redir '=https' -o $wheel $url
if ($LASTEXITCODE -or (Get-FileHash $wheel).Hash -ne 'a5386db4c006163f8b8b1196de9ff0ee7665745cd2c4e195ae23b5b003513f5d') {
    throw 'Unexpected HEIF encoder package'
}
python -m zipfile -e $wheel .build/heif-bundle
python tests/references.py
.\build.ps1 -Test
~~~
