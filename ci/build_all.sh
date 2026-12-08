#!/bin/bash
# Compila tutti i plugin in Release per il sistema su cui gira (Mac, Windows o Linux)
# e mette i plugin in dist/<sistema>/. Lo usa la compilazione automatica di GitHub
# (.github/workflows/build.yml), ma si puo' lanciare anche a mano dalla cartella vst/.
# Uso:  ci/build_all.sh <sistema> <cartella JUCE>   es. ci/build_all.sh linux /tmp/JUCE
set -euo pipefail
OS="$1"; JUCE="$2"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/dist/$OS"; mkdir -p "$OUT"
FAILED=()
for dir in "$ROOT"/*/; do
    p="$(basename "$dir")"
    [ -f "$dir/CMakeLists.txt" ] || continue
    case "$p" in ci|dist|manuali|build) continue ;; esac
    B="$ROOT/build/$p"
    echo "::group::$p"
    if [ "$OS" = windows ]; then
        cmake -S "$dir" -B "$B" -DJUCE_DIR="$JUCE" -A x64 || { FAILED+=("$p"); echo "::endgroup::"; continue; }
    else
        cmake -S "$dir" -B "$B" -DJUCE_DIR="$JUCE" -DCMAKE_BUILD_TYPE=Release || { FAILED+=("$p"); echo "::endgroup::"; continue; }
    fi
    for t in $(sed -n 's/^juce_add_plugin(\([A-Za-z0-9_]*\).*/\1/p' "$dir/CMakeLists.txt"); do
        if cmake --build "$B" --config Release --target "${t}_All" --parallel 4; then
            A="$B/${t}_artefacts/Release"
            cp -R "$A/VST3/$t.vst3" "$OUT/"
            [ -d "$A/AU/$t.component" ] && { mkdir -p "$OUT/AU"; cp -R "$A/AU/$t.component" "$OUT/AU/"; }
        else
            FAILED+=("$p/$t")
        fi
    done
    echo "::endgroup::"
done
ls -la "$OUT"
if [ ${#FAILED[@]} -gt 0 ]; then echo "Non compilati: ${FAILED[*]}"; exit 1; fi
