#!/bin/bash
# Stampa l'impronta (md5) dei sorgenti di un plugin, per capire se sono cambiati
# dall'ultima compilazione. Usato da archivia.sh e da compila_tutti.sh.
# Uso:  impronta.sh <cartella del plugin>
# Conta i file che servono a compilare: esclude le cartelle build*, demo/,
# i .DS_Store e i file .md (note e README, che non cambiano il plugin).

set -euo pipefail
cd "$1"
if command -v md5sum >/dev/null 2>&1; then
    hash () { md5sum | cut -d' ' -f1; }
else
    hash () { md5 -q; }
fi
find . -type f ! -path '*/build*/*' ! -path './demo/*' ! -name '.DS_Store' ! -name '*.md' \
    | LC_ALL=C sort \
    | while IFS= read -r f; do printf '%s %s\n' "$f" "$(hash < "$f")"; done \
    | hash
