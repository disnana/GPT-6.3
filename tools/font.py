"""Rebuild the bundled Japanese subset from Debian fonts-noto-cjk (fontTools)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
source = sys.argv[1] if len(sys.argv)>1 else "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
chars = set("".join(f.read_text(encoding="utf8") for f in root.glob("*.gd")))
points = sorted(ord(ch) for ch in chars if ord(ch)>126)
subprocess.run(["pyftsubset", source, "--font-number=0", "--unicodes=U+0020-007E,"+",".join(f"U+{n:04X}" for n in points),
                "--output-file="+str(root/"StarfallJP.otf"),"--name-IDs=0,1,2,3,4,5,6,13,14"],check=True)
