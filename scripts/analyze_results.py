"""Create scaling, load-balance, and Amdahl plots from measured CSV data only."""
import csv, sys
from pathlib import Path
try:
    import matplotlib.pyplot as plt
except ImportError:
    raise SystemExit("Install matplotlib: python -m pip install matplotlib")
if len(sys.argv) != 3: raise SystemExit("usage: analyze_results.py results.csv output.png")
rows=list(csv.DictReader(open(sys.argv[1], newline="")))
if not rows: raise SystemExit("No measured rows found")
fig, ax=plt.subplots(2,2,figsize=(11,8)); ax=ax.ravel()
for mode in sorted({r['mode'] for r in rows}):
    rr=[r for r in rows if r['mode']==mode]; x=[int(r['ranks']) for r in rr]; y=[float(r['phase_seconds']) for r in rr]
    ax[0].plot(x,y,'o-',label=mode)
    if mode in ('static','hybrid'):
        base=y[0]; ax[1].plot(x,[base/t for t in y],'o-',label=mode)
ax[0].set(title='Strong scaling: measured time',xlabel='MPI ranks',ylabel='seconds'); ax[1].set(title='Strong scaling: measured speedup',xlabel='MPI ranks',ylabel='speedup')
for a in ax[:2]: a.grid(True); a.legend()
for mode in ('static','hybrid'):
    rr=[r for r in rows if r['mode']==mode]
    if rr: ax[2].plot([int(r['ranks']) for r in rr],[float(r['phase_seconds']) for r in rr],'o-',label=mode)
ax[2].set(title='Static vs dynamic tile dispatch',xlabel='MPI ranks',ylabel='seconds'); ax[2].grid(True); ax[2].legend()
static=[r for r in rows if r['mode']=='static']
if static:
    base=float(static[0]['phase_seconds']); x=[int(r['ranks']) for r in static]; measured=[base/float(r['phase_seconds']) for r in static]
    ax[3].plot(x,measured,'o-',label='static measured')
    ax[3].plot(x,x,'--',label='ideal linear')
    ax[3].set(title='Amdahl view: MPI static scaling',xlabel='MPI ranks',ylabel='speedup'); ax[3].grid(True); ax[3].legend()
else: ax[3].text(.1,.5,'Run static MPI measurements for Amdahl analysis')
fig.tight_layout(); Path(sys.argv[2]).parent.mkdir(parents=True,exist_ok=True); fig.savefig(sys.argv[2],dpi=160)
