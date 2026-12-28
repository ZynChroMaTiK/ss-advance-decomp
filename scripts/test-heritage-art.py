"""Check final indexed Heritage artwork, not only high-resolution art plates."""
from pathlib import Path
import importlib.util, json, sys, zipfile
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'editors/slade-ssa/backend'))
import base_graphics
from png_profile import decode, palette_bytes


def main():
    spec = importlib.util.spec_from_file_location('heritage', ROOT/'scripts/build-heritage-graphics.py')
    heritage = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(heritage)
    catalogue = base_graphics.catalog((ROOT/'orig/SSA.gba').read_bytes())
    allowed = set().union(*(set(im['pixels']) for key, im in catalogue.items() if key.startswith('actor/025/')))
    report = {'release': '0.11.1', 'gunrillaFramesAndMips': 0, 'boinkGlyphs': 0, 'boinkChanged': 0}
    with zipfile.ZipFile(ROOT/'mods/heritage-graphics.gro') as archive:
        manifest = json.loads(archive.read('mod.json'))
        assert manifest['release'] == report['release']
        for key, path in manifest['graphics'].items():
            im = catalogue[key]
            png = decode(archive.read(path), im['palette'])
            assert (png['width'], png['height']) == (im['width'], im['height']), key
            if im.get('masked') and im['kind'] != 5:
                assert all((a == 0) == (b == 0) for a, b in zip(png['pixels'], im['pixels'])), key
            if key.startswith('actor/141/'):
                assert set(png['pixels']) <= allowed, key
                assert png['pixels'] != im['pixels'], key
                report['gunrillaFramesAndMips'] += 1
            if key in heritage.BOINK:
                assert set(png['pixels']) <= set(im['pixels']), key
                report['boinkGlyphs'] += 1
                report['boinkChanged'] += png['pixels'] != im['pixels']
        assert report['gunrillaFramesAndMips'] == 9
        assert report['boinkGlyphs'] == len(heritage.BOINK)
        assert report['boinkChanged'] >= 90
        assert not set(heritage.EXCLUDED).intersection(manifest['graphics'])
        # Keep the old seam number as diagnostic history, not an acceptance
        # gate: matching edge colors can still leave a painted rectangular rim.
        # Conversely stronger material contrast increases this raw difference.
        # Repeated indexed previews are the check for the requested rim removal.
        previous = ROOT/'build/heritage-graphics/heritage-graphics-0.6.0.gro'
        if previous.exists():
            edges = []
            with zipfile.ZipFile(previous) as old:
                old_manifest = json.loads(old.read('mod.json'))
                for key, path in manifest['graphics'].items():
                    if not key.startswith('wall/'):
                        continue
                    palette = np.frombuffer(palette_bytes(catalogue[key]['palette']), dtype=np.uint8).reshape(256, 3).astype(float)
                    pair = []
                    for data in (old.read(old_manifest['graphics'][key]), archive.read(path)):
                        im = decode(data)
                        rgb = palette[np.frombuffer(im['pixels'], dtype=np.uint8).reshape(im['height'], im['width'])]
                        pair.append(float(np.abs(rgb[:, 0] - rgb[:, -1]).mean()))
                    edges.append(pair)
            before, after = np.mean(edges, axis=0)
            report.update(wallTargets=len(edges), horizontalBorderMeanRGB_before=float(before), horizontalBorderMeanRGB_after=float(after))
        previous = ROOT/'build/heritage-graphics/heritage-graphics-0.10.0.gro'
        if previous.exists():
            tones=[];unchanged=0
            with zipfile.ZipFile(previous) as old:
                old_manifest=json.loads(old.read('mod.json'))
                for key,path in manifest['graphics'].items():
                    if not key.startswith('wall/'):
                        if not key.startswith('sky/'):
                            assert archive.read(path)==old.read(old_manifest['graphics'][key]),key
                            unchanged+=1
                        continue
                    assert archive.read(path)==old.read(old_manifest['graphics'][key]),key
                    palette=np.frombuffer(palette_bytes(catalogue[key]['palette']),dtype=np.uint8).reshape(256,3).astype(float)
                    pair=[]
                    for data in (old.read(old_manifest['graphics'][key]),archive.read(path)):
                        im=decode(data);rgb=palette[np.frombuffer(im['pixels'],dtype=np.uint8).reshape(im['height'],im['width'])]
                        lum=rgb@np.array([.2126,.7152,.0722]);pair.append([float(lum.mean()),float(lum.std())])
                    tones.append(pair)
            before,after=np.mean(tones,axis=0)
            # Lighting restoration deliberately darkens some siblings; retain
            # tone statistics for review, without requiring a global brightening.
            report.update(wallToneBefore=before.tolist(),wallToneAfter=after.tolist(),otherGraphicsUnchanged=unchanged)
        # Original light/medium/dark relationships survive palette conversion
        # and all three mip levels. Compare with ROM, not builder metadata.
        errors=[];variants=0
        for family,groups in heritage.WALL_LIGHTING_GROUPS.items():
            for group in groups:
                base=f'wall/{family}/{group[0]:03}/0'
                bright=catalogue[base]
                reference=heritage.wall_luminance(bright['pixels'],bright)
                for mip in range(3):
                    levels=[]
                    for index in group:
                        key=f'wall/{family}/{index:03}/{mip}'
                        png=decode(archive.read(manifest['graphics'][key]))
                        levels.append(heritage.wall_luminance(png['pixels'],catalogue[key]))
                    assert all(a>b for a,b in zip(levels,levels[1:])),(group,mip,levels)
                    for index,level in zip(group[1:],levels[1:]):
                        original=catalogue[f'wall/{family}/{index:03}/0']
                        expected=heritage.wall_luminance(original['pixels'],original)/reference
                        error=abs(level/levels[0]-expected)
                        assert error<.025,(family,index,mip,error)
                        errors.append(error);variants+=1
        report.update(lightingFamilies=sum(map(len,heritage.WALL_LIGHTING_GROUPS.values())),
            lightingVariantsAndMips=variants,maxLightingRatioError=max(errors),classicHudReplacements=False)
        diagonal=[]
        for family,(base_id,*shadows) in heritage.WALL_DIAGONAL_SHADOWS.items():
            base=f'wall/{family}/{base_id:03}/0';im=catalogue[base]
            palette=np.frombuffer(palette_bytes(im['palette']),dtype=np.uint8).reshape(256,3) @ np.array([.2126,.7152,.0722])
            base_pixels=decode(archive.read(manifest['graphics'][base]))['pixels']
            original_lum=palette[np.frombuffer(im['pixels'],dtype=np.uint8)].reshape(im['height'],im['width'])
            base_lum=palette[np.frombuffer(base_pixels,dtype=np.uint8)].reshape(im['height'],im['width'])
            for index in shadows:
                key=f'wall/{family}/{index:03}/0';target=catalogue[key]
                new=decode(archive.read(manifest['graphics'][key]))['pixels']
                shadow_lum=palette[np.frombuffer(new,dtype=np.uint8)].reshape(im['height'],im['width'])
                reference=heritage.original_shadow_ratio(im,target)
                # Middle wall contains the slanted band; omit architectural trim.
                region=np.s_[40:90,:]
                actual=shadow_lum/np.maximum(base_lum,1)
                error=float(np.abs(actual[region]-reference[region]).mean())
                assert error<.06,(key,error)
                assert np.corrcoef(actual[region].ravel(),reference[region].ravel())[0,1]>.85,key
                diagonal.append(dict(target=key,meanLightmapError=error))
        report['diagonalShadows']=diagonal
        profiles=[]
        for family,indices in heritage.WALL_INTERNAL_SHADING.items():
            for index in indices:
                key=f'wall/{family}/{index:03}/0';im=catalogue[key]
                new=decode(archive.read(manifest['graphics'][key]))['pixels']
                before=heritage.row_lighting_profile(np.asarray(heritage.rgba(im).convert('RGB'),dtype=float))
                after=heritage.row_lighting_profile(np.asarray(heritage.rgba(dict(im,pixels=new)).convert('RGB'),dtype=float))
                error=float(np.abs(before/before.mean()-after/after.mean()).mean())
                assert error<.16,(key,error)
                profiles.append(dict(target=key,meanNormalizedProfileError=error))
        report['internalLightingProfiles']=profiles
        # Both banks must be adjacent rows from their single authored image.
        for family in ('egypt','rome'):
            full=heritage.sky_panorama(family,catalogue[f'sky/{family}'])
            upper=decode(archive.read(manifest['graphics'][f'sky/{family}/upper']))['pixels']
            lower=decode(archive.read(manifest['graphics'][f'sky/{family}']))['pixels'][:640*60]
            assert upper+lower==full
            report[family+'SkyContinuous']=True
            actual=np.asarray(heritage.rgba(dict(catalogue[f'sky/{family}'],pixels=full)).convert('RGB')).astype(int)
            ref=heritage.Image.open(heritage.ART/'generated/revision-0.11.0'/(family+'-reference.png')).convert('RGB').resize((640,120),heritage.Image.Resampling.NEAREST)
            original=np.asarray(ref).astype(int)
            # Original landmark peaks and footprints, measured in actual game
            # texels. This catches the old vertically compressed landmarks.
            boxes=[(190,75,250,119),(260,45,340,119),(525,45,555,119)] if family=='egypt' else [(390,50,406,90),(452,50,472,90),(509,65,520,100),(523,65,534,100),(538,50,552,100),(573,50,591,100)]
            positions=[]
            for x0,y0,x1,y1 in boxes:
                bounds=[]
                for image in (original,actual):
                    mask=(image[:,:,0]>image[:,:,2]+(20 if family=='egypt' else 10))&(image[:,:,1]>image[:,:,2]+(10 if family=='egypt' else 20))
                    yy,xx=np.where(mask[y0:y1,x0:x1]);assert len(xx)
                    bounds.append([int(xx.min()+x0),int(yy.min()+y0),int(xx.max()+x0),int(yy.max()+y0)])
                assert max(abs(a-b) for a,b in zip(*bounds))<=2,(family,bounds)
                positions.append(dict(original=bounds[0],heritage=bounds[1]))
            report[family+'LandmarkPositions']=positions
            # Clear upper skies retain their exact original chapter tint.
            assert np.max(np.abs(actual[0].mean(axis=0)-original[0].mean(axis=0)))<10,family

    report['result'] = 'pass'
    (ROOT/'analysis/heritage-art-validation.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
