param([string]$Exe = '.\build\raytracer.exe')
$data='results\benchmarks'; $graphs='results\graphs'; New-Item -ItemType Directory -Force $data,$graphs | Out-Null
$csv="$data\benchmarks.csv"
'mode,scene,ranks,compute_ranks,threads,width,height,spp,scene_seconds,bvh_seconds,phase_seconds,render_seconds,communication_seconds,worker_idle_seconds,dispatcher_wait_seconds,write_seconds,primitives' | Set-Content $csv
foreach ($mode in @('seq','omp')) { & $Exe --mode $mode --scene complex --threads 4 --width 640 --height 360 --spp 1 --output ("$data\$mode.ppm") --csv $csv --metrics ("$data\$mode`_rank_metrics.csv") }
& mpiexec -n 4 $Exe --mode static --scene complex --threads 2 --width 640 --height 360 --spp 1 --tile 32 --output "$data\static.ppm" --csv $csv --metrics "$data\static_rank_metrics.csv"
& mpiexec -n 5 $Exe --mode hybrid --scene complex --threads 2 --width 640 --height 360 --spp 1 --tile 32 --output "$data\hybrid.ppm" --csv $csv --metrics "$data\hybrid_rank_metrics.csv"
Write-Host "Measured results written to $csv. Run: python scripts/plot_benchmarks.py $csv $graphs/scaling.png"
