#!/bin/bash
# Sposta nel Cestino i plugin di Gianluca installati con uno schema vecchio:
# - quelli con la versione nel nome ("Raffica 0_4", "Grani 0_2", ...) e il primo "Raffica";
# - quelli con il nome italiano usato fino al 7/12/2026 ("Raffica", "Grani", ...), che dal
#   7/12/2026 si chiamano in inglese ("Burst", "Grains", ...) con lo stesso codice: se restano
#   installati accanto ai nuovi, Ableton vede due plugin con lo stesso identificativo.
# I plugin nuovi, con il nome inglese senza versione, non vengono toccati.
# Si puo' lanciare prima o dopo compila_tutti.sh.
#
# Uso:  ./togli_vecchi.sh          mostra cosa sposterebbe e chiede conferma
#       ./togli_vecchi.sh --si     sposta senza chiedere
#
# Dal Cestino i plugin si possono recuperare; dopo, Riscansiona in Ableton.

set -o pipefail
CESTINO="$HOME/.Trash"
DIRS=("$HOME/Library/Audio/Plug-Ins/VST3" "$HOME/Library/Audio/Plug-Ins/Components")

VECCHI=()
for d in "${DIRS[@]}"; do
    [ -d "$d" ] || continue
    for b in "$d"/*.vst3 "$d"/*.component; do
        [ -d "$b" ] || continue
        id=$(plutil -extract CFBundleIdentifier raw "$b/Contents/Info.plist" 2>/dev/null) || continue
        nome=$(basename "$b"); nome="${nome%.*}"
        case "$id" in
            it.mastrantonio.plugin.*)               # nome senza versione: resta se il nome e' inglese
                case "$nome" in
                    Raffica|Grani|Impulsi|Risposta|Accenti|Bande|Distorsioni|Eco|Errori|Frammenti|Nastro|Risonanze|Ritorni|Seni|Spettro|Terreno|Vocali)
                        VECCHI+=("$b") ;;
                esac ;;
            it.mastrantonio.*) VECCHI+=("$b") ;;    # schema con la versione nel nome
        esac
    done
done

if [ ${#VECCHI[@]} -eq 0 ]; then
    echo "Nessun plugin vecchio installato."
    exit 0
fi

echo "Plugin vecchi installati (${#VECCHI[@]}):"
for b in "${VECCHI[@]}"; do echo "  ${b#$HOME/Library/Audio/Plug-Ins/}"; done

if [ "${1:-}" != "--si" ]; then
    printf "Li sposto nel Cestino? [s/N] "
    read -r r
    case "$r" in s|S|si|SI|Si) ;; *) echo "Non ho spostato niente."; exit 0 ;; esac
fi

for b in "${VECCHI[@]}"; do
    nome=$(basename "$b")
    dest="$CESTINO/$nome"
    [ -e "$dest" ] && dest="$CESTINO/${nome%.*} $(date +%H-%M-%S).${nome##*.}"
    mv "$b" "$dest" && echo "  nel Cestino: $nome"
done

# Fa rileggere a macOS l'elenco degli Audio Unit.
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Fatto. In Ableton: Impostazioni > Plug-in > Riscansiona."
