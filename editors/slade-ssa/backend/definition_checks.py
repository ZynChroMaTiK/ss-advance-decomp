"""Semantic checks shared by mod validation; runtime admission stays separate."""
from png_profile import require, decode


def check(kind, obj, registry, files, root, safe_path, palette):
    def ref(value, expected):
        require(isinstance(value, str) and value in registry and registry[value][0] == expected,
                'unresolved/wrong-type ' + expected + ': ' + str(value))

    def image(value):
        require(isinstance(value, str) and files.get(value.casefold()) == value, 'missing/wrong-case image: ' + str(value))
        path = safe_path(root, value)
        require(path.suffix.lower() == '.png', 'image payload must use .png')
        decode(path.read_bytes(), palette)

    def integer(value, minimum, name):
        require(type(value) is int and minimum <= value <= 2147483647, 'invalid integer ' + name)

    for key in ('lifetimeTicks','waitTicks','intervalTicks','scrollTicks','transitionMs','health','damage','amount','voiceLimit','priority'):
        if key in obj:
            integer(obj[key], 1 if key in ('intervalTicks','voiceLimit') else 0, key)
    for key in ('gain','radius','speed','worldUnitsPerTexel'):
        if key in obj:
            require(type(obj[key]) in (int,float) and 0 <= obj[key] <= 2147483647, 'invalid nonnegative ' + key)
    if kind == 'enemy':
        require(obj['health']==0,'enemy health is inherited from the original game')
    if kind == 'map':
        for actor in obj.get('gameplay',{}).get('actors',[]):
            require(isinstance(actor,dict) and type(actor.get('health',0)) is int and actor.get('health',0)==0,
                    'enemy health overrides require migration')
    if kind == 'campaign':
        require(len(obj['maps']) == len(set(obj['maps'])), 'duplicate campaign map')
        for value in obj['maps']:
            ref(value, 'map')
        require(not obj['maps'] or obj['entryMap'] in obj['maps'], 'campaign entryMap is not in maps')
        for chapter in obj['chapters']:
            require(isinstance(chapter, dict), 'invalid chapter')
            if 'cutscene' in chapter:
                ref(chapter['cutscene'], 'cutscene')
    if kind == 'cutscene':
        for panel in obj['panels']:
            require(isinstance(panel, dict) and set(panel) <= {'image','text','durationMs','voice','subtitle'}, 'invalid cutscene panel fields')
            require('image' in panel or 'text' in panel, 'empty cutscene panel')
            if 'image' in panel:
                image(panel['image'])
            if 'text' in panel:
                require(isinstance(panel['text'], str), 'panel text must be a string')
            integer(panel.get('durationMs'), 1, 'panel durationMs')
            if 'voice' in panel:
                ref(panel['voice'], 'sound')
    if kind in ('netricsa','dossier'):
        for value in obj['illustrations']:
            image(value)
    if kind == 'sound':
        require(obj['spatial'] in ('mono','none'), 'sound spatial must be mono or none')
    if kind == 'sprite':
        require(obj['directions'] in (1,4,8,16), 'unsupported sprite directions')
        names = set()
        for frame in obj['frames']:
            require(isinstance(frame, dict) and isinstance(frame.get('name'), str) and frame['name'] not in names, 'missing/duplicate sprite frame name')
            names.add(frame['name'])
            pivot = frame.get('pivot')
            require(isinstance(pivot,list) and len(pivot) == 2 and all(type(v) is int for v in pivot), 'invalid sprite pivot')
    if kind == 'map':
        identities = set()
        for placement in obj['placements']:
            require(placement['id'] not in identities, 'duplicate placement ID')
            identities.add(placement['id'])
            if placement['kind'] in ('player','respawn'):
                require('definition' not in placement, 'marker cannot reference an actor definition')
            else:
                ref(placement.get('definition'), placement['kind'])
        for value in obj['music'].values():
            ref(value, 'music')
        for name,value in obj.get('soundEvents',{}).items():
            require(name in [e.get('id') for e in obj.get('gameplay',{}).get('events',[])],'unknown sound event');ref(value,'sound')
        for item in obj.get('ambientEmitters',[]):
            require(isinstance(item,dict) and isinstance(item.get('emitter'),str),'ambient placement needs emitter');ref(item['emitter'],'emitter')
        for name,value in obj.get('musicEvents',{}).items():
            require(isinstance(name,str) and name and isinstance(value,str),'musicEvents needs event names and music IDs (empty means stop)')
            require(name in [e.get('id') for e in obj.get('gameplay',{}).get('events',[])],'musicEvents references an unknown event')
            if value:ref(value,'music')
        for value in obj['exits'].values():
            if value != 'end': ref(value, 'map')
    if kind == 'material':
        require(set(obj['opacity']) <= {'mode','transparentIndex','alpha'}, 'unknown opacity fields')
        require(obj['wrapU'] in ('repeat','clamp') and obj['wrapV'] in ('repeat','clamp'), 'invalid material wrap mode')
