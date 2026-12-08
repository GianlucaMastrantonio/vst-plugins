#!/bin/bash
# Compila Distortions sul Mac e lo installa in ~/Library/Audio/Plug-Ins (VST3 e AU).
# Uso:  ./build.sh          compila e installa il plugin
#       ./build.sh test     compila ed esegue i test del motore
#
# In Ableton il plugin si chiama "Distortions", nella cartella del produttore "Gianluca Mastrantonio".
# Nome, codice (Dsgm) e identificativo sono fissi: ogni compilazione sostituisce quella
# installata. La versione interna sta in CMakeLists.txt e cresce a ogni modifica; ogni
# compilazione viene archiviata con versione e data in vst/compilati/Distortions/.
#
# La cartella di compilazione (con la copia di JUCE scaricata) sta fuori da Dropbox,
# in ~/Library/Caches/Distortions, per non sincronizzare centinaia di MB.

set -euo pipefail
cd "$(dirname "$0")"
BUILD_DIR="$HOME/Library/Caches/Distortions/build"

if ! xcode-select -p >/dev/null 2>&1; then
    echo "Mancano gli strumenti da riga di comando di Xcode. Esegui:  xcode-select --install"
    exit 1
fi
if ! command -v cmake >/dev/null 2>&1; then
    echo "Manca CMake. Installalo con:  brew install cmake  (oppure da https://cmake.org/download)"
    exit 1
fi

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release

if [ "${1:-}" = "test" ]; then
    cmake --build "$BUILD_DIR" --target distortions_tests -j
    "$BUILD_DIR/distortions_tests"
    exit $?
fi

# La copia dopo la compilazione toglie il plugin gia' installato con lo stesso nome
# e mette al suo posto quello nuovo.
cmake --build "$BUILD_DIR" --config Release -j

# Codice e versione, scritti da CMake.
read -r CODE LABEL < "$BUILD_DIR/distortions_version.txt"

# Fa rileggere a macOS l'elenco degli Audio Unit.
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 2

echo
echo "Fatto: \"Distortions.vst3\" e \"Distortions.component\" sono in ~/Library/Audio/Plug-Ins, al posto della compilazione precedente."
echo "In Ableton si chiama \"Distortions\", versione $LABEL."

# Validazione dell'Audio Unit con il validatore di macOS (auval).
AUVAL_LOG="$HOME/Library/Caches/Distortions/auval.log"
if auval -v aufx "$CODE" Gmst > "$AUVAL_LOG" 2>&1 && grep -q "AU VALIDATION SUCCEEDED" "$AUVAL_LOG"; then
    echo "auval ($CODE): AU VALIDATION SUCCEEDED"
else
    echo "auval ($CODE): VALIDAZIONE FALLITA. Dettagli in $AUVAL_LOG"
    tail -20 "$AUVAL_LOG"
fi

echo "Se Ableton non lo vede: Impostazioni > Plug-in > Riscansiona."

# Copia della compilazione (plugin e sorgenti) in vst/compilati/Distortions/<versione>_<data-ora>/.
../archivia.sh Distortions "$LABEL" "Distortions" "$(pwd)" || echo "Archiviazione in vst/compilati non riuscita."
