#!/bin/bash
# Scarica da GitHub l'ultima versione compilata dei plugin per Mac (universale) e la installa,
# senza compilare niente (non servono Xcode ne' CMake). Toglie anche la quarantena di macOS.
# Uso, dal Terminale:  bash installa.sh
# Per compilare e installare dai sorgenti di questa cartella c'e' invece compila_tutti.sh.
set -euo pipefail
URL="https://github.com/GianlucaMastrantonio/vst-plugins/releases/latest/download/Gianluca-Mastrantonio-plugins-mac.zip"
VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
T="$(mktemp -d)"
echo "Scarico l'ultima versione..."
curl -fL --progress-bar -o "$T/plugins.zip" "$URL"
unzip -q "$T/plugins.zip" -d "$T"
SRC="$T/Gianluca-Mastrantonio-plugins-mac"
mkdir -p "$VST3" "$AU"
# Ableton va chiuso: un plugin in uso non si sostituisce bene.
if pgrep -xq "Live"; then echo "Chiudi Ableton Live e rilancia lo script."; exit 1; fi
n=0
for p in "$SRC"/*.vst3; do
    b="$(basename "$p")"
    if [ -e "$VST3/$b" ]; then mkdir -p "$T/vecchi"; mv "$VST3/$b" "$T/vecchi/"; fi
    cp -R "$p" "$VST3/"; n=$((n+1))
done
for p in "$SRC"/AU/*.component; do
    b="$(basename "$p")"
    if [ -e "$AU/$b" ]; then mkdir -p "$T/vecchi_au"; mv "$AU/$b" "$T/vecchi_au/"; fi
    cp -R "$p" "$AU/"
done
xattr -dr com.apple.quarantine "$VST3" "$AU" 2>/dev/null || true
# Fa rileggere gli AU a macOS.
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Installati $n plugin (VST3 e AU). In Ableton: Impostazioni > Plug-in > Riscansiona."
