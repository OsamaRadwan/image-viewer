# Exercise the production portable update in a disposable, non-ASCII folder.
# It must not register an installed app, write shortcuts or remove user files.
param([switch]$Signed)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = (Resolve-Path -LiteralPath "$root\.build").Path
$version = (Get-Item -LiteralPath "$root\dist\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
$setup = "$root\ImageViewer-$version-Setup-x64.exe"
$folder = Join-Path $build ("update portable اختبار " + [guid]::NewGuid().ToString('N'))
if (Test-Path -LiteralPath $folder) { throw 'Test folder already exists.' }
$entry = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{2DFB3518-EF85-4F29-9B8D-EEE016D83563}_is1'
function Get-ViewerRegistration {
    if (Test-Path -LiteralPath $entry) {
        $registration = Get-ItemProperty -LiteralPath $entry
        return "$($registration.InstallLocation)|$($registration.DisplayVersion)|$($registration.UninstallString)"
    }
    return ''
}
$before = Get-ViewerRegistration
$files = @('ImageViewer.exe','ThirdPartyNotices.txt')
$files += (& "$root\installer\runtime.ps1" | ForEach-Object { "codecs\$_" })
$previous = "$root\ImageViewer-1.1.0-win-x64.zip"
if (!(Test-Path -LiteralPath $previous)) { $previous = "$root\ImageViewer-$version-win-x64.zip" }
$oldTemp = $env:TEMP
$oldTmp = $env:TMP
try {
    $env:TEMP = $env:TMP = $build
    [IO.Compression.ZipFile]::ExtractToDirectory($previous,$folder)
    $from = (Get-Item -LiteralPath "$folder\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
    Set-Content -LiteralPath "$folder\keep.txt" -Value 'Keep me' -NoNewline
    Set-Content -LiteralPath "$folder\ThirdPartyNotices.txt" -Value 'Check replacement' -NoNewline
    $options = @('/SP-','/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/NOCLOSEAPPLICATIONS',
        '/NORESTARTAPPLICATIONS','/IVUPDATE=portable','/IVNORELAUNCH=1',('/DIR="' + $folder + '"'),
        ('/LOG="' + $build + '\setup-portable-update.log"'))
    $child = Start-Process -FilePath $setup -ArgumentList $options -WindowStyle Hidden -PassThru -Wait
    if ($child.ExitCode) { throw "Portable update failed with exit code $($child.ExitCode)." }
    if ((Get-ViewerRegistration) -cne $before) { throw 'Portable update changed the installed app registration.' }
    if ((Get-Content -Raw -LiteralPath "$folder\keep.txt") -ne 'Keep me') { throw 'Unrelated file changed.' }
    if ((Get-ChildItem -LiteralPath $folder -File -Recurse -Force).Count -ne $files.Count+1) {
        throw 'Portable update produced unexpected files.'
    }
    foreach ($file in $files) {
        if ((Get-FileHash -LiteralPath "$folder\$file").Hash -ne (Get-FileHash -LiteralPath "$root\dist\$file").Hash) {
            throw "Portable update mismatch for $file"
        }
    }
    Write-Host "Verified portable update from $from to $version. All $($files.Count) hashes match, unrelated files and registration preserved."
    if ($Signed) {
        # The probe impersonates an older viewer only in this throwaway
        # folder. Its process must exit before Inno can replace the binary.
        $viewer = "$folder\ImageViewer.exe"
        Copy-Item -LiteralPath "$build\updates.exe" -Destination $viewer -Force
        $probe = Start-Process -FilePath $viewer -ArgumentList '--handoff' -WorkingDirectory $root -WindowStyle Hidden -PassThru -Wait -RedirectStandardOutput "$build\update-handoff.log"
        if ($probe.ExitCode) { throw "Update handoff failed. See $build\update-handoff.log" }
        foreach ($file in $files) {
            if ((Get-FileHash -LiteralPath "$folder\$file").Hash -ne (Get-FileHash -LiteralPath "$root\dist\$file").Hash) {
                throw "Signed setup handoff mismatch for $file"
            }
        }
        if ((Get-ViewerRegistration) -cne $before) { throw 'Handoff changed registration.' }
        Write-Host 'Verified the signed update offer, process handoff and all files after replacing the running test viewer.'
    }
} finally {
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
    if ((Test-Path -LiteralPath $folder) -and (Resolve-Path -LiteralPath $folder).Path -eq $folder -and
        (Split-Path -Parent $folder) -eq $build) {
        foreach ($file in $files+@('keep.txt')) {
            $candidate = Join-Path $folder $file
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { Remove-Item -LiteralPath $candidate }
        }
        if (Test-Path -LiteralPath "$folder\codecs") { [IO.Directory]::Delete("$folder\codecs",$false) }
        [IO.Directory]::Delete($folder,$false)
    }
}
