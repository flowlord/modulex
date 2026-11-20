# package-windows.ps1 — prépare LIGT pour distribution interne : exécutables,
# bibliothèques Qt (windeployqt), préréglages, documentation et notices.
param(
    [string]$BuildDir = "build/windows-release",
    [string]$OutDir = "dist"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$version = (Select-String -Path "$root/CMakeLists.txt" -Pattern 'VERSION (\d+\.\d+\.\d+)').Matches[0].Groups[1].Value
$stage = Join-Path $OutDir "LIGT-$version"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null

Copy-Item "$BuildDir/src/app/LIGT.exe" $stage
Copy-Item "$BuildDir/src/cli/ligt-cli.exe" $stage
& windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw "$stage/LIGT.exe" "$stage/ligt-cli.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt a échoué" }

Copy-Item -Recurse "$root/presets" "$stage/presets"
Copy-Item -Recurse "$root/licenses" "$stage/licenses"
Copy-Item "$root/README.md", "$root/THIRD_PARTY_NOTICES.md", "$root/CHANGELOG.md" $stage

$zip = Join-Path $OutDir "LIGT-$version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path "$stage/*" -DestinationPath $zip
$hash = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
"$hash  $(Split-Path -Leaf $zip)" | Out-File -Encoding ascii "$zip.sha256"
Write-Host "OK : $zip ($hash)"
