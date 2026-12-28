from pathlib import Path
import ssa_tool as tool
from campaign_fixtures import campaign
from png_profile import encode


def linked(work):
    base=work/'campaign';identity=campaign(base)
    patch=work/'patch';tool.init(patch,'patch')
    palette=tool.read_json(patch/'definitions/palette/main.palette.json')['colors']
    material=tool.read_json(patch/'definitions/material/wall.material.json')
    (patch/material['image']).write_bytes(encode(64,64,bytes([7])*4096,palette))
    m=tool.read_json(patch/'mod.json');m['dependencies']=[{'id':'campaign','release':'0.1.0'}]
    m['requiredCapabilities']=['indexed-world-v1']
    m['overrides']={'campaign:material/wall':'patch:material/wall'}
    (patch/'mod.json').write_bytes(tool.dump(m))
    profile=work/'demo.profile.json'
    profile.write_bytes(tool.dump({'format':'ssa.build-profile','version':1,'packages':['patch','campaign'],
                                   'campaign':identity,'overrides':{}}))
    return profile
