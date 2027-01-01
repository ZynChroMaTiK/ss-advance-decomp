import importlib.util
from pathlib import Path
import struct
import sys
import unittest

ROOT=Path(__file__).resolve().parents[3]
sys.path[:0]=[str(ROOT/'build/doom-shareware/python'),str(ROOT/'editors/slade-ssa/backend')]
source=ROOT/'editors/slade-ssa/examples/doom-shareware/music.py'
if not source.is_file():
    raise unittest.SkipTest('Requires the local Doom Shareware mod sources')
spec=importlib.util.spec_from_file_location('doom_music',source)
music=importlib.util.module_from_spec(spec);spec.loader.exec_module(music)


def mus(score):return b'MUS\x1a'+struct.pack('<6H',len(score),16,1,0,0,0)+score


class DoomMusicTests(unittest.TestCase):
    def test_clock_velocity_pitch_and_drum_channel(self):
        # Explicit velocity, retained channel velocity, two-byte time delta,
        # pitch range, drums and score end at the original140Hz clock.
        data=mus(bytes([0x90,60|128,100,0x81,0x0c,0x10,64,0x20,255,0x9f,36|128,110,7,0x80,60,0,0x60]))
        events,ticks=music.mus_events(data)
        self.assertEqual(ticks,147)
        self.assertEqual(events,[(0,1,0,60,100),(140,1,0,64,100),(140,2,0,16320,0),(140,1,15,36,110),(147,0,0,60,0)])

    def test_program_volume_pan_and_truncation(self):
        data=mus(bytes([0x40,0,29,0x40,3,127,0x40,4,32,0x30,11,0x60]))
        events,ticks=music.mus_events(data)
        self.assertEqual(events,[(0,4,0,0,29),(0,3,0,7,127),(0,3,0,10,32),(0,3,0,123,0)])
        for length in range(len(data)):
            with self.subTest(length=length),self.assertRaises(ValueError):music.mus_events(data[:length])
        with self.assertRaises(ValueError):music.mus_events(mus(bytes([0x50])))

    def test_xm_phrases_and_timing(self):
        import numpy as np
        from xm_profile import validate
        rate=16726;time=np.arange(rate*7)/rate
        pcm=np.stack((.5*np.sin(440*2*np.pi*time),.3*np.sin(660*2*np.pi*time)),axis=1)
        data,report=music.xm_phrases(pcm,rate,61,'Test')
        self.assertEqual(validate(data),{'channels':2,'patterns':2,'instruments':2,'samples':4})
        self.assertEqual(report['xm_seconds'],7)
        self.assertEqual(data,music.xm_phrases(pcm,rate,61,'Test')[0])


if __name__=='__main__':unittest.main()
