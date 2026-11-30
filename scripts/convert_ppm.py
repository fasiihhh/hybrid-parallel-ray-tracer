"""Convert renderer PPM output to PNG for convenient viewing."""
import sys
from pathlib import Path
try:
    from PIL import Image
except ImportError as exc:
    raise SystemExit("Install Pillow with: sudo apt install python3-pil") from exc
if len(sys.argv) < 2:
    raise SystemExit("usage: convert_ppm.py input.ppm [output.png]")
for source_name in sys.argv[1:]:
    source = Path(source_name)
    target = Path(sys.argv[2]) if len(sys.argv) == 3 else source.with_suffix('.png')
    Image.open(source).save(target)
    print(f"converted {source} -> {target}")
    if len(sys.argv) == 3: break
