# themes-new-back.ps1 — LIGT : un Them OSAI 22 pour chacun des 30 fonds d'écran
# du lot « new_back », construit par ligt-cli avec des réglages accordés au style
# de l'image : matière des icônes (métal, verres, aplats), couleurs, filtres,
# forme, lumière. Madora reçoit un thème métallique très brillant (chrome argent
# plein, éclat et liseré au maximum).
#
#   pwsh tools\themes-new-back.ps1 -Wallpapers D:\Fonds\new_back
#   pwsh tools\themes-new-back.ps1 -Wallpapers D:\Fonds\new_back -Only madora,bloom -Preview
#   pwsh tools\themes-new-back.ps1 -DryRun     (affiche les commandes ligt-cli sans rien construire)
#   Windows PowerShell 5.1 : powershell -ExecutionPolicy Bypass -File tools\themes-new-back.ps1 -Wallpapers ...
#
#   -Wallpapers  dossier des fonds : <Id>.png, .jpg, .jpeg ou .webp (dans cet ordre de préférence)
#   -OutDir      sortie (défaut : out\new-back du dépôt, ignoré par git) : <Id>.them,
#                rapports\<Id>.json (couleurs, contrastes), apercus\<Id>.png avec -Preview
#   -Only        identifiants à construire (madora,bloom…) ; défaut : les 30
#   -BgSize      définition du fond exporté ; auto : selon les dimensions réelles de
#                l'original (colonne Source), jamais au-delà de 3840 x 2160
#   -Renderer    auto (GPU), eco, warp ou cpu ; -Author : auteur ; -Cli : chemin de ligt-cli
#   -Preview     aperçu du bureau d'OSAI (Paramètres, 1920 x 1080) pour chaque Them
#
# Les originaux de 15360 px dépassent la limite d'allocation d'image de Qt (256 Mo
# par défaut) : ligt-cli remplacerait alors le fond par l'aurore de secours, sans
# échouer. Le script relève QT_IMAGEIO_MAXALLOC pendant la construction et refuse
# tout Them dont le rapport signale un fond illisible.
param(
    [string]$Wallpapers = "new_back",
    [string]$OutDir = "",
    [string[]]$Only = @(),
    [ValidateSet("auto", "1920x1080", "2560x1440", "3840x2160")]
    [string]$BgSize = "auto",
    [ValidateSet("auto", "eco", "warp", "cpu")]
    [string]$Renderer = "auto",
    [string]$Author = "",
    [string]$Cli = "",
    [switch]$Preview,
    [switch]$DryRun
)
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $false
$root = Split-Path -Parent $PSScriptRoot

# ---- Les 30 Them ------------------------------------------------------------------
# Id      nom du fichier de fond (sans extension) et identifiant OSAI du Them
# Source  dimensions réelles de l'original ; Size : définition du fond exporté (auto)
# Format  jpg (peintures, photos ; qualité 95) ou png (aplats et traits nets)
# Set     réglages de ligt-cli (--set clé=valeur ; liste complète : ligt-cli params)
$themes = @(
    @{ Id = 'black_horse'; Name = 'Étalon noir'; Source = '2560 x 1441'; Size = '2560x1440'; Format = 'jpg'
       Description = 'Velours cramoisi et robe noire lustrée : laque noire brillante, pictogrammes argent, accent or.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#e3b65a', 'material=flat', 'base_color=custom',
               'base_custom=#17110f', 'flat_gradient=22', 'flat_gloss=85', 'flat_rim=55', 'glyph_style=metal',
               'metal_color=silver', 'metal_strength=100', 'metal_glint=0.8', 'bevel=20', 'light_elevation=48',
               'shadow_opacity=45', 'shadow_blur=6', 'wall_vignette=18') }
    @{ Id = 'bloom'; Name = 'Soleil d''argent'; Source = '4096 x 2728'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Soleil blanc rayonnant sur flammes grises : verre transparent lumineux, tout en noir et blanc.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#dfe3ea', 'material=clear', 'clear_tint=10',
               'clear_edge=55', 'clear_specular=120', 'clear_rim=115', 'clear_caustic=30', 'shape=circle',
               'bevel=22', 'filter=mono', 'filter_target=icons', 'light_elevation=50') }
    @{ Id = 'butterfly'; Name = 'Papillon rose'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Phalène rose sur fond poudré : verre givré laiteux, pictogrammes vieux rose, ombres douces.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#c0587a', 'material=frosted', 'frost_tone=milk',
               'frost_amount=62', 'frost_blur=80', 'frost_grain=20', 'frost_sheen=55', 'frost_hairline=80',
               'squircle_n=4.2', 'glyph_ink=accent', 'filter=pastel', 'filter_target=icons', 'filter_amount=60',
               'shadow_opacity=22', 'shadow_blur=7', 'shadow_offset=2.5', 'light_elevation=60') }
    @{ Id = 'dora'; Name = 'Dora pop'; Source = '3344 x 1882'; Size = '2560x1440'; Format = 'jpg'
       Description = 'Ange en trame sur orange vif : pastilles rondes à plat, duotone magenta et jaune façon risographie.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#f13f5b', 'material=flat', 'base_color=accent',
               'flat_gradient=10', 'flat_gloss=30', 'flat_rim=25', 'shape=circle', 'filter=duotone',
               'filter_target=icons', 'filter_dark=#c8104a', 'filter_light=#ffd76a') }
    @{ Id = 'dracula'; Name = 'Dracula'; Source = '1920 x 1080'; Size = '1920x1080'; Format = 'png'
       Description = 'Lettres gothiques rouge sang sur noir : plaques rouge sang laquées, pictogrammes noirs.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#db3a25', 'material=flat', 'base_color=custom',
               'base_custom=#db3a25', 'flat_gradient=18', 'flat_gloss=55', 'flat_rim=35', 'glyph_ink=black',
               'shadow_opacity=45') }
    @{ Id = 'festival_colors_a'; Name = 'Soleil d''or sur azur'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Soleil doré, rayons bleu cobalt et corail : plaques en métal or chaud, accent cobalt.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#2550a8', 'material=metal', 'metal_type=full',
               'metal_color=gold', 'metal_glint=1.0', 'metal_strength=100', 'filter=warm', 'filter_target=icons',
               'filter_amount=70') }
    @{ Id = 'festival_colors_b'; Name = 'Soleil pêche'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Bleu ciel et pêche en pastel : verre givré laiteux, filtre pastel, accent abricot.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#e8945a', 'material=frosted', 'frost_tone=milk',
               'frost_amount=50', 'frost_sheen=50', 'glyph_ink=accent', 'filter=pastel', 'filter_target=icons',
               'filter_amount=70') }
    @{ Id = 'festival_colors_c'; Name = 'Terre cuite'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Soleil en camaïeu de terre cuite : carreaux d''argile mats, pictogrammes en relief, accent opposé.'
       Set = @('polarity=light', 'material=flat', 'base_color=custom', 'base_custom=#c8643f', 'flat_gradient=14',
               'flat_gloss=10', 'flat_rim=20', 'glyph_style=embossed', 'filter=warm', 'filter_target=icons',
               'filter_amount=50') }
    @{ Id = 'festival_colors_d'; Name = 'Soleil émeraude'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Soleil vert sur feuillage sombre : verre liquide teinté vert, accent citron vert.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#8fcc18', 'material=liquid', 'glass_tint=35',
               'glass_refraction=65', 'glass_dispersion=30', 'glass_specular=120') }
    @{ Id = 'festival_colors_e'; Name = 'Soleil de braise'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Soleil rouge sur nuit de braise : anneaux de métal braise doré, pictogrammes métal.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#ff8c00', 'material=metal', 'metal_type=ring',
               'metal_color=theme', 'metal_tint_amount=0.7', 'metal_glint=1.2', 'metal_ring=16', 'filter=warm',
               'filter_target=icons', 'filter_amount=60') }
    @{ Id = 'festival_colors_f'; Name = 'Soleil lavande'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Lavande et rose pâle : verre givré teinté violet, filtre pastel.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#6b5fd1', 'material=frosted', 'frost_tone=tinted',
               'frost_amount=55', 'filter=pastel', 'filter_target=icons', 'filter_amount=50') }
    @{ Id = 'festival_colors_g'; Name = 'Soleil de miel'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Camaïeu jaune d''or : verre liquide ambré, caustique chaude.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#c88a00', 'material=liquid', 'glass_tint=30',
               'glass_brightness=10', 'glass_caustic=55', 'glass_specular=120') }
    @{ Id = 'festival_colors_h'; Name = 'Soleil carmin'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Camaïeu carmin : verre givré teinté rose, accent fuchsia.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#dc0051', 'material=frosted', 'frost_tone=tinted',
               'frost_amount=55', 'frost_sheen=50') }
    @{ Id = 'festival_colors_i'; Name = 'Soleil indigo'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Camaïeu indigo : verre liquide à forte dispersion prismatique, accent pervenche.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#8f7dff', 'material=liquid', 'glass_dispersion=70',
               'glass_refraction=70', 'glass_tint=20', 'glass_shininess=90') }
    @{ Id = 'festival_colors_j'; Name = 'Soleil de bronze'; Source = '15360 x 10240'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Soleil de bronze sur nuit bleue : anneaux de métal bronze (or patiné sépia), pictogrammes métal.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#b07a4f', 'material=metal', 'metal_type=ring',
               'metal_color=gold', 'metal_ring=18', 'filter=sepia', 'filter_target=icons', 'filter_amount=75') }
    @{ Id = 'festival_colors_k'; Name = 'Soleil corail'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Rayures rouges et lilas, soleil corail : pastilles corail à plat, accent cramoisi.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#d52440', 'material=flat', 'base_color=custom',
               'base_custom=#f29184', 'flat_gradient=8', 'flat_gloss=25', 'flat_rim=30', 'shape=circle') }
    @{ Id = 'festival_colors_l'; Name = 'Soleil gravé'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Gravure noir et blanc : plaques blanches, pictogrammes gravés, filtre noir et blanc.'
       Set = @('material=flat', 'base_color=surface', 'flat_gloss=20', 'glyph_style=engraved', 'filter=mono',
               'filter_target=icons', 'scrim_max=85') }
    @{ Id = 'festival_colors_m'; Name = 'Soleil d''or noir'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Noir et or : anneaux en métal or, pictogrammes or, accent or.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#f1c01a', 'material=metal', 'metal_type=ring',
               'metal_color=gold', 'metal_glint=1.3', 'metal_ring=15') }
    @{ Id = 'festival_colors_n'; Name = 'Soleil pastel'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Bleu ciel et pêche en aplats : pastilles pêche, filtre pastel, accent bleu.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#4f8fd0', 'material=flat', 'base_color=custom',
               'base_custom=#eca985', 'flat_gloss=20', 'flat_rim=30', 'filter=pastel', 'filter_target=icons',
               'filter_amount=60') }
    @{ Id = 'festival_colors_o'; Name = 'Soleil moutarde'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Moutarde et gris, esprit années 70 : aplats moutarde, filtre vintage.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#b8860b', 'material=flat', 'base_color=custom',
               'base_custom=#d5991e', 'flat_gloss=20', 'filter=vintage', 'filter_target=icons', 'filter_amount=80') }
    @{ Id = 'festival_colors_p'; Name = 'Soleil bordeaux'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Bordeaux et blanc : plaques bordeaux laquées, pictogrammes blancs.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#8a1018', 'material=flat', 'base_color=custom',
               'base_custom=#5f0407', 'flat_gloss=35', 'glyph_ink=white') }
    @{ Id = 'festival_colors_q'; Name = 'Soleil de feu'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Bordeaux et rouge-orangé : plaques orange vif, pictogrammes bordeaux.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#ff6a1a', 'material=flat', 'base_color=custom',
               'base_custom=#f0521a', 'flat_gloss=45', 'glyph_ink=custom', 'glyph_custom=#5f0407') }
    @{ Id = 'girl'; Name = 'Rêve lilas'; Source = '1672 x 941'; Size = '1920x1080'; Format = 'jpg'
       Description = 'Illustration kawaii sur lilas : pastilles rose bonbon très brillantes, formes douces.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#e0559b', 'material=flat', 'base_color=custom',
               'base_custom=#f6a8c4', 'flat_gradient=14', 'flat_gloss=70', 'flat_rim=60', 'squircle_n=4',
               'filter=pastel', 'filter_target=icons', 'filter_amount=25') }
    @{ Id = 'hello'; Name = 'Bonjour soleil'; Source = '3840 x 2160'; Size = '3840x2160'; Format = 'png'
       Description = 'Mascotte soleil et logo bleu sur blanc : plaques bleu OSIA à plat, pictogrammes blancs.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#0240e5', 'material=flat', 'base_color=custom',
               'base_custom=#0240e5', 'flat_gradient=8', 'flat_gloss=20', 'flat_rim=20') }
    @{ Id = 'madora'; Name = 'Madora'; Source = '15360 x 8645'; Size = '3840x2160'; Format = 'jpg'
       Description = 'Thème métallique très brillant : chrome argent plein, éclat maximal, liseré, pictogrammes gravés.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#d0d9e6', 'material=metal', 'metal_type=full',
               'metal_color=silver', 'metal_strength=100', 'metal_glint=2', 'metal_rim=1', 'metal_scale=2.2',
               'bevel=22', 'light_elevation=50', 'shadow_opacity=40') }
    @{ Id = 'pixelated_desert'; Name = 'Désert pixelisé'; Source = '1672 x 941'; Size = '1920x1080'; Format = 'jpg'
       Description = 'Dunes en pixel art au crépuscule : icônes pixelisées cyan, carrés à petits angles.'
       Set = @('polarity=dark', 'material=flat', 'base_color=accent', 'flat_gloss=15', 'flat_rim=20',
               'shape=rounded', 'corner=12', 'filter=pixel', 'filter_target=icons', 'filter_pixel=4') }
    @{ Id = 'raspberry_rose'; Name = 'Rose framboise'; Source = '1912 x 1068'; Size = '1920x1080'; Format = 'png'
       Description = 'Roses framboise et vrilles bleues sur rose pâle : plaques framboise laquées.'
       Set = @('polarity=light', 'use_seed=true', 'seed=#c9102e', 'material=flat', 'base_color=custom',
               'base_custom=#c9102e', 'flat_gradient=16', 'flat_gloss=60', 'flat_rim=40') }
    @{ Id = 'ready'; Name = 'Prêt ?'; Source = '1672 x 941'; Size = '1920x1080'; Format = 'png'
       Description = 'Affiche rétro rouge, soleil et canard jaunes : pastilles jaune canard brillantes, pictogrammes rouges.'
       Set = @('polarity=light', 'material=flat', 'base_color=custom', 'base_custom=#fef303', 'flat_gloss=75',
               'flat_rim=60', 'shape=circle', 'glyph_ink=custom', 'glyph_custom=#e01e00') }
    @{ Id = 'red_rose'; Name = 'Rose rouge'; Source = '1912 x 1068'; Size = '1920x1080'; Format = 'png'
       Description = 'Roses rouges et vrilles bleues sur noir : plaques rouge rose laquées, accent bleu.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#3357ff', 'material=flat', 'base_color=custom',
               'base_custom=#e8180a', 'flat_gradient=16', 'flat_gloss=55', 'flat_rim=35') }
    @{ Id = 'white_rose'; Name = 'Rose blanche'; Source = '1912 x 1068'; Size = '1920x1080'; Format = 'png'
       Description = 'Roses blanches sur rouge vif : thème sombre, plaques crème, pictogrammes rouges.'
       Set = @('polarity=dark', 'use_seed=true', 'seed=#ff1400', 'material=flat', 'base_color=custom',
               'base_custom=#fff1e1', 'flat_gradient=10', 'flat_gloss=30', 'flat_rim=30', 'glyph_ink=custom',
               'glyph_custom=#e01400') }
)

function Resolve-FullPath([string]$Path) {
    return $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
}

function Find-LigtCli {
    if ($Cli) {
        $p = Resolve-FullPath $Cli
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "ligt-cli introuvable : $p" }
        return $p
    }
    $candidates = @(
        (Join-Path $root "build/windows-release/bin/ligt-cli.exe"),
        (Join-Path $root "build/windows-debug/bin/ligt-cli.exe"),
        (Join-Path $PSScriptRoot "ligt-cli.exe"),
        (Join-Path $root "ligt-cli.exe"),
        (Join-Path $root "build/dev-linux/bin/ligt-cli")
    )
    foreach ($p in $candidates) {
        if (Test-Path -LiteralPath $p -PathType Leaf) { return $p }
    }
    $cmd = Get-Command "ligt-cli" -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Path }
    return $null
}

function Find-Wallpaper([string]$Dir, [string]$Id) {
    foreach ($ext in ".png", ".jpg", ".jpeg", ".webp") {
        $p = Join-Path $Dir ($Id + $ext)
        if (Test-Path -LiteralPath $p -PathType Leaf) { return $p }
    }
    return $null
}

# Réglages communs puis ceux du Them : les derniers --set l'emportent.
function Get-SetArgs($Theme, [string]$Wallpaper) {
    $size = if ($BgSize -eq "auto") { $Theme.Size } else { $BgSize }
    $sets = @("wall_source=image", "wallpaper=$Wallpaper", "id=$($Theme.Id)", "name=$($Theme.Name)",
              "export_bg_size=$size", "export_bg_format=$($Theme.Format)")
    if ($Theme.Format -eq "jpg") { $sets += "export_jpeg_quality=95" }
    if ($Author) { $sets += "author=$Author" }
    $sets += $Theme.Set
    $list = New-Object System.Collections.Generic.List[string]
    foreach ($s in $sets) { $list.Add("--set"); $list.Add($s) }
    return ,$list.ToArray()
}

# Argument affiché tel qu'on le taperait dans une invite de commandes.
function Format-CmdArg([string]$Arg) {
    if ($Arg -eq "" -or $Arg -match '[\s&|<>^()"]') { return '"' + ($Arg -replace '"', '""') + '"' }
    return $Arg
}

# ---- Sélection et chemins ----------------------------------------------------------
$known = @($themes | ForEach-Object { $_.Id })
$wanted = @($Only | ForEach-Object { $_ -split '[,;\s]+' } | Where-Object { $_ })
$unknown = @($wanted | Where-Object { $known -notcontains $_ })
if ($unknown.Count -gt 0) {
    throw ("Them inconnu : {0}. Identifiants : {1}" -f ($unknown -join ", "), ($known -join ", "))
}
$selected = @($themes | Where-Object { $wanted.Count -eq 0 -or $wanted -contains $_.Id })

$wallDir = Resolve-FullPath $Wallpapers
if (-not $DryRun -and -not (Test-Path -LiteralPath $wallDir -PathType Container)) {
    throw "Dossier des fonds introuvable : $wallDir (indiquer -Wallpapers <dossier contenant black_horse.png, madora.webp…>)"
}
if (-not $OutDir) { $OutDir = Join-Path $root "out/new-back" }
$OutDir = Resolve-FullPath $OutDir
$reportDir = Join-Path $OutDir "rapports"
$previewDir = Join-Path $OutDir "apercus"

$cliPath = Find-LigtCli
if (-not $cliPath) {
    if (-not $DryRun) {
        throw "ligt-cli introuvable : construire LIGT (cmake --build --preset windows-release) ou indiquer -Cli <chemin de ligt-cli.exe>."
    }
    $cliPath = "ligt-cli.exe"
}

if ($DryRun) {
    foreach ($t in $selected) {
        $wall = Find-Wallpaper $wallDir $t.Id
        if (-not $wall) { $wall = Join-Path $wallDir "$($t.Id).png" }
        $cliArgs = @("build") + (Get-SetArgs $t $wall) + @("-o", (Join-Path $OutDir "$($t.Id).them"))
        if ($Renderer -ne "auto") { $cliArgs += @("--renderer", $Renderer) }
        Write-Output ""
        Write-Output (":: {0} — {1} : {2}" -f $t.Id, $t.Name, $t.Description)
        Write-Output ((@($cliPath) + $cliArgs | ForEach-Object { Format-CmdArg $_ }) -join " ")
    }
    exit 0
}

# ---- Construction ------------------------------------------------------------------
$savedMaxAlloc = $env:QT_IMAGEIO_MAXALLOC
$savedEncoding = $null
$results = New-Object System.Collections.Generic.List[object]
try {
    # Fonds de 15360 px : jusqu'à 600 Mo une fois décodés (0 = sans limite, conservé).
    $limit = 0
    if (-not [int]::TryParse([string]$env:QT_IMAGEIO_MAXALLOC, [ref]$limit) -or ($limit -gt 0 -and $limit -lt 2048)) {
        $env:QT_IMAGEIO_MAXALLOC = "2048"
    }
    # ligt-cli écrit en UTF-8 : accents lisibles dans la console.
    try {
        $savedEncoding = [Console]::OutputEncoding
        [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding $false
    } catch { $savedEncoding = $null }

    New-Item -ItemType Directory -Force -Path $OutDir, $reportDir | Out-Null
    if ($Preview) { New-Item -ItemType Directory -Force -Path $previewDir | Out-Null }
    Write-Host ("ligt-cli : {0}" -f $cliPath)
    Write-Host ("Fonds : {0} ; sortie : {1}" -f $wallDir, $OutDir)

    $i = 0
    foreach ($t in $selected) {
        $i++
        Write-Host ""
        Write-Host ("[{0}/{1}] {2} — {3}" -f $i, $selected.Count, $t.Id, $t.Name) -ForegroundColor Cyan
        Write-Host ("        {0}" -f $t.Description)
        $them = Join-Path $OutDir "$($t.Id).them"
        $report = Join-Path $reportDir "$($t.Id).json"
        $wall = Find-Wallpaper $wallDir $t.Id
        if (-not $wall) {
            Write-Warning ("Fond introuvable : {0}.png, .jpg, .jpeg ou .webp" -f (Join-Path $wallDir $t.Id))
            $results.Add([pscustomobject]@{ Id = $t.Id; Nom = $t.Name; Etat = "fond introuvable"; Mo = ""; Lisibilite = "" })
            continue
        }
        $sets = Get-SetArgs $t $wall
        $cliArgs = @("build") + $sets + @("-o", $them, "--report", $report)
        if ($Renderer -ne "auto") { $cliArgs += @("--renderer", $Renderer) }
        Remove-Item -LiteralPath $report -ErrorAction SilentlyContinue
        & $cliPath @cliArgs
        $code = $LASTEXITCODE

        $rep = $null
        if (Test-Path -LiteralPath $report) { $rep = Get-Content -LiteralPath $report -Raw -Encoding UTF8 | ConvertFrom-Json }
        $state = "OK"
        if ($code -ne 0) {
            $state = "échec de ligt-cli (code $code)"
        } elseif (-not $rep) {
            $state = "rapport absent"
        } elseif (@($rep.warnings | Where-Object { $_ -like "Fond illisible*" }).Count -gt 0) {
            # Fond non décodé : ligt-cli a construit le Them avec l'aurore de secours.
            $state = "fond illisible"
            Remove-Item -LiteralPath $them -ErrorAction SilentlyContinue
        } elseif (-not $rep.validation.accepted) {
            $state = "refusé par la validation OSAI 22"
        }
        # Règles de lisibilité non respectées (hors règles décoratives).
        $failed = @()
        if ($rep) {
            $failed = @($rep.contrast | Where-Object { -not $_.passed -and @("hairline", "selection-visible") -notcontains $_.id } |
                ForEach-Object { $_.id })
        }
        $mo = ""
        if (Test-Path -LiteralPath $them) { $mo = "{0:N1}" -f ((Get-Item -LiteralPath $them).Length / 1MB) }

        if ($state -eq "OK" -and $Preview) {
            $previewArgs = @("preview") + $sets + @("-o", (Join-Path $previewDir "$($t.Id).png"), "--scene", "settings", "--size", "1920x1080")
            if ($Renderer -ne "auto") { $previewArgs += @("--renderer", $Renderer) }
            & $cliPath @previewArgs
            if ($LASTEXITCODE -ne 0) { Write-Warning "Aperçu non produit pour $($t.Id)" }
        }
        $legibility = if ($failed.Count -eq 0) { "AA" } else { "à revoir : " + ($failed -join ", ") }
        $results.Add([pscustomobject]@{ Id = $t.Id; Nom = $t.Name; Etat = $state; Mo = $mo; Lisibilite = $legibility })
    }
} finally {
    $env:QT_IMAGEIO_MAXALLOC = $savedMaxAlloc
    if ($savedEncoding) { try { [Console]::OutputEncoding = $savedEncoding } catch { } }
}

Write-Host ""
Write-Host ($results | Format-Table -AutoSize | Out-String -Width 200)
$failures = @($results | Where-Object { $_.Etat -ne "OK" })
$built = $results.Count - $failures.Count
Write-Host ("{0} Them sur {1} construits et validés dans {2}" -f $built, $results.Count, $OutDir)
if ($failures.Count -gt 0) {
    Write-Host ("Échecs : {0}" -f (($failures | ForEach-Object { $_.Id }) -join ", ")) -ForegroundColor Red
    exit 1
}
Write-Host "Installation : copier les .them dans ~/.local/share/osai/themes/, puis Paramètres → Recharger les Them."
exit 0
