"""Private co-op campaign entry admission; deliberately not a playable mod."""
import hashlib,json,struct,tempfile
from pathlib import Path
import campaign_compiler,map_compiler,map_source,original_music,sound_compiler
from gameplay_compiler import resolve_placements
from map_references import index as identities
from png_profile import require
from sprite_editor import source_files

MAX_PLAN=65536

def compile_plan(root,campaign_id,plan,tool):
    require(isinstance(plan,dict) and set(plan)=={'format','version','campaign','players','maps'} and
            plan['format']=='ssa.coop-spawns' and type(plan['version']) is int and plan['version']==1 and
            plan['campaign']==campaign_id,'select an exact ssa.coop-spawns v1 plan for this campaign')
    players=plan['players'];require(type(players) is int and 2<=players<=16,'co-op plan requires 2..16 player slots')
    manifest=tool.manifest(root)
    require(isinstance(campaign_id,str) and campaign_id in manifest['assets'],'select a registered campaign ID')
    require(not any(manifest.get(k) for k in ('dependencies','overrides','graphics')),
            'co-op admission requires a standalone campaign with optional root sound and soundtrack replacements')
    def asset(identity):return tool.read_json(tool.safe_path(root,manifest['assets'][identity]))
    campaign=asset(campaign_id);require(campaign.get('format')=='ssa.campaign','select a campaign definition');maps=campaign['maps']
    require(isinstance(plan['maps'],dict) and set(plan['maps'])==set(maps),'provide exactly every campaign map')
    compiled=tool.zip_bytes(campaign_compiler.compile_campaign(root,campaign_id,tool))
    require(len(compiled)<=64*1024*1024,'campaign ZIP exceeds 64 MiB')
    result=b'SSACSP01'+struct.pack('<HHI',len(maps),players,0)+hashlib.sha256(compiled).digest()
    for identity in maps:
        obj=asset(identity);source=map_source.parse(map_source.read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
        wide=any(abs(v[d])>8192 for v in source['vertex'] for d in ('x','y'))
        _,cells=map_compiler.topology(source,obj.get('spatialProfile')=='sector-tree',wide)
        starts=plan['maps'][identity];require(isinstance(starts,list) and len(starts)==players,'every map needs one start per player slot')
        original=next(t for t in source['thing'] if t.get('type',1)==1)
        resolved=resolve_placements(obj,source['thing'],asset);cfg=resolved.get('gameplay',{})
        sector_ids=identities(source['sector']);movers={sector_ids[m['sector']] if isinstance(m['sector'],str) else m['sector'] for m in cfg.get('movers',[])}
        result+=campaign_compiler.string(identity,True)
        for slot,start in enumerate(starts):
            require(isinstance(start,dict) and set(start)=={'x','y','angle'} and all(type(v) is int for v in start.values()),'starts contain integer x/y/angle only')
            x,y,angle=(start[k] for k in ('x','y','angle'));bound=32000 if wide else 8192
            require(-bound<=x<=bound and -bound<=y<=bound and 0<=angle<360,'start coordinate/angle exceeds profile bounds')
            heading=(((90-angle)*65536//360)&65535)>>8
            if not slot:require((x,y,heading)==(original['x'],original['y'],(((90-original.get('angle',0))*65536//360)&65535)>>8),'slot 0 must retain the original campaign start')
            matches=[(i,poly) for i,poly in cells if map_compiler.inside(poly,(x,y),True)]
            require(len(matches)==1,'co-op start must be strictly inside one sector')
            sector,poly=matches[0];definition=source['sector'][sector]
            require(not definition.get('user_ssa_exit') and definition.get('user_ssa_surface','solid')=='solid' and sector not in movers,'co-op starts require static dry non-exit sectors')
            require(map_compiler.start_clear(poly,(x,y),obj.get('spatialProfile')=='sector-tree'), 'co-op start needs 48 units of boundary clearance')
            require(all(abs(x-s['x'])>=96 or abs(y-s['y'])>=96 for s in starts[:slot]),'co-op starts need 96 units of separation on one axis')
            require(all(abs(x-a['x'])>=256 or abs(y-a['y'])>=256 for a in cfg.get('actors',[])), 'co-op starts reserve 256 units on one axis from original actors, including dormant actors')
            for thing in source['thing']:
                if thing.get('type')!=100:continue
                collision=asset(thing['user_ssa_definition'])['collision'];radius=collision.get('radius',0)
                require(not radius or (x-thing['x'])**2+(y-thing['y'])**2>=(32+radius)**2,'co-op start overlaps scenery collision')
            result+=struct.pack('<hhHH',x,y,heading,0)
    entries={'campaign.zip':compiled,'spawns.bin':result}
    if manifest.get('soundtrack'):entries['original-music.bin']=original_music.compile_bank(root,tool)
    if manifest.get('sounds'):entries['original-sounds.bin']=sound_compiler.original(root,tool)
    return entries

def _pairs(pairs):
    result={}
    for key,value in pairs:
        require(key not in result,'duplicate co-op JSON key: '+key);result[key]=value
    return result

def export(source,campaign_id,plan_path,output,tool):
    source,plan_path,output=map(Path,(source,plan_path,output))
    require(output.suffix.lower()=='.zip' and not output.resolve().is_relative_to(source.resolve()) and output.resolve()!=plan_path.resolve(), 'save the private co-op ZIP outside the source and spawn plan')
    require(not plan_path.is_symlink() and not getattr(plan_path.lstat(),'st_file_attributes',0)&0x400 and plan_path.is_file(),'spawn plan must be a regular file')
    with plan_path.open('rb') as f:raw=f.read(MAX_PLAN+1)
    require(len(raw)<=MAX_PLAN,'spawn plan exceeds 64 KiB')
    plan=json.loads(raw,object_pairs_hook=_pairs);before=source_files(source)
    with tempfile.TemporaryDirectory(prefix='ssa-coop-admission-') as tmp:
        root=Path(tmp)
        for name,data in before.items():
            path=tool.safe_path(root,name);path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
        result=compile_plan(root,campaign_id,plan,tool)
    require(source_files(source)==before,'source changed during co-op compilation; retry')
    with plan_path.open('rb') as f:require(f.read(MAX_PLAN+1)==raw,'spawn plan changed during compilation; retry')
    tool.write_zip(output,result)
    return f'Compiled private co-op admission preview: {output}\nNot playable: networking and player-facing launch are not implemented.'
