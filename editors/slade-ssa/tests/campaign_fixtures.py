import ssa_tool as tool
import map_source
from map_fixtures import corridor,text


def campaign(root,carry=True):
    tool.init(root,'campaign');tool.add(root,'campaign','main')
    for index,name in enumerate(('first','second')):
        tool.new_map(root,name)
        path=root/f'definitions/map/{name}.map.json'
        obj=tool.read_json(path);obj['exits']={'leave':'campaign:map/second' if index==0 else 'end'}
        path.write_bytes(tool.dump(obj))
        source=corridor();source['sector'][2]['user_ssa_exit']='leave'
        (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
    path=root/'definitions/campaign/main.campaign.json';obj=tool.read_json(path)
    obj.update(title='Two-map campaign',maps=['campaign:map/first','campaign:map/second'],entryMap='campaign:map/first',inventoryCarry=carry)
    path.write_bytes(tool.dump(obj))
    return 'campaign:campaign/main'
