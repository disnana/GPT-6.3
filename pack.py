"""Embed the runtime resources so launching the exe never depends on cwd."""
from pathlib import Path

with Path("assets.c").open("w", encoding="ascii") as f:
    for path, symbol in [("Temple.ttf","typeface"), ("glyphs.txt","alphabet"),
                         ("world.vs","vertex"), ("world.fs","material"),
                         ("sky.fs","sky_code"), ("post.fs","post_code")]:
        data=Path(path).read_bytes()
        if path.endswith(".ttf"):
            f.write(f"const int typeface_length={len(data)};\n")
        f.write(f"const unsigned char {symbol}[]={{\n")
        for pos in range(0,len(data),32):
            f.write(",".join(map(str,data[pos:pos+32]))+",\n")
        f.write("0};\n")
