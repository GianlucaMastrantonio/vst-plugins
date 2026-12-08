#!/bin/bash
# Archivia una compilazione di un plugin in vst/compilati/<Nome>/<versione>_<data-ora>/.
# La versione e' quella interna (in Ableton il plugin si chiama solo <Nome>).
# Uso (chiamato da build.sh):  archivia.sh <Nome> <versione> <nome del file> <cartella dei sorgenti>
#   es.  archivia.sh Burst 0.8 "Burst" /percorso/vst/burst
# Ogni compilazione ha la sua cartella con data e ora, che contiene:
#   - il .vst3 e il .component compilati;
#   - <Nome>_<versione>_mac-<architettura>.zip con plugin e sorgenti usati;
#   - sorgenti.md5, l'impronta dei sorgenti (vedi impronta.sh), usata da compila_tutti.sh.
# Niente viene mai sovrascritto.
# Per tornare a una compilazione precedente: copiare il .vst3 e il .component di quella
# cartella in "Plug-Ins VST3 del Mac" e "Plug-Ins Components del Mac" (collegamenti
# dentro vst/compilati/), sostituendo quelli presenti, poi Riscansiona in Ableton.
# Crea anche, se mancano, i collegamenti alle cartelle dei plugin del Mac.

set -euo pipefail
NAME="$1"; LABEL="$2"; FILE="$3"; SRC="$4"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/compilati"
ARCH="$(uname -m)"
mkdir -p "$ROOT"

# Collegamenti alle cartelle di sistema dei plugin.
[ -e "$ROOT/Plug-Ins VST3 del Mac" ] || ln -s "$HOME/Library/Audio/Plug-Ins/VST3" "$ROOT/Plug-Ins VST3 del Mac"
[ -e "$ROOT/Plug-Ins Components del Mac" ] || ln -s "$HOME/Library/Audio/Plug-Ins/Components" "$ROOT/Plug-Ins Components del Mac"

VST3="$HOME/Library/Audio/Plug-Ins/VST3/$FILE.vst3"
AU="$HOME/Library/Audio/Plug-Ins/Components/$FILE.component"
ZIPNAME="${NAME}_${LABEL}_mac-${ARCH}.zip"

DIR="$ROOT/$NAME/${LABEL}_$(date +%Y-%m-%d_%H-%M-%S)"
while [ -e "$DIR" ]; do sleep 1; DIR="$ROOT/$NAME/${LABEL}_$(date +%Y-%m-%d_%H-%M-%S)"; done
mkdir -p "$DIR"

[ -d "$VST3" ] && ditto "$VST3" "$DIR/$FILE.vst3"
[ -d "$AU" ] && ditto "$AU" "$DIR/$FILE.component"

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
PKG="$TMP/${NAME} ${LABEL}"
mkdir -p "$PKG/sorgenti"
[ -d "$VST3" ] && ditto "$VST3" "$PKG/$FILE.vst3"
[ -d "$AU" ] && ditto "$AU" "$PKG/$FILE.component"
rsync -a --exclude 'build*/' --exclude '.DS_Store' --exclude 'demo/' "$SRC/" "$PKG/sorgenti/"
( cd "$TMP" && ditto -c -k --sequesterRsrc --keepParent "${NAME} ${LABEL}" "$DIR/$ZIPNAME" )

"$HERE/impronta.sh" "$SRC" > "$DIR/sorgenti.md5"

echo "Archiviato in: $DIR"
