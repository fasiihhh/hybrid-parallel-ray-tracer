#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EXE="${ROOT}/build/raytracer"
OUT="${ROOT}/results/benchmarks"
GRAPH_DIR="${ROOT}/results/graphs"
mkdir -p "$OUT" "$GRAPH_DIR"
CSV="$OUT/benchmarks.csv"
echo 'mode,scene,ranks,compute_ranks,threads,width,height,spp,scene_seconds,bvh_seconds,phase_seconds,render_seconds,communication_seconds,worker_idle_seconds,dispatcher_wait_seconds,write_seconds,primitives' > "$CSV"
for mode in seq omp; do
  "$EXE" --mode "$mode" --scene complex --width 640 --height 360 --spp 1 --threads 4 --output "$OUT/${mode}.ppm" --csv "$CSV" --metrics "$OUT/${mode}_rank_metrics.csv"
done
for ranks in 1 2 4; do
  mpiexec --allow-run-as-root -n "$ranks" "$EXE" --mode static --scene complex --width 640 --height 360 --spp 1 --threads 2 --tile 32 --output "$OUT/static_${ranks}.ppm" --csv "$CSV" --metrics "$OUT/static_${ranks}_rank_metrics.csv"
  workers=$((ranks + 1))
  mpiexec --allow-run-as-root -n "$workers" "$EXE" --mode hybrid --scene complex --width 640 --height 360 --spp 1 --threads 2 --tile 32 --output "$OUT/hybrid_${workers}.ppm" --csv "$CSV" --metrics "$OUT/hybrid_${workers}_rank_metrics.csv"
done
python3 "$ROOT/scripts/analyze_results.py" "$CSV" "$GRAPH_DIR/analysis.png"
echo "Measured benchmark data: $CSV"
echo "Generated analysis graph: $GRAPH_DIR/analysis.png"
