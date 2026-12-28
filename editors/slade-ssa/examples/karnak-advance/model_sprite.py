"""Offline textured first-mip rasterizer for Classic TFE static decorations.

Reads original MDAT polygon/UV records; produces an SSA billboard from the actual
mesh and texture, rather than substituting unrelated artwork.
"""
import math,struct
import numpy as np
from PIL import Image

def animations(data):
    at=data.index(b'ADAT')+4;count=struct.unpack_from('<I',data,at)[0];at+=4;result=[]
    assert 1<=count<=128
    for _ in range(count):
        name=data[at:at+32].split(b'\0')[0].decode('ascii');seconds,n=struct.unpack_from('<fI',data,at+32);at+=40
        assert 0<seconds<=60 and 1<=n<=1024
        frames=list(struct.unpack_from('<'+str(n)+'I',data,at));at+=4*n
        result.append(dict(name=name,seconds=seconds,frames=frames))
    return result

def render(resources,name,texture,angle=25,size=128,model_stretch=(1,1,1),frame=0,next_frame=None,blend=0,world_scale=None,pose_floor=False):
    data=resources.bytes(name)
    if data[:8]!=b'MDATV010':raise ValueError('Expected pinned V010 model')
    def chunk(tag):
        at=data.index(tag);n=struct.unpack_from('<I',data,at+4)[0]
        if at+8+n>len(data):raise ValueError('Truncated model chunk')
        return data[at+8:at+8+n]
    count=struct.unpack('<I',chunk(b'IVTX'))[0]
    # AMMV is the modelling reference pose, not the displayed animation. The
    # actual first frame contains the spread and curved fronds seen in TFE.
    at=data.index(b'STXH')+12
    stretch=np.array(struct.unpack_from('<3f',data,at+4))
    center=np.array(struct.unpack_from('<3f',data,at+16))
    tag=b'AV17' if b'AV17' in data[:64] else b'AFVX'
    stride,dtype=(8,'<i2') if tag==b'AV17' else (4,'i1')
    raw=chunk(tag);nframes=struct.unpack('<I',chunk(b'IFRM'))[0]
    all_vertices=np.frombuffer(raw,dtype=dtype).reshape(nframes,count,4)[:,:,:3]*stretch+center
    all_vertices*=np.asarray(model_stretch)
    assert 0<=frame<nframes and (next_frame is None or 0<=next_frame<nframes)
    vertices=all_vertices[frame].copy()
    if next_frame is not None:vertices=vertices*(1-blend)+all_vertices[next_frame]*blend
    assert len(vertices)==count
    at=data.index(b'IPOL')+8;polys=struct.unpack_from('<I',data,at)[0];at+=4;faces=[]
    for _ in range(polys):
        assert data[at:at+4]==b'MDP2';n=struct.unpack_from('<I',data,at+4)[0];at+=8
        face=[struct.unpack_from('<2I',data,at+8*i) for i in range(n)];at+=8*n+12
        for i in range(1,n-1):faces.append((face[0],face[i],face[i+1]))
    nt=struct.unpack_from('<I',data,at)[0];at+=4
    assert data[at:at+4]==b'TXV2';length=struct.unpack_from('<I',data,at+4)[0];at+=8;stride=length//nt
    uv=np.array([struct.unpack_from('<2i',data,at+i*stride+12) for i in range(nt)],dtype=np.float64)
    tw=struct.unpack('<I',chunk(b'STXW'))[0];th=struct.unpack('<I',chunk(b'STXH'))[0]
    tex=np.asarray(resources.image(texture,mode='RGBA'))
    uv[:,0]*=tex.shape[1]/tw;uv[:,1]*=tex.shape[0]/th
    a=math.radians(angle);rot=np.array([[math.cos(a),0,math.sin(a)],[0,1,0],[-math.sin(a),0,math.cos(a)]])
    v=vertices@rot.T;lo=v.min(axis=0);hi=v.max(axis=0)
    width,canvas_height=(size,size) if isinstance(size,int) else size
    scale=world_scale or (min(width,canvas_height)-4)/max(hi[0]-lo[0],hi[1]-lo[1]);height=hi[1]-lo[1]
    if world_scale:
        # The vertex bank can include points used only by other mesh LODs.
        # A static holder rests on the rendered first-mip faces, not those
        # unused points or an unrelated animation pose.
        bottom=float(min(vertices[p,1] for face in faces for p,t in face) if pose_floor else all_vertices[:,:,1].min())
        screen=np.stack([v[:,0]*scale+width/2,canvas_height-(v[:,1]-bottom)*scale,v[:,2]],axis=1)
    else:screen=np.stack([(v[:,0]-(lo[0]+hi[0])/2)*scale+width/2,(hi[1]-v[:,1])*scale+2,v[:,2]],axis=1)
    rgba=np.zeros((canvas_height,width,4),dtype=np.uint8);depth=np.full((canvas_height,width),-np.inf)
    for face in faces:
        f=np.array([screen[p] for p,t in face]);u=np.array([uv[t] for p,t in face]);den=(f[1,1]-f[2,1])*(f[0,0]-f[2,0])+(f[2,0]-f[1,0])*(f[0,1]-f[2,1])
        if abs(den)<1e-10:continue
        xmin=max(0,math.floor(f[:,0].min()));xmax=min(width-1,math.ceil(f[:,0].max()));ymin=max(0,math.floor(f[:,1].min()));ymax=min(canvas_height-1,math.ceil(f[:,1].max()))
        yy,xx=np.mgrid[ymin:ymax+1,xmin:xmax+1];x=xx+.5;y=yy+.5
        w0=((f[1,1]-f[2,1])*(x-f[2,0])+(f[2,0]-f[1,0])*(y-f[2,1]))/den
        w1=((f[2,1]-f[0,1])*(x-f[2,0])+(f[0,0]-f[2,0])*(y-f[2,1]))/den;w2=1-w0-w1
        z=w0*f[0,2]+w1*f[1,2]+w2*f[2,2];tx=(w0*u[0,0]+w1*u[1,0]+w2*u[2,0]).astype(int)%tex.shape[1];ty=(w0*u[0,1]+w1*u[1,1]+w2*u[2,1]).astype(int)%tex.shape[0]
        sample=tex[ty,tx];mask=(w0>=0)&(w1>=0)&(w2>=0)&(z>depth[yy,xx])&(sample[:,:,3]>=128)
        rgba[yy[mask],xx[mask]]=sample[mask];depth[yy[mask],xx[mask]]=z[mask]
    im=Image.fromarray(rgba);bounds=im.getbbox();assert bounds
    # Bottom-centred canvas: no transparent floor gap or source model pivot drift.
    cropped=im.crop(bounds);result=Image.new('RGBA',(width,canvas_height));result.alpha_composite(cropped,((width-cropped.width)//2,canvas_height-cropped.height))
    return im if world_scale else result,dict(model=name,texture=texture,triangles=len(faces),source_height=float(height),source_width=float(hi[0]-lo[0]),source_bottom=float(lo[1]),angle=angle,frame=frame,pose=tag.decode()+' animation',resolution=size)
