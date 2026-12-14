"""Run standalone benchmarks in a disposable project, outside Godot imports."""
import os
from pathlib import Path
import shutil
from statistics import median
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SIZES = (24, 120, 500, 2000)


def run(cmd, cwd):
    log = subprocess.check_output(cmd, cwd=cwd, text=True)
    rows = {n: [] for n in SIZES}
    for line in log.splitlines():
        if line.startswith("RESULT "):
            _, n, us, *checksum = line.split()
            rows[int(n)].append((float(us), tuple(map(float, checksum))))
    for n, samples in rows.items():
        if len(samples) != 8 or any(len(c) != 3 or c != samples[0][1] for _, c in samples):
            raise AssertionError(f"missing or unstable result for {n}: {samples}")
    return rows


def main():
    godot = os.getenv("GODOT", "godot")
    rustc = os.getenv("RUSTC", "rustc")
    with TemporaryDirectory() as folder:
        work = Path(folder)
        (work / "project.godot").write_text("config_version=5\n")
        shutil.copyfile(HERE / "steering.gd", work / "steering.gd")
        binary = work / ("bench.exe" if os.name == "nt" else "bench")
        for command in (godot, rustc):
            subprocess.run([command, "--version"], check=True)
        subprocess.run([rustc, "-O", str(HERE / "steering.rs"), "-o", str(binary)], check=True)
        gd = run([godot, "--headless", "--script", "steering.gd"], work)
        rs = run([str(binary)], work)
    print("pilots    GDScript us    Rust us    ratio     max checksum delta")
    for n in SIZES:
        g, r = (median(us for us, _ in rows[n][1:]) for rows in (gd, rs))
        delta = max(abs(a-b) for a, b in zip(gd[n][0][1], rs[n][0][1]))
        if not delta <= 0.0001:
            raise AssertionError(f"{n}: checksum mismatch {gd[n][0]} vs {rs[n][0]}")
        print(f"{n:6} {g:14.3f} {r:10.3f} {g/r:8.2f}x {delta:22.9f}")


if __name__ == "__main__":
    main()
