"""Map source brush materials onto ordinary SSA vertical sector walls.

No extra geometry or renderer path: orthogonalize source texture axes, choose
the nearest supported repeat size, and preserve source phase with side offsets.
"""
import math,struct
import numpy as np
from PIL import Image
from shapely.geometry import LineString,Point
from shapely.strtree import STRtree
from brush_import import polygons
from png_profile import encode

class Walls:
    def __init__(self,b):
        self.b=b;self.faces=[];self.cache={};self.fallbacks=0;self.arch_replacements=0;self.texture_audit={}
        for e,s,p,r,o in polygons(b.world):
            if p['flags']&((1<<22)|(1<<17)):continue
            n=np.asarray(p['plane'][:3]);normal=n@r.T
            # Detail/stain layers are overlays, never substitute wall masonry.
            name=p['textures'][0]
            if not name or abs(normal[1])>.001:continue
            vs=np.asarray(p['vertices'])@r.T+o
            if not len(vs):continue
            points=vs[:,[0,2]];center=points.mean(axis=0);tangent=np.array([-normal[2],normal[0]])
            tangent/=np.linalg.norm(tangent);span=(points-center)@tangent
            line=LineString([center+tangent*span.min(),center+tangent*span.max()])
            if line.length<.025:continue
            self.faces.append(dict(line=line,p=p,r=r,o=o,name=name,low=float(vs[:,1].min()),high=float(vs[:,1].max()),entity=e['id']))
        self.tree=STRtree([f['line'] for f in self.faces])
    def dimensions(self,alias):
        return next((k[1],k[2]) for k,v in self.cache.items() if v==alias)
    def candidates(self,a,b):
        line=LineString([a,b]);mid=line.interpolate(.5,normalized=True);dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy)
        result=[]
        for i in self.tree.query(mid.buffer(1.5)):
            f=self.faces[int(i)];points=list(f['line'].coords);fx=points[1][0]-points[0][0];fy=points[1][1]-points[0][1]
            if abs(dx*fx+dy*fy)<.95*length*f['line'].length:continue
            if f['line'].distance(mid)>1.5:continue
            result.append(f)
        if not result:
            result=[self.faces[int(self.tree.nearest(mid))]];self.fallbacks+=1
        return result
    def top(self,a,b,floor):
        faces=self.candidates(a,b);mid=Point((a[0]+b[0])/2,(a[1]+b[1])/2)
        nearest=min(f['line'].distance(mid) for f in faces)
        # Vertex tables are not polygon loops. Interpolating their arbitrary
        # order created hundreds of invented sloping sky trims.
        high=max(f['high'] for f in faces if f['line'].distance(mid)<=nearest+.05)
        return max(floor+32,round(high*40))
    def choose(self,a,b,low,high):
        faces=self.candidates(a,b);middle=Point((a[0]+b[0])/2,(a[1]+b[1])/2);height=(low+high)/80
        # Rank by coverage of the wall's actual vertical span. A nearby narrow
        # cornice or door rail must not be tiled over an entire room wall.
        return min(faces,key=lambda f:(-max(0,min(high/40,f['high'])-max(low/40,f['low'])),
            f['line'].distance(middle),max(0,f['low']-height,height-f['high'])))
    def uv(self,f,x,y,z):
        p=f['p'];n=np.asarray(p['plane'][:3]);axis=np.array([1,0,0]) if abs(n[1])>.5 else np.array([0,1,0])
        u=np.cross(axis,n);u/=np.linalg.norm(u);v=np.cross(u,n)
        local=(np.array([x,y,z])-f['o'])@f['r'];relative=local-n*p['plane'][3]/np.dot(n,n)
        s,t=relative@u,relative@v;m=p['mappings'][p['textures'].index(f['name'])]
        return np.array([s*m[0]+t*m[1]+m[4],s*m[2]+t*m[3]+m[5]])*1024
    def map(self,a,b,low,high,origin):
        f=self.choose(a,b,low,high);name=f['name']
        if 'doors' in name.lower().replace('\\','/').rsplit('/',1)[-1]:
            # Source arch/leaf atlases belong to TFE's shaped doorway brushes.
            # Rectangular SSA surrounds use plain masonry instead.
            self.arch_replacements+=1
            return self.b.frame_material(),round((a[0]+a[1])*40)%256,round(origin)%256
        raw=self.b.resources.bytes(name)
        _,mexw,mexh,_,_,_=struct.unpack_from('<6I',raw,12);im=self.b.resources.image(name)
        ua=self.uv(f,a[0],origin/40,a[1]);ub=self.uv(f,b[0],origin/40,b[1]);up=self.uv(f,a[0],origin/40+1,a[1])
        du=(ub-ua)/math.dist(a,b);dv=up-ua;swap=abs(du[1])>abs(du[0])
        if swap:im=im.transpose(Image.Transpose.TRANSPOSE);ua=ua[::-1];du=du[::-1];dv=dv[::-1];mexw,mexh=mexh,mexw
        sx=-1 if du[0]<0 else 1;sy=-1 if dv[1]>0 else 1
        # Quantize the authored repeat, then fit both axes by the same factor.
        # A short trim is repeated into a legal 32px sheet, never stretched to
        # 32px. Independent axis clamps distorted very rectangular source art.
        dx=abs(du[0]);dy=abs(dv[1]);dx=dx if dx>.001 else dy or 20;dy=dy if dy>.001 else dx
        desired=(mexw*20/dx,mexh*20/dy)
        # SSA has no independent UV scale. Use one power-of-two artwork scale
        # nearest the requested density rather than baking source UV skew into
        # stretched pixels. Rectangular murals and trim bands keep their shape.
        scale=min(1,2**round(math.log2(max(1/512,math.sqrt(desired[0]/im.width*desired[1]/im.height)))))
        w=max(1,round(im.width*scale));h=max(1,round(im.height*scale));shrink=max(1,max(w,h)//512)
        w=max(1,w//shrink);h=max(1,h//shrink)
        key=(name,w,h,swap,sx,sy)
        if key not in self.cache:
            if len(self.cache)>=24:
                # A bounded family cannot retain every unusual mapping variant.
                peers=[k for k in self.cache if k[0]==name and k[3]==swap and k[1]*h==k[2]*w]
                if peers:key=min(peers,key=lambda k:abs(math.log2(k[1]/w))+abs(math.log2(k[2]/h))+(k[3:]!=(swap,sx,sy))*10)
            if key not in self.cache:
                alias=f'W{len(self.cache):03}';path=f'images/walls/{alias.lower()}.png'
                if sx<0:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                if sy<0:im=im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
                tile=im.resize((w,h),Image.Resampling.LANCZOS)
                im=Image.new('RGB',(max(32,w),max(32,h)))
                for ty in range(0,im.height,h):
                    for tx in range(0,im.width,w):im.paste(tile,(tx,ty))
                self.b.put(path,encode(im.width,im.height,self.b.indexed(im),self.b.palette));self.b.aliases[alias]=self.b.asset('material',alias.lower(),image=path)
                self.cache[key]=alias
                self.texture_audit[alias]=dict(source=name,source_pixels=list(self.b.resources.image(name).size),authored_repeat=list(desired),repeat=[w,h],sheet=list(im.size),transposed=bool(swap),common_reduction=shrink)
        old_swap=swap
        name,w,h,swap,sx,sy=key
        if swap!=old_swap:ua=ua[::-1];mexw,mexh=mexh,mexw
        return self.cache[key],round(sx*ua[0]/mexw*w*2)%(w*2),round(sy*ua[1]/mexh*h*2)%(h*2)
