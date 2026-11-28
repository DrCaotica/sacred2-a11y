# Packs the built mod into out\Sacred2A11y-Mod.zip, ready to extract into the Sacred 2 Remaster folder.
$ErrorActionPreference = 'Stop'
$root  = Split-Path $PSScriptRoot -Parent
$stage = Join-Path $root 'out\package'
$zip   = Join-Path $root 'out\Sacred2A11y-Mod.zip'

if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force (Join-Path $stage 'Sacred2A11y') | Out-Null

Copy-Item (Join-Path $root 'out\build\msvc-x64\RelWithDebInfo\dinput8.dll') $stage
Copy-Item (Join-Path $root 'third_party\nvda\x64\nvdaControllerClient.dll') $stage
Copy-Item -Recurse (Join-Path $root 'Sounds') (Join-Path $stage 'Sacred2A11y\Sounds')
Copy-Item (Join-Path $root 'README-Barrierefreiheit.de.md') (Join-Path $stage 'Sacred2A11y\Anleitung.md')
Copy-Item (Join-Path $root 'third_party\nvda\license.txt') (Join-Path $stage 'Sacred2A11y\NVDA-Lizenz.txt')

if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Remove-Item -Recurse -Force $stage
Write-Output $zip
