# Proposal Validation Checklist

Validated on one AMD Ryzen 5 5500 computer with 8 GB RAM using Ubuntu/WSL2, GCC 15.2, OpenMP 4.5, OpenMPI, and CMake 4.2.3. MPI evidence is single-machine multi-process testing; no second physical node was available.

| # | Requirement | Status and evidence |
|---:|---|---|
| 1 | Adjustable FOV | PASS: `--fov` changes the camera projection and is recorded in console output. |
| 2 | Refractive glass and TIR | PASS: demo material has transmission 0.9; refraction has an explicit total-internal-reflection path. |
| 3 | Stochastic jitter | PASS: `std::mt19937` is seeded from pixel/sample coordinates. |
| 4 | SPP quality | PASS: `--spp 1` and `--spp 4` produce different images; fixed settings match across modes. |
| 5 | Triangle primitives in BVH | PASS: demo triangle is stored as a BVH primitive and uses Möller–Trumbore intersection. |
| 6 | Demonstration scene | PASS: demo includes diffuse, reflective, refractive, triangle, ground, light, and shadows. |
| 7 | Complex scene | PASS: `--scene complex` creates 626 primitives. |
| 8 | Brute-force mode | PASS: `--brute` bypasses BVH traversal. |
| 9 | Shadowed specular correction | PASS: specular lighting is only added when the light ray is visible. |
| 10 | Async MPI calls | PASS: multiple job/header requests remain outstanding; `MPI_Waitany` handles completed dynamic workers, and compact tile transfers use contiguous buffers. |
| 11 | Dynamic master-worker tiles | PASS: rank 0 dispatches the next tile after each completed worker result. |
| 12 | Compact tile buffers | PASS: workers render and send only the current tile. |
| 13 | OpenMP collapse/dynamic | PASS: rendering uses `collapse(2) schedule(dynamic)`. |
| 14 | Thread control | PASS: `--threads` calls `omp_set_num_threads`; static ranks now execute OpenMP too, and the count is recorded. |
| 15 | Static/dynamic comparison | PASS: static uses all ranks as compute ranks; hybrid uses one dispatcher plus one fewer worker rank, with equal worker-thread budgets. |
| 16 | Rank metrics | PASS: every rank records pure render, communication, worker idle, and dispatcher wait seconds; phase time includes dispatch and result collection. |
| 17 | Worker termination | PASS: 8 MPI ranks with one 64×32 tile terminated successfully using `--oversubscribe`. |
| 18 | Argument validation | PASS: invalid modes, scenes, dimensions, FOV, depth, SPP, tile, and thread values return errors. |
| 19 | 8K strong scaling | PASS: `scripts/strong_8k.sh` regenerated `results/benchmarks/strong_8k_current.csv` at 7680x4320 with corrected phase timing. |
| 20 | Weak scaling | PASS: `scripts/weak_scaling.sh` regenerated `results/benchmarks/weak_scaling_current.csv` with pixels proportional to worker resources and a dedicated graph. |
| 21 | Four comparisons | PASS: benchmark script runs sequential, OpenMP, static MPI, and hybrid MPI/OpenMP. |
| 22 | Repeated trials/medians | PASS: `scripts/repeated_benchmark.sh` runs three trials and writes median, speedup, and resource-normalized efficiency CSV. |
| 23 | Fair scheduling comparison | PASS: static/hybrid rows use the same complex scene and resource settings. |
| 24 | Phase timing | PASS: CSV separates scene creation, BVH construction, complete phase wall time, pure render, communication, worker idle, dispatcher wait, and image write time. |
| 25 | Amdahl analysis | PASS: estimated serial fractions, predicted speedups, measured speedups, and raw summary are in `results/benchmarks/amdahl_summary.csv`. |
| 26 | Graphs | PASS: dedicated strong, weak, efficiency, static/dynamic, load-balance, Amdahl, and BVH graphs are generated from raw measurements. |
| 27 | Metadata | PASS: output records mode, scene, MPI ranks, compute ranks, threads, resolution, SPP, all phase times, and primitive count. |
| 28 | No fabricated results | PASS: reported values come from command output/CSV; limitations are stated. |
| 29 | Understandability | PASS: source has separate primitive, BVH, camera, tracing, rendering, and MPI sections. |
| 30 | README | PASS: Ubuntu/WSL build, run, benchmark, MPI, PNG, and options are documented. |
| 31 | Report | PASS: `REPORT.md` contains methodology, actual 8K results, findings, and limitations. |
| 32 | PNG previews | PASS: `scripts/convert_ppm.py` converts PPM outputs while retaining originals. |
| 33 | Reproducible scripts | PASS: benchmark, repeated, strong-8K, weak-scaling, conversion, and graph scripts reproduce reported experiments. |
| 34 | Compile/functional validation | PASS: Release build, output hashes, brute mode, SPP/FOV, static MPI, hybrid MPI, and oversubscription tests completed. |
| 35 | Checklist | PASS: this file records commands, evidence, and limitations. |

## Core commands

```bash
cmake --build build -j2
./build-nompi/raytracer --mode seq --scene demo --width 160 --height 90 --spp 1 --output /tmp/pdc_seq.ppm
./build/raytracer --mode omp --scene demo --width 160 --height 90 --spp 1 --threads 4 --output /tmp/pdc_omp.ppm
mpiexec --allow-run-as-root -n 4 ./build/raytracer --mode static --scene demo --width 160 --height 90 --threads 2 --output /tmp/pdc_static.ppm
mpiexec --allow-run-as-root -n 5 ./build/raytracer --mode hybrid --scene demo --width 160 --height 90 --threads 2 --tile 32 --output /tmp/pdc_hybrid.ppm
sha256sum /tmp/pdc_seq.ppm /tmp/pdc_static.ppm /tmp/pdc_hybrid.ppm
./build/raytracer --mode omp --scene demo --width 160 --height 90 --spp 4 --threads 4 --fov 70 --output /tmp/pdc_omp_spp4.ppm
bash scripts/benchmark.sh
```

## Limitations

The 8K strong-scaling points are one trial each because the sequential run takes about 38 seconds on this hardware; the practical comparison has three trials and medians. MPI was tested on one machine under WSL2, not across physical cluster nodes. PPM outputs are retained and PNG conversion is provided separately.
