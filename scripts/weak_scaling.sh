#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EXE="$ROOT/build/raytracer"
OUT="$ROOT/results/images"
DATA_DIR="$ROOT/results/benchmarks"
mkdir -p "$OUT"
CSV="$DATA_DIR/weak_scaling_current.csv"
mkdir -p "$DATA_DIR"
echo 'mode,scene,ranks,compute_ranks,threads,width,height,spp,scene_seconds,bvh_seconds,phase_seconds,render_seconds,communication_seconds,worker_idle_seconds,dispatcher_wait_seconds,write_seconds,primitives' > "$CSV"
# Pixels scale approximately with compute resources: 57,600, 114,808, 230,400.
mpiexec --allow-run-as-root -n 2 "$EXE" --mode hybrid --scene complex --width 320 --height 180 --spp 1 --threads 1 --tile 32 --output "$OUT/weak_current_1.ppm" --csv "$CSV" --metrics "$DATA_DIR/weak_current_1_rank_metrics.csv"
mpiexec --allow-run-as-root -n 3 "$EXE" --mode hybrid --scene complex --width 452 --height 254 --spp 1 --threads 1 --tile 32 --output "$OUT/weak_current_2.ppm" --csv "$CSV" --metrics "$DATA_DIR/weak_current_2_rank_metrics.csv"
mpiexec --allow-run-as-root -n 5 "$EXE" --mode hybrid --scene complex --width 640 --height 360 --spp 1 --threads 1 --tile 32 --output "$OUT/weak_current_4.ppm" --csv "$CSV" --metrics "$DATA_DIR/weak_current_4_rank_metrics.csv"
