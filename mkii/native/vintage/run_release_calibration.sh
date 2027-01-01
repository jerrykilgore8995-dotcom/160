#!/usr/bin/env bash
# Run from the repository root. First arg: results dir; second: reduced,
# reference (host-grid MNA), or reference8 (8x-grid MNA).
set -euo pipefail
dir=${1:-staging/release-calibration}
mode=${2:-reduced}
mkdir -p "$dir"
src=mkii/native/vintage
CXX=${CXX:-g++}
args=(-O3 -march=x86-64-v3 -std=c++20 -I"$src")
fs=44100
case "$mode" in
 reduced) args+=(-DMKII_REDUCED) ;;
 reference|reference8)
   python3 "$src/compile_pass9.py" circuit/vintage/native_pass9_fixed_rail.cir circuit/vintage/bias_reference.raw "$dir/Deck.hpp"
   rmsout=$(awk '$2=="rmsout"{print $1}' "$dir/node_map.txt")
   rmsc=$(awk '$2=="xc15.x"{print $1}' "$dir/node_map.txt")
   args+=(-I"$dir" -DRMSOUT_ID="$rmsout" -DRMSC_ID="$rmsc")
   if [[ "$mode" == reference8 ]]; then fs=352800; fi ;;
 *) echo "unknown mode: $mode" >&2; exit 1 ;;
esac
"$CXX" "${args[@]}" "$src/release_timing_probe.cpp" -o "$dir/release-probe"
for tail in -100 -2; do
  for depth in 1 3 5 10 20 30 40; do echo "$depth $tail"; done
done | xargs -P "${JOBS:-2}" -n2 bash -c '"$1/release-probe" "$2" "$3" "$0" "$1/tail${3}_${2}.bin" > "$1/tail${3}_${2}.json"' "$fs" "$dir"
python3 "$src/release_report.py" "$dir" --check > "$dir/report.json"
