"""Plot measured BVH versus brute-force render times."""
import csv, sys
import matplotlib.pyplot as plt
if len(sys.argv) != 3: raise SystemExit('usage: plot_bvh.py comparison.csv output.png')
rows=list(csv.DictReader(open(sys.argv[1], newline='')))
labels=['BVH' if i == 0 else 'Brute force' for i, _ in enumerate(rows)]; values=[float(r['render_seconds']) for r in rows]
plt.bar(labels, values); plt.ylabel('Measured render seconds'); plt.title('BVH versus brute-force intersection'); plt.grid(axis='y'); plt.tight_layout(); plt.savefig(sys.argv[2], dpi=160)
