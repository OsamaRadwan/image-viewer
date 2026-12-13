# Package the current dist folder. No machine-wide compiler installation is needed.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root '.build'
$dist = Join-Path $root 'dist'
$package = Join-Path $build 'innosetup-6.7.4.exe'
$compiler = Join-Path $build 'innosetup-6.7.4'
$iscc = Join-Path $compiler 'ISCC.exe'
$sha = 'A549929319F9120716677C685535CA4671E4B937B5FDC87E2585F32D8EB30E8C'
$toolSha = 'F02FA0E5F237B47D7ED1EDAE9B991866EC94FE02AF61EB6A73E94F92FE8E0604'
$url = 'https://github.com/jrsoftware/issrc/releases/download/is-6_7_4/innosetup-6.7.4.exe'
$version = (Get-Item -LiteralPath "$dist\ImageViewer.exe").VersionInfo.ProductVersion.Trim()
if ($version -notmatch '^\d+\.\d+\.\d+(\.\d+)?$' -or !(Test-Path -LiteralPath "$dist\ThirdPartyNotices.txt")) {
    throw 'Build the viewer and notices before packaging.'
}
$oldTemp = $env:TEMP
$oldTmp = $env:TMP
try {
    New-Item -ItemType Directory -Force -Path $build | Out-Null
    $env:TEMP = $env:TMP = $build
    if (!(Test-Path -LiteralPath $iscc)) {
        if (!(Test-Path -LiteralPath $package) -or (Get-FileHash -LiteralPath $package).Hash -ne $sha) {
            Write-Host 'Downloading the Inno Setup 6.7.4 compiler'
            curl.exe -fLsS --proto '=https' --proto-redir '=https' --retry 3 --max-time 360 $url -o $package
            if ($LASTEXITCODE) { throw 'Could not download the installer compiler.' }
        }
        if ((Get-FileHash -LiteralPath $package).Hash -ne $sha) { throw 'Compiler package checksum mismatch.' }
        $options = @('/PORTABLE=1','/CURRENTUSER','/SP-','/VERYSILENT','/SUPPRESSMSGBOXES',
            '/NORESTART','/NOICONS','/NOCLOSEAPPLICATIONS','/NORESTARTAPPLICATIONS','/TASKS=""',
            ('/DIR="' + $compiler + '"'))
        $process = Start-Process -FilePath $package -ArgumentList $options -WindowStyle Hidden -Wait -PassThru
        if ($process.ExitCode) { throw "Could not prepare the portable compiler ($($process.ExitCode))." }
    }
    if ((Get-FileHash -LiteralPath $iscc).Hash -ne $toolSha) { throw 'Unexpected setup compiler.' }

    # The source icon contains a PNG at each size. Reuse those streams as-is.
    $icon = [IO.File]::ReadAllBytes("$root\assets\viewer.ico")
    foreach ($size in 48,128) {
        $offset = 6
        $end = 6 + 16 * [BitConverter]::ToUInt16($icon,4)
        while ($offset -lt $end -and $icon[$offset] -ne $size) { $offset += 16 }
        if ($offset -eq $end) { throw "Missing $size px icon." }
        $length = [BitConverter]::ToUInt32($icon,$offset+8)
        $start = [BitConverter]::ToUInt32($icon,$offset+12)
        [IO.File]::WriteAllBytes("$build\setup-logo-$size.png",$icon[$start..($start+$length-1)])
    }

    $extensions = & "$root\installer\formats.ps1"
    & "$PSScriptRoot\runtime.ps1" | ForEach-Object {
        if (!(Test-Path -LiteralPath "$dist\codecs\$_" -PathType Leaf)) {throw "Missing reader file $_"}
        'Source: "dist\codecs\' + $_ + '"; DestDir: "{app}\codecs"; Flags: ignoreversion'
    } | Set-Content -LiteralPath "$build\viewer-files.iss" -Encoding ascii
    ('#dim Extensions[' + $extensions.Count + '] {"' + ($extensions -join '", "') + '"}') |
        Set-Content -LiteralPath "$build\viewer-formats.iss" -Encoding ascii
    $output = "$root\ImageViewer-$version-Setup-x64.exe"
    & $iscc '/Q' "/O$root" "$PSScriptRoot\ImageViewer.iss"
    if ($LASTEXITCODE -or !(Test-Path -LiteralPath $output)) { throw 'Setup compilation failed.' }
    if ((Get-Item -LiteralPath $output).VersionInfo.ProductVersion.Trim() -ne $version) {
        throw 'Setup and viewer product versions differ.'
    }
    Write-Host "Created $output"
    Write-Host "SHA-256 $((Get-FileHash -LiteralPath $output).Hash)"
} finally {
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
}
