"""Plot measured CSV rows. No data is invented by this script."""
import csv, sys
from pathlib import Path
try:
    import matplotlib.pyplot as plt
except ImportError:
    raise SystemExit("Install matplotlib: python -m pip install matplotlib")
if len(sys.argv) != 3: raise SystemExit("usage: plot_benchmarks.py results.csv output.png")
rows=list(csv.DictReader(open(sys.argv[1], newline="")))
if not rows: raise SystemExit("CSV contains no measured rows")
for mode in sorted({r['mode'] for r in rows}):
    x=[int(r['ranks']) for r in rows if r['mode']==mode]; y=[float(r['render_seconds']) for r in rows if r['mode']==mode]
    plt.plot(x,y,'o-',label=mode)
plt.xlabel('MPI ranks'); plt.ylabel('Measured seconds'); plt.title('Ray tracer scaling (measured)'); plt.grid(True); plt.legend(); plt.tight_layout(); plt.savefig(sys.argv[2],dpi=160)
