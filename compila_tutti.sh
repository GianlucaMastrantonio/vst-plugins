#!/bin/bash
# Compila e installa tutti i plugin della cartella vst/, uno dopo l'altro.
# Per ogni plugin chiama il suo build.sh, che installa VST3 e AU, lancia auval
# e archivia la versione in vst/compilati/.
#
# Uso:  ./compila_tutti.sh                 compila i plugin cambiati dall'ultima compilazione
#       ./compila_tutti.sh burst grains   compila solo i plugin indicati (nomi delle cartelle)
#       ./compila_tutti.sh --rifai         ricompila anche i plugin non cambiati
#       ./compila_tutti.sh --prova         mostra cosa farebbe, senza compilare niente
#
# Un plugin si salta se l'impronta dei suoi sorgenti (vedi impronta.sh) e' uguale a quella
# dell'ultima compilazione archiviata in vst/compilati/<Nome>/<versione>_<data-ora>/.
# Cosi' non si fanno copie doppie nell'archivio.
#
# JUCE viene scaricato una volta sola in ~/Library/Caches/JUCE-9.0.6 e usato da tutti
# i plugin che non sono mai stati compilati. Quelli gia' compilati in passato
# tengono la loro copia, per non cambiare una cartella di compilazione che funziona.
#
# Il resoconto di ogni plugin va in ~/Library/Caches/compila_tutti/<plugin>.log.
# Se un plugin non si compila, lo script passa al successivo e lo segnala alla fine.

set -o pipefail
cd "$(dirname "$0")"
VST="$(pwd)"

JUCE_TAG="9.0.6"
JUCE_SHARED="$HOME/Library/Caches/JUCE-$JUCE_TAG"
LOGS="$HOME/Library/Caches/compila_tutti"

RIFAI=0
PROVA=0
SCELTI=()
for a in "$@"; do
    case "$a" in
        --rifai) RIFAI=1 ;;
        --prova) PROVA=1 ;;
        -h|--help) sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) SCELTI+=("${a%/}") ;;
    esac
done

# Plugin da considerare: le cartelle con build.sh e CMakeLists.txt (non compilati, manuali).
CARTELLE=()
if [ ${#SCELTI[@]} -gt 0 ]; then
    for c in "${SCELTI[@]}"; do
        if [ -f "$c/build.sh" ] && [ -f "$c/CMakeLists.txt" ]; then
            CARTELLE+=("$c")
        else
            echo "Non trovo il plugin \"$c\" (manca $c/build.sh o $c/CMakeLists.txt)."
            exit 1
        fi
    done
else
    for d in */; do
        c="${d%/}"
        case "$c" in _*|compilati|manuali) continue ;; esac
        [ -f "$c/build.sh" ] && [ -f "$c/CMakeLists.txt" ] && CARTELLE+=("$c")
    done
fi

# Stampa le coppie "Nome versione" dei plugin prodotti da una cartella.
# La cartella impulses produce due plugin (Impulses e Response) e scrive la versione in variabili sue.
plugin_di () {
    local c="$1" nome ver maj min
    if grep -q 'IMPULSI_VERSION_MAJOR' "$c/CMakeLists.txt"; then
        maj=$(sed -n 's/^set(IMPULSI_VERSION_MAJOR \([0-9]*\)).*/\1/p' "$c/CMakeLists.txt")
        min=$(sed -n 's/^set(IMPULSI_VERSION_MINOR \([0-9]*\)).*/\1/p' "$c/CMakeLists.txt")
        echo "Impulses $maj.$min"
        echo "Response $maj.$min"
        return
    fi
    nome=$(sed -n 's/^project(\([A-Za-z]*\) VERSION .*/\1/p' "$c/CMakeLists.txt" | head -1)
    ver=$(sed -n 's/^project([A-Za-z]* VERSION \([0-9]*\.[0-9]*\)\..*/\1/p' "$c/CMakeLists.txt" | head -1)
    [ -n "$nome" ] && [ -n "$ver" ] && echo "$nome $ver"
}

# Vero se l'ultima compilazione archiviata di <Nome> ha gli stessi sorgenti della cartella.
gia_fatto () {
    local nome="$1" cartella="$2" ultima
    ultima=$(ls -t "$VST/compilati/$nome"/*/sorgenti.md5 2>/dev/null | head -1)
    [ -n "$ultima" ] || return 1
    [ "$(cat "$ultima")" = "$("$VST/impronta.sh" "$VST/$cartella")" ]
}

# Cartella di compilazione scritta nel build.sh del plugin.
build_dir_di () {
    sed -n 's/^BUILD_DIR="\$HOME\(.*\)"$/\1/p' "$1/build.sh" | head -1 | sed "s|^|$HOME|"
}

# Elenco del lavoro da fare.
DA_FARE=()
echo "Plugin trovati:"
for c in "${CARTELLE[@]}"; do
    elenco=$(plugin_di "$c")
    if [ -z "$elenco" ]; then
        printf '  %-12s non riesco a leggere nome e versione: lo salto\n' "$c"
        continue
    fi
    tutti_fatti=1
    descr=""
    while read -r nome ver; do
        descr+="$nome $ver, "
        gia_fatto "$nome" "$c" || tutti_fatti=0
    done <<< "$elenco"
    descr="${descr%, }"
    if [ $tutti_fatti -eq 1 ] && [ $RIFAI -eq 0 ]; then
        printf '  %-12s %s: uguale alla compilazione precedente, lo salto\n' "$c" "$descr"
    else
        printf '  %-12s %s: da compilare\n' "$c" "$descr"
        DA_FARE+=("$c")
    fi
done
echo

if [ ${#DA_FARE[@]} -eq 0 ]; then
    echo "Niente da compilare: nessun plugin è cambiato. Per ricompilare comunque:  ./compila_tutti.sh --rifai"
    exit 0
fi
if [ $PROVA -eq 1 ]; then
    echo "Prova: non compilo niente."
    exit 0
fi

# Controlli una volta sola, prima di cominciare.
if ! xcode-select -p >/dev/null 2>&1; then
    echo "Mancano gli strumenti da riga di comando di Xcode. Esegui:  xcode-select --install"
    exit 1
fi
if ! command -v cmake >/dev/null 2>&1; then
    echo "Manca CMake. Installalo con:  brew install cmake  (oppure da https://cmake.org/download)"
    exit 1
fi
mkdir -p "$LOGS"

# Copia comune di JUCE, scaricata una volta sola.
if [ ! -f "$JUCE_SHARED/CMakeLists.txt" ]; then
    echo "Scarico JUCE $JUCE_TAG in $JUCE_SHARED (una volta sola)..."
    rm -rf "$JUCE_SHARED.parziale"
    if git clone --quiet --depth 1 --branch "$JUCE_TAG" https://github.com/juce-framework/JUCE.git "$JUCE_SHARED.parziale"; then
        mv "$JUCE_SHARED.parziale" "$JUCE_SHARED"
    else
        rm -rf "$JUCE_SHARED.parziale"
        echo "Download di JUCE non riuscito: ogni plugin scaricherà la sua copia."
    fi
fi

OK=()
FALLITI=()
AUVAL_KO=()
INIZIO=$(date +%s)
N=${#DA_FARE[@]}
i=0
for c in "${DA_FARE[@]}"; do
    i=$((i + 1))
    log="$LOGS/$c.log"
    echo "[$i/$N] $c ... (resoconto in $log)"
    t0=$(date +%s)

    # Plugin mai compilato: la prima configurazione usa la copia comune di JUCE.
    # Il build.sh poi rilancia cmake sulla stessa cartella e ritrova JUCE_DIR nella cache.
    bd=$(build_dir_di "$c")
    : > "$log"
    if [ -n "$bd" ] && [ ! -f "$bd/CMakeCache.txt" ] && [ -f "$JUCE_SHARED/CMakeLists.txt" ]; then
        cmake -S "$c" -B "$bd" -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR="$JUCE_SHARED" >> "$log" 2>&1
    fi

    if bash "$c/build.sh" >> "$log" 2>&1; then
        s=$(( $(date +%s) - t0 ))
        if grep -q "VALIDAZIONE FALLITA" "$log"; then
            echo "      compilato in ${s}s, ma auval NON è passato"
            AUVAL_KO+=("$c")
        else
            echo "      fatto in ${s}s, auval passato"
        fi
        OK+=("$c")
    else
        echo "      NON compilato. Ultime righe del resoconto:"
        tail -15 "$log" | sed 's/^/        /'
        FALLITI+=("$c")
    fi
done

TOT=$(( $(date +%s) - INIZIO ))
echo
echo "Finito in $((TOT / 60)) min $((TOT % 60)) s."
echo "Compilati e installati: ${#OK[@]} su $N${OK[*]:+ (${OK[*]})}"
[ ${#AUVAL_KO[@]} -gt 0 ] && echo "auval non passato: ${AUVAL_KO[*]}  (guarda i resoconti in $LOGS)"
[ ${#FALLITI[@]} -gt 0 ] && echo "Non compilati: ${FALLITI[*]}  (guarda i resoconti in $LOGS)"
echo "In Ableton: Impostazioni > Plug-in > Riscansiona."
[ ${#FALLITI[@]} -eq 0 ]
