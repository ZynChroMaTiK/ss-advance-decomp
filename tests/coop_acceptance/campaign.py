"""Build a three-map campaign exclusively through the public co-op compiler."""
from pathlib import Path
import runpy
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'editors/slade-ssa/backend'), str(ROOT / 'editors/slade-ssa/tests')]
import coop_compiler
import ssa_tool as tool
import map_source
from map_fixtures import polygons, text
from test_boss_phases import fixture
from test_sounds import wav

OUT = ROOT / 'build/coop-acceptance'


def build(players):
    OUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='team campaign ') as folder:
        root = Path(folder) / 'source'
        offset = 20000 if players == 16 else 0
        plan = fixture(root, players, players != 2, offset)
        tool.new_map(root, 'third')
        path = root / 'definitions/campaign/main.campaign.json'
        campaign = tool.read_json(path)
        campaign.update(title='Trial by fire', inventoryCarry=False)
        campaign['maps'].append('campaign:map/third')
        path.write_bytes(tool.dump(campaign))

        if players != 2:
            track = runpy.run_path(str(ROOT / 'scripts/test-coop-gameplay-music.py'))['track']
            change = track(root, 'change', 0.5, True)
            title = track(root, 'boss', 0.75, True)
            tool.add(root, 'sound', 'sample')
            sound_path = root / 'definitions/sound/sample.sound.json'
            sound = tool.read_json(sound_path)
            sound.update(sample='sounds/sample.wav', loop=False, spatial='mono', voiceLimit=32, gain=0.75)
            sound_path.write_bytes(tool.dump(sound))
            tool.write_atomic(root / sound['sample'], wav())
            manifest = tool.manifest(root)
            manifest['sounds'] = {f'sound/{i:03}': sound['id'] for i in range(0, 110, 2 if players == 4 else 1)}
            manifest['soundtrack'] = {f'music/{i}': title for i in range(110, 134, 2 if players == 4 else 1)}
            (root / 'mod.json').write_bytes(tool.dump(manifest))

        for index, name in enumerate(('first', 'second', 'third')):
            path = root / f'definitions/map/{name}.map.json'
            obj = tool.read_json(path)
            if players != 2:
                obj['spatialProfile'] = 'sector-tree'
            obj['exits'] = dict(leave=campaign['maps'][index+1] if index < 2 else 'end')
            height = max(1024, players * 160 + 384)
            source = polygons([[(x, 0), (x, height), (x+512, height), (x+512, 0)]
                               for x in range(0, 2560, 512)], ceilings=[384]*5, start=(768, 256))
            source['sector'][0]['user_ssa_exit'] = 'leave'
            starts = [dict(x=offset+768, y=offset+256+i*160, angle=343 if index and i==1 else 0) for i in range(players)]
            plan['maps'][obj['id']] = starts
            game = dict(title=name, actors=[], loadout=dict(health=10 if not index else 200, armor=100 if index else 0,
                        weapons=[1, 3, 5, 6] if index else [1, 3, 5], selected=6 if index else 5,
                        ammo={'3': 50, '5': 100, '6': 25} if index else {'3': 50, '5': 100}))
            if not index:
                for sector in source['sector'][2:]:
                    sector.update(user_ssa_surface='lava', texturefloor='SSA010')
                if players != 2:
                    game['events'] = [dict(id='start', bounds=[offset+640, offset+128, offset+896, offset+384])]
                    obj['musicEvents'] = {'start': change}
            else:
                game.update(actors=[dict(type=13+index, x=offset+1280, y=offset+256)],
                            encounters={'wave0': dict(delayTicks=3), 'wave1': dict(afterKills=1, delayTicks=7)},
                            bossPhases=['wave0', 'wave1'])
                if index == 2:
                    game['actors'].append(dict(type=7, x=offset+1664, y=offset+256, afterKills=1))
                for wave in range(2):
                    source['thing'].append(dict(type=101, x=2176, y=256+wave*512, angle=0, height=0,
                        user_ssa_id=f'guard{wave}', user_ssa_definition=f'campaign:enemy/wave{wave}',
                        user_ssa_group=f'wave{wave}'))
            for item in source['vertex'] + source['thing']:
                item['x'] += offset
                item['y'] += offset
            obj['gameplay'] = game
            path.write_bytes(tool.dump(obj))
            (root / obj['sourceMap']).write_bytes(map_source.encode_source(text(source)))

        spawn = Path(folder) / 'spawn.json'
        spawn.write_bytes(tool.dump(plan))
        output = OUT / f'campaign-{players}.zip'
        coop_compiler.export(root, plan['campaign'], spawn, output, tool)
        return output


if __name__ == '__main__':
    for count in (2, 4, 16):
        print(build(count))
