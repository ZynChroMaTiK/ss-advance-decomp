"""Compare native sequence modulation with isolated original ROM routines."""
from pathlib import Path
import ctypes as C
import hashlib, json, random, struct, subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import *

r = Path(__file__).resolve().parents[1]
rom = (r/'orig/SSA.gba').read_bytes()
assert hashlib.sha1(rom).hexdigest() == '4ff48d8c18b70a5184758f1917343ae85a70858e'
b = r/'build/native-tests'
b.mkdir(parents=True, exist_ok=True)
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic',
               '-shared','-fPIC','-fsanitize=undefined','-fno-sanitize-recover=all',
               '-I',str(r/'include'),str(r/'tests/audio_modulation_oracle.c'),
               '-o',str(b/'libssa_audio_modulation.so')], check=True)
lib = C.CDLL(str(b/'libssa_audio_modulation.so'))
step = lib.ssa_test_modulation
step.argtypes = [C.POINTER(C.c_uint), C.POINTER(C.c_int)]
controls = lib.ssa_test_modulation_controls
controls.argtypes = [C.POINTER(C.c_int), C.POINTER(C.c_int)]
note = lib.ssa_test_modulation_note
note.argtypes = [C.POINTER(C.c_uint8), C.POINTER(C.c_uint), C.POINTER(C.c_int)]
command = lib.ssa_test_modulation_command
command.argtypes = [C.c_uint, C.c_uint, C.POINTER(C.c_uint), C.POINTER(C.c_int)]
data = (C.c_uint8*len(rom)).from_buffer_copy(rom)
uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
uc.mem_map(0x08000000,len(rom)); uc.mem_write(0x08000000,rom)
uc.mem_map(0x02000000,0x40000); uc.mem_map(0x03000000,0x10000)
track, channel, sequence, stop = 0x02000000, 0x02000100, 0x02000200, 0x087ff000
rng = random.Random(0x4c464f)
def run(start, end=stop):
    uc.reg_write(UC_ARM_REG_SP,0x03007e00); uc.reg_write(UC_ARM_REG_LR,stop|1)
    uc.emu_start(start|1,end,count=200)
    assert uc.reg_read(UC_ARM_REG_PC) == end
def state():
    tr = bytes(uc.mem_read(track,0x50))
    return [tr[0x1a],tr[0x1c],struct.unpack_from('b',tr,0x16)[0]]
def setup(values):
    phase,speed,depth,wait,value = values
    tr = bytearray(0x50); tr[0]=0x80; tr[0x1a]=phase; tr[0x19]=speed
    tr[0x17]=depth; tr[0x1c]=wait; tr[0x16]=value
    uc.mem_write(track,bytes(tr)); uc.reg_write(UC_ARM_REG_R5,track)
def original_step():
    run(0x080c3936,0x080c3988)
steps = notes = commands = levels = 0
for case in range(12000):
    values = [rng.randrange(256),rng.choice((0,1,7,22,64,127,128,255)),
              rng.choice((0,1,13,64,127,128,255)),rng.choice((0,0,1,2,255)),rng.randrange(256)]
    setup(values); original_step()
    out=(C.c_int*3)(); step((C.c_uint*5)(*values),out)
    assert list(out)==state(), (values,list(out),state())
    steps+=1
for case in range(1024):
    phase,value,delay = rng.randrange(256),rng.randrange(256),rng.choice((0,0,1,2,255))
    setup([phase,22,13,77,value]); uc.mem_write(track+0x1b,bytes([delay]))
    uc.reg_write(UC_ARM_REG_R1,0); run(0x080c3c4c,0x080c3c5a)
    out=(C.c_int*3)(); assert note(data,(C.c_uint*3)(phase,value,delay),out)==1
    assert list(out)==state(), (phase,value,delay,list(out),state())
    notes+=1
for cmd,address in ((0xc2,0x080c3d5c),(0xc4,0x080c3d70)):
    for arg in (0,1,7,22,64,127,255):
        for case in range(128):
            values=[rng.randrange(256),22,13,rng.choice((0,1,5)),rng.randrange(256)]
            setup(values); uc.mem_write(sequence,bytes([arg]))
            uc.mem_write(track+0x40,struct.pack('<I',sequence)); uc.reg_write(UC_ARM_REG_R1,track)
            run(address); original_step()
            out=(C.c_int*3)(); assert command(cmd,arg,(C.c_uint*5)(*values),out)==1
            assert list(out)==state(), (cmd,arg,values,list(out),state())
            commands+=1
for case in range(8192):
    volume,pan,kind,mod=rng.randrange(128),rng.randrange(128),rng.randrange(3),rng.randrange(-128,128)
    bend,span,tune,velocity=rng.randrange(-64,64),rng.randrange(13),rng.randrange(-64,64),rng.randrange(128)
    tr=bytearray(0x50); tr[0]=5; tr[0x12]=volume; tr[0x13]=64; tr[0x14]=(pan-64)&255
    tr[0x18]=kind; tr[0x16]=mod&255; tr[0xe]=bend&255; tr[0xf]=span; tr[0xc]=tune&255
    uc.mem_write(track,bytes(tr)); uc.reg_write(UC_ARM_REG_R1,track); run(0x080c47cc)
    tr=bytes(uc.mem_read(track,0x50)); expected_pitch=struct.unpack_from('b',tr,8)[0]*256+tr[9]
    ch=bytearray(0x40); ch[0x12]=velocity; uc.mem_write(channel,bytes(ch))
    uc.reg_write(UC_ARM_REG_R4,channel); uc.reg_write(UC_ARM_REG_R5,track); run(0x080c3ac4)
    ch=bytes(uc.mem_read(channel,0x40)); out=(C.c_int*3)()
    controls((C.c_int*8)(volume,pan,kind,mod,bend,span,tune,velocity),out)
    assert list(out)==[ch[3],ch[2],expected_pitch], (list(out),ch.hex(),expected_pitch)
    levels+=1
report={'result':'pass','modulation_tick_rom_comparisons':steps,'note_reset_rom_comparisons':notes,
        'command_rom_comparisons':commands,'control_rom_comparisons':levels,
        'test_only_arm_execution':True,'sanitizers':'UBSan','physical_listening_tested':False,
        'source_sha256':{str(p.relative_to(r)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                        (r/'src/audio.c',r/'include/ssa/audio.h',r/'tests/audio_modulation_oracle.c',Path(__file__))}}
(r/'analysis/audio-modulation-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
