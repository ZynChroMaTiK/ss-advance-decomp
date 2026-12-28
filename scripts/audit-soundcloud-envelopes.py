"""Fit native editable-instrument stems to SoundCloud time-frequency frames.

This is an envelope/level diagnostic, not proof of exact source recovery. It
reports unmodelled audio and rejects ambiguous instrument assignments.
"""
from pathlib import Path
import argparse, json, runpy, struct, subprocess, tempfile, wave
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/music-reconstruction'
B=runpy.run_path(str(ROOT/'scripts/reconstruct-xm-bank.py'));np=B['np']
T=runpy.run_path(str(ROOT/'scripts/test-xm-timbre.py'))
from scipy.signal import stft, resample_poly
from scipy.optimize import nnls


def spectrum(y):
    return abs(stft(y,24000,nperseg=1024,noverlap=784,boundary='zeros')[2]).astype(np.float32)


def mono(path):
    with wave.open(str(path),'rb') as w:
        rate=w.getframerate();ch=w.getnchannels();raw=w.readframes(w.getnframes())
    return resample_poly(np.frombuffer(raw,dtype='<i2').reshape(-1,ch).mean(axis=1)/32768,24000,rate)


def flat_stem(data,parts,index):
    out=bytearray(data[:len(data)-sum(map(len,parts))])
    for i,raw in enumerate(parts):
        inst=bytearray(raw)
        if i!=index:inst[303:]=bytes(len(inst)-303)
        else:
            inst[129:177]=bytes(48)
            struct.pack_into('<4H',inst,129,0,64,1,64)
            inst[225]=2;inst[227]=0;inst[233]=3
            struct.pack_into('<H',inst,239,0)
        out+=inst
    return bytes(out)


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--song',type=int,default=115)
    ap.add_argument('--seconds',type=int,default=30)
    ap.add_argument('--modules',type=Path,default=WORK/'modules')
    ap.add_argument('--metadata',type=Path,default=WORK/'reconstruction.json')
    ap.add_argument('--tag',default='');args=ap.parse_args()
    target=WORK/'soundcloud-audit';target.mkdir(exist_ok=True)
    entry=next(e for e in json.loads(args.metadata.read_text()) if e['song']==args.song)
    align=next(e for e in json.loads((WORK/'soundcloud-alignment.json').read_text()) if int(e['file'][:3])==args.song)
    data=(args.modules/entry['file']).read_bytes();parts=T['instruments'](data)
    frames=round(args.seconds*100)+1;stems=[]
    with tempfile.TemporaryDirectory(prefix='envelope-stems-',dir=target) as td:
        path=Path(td)/'stem.xm';wav=Path(td)/'stem.wav'
        for i in range(len(parts)):
            path.write_bytes(flat_stem(data,parts,i))
            subprocess.run([str(WORK/'check.exe'),'render',str(path),str(wav),str(args.seconds)],check=True,capture_output=True)
            spec=spectrum(mono(wav))[:,:frames]
            stems.append(spec)
        # Capture the actual current mix with its existing envelopes.
        path.write_bytes(data)
        subprocess.run([str(WORK/'check.exe'),'render',str(path),str(wav),str(args.seconds)],check=True,capture_output=True)
        current=spectrum(mono(wav))[:,:frames]
    source=B['reference'](max(0,align['reference_start']-.08),args.seconds+.20,24000,'soundcloud')
    # Sub-frame offset is refined from the actual mixture, not just chroma.
    tests=[]
    for offset in range(0,3841,120):
        ref=spectrum(source[offset:offset+args.seconds*24000])[:,:frames]
        n=min(ref.shape[1],current.shape[1]);x=current[:,:n];y=ref[:,:n]
        similarity=float(np.mean(np.sum(x*y,axis=0)/np.maximum(1e-12,np.linalg.norm(x,axis=0)*np.linalg.norm(y,axis=0))))
        tests.append((similarity,offset,ref))
    score,offset,ref=max(tests,key=lambda x:x[0]);frames=min(ref.shape[1],current.shape[1],*(x.shape[1] for x in stems))
    ref=ref[:,:frames];stack=np.stack([s[:,:frames] for s in stems],axis=-1)
    weight=1/np.maximum(np.mean(ref,axis=1),.00002)**.5
    # Keep the full measured range; no treble-only acceptance metric.
    coefficients=np.zeros((frames,len(parts)));residual=[];ambiguous=np.zeros_like(coefficients,dtype=bool)
    for t in range(frames):
        a=stack[:,t,:]*weight[:,None];y=ref[:,t]*weight
        norms=np.linalg.norm(a,axis=0);active=np.flatnonzero(norms>max(.0002,max(norms)*.003))
        if not len(active):residual.append(1.);continue
        aa=a[:,active];unit=aa/norms[active]
        gram=unit.T@unit
        for j,k in enumerate(active):ambiguous[t,k]=bool(np.any(np.delete(gram[j],j)>.97))
        coef,_=nnls(unit.astype(float),y.astype(float),maxiter=1000)
        coefficients[t,active]=coef/norms[active]
        residual.append(float(np.linalg.norm(unit@coef-y)/max(1e-12,np.linalg.norm(y))))
    rom=(ROOT/'orig/SSA.gba').read_bytes();song=B['RECON']['decode_song'](rom,args.song)
    tones=sorted({B['RECON']['tracker_note'](rom,song['bank'],n)[0] for tr in song['tracks'] for n in tr['notes']})
    tone_index={tone:i for i,tone in enumerate(tones)};observations=[[] for _ in tones]
    for t in range(frames):
        seconds=t*.01;states={}
        for tr in song['tracks']:
            passed=[n for n in tr['notes'] if n['tick']*2.5/entry['bpm']<=seconds]
            if not passed:continue
            n=passed[-1];tone,_=B['RECON']['tracker_note'](rom,song['bank'],n);i=tone_index[tone]
            states.setdefault(i,[]).append(n)
        for i,notes in states.items():
            if len(notes)!=1 or ambiguous[t,i] or residual[t]>.35:continue
            n=notes[0];age=seconds*entry['bpm']/2.5-n['tick']
            after_gate=seconds*entry['bpm']/2.5-n['end']
            if age<1 or after_gate>24 or coefficients[t,i]>12:continue
            observations[i].append(dict(tick_age=age,after_gate=after_gate,gain=float(coefficients[t,i]),
                                        note_tick=n['tick'],key=n['key'],time=seconds,residual=residual[t]))
    instruments=[]
    for i,obs in enumerate(observations):
        bins={}
        for o in obs:
            if o['after_gate']<0:bins.setdefault(round(o['tick_age']),[]).append(o['gain'])
        curve=[dict(tick=k,gain=float(np.median(v)),observations=len(v)) for k,v in sorted(bins.items()) if len(v)>=3]
        instruments.append(dict(number=i+1,**entry['instruments'][i],curve=curve,
                                fit_observations=len(obs),distinct_notes=len(set(o['note_tick'] for o in obs)),observations=obs))
    report=dict(song=args.song,reference='SoundCloud',reference_start=align['reference_start']-.08+offset/24000,
        seconds=args.seconds,current_mix_spectral_similarity=score,
        median_unmodelled_spectral_fraction=float(np.median(residual)),
        fraction_frames_under_35_percent_residual=float(np.mean(np.array(residual)<.35)),
        instruments=instruments,
        status='diagnostic only; spectral fits do not establish precise recovery',
        limitations='Shared harmonics, missing original samples and reference-only effects can prevent reliable separation. Gains include recording master level; they are not raw original XM volume values.')
    (target/f'{args.song}{args.tag}-envelopes.json').write_text(json.dumps(report,indent=2)+'\n')
    np.savez_compressed(target/f'{args.song}{args.tag}-fit.npz',coefficients=coefficients,residual=residual,reference=ref,current=current)
    print(json.dumps({k:v for k,v in report.items() if k!='instruments'},indent=2))
    for i in instruments:
        print(i['number'],i['name'],'notes',i['distinct_notes'],'curve',[(p['tick'],round(p['gain'],2)) for p in i['curve'][:16]],flush=True)


if __name__=='__main__':main()
