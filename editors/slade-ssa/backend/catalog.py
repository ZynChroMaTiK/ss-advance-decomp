"""Editable draft definitions. These are editor templates, not frozen engine schemas."""
from copy import deepcopy
import math
import re
from png_profile import require

# Empty references intentionally require author input. The validator reports them.
TEMPLATES = {
    'campaign': dict(title='New campaign', entryMap='', maps=[], chapters=[], variables={}, unlocks=[], loadout='', inventoryCarry=True),
    'map': dict(geometry='', geometryHash='', sourceMap='', palette='', family='', sky='', placements=[], music={}, netricsa='', exits={}, gameplay={}, spatialProfile='bsp'),
    'palette': dict(colors=[i | (i << 5) | (i << 10) for i in range(32)] * 8, names={}),
    'family': dict(materials={}, aliases={}),
    'material': dict(image='', mips=[], worldUnitsPerTexel=2, opacity={'mode': 'opaque'}, wrapU='repeat', wrapV='repeat'),
    'sky': dict(image='', angularCoverage=360, verticalOffset=0, scrollTicks=0),
    'palette-effects': dict(effects=[]),
    'sprite': dict(image='', frames=[{'name': 'idle', 'rect': [0, 0, 32, 32], 'pivot': [16, 32]}], worldSize=[32, 32], directions=1),
    'animation': dict(sprite='', sequences={'idle': {'frames': [{'frame': 'idle', 'ticks': 6}], 'loop': True}}, events=[]),
    'object': dict(sprite='', animation='', collision={'shape': 'none'}, interaction='', health=0, drops=[], effects=[]),
    'pickup': dict(baseType=0, sprite='', inventoryEffect='', amount=1, eligibility={}, sound='', message='', events=[]),
    'enemy': dict(baseType=0, sprite='', animation='', health=0, movement={}, collision={'shape': 'cylinder', 'radius': 16, 'height': 48}, behavior='', attacks=[], rewards={}, dossier=''),
    'weapon': dict(sprite='', animation='', ammunition='', modes=[], timing={}, sounds={}, projectile=''),
    'projectile': dict(sprite='', movementModel='', speed=0, collision={'shape': 'cylinder', 'radius': 1, 'height': 1}, damage=0, lifetimeTicks=60, impactEffect=''),
    'effect': dict(sprite='', animation='', lifetimeTicks=30, velocity=[0, 0, 0], sound=''),
    'behavior': dict(initialState='', states={}, variables={}),
    'loadout': dict(health=100, armor=0, weapons=[], ammunition={}, selectedWeapon=''),
    'script': dict(actions=[], variables={}),
    'trigger': dict(event='', conditions=[], script='', once=True),
    'mover': dict(sectors=[], operation='', speed=1, targetHeight=0, waitTicks=0, sound=''),
    'objective': dict(title='', description='', conditions=[], events=[]),
    'secret': dict(message='', conditions=[], reward={}),
    'hazard': dict(sectors=[], damage=0, intervalTicks=60, conditions=[]),
    'music': dict(module='', gain=1, loop='repeat', playbackProfile='ft2-v1', cues={}),
    'sound': dict(sample='', gain=1, spatial='mono', loop=False, priority=0, voiceLimit=1),
    'emitter': dict(sound='', radius=256, loop=True, activation='level-start'),
    'soundzone': dict(sectors=[], sound='', transitionMs=500),
    'cutscene': dict(palette='', overlay=False, panels=[], skip='allowed', replay='normal-entry', music=''),
    'camera': dict(keyframes=[], interpolation='linear'),
    'subtitles': dict(voice='', cues=[]),
    'netricsa': dict(title='', description='', strategic='', tactical='', illustrations=[], objectives=[], statistics={}),
    'dossier': dict(title='', text='', illustrations=[], discovery='', category='object'),
    'font': dict(image='', baseline=8, glyphs={}, kerning={}, fallback='?'),
    'ui': dict(elements=[], fonts={}, bindings={}),
    'locale': dict(language='en', fallback='', strings={}),
}

REFERENCES = {
    'campaign': {'entryMap': 'map', 'loadout': 'loadout'},
    'map': {'palette': 'palette', 'family': 'family', 'sky': 'sky', 'netricsa': 'netricsa'},
    'animation': {'sprite': 'sprite'},
    'object': {'sprite': 'sprite', 'animation': 'animation'},
    'pickup': {'sprite': 'sprite', 'sound': 'sound'},
    'enemy': {'sprite': 'sprite', 'animation': 'animation', 'behavior': 'behavior', 'dossier': 'dossier'},
    'weapon': {'sprite': 'sprite', 'animation': 'animation', 'projectile': 'projectile'},
    'projectile': {'sprite': 'sprite', 'impactEffect': 'effect'},
    'effect': {'sprite': 'sprite', 'animation': 'animation', 'sound': 'sound'},
    'trigger': {'script': 'script'}, 'mover': {'sound': 'sound'},
    'emitter': {'sound': 'sound'}, 'soundzone': {'sound': 'sound'},
    'cutscene': {'palette': 'palette', 'music': 'music'}, 'subtitles': {'voice': 'sound'},
}
PAYLOADS = {
    'material': ['image'], 'sky': ['image'], 'sprite': ['image'], 'font': ['image'],
    'music': ['module'], 'sound': ['sample'], 'map': ['geometry'],
}
REQUIRED_REFS = {'campaign': ['entryMap'], 'map': ['palette', 'family'], 'animation': ['sprite'],
                 'object': ['sprite'], 'enemy': ['sprite', 'behavior'], 'trigger': ['script'],
                 'emitter': ['sound'], 'soundzone': ['sound']}


# UI creation choices only. Preserve every historical template/schema and CLI
# draft type; their existence does not promise runtime support. Maps use New Map,
# and palette authoring uses the existing shared-palette workflow.
SUPPORTED_DEFINITIONS = ('animation','campaign','cutscene','emitter','enemy','family',
                         'material','music','object','pickup','sky','sound','sprite')


def definition(kind, namespace, name):
    return {'format': 'ssa.' + kind, 'version': 1, 'id': namespace + ':' + kind + '/' + name,
            **deepcopy(TEMPLATES[kind]), 'editor': {'contract': 'draft-2026-10-24'}}


def schema(kind):
    def typeof(v):
        if isinstance(v, bool):
            return 'boolean'
        if isinstance(v, int):
            return 'integer'
        return {str: 'string', list: 'array', dict: 'object'}[type(v)]
    properties = {k: {'type': typeof(v)} for k, v in TEMPLATES[kind].items()}
    for key in ('gain','radius','speed','worldUnitsPerTexel'):
        if key in properties:
            properties[key] = {'type':'number', 'minimum':0, 'maximum':2147483647}
    for key in ('lifetimeTicks','waitTicks','intervalTicks','scrollTicks','transitionMs','health','damage','amount','voiceLimit','priority'):
        if key in properties:
            properties[key] = {'type':'integer', 'minimum':1 if key in ('intervalTicks','voiceLimit') else 0, 'maximum':2147483647}
    properties.update(format={'const': 'ssa.' + kind}, version={'type':'integer', 'const': 1},
                      id={'type': 'string', 'pattern': '^[a-z][a-z0-9_-]*:[a-z0-9_/-]+$'}, editor={'type': 'object'})
    if kind == 'enemy':properties['health']={'type':'integer','const':0}
    if kind == 'map':properties['spatialProfile']={'enum':['bsp','sector-tree']}
    if kind == 'map':properties['musicEvents']={'type':'object','maxProperties':64}
    if kind == 'map':
        properties['soundEvents']={'type':'object','maxProperties':64}
        properties['ambientEmitters']={'type':'array','maxItems':16}
    if kind == 'palette':
        properties['colors'] = {'type': 'array', 'minItems': 256, 'maxItems': 256,
                                'items': {'type': 'integer', 'minimum': 0, 'maximum': 32767}}
    if kind == 'material':
        properties['opacity'] = {'type':'object','additionalProperties':False, 'required':['mode'], 'properties':{
            'mode':{'enum':['opaque','masked','blend']}, 'transparentIndex':{'type':'integer','const':0},
            'alpha':{'type':'number','minimum':0,'maximum':1}}}
        properties['mips'] = {'type':'array','items':{'type':'string'}}
        for key in ('wrapU','wrapV'):
            properties[key] = {'enum':['repeat','clamp']}
    if kind == 'sound':
        properties['spatial'] = {'enum':['mono','none']}
        properties['gain'] = {'type':'number','minimum':0,'maximum':4}
        properties['priority'] = {'type':'integer','minimum':0,'maximum':255}
        properties['voiceLimit'] = {'type':'integer','minimum':1,'maximum':32}
    if kind == 'emitter':
        properties['radius'] = {'type':'integer','minimum':1,'maximum':32000}
        properties['activation'] = {'enum':['level-start','event']}
    if kind == 'music':
        properties['playbackProfile'] = {'const':'ft2-v1'}
        properties['loop'] = {'enum':['repeat','finish']}
    if kind == 'cutscene':
        properties['panels'] = {'type':'array','items':{'type':'object','additionalProperties':False,
            'required':['durationMs'], 'anyOf':[{'required':['image']},{'required':['text']}], 'properties':{
                'image':{'type':'string'},'text':{'type':'string'},'voice':{'type':'string'},'subtitle':{'type':'string'},
                'durationMs':{'type':'integer','minimum':1,'maximum':2147483647}}}}
    if kind == 'map':
        properties['placements'] = {'type':'array', 'items':{
            'type':'object', 'additionalProperties':False,
            'required':['id','kind','x','y','angle','height','elevation'],
            'properties':{
                'id':{'type':'string','minLength':1,'maxLength':128},
                'kind':{'enum':['player','respawn','object','enemy','pickup','emitter','trigger']},
                'definition':{'type':'string'},
                **{field:{'type':'integer','minimum':-32768,'maximum':32767} for field in ('x','y','height')},
                'angle':{'type':'integer','minimum':0,'maximum':359},
                'elevation':{'enum':['floor_relative','absolute']}}}}
    # No execution contract is frozen for these graphs. Preserve empty templates
    # for authoring, but never certify arbitrary opcodes/state payloads as valid.
    if kind == 'script':
        properties['actions'] = {'type':'array','maxItems':0,
            'description':'Script actions require the pending execution contract.'}
    if kind == 'behavior':
        properties['initialState'] = {'const':''}
        properties['states'] = {'type':'object','maxProperties':0,
            'description':'Behavior states require the pending execution contract.'}
    if kind in ('netricsa','dossier'):
        properties['illustrations'] = {'type':'array','items':{'type':'string'}}
    return {'$schema': 'https://json-schema.org/draft/2020-12/schema',
            'title': 'SSA editor draft: ' + kind, 'description': 'Authoring shape only; engine support and nested semantics are not certified.',
            'type': 'object', 'additionalProperties': False,
            'required': ['format', 'version', 'id'] + [k for k in TEMPLATES[kind] if k not in ('gameplay','baseType','spatialProfile')], 'properties': properties}


def validate_shape(value, rules, location='definition'):
    """Enforce the JSON Schema subset emitted above; shared with external editors.

    This is not a general JSON Schema implementation. New schema keywords must
    be implemented here explicitly instead of silently becoming editor-only rules.
    """
    supported = {'$schema','title','description','type','const','enum','pattern',
                 'required','properties','additionalProperties','items','anyOf',
                 'minimum','maximum','minItems','maxItems','maxProperties','minLength','maxLength'}
    require(not set(rules) - supported, 'unsupported schema keyword at ' + location)
    def valid(condition, reason):
        require(condition, location + ': ' + reason)
    if 'type' in rules:
        expected = rules['type']
        types = {'boolean':(bool,), 'integer':(int,), 'number':(int,float),
                 'string':(str,), 'array':(list,), 'object':(dict,)}
        valid(expected in types and type(value) in types[expected], 'expected ' + expected)
    if 'const' in rules:
        valid(type(value) is type(rules['const']) and value == rules['const'], 'invalid constant')
    if 'enum' in rules:
        valid(any(type(value) is type(item) and value == item for item in rules['enum']), 'invalid enum value')
    if type(value) in (int,float):
        valid(math.isfinite(value), 'non-finite number')
        if 'minimum' in rules:
            valid(value >= rules['minimum'], 'below minimum')
        if 'maximum' in rules:
            valid(value <= rules['maximum'], 'above maximum')
    if isinstance(value, str):
        if 'pattern' in rules:
            valid(re.search(rules['pattern'], value) is not None, 'invalid pattern')
        valid(len(value) >= rules.get('minLength',0) and len(value) <= rules.get('maxLength',len(value)), 'invalid string length')
    if isinstance(value, list):
        valid(len(value) >= rules.get('minItems',0) and len(value) <= rules.get('maxItems',len(value)),
              rules.get('description','invalid array length'))
        if 'items' in rules:
            for index, item in enumerate(value):
                validate_shape(item, rules['items'], f'{location}[{index}]')
    if isinstance(value, dict):
        valid(len(value) <= rules.get('maxProperties',len(value)), rules.get('description','too many fields'))
        valid(set(rules.get('required',())) <= set(value), 'missing required fields')
        properties = rules.get('properties',{})
        if rules.get('additionalProperties') is False:
            valid(set(value) <= set(properties), 'unknown fields')
        for key in properties.keys() & value.keys():
            validate_shape(value[key], properties[key], location + '.' + key)
    if 'anyOf' in rules:
        for branch in rules['anyOf']:
            try:
                validate_shape(value, branch, location)
                break
            except ValueError:
                pass
        else:
            valid(False, 'no allowed schema alternative')
