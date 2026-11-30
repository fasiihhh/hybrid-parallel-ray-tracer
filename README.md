# Hybrid Parallel Ray Tracer

An undergraduate collaborative university project demonstrating sequential, shared-memory, distributed-memory and hybrid parallel rendering on the CPU.

The project implements the same ray-tracing workload in four execution modes:

- Sequential baseline.
- OpenMP pixel parallelism.
- MPI static row distribution.
- Hybrid MPI + OpenMP dynamic tile distribution.

It is designed as a transparent portfolio example: the renderer is self-contained, the benchmark data is genuine, and the scripts reproduce the reported analysis. No compiled binaries, raw PPM files, ZIP archives, university proposal or personal/student information are included in this public copy.

## Highlights

- Sphere and triangle primitives integrated into a CPU BVH.
- Blinn–Phong diffuse/specular lighting and hard shadows.
- Recursive reflections, glass refraction and total internal reflection.
- Deterministic stochastic anti-aliasing using per-pixel/sample `std::mt19937` generators.
- Configurable field of view, recursion depth, samples per pixel, tile size and thread count.
- Demonstration scene and 626-primitive complex benchmark scene.
- Optional `--brute` mode for measuring the benefit of BVH traversal.
- OpenMP `collapse(2)` with `schedule(dynamic)`.
- MPI static regions and asynchronous dynamic tile dispatch using compact buffers.
- Complete phase, computation, communication, worker-idle and dispatcher-wait metrics.
- Automated CSV analysis and performance graphs.
- Functional validation across sequential, OpenMP, static MPI and hybrid MPI modes.

## Screenshots

Actual rendered outputs are retained as PNG previews:

![Demonstration scene](results/images/demo.png)

![8K render preview](results/images/render_8k.png)

## Performance graphs

The graphs below were generated from the retained measured CSV files:

![8K strong scaling](results/graphs/strong_scaling.png)

![Weak scaling](results/graphs/weak_scaling_current.png)

![Parallel efficiency](results/graphs/parallel_efficiency.png)

![Static versus dynamic scheduling](results/graphs/static_dynamic.png)

![BVH versus brute force](results/graphs/bvh_comparison.png)

![Amdahl analysis](results/graphs/amdahl_current.png)

## Actual measured results

The experiments were performed on one AMD Ryzen 5 5500 computer with 8 GB RAM, Ubuntu under WSL2, GCC, OpenMP, OpenMPI and CMake. MPI results are single-machine multi-process results, not multi-node network measurements.

### 8K strong scaling

The fixed workload was the demo scene at 7680×4320 resolution and one sample per pixel. Phase time includes dispatch, synchronization, rendering, communication, result collection and assembly.

| Mode | MPI ranks | Compute ranks | Threads/rank | Phase time |
|---|---:|---:|---:|---:|
| Sequential | 1 | 1 | 1 | 37.5477 s |
| OpenMP | 1 | 1 | 4 | 10.1147 s |
| Static MPI | 2 | 2 | 2 | 10.2993 s |
| Hybrid MPI/OpenMP | 3 | 2 | 2 | 10.0911 s |
| Static MPI | 4 | 4 | 2 | 5.9789 s |
| Hybrid MPI/OpenMP | 5 | 4 | 2 | 5.3744 s |

The best hybrid 8K result gives a measured end-to-end speedup of approximately **6.99×** over the sequential phase time: `37.5477 / 5.3744`. The hybrid run uses one dispatcher and four worker ranks with two OpenMP threads per worker; the dispatcher is excluded from the compute-resource denominator but its overhead remains in phase time.

### Repeated fair comparison

Three trials used the same 626-primitive scene, 640×360 resolution and one sample per pixel:

| Mode | Compute resources | Median phase | Speedup | Efficiency |
|---|---:|---:|---:|---:|
| Sequential | 1 | 0.306821 s | 1.0000× | 1.0000 |
| OpenMP | 4 threads | 0.084710 s | 3.6220× | 0.9055 |
| Static MPI | 4 ranks × 2 threads | 0.075825 s | 4.0464× | 0.5058 |
| Hybrid MPI/OpenMP | 4 workers × 2 threads | 0.047236 s | 6.4955× | 0.8119 |

Raw measurements are in `results/benchmarks/`. The full methodology and limitations are in [REPORT.md](REPORT.md), and the requirement checklist is in [VALIDATION.md](VALIDATION.md).

## Architecture

```text
Command-line configuration
          |
Scene creation -> BVH construction -> camera rays -> recursive trace()
          |                                      |
          |                         intersections, lighting, shadows,
          |                         reflections and refractions
          |
  +-------+----------+-------------------+
  |                  |                   |
 seq             OpenMP             static MPI
  |             collapse(2)       fixed row regions
  |             dynamic loop      + OpenMP per rank
  |                  |                   |
  +------------------+-------------------+
                     |
              hybrid MPI + OpenMP
       rank 0 dispatcher -> compact tiles -> workers
```

### Rendering pipeline

1. Parse and validate command-line arguments.
2. Create either the demo or complex scene.
3. Build the BVH from all primitive IDs.
4. Synchronize MPI ranks before phase timing.
5. Assign pixels, rows or tiles according to the selected mode.
6. Generate deterministic camera samples and trace rays.
7. Assemble the final image on rank 0 when MPI is used.
8. Write a binary PPM output and optional CSV/rank-metric files.

### Hybrid MPI details

Rank 0 is a dispatcher. Ranks 1 through N−1 are rendering workers. The dispatcher maintains separate outgoing job buffers and incoming result-header buffers so nonblocking MPI requests never reuse live buffers. `MPI_Waitany` accepts whichever worker completes first. Workers send a compact contiguous RGB tile rather than a full image. Workers beyond the number of available tiles receive stop jobs, so configurations with more workers than tiles terminate correctly.

## Technology stack

- C++17.
- CMake 3.16+.
- OpenMP for shared-memory parallelism.
- OpenMPI or another MPI implementation for distributed-memory modes.
- Python 3, matplotlib and Pillow for analysis, graphs and PNG conversion.
- PPM as the renderer’s simple binary output format; PNG previews are retained for presentation.

## Build and installation

### Ubuntu or WSL2

Install the compiler, CMake, OpenMP, MPI and Python graph dependencies using your distribution’s package manager. Then configure and build:

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DMPI_CXX_COMPILER=/usr/bin/mpic++
cmake --build build -j2
```

For a non-MPI build:

```bash
cmake -S . -B build-nompi \
  -DENABLE_MPI=OFF \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-nompi -j2
```

The public repository intentionally excludes these generated build directories; `.gitignore` prevents them from being committed.

### Windows

The project can be configured with a C++17 compiler and CMake on Windows. OpenMP support depends on the compiler, and MPI modes require an installed Windows MPI implementation. A typical Visual Studio build is:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

For graph generation in Windows PowerShell, use the portable relative paths:

```powershell
python scripts/plot_benchmarks.py `
  results/benchmarks/benchmarks.csv `
  results/graphs/analysis.png
```

The Ubuntu/WSL instructions are the tested path for MPI experiments.

## Example execution

Sequential:

```bash
./build/raytracer --mode seq --scene demo \
  --width 640 --height 360 --spp 1 \
  --output results/images/demo.ppm
```

OpenMP with jittered anti-aliasing:

```bash
./build/raytracer --mode omp --scene demo \
  --width 1280 --height 720 --spp 4 --fov 65 \
  --threads 4 --output results/images/demo_spp4.ppm
```

Static MPI:

```bash
mpiexec --allow-run-as-root -n 4 ./build/raytracer \
  --mode static --scene complex --width 640 --height 360 \
  --spp 1 --threads 2 --tile 32 \
  --output results/images/static.ppm \
  --metrics results/benchmarks/static_rank_metrics.csv
```

Hybrid MPI + OpenMP dynamic tiles:

```bash
mpiexec --allow-run-as-root -n 5 ./build/raytracer \
  --mode hybrid --scene complex --width 640 --height 360 \
  --spp 1 --threads 2 --tile 32 \
  --output results/images/hybrid.ppm \
  --metrics results/benchmarks/hybrid_rank_metrics.csv
```

BVH comparison:

```bash
./build/raytracer --mode seq --scene complex \
  --width 640 --height 360 --spp 1 \
  --output /tmp/bvh.ppm

./build/raytracer --mode seq --scene complex \
  --width 640 --height 360 --spp 1 --brute \
  --output /tmp/brute.ppm
```

## Reproducing benchmarks and graphs

The scripts use paths relative to the repository root and write generated outputs under `results/`, which is suitable for local experiments. They do not fabricate missing timing rows.

```bash
bash scripts/benchmark.sh
bash scripts/repeated_benchmark.sh
bash scripts/strong_8k.sh
bash scripts/weak_scaling.sh
```

The strong-scaling script runs the fixed 7680×4320 sweep. The weak-scaling script increases pixel count with worker resources. The repeated script runs three fair trials and calculates medians, speedups and efficiency. These experiments can take time on a laptop, especially the sequential 8K case.

To regenerate analysis graphs from retained or newly generated data:

```bash
python3 scripts/analyze_experiments.py \
  results/benchmarks/strong_8k_current.csv \
  results/benchmarks/weak_scaling_current.csv \
  results/graphs results/benchmarks

python3 scripts/plot_bvh.py \
  results/benchmarks/bvh_comparison.csv \
  results/graphs/bvh_comparison.png
```

Generated PPM files are ignored by Git. PNG previews, graphs, CSV measurements and validation evidence are intentionally retained.

## Directory structure

```text
hybrid-parallel-ray-tracer/
├── .gitignore
├── CMakeLists.txt
├── README.md
├── REPORT.md
├── VALIDATION.md
├── src/
│   └── raytracer.cpp
├── scripts/
│   ├── benchmark.sh
│   ├── benchmark.ps1
│   ├── repeated_benchmark.sh
│   ├── strong_8k.sh
│   ├── weak_scaling.sh
│   ├── analyze_experiments.py
│   ├── analyze_results.py
│   ├── summarize_benchmarks.py
│   ├── plot_benchmarks.py
│   ├── plot_bvh.py
│   └── convert_ppm.py
└── results/
    ├── benchmarks/
    ├── graphs/
    ├── images/
    └── validation/
```

## Collaboration and attribution

This is a collaborative university project. The public copy presents the implementation, experiments and documentation as a team project. Individual contributions, authorship and any future contributor list should be added by the student team; this repository does not invent contributor names or claim that the work was completed individually.

## Experimental limitations

- MPI was validated on one physical computer under WSL2, not across multiple physical cluster nodes.
- The 8K strong-scaling points are one trial each because the sequential 8K run takes roughly 38 seconds on the test machine.
- The smaller fair comparison uses three trials and medians.
- The reported 8K sweep uses one sample per pixel for practical runtime; higher SPP is supported but was not part of that scaling experiment.
- The implementation is a CPU teaching/demo renderer, not a production GPU renderer.
- PPM outputs are generated locally but excluded from this public repository because they are large; PNG previews are retained.
- No open-source license has been added. Licensing should be selected and approved by the project collaborators before publication.

## License

No license is provided at this time. All rights and reuse decisions remain with the project collaborators until a license is approved.
