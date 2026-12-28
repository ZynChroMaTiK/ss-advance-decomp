"""Six-level gameplay, per-episode artwork and authored dossier data."""
import struct, math
from PIL import Image
from png_profile import encode,palette_bytes
from layouts import design

NAMES=('arrival-court','meridian-gallery','lens-of-asterion','forum-of-echoes','sunken-archive','celestial-citadel')
TITLES=('Arrival Court','Meridian Gallery','Lens of Asterion','Forum of Echoes','Sunken Archive','Celestial Citadel')
DIRECTIONS=(
 'Cross the open court, then turn north inside the instrument hall. The raised gallery leads to the bronze-star threshold. The barred reliquary is a landmark, not the route.',
 'Climb the northern steps to the open terrace. The direct eastern causeway is screened; take the upper galleries around it and descend to the eastern balcony.',
 'Climb into the open rotunda. The eastern screen is locked. Circle through the north ambulatory to the instrument chamber and leave through its eastern threshold.',
 'Secure the Roman forum. The upper arcade loops around the instrument hall and offers a second approach. The star gate stands beyond the eastern hall.',
 'The lower shortcut is barred. Climb the north stair, cross the sun terrace and follow the aqueduct east. Descend south through the archive to its eastern exit.',
 'The celestial court has two approaches to the lens chamber. The northern ascent is open. Clear the defenders to reveal the golden ankh in the eastern sanctuary; collecting it ends the campaign.')

def artwork(root,rom,here,put,asset,tool):
    data=rom.read_bytes();palette=list(struct.unpack_from('<256H',data,0x454c5c))
    asset(root,'palette','rome',colors=palette,names={})
    atlas=Image.open(here/'art-source/episode-atlas.png').convert('RGB');w,h=atlas.size
    # Generated atlas has two skies above four wall panels (the split is at 41%).
    split=round(h*.412)
    def quant(im,pal,masked=False):
        p=Image.new('P',(1,1));p.putpalette(palette_bytes(pal));out=bytearray(im.convert('RGB').quantize(palette=p,dither=Image.Dither.NONE).tobytes())
        if masked:
            alpha=im.convert('RGBA').getchannel('A').tobytes()
            for i,a in enumerate(alpha):
                if a<128:out[i]=0
                elif out[i]==0:out[i]=1
        return encode(im.width,im.height,bytes(out),pal,masked)
    for episode, pal in enumerate((list(struct.unpack_from('<256H',data,0x454a5c)),palette)):
        name='egypt' if not episode else 'rome'
        sky=Image.open(here/f'art-source/sky-{name}.png').convert('RGB').resize((640,120),Image.Resampling.LANCZOS)
        # Join the panorama edges with a short symmetric crossfade.
        pix=sky.load()
        for y in range(120):
            for x in range(24):
                a,b=pix[x,y],pix[639-x,y];t=(24-x)/48
                pix[x,y]=tuple(round(a[k]*(1-t)+b[k]*t) for k in range(3))
                pix[639-x,y]=tuple(round(b[k]*(1-t)+a[k]*t) for k in range(3))
        # The renderer repeats the first/last row above/below the panorama.
        # Use one tint per edge and ease into it to avoid vertical streaks.
        # Applying identical weights across X preserves the horizontal seam.
        for edge,direction in ((0,1),(119,-1)):
            tint=tuple(round(sum(pix[x,edge][k] for x in range(640))/640) for k in range(3))
            for distance in range(8):
                y=edge+direction*distance;t=(1-distance/8)**2
                for x in range(640):
                    color=pix[x,y];pix[x,y]=tuple(round(color[k]*(1-t)+tint[k]*t) for k in range(3))
        name='egypt' if not episode else 'rome';put(root,'images/sky-'+name+'.png',quant(sky,pal))
        sid=asset(root,'sky',name,image='images/sky-'+name+'.png')
        obj=tool.read_json(root/f'definitions/sky/{name}.sky.json');obj['editor']['palette']='asterion:palette/'+('main' if not episode else 'rome');put(root,f'definitions/sky/{name}.sky.json',obj)
    family={'materials':{},'aliases':{}}
    for i,name in enumerate(('sandstone','teal','machine','stars')):
        im=atlas.crop((i*w//4,split,(i+1)*w//4,h)).resize((64,64),Image.Resampling.LANCZOS)
        path='images/rome-'+name+'.png';put(root,path,quant(im,palette))
        identity=asset(root,'material','rome-'+name,image=path)
        p=f'definitions/material/rome-{name}.material.json';o=tool.read_json(root/p);o['editor']['palette']='asterion:palette/rome';put(root,p,o)
        family['materials'][name]=identity;family['aliases']['SAND' if not i else name.upper()]=identity
    # Props and fence retain their silhouettes; only the palette is remapped.
    for name in ('fence','column','astrolabe','crystal','urn'):
        im=Image.open(root/f'images/{name}.png').convert('RGBA');path='images/rome-'+name+'.png';put(root,path,quant(im,palette,True))
        if name=='fence':
            identity=asset(root,'material','rome-fence',image=path,opacity={'mode':'masked','transparentIndex':0});kind='material'
            family['aliases']['FENCE']=identity;family['materials']['fence']=identity
        else:
            old=tool.read_json(root/f'definitions/sprite/{name}.sprite.json')
            identity=asset(root,'sprite','rome-'+name,image=path,frames=old['frames'],worldSize=old['worldSize']);kind='sprite'
            obj=tool.read_json(root/f'definitions/object/{name}.object.json')
            asset(root,'object','rome-'+name,sprite=identity,collision=obj['collision'])
        p=f'definitions/{kind}/rome-{name}.{kind}.json';o=tool.read_json(root/p);o['editor']['palette']='asterion:palette/rome';put(root,p,o)
    asset(root,'family','rome',**family);p='definitions/family/rome.family.json';o=tool.read_json(root/p);o['editor']['palette']='asterion:palette/rome';put(root,p,o)
    rgb=[((v&31)*255//31,((v>>5)&31)*255//31,(v>>10)*255//31) for v in palette]
    return {name:min((i for i in range(1,255) if i!=35),key=lambda i:sum((rgb[i][c]-color[c])**2 for c in range(3))) for name,color in {'sand':(130,118,98),'slate':(72,58,51),'ceiling':(34,29,25)}.items()}

def gameplay(stage,data):
    from map_compiler import inside,cross
    from layouts import mover_sectors
    rooms,fences,props=design(stage);actors=[];used=[]
    door,lift=mover_sectors(stage)
    reached={0}
    while True:
        old=len(reached)
        for l in data['linedef']:
            if l.get('twosided') and not l['blocking']:
                pair={data['sidedef'][l[k]]['sector'] for k in ('sidefront','sideback')}
                if pair&reached:reached|=pair
        if len(reached)==old:break
    def point(index,clearance=72):
        if index in (door,lift) or rooms[index].get('stair') or rooms[index].get('gallery') or rooms[index].get('detail') or rooms[index].get('surface'):return None
        poly=rooms[index]['poly'];cx=sum(p[0] for p in poly)//len(poly);cy=sum(p[1] for p in poly)//len(poly)
        for dx,dy in ((0,0),(-96,0),(96,0),(0,96),(0,-96),(-128,96),(128,-96),(-64,-64),(64,64),(-160,0),(160,0),(0,160),(0,-160)):
            p=(cx+dx,cy+dy)
            if not inside(poly,p,True):continue
            if any(cross(a,poly[(j+1)%len(poly)],p)**2<clearance**2*((poly[(j+1)%len(poly)][0]-a[0])**2+(poly[(j+1)%len(poly)][1]-a[1])**2) for j,a in enumerate(poly)):continue
            if any((p[0]-x)**2+(p[1]-y)**2<(120 if clearance>=72 else 72)**2 for _,x,y in props):continue
            if any((p[0]-x)**2+(p[1]-y)**2<(100 if clearance>=72 else 64)**2 for x,y in used):continue
            used.append(p);return p
        return None
    enemy_types=([9,8,7],[9,5,8,13],[5,11,10,8],[9,13,12,5],[6,10,11,12],[5,12,10,16])[stage]
    for n in sorted(reached):
        if n==0 or n==len(rooms)-1:continue
        p=point(n)
        if p:
            kind=enemy_types[len(actors)%len(enemy_types)]
            a=dict(type=kind,x=p[0],y=p[1],angle=180)
            if len(actors)%3==1:a.update(activateSector=n,delayTicks=35)
            actors.append(a)
    enemies=len(actors)
    # The entrance switch both unlocks the gate and wakes a delayed defender.
    if len(actors)>1:
        actors[1].pop('activateSector',None);actors[1]['afterSwitch']='gate';actors[1]['delayTicks']=35
    # Supplies are on the playable route. Weapons use original pickup behavior.
    pickups=[27 if stage==0 else (28,31,29,35,32)[stage-1],39,36,55,56,57]
    if stage>=3:pickups=[pickups[0],34 if stage==3 else 33]+pickups[1:]+[60,62]
    for n in sorted(reached):
        if n==len(rooms)-1:continue
        p=point(n,36)
        if p and pickups:actors.append(dict(type=pickups.pop(0),x=p[0],y=p[1]))
    for n in sorted(reached,reverse=True):
        if n==len(rooms)-1:continue
        while pickups:
            p=point(n,36)
            if not p:break
            actors.append(dict(type=pickups.pop(0),x=p[0],y=p[1]))
    if stage==5:
        poly=rooms[-1]['poly'];actors.append(dict(type=48,x=sum(p[0] for p in poly)//len(poly),y=sum(p[1] for p in poly)//len(poly),afterKills=enemies))
    weapons=[1,2]+([3] if stage else [])+([4,5] if stage>=3 else [])
    return dict(title=TITLES[stage],actors=actors,exit='ankh' if stage==5 else 'sector',
        switches=[dict(id='gate',line='gate-switch',onTexture='SWON',movers=[0])],
        movers=[dict(sector=door,kind='door',speed=2,waitTicks=180,radius=576),
                dict(sector=lift,kind='lift',lower=rooms[lift]['floor'],upper=rooms[lift]['lift_target'],speed=1,waitTicks=150)],
        loadout=dict(weapons=weapons,selected=2 if not stage else 3,health=100,armor=25 if stage>=3 else 0,
            ammo={'3':40,'4':100,'5':100,'6':10,'7':5,'8':1,'9':5,'10':5}))
