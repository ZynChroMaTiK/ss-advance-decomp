"""Original pixel art constructed directly in the single Egypt index space."""
import math
import random
import struct
from PIL import Image, ImageDraw
from png_profile import encode, palette_bytes


class Studio:
    def __init__(self, rom):
        self.palette = list(struct.unpack_from('<256H', rom, 0x454a5c))
        rgb = [tuple(((v >> shift) & 31)*255//31 for shift in (0, 5, 10)) for v in self.palette]
        def index(hexcolor):
            color = bytes.fromhex(hexcolor)
            return min((i for i in range(1, 255) if i != 35),
                       key=lambda i: sum((v-w)**2 for v,w in zip(color, rgb[i])))
        self.ink, self.deep, self.slate, self.ash, self.dust, self.sand, self.light, self.ivory = map(
            index, '100e1a 202034 383545 5a5154 947362 b4926e ebbe7a fff3be'.split())
        self.rust, self.copper, self.gold, self.fire, self.red = map(
            index, '5f241c b65324 f59332 ffce48 d62613'.split())
        self.sea, self.teal, self.foam, self.glow = map(index, '103845 116675 3cabb0 94fcdb'.split())
        self.floor = dict(stone=index('80695a'), path=index('a98351'), pool=index('214968'),
                          lava=index('e43105'), vault=index('382e32'), upper=index('b7a16a'))
        assert self.floor['pool'] not in [v for k,v in self.floor.items() if k != 'pool']

    def export(self, im, mask=False):
        return encode(*im.size, im.tobytes(), self.palette, mask)

    def stone(self, blue=False):
        rng = random.Random(111+blue)
        im = Image.new('P', (128,128), self.ink)
        d = ImageDraw.Draw(im)
        shades = ([self.deep,self.sea,self.teal,self.foam] if blue else
                  [self.slate,self.ash,self.dust,self.sand,self.light])
        for j in range(8):
            for i in range(-1,4):
                x,y = i*32+16*(j%2), j*16
                k = rng.choice([1,1,1,1,2] if blue else [1,2,2,2,2,3])
                d.rectangle((x,y,x+30,y+14),shades[k])
                d.line([(x,y+13),(x,y),(x+29,y)],shades[k+1])
                d.line([(x+1,y+14),(x+30,y+14),(x+30,y+1)],shades[k-1])
                for _ in range(17):
                    u,v=x+rng.randrange(1,28),y+rng.randrange(1,14)
                    d.line((u,v,u+rng.choice([0,0,1,2]),v),rng.choice(shades[k-1:k+2]))
        for y in (0,112):
            for b,color in enumerate((self.ink,self.light,self.copper,self.rust,self.ink,self.sea,
                                      self.sea,self.sea,self.sea,self.sea,self.sea,self.ink,
                                      self.gold,self.copper,self.rust,self.ink)):
                d.line((0,y+b,127,y+b),color)
            for x in range(0,128,8):
                d.polygon([(x,y+8),(x+3,y+5),(x+6,y+8),(x+3,y+10)],self.gold)
        return im

    def emblem(self, d, x, y, radius, on):
        for r,color in ((radius,self.ink),(radius-2,self.gold),(radius-4,self.rust),
                        (radius-6,self.light),(radius-7,self.deep),(radius-10,self.sea)):
            d.ellipse((x-r,y-r,x+r,y+r),color)
        for a in range(0,360,30):
            u=x+round((radius-5)*math.cos(math.radians(a)))
            v=y+round((radius-5)*math.sin(math.radians(a)))
            d.rectangle((u-1,v-1,u+1,v+1),self.ivory)
        d.ellipse((x-10,y-15,x+10,y+5),self.glow if on else self.red,self.ink)
        for dy in (3,9):
            for i in range(-15,16):
                h=y+dy+round(2*math.sin(i*.34))
                d.line((x+i,h,x+i,h+3),self.ink)
                d.line((x+i,h,x+i,h+1),self.foam if on else self.gold)

    def tile(self, name, phase=0):
        if name == 'fence':
            im=Image.new('P',(64,128))
            d=ImageDraw.Draw(im)
            for x in range(0,64,16):
                d.rectangle((x,0,x+5,127),self.copper,self.ink)
                d.line((x+1,0,x+1,127),self.gold)
                for y in range(0,128,32):
                    d.polygon([(x+2,y),(x+10,y+10),(x+2,y+20),(x-6,y+10)],self.rust,self.ink)
                    d.rectangle((x,y+7,x+4,y+13),[self.foam,self.glow,self.teal,self.sea][(phase+x//16+y//32)%4])
            for y in (2,61,120):
                d.rectangle((0,y,63,y+5),self.rust,self.ink)
                d.line((0,y+1,63,y+1),self.gold)
            return im
        im=self.stone(name not in ('wall','exit'))
        d=ImageDraw.Draw(im)
        if name in ('closed','open','exit'):
            self.emblem(d,64,61,41,name!='closed')
            if name=='exit':
                for x in (14,100):
                    d.polygon([(x,50),(x+14,64),(x,78),(x,70),(x+6,64),(x,58)],self.ivory,self.ink)
        if name=='gate':
            for x in range(0,128,16):
                d.rectangle((x,0,x+13,127),self.rust,self.ink)
                d.rectangle((x+1,1,x+10,126),self.copper,self.gold)
                for y in (7,118):
                    d.ellipse((x+3,y-2,x+9,y+4),self.gold,self.ink)
            self.emblem(d,64,64,32,False)
        if name=='pump':
            for x in (16,104):
                d.rectangle((x-3,16,x+9,111),self.ink)
                d.rectangle((x,17,x+6,110),self.teal)
                for y in range(12):
                    d.rectangle((x,18+y*8,x+6,22+y*8),[self.sea,self.teal,self.foam,self.glow][(phase+y)%4])
            for a in range(0,360,45):
                v=math.radians(a+phase*11.25)
                points=[(64+round(math.cos(v+da)*r),64+round(math.sin(v+da)*r))
                        for da,r in ((-.35,18),(-.12,43),(.14,40),(.24,18))]
                d.polygon(points,self.copper,self.ink)
                d.line(points[:2],self.light)
        return im

    def prop(self, name):
        if name=='reeds':
            im=Image.new('P',(48,48))
            d=ImageDraw.Draw(im)
            for i in range(-20,21,4):
                y=3+abs(i)+i*i%11
                d.polygon([(23,47),(24+i//2,y+6),(24+i,y),(24+i//2+3,y+12),(28,47)],
                          self.teal if i%8 else self.sea,self.ink)
                d.line((24+i,y,24+i//2,y+7),self.foam)
                if i%8:d.ellipse((21+i,y-3,26+i,y+2),self.gold)
            return im
        im=Image.new('P',(48*4,96*8))
        d=ImageDraw.Draw(im)
        for side in range(8):
            for frame in range(4):
                x=24+48*frame;y=side*96
                d.rectangle((x-6,y+34,x+6,y+92),self.copper,self.ink)
                d.rectangle((x-4,y+36,x-2,y+91),self.gold)
                for h,w in ((90,17),(85,13),(75,9),(45,10),(39,14),(34,19)):
                    d.rectangle((x-w,y+h,x+w,y+h+5),self.rust,self.ink)
                    d.line((x-w+1,y+h+1,x+w-1,y+h+1),self.light)
                d.polygon([(x-20,y+25),(x+20,y+25),(x+13,y+37),(x-13,y+37)],self.sea,self.gold)
                for i in range(-11,12,4):
                    top=y+3+abs(i)+((frame*11+i*7)%8)
                    d.polygon([(x+i-4,y+24),(x+i+frame-2,top),(x+i+4,y+24)],self.gold)
                    d.line((x+i,y+22,x+i,top+7),self.ivory)
                dx=round(math.sin(side*math.pi/4)*6)
                d.rectangle((x+dx-1,y+52,x+dx+1,y+70),self.teal if side>2 and side<6 else self.glow)
        return im

    def landscape(self, stage, panel=False):
        w,h=(128,128) if panel else (640,120)
        horizon=82 if panel else 78
        im=Image.new('P',(w,h),self.deep)
        d=ImageDraw.Draw(im)
        rng=random.Random(513+stage)
        tones=[[self.deep,self.slate,self.rust,self.copper,self.gold,self.light],
               [self.ink,self.deep,self.sea,self.teal,self.foam,self.glow],
               [self.deep,self.slate,self.ash,self.dust,self.light,self.ivory]][stage]
        for y in range(horizon):
            t=max(0,(y-12)*5/(horizon-12))
            k=int(t)
            for x in range(w):
                im.putpixel((x,y),tones[k+int((x%2+2*(y%2)+.5)/4<t-k)])
        for _ in range(w//2):
            x,y=rng.randrange(w),rng.randrange(6,52)
            d.point((x,y),self.ivory)
        sun=(67 if panel else 83, [47,31,55][stage])
        x,y=sun
        r=25 if panel else 19
        d.ellipse((x-r,y-r,x+r,y+r),self.ivory)
        if stage==1:d.ellipse((x-r+5,y-r-3,x+r+3,y+r-4),self.deep)
        for _ in range(w//6):
            x,y=rng.randrange(w),rng.randrange(42,78)
            d.line((x,y,x+rng.randrange(6,35),y),tones[3+(y>58)])
        for i in range(-2,w//56+2):
            x=i*56+7
            t=rng.randrange(46,71)
            d.polygon([(x-45,horizon),(x,t),(x+45,horizon)],self.ash)
            d.polygon([(x-45,horizon),(x,t),(x+8,horizon)],self.slate)
        for x in range(2,w,116):
            for u in (x,x+23):
                d.polygon([(u,horizon),(u+4,51),(u+9,46),(u+14,51),(u+17,horizon)],self.deep)
                d.line((u+13,52,u+16,horizon-1),self.copper)
                d.rectangle((u+6,53,u+9,64),self.rust)
            d.rectangle((x+9,58,x+31,62),self.deep)
        d.rectangle((0,horizon,w,h),self.sea)
        for _ in range(w*3):
            x,y=rng.randrange(w),rng.randrange(horizon+1,h)
            tint=rng.choice((self.light,self.gold)) if abs(x-sun[0])<14 else rng.choice((self.teal,self.deep))
            d.line((x,y,x+rng.randrange(1,13),y),tint)
        if panel:
            for x in (0,114):
                d.polygon([(x-6,128),(x+2,15),(x+7,3),(x+11,15),(x+24,128)],self.ink)
            d.polygon([(20,102),(105,102),(85,112),(33,112)],self.ink)
            d.line((51,55,51,100),self.ink,2)
            d.polygon([(53,55),(91,87),(53,96)],self.rust,self.ink)
            d.line((55,60,83,85),self.gold)
            for i,c in ((0,self.ink),(2,self.gold),(4,self.ink)):d.rectangle((i,i,127-i,127-i),outline=c)
        else:
            for y in range(h):
                im.putpixel((w-1,y),im.getpixel((0,y)))
            d.rectangle((0,0,w,3),self.deep)
            d.rectangle((0,h-4,w,h),self.sea)
        return im
