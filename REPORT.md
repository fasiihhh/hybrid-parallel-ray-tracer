# Performance Report

## Scope and environment

The final correction pass was measured on one AMD Ryzen 5 5500 computer with 8 GB RAM, Ubuntu under WSL2, GCC 15.2, OpenMP 4.5, OpenMPI, and CMake 4.2.3. MPI results are single-machine multi-process results, not multi-node network results.

Phase timing is complete rendering-phase wall time: dispatch, synchronization, worker computation, result collection, and MPI communication. Scene creation, BVH construction, pure computation, communication, worker idle, dispatcher waiting, and image writing are recorded separately.

## Functional validation

The final MPI-enabled and non-MPI builds compiled successfully. At 160x90 and one sample per pixel, sequential, OpenMP, static MPI, and hybrid MPI outputs had identical SHA-256 hashes:

`3c82c9cb0541c7350e90abea6a058a2ea5bcd0d991fc08b75bc2f67a5a82e049`

The more-workers-than-tiles test also terminated successfully. A no-OpenMP build rejected `--mode omp` with an explicit unsupported-configuration error.

## Corrected 8K strong scaling

All rows use 7680x4320, one sample per pixel, the demo scene, and corrected phase timing. Static uses all ranks as compute ranks. Hybrid uses one dispatcher plus `ranks-1` worker ranks. Efficiency excludes the dispatcher and uses only compute ranks multiplied by threads per rank.

| Mode | MPI ranks | Compute ranks | Threads/rank | Phase seconds | Pure render seconds | Communication seconds | Worker idle seconds | Dispatcher wait seconds |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Sequential | 1 | 1 | 1 | 37.5477 | 37.4721 | 0 | 0 | 0 |
| OpenMP | 1 | 1 | 4 | 10.1147 | 10.0557 | 0 | 0 | 0 |
| Static MPI | 2 | 2 | 2 | 10.2993 | 10.2516 | 0.5480 | 0.0000 | 0 |
| Hybrid MPI/OpenMP | 3 | 2 | 2 | 10.0911 | 10.0632 | 0.0247 | 0.0059 | 10.0494 |
| Static MPI | 4 | 4 | 2 | 5.9789 | 5.9225 | 1.5043 | 0.0000 | 0 |
| Hybrid MPI/OpenMP | 5 | 4 | 2 | 5.3744 | 5.3597 | 0.0256 | 0.0033 | 5.3320 |

Raw data: `results/benchmarks/strong_8k_current.csv`; graph: `results/graphs/strong_scaling.png`.

## Repeated fair comparison

Three trials used the 626-primitive complex scene at 640x360. Static used 4 ranks x 2 threads; hybrid used 5 ranks x 2 threads, with one dispatcher and four workers.

| Mode | Compute resources | Median phase seconds | Speedup | Efficiency |
|---|---:|---:|---:|---:|
| Sequential | 1 | 0.306821 | 1.0000x | 1.0000 |
| OpenMP | 4 threads | 0.084710 | 3.6220x | 0.9055 |
| Static MPI | 8 threads | 0.075825 | 4.0464x | 0.5058 |
| Hybrid MPI/OpenMP | 8 worker threads | 0.047236 | 6.4955x | 0.8119 |

Raw trials are in `results/benchmarks/repeated_raw/`; medians are in `results/benchmarks/benchmarks_median.csv`. Dispatcher waiting is excluded from the efficiency denominator.

## Weak scaling

The current weak-scaling experiment used the complex scene and scaled pixels with worker resources: 320x180 at one worker, 452x254 at two workers, and 640x360 at four workers. Phase times were 0.078334, 0.079687, and 0.082492 seconds. Raw data is in `results/benchmarks/weak_scaling_current.csv`; graph: `results/graphs/weak_scaling_current.png`.

## Amdahl analysis

The estimated serial fraction uses `f=(1/S-1/N)/(1-1/N)` and the prediction uses `S(N)=1/(f+(1-f)/N)`. The current estimates are 0.0358 for static MPI and 0.0229 for hybrid MPI/OpenMP. Raw measured and predicted curves are in `results/benchmarks/amdahl_summary.csv` and `results/graphs/amdahl_current.png`.

## Other measured evidence

The 626-primitive BVH scene measured 0.310823 seconds with BVH traversal and 0.694193 seconds with `--brute`, approximately 2.23x slower without the BVH. Raw rows are in `results/benchmarks/bvh_comparison.csv`; graph: `results/graphs/bvh_comparison.png`.

## Limitations

The 8K strong-scaling points are one trial each because the sequential point takes about 38 seconds on this machine. The practical comparison has three trials and medians. MPI was validated on one physical machine under WSL2; multi-node network latency and bandwidth were not measured. Higher-SPP 8K renders remain supported but were not included in the scaling sweep to keep runtime practical.
