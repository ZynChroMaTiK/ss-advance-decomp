"""Check recovered allocator C against complete ROM calls (not the PC heap).

Only valid checkpoint indices are exercised: the original has no bounds guards.
Address fields stay uint32 values and are never dereferenced by these helpers.
"""
from pathlib import Path
import ctypes as C
import hashlib
import json
import random
import struct
import subprocess

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP

ROOT = Path(__file__).resolve().parents[1]
ROM = (ROOT / "orig/SSA.gba").read_bytes()
assert hashlib.sha1(ROM).hexdigest() == "4ff48d8c18b70a5184758f1917343ae85a70858e"
BUILD = ROOT / "build/native-tests/recovered-memory-arena"
BUILD.mkdir(parents=True, exist_ok=True)
SOURCES = {
    0x08003348: "recovered/memory_arena_initialize.c",
    0x08003384: "recovered/memory_arena_checkpoint_low.c",
    0x080033D8: "recovered/memory_arena_allocate_low.c",
    0x080033FC: "recovered/memory_arena_checkpoint_high.c",
    0x080033A4: "recovered/memory_arena_restore_low.c",
    0x0800341C: "recovered/memory_arena_restore_high.c",
    0x08003444: "recovered/memory_arena_allocate_high.c",
}
ALLOCATORS = (0x080033D8, 0x08003444)
(BUILD / "types.h").write_text("#include <stdint.h>\ntypedef uint32_t u32;\ntypedef uint8_t u8;\n")
(BUILD / "shim.c").write_text(
    '#include "' + (ROOT / SOURCES[0x080033D8]).as_posix() + '"\n'
    "MemoryArena *D_03004318;\n"
    "_Static_assert(sizeof(MemoryArena)==80, \"GBA arena layout\");\n"
    "void bind_arena(void *p) { D_03004318=p; }\n"
    "uintptr_t arena_address(void) { return (uintptr_t)D_03004318; }\n"
)
subprocess.run([
    "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic",
    "-shared", "-fPIC", "-fsanitize=undefined", "-fno-sanitize-recover=all",
    "-include", str(BUILD / "types.h"), str(BUILD / "shim.c"),
    *(str(ROOT / path) for address, path in SOURCES.items() if address != 0x080033D8),
    "-o", str(BUILD / "arena.so"),
], check=True)
lib = C.CDLL(str(BUILD / "arena.so"))
lib.bind_arena.argtypes = [C.c_void_p]
lib.bind_arena.restype = None
lib.arena_address.restype = C.c_size_t
for address in SOURCES:
    fn = getattr(lib, f"sub_{address:08X}")
    fn.argtypes = [C.c_uint32, C.c_uint32] if address == 0x08003348 else (
        [C.c_uint32] if address in ALLOCATORS else [])
    fn.restype = C.c_uint32 if address in ALLOCATORS else None

uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
for address, size in ((0x08000000, len(ROM)), (0x02000000, 0x10000), (0x03000000, 0x10000)):
    uc.mem_map(address, size)
uc.mem_write(0x08000000, ROM)
BASE, STOP = 0x02000100, 0x087FF000
uc.mem_write(0x03004318, struct.pack("<I", BASE + 16))
# Compare the entire header and both surrounding canaries after every call.
storage = (C.c_uint32 * 28)()
lib.bind_arena(C.addressof(storage) + 16)
rng = random.Random(0x3348)
report = {
    "scope": "Recovered GBA C, not native Windows heap integration",
    "rom_sha1": hashlib.sha1(ROM).hexdigest(),
    "rom_comparisons": {f"{address:08X}": 0 for address in SOURCES},
    "nested_high_checkpoint_sequences": 0,
    "nested_low_checkpoint_sequences": 0,
    "initialized_mixed_checkpoint_sequences": 0,
    "ubsan": True,
}


def load(raw):
    assert len(raw) == C.sizeof(storage)
    C.memmove(C.addressof(storage), bytes(raw), len(raw))
    uc.mem_write(BASE, bytes(raw))


def call(address, argument=None, *, region=storage, region_address=BASE,
         expected_arena=BASE + 16, second_argument=None):
    fn = getattr(lib, f"sub_{address:08X}")
    if second_argument is not None:
        result = fn(argument, second_argument)
        uc.reg_write(UC_ARM_REG_R1, second_argument)
    else:
        result = fn(argument) if argument is not None else fn()
    uc.reg_write(UC_ARM_REG_R0, 0 if argument is None else argument)
    uc.reg_write(UC_ARM_REG_SP, 0x03007F00)
    uc.reg_write(UC_ARM_REG_LR, STOP | 1)
    uc.emu_start(address | 1, STOP, count=1000)
    assert uc.reg_read(UC_ARM_REG_PC) == STOP, hex(address)
    assert bytes(region) == bytes(uc.mem_read(region_address, C.sizeof(region))), hex(address)
    assert struct.unpack("<I", uc.mem_read(0x03004318, 4))[0] == expected_arena
    assert lib.arena_address() == C.addressof(region) + expected_arena - region_address
    if address in ALLOCATORS:
        assert result == uc.reg_read(UC_ARM_REG_R0), (hex(address), argument)
    report["rom_comparisons"][f"{address:08X}"] += 1


sizes = (0, 1, 2, 3, 4, 5, 7, 8, 0x7FFFFFFF, 0xFFFFFFFC, 0xFFFFFFFD, 0xFFFFFFFE, 0xFFFFFFFF)
for address in SOURCES:
    if address == 0x08003348:
        continue
    for index in range(4096):
        raw = bytearray(rng.randbytes(C.sizeof(storage)))
        raw[16 + 0x0D] = index % 8 if address == 0x08003384 else 1 + index % 8
        raw[16 + 0x0E] = index % 8 if address == 0x080033FC else 1 + index % 8
        load(raw)
        size = sizes[index] if index < len(sizes) else rng.getrandbits(32)
        call(address, size if address in ALLOCATORS else None)

for index in range(512):
    raw = bytearray(rng.randbytes(C.sizeof(storage)))
    raw[16 + 0x0E] = 0
    load(raw)
    initial_high, initial_available = storage[5], storage[6]
    depth = 1 + index % 8
    for _ in range(depth):
        call(0x080033FC)
        call(0x08003444, rng.getrandbits(32))
    for _ in range(depth):
        call(0x0800341C)
    assert storage[5] == initial_high and storage[6] == initial_available
    assert bytes(storage)[16 + 0x0E] == 0
    report["nested_high_checkpoint_sequences"] += 1

for index in range(512):
    raw = bytearray(rng.randbytes(C.sizeof(storage)))
    raw[16 + 0x0D] = 0
    load(raw)
    initial_low, initial_available = storage[4], storage[6]
    depth = 1 + index % 8
    for _ in range(depth):
        call(0x08003384)
        call(0x080033D8, rng.getrandbits(32))
    for _ in range(depth):
        call(0x080033A4)
    assert storage[4] == initial_low and storage[6] == initial_available
    assert bytes(storage)[16 + 0x0D] == 0
    report["nested_low_checkpoint_sequences"] += 1

# Initialization writes through an aligned GBA address. Reserve a low host page
# without replacing any existing mapping, and map that same numeric address in
# Unicorn. No pointer truncation or host-only initializer substitute is needed.
libc = C.CDLL(None, use_errno=True)
libc.mmap.argtypes = [C.c_void_p, C.c_size_t, C.c_int, C.c_int, C.c_int, C.c_long]
libc.mmap.restype = C.c_void_p
libc.munmap.argtypes = [C.c_void_p, C.c_size_t]
page_address = libc.mmap(0x02010000, 4096, 3, 0x22 | 0x100000, -1, 0)
assert page_address == 0x02010000, (page_address, C.get_errno())
uc.mem_map(page_address, 4096)
page = (C.c_uint8 * 4096).from_address(page_address)
init_sizes = (*sizes, 79, 80, 81, 82, 83, 84, 4096)


def initialize(index, size):
    raw = rng.randbytes(len(page))
    C.memmove(page_address, raw, len(raw))
    uc.mem_write(page_address, raw)
    # Start with a different selected arena, proving that initialization rebinds
    # the global as well as updating the header at the rounded-up address.
    lib.bind_arena(C.addressof(storage) + 16)
    uc.mem_write(0x03004318, struct.pack("<I", BASE + 16))
    base = page_address + 16 + index % 64
    aligned = (base + 3) & ~3
    call(0x08003348, base, second_argument=size, region=page,
         region_address=page_address, expected_arena=aligned)
    return aligned


try:
    for index in range(4096):
        initialize(index, init_sizes[index] if index < len(init_sizes) else rng.getrandbits(32))

    for index in range(512):
        aligned = initialize(index, 2048)
        initial = bytes(page)
        depth = 1 + index % 8
        def step(address, amount=None):
            call(address, amount, region=page, region_address=page_address,
                 expected_arena=aligned)
        for _ in range(depth):
            step(0x08003384)
            step(0x080033FC)
            step(0x080033D8, rng.randrange(64))
            step(0x08003444, rng.randrange(64))
        for _ in range(depth):
            # Restore the two ends in both orders; each must credit only its
            # own released bytes while the other end's checkpoints remain live.
            restores = (0x080033A4, 0x0800341C)
            for address in restores if index % 2 else reversed(restores):
                step(address)
        offset = aligned - page_address
        assert bytes(page)[offset:offset + 16] == initial[offset:offset + 16]
        report["initialized_mixed_checkpoint_sequences"] += 1
finally:
    lib.bind_arena(C.addressof(storage) + 16)
    assert libc.munmap(page_address, 4096) == 0

report["total_rom_comparisons"] = sum(report["rom_comparisons"].values())
report["source_sha256"] = {
    path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest()
    for path in (*SOURCES.values(), "tests/test_recovered_memory_arena_rom.py")
}
(ROOT / "analysis/recovered-memory-arena-validation.json").write_text(json.dumps(report, indent=2) + "\n")
print(json.dumps(report, indent=2))
