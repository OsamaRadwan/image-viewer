# Image Viewer validation

See the [individual extension and playback results](FORMAT_TESTS.md) for coverage and limitations. See [reproduction instructions](tests/README.md) for commands and sample sources.

## Version 1.2.3 Windows release

Tested on Windows 11 x64, 31 December 2026, with the system long-path setting disabled. The setup SHA-256 is **c0bd039d63e9c136415fc5fc8691f0edb8cebf75e9f00745b5ba6682fab4b69c**.

- A read-only test reproduced the previous failure on a folder of 14 PNG files with 268-character paths. Version 1.2.2 rendered none of the 27 forward and backward visits. Its folder list counted the selected short filename as a fifteenth entry.
- Version 1.2.3 opened each of those 14 files by full name, Windows short name and extended path. Each form produced the same starting position and all 378 visits per form rendered. A separate folder with 523 images passed all 1,045 forward and backward visits. The tests verified that the original 537 file names, modification times, sizes and hashes were unchanged.
- Additional navigation checks passed at exactly 259, 260 and 261 characters, with a gallery of 73 formats over 1,200 characters deep and at 5,096 characters. The automated suite also covered Unicode directories, arrow keys, animation, copying and invalid paths.
- The codec, app, update, native dialog, clipboard, ZIP and setup suites passed. The generated samples covered 73 extensions and malformed input covered all 100. The separate set of 27 external camera samples was unavailable for this run.
- Setup repaired a missing development launch path. Windows reported the installed viewer as the effective handler for JPG, JPEG and PNG. The registered picture command launched the installed executable for each extension and for a 268-character path. Windows also showed its app chooser during a default-open test. The tests did not confirm a choice for the user.
- All 27 files in the portable ZIP matched the installed build. The pinned public key verified the update manifest and rejected a modified copy. The offline update contained that manifest and the exact installer linked from the download page.

## Version 1.2.2 Windows release

Tested on Windows 11 x64, 25 December 2026. ImageViewer-Setup.exe has SHA-256 **1bc979a44c6894387cf24db247dcd5a499e95bf7aab5627637975cec44138492**.

- The isolated installer registered all 100 extensions with Open with, SupportedTypes, Default apps and the Explorer command. Tests verified the default selection, opt-out, preservation of an existing working handler, repair of a missing development path, installed upgrades and uninstall cleanup.
- The portable and installed file tests covered all 100 extensions. The camera test verified 27 original checksums. A separate check launched the executable from the registered command with JPEG, PNG, HEIC and animated JPEG XL files.
- Settings tests covered keyboard navigation and layout at 96, 120, 144 and 192 DPI. The tests intercepted the Windows Settings URI to check both the app page and fallback. They did not automate the Windows default picker or change file defaults.
- The pinned public key verified the update manifest and rejected a modified copy. The offline update contained that manifest followed by the exact setup file. All 27 files in the portable ZIP matched the tested build.

## Version 1.2.1 public Windows setup

- **ImageViewer-Setup.exe** is the standalone Windows 11 x64 installer. The versioned installer used by the updater contains identical bytes. SHA-256 is **18fbf5caf3ee16599152aaab4282f7bd6cb0c0da211f688693a7c6975283602b**.
- The public updater uses WinHTTP over HTTPS. It requires no sign-in or installed Git client. Its anonymous download of the historical 1.1.0 setup matched all 10,389,335 bytes. Tests also checked cancellation, rejection of oversized responses, the signed offline package and version ordering.
- The [format report](FORMAT_TESTS.md) records the earlier 1.2.0 decoder and playback tests. This patch changes the updater and distribution, with no changes to the image readers.

## Version 1.2.0 updates

- The empty window and More menu expose Settings. Ctrl+, opens the native dialog. Tests covered focus, Enter, Esc, cancellation, error recovery, the installed version, four display scales and high-contrast colors.
- The native **Update app** button read the private GitHub repository and correctly reported no newer version. A separate transfer matched all 10,389,335 bytes of the historical 1.1.0 setup. The old installer was never accepted as a signed update.
- A temporary local Git repository simulated a newer 1.2.0 release. Tests compared numeric versions and verified that three-part and four-part versions retain their exact installer filenames. They staged the signed installer, blocked same-version installs and downgrades, changed each manifest byte in turn, and tried a changed, truncated and extended installer. Invalid updates never launched.
- The native dialog opened the signed offline package and dismissed the offer for a simulated older copy. A separate disposable viewer exercised the real setup launch from the signed Git offer. The test suppressed setup UI and the final relaunch for that step.
- The portable 1.1.0 upgrade retained a separate test file and left installed-app registration unchanged. The isolated installed upgrade waited for its old viewer to close and restarted one hidden viewer. The shortcut choices and all 100 optional file associations survived the update. All 27 delivered files matched the build.
- The full decoder run passed 100 extensions, 15 playback cases and malformed-input checks. All 27 camera originals rendered. Navigation, copy, delete and animation integration tests passed. The 288 fixture hashes and the camera hashes were unchanged.
- The build, extracted ZIP and both installed test configurations matched the [format report](FORMAT_TESTS.md) for all 100 detected formats and dimensions. The test registrations were removed after the run. Independent verification using Node's crypto library confirmed the signature, the installer digest and the offline package contents.
- Canceling an online check after 180 ms returned 23 ms later and removed its temporary clone. During a separate 60-second idle test with a picture open, the viewer recorded 0 ms CPU and zero read operations.

Navigation timing varied across two 30-trial runs. With the installer suite active, immediate navigation measured 151.02 ms at p95 and mixed navigation with 350 ms dwell measured 78.88 ms. After the package suite finished, these measured 95.67 ms and 123.01 ms respectively. Neither run consistently met the original 100 ms target for both patterns.

Only the live read checks contacted the private repository. Testing did not publish an update. The first upgrade from a version before 1.2.0 requires the standalone setup or the portable ZIP.

## Version 1.1.0 images and playback

- All 100 registered filename extensions passed decoding and rendering checks. The suite used 73 generated cases and 27 hash-verified camera originals. Of those originals, 25 used RAW development and two used embedded JPEG previews. The generated DNG tested RAW colors with known source values.
- Playback tests covered 15 cases with nine successive frames each, checking timing, colors, loop boundaries and replay. APNG tests covered both the default image and a separate poster, transparent replacement, source-over blending and both disposal modes. 3840 × 2160 APNG and WebP passed final-frame and restart checks.
- An off-screen Windows viewer window exercised folder browsing, rendering, reduced motion, Play, Pause and Resume. A private clipboard verified the frame selected by Ctrl+C. Delete confirmation, suppression, cancellation and reset passed. The separate native popup test passed six cases at 96, 144 and 192 DPI.
- The supplied picture with a .jpg filename and PNG content matched all 40,000 independently decoded pixels. Its hash was unchanged. The project and packages exclude personal pictures and the downloaded camera files.
- A clean source build passed the generated cases. A test for each of the 100 extensions rejected an incomplete file after a running animation. Additional checks covered invalid checksums, broken archives, malformed frame tables, oversized canvases and blocked external SVG links.

## Version 1.1.0 measurements

The full benchmark ran during a separate clean compilation. Measurements end at the off-screen Windows rendering surface. They do not measure physical display latency.

| Check | Local result |
| --- | ---: |
| 30 warm launches, median and p95 | 70.78 ms and 88.52 ms |
| Idle CPU and reads over 60 seconds | 0 ms and 0 reads |
| Immediate navigation p95 | 240.69 ms |
| Mixed navigation with 350 ms dwell, p95 | 92.65 ms |
| Zoom and pan p95 | 29.70 ms and 25.39 ms |
| 10,000 entries, first picture and completed sort | 80.04 ms and 127.37 ms |
| Private memory growth after 1,000 pictures | 0.33 MiB |

During the full run, immediate navigation exceeded the 100 ms target. After compilation finished, a second set of 30 trials measured **45.43 ms** for immediate navigation and **91.92 ms** with 350 ms between actions at p95. Zoom and pan measured 6.45 ms and 6.72 ms. These are local results. The original hardware, cold-start and accessibility acceptance checks remain separate.

The installer and portable ZIP both passed the full 100-extension suite with their packaged readers. The ZIP was checked with only the Windows system directories on PATH. The installer tests verified file hashes, repair, launch, uninstall, preservation of a separate test file and 100 optional associations in an isolated registry location. The package is unsigned and no test installation remains. Results below this section are historical.

## Version 1.0.6 Windows installer

- **ImageViewer-1.0.6-Setup-x64.exe** is an unsigned, offline installer for the current Windows user. SHA-256 for the tested package is `BBF51C1D38B3AF340ED6F4263D8156985163A1574205980D093EF64E4101008D`.
- **.\build.ps1 -Setup -Test** passed. The release installer ran silently in a fresh folder with spaces and Arabic characters. Its log confirmed a 64-bit, non-administrative install. The installed viewer and third-party notices matched the distribution files byte for byte.
- The test verified the Installed apps entry, repaired a changed test copy of the notices, launched the installed executable with a generated image, and uninstalled it. Uninstall removed the application and its entry and preserved a deliberately unrelated test file. The test left no copy installed.
- A second build redirected both shortcut destinations and the registry entries to private test locations. Windows Shell resolved the Start menu and desktop shortcuts to the installed viewer. All 12 supported extensions had the expected optional handler, quoted open command and application registration. The test verified that the installer left extension defaults unset and removed the test entries on uninstall.
- The release test disabled shortcuts and associations. Interactive wizard pages and choosing a default app in Windows Settings were not tested manually. The installer uses the same viewer binary tested below.

## Version 1.0.6 image format detection

- A 200 × 200 PNG saved with a .jpg extension reproduced the reported failure in 1.0.5. Version 1.0.6 opened the same file with its original name. All 40,000 pixels on the viewer’s off-screen GDI surface matched an independent PNG decode. The original file’s SHA-256 digest remained unchanged. Only generated test images are used in the source package.
- Automated tests compared mislabeled PNG, JPEG, GIF, WebP, BMP and AVIF images to correctly named copies. They covered full-resolution crops, transparency, orientation, animation frames, navigation and JPEG prefetch. A truncated PNG with a .jpg name still produced an error.
- The full test suite passed and all 58 fixture hashes matched. The six native delete-dialog checks also passed. The development and distribution executables share SHA-256 `8F1101F1667DE31A8613BC997C1D63CA690DBCA1AE7EB80F8D9252BE82C375AB`.

## Version 1.0.5 copy

- The Copy button and Ctrl+C ran through the production window handlers in a hidden test window. The checks covered disabled states, repeated keys, completion feedback, busy clipboard handling, a changed source and an intervening copy.
- The test used an in-memory stand-in for the system clipboard so it could leave personal clipboard data intact. Windows GDI read the bitmap, WIC decoded the PNG with transparency, and the Windows shell reader returned the correct Unicode path. The file transfer included a copy preference. Pasting into a live external application remains unverified.
- The copied pixels matched the current animation frame and image orientation. Pan and zoom preserved the complete image. A rotated 8000 × 6000 JPEG produced a 6000 × 8000 bitmap with individual stripes visible at all four corners. The final local test took 47 ms for a 12 MP photo and 328 ms for the rotated 48 MP photo, excluding system clipboard transfer.
- Windowed and full-screen toolbar checks covered 96, 120, 144, 168 and 192 DPI, widths from 534 to 1122 logical pixels, animation controls and a 10,000-entry count. All six native delete-dialog cases passed.
- All 49 test picture hashes matched after the suite. The development and distribution executables share SHA-256 `CE83CCAB62912AF368389C5024EAB20506A8386BC6CFDCAF94CA27E08F898382`.

## Version 1.0.4 delete confirmation

- Compared with 1.0.3, the normal Confirm Delete fill changed from #82C3FF to #6AB0EF. A pixel comparison showed only the button area changed. The high-contrast sample was identical.

- The styled Windows dialog retained keyboard focus and the default action on Confirm Delete. The six off-screen dialog cases checked Enter, Cancel, the close button, Esc and checkbox results. The test verified that checking the box before canceling did not request a preference change.
- Renders were inspected at 96, 144 and 192 DPI, with a rotated preview, missing image, long filename, mixed English and Arabic folder path and a simulated contrast palette. The popup keeps full text in native labels and tooltips. It generates a temporary thumbnail from the decoded view.
- The integration test checked the Delete key, repeated-key suppression, toolbar command, default confirmation, cancellation, checked opt-out, skipping subsequent prompts and restoring the prompt from More. The test substituted the shell and user-preference store, leaving actual photos and preferences untouched.
- The full functional suite passed and all 49 fixture hashes matched. The application in **dist** and the development build are identical. The SHA-256 digest is `7D9441B715A2758FCCC5B6D64BBE0D1A9DAE95D380CE8C151B32C45D165A35C9`.
- The performance results below were measured on 1.0.0. This update did not repeat the full benchmark.

## Version 1.0.0 environment and method

The final test run on 13 December 2026 used Windows 11 Enterprise build 26200, an Intel Core i7-1355U with 10 cores, about 23.7 GiB of visible RAM, Intel Iris Xe graphics, a 1920 × 1080 display and a Samsung PM9B1 NVMe drive. The brief specifies a four-core machine with 8 GB. Other applications remained active during this test.

The 1.0.0 executable was compiled for x64 with GCC 16.2, optimization level O2 and static C++ and codec libraries. Its SHA-256 digest is `818AC36349FFF07D5EF982997DDECCE6B580B09C1D82D7FB842F98CC3E85C904`.

Run **.\build.ps1 -Benchmark** in PowerShell 7 to generate the fixtures and repeat the suite. The generator creates six 4000 × 3000 JPEGs, including portrait orientation metadata, and an 8000 × 6000 JPEG with alternating one-pixel white and black stripes at each corner. The 10,000-entry test uses NTFS hard links to twelve generated copies, which exercises directory ordering and repeated decoding with a small amount of disk space.

The test build uses the same application code, decoder workers and renderer as the viewer. It creates a private hidden window with a 1920 × 1080 client area. Tests time a complete paint to a GDI memory surface. Launch includes starting a separate test process and receiving its completion signal. Timings exclude actual monitor presentation. These are local estimates. They cannot certify the reference laptop's visible-result targets.

## Results

The first result column is the complete benchmark with a 60-second idle interval and directory stress test. The repeat column is a shorter run after adding a test-only dialog stand-in. The viewer executable stayed unchanged. Time percentiles use rank 29 of 30 sorted trials.

| Measurement | Proposed limit | Complete benchmark | Repeat |
| --- | ---: | ---: | ---: |
| Portable app with notices | 15 MiB | 0.91 MiB | Same |
| Warm launch, p95 | 200 ms | 214.06 ms | 229.03 ms |
| Warm launch, median | — | 124.32 ms | 126.16 ms |
| Next image immediately after returning to Fit, p95 | 100 ms | 116.62 ms | 84.01 ms |
| Browse in both directions with 350 ms between actions, p95 | 100 ms | 90.12 ms | 46.80 ms |
| First zoom movement, p95 | 33 ms | 14.92 ms | 9.48 ms |
| Pan, p95 | 33 ms | 19.22 ms | 9.41 ms |
| Empty private commit after five seconds | 20 MiB | 2.27 MiB | — |
| Fitted private commit after five seconds | 64 MiB | 18.42 MiB | — |
| Sampled private commit during standard zoom | 160 MiB | 64.57 MiB | 65.02 MiB |
| Idle CPU over 60 seconds | 60 ms | 0 ms reported | — |
| Process reads during idle interval | 0 | 0 | — |
| Large photo fit from an open viewer | 1,000 ms | 259.72 ms | 138.02 ms |
| Longest exit in launch trials | 1,000 ms | 206.48 ms | 58.30 ms |

The large folder's first photo painted in 161.52 ms. Sorting completed at 241.58 ms. After reversing a burst of requests, the selected file matched the final request. After browsing 1,000 images, returning to the first and waiting five seconds, private commit grew from 19.90 MiB to 20.21 MiB. Growth was 0.31 MiB against the proposed 10 MiB limit.

Private commit comes from the process memory counters. The zoom peak is sampled at completed detail frames. It may miss allocations within the decoder. The idle CPU figure is limited by Windows process accounting resolution. No separate GPU memory trace was collected.

## Functional evidence

- All 49 original fixture paths and SHA-256 digests matched before and after the automated suite. A test renamed and restored a picture while its decoded view remained open.
- JPEG orientation values 1 through 8, PNG and WebP orientation, progressive JPEG, CMYK, BMP, GIF, alpha compositing, valid and invalid profiles, grayscale and linear-light profiles passed. The local AVIF codec decoded a generated file.
- GIF and animated WebP timing, finite and infinite loops, pause, minimize, resume and reduced-motion startup passed in the test harness. Four detailed corners on the large JPEG passed the one-pixel stripe checks.
- Natural sorting, exclusion of sibling directories and deferred formats, rapid reversal, damaged files, missing files and navigation recovery passed.
- Native accessibility inspection showed Open image and the empty-state instruction. With a photo open, Windows exposed the named buttons including Delete, navigation, zoom, Fit, actual size, full screen and More, plus zoom and folder position text. Simulated 96, 144 and 192 DPI layouts passed geometry checks at multiple widths.
- In 1.0.0 the Delete key and toolbar command reached the same confirmation. Version 1.0.1 made the confirmation button the default. Version 1.0.2 renamed it Confirm Delete. Repeated keydown was suppressed. The test stand-in canceled both requests. A separate Windows shell test rejected mismatched file identity and moved one newly generated disposable PNG copy into the Recycle Bin, leaving its original in place. Selection after a middle, final and only entry was checked separately.

## Release checks still needed

1. Repeat on the specified four-core, 8 GB laptop. Time five genuine reboot launches and record the slowest. Capture complete visible frames for 30 warm launches, navigation, zoom and pan trials. Address any remaining timing misses.
2. Collect continuous process-private and GPU memory traces, including the large JPEG test. Verify network and disk activity with an independent trace. The viewer invokes Git for an explicit online update request and has no background update service.
3. Check the bundled readers on a second clean Windows system. Test full keyboard operation, pointer gestures, real display scaling, contrast themes and a screen reader. Include Arabic and English filenames and physical 1:1 pixel mapping.
4. Conduct the separate ten-person, first-use study, including at least three people who rarely use shortcuts. Record completion of each task independently. The original brief requires nine successes per task within its time limit.

