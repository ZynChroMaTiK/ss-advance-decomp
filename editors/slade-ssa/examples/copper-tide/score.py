"""Six-channel FT2 scores with an original embedded PCM instrument set."""
import io
import math
import random
import struct
import wave

TAU = 2*math.pi
SONGS = {
    'harbour': (108, (0,5,3,1,0,5,7,1), (7,10,8,7,5,3,1,0,1,3,7,8,10,8,7,5)),
    'cistern': (96, (5,3,0,7,8,7,5,3), (12,10,7,5,3,5,8,7,1,5,7,3,1,0,-2,0)),
    'kiln': (124, (0,1,0,3,5,7,8,7), (0,1,4,5,7,8,7,4,0,4,5,8,12,10,8,7)),
    'breach': (146, (0,0,1,3,0,5,3,1), (12,7,5,3,5,7,8,7,3,0,1,3,7,5,3,1)),
}


def instrument(number):
    name, pan = [('Brass string',84),('Clay pipe',175),('Reed bass',128),
                 ('Frame drum',130),('Sand',190),('Bronze bell',70)][number]
    header=bytearray(263)
    struct.pack_into('<I22sxHI',header,0,263,name.encode(),1,40)
    rng=random.Random(81)
    pcm=bytearray()
    prev=0
    for i in range([7600,9400,5200,2500,1152,12500][number]):
        t=i/8363
        a=t*TAU*261.63
        s=math.sin
        if number==0:v=(s(a)+.34*s(2*a)+.22*s(3*a))*math.exp(-6*t)
        if number==1:v=(s(a+.18*s(31*t))+.22*s(2*a))*min(1,t*19)*math.exp(-3.5*t)
        if number==2:v=(s(a)+.4*s(2*a)+.11*s(4*a))*math.exp(-5*t)
        if number==3:v=s(TAU*(61*t+2*(1-math.exp(-45*t))))*math.exp(-16*t)
        if number==4:v=rng.uniform(-1,1)*math.exp(-42*t)
        if number==5:v=(s(a)+.49*s(2.72*a)+.2*s(4.51*a))*math.exp(-4*t)
        value=round(65*v*min(1,i/12))
        pcm.append((value-prev)&255)
        prev=value
    sample=struct.pack('<IIIBbBBbB22s',len(pcm),0,0,56,0,0,pan,0,0,name.encode())
    return header+sample+pcm


def xm(title):
    tempo,bass,melody=SONGS[title]
    buf=bytearray(336)
    struct.pack_into('<17s20sB20sHI8H',buf,0,b'Extended Module: ',title.encode(),26,b'Copper Tide',0x104,
                     276,8,0,6,4,6,1,6,tempo)
    buf[80:88]=bytes([0,1,2,1,3,2,1,3])
    for bar in range(4):
        pattern=bytearray()
        for row in range(64):
            p=row%16
            root=39+bass[(bar*2+row//16)%8]
            notes=[None]*6
            if p in (0,6,10,14):notes[0]=(root+12+{0:0,6:7,10:12,14:7}[p],1,31)
            if p in (0,8,12) or (p==4 and bar):
                notes[1]=(51+melody[(row//4+bar*3)%16]+(12 if bar==3 else 0),2,34)
            if p in (0,8,11):notes[2]=(root-12+(7 if p==11 else 0),3,42)
            if p in (0,6,10) or (title=='breach' and p in (4,12,14)):notes[3]=(49 if p==0 else 56,4,44)
            if p%4==2 or (bar>=2 and p%2==0):notes[4]=(52,5,14 if p%4==2 else 8)
            if row%16==3 and bar!=1:notes[5]=(root+24,6,21)
            for n in notes:
                pattern.extend(bytes((n[0],n[1],16+n[2],0,0)) if n else b'\x80')
        buf.extend(struct.pack('<IBHH',9,0,64,len(pattern))+pattern)
    return bytes(buf)+b''.join(instrument(i) for i in range(6))


def effect(name):
    rate=22050
    rng=random.Random(448)
    pcm=bytearray()
    level=0
    seconds={'water':3,'chime':1.2,'strike':.32}[name]
    for i in range(int(rate*seconds)):
        t=i/rate
        noise=rng.uniform(-1,1)
        level=.88*level+.12*noise
        s=math.sin
        if name=='water':
            v=(level*1.4+.06*s(TAU*62*t))*(.6+.24*s(TAU*t/3)+.13*s(TAU*4*t))
        elif name=='chime':
            v=sum(s(TAU*f*t)*math.exp(-5*t) for f in (523.25,784,1050,1425))*.23
        else:
            v=(noise*.52+.46*s(TAU*(140-130*t)*t))*math.exp(-17*t)
        pcm.extend(struct.pack('<h',round(26000*v*min(1,i/12,(rate*seconds-i)/32))))
    out=io.BytesIO()
    with wave.open(out,'wb') as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(rate);w.writeframes(pcm)
    return out.getvalue()
