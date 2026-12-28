"""Summarize the original-ROM timing trace without modifying game assets."""
import collections
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
folder = root / "build/game-audit-2026-12-19"
result = []
for weapon in range(1, 11):
    raw = (folder / f"original-{weapon}.jsonl").read_bytes()
    rows = [json.loads(line) for line in raw.decode("utf-16" if raw.startswith(b"\xff\xfe") else "utf-8").splitlines()]
    shots = [row for i, row in enumerate(rows) if row["shots"] and (i == 0 or row["shots"] != rows[i - 1]["shots"])]
    intervals = collections.Counter(b["vblank"] - a["vblank"] for a, b in zip(shots, shots[1:]))
    item = dict(weapon=weapon, shots=rows[-1]["shots"], first=shots[0]["vblank"], intervals=dict(intervals))
    result.append(item)
print(json.dumps(result, indent=2))
(folder / "original-summary.json").write_text(json.dumps(result, indent=2) + "\n")
