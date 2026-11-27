@echo off
rem themes-new-back.cmd - construit un Them OSAI 22 pour chacun des 30 fonds du lot new_back
rem Version Windows CMD du script themes-new-back.ps1 (memes reglages, memes sorties).
rem
rem   tools\themes-new-back.cmd "D:\Fonds\new_back"
rem   tools\themes-new-back.cmd "D:\Fonds\new_back" "D:\Sortie"
rem   tools\themes-new-back.cmd "D:\Fonds\new_back" "" "C:\chemin\ligt-cli.exe"
rem
rem   Argument 1 : dossier des fonds, avec <identifiant>.png, .jpg, .jpeg ou .webp (obligatoire)
rem   Argument 2 : dossier de sortie (defaut : out\new-back dans le depot)
rem   Argument 3 : ligt-cli.exe (defaut : build\windows-release\bin, puis le PATH)
rem
rem Les originaux de 15360 px depassent la limite d'allocation d'image de Qt : la variable
rem QT_IMAGEIO_MAXALLOC est relevee, et un Them dont le fond n'a pas pu etre lu est supprime.

setlocal
chcp 65001 >nul
set "QT_IMAGEIO_MAXALLOC=2048"
set "ROOT=%~dp0.."

if "%~1"=="" goto :usage
set "WALL=%~1"
if not exist "%WALL%\" goto :nowalldir
set "OUT=%~2"
if "%OUT%"=="" set "OUT=%ROOT%\out\new-back"
set "CLI=%~3"
if "%CLI%"=="" set "CLI=%ROOT%\build\windows-release\bin\ligt-cli.exe"
if not exist "%CLI%" set "CLI="
if not defined CLI for %%P in (ligt-cli.exe) do set "CLI=%%~$PATH:P"
if not defined CLI goto :nocli
if not exist "%OUT%\rapports" mkdir "%OUT%\rapports"

set "NB_TOTAL=0"
set "NB_OK=0"
set "NB_KO=0"
set "FAILED="
echo ligt-cli : %CLI%
echo Fonds : %WALL%
echo Sortie : %OUT%
echo.
set "SETS=--set polarity=dark --set use_seed=true --set seed=#e3b65a --set material=flat --set base_color=custom --set base_custom=#17110f --set flat_gradient=22 --set flat_gloss=85 --set flat_rim=55 --set glyph_style=metal --set metal_color=silver --set metal_strength=100 --set metal_glint=0.8 --set bevel=20 --set light_elevation=48 --set shadow_opacity=45 --set shadow_blur=6 --set wall_vignette=18"
call :build black_horse "Étalon noir" 2560x1440 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#dfe3ea --set material=clear --set clear_tint=10 --set clear_edge=55 --set clear_specular=120 --set clear_rim=115 --set clear_caustic=30 --set shape=circle --set bevel=22 --set filter=mono --set filter_target=icons --set light_elevation=50"
call :build bloom "Soleil d'argent" 3840x2160 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#c0587a --set material=frosted --set frost_tone=milk --set frost_amount=62 --set frost_blur=80 --set frost_grain=20 --set frost_sheen=55 --set frost_hairline=80 --set squircle_n=4.2 --set glyph_ink=accent --set filter=pastel --set filter_target=icons --set filter_amount=60 --set shadow_opacity=22 --set shadow_blur=7 --set shadow_offset=2.5 --set light_elevation=60"
call :build butterfly "Papillon rose" 3840x2160 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#f13f5b --set material=flat --set base_color=accent --set flat_gradient=10 --set flat_gloss=30 --set flat_rim=25 --set shape=circle --set filter=duotone --set filter_target=icons --set filter_dark=#c8104a --set filter_light=#ffd76a"
call :build dora "Dora pop" 2560x1440 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#db3a25 --set material=flat --set base_color=custom --set base_custom=#db3a25 --set flat_gradient=18 --set flat_gloss=55 --set flat_rim=35 --set glyph_ink=black --set shadow_opacity=45"
call :build dracula "Dracula" 1920x1080 png
set "SETS=--set polarity=light --set use_seed=true --set seed=#2550a8 --set material=metal --set metal_type=full --set metal_color=gold --set metal_glint=1.0 --set metal_strength=100 --set filter=warm --set filter_target=icons --set filter_amount=70"
call :build festival_colors_a "Soleil d'or sur azur" 3840x2160 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#e8945a --set material=frosted --set frost_tone=milk --set frost_amount=50 --set frost_sheen=50 --set glyph_ink=accent --set filter=pastel --set filter_target=icons --set filter_amount=70"
call :build festival_colors_b "Soleil pêche" 3840x2160 jpg
set "SETS=--set polarity=light --set material=flat --set base_color=custom --set base_custom=#c8643f --set flat_gradient=14 --set flat_gloss=10 --set flat_rim=20 --set glyph_style=embossed --set filter=warm --set filter_target=icons --set filter_amount=50"
call :build festival_colors_c "Terre cuite" 3840x2160 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#8fcc18 --set material=liquid --set glass_tint=35 --set glass_refraction=65 --set glass_dispersion=30 --set glass_specular=120"
call :build festival_colors_d "Soleil émeraude" 3840x2160 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#ff8c00 --set material=metal --set metal_type=ring --set metal_color=theme --set metal_tint_amount=0.7 --set metal_glint=1.2 --set metal_ring=16 --set filter=warm --set filter_target=icons --set filter_amount=60"
call :build festival_colors_e "Soleil de braise" 3840x2160 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#6b5fd1 --set material=frosted --set frost_tone=tinted --set frost_amount=55 --set filter=pastel --set filter_target=icons --set filter_amount=50"
call :build festival_colors_f "Soleil lavande" 3840x2160 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#c88a00 --set material=liquid --set glass_tint=30 --set glass_brightness=10 --set glass_caustic=55 --set glass_specular=120"
call :build festival_colors_g "Soleil de miel" 3840x2160 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#dc0051 --set material=frosted --set frost_tone=tinted --set frost_amount=55 --set frost_sheen=50"
call :build festival_colors_h "Soleil carmin" 3840x2160 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#8f7dff --set material=liquid --set glass_dispersion=70 --set glass_refraction=70 --set glass_tint=20 --set glass_shininess=90"
call :build festival_colors_i "Soleil indigo" 3840x2160 jpg
set "SETS=--set polarity=dark --set use_seed=true --set seed=#b07a4f --set material=metal --set metal_type=ring --set metal_color=gold --set metal_ring=18 --set filter=sepia --set filter_target=icons --set filter_amount=75"
call :build festival_colors_j "Soleil de bronze" 3840x2160 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#d52440 --set material=flat --set base_color=custom --set base_custom=#f29184 --set flat_gradient=8 --set flat_gloss=25 --set flat_rim=30 --set shape=circle"
call :build festival_colors_k "Soleil corail" 3840x2160 png
set "SETS=--set material=flat --set base_color=surface --set flat_gloss=20 --set glyph_style=engraved --set filter=mono --set filter_target=icons --set scrim_max=85"
call :build festival_colors_l "Soleil gravé" 3840x2160 png
set "SETS=--set polarity=dark --set use_seed=true --set seed=#f1c01a --set material=metal --set metal_type=ring --set metal_color=gold --set metal_glint=1.3 --set metal_ring=15"
call :build festival_colors_m "Soleil d'or noir" 3840x2160 png
set "SETS=--set polarity=light --set use_seed=true --set seed=#4f8fd0 --set material=flat --set base_color=custom --set base_custom=#eca985 --set flat_gloss=20 --set flat_rim=30 --set filter=pastel --set filter_target=icons --set filter_amount=60"
call :build festival_colors_n "Soleil pastel" 3840x2160 png
set "SETS=--set polarity=light --set use_seed=true --set seed=#b8860b --set material=flat --set base_color=custom --set base_custom=#d5991e --set flat_gloss=20 --set filter=vintage --set filter_target=icons --set filter_amount=80"
call :build festival_colors_o "Soleil moutarde" 3840x2160 png
set "SETS=--set polarity=light --set use_seed=true --set seed=#8a1018 --set material=flat --set base_color=custom --set base_custom=#5f0407 --set flat_gloss=35 --set glyph_ink=white"
call :build festival_colors_p "Soleil bordeaux" 3840x2160 png
set "SETS=--set polarity=dark --set use_seed=true --set seed=#ff6a1a --set material=flat --set base_color=custom --set base_custom=#f0521a --set flat_gloss=45 --set glyph_ink=custom --set glyph_custom=#5f0407"
call :build festival_colors_q "Soleil de feu" 3840x2160 png
set "SETS=--set polarity=light --set use_seed=true --set seed=#e0559b --set material=flat --set base_color=custom --set base_custom=#f6a8c4 --set flat_gradient=14 --set flat_gloss=70 --set flat_rim=60 --set squircle_n=4 --set filter=pastel --set filter_target=icons --set filter_amount=25"
call :build girl "Rêve lilas" 1920x1080 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#0240e5 --set material=flat --set base_color=custom --set base_custom=#0240e5 --set flat_gradient=8 --set flat_gloss=20 --set flat_rim=20"
call :build hello "Bonjour soleil" 3840x2160 png
set "SETS=--set polarity=dark --set use_seed=true --set seed=#d0d9e6 --set material=metal --set metal_type=full --set metal_color=silver --set metal_strength=100 --set metal_glint=2 --set metal_rim=1 --set metal_scale=2.2 --set bevel=22 --set light_elevation=50 --set shadow_opacity=40"
call :build madora "Madora" 3840x2160 jpg
set "SETS=--set polarity=dark --set material=flat --set base_color=accent --set flat_gloss=15 --set flat_rim=20 --set shape=rounded --set corner=12 --set filter=pixel --set filter_target=icons --set filter_pixel=4"
call :build pixelated_desert "Désert pixelisé" 1920x1080 jpg
set "SETS=--set polarity=light --set use_seed=true --set seed=#c9102e --set material=flat --set base_color=custom --set base_custom=#c9102e --set flat_gradient=16 --set flat_gloss=60 --set flat_rim=40"
call :build raspberry_rose "Rose framboise" 1920x1080 png
set "SETS=--set polarity=light --set material=flat --set base_color=custom --set base_custom=#fef303 --set flat_gloss=75 --set flat_rim=60 --set shape=circle --set glyph_ink=custom --set glyph_custom=#e01e00"
call :build ready "Prêt ?" 1920x1080 png
set "SETS=--set polarity=dark --set use_seed=true --set seed=#3357ff --set material=flat --set base_color=custom --set base_custom=#e8180a --set flat_gradient=16 --set flat_gloss=55 --set flat_rim=35"
call :build red_rose "Rose rouge" 1920x1080 png
set "SETS=--set polarity=dark --set use_seed=true --set seed=#ff1400 --set material=flat --set base_color=custom --set base_custom=#fff1e1 --set flat_gradient=10 --set flat_gloss=30 --set flat_rim=30 --set glyph_ink=custom --set glyph_custom=#e01400"
call :build white_rose "Rose blanche" 1920x1080 png

echo.
echo %NB_OK% Them sur %NB_TOTAL% construits et valides dans %OUT%
if %NB_KO% GTR 0 echo Echecs :%FAILED%
if %NB_KO% GTR 0 exit /b 1
echo Installation : copier les .them dans le dossier des Them d'OSAI, puis Parametres, Recharger les Them.
exit /b 0

:usage
echo Usage : themes-new-back.cmd "dossier des fonds" [dossier de sortie] [ligt-cli.exe]
exit /b 1

:nowalldir
echo Dossier des fonds introuvable : %WALL%
exit /b 1

:nocli
echo ligt-cli.exe introuvable : construire LIGT, ou passer son chemin en argument 3.
exit /b 1

rem ---- construction d'un Them : %1 identifiant, %2 nom, %3 definition du fond, %4 format ----
:build
set "ID=%~1"
set "NAME=%~2"
set "SIZE=%~3"
set "FMT=%~4"
set /a NB_TOTAL+=1
set "WALLF="
for %%E in (png jpg jpeg webp) do if not defined WALLF if exist "%WALL%\%ID%.%%E" set "WALLF=%WALL%\%ID%.%%E"
if not defined WALLF goto :build_nowall
set "JPGQ="
if "%FMT%"=="jpg" set "JPGQ=--set export_jpeg_quality=95"
set "THEM=%OUT%\%ID%.them"
set "REP=%OUT%\rapports\%ID%.json"
if exist "%REP%" del "%REP%"
echo [%NB_TOTAL%/30] %ID% - %NAME%
"%CLI%" build --set wall_source=image --set "wallpaper=%WALLF%" --set "id=%ID%" --set "name=%NAME%" --set "export_bg_size=%SIZE%" --set "export_bg_format=%FMT%" %JPGQ% %SETS% -o "%THEM%" --report "%REP%"
set "CODE=%ERRORLEVEL%"
set "STATE=OK"
if not "%CODE%"=="0" set "STATE=echec de ligt-cli (code %CODE%)"
findstr /c:"Fond illisible" "%REP%" >nul 2>&1 && set "STATE=fond illisible"
if "%STATE%"=="fond illisible" if exist "%THEM%" del "%THEM%"
if "%STATE%"=="OK" goto :build_ok
set /a NB_KO+=1
set "FAILED=%FAILED% %ID%"
echo    %STATE%
goto :eof

:build_ok
set /a NB_OK+=1
echo    OK
goto :eof

:build_nowall
set /a NB_KO+=1
set "FAILED=%FAILED% %ID%"
echo    fond introuvable : %ID%.png, .jpg, .jpeg ou .webp
goto :eof
