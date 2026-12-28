"""Copper Tide floor plans. One character is a convex 512-unit sector."""
from map_fixtures import polygons
import map_references

# North is up. Blanks are masonry. Lowercase a/b are the boss summon pads.
PLANS = [
    ['   .E.H      ',
     '   .  .  .E. ',
     '   .WW.  . . ',
     'SDA.FF.E..1X ',
     '   .WW.  . . ',
     '   H.E.  .U. '],
    ['     E..H..  ',
     '     . LL .  ',
     '  .E.A.LL..  ',
     '  .  . FF E  ',
     '  H  .E..U.  ',
     '  .    .     ',
     'SD.    .1X   ',
     '  .WT  .     ',
     '  .W..E.     '],
    ['     .H..a..  ',
     '     . LL  .  ',
     '   ... .F.... ',
     'SDA..H....B1X ',
     '   ... .F.... ',
     '     . LL  .  ',
     '     .U..b..  '],
    ['q..p..q',
     '. . . .',
     '.H...H.',
     'p. F .p',
     '.H...H.',
     '. . . .',
     'q..p..q'],
]
NAMES=('quay','spillway','furnace','drydock')
TITLES=('The Sunken Quay','The Red Spillway','Heart of the Kiln','Dry Dock')
PITCH=512


def make(stage, colors, namespace):
    arena=stage==3
    plan=PLANS[stage]
    tiles={(x,len(plan)-1-row):ch for row,line in enumerate(plan)
           for x,ch in enumerate(line) if ch!=' '}
    if not arena:
        # Give the player a long sight line to the gate. The paired basins
        # are recessed one step and the centre of the causeway stays clear.
        tiles={(x+2 if x else 0,y):ch for (x,y),ch in tiles.items()}
        entry=next(y for (x,y),ch in tiles.items() if ch=='S')
        for x in (1,2):
            tiles[x,entry]='V'
            tiles[x,entry-1]='W'
            tiles[x,entry+1]='W'
    cells=list(tiles)
    tags=list(tiles.values())
    def pos(i,dx=0,dy=0):
        x,y=cells[i]
        return x*PITCH+256+dx,y*PITCH+256+dy
    def marker(tag):
        return tags.index(tag)
    def name(i):
        return f'room-{cells[i][0]}-{cells[i][1]}'
    def box(i):
        x,y=pos(i)
        return [(x-256,y-256),(x-256,y+256),(x+256,y+256),(x+256,y-256)]
    floors=[{'1':16,'X':32,'W':-16,'L':-16}.get(c,0) for c in tags]
    heights=[256 if c in 'SD' else 416 if c in 'LWFBA' else 320 for c in tags]
    data=polygons([box(i) for i in range(len(cells))],floors,heights)
    data['thing']=[]
    for i,sector in enumerate(data['sector']):
        ch=tags[i]
        tone={'W':'pool','L':'lava','X':'upper','1':'path','S':'path','A':'path','T':'upper'}.get(ch,'stone')
        ceiling=0 if ch in 'SEWFABqpaLbV' or (arena and ch!='H') else colors['vault']
        sector.update(user_ssa_id=name(i),texturefloor=f'SSA{colors[tone]:03}',textureceiling=f'SSA{ceiling:03}')
        if ch=='X':sector['user_ssa_exit']='leave'
        if ch in 'WL':sector['user_ssa_surface']='water' if ch=='W' else 'lava'
    # Only the railing along the basin edge blocks movement. A second veil
    # across the entry to the outdoor court demonstrates a walk-through mask.
    sides=data['sidedef']
    for line in data['linedef']:
        side=sides[line['sidefront']]
        i=side['sector']
        ch=tags[i]
        if 'sideback' in line:
            back=sides[line['sideback']]
            j=back['sector']
            pair={ch,tags[j]}
            for surf in (side,back):
                surf.update(texturetop='GATE' if 'D' in pair else 'BLUE',texturebottom='WALL')
            if not arena and pair in ({'F','W'},{'F','L'},{'V','W'}):
                side['texturemiddle']=back['texturemiddle']='FENCE'
                line['blocking']=True
            continue
        u,v=(data['vertex'][line[key]] for key in ('v1','v2'))
        side['texturemiddle']=('EXIT' if ch in '1X' else 'PUMP' if ch in 'ATUp' or (ch=='W' and cells[i][0]==2) else
                              'BLUE' if ch in 'WLS' or (i+line['v1'])%5==0 else 'WALL')
        if ch=='S' and u['y']==v['y']==pos(i)[1]+256:
            line['user_ssa_id']='valve'
            side['texturemiddle']='CLOSED'
        if ch=='D':side['texturemiddle']='GATE'
    def place(i,kind,key='',dx=0,dy=0,angle=0,group=''):
        x,y=pos(i,dx,dy)
        t=dict(type=kind,x=x,y=y,angle=angle,height=0,user_ssa_id=f'place-{len(data["thing"])}')
        if key:t['user_ssa_definition']=namespace+':'+key
        if group:t['user_ssa_group']=group
        data['thing'].append(t)
    starts=[]
    if not arena:
        start=marker('S')
        for dx,dy in [(56,56),(-56,56),(56,-56),(-56,-56)]+[
                (x,y) for x in (-168,-56,56,168) for y in (-168,-56,56,168) if max(abs(x),abs(y))==168]:
            x,y=pos(start,dx,dy)
            starts.append(dict(x=x,y=y,angle=0))
        place(start,1,dx=56,dy=56)
    guards=0
    for i,ch in enumerate(tags):
        if ch in 'A1qV' or (ch=='.' and i%7==1):
            for dy in (-166,166):
                place(i,100,'object/brazier',-150,dy,angle=90 if dy<0 else 270)
        if ch in 'WFH' or (ch=='.' and i%5==2):
            place(i,100,'object/reeds',132,-168)
            place(i,100,'object/reeds',176,-141)
        if ch=='H':
            place(i,102,'pickup/health')
            place(i,102,'pickup/shells',96,0)
        if ch=='E':
            enemy=('sentry','runner','brute','sentry','runner')[guards%5]
            place(i,101,'enemy/'+enemy,angle=180,group='ambush' if guards%2 else '')
            guards+=1
        if ch=='A' and stage<2:
            place(i,102,'pickup/gun',96,96)
        if ch=='B':place(i,101,'enemy/warden',angle=180)
        if ch in 'ab':place(i,101,'enemy/runner',angle=180,group='first-wave' if ch=='a' else 'second-wave')
        if ch=='X' and stage==2:place(i,102,'pickup/key',group='seal')
        if ch=='q':
            for dx,dy in ((-32,-32),(104,-32),(-32,104),(104,104)):
                place(i,2,dx=dx,dy=dy,angle=0 if cells[i][0]==0 else 180)
        if ch=='p':
            place(i,3)
            place(i,102,'pickup/gun',128,0)
    if arena:
        return data,dict(title=TITLES[stage],arenaRespawn=12),starts
    door=marker('D')
    movers=[dict(sector=door,kind='door',speed=4,waitTicks=300,radius=685)]
    if 'U' in tags:movers.append(dict(sector=marker('U'),kind='lift',lower=0,upper=64,speed=2,waitTicks=140))
    x,y=pos(marker('A'))
    game=dict(title=TITLES[stage],movers=movers,
              switches=[dict(id='sluice',line='valve',onTexture='OPEN',movers=[0])],
              events=[dict(id='open',afterSwitches=['sluice']),dict(id='rush',bounds=[x-248,y-248,x+248,y+248]),
                      dict(id='ebb',afterEvents=['rush'],delayTicks=1440)],
              encounters={'ambush':dict(afterEvent='rush',delayTicks=45)} if stage<2 else {},
              loadout=dict(health=125,armor=50,weapons=[1,2,3,5,6],selected=3,
                           ammo={'3':60,'5':220,'6':16}))
    if 'T' in tags:
        tx,ty=pos(marker('A'))
        game['teleports']=[dict(sector=marker('T'),x=tx,y=ty,angle=0)]
    if stage==2:
        game.update(exit='ankh',bossPhases=['first-wave','second-wave'],
                    encounters={'first-wave':dict(delayTicks=5),'second-wave':dict(delayTicks=12),
                                'seal':dict(afterKills=1)})
    # Use the editor's numeric-to-stable migration, then retain stable IDs.
    game=map_references.retarget({'gameplay':game},data,data)['gameplay']
    return data,game,starts
