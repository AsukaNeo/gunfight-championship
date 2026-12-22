#!/bin/bash
# usage: ./lift.sh [run.log]  -- (seed from a run's log,) lift the XBE to C
set -eo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
XBE="$ROOT/game/default.xbe"
# Code sections besides .text: the statically linked XDK libraries.
SECTIONS=XACTENG,D3D,D3DX,XGRPH,DSOUND,WMADEC,XONLINE,XNET,WMVDEC,XPP,DOLBY
# Loops that wait on hardware: their back edges yield (RECOMP_SPIN_WAIT) and
# call uc1_spin_wait_hook (recomp_manual.c). Added as bring-up finds them.
SPIN="${UC1_SPIN:-}"
cd "$ROOT/../xboxrecomp"
AJ=tools/disasm/output/default_analysis.json
mkdir -p tools/disasm/output
[ -f $AJ ] || py -3 -m tools.xbe_parser "$XBE" --json $AJ --quiet
if [ -n "$1" ]; then
  py -3 -m tools.seed_from_log "$ROOT/$1" "$XBE" --functions tools/disasm/output/functions.json --seeds "$ROOT/seeds/seed_functions.json" --analysis-json $AJ
fi
py -3 -m tools.disasm "$XBE" --analysis-json $AJ --text-only --extra-sections $SECTIONS --seed-functions "$ROOT/seeds/seed_functions.json" | tail -5
py -3 -m tools.func_id "$XBE" | tail -3
py -3 -m tools.abi_analysis "$XBE" | tail -3
py -3 -m tools.recomp "$XBE" --all --split 250 --back-edge-yield --cxx-eh --entry-stubs $SPIN --gen-dir "$ROOT/src/recomp/gen" --exclude-manual "$ROOT/src/recomp_manual.c" 2>&1 | tail -8
# Registers in locals per function (tools/recomp/reg_locals.py).
if [ "${UC1_REG_LOCALS:-1}" != 0 ]; then
  cp templates/runtime/recomp_types.h "$ROOT/src/recomp/gen/recomp_types.h"
  py -3 tools/recomp/reg_locals.py "$ROOT/src/recomp/gen"
fi
