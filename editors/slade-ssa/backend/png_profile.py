"""SSA indexed-png-v1 codec. Pixel indices never pass through RGB conversion."""
import struct
import zlib

SIGNATURE = b'\x89PNG\r\n\x1a\n'
MAX_DIMENSION = 4096
MAX_BYTES = 32 * 1024 * 1024


def require(condition, message):
    if not condition:
        raise ValueError(message)


def palette_bytes(values):
    require(isinstance(values, list) and len(values) == 256, 'palette needs 256 entries')
    require(all(type(v) is int and 0 <= v <= 32767 for v in values), 'palette entries must be RGB555 integers')
    return bytes((c << 3) | (c >> 2) for v in values for c in (v & 31, (v >> 5) & 31, v >> 10))


def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))


def encode(width, height, pixels, palette, masked=False):
    require(type(width) is int and type(height) is int and 0 < width <= MAX_DIMENSION and 0 < height <= MAX_DIMENSION,
            'image dimensions must be 1..4096')
    require(len(pixels) == width * height, 'pixel count does not match dimensions')
    plte = palette_bytes(palette)
    rows = b''.join(b'\0' + bytes(pixels[y * width:(y + 1) * width]) for y in range(height))
    return (SIGNATURE + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 3, 0, 0, 0))
            + chunk(b'PLTE', plte) + (chunk(b'tRNS', b'\0') if masked else b'')
            + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def decode(data, expected_palette=None, *, cache=True):
    if not cache:return _decode(data,expected_palette)
    from asset_cache import image_result
    return image_result(data,expected_palette,lambda:_decode(data,expected_palette))


def _decode(data, expected_palette=None):
    require(len(data) <= MAX_BYTES and data.startswith(SIGNATURE), 'invalid or oversized PNG')
    pos, chunks, compressed = 8, {}, bytearray()
    seen_idat = ended_idat = ended = False
    while pos < len(data):
        require(pos + 12 <= len(data), 'truncated PNG chunk')
        size, kind = struct.unpack_from('>I4s', data, pos)
        require(size <= MAX_BYTES and pos + size + 12 <= len(data), 'invalid PNG chunk length')
        payload = data[pos + 8:pos + 8 + size]
        crc = struct.unpack_from('>I', data, pos + 8 + size)[0]
        require(crc == zlib.crc32(kind + payload), 'PNG CRC mismatch')
        require(all(65 <= c <= 90 or 97 <= c <= 122 for c in kind) and not kind[2] & 32, 'invalid PNG chunk type')
        require(kind not in (b'acTL', b'fcTL', b'fdAT', b'alPh'), 'animation/alpha-map PNG extensions are unsupported')
        require(chunks or kind == b'IHDR', 'IHDR must be first')
        if kind in (b'IHDR', b'PLTE', b'tRNS', b'IEND'):
            require(kind not in chunks, 'duplicate PNG chunk')
            chunks[kind] = payload
        elif not kind[0] & 32:
            require(kind == b'IDAT', 'unknown critical PNG chunk')
        if kind == b'PLTE':
            require(not seen_idat and b'tRNS' not in chunks and size == 768, 'PLTE must contain exactly 256 entries before IDAT/tRNS')
        if kind == b'tRNS':
            require(not seen_idat and b'PLTE' in chunks, 'tRNS must follow PLTE and precede IDAT')
            require(1 <= size <= 256 and payload[0] == 0 and all(c == 255 for c in payload[1:]),
                    'masked PNG must use transparent index 0 only')
        if kind == b'IDAT':
            require(b'PLTE' in chunks and not ended_idat, 'missing PLTE or nonconsecutive IDAT')
            seen_idat = True
            compressed.extend(payload)
        elif seen_idat:
            ended_idat = True
        pos += size + 12
        if kind == b'IEND':
            require(size == 0 and seen_idat and pos == len(data), 'invalid IEND or trailing PNG data')
            ended = True
            break
    require(ended, 'missing IEND')
    require(len(chunks[b'IHDR']) == 13, 'invalid IHDR')
    w, h, depth, color, compression, filtering, interlace = struct.unpack('>IIBBBBB', chunks[b'IHDR'])
    require(0 < w <= MAX_DIMENSION and 0 < h <= MAX_DIMENSION, 'image dimensions must be 1..4096')
    require((depth, color, compression, filtering, interlace) == (8, 3, 0, 0, 0), 'expected static non-interlaced 8-bit indexed PNG')
    plte = chunks[b'PLTE']
    require(all(((v >> 3) << 3 | (v >> 3) >> 2) == v for v in plte), 'palette colors must be exact RGB555 expansion')
    if expected_palette is not None:
        require(plte == palette_bytes(expected_palette), 'PNG differs from the selected palette/index order')
    inflater = zlib.decompressobj()
    expected = h * (w + 1)
    try:
        raw = inflater.decompress(bytes(compressed), expected + 1)
    except zlib.error as error:
        raise ValueError('invalid PNG deflate stream') from error
    require(len(raw) == expected and inflater.eof and not inflater.unused_data and not inflater.unconsumed_tail,
            'invalid PNG decompressed size or trailing zlib stream')
    pixels, prior = bytearray(), bytearray(w)
    for y in range(h):
        row = bytearray(raw[y * (w + 1) + 1:(y + 1) * (w + 1)])
        mode = raw[y * (w + 1)]
        require(mode <= 4, 'invalid PNG filter')
        for x in (range(w) if mode else ()):
            a, b, c = row[x - 1] if x else 0, prior[x], prior[x - 1] if x else 0
            if mode == 1:
                predictor = a
            elif mode == 2:
                predictor = b
            elif mode == 3:
                predictor = (a + b) // 2
            elif mode == 4:
                p = a + b - c
                distances = abs(p - a), abs(p - b), abs(p - c)
                predictor = (a, b, c)[distances.index(min(distances))]
            else:
                predictor = 0
            row[x] = (row[x] + predictor) & 255
        pixels.extend(row)
        prior = row
    return {'width': w, 'height': h, 'pixels': bytes(pixels), 'palette': plte, 'masked': b'tRNS' in chunks}
