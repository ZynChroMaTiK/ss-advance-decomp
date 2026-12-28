"""Jointly separate editable percussion samples from SoundCloud event mixtures.

All kit voices are fitted together, including the pitched drum voices that
previous versions incorrectly substituted with looping melodic oscillators.
This is a bounded statistical separation, not original-byte recovery.
"""
from pathlib import Path
import json,runpy,wave
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/music-reconstruction'
B=runpy.run_path(str(ROOT/'scripts/reconstruct-xm-bank.py'));np=B['np']
from scipy.signal import correlate,butter,sosfiltfilt
from scipy.ndimage import spline_filter,map_coordinates


def main():
    rom=(ROOT/'orig/SSA.gba').read_bytes();rate=24000;seconds=70
    align=json.loads((WORK/'soundcloud-alignment.json').read_text())
    accepted={110,111,113,115,116,117,118,119,122,123,124,125,126,134,135}
    keys=[24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39]
    match_filter=butter(3,1500,fs=rate,btype='highpass',output='sos')
    # The template is from SoundCloud Herkat Upper's first closed hat.
    template=B['reference'](139.6012,.04,rate,'soundcloud')
    template=sosfiltfilt(match_filter,template)[120:600]
    audio={};groups=[];offsets={}
    for entry in align:
        sid=int(entry['file'][:3])
        if sid not in accepted:continue
        length=25 if sid==110 else seconds
        origin=max(0,entry['reference_start']-.10)
        raw=B['reference'](origin,length+.25,rate,'soundcloud').astype(np.float32)
        hi=sosfiltfilt(match_filter,raw);ns=B['score'](rom,sid,length)
        hits=[]
        for n in ns:
            if n['voice']!=127 or n['key']!=24 or n['start']>length-.5:continue
            predicted=round((entry['reference_start']-origin+n['start'])*rate)
            a=max(0,predicted-1440);clip=hi[a:predicted+1920]
            cross=correlate(clip,template,mode='valid',method='fft')
            energy=np.convolve(clip*clip,np.ones(len(template)),mode='valid')
            c=cross/np.sqrt(np.maximum(1e-15,energy*np.sum(template*template)))
            i=int(np.argmax(c))
            if c[i]>.65:
                d=0.
                if 0<i<len(c)-1:d=float(np.clip(.5*(c[i-1]-c[i+1])/(c[i-1]-2*c[i]+c[i+1]),-.5,.5))
                hits.append((n['start'],(a+i+d-120)/rate-n['start']))
        if len(hits)<4:
            print('No reliable clock',sid,flush=True);continue
        offset=float(np.median([t for _,t in hits]));inliers=[(x,y) for x,y in hits if abs(y-offset)<.0015]
        if len(inliers)<4:continue
        drift,offset=np.polyfit([x for x,_ in inliers],[y for _,y in inliers],1)
        if len(inliers)<8 or abs(drift)>20e-6:
            print('Reject unstable clock',sid,len(inliers),round(drift*1e6,1),flush=True);continue
        offsets[sid]=dict(origin=origin,offset=float(offset),clock_scale=float(1+drift),hits=len(inliers))
        audio[sid]=spline_filter(raw-np.mean(raw),order=3).astype(np.float32)
        bytime={}
        for n in ns:
            if n['voice']==127 and n['key'] in keys and .05<n['start']<length-.5:
                bytime.setdefault(n['tick'],[]).append(n)
        ordered=sorted(bytime.items())
        for j,(tick,events) in enumerate(ordered[:-1]):
            begin=events[0]['start'];end=ordered[j+1][1][0]['start']
            volumes=np.zeros(len(keys))
            for n in events:volumes[keys.index(n['key'])]+=round(64*n['velocity']/127*n['volume']/127)/64
            groups.append(dict(song=sid,time=begin,offset=offset+(1+drift)*begin,
                               gap=end-begin,volumes=volumes))
        print('Clock',sid,len(inliers),'drift ppm',round(drift*1e6,1),flush=True)
    # Separate short blocks so future drum attacks do not enter a sample tail.
    maximum=.40;block=.02;count=round(maximum*rate);samples=np.zeros((len(keys),count));blend=np.zeros_like(samples);support={k:[] for k in keys}
    fits=[]
    for start in np.arange(0,maximum,block):
        end=min(maximum,start+2*block);selected=[g for g in groups if g['gap']>=end-1e-6]
        if not selected:break
        v=np.stack([g['volumes'] for g in selected]);counts=np.sum(v>0,axis=0)
        active=np.flatnonzero(counts>=8)
        if not len(active):continue
        # Use only identifiable columns; rare entries remain explicitly unresolved.
        design=np.column_stack([v[:,active],np.ones(len(v))])
        coords=np.arange(round(start*rate),round(end*rate));y=np.stack([
            map_coordinates(audio[g['song']],[g['offset']*rate+coords],order=3,prefilter=False)
            for g in selected])
        held=np.arange(len(selected))%5==0;train=~held
        weights=np.ones(sum(train));a=design[train];target=y[train]
        if np.linalg.matrix_rank(a)<a.shape[1] or np.linalg.cond(a)>1000:continue
        for _ in range(4):
            ridge=np.eye(a.shape[1])*.001
            coef=np.linalg.solve(a.T@(weights[:,None]*a)+ridge,a.T@(weights[:,None]*target))
            residual=np.sqrt(np.mean((target-a@coef)**2,axis=1))
            scale=max(.0001,float(np.median(residual)))
            weights=np.minimum(1,1.5*scale/np.maximum(.0001,residual))
        for i,k in enumerate(active):
            window=np.sin(np.pi*(np.arange(len(coords))+.5)/len(coords))**2
            samples[k,coords]+=coef[i]*window;blend[k,coords]+=window
            support[keys[k]].append(dict(start=float(start),end=float(end),hits=int(counts[k])))
        held_error=float(np.sqrt(np.mean((y[held]-design[held]@coef)**2))) if any(held) else None
        fits.append(dict(start=float(start),end=float(end),groups=len(selected),rank=int(np.linalg.matrix_rank(a)),
                         columns=a.shape[1],heldout_rms_error=held_error))
    samples/=np.maximum(blend,1e-12)
    out=WORK/'soundcloud-candidate-bank';out.mkdir(exist_ok=True)
    peak=float(np.max(abs(samples)));master=max(1,4*peak/.90)
    report={}
    for i,key in enumerate(keys):
        if not support[key]:continue
        length=round(support[key][-1]['end']*rate);sample=samples[i,:length].copy()
        # Fade only the measured termination; do not impose a bright noise filter.
        sample[:12]*=np.linspace(0,1,12);fade=min(120,length//8);sample[-fade:]*=np.linspace(1,0,fade)
        pcm=np.round(np.clip(sample*4/master,-.99,.99)*32767).astype('<i2')
        filename=f'kit-{key}.wav'
        with wave.open(str(out/filename),'wb') as w:w.setparams((1,2,rate,0,'NONE','not compressed'));w.writeframes(pcm.tobytes())
        report[str(key)]=dict(file=filename,rate=rate,samples=length,
            source='joint SoundCloud kit-mixture regression',reference='soundcloud',
            recording_master_scale=master,support=support[key])
    (out/'percussion.json').write_text(json.dumps(report,indent=2)+'\n')
    (WORK/'soundcloud-audit/kit-regression.json').write_text(json.dumps(dict(keys=keys,groups=len(groups),
        offsets=offsets,blocks=fits,recording_master_scale=master,
        unresolved_keys=[22,23]+[k for k in keys if not support[k]],status='candidate; full mix and envelope validation required'),indent=2)+'\n')
    print('Candidate keys',list(report),'master',master,flush=True)


if __name__=='__main__':main()
