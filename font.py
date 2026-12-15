from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont

chars=set(''.join(p.read_text() for p in [*Path('.').glob('*.c'), *Path('.').glob('patterns_*.rs')]))
chars=sorted(c for c in chars.union(map(chr,range(32,127))) if c.isprintable() or c=='　')
font=TTFont('/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc',fontNumber=0)
text=''.join(c for c in chars if ord(c) in font.getBestCmap())
Path('glyphs.txt').write_text(text)
s=subset.Subsetter()
s.populate(text=text)
s.subset(font)
font.save('Temple.ttf')
