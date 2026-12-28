"""Bounded structural checker for embedded mono FT2 XM 1.04 authoring files.

Layout follows the XM reader shipped in pinned SLADE's thirdparty/dumb/it/readxm.c.
This checks the file, not decoder timing or audible playback equivalence.
"""
import struct

from png_profile import require


def validate(data):
    from asset_cache import xm_result
    return xm_result(data,lambda:_validate(data))


def _validate(data):
    def span(pos, size):
        require(0 <= pos <= len(data) and 0 <= size <= len(data) - pos, 'truncated XM structure')
        return data[pos:pos + size]

    def u16(pos):
        return struct.unpack('<H', span(pos, 2))[0]

    def u32(pos):
        return struct.unpack('<I', span(pos, 4))[0]

    require(336 <= len(data) <= 32 * 1024 * 1024, 'XM file size outside editor bounds')
    require(data[:17] == b'Extended Module: ' and data[37] == 26, 'invalid XM header')
    require(u16(58) == 0x104 and u32(60) == 276, 'expected standard XM 1.04 header')
    orders, restart, channels, patterns, instruments, flags, speed, bpm = struct.unpack_from('<8H', data, 64)
    require(1 <= orders <= 256 and restart < orders, 'invalid XM order/restart count')
    require(1 <= channels <= 32 and 1 <= patterns <= 256 and instruments <= 128, 'XM exceeds FT2 counts')
    require(flags in (0, 1) and 1 <= speed <= 31 and 32 <= bpm <= 255, 'invalid XM timing/flags')
    require(all(order < patterns for order in data[80:80 + orders]), 'XM order refers to missing pattern')
    pos = 336
    for _ in range(patterns):
        header = span(pos, 9)
        size, packing, rows, packed = struct.unpack('<IBHH', header)
        require(size == 9 and packing == 0 and 1 <= rows <= 256, 'invalid XM pattern header')
        pos += size
        pattern = span(pos, packed)
        pos += packed
        if not packed:
            continue  # An empty pattern is legal and contains implicit empty cells.
        cursor = 0
        for _ in range(rows * channels):
            require(cursor < packed, 'truncated XM pattern cells')
            first = pattern[cursor]
            cursor += 1
            cell = [0] * 5
            if first & 128:
                require(not first & 96, 'reserved XM packed-cell bits')
                for field in range(5):
                    if first & (1 << field):
                        require(cursor < packed, 'truncated XM packed cell')
                        cell[field] = pattern[cursor]
                        cursor += 1
            else:
                require(cursor + 4 <= packed, 'truncated XM unpacked cell')
                cell = [first, *pattern[cursor:cursor + 4]]
                cursor += 4
            note, instrument, volume, effect, parameter = cell
            require(note <= 97 and instrument <= instruments, 'invalid XM note/instrument')
            require(volume == 0 or 0x10 <= volume <= 0x50 or 0x60 <= volume <= 0xff, 'unsupported XM volume command')
            require(effect <= 0x11 or effect in (0x14, 0x15, 0x19, 0x1b, 0x1d, 0x21), 'non-FT2 XM effect')
            if effect == 0x21:
                require(parameter >> 4 in (1, 2), 'non-FT2 extra-fine slide')
        require(cursor == packed, 'extra XM pattern bytes')
    sample_count = 0
    for _ in range(instruments):
        size = u32(pos)
        require(29 <= size <= 263, 'invalid FT2 instrument header size')
        header = span(pos, size)
        count = u16(pos + 27)
        require(header[26] == 0 and count <= 16, 'non-FT2 instrument type/sample count')
        if count:
            require(size >= 243 and u32(pos + 29) == 40, 'invalid XM sampled-instrument header')
            require(all(index < count for index in header[33:129]), 'invalid XM note/sample mapping')
            for points_offset, count_offset, sustain_offset, loop_offset, type_offset in (
                (129, 225, 227, 228, 233), (177, 226, 230, 231, 234)
            ):
                nodes, mode = header[count_offset], header[type_offset]
                require(nodes <= 12 and mode <= 7 and (nodes > 0 or mode == 0), 'invalid XM envelope')
                points = [struct.unpack_from('<HH', header, points_offset + 4 * i) for i in range(nodes)]
                require(all(value <= 64 for _, value in points), 'XM envelope value exceeds 64')
                require(all(points[i][0] < points[i+1][0] for i in range(nodes - 1)), 'XM envelope times must increase')
                if mode & 2:
                    require(header[sustain_offset] < nodes, 'invalid XM sustain point')
                if mode & 4:
                    require(header[loop_offset] <= header[loop_offset + 1] < nodes, 'invalid XM envelope loop')
            require(header[235] <= 3 and header[237] <= 15 and header[238] <= 63, 'invalid FT2 auto vibrato')
        pos += size
        lengths = []
        for _ in range(count):
            sample = span(pos, 40)
            length, start, loop = struct.unpack_from('<III', sample)
            mode = sample[14]
            require(mode in (0, 1, 2, 16, 17, 18), 'XM samples must be mono 8/16-bit PCM')
            require(sample[12] <= 64 and sample[17] == 0, 'unsupported XM sample volume/encoding')
            require(not mode & 16 or not (length | start | loop) & 1, 'misaligned 16-bit XM sample')
            if mode & 3:
                require(loop > 0 and start + loop <= length, 'XM loop outside sample')
            lengths.append(length)
            pos += 40
        for length in lengths:
            span(pos, length)
            pos += length
        sample_count += count
    require(pos == len(data), 'XM trailing extensions are outside the FT2 profile')
    return {'channels': channels, 'patterns': patterns, 'instruments': instruments, 'samples': sample_count}
