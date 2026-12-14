"""Regenerate the native Japanese UI subset after changing any labels."""
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parent
chars = set(''.join(f.read_text(encoding='utf8') for f in root.glob('*.c')))
codes = ','.join(f'U+{ord(ch):04X}' for ch in sorted(chars) if ord(ch)>126)
subprocess.run(['pyftsubset','/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc',
                '--font-number=0','--unicodes=U+0020-007E,'+codes,
                '--output-file='+str(root/'Pilot.otf'),'--name-IDs=0,1,2,3,4,5,6,13,14'], check=True)
