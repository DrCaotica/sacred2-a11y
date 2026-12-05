# Packs the built mod into out\Sacred2A11y-Mod.zip, ready to extract into the Sacred 2 Remaster folder, and writes
# out\Sacred2A11y-Mod.zip.sha256 beside it. The paths in the zip use "/" (as the updater and every unzip tool expect;
# Compress-Archive of PowerShell 5.1 writes "\"), and they are the ones the updater may write (src/updater.cpp,
# allowed()): dinput8.dll, nvdaControllerClient.dll and Sacred2A11y/...
$ErrorActionPreference = 'Stop'
$root  = Split-Path $PSScriptRoot -Parent
$zip   = Join-Path $root 'out\Sacred2A11y-Mod.zip'

# [path in the zip] = file on disk
$files = [ordered]@{
    'dinput8.dll'                   = Join-Path $root 'out\build\msvc-x64\RelWithDebInfo\dinput8.dll'
    'nvdaControllerClient.dll'      = Join-Path $root 'third_party\nvda\x64\nvdaControllerClient.dll'
    'Sacred2A11y/Anleitung.md'      = Join-Path $root 'README-Barrierefreiheit.de.md'
    'Sacred2A11y/Guide.en.md'       = Join-Path $root 'README.en.md'
    'Sacred2A11y/NVDA-Lizenz.txt'   = Join-Path $root 'third_party\nvda\license.txt'
}
$sounds = Join-Path $root 'Sounds'
Get-ChildItem -Recurse -File $sounds | Sort-Object FullName | ForEach-Object {
    $rel = $_.FullName.Substring($sounds.Length + 1).Replace('\', '/')
    $files["Sacred2A11y/Sounds/$rel"] = $_.FullName
}
foreach ($f in $files.Values) {
    if (-not (Test-Path $f)) { throw "missing: $f" }
}

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
New-Item -ItemType Directory -Force (Split-Path $zip) | Out-Null
if (Test-Path $zip) { Remove-Item -Force $zip }
$archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($name in $files.Keys) {
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $files[$name], $name,
            [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
}
finally {
    $archive.Dispose()
}
$hash = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLowerInvariant()
[System.IO.File]::WriteAllText("$zip.sha256", "$hash  Sacred2A11y-Mod.zip`n")
Write-Output $zip
Write-Output "SHA-256 $hash"
