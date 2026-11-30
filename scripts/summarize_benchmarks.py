"""Calculate medians and derived speedup/efficiency from repeated raw CSVs."""
import csv, glob, statistics, sys
from pathlib import Path
if len(sys.argv) != 3: raise SystemExit("usage: summarize_benchmarks.py raw_directory output.csv")
files=glob.glob(str(Path(sys.argv[1]) / "trial_*.csv")); rows=[]
for name in files:
    rows.extend(csv.DictReader(open(name, newline="")))
groups={}
for row in rows: groups.setdefault((row['mode'],row['ranks']), []).append(row)
out=[]
for key, group in sorted(groups.items()):
    row=dict(group[0]); row['render_seconds']=f"{statistics.median(float(x['render_seconds']) for x in group):.6f}"
    for field in ('scene_seconds','bvh_seconds','phase_seconds','communication_seconds','worker_idle_seconds','dispatcher_wait_seconds','write_seconds'):
        row[field]=f"{statistics.median(float(x[field]) for x in group):.6f}"
    row['trials']=str(len(group)); out.append(row)
baseline=float(next(x['phase_seconds'] for x in out if x['mode']=='seq'))
for row in out:
    speed=baseline/float(row['phase_seconds']); threads=int(row['threads']); compute_ranks=int(row.get('compute_ranks', '1')); resources=1 if row['mode']=='seq' else threads if row['mode']=='omp' else compute_ranks*max(threads,1); row['parallel_resources']=str(resources); row['speedup']=f"{speed:.4f}"; row['parallel_efficiency']=f"{speed/resources:.4f}"
fields=list(out[0].keys())
with open(sys.argv[2],'w',newline='') as f:
    writer=csv.DictWriter(f,fieldnames=fields); writer.writeheader(); writer.writerows(out)
print(f"wrote {len(out)} median groups from {len(files)} trials to {sys.argv[2]}")
