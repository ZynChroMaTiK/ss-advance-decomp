"""Check Doom source decorations, fences, skies and unchanged music assets."""
import json,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/examples/doom-shareware'),str(ROOT/'editors/slade-ssa/backend')]
from wad import Wad,name
from map_source import parse
from png_profile import decode

pack=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'mods/doom-shareware.gro'
wad=Wad(ROOT/'build/doom-shareware/doom1.wad');evidence=[]
with zipfile.ZipFile(pack) as archive:
    manifest=json.loads(archive.read('mod.json'));assert manifest['release'] in ('0.2.0','0.3.0')
    report=json.loads(archive.read('PORT-REPORT.json'))
    palette=json.loads(archive.read('definitions/palette/main.palette.json'))['colors']
    for m in report['maps']:
        label=m['map'].lower();number=int(label[-1]);original=wad.map(number)
        source=parse(archive.read(f'maps/{label}.udmf').decode())
        assert len(m['original_sector_ids'])==len(source['sector'])
        skies=[]
        for i,sector in enumerate(source['sector']):
            expected=name(original['sectors'][m['original_sector_ids'][i]][3])=='F_SKY1'
            assert (sector['textureceiling']=='SSA000')==expected,(label,i)
            if expected:skies.append(i)
        assert skies==m['sky_cells']
        props=[t for t in source['thing'] if t['type']==100]
        assert len(props)==m['decorations'] and 0<len(props)<=(64 if manifest['release']=='0.3.0' else 16)
        if manifest['release']=='0.3.0':
            decor={2028,48,34,35,46,10,12,15,24,2035}
            originals={f'decor-{i}':t for i,t in enumerate(original['things']) if t[3] in decor and t[4]&2 and not t[4]&16}
            assert {t['user_ssa_id'] for t in props}==set(originals),(label,'missing decoration')
            assert len(props)==m['original_decorations']
        for t in props:
            definition=json.loads(archive.read(manifest['assets'][t['user_ssa_definition']]))
            if manifest['release']=='0.3.0':
                kind=originals[t['user_ssa_id']][3]
                solid={2028:(32,32),48:(32,32),35:(32,32),46:(32,32),2035:(20,84)}
                expected={'shape':'cylinder','radius':solid[kind][0],'height':solid[kind][1]} if kind in solid else {'shape':'none'}
                assert definition['collision']==expected,(label,kind)
            sprite=json.loads(archive.read(manifest['assets'][definition['sprite']]))
            png=decode(archive.read(sprite['image']),palette)
            assert png['masked'] and 0 in png['pixels'] and any(png['pixels'])
        fences=[l for l in source['linedef'] if l.get('sideback',-1)>=0 and source['sidedef'][l['sidefront']]['texturemiddle']!='-']
        assert len(fences)==m['fences']
        if number==1:assert len(fences)>=7 and len(source['sector'])>178
        sky_steps=[]
        for index,line in enumerate(source['linedef']):
            if line.get('sideback',-1)<0:continue
            front=source['sector'][source['sidedef'][line['sidefront']]['sector']]
            back=source['sector'][source['sidedef'][line['sideback']]['sector']]
            if front['textureceiling']==back['textureceiling']=='SSA000' and front['heightceiling']!=back['heightceiling']:
                sky_steps.append(index)
        evidence.append(dict(map=m['map'],sky_height_boundaries=sky_steps,decorations=len(props),fences=len(fences),sky_cells=len(skies),sky_flags_match_wad=True))
    with zipfile.ZipFile(ROOT/'build/doom-shareware/music-final.gro') as previous:
        music=[n for n in archive.namelist() if n.endswith('.xm')]
        assert len(music)==9
        for n in music:assert archive.read(n)==previous.read(n),n
out=dict(result='pass',maps=evidence,music_byte_identical=True,full_playthrough=False)
(ROOT/'analysis/doom-details-validation.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps(out,indent=2))
