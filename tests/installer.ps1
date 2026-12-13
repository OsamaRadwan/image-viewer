# Smoke-test the release with shell integration disabled, then test all options
# using a separate AppId and private destinations for the shortcuts and registry.
param([switch]$CameraTest)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = (Resolve-Path -LiteralPath "$root\.build").Path
$compiler = "$build\innosetup-6.7.4\ISCC.exe"
$version = (Get-Item -LiteralPath "$root\dist\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
$release = "$root\ImageViewer-$version-Setup-x64.exe"
$testSetup = "$build\ImageViewer-Setup-Integration.exe"
$testRegistry = 'HKCU:\Software\ImageViewer.SetupTest.01197D99'
$installedApps = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall'
$quiet = @('/VERYSILENT','/SP-','/SUPPRESSMSGBOXES','/NORESTART','/NOCLOSEAPPLICATIONS','/NORESTARTAPPLICATIONS')

function Invoke-ViewerPackage([string]$Path, [string[]]$Options) {
    $child = Start-Process -FilePath $Path -ArgumentList $Options -WindowStyle Hidden -PassThru -Wait
    if ($child.ExitCode) { throw "Setup process failed ($($child.ExitCode)) at $Path" }
}

function Test-ViewerRestart([string]$Setup, [string]$Viewer, [string[]]$Options) {
    # Only the test setup starts the updated viewer hidden. Wait for the
    # parent installer, then identify the new child by its unique full path.
    if ($Setup -ne $testSetup -or (Split-Path -Parent (Split-Path -Parent $Viewer)) -ne $build) {
        throw 'Unexpected restart test path.'
    }
    $old = Start-Process -FilePath $Viewer -WindowStyle Hidden -PassThru
    try {
        if (!$old.WaitForInputIdle(10000) -or $old.HasExited) { throw 'Could not start the old viewer.' }
        $argsForUpdate = $Options + @("/IVPID=$($old.Id)")
        $child = Start-Process -FilePath $Setup -ArgumentList $argsForUpdate -WindowStyle Hidden -PassThru
        if ($child.WaitForExit(1800) -or $old.HasExited) { throw 'Setup did not wait for the initiating viewer.' }
    } finally {
        if (!$old.HasExited) { $old.Kill(); $old.WaitForExit() }
        $old.Dispose()
    }
    if (!$child.WaitForExit(60000) -or $child.ExitCode) { throw 'Update did not finish after the old viewer closed.' }
    $child.Dispose()
    $instances = @(Get-Process -Name ImageViewer -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Viewer })
    try {
        if ($instances.Count -ne 1 -or !$instances[0].WaitForInputIdle(10000) -or $instances[0].HasExited) {
            throw 'The updated viewer did not restart exactly once.'
        }
        Write-Host 'Verified setup waited for the old viewer and relaunched one updated viewer.'
    } finally {
        foreach ($instance in $instances) {
            if (!$instance.HasExited) { $instance.Kill(); $instance.WaitForExit() }
            $instance.Dispose()
        }
    }
}

function Test-ViewerShell([string]$Directory) {
    $shell = New-Object -ComObject Shell.Application
    foreach ($folder in 'Test Programs','Test Desktop') {
        $link = Join-Path $Directory "$folder\Image Viewer.lnk"
        if (!(Test-Path -LiteralPath $link -PathType Leaf)) { throw "Missing shortcut $link" }
        $shortcut = $shell.NameSpace((Split-Path -Parent $link)).ParseName('Image Viewer.lnk').GetLink
        if ($shortcut.Path -ne "$Directory\ImageViewer.exe" -or $shortcut.WorkingDirectory -ne $Directory) {
            throw "Shortcut mismatch in $folder. Expected [$Directory], got [$($shortcut.Path)] working in [$($shortcut.WorkingDirectory)]"
        }
    }
    $id = 'ImageViewer.Native.Picture'
    $classes = "$testRegistry\Classes"
    $command = (Get-Item -LiteralPath "$classes\$id\shell\open\command").GetValue('')
    if ($command -ne ('"' + $Directory + '\ImageViewer.exe" "%1"')) { throw 'Open with command mismatch.' }
    $capabilities = (Get-Item -LiteralPath "$testRegistry\RegisteredApplications").GetValue('ImageViewer.Native')
    if ($capabilities -ne 'Software\ImageViewer.SetupTest.01197D99\ImageViewer.Native\Capabilities') {
        throw 'Default apps registration mismatch.'
    }
    $associations = Get-Item -LiteralPath "HKCU:\$capabilities\FileAssociations"
    $extensions = & "$root\installer\formats.ps1"
    if ($associations.GetValueNames().Count -ne $extensions.Count) { throw 'Unexpected file association count.' }
    foreach ($ext in $extensions) {
        $extension = Get-Item -LiteralPath "$classes\$ext"
        $handlers = Get-Item -LiteralPath "$classes\$ext\OpenWithProgids"
        if ($null -ne $extension.GetValue('') -or $id -notin $handlers.GetValueNames() -or
            $associations.GetValue($ext) -ne $id) { throw "File association mismatch for $ext" }
    }
    Write-Host "Start menu, desktop and $($extensions.Count) optional image associations verified in isolation."
}

function Test-ViewerInstaller([string]$Setup, [string]$AppId, [bool]$ShellTest) {
    $entry = "$installedApps\$($AppId)_is1"
    if (Test-Path -LiteralPath $entry) {
        if ($ShellTest) { throw 'The test installer is already registered.' }
        Write-Host 'Existing installation left intact. Only the isolated installer will run.'
        return
    }
    $label = if ($ShellTest) { 'options' } else { 'release' }
    $folder = Join-Path $build ("Image Viewer اختبار " + [guid]::NewGuid().ToString('N'))
    if (Test-Path -LiteralPath $folder) { throw 'Test directory already in use.' }
    $viewer = Join-Path $folder 'ImageViewer.exe'
    $uninstall = Join-Path $folder 'unins000.exe'
    $keep = Join-Path $folder 'unrelated-test-file.txt'
    $options = $quiet + @('/DIR="' + $folder + '"')
    if ($ShellTest) { $options += '/TASKS="startmenu,desktopicon,openwith"' }
    else { $options += @('/NOICONS','/MERGETASKS="!startmenu,!desktopicon,!openwith"') }
    try {
        foreach ($step in 'install','repair','update') {
            $argsForStep = $options
            if ($step -eq 'update') {
                if (!$ShellTest) { continue }
                # The viewer only specifies the folder. Reuse the user's
                # existing per-installation shortcut and association choices.
                $argsForStep = $quiet + @('/DIR="' + $folder + '"','/IVUPDATE=installed')
            }
            $argsForStep += @('/LOG="' + $build + '\setup-' + $label + '-' + $step + '.log"')
            if ($step -eq 'update') { Test-ViewerRestart $Setup $viewer $argsForStep }
            else { Invoke-ViewerPackage $Setup $argsForStep }
            $registration = Get-ItemProperty -LiteralPath $entry
            if ($registration.DisplayVersion -ne $version -or
                $registration.UninstallString.Trim('"') -ne $uninstall -or
                $registration.InstallLocation.TrimEnd('\') -ne $folder) { throw 'Unexpected Installed apps registration.' }
            $codecs = & "$root\installer\runtime.ps1" | ForEach-Object { "codecs\$_" }
            if ('codecs\ViewerFormats.dll' -notin $codecs) { throw 'Missing codec module.' }
            foreach ($file in @('ImageViewer.exe','ThirdPartyNotices.txt') + $codecs) {
                if ((Get-FileHash -LiteralPath "$folder\$file").Hash -ne (Get-FileHash -LiteralPath "$root\dist\$file").Hash) {
                    throw "Mismatch in installed $file"
                }
            }
            if ($ShellTest) { Test-ViewerShell $folder }
            if ($step -eq 'install') {
                Set-Content -LiteralPath $keep -Value 'Keep this file' -NoNewline
                # Damage only the disposable test notice to check in-place repair.
                Set-Content -LiteralPath "$folder\ThirdPartyNotices.txt" -Value 'Test repair' -NoNewline
            }
            if ($ShellTest -and $step -eq 'repair') {
                Set-Content -LiteralPath "$folder\ThirdPartyNotices.txt" -Value 'Test update' -NoNewline
                $oldZip = Join-Path $root 'ImageViewer-1.1.0-win-x64.zip'
                if (Test-Path -LiteralPath $oldZip) {
                    $old = [IO.Compression.ZipFile]::OpenRead($oldZip)
                    try { [IO.Compression.ZipFileExtensions]::ExtractToFile($old.GetEntry('ImageViewer.exe'),$viewer,$true) }
                    finally { $old.Dispose() }
                }
            }
            if ($step -eq 'update') { Write-Host 'Verified in-place update and preserved installed shell options.' }
        }
        # Resolve the DLLs beside the installed executable. The matrix itself
        # is disposable and must not become part of the shipping package.
        $probe = Join-Path $folder 'formats.exe'
        Copy-Item -LiteralPath "$build\formats.exe" -Destination $probe
        try {
            Push-Location $root
            try {
                $matrixArgs=@()
                if ($CameraTest) { $matrixArgs+='--cameras' }
                & $probe @matrixArgs *> "$build\setup-$label-formats.log"
                if ($LASTEXITCODE) { throw "Installed format matrix failed for $label." }
                Get-Content -LiteralPath "$build\setup-$label-formats.log" -Tail 1
            } finally { Pop-Location }
        } finally { Remove-Item -LiteralPath $probe }
        $fixture = "$build\fixtures\format-cases\motion.jxl"
        $child = Start-Process -FilePath $viewer -ArgumentList ('"' + $fixture + '"') -WorkingDirectory $folder -WindowStyle Hidden -PassThru
        try {
            if (!$child.WaitForInputIdle(10000) -or $child.HasExited -or $child.Path -ne $viewer) {
                throw 'The installed test viewer failed to start.'
            }
        } finally {
            # A hidden process has no visible main window. Only end this child.
            if (!$child.HasExited) { $child.Kill(); $child.WaitForExit() }
            $child.Dispose()
        }
        Write-Host "Verified $label install, registration, repair, file hashes and launch."
    } finally {
        if ((Test-Path -LiteralPath $uninstall -PathType Leaf) -and
            (Get-ItemProperty -LiteralPath $entry -ErrorAction SilentlyContinue).InstallLocation.TrimEnd('\') -eq $folder) {
            Invoke-ViewerPackage $uninstall ($quiet + @('/LOG="' + $build + '\setup-' + $label + '-uninstall.log"'))
        }
    }
    if ((Test-Path -LiteralPath $entry) -or (Test-Path -LiteralPath $viewer) -or
        (Test-Path -LiteralPath $uninstall) -or (Get-Content -Raw -LiteralPath $keep) -ne 'Keep this file') {
        throw 'Uninstall did not restore the expected state.'
    }
    if ($ShellTest -and (Test-Path -LiteralPath $testRegistry)) { throw 'Test registry entries remained after uninstall.' }
    if ((Get-ChildItem -Force -LiteralPath $folder | Measure-Object).Count -ne 1) { throw 'Unexpected uninstall leftovers.' }
    if ((Resolve-Path -LiteralPath $folder).Path -ne $folder -or (Split-Path -Parent $folder) -ne $build) {
        throw 'Test path changed.'
    }
    Remove-Item -LiteralPath $keep
    [IO.Directory]::Delete($folder, $false)
    Write-Host "Verified $label uninstall, including preservation of unrelated files."
}

$oldTemp = $env:TEMP
$oldTmp = $env:TMP
try {
    $env:TEMP = $env:TMP = $build
    if (Test-Path -LiteralPath $testRegistry) { throw 'Test registry location is already occupied.' }
    & $compiler '/Q' '/DTestShell' "/O$build" '/FImageViewer-Setup-Integration' "$root\installer\ImageViewer.iss"
    if ($LASTEXITCODE) { throw 'Test setup compilation failed.' }
    Test-ViewerInstaller $testSetup '{01197D99-5F18-4163-B34C-1252D524C493}' $true
    Test-ViewerInstaller $release '{2DFB3518-EF85-4F29-9B8D-EEE016D83563}' $false
} finally {
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
}
