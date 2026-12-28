import assert from 'node:assert/strict';
import {readFileSync,readdirSync} from 'node:fs';
import {heroCameraPose,toWorld,heroActorDirection} from '../site/hero-camera.js';
import {HERO_SCENES, HERO_FORMAT, HeroPlayback} from '../site/hero-scenes.js';

const site = new URL('../site/', import.meta.url);
const html = readFileSync(new URL('index.html', site), 'utf8');
assert(html.includes('data-hero-prev') && html.includes('data-hero-next'));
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


let bytes=0,items=0,worldTriangles=0;
const assets=new Set();
for(const spec of HERO_SCENES) {
  const level=JSON.parse(readFileSync(new URL(`data/level-${String(spec.level+1).padStart(2,'0')}.json`,site)));
  const world=JSON.parse(readFileSync(new URL(spec.world,site)));
  assert.equal(world.level,spec.level);assert.equal(world.weapon,spec.weapon);
  const originals=level.markers.filter(m=>m.origin==='map'&&m.entity_type===225);
  const pickups=world.actors.filter(a=>a.type===225);
  assert.equal(originals.length,spec.pickups);assert.equal(pickups.length,spec.pickups);
  const positions=rows=>rows.map(row=>JSON.stringify(row)).sort();
  assert.deepEqual(positions(pickups.map(a=>[...a.position.slice(0,2),a.animation])),positions(originals.map(m=>[m.x,m.y,m.animation])));
  items+=pickups.length;
  for(const a of world.actors) {
    if(a.type>=205&&a.type<=216)assert(level.markers.some(m=>m.entity_type===a.type),'enemy belongs to this level');
    assert(a.frames.length>0);assert(a.position.every(Number.isFinite));assert(a.unit>0);
    for(const f of [...a.frames,...(a.shirt||[])])assert(world.images[f.image]);
    for(let angle=0;angle<360;angle+=3) {
      const p=[a.position[0]/64+Math.sin(angle*Math.PI/180)*8,2,-a.position[1]/64+Math.cos(angle*Math.PI/180)*8];
      const direction=heroActorDirection(a,p);assert(direction.index>=0&&direction.index<a.frames.length);
    }
  }
  const animations=[36,32,33,34,37,35,41,39,40,38];
  if(spec.level!==10)assert(originals.some(m=>m.animation===animations[spec.weapon-1]));
  assets.add(spec.world);assets.add(spec.poster);world.atlases.forEach(a=>assets.add(a));
  Object.values(world.images).forEach(i=>{
    if(i.path)assets.add(i.path);
    else {assert(world.atlases[i.atlas]);const [x,y,w,h]=i.rect;assert(x>=4&&y>=4&&w>0&&h>0&&x+w+4<=2048&&y+h+4<=2048);}
  });
  for(const wall of world.walls) {
    assert.equal(wall.positions.length,12);assert.equal(wall.uvs.length,8);
    assert([...wall.positions,...wall.uvs].every(Number.isFinite));worldTriangles+=2;
    if(wall.texture)assets.add(wall.texture);
  }
  for(const surface of world.surfaces) {
    const [x,y,w,h]=surface.bounds;assert(world.images[surface.image]);
    for(const loop of surface.loops) {
      assert(loop.length>=3);worldTriangles+=loop.length-2;
      for(const [px,py] of loop)assert(px>=x-1e-6&&px<=x+w+1e-6&&py>=y-1e-6&&py<=y+h+1e-6,'surface stays inside its native bake');
    }
  }
  assert(world.walls.length>400&&world.surfaces.length>80,'complete 3D level, not a photograph plane');
  const origin=heroCameraPose(world,0).position;
  for(let tick=0;tick<1000;tick++) {
    const p=heroCameraPose(world,tick/37,{x:Math.sin(tick),y:Math.cos(tick)});
    assert(p.position.every(Number.isFinite));
    if(world.firstPerson) {
      assert.deepEqual(p.position,toWorld(world.viewOrigin),'FPS pivots at the exact native eye; time and pointer cannot translate it');
      assert(!p.target,'FPS never orbits a scene target');assert(Number.isFinite(p.yaw)&&Number.isFinite(p.pitch));
    }
  }
  const turned=heroCameraPose(world,4,{x:1,y:1});
  if(world.firstPerson)assert.notEqual(turned.yaw,heroCameraPose(world,0).yaw,'look direction changes around the fixed eye');
  else assert.notDeepEqual(turned.position,origin,'third-person keeps the slow orbit');
}
for(const asset of assets) {
  assert(new URL(asset,'https://example.test/ss-advance-decomp/').pathname.startsWith('/ss-advance-decomp/'));
  const data=readFileSync(new URL(asset,site));bytes+=data.length;
  if(asset.endsWith('.png'))assert(data.subarray(0,8).equals(Buffer.from([137,80,78,71,13,10,26,10])));
  if(asset.endsWith('.webp'))assert.equal(data.toString('ascii',8,12),'WEBP');
}
assert.equal(items,72);assert(worldTriangles>5000);assert(bytes<20000000,'world and texture payload budget');
assert.equal(HERO_SCENES.filter(scene=>scene.perspective==='first-person').length,2);
assert(!readdirSync(new URL('assets/hero/',site)).some(f=>/\.(mp4|webm)$/i.test(f)),'no hero films shipped');
const controller=readFileSync(new URL('hero.js',site),'utf8'),renderer=readFileSync(new URL('hero-world.js',site),'utf8');
assert(!/createElement\(['"]video|\.mp4|\.webm|createDepthPlayer/.test(controller+renderer));
assert(renderer.includes("./vendor/three.module.js")&&renderer.includes('new T.PerspectiveCamera'));
console.log(JSON.stringify({status:'PASS',scenes:HERO_SCENES.length,items,worldTriangles,assets:assets.size,bytes,checks:'active-time cycling, explicit pause, complete native worlds, original pickup positions, level-specific actors/weapons, fixed player-eye FPS pivot, camera direction, original artwork, no videos'}));
