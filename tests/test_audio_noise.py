"""Original noise pitch lookup plus host clock/LFSR regression.

Only the pitch mapping is a ROM differential check. Hardware clock divisors
follow SOUND4CNT_H; host oscillator phase/filtering is not a hardware capture.
"""
from pathlib import Path
import ctypes as C
import hashlib
import json
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                              UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC)

r = Path(__file__).resolve().parents[1]
rom = (r / 'orig/SSA.gba').read_bytes()
assert hashlib.sha1(rom).hexdigest() == '4ff48d8c18b70a5184758f1917343ae85a70858e'
b = r / 'build/native-tests'
b.mkdir(parents=True, exist_ok=True)
subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                '-shared', '-fPIC', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                '-I', str(r / 'include'), str(r / 'tests/audio_wave_oracle.c'),
                '-o', str(b / 'libssa_audio_noise.so')], check=True)
lib = C.CDLL(str(b / 'libssa_audio_noise.so'))
data = (C.c_uint8 * len(rom)).from_buffer_copy(rom)
pitch = lib.ssa_test_noise_register
pitch.argtypes = [C.POINTER(C.c_uint8), C.c_int, C.c_uint]
pitch.restype = C.c_uint
note = lib.ssa_test_noise_note
note.argtypes = [C.POINTER(C.c_uint8)] + [C.c_uint] * 4 + [C.c_int] * 2 + [C.c_uint, C.POINTER(C.c_double)]
note.restype = C.c_int

uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
uc.mem_map(0x08000000, len(rom))
uc.mem_write(0x08000000, rom)
uc.mem_map(0x03000000, 0x10000)
stop = 0x087ff000
comparisons = 0
for key in range(256):
    for fraction in (0, 1, 64, 128, 255):
        uc.reg_write(UC_ARM_REG_R0, 4)
        uc.reg_write(UC_ARM_REG_R1, key)
        uc.reg_write(UC_ARM_REG_R2, fraction)
        uc.reg_write(UC_ARM_REG_SP, 0x03007f00)
        uc.reg_write(UC_ARM_REG_LR, stop | 1)
        uc.emu_start(0x080c4881, stop, count=100)
        assert uc.reg_read(UC_ARM_REG_PC) == stop
        assert pitch(data, key, fraction) == uc.reg_read(UC_ARM_REG_R0), (key, fraction)
        comparisons += 1

# Independent divider reference read from the address actually loaded by ROM.
table = struct.unpack_from('<I', rom, 0xc48b4)[0] - 0x08000000
assert table == 0x3e8f2c
samples = cases = multi_shift = 0
rates = (8000, 22050, 24000, 44100, 48000, 96000)
for voice in range(6, 10):
    assert rom[0x3e969c + voice * 12] == 12
    for key in (0, 20, 21, 36, 60, 79, 80, 127):
        for rate in rates:
            for width in (0, 1):
                for bend, tune in ((0, 0), (-64, -64), (63, 63)):
                    count = 2048
                    out = (C.c_double * (count * 3))()
                    assert note(data, voice, key, rate, width, bend, tune, count, out) == 1
                    effective_key = (key * 64 + bend * 2 + tune) // 64
                    reg = rom[table + max(0, min(59, effective_key - 21))]
                    divisor = reg & 7
                    period = rate * (divisor * 2 if divisor else 1) * 2 ** (reg >> 4)
                    phase, shift = 0, 0x7fff
                    for i in range(count):
                        transitions, phase = divmod(phase + 524288, period)
                        multi_shift += transitions > 1
                        for _ in range(transitions):
                            feedback = (shift & 1) ^ ((shift >> 1) & 1)
                            shift = (shift >> 1) | (feedback << 14)
                            if width:
                                shift = (shift & ~64) | (feedback << 6)
                        expected = [1 if shift & 1 else -1, shift, phase]
                        assert list(out[i*3:i*3+3]) == expected, (voice, key, rate, width, bend, tune, i)
                    samples += count
                    cases += 1
assert multi_shift > 0
changes = lib.ssa_test_noise_changes
changes.argtypes = [C.POINTER(C.c_uint8)] + [C.c_uint] * 3 + [C.POINTER(C.c_uint8), C.POINTER(C.c_double)]
changes.restype = C.c_int
change_checks = 0
# Large up/down jumps and smooth sweeps retain the polynomial, but never
# replay elapsed low-frequency time at the new higher frequency.
keys = list(range(128)) + list(reversed(range(128))) + [0] * 32 + [127] * 32
keys *= 4
key_data = (C.c_uint8 * len(keys))(*keys)
for rate in rates:
    for width in (0, 1):
        out = (C.c_double * (len(keys) * 3))()
        assert changes(data, rate, width, len(keys), key_data, out) == 1
        phase, shift = 0, 0x7fff
        for i, key in enumerate(keys):
            reg = rom[table + max(0, min(59, key - 21))]
            divisor = reg & 7
            period = rate * (divisor * 2 if divisor else 1) * 2 ** (reg >> 4)
            transitions, phase = divmod(phase % period + 524288, period)
            assert transitions <= 66
            for _ in range(transitions):
                feedback = (shift & 1) ^ ((shift >> 1) & 1)
                shift = (shift >> 1) | (feedback << 14)
                if width:
                    shift = (shift & ~64) | (feedback << 6)
            assert list(out[i*3:i*3+3]) == [1 if shift & 1 else -1, shift, phase]
            change_checks += 1
report = {'result': 'pass', 'noise_pitch_rom_comparisons': comparisons,
          'noise_note_cases': cases, 'noise_sample_checks': samples,
          'multiple_shift_samples': multi_shift, 'output_rates': rates,
          'changing_pitch_sample_checks': change_checks,
          'rom_noise_instruments': [6, 7, 8, 9], 'sanitizers': 'UBSan',
          'test_only_arm_execution': True, 'physical_listening_tested': False,
          'hardware_reference': 'https://raw.githubusercontent.com/mgba-emu/gbatek/master/gba.md#gbasoundchannel4noise',
          'source_sha256': {str(p.relative_to(r)): hashlib.sha256(p.read_bytes()).hexdigest()
                            for p in (r/'src/audio.c', r/'tests/audio_wave_oracle.c', Path(__file__))}}
(r / 'analysis/audio-noise-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report))
