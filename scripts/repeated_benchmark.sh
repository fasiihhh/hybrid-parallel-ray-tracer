#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EXE="$ROOT/build/raytracer"
OUT="$ROOT/results/benchmarks/repeated_raw"
GRAPH_DIR="$ROOT/results/graphs"
mkdir -p "$OUT"
for trial in 1 2 3; do
  csv="$OUT/trial_${trial}.csv"
  echo 'mode,scene,ranks,compute_ranks,threads,width,height,spp,scene_seconds,bvh_seconds,phase_seconds,render_seconds,communication_seconds,worker_idle_seconds,dispatcher_wait_seconds,write_seconds,primitives' > "$csv"
  "$EXE" --mode seq --scene complex --width 640 --height 360 --spp 1 --threads 1 --output "$OUT/seq_${trial}.ppm" --csv "$csv"
  "$EXE" --mode omp --scene complex --width 640 --height 360 --spp 1 --threads 4 --output "$OUT/omp_${trial}.ppm" --csv "$csv"
  mpiexec --allow-run-as-root -n 4 "$EXE" --mode static --scene complex --width 640 --height 360 --spp 1 --threads 2 --tile 32 --output "$OUT/static4_${trial}.ppm" --csv "$csv"
  mpiexec --allow-run-as-root -n 5 "$EXE" --mode hybrid --scene complex --width 640 --height 360 --spp 1 --threads 2 --tile 32 --output "$OUT/hybrid5_${trial}.ppm" --csv "$csv"
done
python3 "$ROOT/scripts/summarize_benchmarks.py" "$OUT" "$ROOT/results/benchmarks/benchmarks_median.csv"
python3 "$ROOT/scripts/analyze_results.py" "$ROOT/results/benchmarks/benchmarks_median.csv" "$GRAPH_DIR/analysis_median.png"
