"""Generate dedicated scaling, efficiency, load-balance, and Amdahl graphs."""
import csv, glob, math, sys
from pathlib import Path
import matplotlib.pyplot as plt

if len(sys.argv) not in (4, 5):
    raise SystemExit("usage: analyze_experiments.py strong.csv weak.csv graph_directory [metrics_directory]")

strong = list(csv.DictReader(open(sys.argv[1], newline="")))
weak = list(csv.DictReader(open(sys.argv[2], newline=""))) if Path(sys.argv[2]).exists() else []
out = Path(sys.argv[3]); out.mkdir(parents=True, exist_ok=True)
metrics_dir = Path(sys.argv[4]) if len(sys.argv) == 5 else out

def resources(row):
    if row['mode'] == 'seq': return 1
    if row['mode'] == 'omp': return max(1, int(row['threads']))
    return max(1, int(row['compute_ranks']) * max(1, int(row['threads'])))

baseline = next((float(r['phase_seconds']) for r in strong if r['mode'] == 'seq'), None)
fig, axes = plt.subplots(2, 2, figsize=(11, 8)); axes = axes.ravel()
for mode in sorted({r['mode'] for r in strong}):
    rows = [r for r in strong if r['mode'] == mode]
    x = [resources(r) for r in rows]; y = [float(r['phase_seconds']) for r in rows]
    axes[0].plot(x, y, 'o-', label=mode)
    if baseline:
        axes[1].plot(x, [baseline/t for t in y], 'o-', label=mode)
        axes[2].plot(x, [baseline/t/n for t, n in zip(y, x)], 'o-', label=mode)
axes[0].set(title='8K phase wall time', xlabel='compute resources', ylabel='seconds')
axes[1].set(title='Measured speedup', xlabel='compute resources', ylabel='speedup')
axes[2].set(title='Parallel efficiency', xlabel='compute resources', ylabel='speedup / resources')
for a in axes[:3]: a.grid(True); a.legend()
for mode in ('static', 'hybrid'):
    rows = [r for r in strong if r['mode'] == mode]
    if rows: axes[3].plot([resources(r) for r in rows], [float(r['phase_seconds']) for r in rows], 'o-', label=mode)
axes[3].set(title='Fair static vs dynamic phase time', xlabel='compute resources', ylabel='seconds'); axes[3].grid(True); axes[3].legend()
fig.tight_layout(); fig.savefig(out/'strong_scaling.png', dpi=160); fig.savefig(out/'analysis_corrected.png', dpi=160); plt.close(fig)
plt.figure(figsize=(7, 5))
for mode in sorted({r['mode'] for r in strong}):
    rows=[r for r in strong if r['mode']==mode]
    if baseline: plt.plot([resources(r) for r in rows],[baseline/float(r['phase_seconds'])/resources(r) for r in rows],'o-',label=mode)
plt.xlabel('compute resources'); plt.ylabel('parallel efficiency'); plt.title('Parallel efficiency'); plt.grid(True); plt.legend(); plt.tight_layout(); plt.savefig(out/'parallel_efficiency.png',dpi=160); plt.close()
plt.figure(figsize=(7, 5))
for mode in ('static','hybrid'):
    rows=[r for r in strong if r['mode']==mode]
    if rows: plt.plot([resources(r) for r in rows],[float(r['phase_seconds']) for r in rows],'o-',label=mode)
plt.xlabel('compute resources'); plt.ylabel('phase seconds'); plt.title('Fair static versus dynamic scheduling'); plt.grid(True); plt.legend(); plt.tight_layout(); plt.savefig(out/'static_dynamic.png',dpi=160); plt.close()

if weak:
    plt.figure(figsize=(7, 5)); plt.plot([resources(r) for r in weak], [float(r['phase_seconds']) for r in weak], 'o-'); plt.xlabel('compute resources'); plt.ylabel('phase seconds'); plt.title('Weak scaling: proportional pixel workload'); plt.grid(True); plt.tight_layout(); plt.savefig(out/'weak_scaling_current.png', dpi=160); plt.close()

amdahl_rows=[]
if baseline:
    plt.figure(figsize=(7, 5));
    for mode in ('static', 'hybrid'):
        rows = [r for r in strong if r['mode'] == mode and resources(r) > 1]
        if not rows: continue
        measured=[]; fractions=[]; xs=[]
        for r in rows:
            n=resources(r); speed=baseline/float(r['phase_seconds']); f=(1/speed-1/n)/(1-1/n); fractions.append(max(0,min(1,f))); measured.append(speed); xs.append(n)
        f=sum(fractions)/len(fractions); curve=[1/(f+(1-f)/n) for n in xs]
        for n, measured_speedup, predicted_speedup in zip(xs, measured, curve): amdahl_rows.append({'mode':mode,'estimated_serial_fraction':f'{f:.6f}','compute_resources':n,'measured_speedup':f'{measured_speedup:.6f}','predicted_speedup':f'{predicted_speedup:.6f}'})
        plt.plot(xs, measured, 'o-', label=f'{mode} measured'); plt.plot(xs, curve, '--', label=f'{mode} Amdahl (f={f:.3f})')
    plt.xlabel('compute resources'); plt.ylabel('speedup'); plt.title('Amdahl measured and predicted speedup'); plt.grid(True); plt.legend(); plt.tight_layout(); plt.savefig(out/'amdahl_current.png', dpi=160); plt.close()
with open(out/'amdahl_summary.csv','w',newline='') as f:
    writer=csv.DictWriter(f,fieldnames=['mode','estimated_serial_fraction','compute_resources','measured_speedup','predicted_speedup']); writer.writeheader(); writer.writerows(amdahl_rows)

metric_files=glob.glob(str(metrics_dir/'strong8k_*_rank_metrics.csv'))
if metric_files:
    labels=[]; imbalance=[]
    for filename in metric_files:
        rows=list(csv.DictReader(open(filename))); times=[float(r['render_seconds']) for r in rows if float(r['render_seconds'])>0]
        if times: labels.append(Path(filename).stem.replace('_rank_metrics','')); imbalance.append(max(times)/min(times))
    if labels:
        plt.figure(figsize=(8,5)); plt.bar(labels, imbalance); plt.ylabel('max worker compute / min worker compute'); plt.title('Measured load balance'); plt.xticks(rotation=25, ha='right'); plt.tight_layout(); plt.savefig(out/'load_balance_current.png', dpi=160); plt.savefig(out/'load_balance.png', dpi=160); plt.close()
