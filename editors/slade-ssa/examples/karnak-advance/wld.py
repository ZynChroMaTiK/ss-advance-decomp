"""Read the static geometry/entity directory of the supplied Classic TFE world.

Serialization reference: Serious Engine BrushIO.cpp, BrushShadows.cpp,
WorldIO.cpp and Stream.cpp. This is an offline, pinned-input importer.
"""
import bisect, hashlib, struct

class Reader:
    def __init__(self,data,pos=0): self.data,self.pos=data,pos
    def read(self,n):
        if n<0 or self.pos+n>len(self.data): raise ValueError('Truncated WLD')
        b=self.data[self.pos:self.pos+n];self.pos+=n;return b
    def unpack(self,fmt): return struct.unpack('<'+fmt,self.read(struct.calcsize('<'+fmt)))
    def integer(self): return self.unpack('I')[0]
    def tag(self,s):
        if self.read(4)!=s: raise ValueError(f'Expected {s!r} at {self.pos-4}')
    def string(self):
        n=self.integer()
        if n>4096: raise ValueError('Unbounded WLD string')
        return self.read(n).decode('cp1252')

def offsets(data,tag):
    p=0
    while True:
        p=data.find(tag,p)
        if p<0:return
        yield p;p+=4

def animation(r):
    if r.data[r.pos:r.pos+4]==b'ANOB':
        r.read(4);start,current,last,flags=r.unpack('f3I')
    else:
        start,current=r.unpack('fI');last=current;flags=0
    return dict(start=start,current=current,last=last,flags=flags)

def model(r,names):
    result={'file':names[r.integer()],'animation':animation(r)}
    if r.data[r.pos:r.pos+4]==b'MODT':r.read(8)
    result['patches']=r.integer();result['stretch']=r.unpack('3f');r.read(4)
    multi=r.data[r.pos:r.pos+4]==b'MTEX'
    if multi:r.read(4)
    result['textures']=[]
    for _ in range(4 if multi else 1):
        result['textures'].append(names[r.integer()]);animation(r)
    if r.data[r.pos:r.pos+4]==b'ATCH':
        r.read(4);count=r.integer();assert count<=64
        for _ in range(count):r.read(28);model(r,names)
    return result

def properties(r,names):
    r.tag(b'PRPS');values={};types={};count=r.integer();assert count<=1024
    for _ in range(count):
        packed=r.integer();kind=packed&255;key=packed>>8
        if kind in (5,20):value=r.string()
        elif kind==22:r.tag(b'DTRS');value=r.string()
        elif kind in (3,6,13):value=r.unpack('f')[0]
        elif kind in (1,2,4,7,9,10,11,25):value=r.unpack('i')[0]
        elif kind==8:value=names[r.integer()]
        elif kind in (12,14,15,16,18,23,24):value=r.unpack(f'{ {12:6,14:3,15:3,16:4,18:6,23:4,24:9}[kind]}f')
        elif kind==17:value=model(r,names)
        elif kind==19:value=names[r.integer()];animation(r)
        elif kind==21:value=names[r.integer()];r.read(80)
        else:raise ValueError(f'Unhandled property {kind} at {r.pos}')
        values[key]=value;types[key]=kind
    return values,types

def load(path):
    data=path.read_bytes(); dictionaries=[]
    for p in offsets(data,b'DICT'):
        r=Reader(data,p+4);count=r.integer()
        if count>10000:continue
        names=[]
        for _ in range(count): r.tag(b'DFNM');names.append(r.string())
        r.tag(b'DEND');dictionaries.append(names)
    brush_positions=list(offsets(data,b'BR3D'));sectors=[]
    for p in offsets(data,b'BSC '):
        r=Reader(data,p+4);version=r.integer();name=r.string()
        color,ambient,flags,flags2=r.unpack('4I')
        if version>=3:r.read(4)
        r.tag(b'VTXs');nv=r.integer();vertices=[r.unpack('3d') for _ in range(nv)]
        r.tag(b'PLNs');np=r.integer();planes=[r.unpack('4d') for _ in range(np)]
        r.tag(b'EDGs');ne=r.integer();edges=[r.unpack('2I') for _ in range(ne)]
        r.tag(b'BPOs');pv,npoly=r.unpack('2I');assert pv==4
        polygons=[]
        for _ in range(npoly):
            plane,col,pflags=r.unpack('3I');textures=[];mappings=[]
            for _ in range(3):
                tex=r.integer();mapping=r.unpack('6f');r.read(8)
                textures.append(dictionaries[0][tex])
                mappings.append(mapping)
            r.read(8);pe=[r.integer() for _ in range(r.integer())]
            vi=[r.integer() for _ in range(r.integer())]
            tri=[r.integer() for _ in range(r.integer())]
            r.tag(b'LSHM');r.read(24);r.tag(b'SHAL');sv,w,h,nlayers=r.unpack('4I')
            for _ in range(nlayers):
                sf,size=r.unpack('2I');r.read(size if sf&16 else (size+7)//8);r.read(16)
            r.read(4)
            loop=[edges[e&0x7fffffff][1 if e>>31 else 0] for e in pe]
            polygons.append(dict(plane=planes[plane],flags=pflags,textures=textures,mappings=mappings,vertices=[vertices[i] for i in loop],
                triangles=[[vertices[vi[tri[j+k]]] for k in range(3)] for j in range(0,len(tri),3)]))
        r.tag(b'BSP0')
        sectors.append(dict(brush=bisect.bisect_right(brush_positions,p)-1,name=name,flags=flags,polygons=polygons))
    r=Reader(data,data.index(b'ENs2')+4);count=r.integer();entities=[]
    for _ in range(count):
        identity,cl=r.unpack('2I');placement=r.unpack('6f')
        entities.append(dict(id=identity,kind=dictionaries[1][cl],placement=placement))
    for e in entities:
        r.tag(b'ENT4');identity,size=r.unpack('2I');end=r.pos+size
        assert identity==e['id'];render=r.integer();e['render']=render
        e['physics'],e['collision'],e['spawn_flags'],e['flags']=r.unpack('4I');e['rotation']=r.unpack('9f')
        if render in (4,8):e['brush']=r.integer()
        if render in (3,5):
            e['model_data']=model(r,dictionaries[1]);e['model']=e['model_data']['file']
        props=Reader(data,data.index(b'PRPS',r.pos,end))
        e['properties'],e['property_types']=properties(props,dictionaries[1])
        assert props.pos<=end
        r.pos=end
    return dict(sha256=hashlib.sha256(data).hexdigest(),sectors=sectors,entities=entities)
