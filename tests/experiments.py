"""Beş ölçümü sırayla çalıştırır. Rapordaki kayıtların üzerine yazmaz."""
import os
import re
import subprocess
from pathlib import Path
from datetime import datetime

root = Path(__file__).resolve().parents[1]
exe = root / ("sistem.exe" if os.name == "nt" else "sistem")
out = root / "results" / datetime.now().strftime("%Y%m%d-%H%M%S")
out.mkdir(parents=True)
print(out, flush=True)
for number in range(1, 6):
    cfg = f"config/deney{number}.cfg"
    run = subprocess.run([exe, cfg, "--sample"], cwd=root, capture_output=True,
                         encoding="utf-8", check=True, timeout=75)
    text = run.stdout
    (out / f"deney{number}.txt").write_text(text, encoding="utf-8")
    if "Denge=OK" not in text or "Süre=60 sn" not in text or run.stderr:
        raise RuntimeError(cfg + " ölçümü doğrulanamadı. " + run.stderr)
    if number == 3 and not all(x in text for x in ("C1 -> C2", "C2 -> C1","Kurtarma:")):
        raise RuntimeError("Bekleme çevrimi gözlenmedi.")
    print(cfg, re.search(r"Verim=.*", text)[0], text.splitlines()[-1], flush=True)
