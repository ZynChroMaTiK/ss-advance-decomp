"""Repair only the verified03384 entry imported before the literal-pool fix.

This changes catalogue boundaries, never ROM bytes or matching results. The
subsequent decomp.wtf compile_and_diff must independently establish a match.
"""
import hashlib
import json
from pathlib import Path
import decomp  # Workspace driver initializes pinned engine/toolchain paths.
from decompnet.app.engine import RomNetwork
from decompnet.rom import gba, gba_candidates

root = Path(__file__).resolve().parents[1]
net = RomNetwork(root / "decomp/.decomp/decomp.db", root / "decomp")
slug = json.loads((root / "decomp/project.json").read_text())["slug"]
project = net._project(slug)
rom = (root / "orig/SSA.gba").read_bytes()
assert hashlib.sha1(rom).hexdigest() == "4ff48d8c18b70a5184758f1917343ae85a70858e"
fn = net._function("sub_08003384", slug)
assert fn["vram"] == 0x08003384 and fn["rom_offset"] == 0x3384
assert fn["size"] in (26, 32)
assert bytes(fn["target"]) == rom[0x3384:0x3384 + fn["size"]]
literals = gba_candidates.literal_words(rom, [fn["vram"]])
assert 0x33A0 in literals and rom[0x339E:0x33A0] == b"\0\0"
following = net.store.one("SELECT vram FROM functions WHERE project_id=? AND vram>? ORDER BY vram LIMIT 1",
                          project["id"], fn["vram"])
assert following["vram"] == 0x080033A4
if fn["size"] == 26:
    assert fn["status"] != "matched"
    code = rom[0x3384:0x33A4]
    with net.store.tx() as db:
        db.execute("UPDATE functions SET size=32,n_insns=16,target=?,relocs=?,seed=NULL,best_score=NULL WHERE id=?",
                   (code, json.dumps(gba._refs(code, fn["vram"], literals, 0x3384)), fn["id"]))
        db.execute("UPDATE symbols SET size=32 WHERE project_id=? AND name=?", (project["id"], fn["name"]))
    agent, _ = net.local_agent("codex-session")
    net.add_note(agent, slug, "Verified03384 extent repaired26->32: include zero alignment at339E and referenced literal33A0; original ROM unchanged. Previous score300 used truncated target and is not a match. Re-run compile_and_diff.", fn["name"])
print("Verified sub_08003384 catalogue extent:32 bytes; matching remains independently judged.")
