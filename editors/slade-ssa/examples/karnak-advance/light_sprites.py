"""Source-model light holders as directional scenery, without portal cuts."""
import math
from decorations import sprite_bank


def install(b):
    from create import project
    records=[];skipped=[];banks={}
    for e in b.world['entities']:
        model=e.get('model','')
        if not any(name in model for name in ('FireHolder16','FireHolder51')):continue
        x,y,z=e['placement'][:3]
        sector,pos=b.locate((x,z),8);sec=b.source['sector'][sector]
        # Keep source placements. Wall-mounted or stacked-space holders without
        # a corresponding support in the flattened map must not float or move
        # into a neighbouring room merely to pass admission.
        if math.dist(pos,project(x,z))>8 or abs(y*40-sec['heightfloor'])>32:
            skipped.append(dict(entity=e['id'],reason='No matching floor/support'));continue
        md=e['model_data'];stretch=tuple(md['stretch']);key=(model,md['textures'][0],stretch)
        if key not in banks:
            # Static holders use this pose's base, not the minimum over unused
            # animation frames (which floated the body and clipped its top).
            banks[key]=sprite_bank(b,f'light-holder-{len(banks)}',model,key[1],stretch=stretch,radius=8,padding=0,pose_floor=True)
        obj,info=banks[key]
        if sec['heightceiling']-sec['heightfloor']<info['height']*2:
            skipped.append(dict(entity=e['id'],reason='Insufficient ceiling clearance'));continue
        if not b.add_thing(100,(x,z),f'light-{e["id"]}',angle=round(270-e['placement'][3])%360,clearance=8,user_ssa_definition=obj):
            skipped.append(dict(entity=e['id'],reason='Occupied placement'));continue
        records.append(dict(entity=e['id'],position=pos,floor=sec['heightfloor'],**info))
    assert {1771,1790,1807,1809,1847,1848}<=set(r['entity'] for r in records),'Every former fence holder must survive as scenery'
    return records,skipped
