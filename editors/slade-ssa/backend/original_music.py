"""Original song IDs 110..133 replaced by bounded, self-contained FT2 XM."""
import struct
from loading_progress import run
from png_profile import require
from xm_profile import validate as validate_xm

PROFILE=b'{"format":"ssa.original-replacements","version":1}\n'

def validate_mapping(manifest):
    mapping=manifest.get('soundtrack',{})
    require(isinstance(mapping,dict) and len(mapping)<=24,'soundtrack must map at most 24 original music targets')
    for target,identity in mapping.items():
        require(target in {f'music/{i}' for i in range(110,134)},'invalid original music target: '+str(target))
        require(isinstance(identity,str) and identity in manifest.get('assets',{}),'soundtrack must reference a registered music definition')

def compile_bank(root,tool):
    from loading_progress import report as loading_status
    loading_status('Preparing music')
    m=tool.manifest(root);validate_mapping(m)
    require(m.get('soundtrack'),'soundtrack needs at least one replacement')
    blob=bytearray(b'SSAXMR01'+struct.pack('<II',24,0)+bytes(24*16))
    completed=0;count=len(m['soundtrack'])
    for i in range(24):
        identity=m['soundtrack'].get(f'music/{110+i}')
        if identity is None:continue
        loading_status('Preparing music',completed,count)
        music=tool.read_json(tool.safe_path(root,m['assets'][identity]))
        tool.validate_shape(music,tool.schema('music'))
        require(music['format']=='ssa.music' and music['playbackProfile']=='ft2-v1' and not music['cues'],
                'soundtrack needs ft2-v1 music without cues')
        tool.check_payload_paths(root,music)
        data=tool.safe_path(root,music['module']).read_bytes();validate_xm(data)
        require(len(data)<=8*1024*1024 and 0<=music['gain']<=4,'original XM size/gain exceeds limit')
        require(len(blob)+len(data)<=64*1024*1024,'original XM bank exceeds 64 MiB')
        struct.pack_into('<IIII',blob,16+16*i,len(blob),len(data),round(music['gain']*65536),int(music['loop']=='repeat'))
        blob+=data;completed+=1
    loading_status('Preparing music',completed,count)
    return bytes(blob)

def compile_replacements(root,rom,tool):
    validation=run(0,2500,tool.validate,root);require(not validation['errors'],'\n'.join(validation['errors']))
    m=tool.manifest(root);entries={}
    jobs=int(bool(m.get('graphics') or m['overrides']))+int(bool(m.get('soundtrack')))+int(bool(m.get('sounds')));job=0
    def compile(function,*args):
        nonlocal job
        result=run(2500+7500*job//jobs,2500+7500*(job+1)//jobs,function,*args);job+=1
        return result
    if m.get('graphics') or m['overrides']:
        from base_graphics import compile_overrides
        entries=compile(compile_overrides,root,rom,tool)
    if m.get('soundtrack'):
        entries['original-music.bin']=compile(compile_bank,root,tool);entries['preview.json']=PROFILE
    if m.get('sounds'):
        from sound_compiler import original
        entries['original-sounds.bin']=compile(original,root,tool);entries['preview.json']=PROFILE
    require(entries,'no original replacements')
    return entries
