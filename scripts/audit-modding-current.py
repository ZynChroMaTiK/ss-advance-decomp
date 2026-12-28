"""Second implementation audit: isolated observations, not acceptance tests."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'editors/slade-ssa/backend'))
import ssa_tool as tool
import map_source


def edit(root, rel, **fields):
    path = root / rel
    obj = tool.read_json(path)
    obj.update(fields)
    path.write_bytes(tool.dump(obj))


def attempt(call):
    try:
        return {'returned':call()}
    except Exception as error:
        return {'exception':type(error).__name__, 'message':str(error)}


def validate(root):
    return attempt(lambda: tool.validate(root))


def main():
    observations = []
    build = (ROOT / 'build').resolve()
    build.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='ssa-current-audit-', dir=build) as scratch:
        scratch = Path(scratch).resolve()
        assert scratch.is_relative_to(build)

        def case(name, run):
            root = scratch / name
            tool.init(root, 'audit')
            tool.new_map(root, 'first')
            observations.append({'case':name, 'observed':run(root)})

        case('valid_baseline', validate)

        def overwrite(root):
            rel = tool.add(root, 'locale', 'test')
            source = (root / rel).read_bytes()
            (root / 'resources.zip').write_bytes(source)
            m = tool.manifest(root)
            m['assets']['audit:locale/test'] = 'resources.zip'
            tool.save_manifest(root, m)
            before = validate(root)
            refresh = attempt(lambda: tool.refresh_resources(root))
            return {'before':before, 'refresh':refresh, 'registered_definition_replaced':(root/'resources.zip').read_bytes()!=source,
                    'after':validate(root)}
        case('generated_resource_overwrites_registered_definition', overwrite)

        def no_journal(root):
            journal = root / '.ssa-transaction'
            journal.mkdir()
            (journal/'0').write_bytes(b'original backup')
            return {'validate':validate(root),'recover':attempt(lambda:tool.recover(root)),
                    'still_locked':journal.exists()}
        case('interruption_before_journal_publication', no_journal)

        def cleanup_failure(root):
            target = root / 'cleanup-probe.txt'
            target.write_bytes(b'original')
            with patch.object(tool.shutil, 'rmtree', side_effect=OSError('injected cleanup failure')):
                commit = attempt(lambda:tool.commit_files(root,{target:b'changed'}))
            return {'commit':commit,'committed_bytes':target.read_text(),'journal_exists':(root/'.ssa-transaction/journal.json').exists(),
                    'recover':attempt(lambda:tool.recover(root)), 'validate':validate(root)}
        case('cleanup_failure_after_commit', cleanup_failure)

        def add_failure(root):
            original = tool.write_atomic
            def fail_manifest(path, data):
                if path.name == 'mod.json':
                    raise OSError('injected manifest write failure')
                return original(path,data)
            with patch.object(tool,'write_atomic',side_effect=fail_manifest):
                result = attempt(lambda:tool.add(root,'locale','new'))
            return {'add':result,'orphan_exists':(root/'definitions/locale/new.locale.json').exists(),
                    'registered':'audit:locale/new' in tool.manifest(root)['assets'],
                    'retry':attempt(lambda:tool.add(root,'locale','new'))}
        case('definition_creation_partial_failure',add_failure)

        def map_failure(root):
            with patch.object(tool,'encode_source',side_effect=OSError('injected map serialization failure')):
                result = attempt(lambda:tool.new_map(root,'new'))
            return {'create':result,'registered':'audit:map/new' in tool.manifest(root)['assets'],
                    'source_exists':(root/'maps/new.udmf').exists(),'retry':attempt(lambda:tool.new_map(root,'new'))}
        case('map_creation_partial_failure',map_failure)

        def project_limit(root):
            total = sum(p.stat().st_size for p in root.rglob('*') if p.is_file())
            output = root.parent/'limit.ssaproj'
            with patch.object(tool,'MAX_PROJECT',total+1):
                exported = attempt(lambda:tool.pack(root,output))
                imported = attempt(lambda:tool.unpack(output,root.parent/'limit-restored'))
            return {'scaled_limit':total+1,'export':exported,'import':imported}
        case('export_import_limit_disagreement',project_limit)

        def switch_missing(root):
            rel = tool.add(root,'family','second')
            edit(root,rel,materials={'wall':'audit:material/wall'},aliases={'SSAWALL':'audit:material/wall'})
            m=tool.manifest(root)
            m['editor']['family']='audit:family/missing'
            tool.save_manifest(root,m)
            return {'validation':validate(root),'select_valid_family':attempt(lambda:tool.refresh_resources(root,'audit:family/second'))}
        case('cannot_switch_away_from_missing_editor_family',switch_missing)

        def mutate_map(root, before, after):
            path=root/'maps/first.udmf'
            source=map_source.read_source(path.read_bytes())
            assert before in source
            path.write_bytes(map_source.encode_source(source.replace(before,after,1)))
            return validate(root)
        case('string_blocking_flag',lambda r:mutate_map(r,'blocking = true;','blocking = "false";'))
        case('boolean_placement_type',lambda r:mutate_map(r,'type = 1;','type = true;'))
        case('unbounded_placement_height',lambda r:mutate_map(r,'angle = 0;','angle = 0; height = 1e100;'))
        case('unknown_elevation_policy',lambda r:mutate_map(r,'"floor_relative"','"unknown"'))
        case('coincident_line_vertices',lambda r:mutate_map(r,'y = 256;','y = 0;'))

        def semantic(root, kind, **fields):
            rel=tool.add(root,kind,'test')
            edit(root,rel,**fields)
            return validate(root)
        case('blend_alpha_outside_schema',lambda r:(edit(r,'definitions/material/wall.material.json',opacity={'mode':'blend','alpha':2}),validate(r))[1])
        case('unresolved_companion_placement',lambda r:(edit(r,'definitions/map/first.map.json',placements=[{'definition':'audit:object/missing'}]),validate(r))[1])
        case('malformed_behavior_states',lambda r:semantic(r,'behavior',initialState='missing',states={'idle':42}))
        case('malformed_script_actions',lambda r:semantic(r,'script',actions=[{'opcode':'does-not-exist'}]))
        case('subtitle_payload_wrong_type',lambda r:semantic(r,'cutscene',palette='audit:palette/main',panels=[{'text':'hello','durationMs':1,'subtitle':[]}]))

        def bad_current_palette(root):
            edit(root,'definitions/palette/main.palette.json',colors=[True]*256)
            return {'validate':validate(root),'refresh':attempt(lambda:tool.refresh_resources(root))}
        case('resource_palette_validation',bad_current_palette)

    tests = subprocess.run([sys.executable,'-m','unittest','discover','-s',str(ROOT/'editors/slade-ssa/tests'),'-v'],capture_output=True,text=True)
    native=json.loads((ROOT/'analysis/slade-ssa-validation.json').read_text())
    binary=ROOT/'build/slade-ssa/bin/Release'
    hashes={name:hashlib.sha256((binary/name).read_bytes()).hexdigest() for name in ('SLADE-SSA.exe','ssa-editor.zip')}
    report={'timestamp_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'scope':'second complete modding implementation audit',
        'baseline_exit':tests.returncode,'baseline_log':tests.stdout+tests.stderr,
        'native_rerun':False,'native_reason':'leave active editor session untouched',
        'previous_native_result':native['result'],'previous_native_timestamp':native['timestamp_utc'],
        'executable_matches':hashes['SLADE-SSA.exe']==native['executable_sha256'],
        'resources_match':hashes['ssa-editor.zip']==native['resource_sha256'],
        'observations':observations}
    output=ROOT/'analysis/modding-current-audit.json'
    output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'baseline_exit':tests.returncode,'observations':observations},indent=2))
    return tests.returncode


if __name__=='__main__':
    sys.exit(main())
