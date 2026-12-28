"""Static indexed wall and fence images."""
from png_profile import decode,require


def render(material,palette,read):
    from asset_cache import material_result
    require('layers' not in material and 'animation' not in material,'migrate layered or animated materials before use')
    return material_result(material,palette,read,lambda reader:decode(reader(material['image']),palette))


def load(root,material,palette,tool):
    def read(path):
        return tool.author_path(root,path).read_bytes()
    return render(material,palette,read)
