"""Gerçek süreçle kısa doğrulama. Yalnızca Python standart kitaplığı gerekir."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import re
import subprocess

root = Path(__file__).resolve().parents[1]
exe = root / ("sistem.exe" if os.name == "nt" else "sistem")


def run(cfg, mode="--quiet", invalid=False):
    with TemporaryDirectory() as folder:
        path = Path(folder) / "test.cfg"
        path.write_text(cfg, encoding="utf-8")
        args = [exe, path] + ([mode] if mode else [])
        p = subprocess.run(args, cwd=root, capture_output=True, encoding="utf-8", timeout=6)
    if invalid:
        assert p.returncode == 2 and p.stderr, p
        return
    assert p.returncode == 0 and "Denge=OK" in p.stdout, p
    for adds, gets, left, peak, capacity in re.findall(
            r"yazma=(\d+) okuma=(\d+) kalan=(\d+) tepe=(\d+) kapasite=(\d+)",p.stdout):
        assert int(adds) - int(gets) == int(left) <= int(peak) <= int(capacity)
    return p.stdout


for n in range(1, 6):
    cfg = (root / f"config/deney{n}.cfg").read_text(encoding="utf-8")
    text = run(cfg.replace("t:60", "t:1"))
    assert f"Kilitlenme={int(n == 3)} " in text
    assert int(re.search(r"Tamamlanan=(\d+)", text)[1]) > 0
    if n == 3:
        assert "C1 -> C2" in text and "C2 -> C1" in text and "Kurtarma:" in text
    print("OK deney", n)

# Tek bir tampon ve tam kayıt ile her okunan değeri yazma sırası ile karşılaştır.
simple = "A[1]\nt:1\nP1>A\nP2>A\nA>C1\nP1:2\nP2:3\nC1:12\n"
text = run("\ufeff // açıklama\n" + simple, "")
writes = re.findall(r"A üretti: (\d+)", text)
reads = re.findall(r"A tüketti: (\d+)", text)
assert reads and writes[:len(reads)] == reads and "dolu" in text
print("OK FIFO, kapasite 1, UTF-8 BOM, dolu tampon")

# Hiçbir dış üretici yok. Her iki taraf da boş kuyrukta bekler.
closed = run("A[2]\nB[2]\nt:1\nA>C1>B\nB>C2>A\nA>C3\n")
assert "Kilitlenme=1 " in closed and "Kurtarma:" not in closed
stall = run("A[1]\nt:1\nA>C1\nA>C2\nA>C3\n")
assert "ÇevrimsizTıkanma=1" in stall and "Kilitlenme=0" in stall
print("OK doğal çevrim, çevrimsiz tıkanma ve zamanında kapanış")

for bad in ["A[0]", "B[2]\nB[2]", "P1>A", "t:-5", "P3>B", "A>C4>A",
            "P3:3", "P1:1", "A>C4>Q", "P9:0", "deadlock:P1,C1", "X"]:
    run(simple + bad, invalid=True)
run("A[1]\nt:1\nP1>A\nA>C1", invalid=True)
print("OK 13 hatalı yapılandırma")
