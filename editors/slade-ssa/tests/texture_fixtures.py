from pathlib import Path
import base_textures as base
import png_profile as png
import ssa_tool as tool

ROM=Path(__file__).resolve().parents[3]/'orig/SSA.gba'

def paint(root, count=None):
    manifest=tool.manifest(root)
    colors=tool.read_json(root/manifest['assets'][manifest['editor']['palette']])['colors']
    for i,identity in enumerate(manifest['overrides'].values()):
        if count is not None and i>=count:break
        obj=tool.read_json(root/manifest['assets'][identity]);path=root/obj['image']
        im=png.decode(path.read_bytes(),colors);w,h=im['width'],im['height']
        pixels=bytes(255 if (x//8+y//8)%2 else 128 for y in range(h) for x in range(w))
        path.write_bytes(png.encode(w,h,pixels,colors))

def project(root,family='egypt',count=None):
    base.create(root,'textures',ROM,family,tool);paint(root,count)
    return root
