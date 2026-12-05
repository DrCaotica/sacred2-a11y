# Publishes a new version of the mod as a GitHub release, which the updater of every installed mod then offers.
#   powershell -ExecutionPolicy Bypass -File tools\release.ps1            (asks before publishing)
#   ... -DryRun                                                            (checks, builds and packs only)
# Before: the version raised in CMakeLists.txt (project(... VERSION x.y.z)), changes\x.y.z.md written (the notes the
# updater shows: sections "<!-- lang:de -->", "<!-- lang:en -->" ...; English is shown where a language is missing),
# everything committed and pushed. The game must not run (the build copies the DLL into its folder).
param([switch]$DryRun)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$cmake = 'A:\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

function Fail([string]$why) { Write-Host "Stopped: $why" -ForegroundColor Red; exit 1 }

$m = Select-String -Path CMakeLists.txt -Pattern 'project\(Sacred2A11y VERSION (\d+\.\d+\.\d+)'
if (-not $m) { Fail 'no version in CMakeLists.txt' }
$version = $m.Matches[0].Groups[1].Value
$tag = "v$version"
$notes = Join-Path $root "changes\$version.md"
Write-Host "Version $version"

if (-not (Test-Path $notes)) { Fail "changes\$version.md is missing" }
# The player's instruction files never go into the repo (GitHub adds the sources to every release).
if (git ls-files 'Anweisungen*') { Fail 'an instruction file (Anweisungen*) is in the repo' }
if (git status --porcelain --untracked-files=no) { Fail 'the working tree has changes that are not committed' }
git fetch --quiet origin
$branch = git rev-parse --abbrev-ref HEAD
if ((git rev-parse HEAD) -ne (git rev-parse "origin/$branch")) { Fail "HEAD is not the same as origin/$branch (push first)" }
if (git tag --list $tag) { Fail "the tag $tag exists already" }
# gh writes "release not found" to stderr, which PowerShell 5.1 would turn into an error here.
cmd /c "gh release view $tag >nul 2>nul"
if ($LASTEXITCODE -eq 0) { Fail "the release $tag exists already" }
if (Get-Process sacred2 -ErrorAction SilentlyContinue) { Fail 'the game is running' }

python -I tools\i18n.py check | Select-Object -Last 5
if ($LASTEXITCODE -ne 0) { Fail 'translations are incomplete (tools\i18n.py check)' }

& $cmake --preset msvc-x64 | Out-Null
& $cmake --build --preset release
if ($LASTEXITCODE -ne 0) { Fail 'the build failed' }
$dll = 'out\build\msvc-x64\RelWithDebInfo\dinput8.dll'
$fileVersion = (Get-Item $dll).VersionInfo.FileVersion
if ($fileVersion -ne $version) { Fail "the DLL says version $fileVersion" }

& (Join-Path $PSScriptRoot 'package.ps1')
$zip = Join-Path $root 'out\Sacred2A11y-Mod.zip'

if ($DryRun) { Write-Host 'Dry run: nothing published.'; exit 0 }
$answer = Read-Host "Publish $tag on GitHub now (the updater offers it to every player)? yes/no"
if ($answer -ne 'yes') { Fail 'not published' }
gh release create $tag $zip "$zip.sha256" --title "Sacred2A11y $version" --notes-file $notes --target $branch
if ($LASTEXITCODE -ne 0) { Fail 'gh release create failed' }
Write-Host "Published: $tag"
