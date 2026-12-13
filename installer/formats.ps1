# Generate the installer associations from the viewer's format list.
$ErrorActionPreference = 'Stop'
$header = Get-Content -LiteralPath "$PSScriptRoot\..\src\formats.hpp" -Raw
$rows = [regex]::Matches($header, '\{L"[^"]+", L"([a-z0-9 ]+)", L"[^"]+"\}')
$extensions = foreach ($row in $rows) {
    foreach ($value in $row.Groups[1].Value.Split(' ')) { ".$value" }
}
if (!$extensions -or ($extensions | Sort-Object -Unique).Count -ne $extensions.Count) {
    throw 'Empty or duplicate image extensions'
}
$extensions
