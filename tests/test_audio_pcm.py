"""Compare sampled-instrument frequencies with original080C3D84.

Unicorn runs only the isolated oracle. Native playback reads ROM data and
never executes ARM instructions. No source ROM bytes are changed.
"""
from pathlib import Path
import ctypes as C
import hashlib,json,random,struct,subprocess
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
r=Path(__file__).resolve().parents[1];rom=(r/'orig/SSA.gba').read_bytes()
assert hashlib.sha1(rom).hexdigest()=='4ff48d8c18b70a5184758f1917343ae85a70858e'
b=r/'build/native-tests';b.mkdir(parents=True,exist_ok=True)
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',
 '-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(r/'include'),str(r/'tests/audio_pcm_oracle.c'),
 '-o',str(b/'libssa_audio_pcm.so')],check=True)
lib=C.CDLL(str(b/'libssa_audio_pcm.so'));data=(C.c_uint8*len(rom)).from_buffer_copy(rom)
frequency=lib.ssa_test_pcm_frequency
frequency.argtypes=[C.POINTER(C.c_uint8),C.c_uint32,C.c_uint,C.c_uint];frequency.restype=C.c_uint32
note=lib.ssa_test_pcm_note
note.argtypes=[C.POINTER(C.c_uint8),C.c_uint,C.c_uint,C.c_uint,C.c_uint,C.c_uint,C.POINTER(C.c_int),C.POINTER(C.c_double)]
note.restype=C.c_int
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB);uc.mem_map(0x08000000,len(rom));uc.mem_write(0x08000000,rom)
uc.mem_map(0x02000000,0x40000);uc.mem_map(0x03000000,0x10000)
stop=0x087ff000;wave=0x02000000
def reference(base,key,fraction):
 uc.mem_write(wave+4,struct.pack('<I',base));uc.reg_write(UC_ARM_REG_R0,wave)
 uc.reg_write(UC_ARM_REG_R1,key);uc.reg_write(UC_ARM_REG_R2,fraction)
 uc.reg_write(UC_ARM_REG_SP,0x03007e00);uc.reg_write(UC_ARM_REG_LR,stop|1)
 uc.emu_start(0x080c3d85,stop,count=200)
 assert uc.reg_read(UC_ARM_REG_PC)==stop
 return uc.reg_read(UC_ARM_REG_R0)
cases=0
for base in (0,1,1024,8000*1024,22050*1024,32768*1024,0x80000000,0xffffffff):
 for key in range(256):
  for fraction in (0,1,64,128,255):
   expected=reference(base,key,fraction)
   assert frequency(data,base,key,fraction)==expected,(base,key,fraction,expected)
   cases+=1
rng=random.Random(0xc3d84)
for _ in range(4096):
 base=rng.randrange(2**32);key=rng.randrange(256);fraction=rng.randrange(256)
 assert frequency(data,base,key,fraction)==reference(base,key,fraction)
 cases+=1
# Known instrument banks: stop before the wave data following their tones.
instruments=[]
for bank,count in ((0x3e8fdc,128),(0x3e969c,60)):
 for instrument in range(count):
  tone=rom[bank+instrument*12:bank+(instrument+1)*12]
  if tone[0]!=0:continue
  w=struct.unpack_from('<I',tone,4)[0]-0x08000000
  if not 0<=w<=len(rom)-16 or rom[w:w+2]!=b'\0\0':continue
  length=struct.unpack_from('<I',rom,w+12)[0]
  if length and w+16+length<=len(rom):instruments.append((bank,instrument,w))
assert instruments
sample_cases=0;note_cases=0;extended=0
controls=[(0,0,0)]*4+[(63,0,0),(63,1,7),(63,1,7),(-64,-32,-13),
 (0,-1,0),(0,0,0),(0,0,0),(1,3,-1)]
packed=(C.c_int*(len(controls)*3))(*(v for c in controls for v in c))
for bank,instrument,w in instruments:
 for rate in (8000,22050,24000,44100,48000,96000):
  for key in (0,60,127):
   out=(C.c_double*(5+len(controls)*3))()
   assert note(data,bank,instrument,key,rate,len(controls),packed,out)==1
   base,length,loop,looped,actual_key=map(int,out[:5])
   assert base==struct.unpack_from('<I',rom,w+4)[0] and actual_key==key
   position=0.0
   for i,(bend,tune,mod) in enumerate(controls):
    pitch=max(0,min(178*256+255,key*256+bend*48+tune*4+mod*16))
    expected=reference(base,pitch>>8,pitch&255)/rate
    if position>=length:
     if not looped:break
     position=loop+(position-loop)%(length-loop)
    position+=expected
    assert out[5+i*3]==expected and out[7+i*3]==pitch,(bank,instrument,rate,key,i,list(out[5+i*3:8+i*3]),expected)
    assert abs(out[6+i*3]-position)<1e-9
    extended+=pitch>127*256;sample_cases+=1
   note_cases+=1
report={'result':'pass','pcm_pitch_rom_comparisons':cases,'pcm_note_cases':note_cases,
 'pcm_sample_step_checks':sample_cases,'above_note127_checks':extended,
 'pcm_instruments':len(instruments),'output_rates':[8000,22050,24000,44100,48000,96000],
 'test_only_arm_execution':True,'physical_listening_tested':False,
 'source_sha256':{str(p.relative_to(r)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
 (r/'src/audio.c',r/'include/ssa/audio.h',r/'tests/audio_pcm_oracle.c',Path(__file__))}}
(r/'analysis/audio-pcm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
