"""Licensed, editable tracker compositions; no procedural song generation.

Source modules remain byte-identical in music-source/. Installed copies normalize
unused header fields and trim embedded PCM before the tracker mixer clips its sum.
Notes, patterns, sample durations/loops, envelopes, panning and timing stay intact.
"""
from pathlib import Path
import hashlib
import json
import struct

SOURCE = Path(__file__).resolve().parent / 'music-source'
METADATA = json.loads((SOURCE / 'sources.json').read_text())
TITLES = tuple(t['title'] for t in METADATA['tracks'])


def music(index):
    track = METADATA['tracks'][index]
    raw = (SOURCE / track['file']).read_bytes()
    if hashlib.sha256(raw).hexdigest() != track['sha256']:
        raise ValueError('Licensed music source changed: ' + track['file'])
    data = bytearray(raw)
    def u16(at): return struct.unpack_from('<H', data, at)[0]
    def u32(at): return struct.unpack_from('<I', data, at)[0]
    at = 60 + u32(60)
    for _ in range(u16(70)):
        at += u32(at) + u16(at + 7)
    output = bytearray(data[:at])
    for _ in range(u16(72)):
        header, count = u32(at), u16(at + 27)
        stride = u32(at + 29) if count else 0
        # Normalize ignored legacy FT2 editor bytes, keeping strict admission.
        instrument = bytearray(data[at:at + header])
        instrument[26] = 0
        output.extend(instrument)
        at += header
        headers = [bytearray(data[at + i * stride:at + (i + 1) * stride])
                   for i in range(count)]
        at += count * stride
        samples = []
        for sample in headers:
            length, start, loop = struct.unpack_from('<III', sample)
            wide = bool(sample[14] & 16)
            if sample[17] == 0xad:
                raise ValueError('Compressed XM sample is not PCM')
            sample[17] = 0
            step, mask, sign = (2, 65535, 32768) if wide else (1, 255, 128)
            original = previous = 0
            pcm = bytearray()
            for offset in range(at, at + length, step):
                delta = u16(offset) if wide else data[offset]
                original = (original + delta) & mask
                value = original - (mask + 1) if original & sign else original
                # Promote 8-bit PCM before attenuation, preserving its precision.
                value = int(value / 2) if wide else value * 128
                pcm.extend(struct.pack('<H', (value - previous) & 65535))
                previous = value
            if not wide:
                struct.pack_into('<III', sample, 0, length * 2, start * 2, loop * 2)
                sample[14] |= 16
            at += length
            samples.append(pcm)
        for sample in headers: output.extend(sample)
        for pcm in samples: output.extend(pcm)
    if at != len(data):
        raise ValueError('Unexpected trailing XM data: ' + track['file'])
    return bytes(output)


def credits(names):
    return ("Visions, parts I-VI (1998), by Tomasz Kucza (Magnesus / MaGness).\n"
            "Attribution: Tomasz Kucza / magory.net/music\n"
            "Source: " + METADATA['source'] + "\n"
            "License: Creative Commons Attribution 4.0 International (CC BY 4.0).\n"
            + METADATA['license_url'] + "\n"
            "See CC-BY-4.0.txt. No endorsement by the composer is implied.\n\n"
            "Changes: embedded sample PCM attenuated by 6.02 dB for tracker mixer\n"
            "headroom (8-bit samples promoted to 16-bit to retain precision);\n"
            "unused legacy header bytes normalized; filenames changed for the maps.\nComposition,\n"
            "patterns, instrument credits, panning and timing are unchanged.\n"
            "The original editable source modules are retained in the repository's\n"
            "examples/asterion-signal/music-source directory. These installed XM\n"
            "modules also remain fully editable in a tracker.\n\n"
            + "\n".join(f"{name}.xm: {TITLES[i]}" for i, name in enumerate(names)) + "\n")
