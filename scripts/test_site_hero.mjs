import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {HERO_SCENES, HERO_FORMAT, HeroPlayback} from '../site/hero-scenes.js';

const site = new URL('../site/', import.meta.url);
const html = readFileSync(new URL('index.html', site), 'utf8');
const state = new HeroPlayback(HERO_SCENES.length);
const run = milliseconds => { let changes=0; for(let t=0;t<milliseconds;t+=100) if(state.advance(100))changes++; return changes; };
assert.equal(run(20000),0,'hidden pages cannot cycle');
state.onPage = state.inView = true;
assert.equal(run(9900),0); assert.equal(state.elapsed,9900);
state.tabVisible=false;assert.equal(run(30000),0);assert.equal(state.elapsed,9900);
state.tabVisible=true;assert.equal(run(100),1);assert.equal(state.index,1);
state.paused=true;state.onPage=false;state.inView=false;
assert.equal(run(30000),0);state.onPage=state.inView=true;
assert.equal(run(30000),0,'returning does not cancel an explicit pause');
state.select(-1);assert.equal(state.index,2);assert.equal(state.elapsed,0);
state.select(3);assert.equal(state.index,0);
state.paused=false;state.advance(50000);assert.equal(state.index,0,'a stalled frame cannot skip unseen scenes');
state.select(0);assert.equal(run(30000),3);assert.equal(state.index,0);
const reduced = new HeroPlayback(3,true);reduced.onPage=reduced.inView=true;
assert(!reduced.playing);reduced.select(1);assert.equal(reduced.index,1);assert(!reduced.playing);

function boxes(data,start=0,end=data.length) {
  const result=[];
  while(start<end) {
    assert(start+8<=end); const length=data.readUInt32BE(start);
    assert(length>=8 && start+length<=end,'bounded MP4 atom');
    result.push({type:data.toString('ascii',start+4,start+8),start:start+8,end:start+length});start+=length;
  }
  return result;
}
function child(data,parent,type) {
  const found=boxes(data,parent.start,parent.end).filter(box=>box.type===type);
  assert.equal(found.length,1,type);return found[0];
}
let bytes=0;
for(const scene of HERO_SCENES) {
  const level=JSON.parse(readFileSync(new URL(`data/level-${String(scene.level+1).padStart(2,'0')}.json`,site)));
  const originalItems=level.markers.filter(marker=>marker.origin==='map'&&marker.entity_type===225);
  assert.equal(originalItems.length,scene.pickups,'capture retains every original item placement');
  for(const type of scene.enemies)assert(level.markers.some(marker=>marker.group==='enemies'&&marker.entity_type===type),'enemy belongs to this level');
  const animations=[36,32,33,34,37,35,41,39,40,38];
  // The Fort cannon is in its original level-start loadout (checked natively);
  // the other equipped weapons are actual pickups in their own maps.
  if(scene.level!==10)assert(originalItems.some(marker=>marker.animation===animations[scene.weapon-1]));
  assert(html.includes(`data-hero-scene="${scene.id}"`));
  for(const asset of [scene.poster,scene.video])assert(new URL(asset,'https://example.test/ss-advance-decomp/').pathname.startsWith('/ss-advance-decomp/'));
  const video=readFileSync(new URL(scene.video,site));bytes+=video.length;
  assert(video.length<3000000,'keep each lazily loaded loop below 3 MB');
  const top=boxes(video);const moov=top.find(b=>b.type==='moov'),mdat=top.find(b=>b.type==='mdat');
  assert(moov&&mdat&&moov.start<mdat.start,'streamable metadata before video data');
  const tracks=boxes(video,moov.start,moov.end).filter(b=>b.type==='trak');
  assert.equal(tracks.length,1,'exactly one video track; no audio');
  const media=child(video,tracks[0],'mdia'),handler=child(video,media,'hdlr');
  assert.equal(video.toString('ascii',handler.start+8,handler.start+12),'vide');
  const header=child(video,tracks[0],'tkhd');
  assert.equal(video.readUInt32BE(header.end-8)/65536,HERO_FORMAT.packedWidth);
  assert.equal(video.readUInt32BE(header.end-4)/65536,HERO_FORMAT.height);
  const time=child(video,media,'mdhd');assert.equal(video[time.start],0);
  assert.equal(video.readUInt32BE(time.start+16)/video.readUInt32BE(time.start+12),HERO_FORMAT.seconds);
  const poster=readFileSync(new URL(scene.poster,site));
  assert.equal(poster.toString('ascii',0,4),'RIFF');assert.equal(poster.toString('ascii',8,12),'WEBP');
  assert(poster.length>1000 && poster.length<250000);
}
assert.equal(HERO_SCENES.filter(scene=>scene.perspective==='first-person').length,2);
console.log(JSON.stringify({status:'PASS',scenes:HERO_SCENES.length,video_bytes:bytes,checks:'active-time cycling, explicit pause across routes, wrapping, stalled frames, reduced motion, silent streams, dimensions, durations, asset budget and project-prefix paths'}));
