#!/bin/bash
# Dai tre zip per sistema (mac, windows, linux) prepara uno zip per plugin, <Nome>.zip,
# con dentro le cartelle macOS, Windows e Linux, il manuale, INSTALL.txt e la licenza VST3.
# Sono i file a cui puntano i link "Download" del sito.
# Uso:  ci/bundle.sh <cartella con i tre zip> <cartella di uscita>
set -euo pipefail
IN="$(cd "$1" && pwd)"; mkdir -p "$2"; OUT="$(cd "$2" && pwd)"
CI="$(cd "$(dirname "$0")" && pwd)"
T="$(mktemp -d)"
for os in mac windows linux; do unzip -q "$IN/Gianluca-Mastrantonio-plugins-$os.zip" -d "$T/$os"; done
M="$T/mac/Gianluca-Mastrantonio-plugins-mac"
W="$T/windows/Gianluca-Mastrantonio-plugins-windows"
L="$T/linux/Gianluca-Mastrantonio-plugins-linux"
for v in "$M"/*.vst3; do
    n="$(basename "$v" .vst3)"
    d="$T/out/$n"; mkdir -p "$d/macOS" "$d/Windows" "$d/Linux"
    cp -R "$v" "$d/macOS/"
    [ -d "$M/AU/$n.component" ] && cp -R "$M/AU/$n.component" "$d/macOS/"
    cp -R "$W/$n.vst3" "$d/Windows/"
    cp -R "$L/$n.vst3" "$d/Linux/"
    m="$(echo "$n" | tr '[:upper:]' '[:lower:]')"
    cp "$M/manuals/$m.pdf" "$d/$n manual.pdf"
    cp "$CI/INSTALL.txt" "$CI/LICENSE-VST3.txt" "$d/"
    (cd "$T/out" && zip -qry "$OUT/$n.zip" "$n")
done
ls -la "$OUT"
