"""Read pinned Doom shareware data; no executable WAD content is run."""
import hashlib
import struct
from pathlib import Path

SHA256='1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771'
TITLES=['Hangar','Nuclear Plant','Toxin Refinery','Command Control','Phobos Lab',
        'Central Processing','Computer Station','Phobos Anomaly','Military Base']

def name(data):return data.rstrip(b'\0').decode('ascii').upper()

class Wad:
    def __init__(self,path):
        self.data=Path(path).read_bytes()
        if hashlib.sha256(self.data).hexdigest()!=SHA256:raise ValueError('Expected unmodified Doom 1.9 shareware DOOM1.WAD')
        magic,count,offset=struct.unpack_from('<4sII',self.data)
        if magic!=b'IWAD' or count>4096 or offset+16*count>len(self.data):raise ValueError('Invalid WAD directory')
        self.entries=[]
        for i in range(count):
            start,size,raw=struct.unpack_from('<II8s',self.data,offset+16*i)
            if start+size>len(self.data):raise ValueError('WAD lump outside file')
            self.entries.append((name(raw),self.data[start:start+size]))
        self.lumps=dict(self.entries)
    def map(self,number):
        label=f'E1M{number}';at=next(i for i,(n,_) in enumerate(self.entries) if n==label)
        lumps=dict(self.entries[at+1:at+11]);result={'label':label,'title':TITLES[number-1]}
        for key,fmt in [('THINGS','<5h'),('LINEDEFS','<7H'),('SIDEDEFS','<hh8s8s8sH'),
                        ('VERTEXES','<hh'),('SECTORS','<hh8s8shhh')]:
            result[key.lower()]=list(struct.iter_unpack(fmt,lumps[key]))
        return result
    def textures(self):
        data=self.lumps['PNAMES'];count=struct.unpack_from('<I',data)[0]
        patches=[name(data[4+8*i:12+8*i]) for i in range(count)]
        data=self.lumps['TEXTURE1'];count=struct.unpack_from('<I',data)[0];textures={}
        for i in range(count):
            at=struct.unpack_from('<I',data,4+4*i)[0]
            label,_,width,height,_,n=struct.unpack_from('<8sIHHIH',data,at)
            pixels=bytearray(width*height);mask=bytearray(width*height)
            for j in range(n):
                ox,oy,index,_,_=struct.unpack_from('<hhHhh',data,at+22+10*j)
                patch=self.lumps[patches[index]];pw,ph=struct.unpack_from('<HH',patch)
                for x in range(pw):
                    pos=struct.unpack_from('<I',patch,8+4*x)[0]
                    while patch[pos]!=255:
                        top,size=patch[pos:pos+2]
                        for y,c in enumerate(patch[pos+3:pos+3+size]):
                            dx,dy=x+ox,top+y+oy
                            if 0<=dx<width and 0<=dy<height:pixels[dy*width+dx]=c;mask[dy*width+dx]=255
                        pos+=size+4
            textures[name(label)]=(width,height,bytes(pixels),bytes(mask))
        return textures

    def patch(self,label):
        data=self.lumps[label];w,h,left,top=struct.unpack_from('<HHhh',data)
        pixels=bytearray(w*h);mask=bytearray(w*h)
        for x in range(w):
            at=struct.unpack_from('<I',data,8+4*x)[0]
            while data[at]!=255:
                y,n=data[at:at+2]
                for row,c in enumerate(data[at+3:at+3+n]):
                    if y+row<h:pixels[(y+row)*w+x]=c;mask[(y+row)*w+x]=255
                at+=n+4
        return w,h,left,top,bytes(pixels),bytes(mask)
