"""Wave envelopes: independent original CgbSound oracle, no ARM in the game."""
from pathlib import Path
import ctypes as C
import hashlib,json,random,struct,subprocess
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
r=Path(__file__).resolve().parents[1];rom=(r/'orig/SSA.gba').read_bytes()
assert hashlib.sha1(rom).hexdigest()=='4ff48d8c18b70a5184758f1917343ae85a70858e'
b=r/'build/native-tests';b.mkdir(parents=True,exist_ok=True)
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',
 '-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(r/'include'),str(r/'tests/audio_wave_envelope_oracle.c'),
 '-o',str(b/'libssa_audio_wave_envelope.so')],check=True)
lib=C.CDLL(str(b/'libssa_audio_wave_envelope.so'));data=(C.c_uint8*len(rom)).from_buffer_copy(rom)
step=lib.ssa_test_wave_envelope;step.argtypes=[C.POINTER(C.c_uint8),C.POINTER(C.c_uint),C.POINTER(C.c_uint)]
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB);uc.mem_map(0x08000000,len(rom));uc.mem_write(0x08000000,rom)
uc.mem_map(0x02000000,0x40000);uc.mem_map(0x03000000,0x10000);uc.mem_map(0x04000000,0x1000)
stop=0x087ff000;info=0x02000000;channels=0x02000400;wave=channels+128
uc.mem_write(0x03007ff0,struct.pack('<I',info))
rng=random.Random(0xc49e0);cases=0;extra_cases=0;traces=0
def compare(values):
 global cases,extra_cases
 phase,stage,level,wait,goal,attack,decay,sustain,release,echo,length,volume,pan,velocity=values
 out=(C.c_uint*9)();step(data,(C.c_uint*14)(*values),out)
 block=bytearray(0x50);block[10]=phase;struct.pack_into('<I',block,0x1c,channels)
 uc.mem_write(info,bytes(block));uc.mem_write(channels,bytes(256))
 ch=bytearray(0x40);ch[0]=(3,2,1,0x40,4)[stage];ch[1]=11;ch[2]=out[1];ch[3]=out[0]
 ch[4:8]=bytes((attack,decay,sustain,release));ch[9]=level;ch[10]=goal;ch[11]=wait
 ch[12]=echo;ch[13]=length;ch[0x1c]=0x44;uc.mem_write(wave,bytes(ch))
 uc.reg_write(UC_ARM_REG_SP,0x03007e00);uc.reg_write(UC_ARM_REG_LR,stop|1)
 uc.emu_start(0x080c49e1,stop,count=4000);assert uc.reg_read(UC_ARM_REG_PC)==stop
 actual=bytes(uc.mem_read(wave,0x40));counter=uc.mem_read(info+10,1)[0]
 assert list(out[2:4])==[counter,int(actual[0]!=0)],(values,list(out),actual.hex())
 if actual[0]:
  result_stage=4 if actual[0]&4 else {3:0,2:1,1:2,0:3}[actual[0]&3]
  assert list(out[4:9])==[result_stage,actual[9],actual[11],actual[10],actual[13]],(values,list(out),actual.hex())
 cases+=1;extra_cases+=counter==0
 return list(out[2:9])
for _ in range(16000):
 values=[rng.randrange(15),rng.randrange(5),rng.randrange(16),rng.randrange(8),rng.randrange(16),
         rng.randrange(1,8),rng.randrange(8),rng.randrange(16),rng.randrange(1,8),
         rng.randrange(256),rng.randrange(256),rng.randrange(128),rng.randrange(128),rng.randrange(128)]
 compare(values)
# Follow continuous notes through changes of volume, decay/sustain and release,
# carrying driver counters and envelope state forward instead of resetting them.
for _ in range(128):
 values=[0,0,0,1,15,2,3,rng.choice((0,1,8,15)),2,16,8,127,64,127]
 for frame in range(240):
  if frame in (31,63,95):values[11]=rng.choice((0,16,64,127))
  if frame==120 and values[1]<3:values[1]=3;values[3]=values[8]
  phase,active,stage,level,wait,goal,length=compare(values)
  if not active:break
  values[:5]=phase,stage,level,wait,goal;values[10]=length
 traces+=1
report={'result':'pass','wave_envelope_rom_comparisons':cases,'extra_step_frames':extra_cases,
 'continuous_note_traces':traces,'test_only_arm_execution':True,'physical_listening_tested':False,
 'source_sha256':{str(p.relative_to(r)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
 (r/'src/audio.c',r/'include/ssa/audio.h',r/'tests/audio_wave_envelope_oracle.c',Path(__file__))}}
(r/'analysis/audio-wave-envelope-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
