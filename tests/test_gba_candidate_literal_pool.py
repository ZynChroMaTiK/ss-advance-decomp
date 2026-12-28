"""Exercise the actual decomp.wtf importer with tiny Thumb fixtures.

Only storage is replaced: decoding, boundary detection and relocations use the
pinned engine. No project database or original ROM is modified by this test.
"""
from contextlib import contextmanager
from pathlib import Path
from types import SimpleNamespace
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import decomp
from decompnet.app.engine import RomNetwork
from decompnet.rom.symbols import SymbolTable


class Store:
    def __init__(self, limit):
        self.limit, self.inserted = limit, None

    def one(self, query, *args):
        return {"vram": self.limit}

    @contextmanager
    def tx(self):
        yield self

    def execute(self, query, args):
        if query.startswith("INSERT INTO functions"):
            self.inserted = args


def check(code, expected, limit=None):
    address = 0x080000C0
    store = Store(address + (len(code) if limit is None else limit))
    engine = SimpleNamespace(store=store, _rom=lambda p: (bytes(0xC0) + code, None),
                             _event=lambda *args: None, _xrefs={}, _ops={})
    RomNetwork._add_gba_function(engine, SimpleNamespace(id=1), {"id": 1},
                                {"vram": address - 4, "name": "previous", "unit": "rom"},
                                address, "candidate", SymbolTable())
    assert store.inserted[2] == expected, (store.inserted[2], expected)
    assert store.inserted[4] == code[:expected]


rom = (decomp.ROOT / "orig/SSA.gba").read_bytes()
checkpoint = rom[0x3384:0x33A4]
check(checkpoint, 32)
check(checkpoint[:26] + b"\x01\xff" + checkpoint[28:], 26)
check(checkpoint, 26, 26)
check(checkpoint, 26, 28)
check(bytes.fromhex("0048704718430003"), 8)  # Already aligned pool.
check(bytes.fromhex("7047000018430003"), 2)  # Unreferenced trailing data.
check(bytes.fromhex("01480249704700001843000320430003"), 16)  # Two literals.
print("PASS 7 actual GBA importer cases: aligned/padded pools, nonzero gaps, next-function bounds and unreferenced data")
