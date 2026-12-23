#!/bin/bash
# tools/uc1dump/batch.sh [map ...]
#
# Boots each map (UC1_MAP), snapshots it 60 s in and extracts it into
# dump/maps/<map>/out, then deletes the 150 MB memory.bin. With no maps
# named it does every DM, CTF, BR and DOM map in game/System. A map whose
# out/ already exists is skipped, so a stopped batch picks up where it was.
cd "$(dirname "$0")/../.."
maps=("$@")
if [ ${#maps[@]} -eq 0 ]; then
    for f in game/System/{DM,CTF,BR,DOM}-*.lin; do maps+=("$(basename "$f" .lin)"); done
fi
for m in "${maps[@]}"; do
    dir=dump/maps/$m
    [ -d "$dir/out" ] && { echo "$m: done before"; continue; }
    rm -rf "$dir"; mkdir -p "$dir"
    RECOMP_FOCUS_PAUSE=0 UC1_MAP=$m UC1_DUMP_AFTER=60 UC1_DUMP_EXIT=1 UC1_DUMP_DIR="$dir" \
        ./run.sh "dump_$m" 0 110 > /dev/null 2>&1
    snap=$(ls -d "$dir"/2* 2>/dev/null | head -1)
    if [ -z "$snap" ]; then echo "$m: no snapshot (logs/dump_$m.log)"; continue; fi
    if py -3.13 tools/uc1dump/dump.py "$snap" "$dir/out" > "$dir/extract.txt" 2>&1; then
        rm -f "$snap/memory.bin"
        echo "$m: $(tail -1 "$dir/extract.txt")"
    else
        echo "$m: extract failed ($dir/extract.txt)"
    fi
done
