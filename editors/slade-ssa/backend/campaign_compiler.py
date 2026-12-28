"""Bounded linear campaign preview; canonical assets remain JSON/PNG/WOD0."""
import re
import struct
import map_compiler
from map_source import parse, read_source
from png_profile import require
from loading_progress import report as loading_status, stage, run

PROFILE=b'{"format":"ssa.campaign-preview","version":1}\n'


def string(value, identity=False):
    require(isinstance(value,str) and 0<len(value)<128 and all(32<=ord(c)<=126 for c in value),
            'preview IDs/titles must be 1..127 printable ASCII characters')
    if identity: require(re.fullmatch('[a-z][a-z0-9_-]{0,47}:[a-z0-9_-]+(?:/[a-z0-9_-]+)*',value) is not None,'invalid preview asset ID')
    return value.encode('ascii').ljust(128,b'\0')


def compile_campaign(root,campaign_id,tool):
    validation=run(0,2000,tool.validate,root);require(not validation['errors'],'\n'.join(validation['errors']))
    manifest=tool.manifest(root)
    def asset(identity): return tool.read_json(tool.safe_path(root,manifest['assets'][identity]))
    campaign=asset(campaign_id)
    require(campaign['format']=='ssa.campaign','select a campaign definition')
    maps=campaign['maps']
    require(1<=len(maps)<=16 and len(maps)==len(set(maps)) and campaign['entryMap']==maps[0],
            'campaign preview needs 1..16 unique maps with entryMap first')
    require(not any(campaign[k] for k in ('variables','unlocks','loadout')),
            'campaign scripts/unlocks and custom loadouts are not supported yet')
    metadata=b'SSACAMP1'+struct.pack('<HHI',len(maps),int(campaign['inventoryCarry']),0)
    metadata+=string(campaign_id,True)+string(campaign['title'])
    entries={'campaign.json':PROFILE};tracks=[]
    for i,identity in enumerate(maps):
        loading_status('Compiling maps',i,len(maps),start=2000,end=9000)
        with stage(2000+7000*i//len(maps),2000+7000*(i+1)//len(maps)):
            obj=asset(identity);source=parse(read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
            require(len(obj['exits'])==1,'each campaign map needs exactly one named exit')
            name,target=next(iter(obj['exits'].items()))
            require(isinstance(name,str) and re.fullmatch('[a-z][a-z0-9_-]{0,63}',name) is not None,'invalid exit name')
            require(target==(maps[i+1] if i+1<len(maps) else 'end'), 'exit must target the next campaign map, or end on the final map')
            marked=[(index,s.get('user_ssa_exit')) for index,s in enumerate(source['sector']) if s.get('user_ssa_exit')]
            require(len(marked)==1 and marked[0][1]==name,'name one exit sector using user_ssa_exit')
            exit_sector=marked[0][0]
            points,cells=map_compiler.topology(source,obj.get('spatialProfile')=='sector-tree')
            starts=[t for t in source['thing'] if t.get('type',1)==1]
            require(len(starts)==1,'campaign maps need exactly one player start')
            start=starts[0]
            require(not map_compiler.inside(cells[exit_sector][1],(start['x'],start['y'])), 'exit sector cannot contain the player start')
            compiled=map_compiler.compile_map(root,identity,tool,campaign=True)
            require(not obj['music'] or set(obj['music'])=={'level'},'campaign music supports the level slot only')
            track=None
            if obj['music']:
                music=asset(obj['music']['level'])
                require(music['format']=='ssa.music' and music['playbackProfile']=='ft2-v1' and not music['cues'],
                        'select an ft2-v1 music definition without cues')
                require(0<=music['gain']<=4,'runtime XM gain must be 0..4')
                data=tool.safe_path(root,music['module']).read_bytes()
                require(len(data)<=8*1024*1024,'runtime XM exceeds 8 MiB')
                from xm_profile import validate as validate_xm
                validate_xm(data)
                track=(data,round(music['gain']*65536),int(music['loop']=='repeat'))
            tracks.append(track)
            entries[f'maps/{i:03}.zip']=tool.zip_bytes(compiled)
            metadata+=string(identity,True)+struct.pack('<HHI',exit_sector,i+1 if i+1<len(maps) else 65535,0)
    loading_status('Compiling maps',len(maps),len(maps),start=2000,end=9000)
    entries['campaign.bin']=metadata
    with stage(9000,10000):
        from presentation_compiler import compile_presentation
        loading_status('Preparing campaign resources')
        presentation=compile_presentation(root,campaign,maps,asset,tool)
        if presentation:entries['presentation.bin']=presentation
        if any(tracks):
            blob=bytearray(b'SSAXM001'+struct.pack('<II',len(maps),0)+bytes(16*len(maps)))
            for i,track in enumerate(tracks):
                if track:
                    data,gain,repeat=track
                    struct.pack_into('<IIII',blob,16+16*i,len(blob),len(data),gain,repeat)
                    blob+=data
            entries['music.bin']=bytes(blob)
            entries['campaign.json']=b'{"format":"ssa.campaign-preview","version":3}\n'
        if presentation:entries['campaign.json']=b'{"format":"ssa.campaign-preview","version":7}\n' if any(tracks) else b'{"format":"ssa.campaign-preview","version":5}\n'
        if any(asset(identity).get('musicEvents') for identity in maps):
            from event_music import compile_bank
            entries['music.bin']=compile_bank(root,maps,asset,tool)
            entries['campaign.json']=b'{"format":"ssa.campaign-preview","version":7}\n' if presentation else b'{"format":"ssa.campaign-preview","version":3}\n'
        from sound_compiler import campaign as compile_sounds
        sounds=compile_sounds(root,maps,asset,tool)
        if sounds:
            entries['sounds.bin']=sounds
            entries['campaign.json']=('{"format":"ssa.campaign-preview","version":%d}\n' % (9+2*('music.bin' in entries)+4*bool(presentation))).encode('ascii')
    require(sum(map(len,entries.values()))<=64*1024*1024,'campaign preview exceeds 64 MiB')
    return entries


def export(root,campaign_id,output,tool):
    require(output.suffix.lower()=='.zip' and not output.resolve().is_relative_to(root.resolve()),
            'save the campaign preview .zip outside the authoring mod')
    entries=compile_campaign(root,campaign_id,tool)
    require(len(tool.zip_bytes(entries))<=64*1024*1024,'campaign ZIP exceeds 64 MiB')
    tool.write_zip(output,entries)
    return f'Compiled campaign preview: {output}\nRun with --campaign-preview "{output}". Map-entry checkpoints are separate from original campaign saves.'
