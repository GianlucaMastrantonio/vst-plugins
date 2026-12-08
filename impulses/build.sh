#!/bin/bash
# Compila Impulses e Response sul Mac e li installa in ~/Library/Audio/Plug-Ins (VST3 e AU).
# Uso:  ./build.sh          compila e installa i due plugin
#       ./build.sh test     compila ed esegue i test dei motori
#
# In Ableton si chiamano "Impulses" e "Response", nella cartella del produttore
# "Gianluca Mastrantonio". Nomi, codici (Imgm, Rsgm) e identificativi sono fissi: ogni
# compilazione sostituisce quella installata. La versione interna sta in CMakeLists.txt
# (IMPULSI_VERSION_MAJOR e IMPULSI_VERSION_MINOR) e cresce a ogni modifica; ogni
# compilazione viene archiviata con versione e data in vst/compilati/Impulses/ e
# vst/compilati/Response/.
#
# La cartella di compilazione (con la copia di JUCE scaricata) sta fuori da Dropbox,
# in ~/Library/Caches/Impulses, per non sincronizzare centinaia di MB.

set -euo pipefail
cd "$(dirname "$0")"
BUILD_DIR="$HOME/Library/Caches/Impulses/build"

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
    cmake --build "$BUILD_DIR" --target impulsi_tests -j
    "$BUILD_DIR/test_sounds" && "$BUILD_DIR/test_risposta" && "$BUILD_DIR/test_uscita"
    exit $?
fi

# La copia dopo la compilazione toglie i plugin gia' installati con lo stesso nome
# e mette al loro posto quelli nuovi.
cmake --build "$BUILD_DIR" --config Release --target Impulsi_All Risposta_All -j

# Versione e codici (scritti da CMake). Niente "source <(...)": il bash di macOS e' il 3.2.
# shellcheck disable=SC1091
eval "$(sed 's/=\(.*\)/="\1"/' "$BUILD_DIR/plugin_codes.txt")"

# Fa rileggere a macOS l'elenco degli Audio Unit.
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 2

echo
echo "Fatto: \"Impulses\" e \"Response\" (.vst3 e .component) sono in ~/Library/Audio/Plug-Ins,"
echo "al posto della compilazione precedente. In Ableton si chiamano \"Impulses\" e \"Response\", versione $VERSION."

# Validazione degli Audio Unit con il validatore di macOS (auval).
check_au () {
    local type="$1" code="$2" name="$3"
    local log="$HOME/Library/Caches/Impulses/auval_${name}.log"
    if auval -v "$type" "$code" "$MANUFACTURER" > "$log" 2>&1 && grep -q "AU VALIDATION SUCCEEDED" "$log"; then
        echo "auval $name ($type $code $MANUFACTURER): AU VALIDATION SUCCEEDED"
    else
        echo "auval $name: VALIDAZIONE FALLITA. Dettagli in $log"
        tail -20 "$log"
    fi
}
check_au aumu "$IMPULSI_CODE" Impulses
check_au aufx "$RISPOSTA_CODE" Response

echo "Se Ableton non li vede: Impostazioni > Plug-in > Riscansiona."

# Copia delle compilazioni (plugin e sorgenti comuni) in vst/compilati/<Nome>/<versione>_<data-ora>/.
../archivia.sh Impulses "$VERSION" "Impulses" "$(pwd)" || echo "Archiviazione di Impulses non riuscita."
../archivia.sh Response "$VERSION" "Response" "$(pwd)" || echo "Archiviazione di Response non riuscita."
