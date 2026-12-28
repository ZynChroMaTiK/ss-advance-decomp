"""Render silent, frozen native encounters; pack synchronized RGB/depth in MP4.

Requires the isolated capture executable, FFmpeg and Pillow. No ROM is copied
to the output. Capture logs/checksums stay in the separate evidence directory.
"""
from pathlib import Path
import argparse
import subprocess
from PIL import Image

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('capture', 'rom', 'ffmpeg', 'output', 'evidence'):
        parser.add_argument('--' + name, required=True, type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    args.evidence.mkdir(parents=True, exist_ok=True)
    width, height, frames, fps = 1536, 864, 240, 24
    for scene, name in enumerate(('herkat', 'compound', 'fort')):
        command = [str(args.capture.resolve()), str(args.rom.resolve()), str(scene)]
        dimensions = [str(width), str(height), '0.15']
        still = subprocess.run(command + ['1'] + dimensions, capture_output=True, check=True)
        (args.evidence / (name + '-poster.log')).write_bytes(still.stderr)
        image = Image.frombytes('RGB', (width * 5 // 4, height), still.stdout)
        image.crop((0, 0, width, height)).save(args.output / (name + '.webp'), quality=88)
        candidate = args.evidence / (name + '.mp4')
        with (args.evidence / (name + '-capture.log')).open('wb') as log:
            capture = subprocess.Popen(command + [str(frames)] + dimensions, stdout=subprocess.PIPE, stderr=log)
            try:
                encoded = subprocess.run([
                    str(args.ffmpeg.resolve()), '-hide_banner', '-y',
                    '-f', 'rawvideo', '-pixel_format', 'rgb24', '-video_size', f'{width * 5 // 4}x{height}',
                    '-framerate', str(fps), '-i', 'pipe:0', '-an', '-c:v', 'libx264',
                    '-preset', 'slow', '-crf', '26', '-pix_fmt', 'yuv420p', '-movflags', '+faststart',
                    str(candidate),
                ], stdin=capture.stdout, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                capture.stdout.close()
                (args.evidence / (name + '-encode.log')).write_bytes(encoded.stderr)
                if encoded.returncode:
                    capture.terminate()
                result = capture.wait()
                if encoded.returncode or result:
                    raise RuntimeError(f'{name}: capture {result}, encoder {encoded.returncode}; see evidence')
            finally:
                if capture.poll() is None:
                    capture.terminate()
                    capture.wait()
        candidate.replace(args.output / (name + '.mp4'))
        print(name, (args.output / (name + '.mp4')).stat().st_size, 'bytes', flush=True)

if __name__ == '__main__':
    main()
