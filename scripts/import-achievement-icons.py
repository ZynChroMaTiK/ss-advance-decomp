#!/usr/bin/env python3
"""Import the authored achievement PNGs without altering or quantizing them."""
from pathlib import Path
import argparse
import hashlib
import io
import json
import re
import sys
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]


def prepare(icons_dir, source):
    original = source.read_bytes()
    text = original.decode('utf-8')
    newline = '\r\n' if b'\r\n' in original else '\n'
    palette_match = re.search(r'achievement_palette\[8\]=\{([^}]+)', text)
    if not palette_match:
        raise ValueError('Native achievement palette is missing')
    palette = [int(value, 16) for value in re.findall(r'0x[0-9a-fA-F]+', palette_match[1])]
    if len(palette) != 8:
        raise ValueError('Expected the eight-color native palette')
    colors = [((c & 31)*255//31, ((c >> 5) & 31)*255//31, ((c >> 10) & 31)*255//31, 255) for c in palette]
    inks = {color: (str(i) if i else '.') for i, color in enumerate(colors)}
    manifest = json.loads((ROOT/'assets/achievements/manifest.json').read_text(encoding='utf-8'))
    header = (ROOT/'include/ssa/achievements.h').read_text(encoding='utf-8')
    ids = {name: int(value) for name, value in re.findall(r'\b(SSA_ACH_\w+)\s*=\s*(\d+)', header)}
    catalogue = re.findall(r'\{"[^"\n]+","[^"\n]+","[^"\n]+",(SSA_ACH_\w+),', (ROOT/'src/achievements.c').read_text(encoding='utf-8'))
    entries = manifest['icons']
    if [entry['symbol'] for entry in entries] != catalogue or len(set(catalogue)) != len(catalogue):
        raise ValueError('Icon manifest does not match the active achievement catalogue')
    if any(entry['id'] != ids.get(entry['symbol']) for entry in entries):
        raise ValueError('Icon manifest contains an incorrect saved ID')
    inputs, changed = [], []
    for entry in entries:
        filename, symbol = entry['file'], entry['symbol']
        if Path(filename).name != filename or not filename.endswith('.png'):
            raise ValueError(f'Invalid icon filename: {filename}')
        raw = (icons_dir/filename).read_bytes()
        with Image.open(io.BytesIO(raw)) as image:
            if image.format != 'PNG' or image.size != (16, 16) or getattr(image, 'n_frames', 1) != 1:
                raise ValueError(f'{filename}: expected one 16x16 PNG')
            rgba = image.convert('RGBA')
        rows = []
        for y in range(16):
            row = ''
            for x in range(16):
                pixel = rgba.getpixel((x, y))
                if pixel not in inks:
                    raise ValueError(f'{filename}: pixel {x},{y} is outside the opaque native palette: {pixel}')
                if x in (0, 15) or y in (0, 15):
                    if pixel != colors[3 if x == 0 or y == 0 else 2]:
                        raise ValueError(f'{filename}: pixel {x},{y} changes the shared one-pixel frame')
                else:
                    row += inks[pixel]
            if 0 < y < 15:
                rows.append(row)
        match = re.search(r'\['+re.escape(symbol)+r'\]=\{(.*?)\},', text, re.S)
        if not match:
            raise ValueError(f'{symbol}: native icon entry is missing')
        previous = re.findall(r'"([.0-7]{14})"', match[1])
        if len(previous) != 14:
            raise ValueError(f'{symbol}: malformed native pixel rows')
        pixel_changes = sum(a.replace('0', '.') != b for a, b in zip(''.join(previous), ''.join(rows)))
        inputs.append(dict(number=entry['number'], id=entry['id'], symbol=symbol, file=filename,
                           sha256=hashlib.sha256(raw).hexdigest(), changed_pixels=pixel_changes))
        if pixel_changes:
            start = match.start()
            comment = text.rfind('/*', 0, start)
            end = text.rfind('*/', 0, start)+2
            if comment >= 0 and not text[end:start].strip():
                start = comment
            block = f'/* Imported pixel-for-pixel from assets/achievements/icons/{filename}. */'+newline
            block += f' [{symbol}]={{'+newline
            block += newline.join(' "'+row+'"'+(',' if i < 13 else '},') for i, row in enumerate(rows))
            text = text[:start]+block+text[match.end():]
            changed.append(symbol)
    # All inputs pass before a caller can write the candidate source.
    return original, text.encode('utf-8'), inputs, changed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--icons-dir', type=Path, default=ROOT/'assets/achievements/icons')
    parser.add_argument('--source', type=Path, default=ROOT/'src/achievement_icons.inc')
    parser.add_argument('--check', action='store_true', help='Validate and compare without writing the source')
    parser.add_argument('--report', type=Path, help='Optional JSON import report')
    args = parser.parse_args()
    try:
        original, candidate, inputs, changed = prepare(args.icons_dir, args.source)
        if not args.check and candidate != original:
            if args.source.read_bytes() != original:
                raise ValueError('Native icon source changed during import; retry against the current source')
            args.source.write_bytes(candidate)
        report = dict(mode='check' if args.check else 'import', icons=len(inputs), changed_icons=len(changed),
                      changed_symbols=changed, inputs=inputs,
                      source_before_sha256=hashlib.sha256(original).hexdigest(),
                      source_after_sha256=hashlib.sha256(candidate).hexdigest())
        if args.report:
            args.report.write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
        print(f"{'Checked' if args.check else 'Imported'} {len(inputs)} exact 16x16 icons; {len(changed)} changed; source PNGs untouched.")
        return 1 if args.check and changed else 0
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f'Achievement icon import failed: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
