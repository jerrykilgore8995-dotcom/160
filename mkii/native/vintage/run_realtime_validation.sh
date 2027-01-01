#!/usr/bin/env bash
set -euo pipefail
dir=${1:-staging/realtime-validation}
mkdir -p "$dir"
CXX=${CXX:-g++}
src=mkii/native/vintage
for pair in 'timing rate_timing_probe' 'signal noise_signal_probe' 'response rate_response_probe' 'benchmark rt_benchmark' 'noise rt_noise_probe' 'program rt_program_probe'; do
  set -- $pair
  "$CXX" -O3 -march=x86-64-v3 -std=c++20 -DMKII_REDUCED "$src/$2.cpp" -o "$dir/$1"
done
for d in 10 20 30; do "$dir/timing" "$d" > "$dir/timing$d.json"; done
for d in 0 1; do "$dir/signal" "$d" > "$dir/imd$d.json"; done
for f in 100 1000; do "$dir/signal" 2 0 "$f" > "$dir/thd$f.json"; done
for f in 20 100 1000 5000 10000 20000; do "$dir/response" "$f" 4 0 > "$dir/u_${f}_4.json"; done
for db in -18 -8 12 18; do "$dir/response" 1000 "$db" 0 > "$dir/u_1000_${db}.json"; done
for db in -20 0 20; do "$dir/noise" 15 "$db" "$dir/noise_${db}.bin"; done
"$dir/noise" 8 0 "$dir/psu.bin"
for c in '2 .15 -3' '4 .12 2' '10 .35 0' '20 .18 -6'; do
 set -- $c; "$dir/program" "$dir/program_$1.bin" "$1" "$2" "$3"
done
"$dir/benchmark" > "$dir/benchmark.json"

# Explicit control-derived 1–40dB release-rate/63% recovery sweep.
bash "$src/run_release_calibration.sh" "$dir/release-sweep" reduced
cp "$dir/release-sweep/report.json" "$dir/release-sweep.json"
