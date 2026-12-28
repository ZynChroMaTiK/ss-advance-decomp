"""Deterministic build-time package resolution for the static campaign profile.

No plugins/scripts execute, no downloads or version guesses, no ROM overrides.
The native game consumes the linked result, not these source packages.
"""
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
import zipfile
from catalog import schema, validate_shape
from png_profile import require
import campaign_compiler
from bounded_zip import open_zip

CAPABILITIES=('indexed-world-v1','static-maps-v1','linear-campaign-v1','static-sprites-v1','masked-portals-v1','xm-music-v1','campaign-presentation-v1','original-gameplay-v1','sector-movers-v1','use-switches-v1','architecture-v1','sector-tree-v1','sector-teleports-v1','wide-coordinates-v1','region-events-v1','decorative-sprites-v1','event-music-v1','campaign-sounds-v1','ambient-emitters-v1')
KINDS={'sound','emitter','palette','material','family','map','campaign','sprite','object','music','cutscene','sky','netricsa','enemy','pickup'}
VERSION=re.compile(r'(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\Z')
BASE_SHA1='4ff48d8c18b70a5184758f1917343ae85a70858e'
MAX_FILES=4096


def canonical(obj):
    return (json.dumps(obj,sort_keys=True,separators=(',',':'),ensure_ascii=True,allow_nan=False)+'\n').encode()


def digest(data):return hashlib.sha256(data).hexdigest()


def check_manifest(m):
    require(not m.get('graphics'),'original graphics mods are standalone; they cannot be linked into custom campaigns')
    require(not m.get('soundtrack'),'original soundtrack replacements cannot be linked into custom campaigns')
    require(not m.get('sounds'),'original sound replacements cannot be linked into custom campaigns')
    require(VERSION.fullmatch(m['release']) is not None,'release must be an exact major.minor.patch version')
    require(len(m['dependencies'])<=16,'too many dependencies')
    seen=set()
    for dep in m['dependencies']:
        require(isinstance(dep,dict) and set(dep)=={'id','release'} and isinstance(dep['id'],str) and
                isinstance(dep['release'],str) and VERSION.fullmatch(dep['release']) is not None,'dependency needs id and exact release')
        require(dep['id']!=m['id'] and dep['id'] not in seen,'duplicate/self dependency');seen.add(dep['id'])
    caps=m['requiredCapabilities']
    require(all(isinstance(c,str) and c in CAPABILITIES for c in caps) and len(caps)==len(set(caps)), 'unsupported/duplicate required capability')
    for target,replacement in m['overrides'].items():
        require(isinstance(target,str) and isinstance(replacement,str) and not target.startswith('base:') and
                replacement.startswith(m['id']+':') and target!=replacement,'override requires a custom target and an owned replacement')


def snapshot(source,destination,tool,*,materialize=True):
    """Snapshot bounded logical files, rejecting links and Windows path aliases."""
    files={};folded=set();total=0
    def put(name,data):
        nonlocal total
        tool.safe_path(destination,name)
        require(not name.startswith(('.git/','.ssa-')),'reserved/incomplete source mod: '+name)
        require(name.casefold() not in folded,'case-colliding source path')
        total+=len(data)
        require(len(files)<MAX_FILES and len(data)<=tool.MAX_FILE and total<=tool.MAX_PROJECT,'source package exceeds link limits')
        files[name]=data;folded.add(name.casefold())
    def link(path):
        status=path.lstat()
        return path.is_symlink() or bool(getattr(status,'st_file_attributes',0)&0x400)
    require(not link(source),'source links/reparse points are unsupported')
    if source.is_dir():
        for directory,dirs,names in os.walk(source,followlinks=False):
            for name in list(dirs):
                path=Path(directory)/name
                require(not link(path),'source links/reparse points are unsupported')
                if name=='.git':dirs.remove(name)
                require(not name.startswith('.ssa-'),'unfinished source transaction')
            for name in names:
                path=Path(directory)/name
                require(not link(path) and path.is_file(),'source must contain regular files')
                size=path.stat().st_size
                require(size<=tool.MAX_FILE,'source file too large')
                # Most authoring resources are tiny. Reserving the full 32 MiB
                # limit for each read makes repeated editor snapshots costly.
                # One extra byte detects growth; short reads detect truncation.
                with path.open('rb') as f:data=f.read(size+1)
                require(len(data)==size,'source file changed while reading; retry')
                put(path.relative_to(source).as_posix(),data)
        require(tool.GENERATED_INDEX not in files,'reserved authoring index in directory')
    else:
        require(source.suffix.lower() in ('.gro','.ssm','.ssaproj') and source.stat().st_size<=tool.MAX_PROJECT+tool.MAX_FILE,'select a mod directory or .gro')
        with open_zip(source, MAX_FILES, tool.MAX_PROJECT + tool.MAX_FILE) as archive:
            infos=archive.infolist();require(len(infos)<=MAX_FILES,'too many package entries')
            directories=set()
            for info in infos:
                if source.suffix.lower() in ('.gro','.ssm') and info.is_dir():
                    name=info.filename[:-1]
                    tool.safe_path(destination,name)
                    require(not name.startswith(('.git','.ssa-')) and name.casefold() not in directories,
                            'reserved/duplicate source directory')
                    require(info.file_size==0 and info.compress_type in (0,8) and not info.flag_bits&1 and
                            (info.external_attr>>16)&0o170000 in (0,0o040000),'unsupported source ZIP directory')
                    directories.add(name.casefold())
                    continue
                require(not info.is_dir() and info.compress_type in (0,8) and not info.flag_bits&1 and
                        (info.external_attr>>16)&0o170000 in (0,0o100000),'unsupported source ZIP entry')
                require(info.file_size<=tool.MAX_FILE and total+info.file_size<=tool.MAX_PROJECT,'source ZIP expands beyond limits')
                put(info.filename,archive.read(info))
            require(not directories.intersection(name.casefold() for name in files),'source file/directory collision')
        if source.suffix.lower()=='.ssaproj':require(tool.GENERATED_INDEX in files,'missing source package index')
        else:require(tool.GENERATED_INDEX not in files,'legacy authoring index is not part of .gro')
    if materialize:
        destination.mkdir(parents=True)
        for name,data in files.items():tool.write_atomic(tool.safe_path(destination,name),data)
    if tool.GENERATED_INDEX in files:
        index=tool.parse_json(files[tool.GENERATED_INDEX].decode('utf-8'))
        require(isinstance(index,dict) and set(index)=={'format','version','files','runtimeReady'} and index['format']=='ssa.editor.archive' and
                type(index['version']) is int and index['version']==1 and index['runtimeReady'] is False and isinstance(index['files'],dict),'invalid source index')
        require(index['files']=={name:digest(data) for name,data in files.items() if name!=tool.GENERATED_INDEX},'source index/hash mismatch')
        del files[tool.GENERATED_INDEX]
        if materialize:(destination/tool.GENERATED_INDEX).unlink()
    require('mod.json' in files,'missing mod.json')
    return files


class LinkedTool:
    """Only the internal merged mod can use a multi-namespace registry."""
    def __init__(self,tool):self.tool=tool
    def __getattr__(self,name):return getattr(self.tool,name)
    def validate(self,root):return self.tool.validate(root,linked=True)


def build(profile_path,tool,*,frozen_files=None):
    profile=tool.read_json(profile_path)
    require(isinstance(profile,dict) and set(profile)=={'format','version','packages','campaign','overrides'} and
            profile['format']=='ssa.build-profile' and type(profile['version']) is int and profile['version']==1,'invalid build profile')
    paths=profile['packages'];choice=profile['overrides']
    require(isinstance(paths,list) and 1<=len(paths)<=16 and all(isinstance(p,str) and p for p in paths),'select 1..16 package paths')
    require(isinstance(profile['campaign'],str) and isinstance(choice,dict) and all(isinstance(v,str) for v in choice.values()),'invalid campaign/override selection')
    sources=[(profile_path.parent/Path(p)).absolute() for p in paths]
    require(len({str(p.resolve()).casefold() for p in sources})==len(sources),'duplicate package source')
    with tempfile.TemporaryDirectory(prefix='ssa-link-') as temp:
        scratch=Path(temp);packages={};registry={};all_bytes=0
        for number,source in enumerate(sources):
            if frozen_files is None:
                root=scratch/str(number);files=snapshot(source,root,tool)
            else:
                # Private source_mod snapshot: reuse bytes/root, never rescan the
                # original editor files or skip the linker/consumer validators.
                require(paths[number]==f'packages/{number:03}', 'invalid frozen package root')
                prefix=paths[number]+'/'
                files={name[len(prefix):]:data for name,data in frozen_files.items() if name.startswith(prefix)}
                root=source
            all_bytes+=sum(map(len,files.values()))
            require(all_bytes<=tool.MAX_PROJECT,'combined source packages exceed 256 MiB')
            m=tool.manifest(root,graph=True);pid=m['id'];require(pid not in packages,'select exactly one release per package ID: '+pid)
            package={'manifest':m,'files':files,'root':root,'used':{'mod.json'}};packages[pid]=package
            for identity,path in m['assets'].items():
                require(isinstance(identity,str) and tool.ID.fullmatch(identity) is not None and identity.startswith(pid+':'),'asset outside owning namespace')
                require(path in files,'missing/wrong-case owned definition: '+path)
                obj=tool.read_json(root/path)
                require(isinstance(obj,dict) and isinstance(obj.get('format'),str),'definition needs a string format: '+path)
                kind=obj['format'].removeprefix('ssa.')
                require(kind in KINDS,'unsupported linked definition kind: '+kind)
                validate_shape(obj,schema(kind),identity);require(obj['id']==identity,'definition ID mismatch')
                tool.check_payload_paths(root,obj)
                require(identity not in registry,'duplicate asset ID');registry[identity]=(pid,path,obj);package['used'].add(path)
        order=[];visiting=set();done=set()
        def visit(pid):
            require(pid not in visiting,'dependency cycle: '+pid)
            if pid in done:return
            visiting.add(pid);deps=packages[pid]['manifest']['dependencies']
            for dep in deps:
                require(dep['id'] in packages,'missing dependency: '+dep['id'])
                require(packages[dep['id']]['manifest']['release']==dep['release'],'incompatible dependency release: '+dep['id'])
            for other in packages:
                if any(d['id']==other for d in deps):visit(other)
            visiting.remove(pid);done.add(pid);order.append(pid)
        for pid in packages:visit(pid)
        reachable={}
        for pid in order:
            reachable[pid]={pid}
            for dep in packages[pid]['manifest']['dependencies']:reachable[pid]|=reachable[dep['id']]
        def reference(owner,identity):
            require(isinstance(identity,str) and identity in registry,'unresolved asset: '+str(identity))
            require(registry[identity][0] in reachable[owner],'undeclared dependency for '+identity)
        declared={}
        for pid in order:
            for target,replacement in packages[pid]['manifest']['overrides'].items():
                reference(pid,target);reference(pid,replacement)
                require(registry[target][2]['format']==registry[replacement][2]['format'],'override type mismatch')
                declared.setdefault(target,[]).append(replacement)
        require(not set(declared)&{r for values in declared.values() for r in values},'override chains/cycles are unsupported')
        require(set(choice)<=set(declared),'profile selects an undeclared override')
        selected={}
        for target,values in declared.items():
            if target in choice:
                require(choice[target] in values,'profile winner is not declared');selected[target]=choice[target]
            else:
                require(len(values)==1,'ambiguous override: '+target);selected[target]=values[0]
        def resolve(identity):return selected.get(identity,identity)
        require(profile['campaign'] in registry and registry[profile['campaign']][2]['format']=='ssa.campaign','select a registered campaign')
        stage=scratch/'linked';stage.mkdir();assets={};runtime_files={pid:{} for pid in order}
        for identity,(owner,path,original) in registry.items():
            obj=copy.deepcopy(original);kind=obj['format'][4:];package=packages[owner]
            def ref(value):
                reference(owner,value);return resolve(value)
            def payload(value):
                require(value in package['files'],'missing/wrong-case owning-package payload: '+str(value))
                tool.author_path(package['root'],value);package['used'].add(value)
                dest='packages/'+owner+'/'+value;tool.write_atomic(tool.safe_path(stage,dest),package['files'][value]);return dest
            if kind=='campaign':
                obj['entryMap']=ref(obj['entryMap']);obj['maps']=[ref(v) for v in obj['maps']]
                require(not any(obj[k] for k in ('variables','unlocks','loadout')),'unsupported campaign execution fields')
                for chapter in obj['chapters']:
                    require(isinstance(chapter,dict) and set(chapter) in ({'event','cutscene'},{'event','cutscene','afterMap'}),'invalid campaign chapter')
                    chapter['cutscene']=ref(chapter['cutscene'])
                    if 'afterMap' in chapter:chapter['afterMap']=ref(chapter['afterMap'])
            elif kind=='map':
                obj['palette']=ref(obj['palette']);obj['family']=ref(obj['family'])
                for key in ('sky','netricsa'):
                    if obj[key]:obj[key]=ref(obj[key])
                obj['exits']={k:ref(v) if v!='end' else 'end' for k,v in obj['exits'].items()}
                require(not any(obj[k] for k in ('geometry','geometryHash','placements')),'unsupported linked map fields')
                obj['music']={k:ref(v) for k,v in obj['music'].items()}
                if 'musicEvents' in obj:obj['musicEvents']={k:ref(v) if v else '' for k,v in obj['musicEvents'].items()}
                if 'soundEvents' in obj:obj['soundEvents']={k:ref(v) for k,v in obj['soundEvents'].items()}
                for emitter in obj.get('ambientEmitters',[]):emitter['emitter']=ref(emitter['emitter'])
                obj['sourceMap']=payload(obj['sourceMap'])
                import map_source
                source_path=tool.safe_path(stage,obj['sourceMap'])
                source=map_source.parse(map_source.read_source(source_path.read_bytes()))
                if any(t.get('user_ssa_definition') for t in source['thing']):
                    for thing in source['thing']:
                        if thing.get('user_ssa_definition'):
                            thing['user_ssa_definition']=ref(thing['user_ssa_definition'])
                    text='namespace = "SSA";\n'
                    for block in map_source.KINDS:
                        for element in source[block]:
                            text+=block+' { '+' '.join(k+' = '+json.dumps(v)+';' for k,v in element.items())+' }\n'
                    tool.write_atomic(source_path,map_source.encode_source(text))
            elif kind=='family':
                for field in ('materials','aliases'):obj[field]={k:ref(v) for k,v in obj[field].items()}
            elif kind=='object':
                obj['sprite']=ref(obj['sprite'])
                require(not any(obj[k] for k in ('animation','interaction','health','drops','effects')),'unsupported linked object behavior')
            elif kind=='cutscene':
                obj['palette']=ref(obj['palette'])
                for panel in obj['panels']:
                    if panel.get('image'):panel['image']=payload(panel['image'])
            elif kind=='sound':
                obj['sample']=payload(obj['sample'])
            elif kind=='emitter':
                obj['sound']=ref(obj['sound'])
            elif kind=='music':
                obj['module']=payload(obj['module'])
            elif kind in ('enemy','pickup'):
                require(obj.get('baseType',0),'only original actor adapters are supported')
            elif kind=='sky':
                obj['image']=payload(obj['image'])
            elif kind=='sprite':
                obj['image']=payload(obj['image'])
            elif kind=='material':
                obj['image']=payload(obj['image']);obj['mips']=[payload(v) for v in obj['mips']]
            if obj.get('editor',{}).get('palette'):obj['editor']['palette']=ref(obj['editor']['palette'])
            dest='packages/'+owner+'/'+path;tool.write_atomic(tool.safe_path(stage,dest),tool.dump(obj));assets[identity]=dest
        campaign_id=resolve(profile['campaign']);campaign=registry[campaign_id][2]
        first=registry[resolve(campaign['maps'][0])][2] if campaign['maps'] else None
        require(first is not None,'campaign has no maps')
        merged={'format':'ssa.mod','version':1,'id':'linked','title':'Linked campaign','release':'0.1.0','dependencies':[],
                'requiredCapabilities':[],'overrides':{},'assets':assets,'editor':{'palette':resolve(first['palette']),'family':resolve(first['family'])}}
        tool.write_atomic(stage/'mod.json',tool.dump(merged))
        entries=campaign_compiler.compile_campaign(stage,campaign_id,LinkedTool(tool))
        for pid in order:
            package=packages[pid]
            runtime_files[pid]={name:digest(package['files'][name]) for name in sorted(package['used'])}
        entries['campaign.json']=canonical({'format':'ssa.campaign-preview','version':2+2*('music.bin' in entries)+4*('presentation.bin' in entries)+8*('sounds.bin' in entries)})
        lock={'format':'ssa.content-lock','version':1,'linker':'static-campaign-v1','baseRomSha1':BASE_SHA1,
              'campaign':profile['campaign'],'resolvedCampaign':campaign_id,'order':order,'overrides':selected,
              'packages':[{'id':pid,'release':packages[pid]['manifest']['release'],'files':runtime_files[pid]} for pid in order],
              'compiled':{name:digest(data) for name,data in sorted(entries.items())}}
        lock_bytes=canonical(lock);require(len(lock_bytes)<=1024*1024,'content lock exceeds 1 MiB')
        entries['content.lock.json']=lock_bytes
        entries['resolution.bin']=b'SSALINK1'+hashlib.sha256(lock_bytes).digest()
        require(len(tool.zip_bytes(entries))<=64*1024*1024,'linked campaign exceeds 64 MiB')
        return entries,lock,sources


def export(profile,output,tool):
    require(output.suffix.lower()=='.zip' and output.resolve()!=profile.resolve(),'linked preview output must be a separate .zip')
    # Check destinations before reading/compiling large inputs, and again against resolved sources.
    p=tool.read_json(profile)
    for value in p.get('packages',[]) if isinstance(p,dict) else []:
        if isinstance(value,str):
            source=(profile.parent/value).resolve()
            require(output.resolve()!=source and not output.resolve().is_relative_to(source),'output would modify a source package')
    entries,lock,sources=build(profile,tool)
    tool.write_zip(output,entries)
    return 'Linked campaign: '+str(output)+'\nPackage order: '+', '.join(lock['order'])+'\nRun with --campaign-preview. Embedded content.lock.json records ownership and selected overrides.'
