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

Copy-Item "$BuildDir/bin/LIGT.exe" $stage
Copy-Item "$BuildDir/bin/ligt-cli.exe" $stage
# Ni Qt Quick ni RHI : pas de compilateur DXC ni de d3dcompiler (Windows le
# fournit), pas d'OpenGL logiciel ; ni réseau, ni TLS, ni tactile TUIO (ces
# plugins tirent Qt6Network). Le runtime Visual C++ reste fourni sous forme
# d'installeur (vc_redist.x64.exe), mis à jour par Windows Update.
foreach ($exe in @("LIGT.exe", "ligt-cli.exe")) {
    & windeployqt --release --no-translations --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw `
        --skip-plugin-types generic,networkinformation,tls (Join-Path $stage $exe)
    if ($LASTEXITCODE -ne 0) { throw "windeployqt a échoué pour $exe" }
}

Copy-Item -Recurse "$root/presets" "$stage/presets"
Copy-Item -Recurse "$root/licenses" "$stage/licenses"
Copy-Item "$root/README.md", "$root/THIRD_PARTY_NOTICES.md", "$root/CHANGELOG.md" $stage

$zip = Join-Path $OutDir "LIGT-$version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path "$stage/*" -DestinationPath $zip
$hash = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
"$hash  $(Split-Path -Leaf $zip)" | Out-File -Encoding ascii "$zip.sha256"
$files = Get-ChildItem $stage -Recurse -File
Write-Host ("Contenu : {0} fichiers, {1:N1} Mo ; archive : {2:N1} Mo" -f $files.Count,
    (($files | Measure-Object -Sum Length).Sum / 1MB), ((Get-Item $zip).Length / 1MB))
Write-Host "OK : $zip ($hash)"
