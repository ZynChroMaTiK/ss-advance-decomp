// Frozen native encounter snapshots rendered as real Three.js worlds.
export const HERO_FORMAT = {width:1536, height:864, seconds:10};
export const HERO_SCENES = [
  {id:'herkat', name:'Temple of Herkat', level:0, perspective:'first-person', weapon:2, pickups:11, enemies:[205], focus:.5, alt:'First-person Colt fire at the original Kamikaze encounter in the Herkat courtyard.'},
  {id:'compound', name:'Slave Compound', level:3, perspective:'third-person', fov:58, weapon:6, pickups:41, enemies:[209], focus:.5, alt:'Sam fires a rocket across the reflective pool at its original Cyclops guards.'},
  {id:'fort', name:'Praetorian Fort', level:10, perspective:'first-person', weapon:10, pickups:20, enemies:[214], focus:.5, alt:'The first-person cannon faces a Gunrilla in its original Praetorian Fort room.'}
].map(scene => ({...scene, poster:`assets/hero/${scene.id}.webp`, world:`assets/hero/${scene.id}.json`}));

// Time is accumulated only while the hero is visible and playing. Returning
// from another route/tab never skips through unseen scenes.
export class HeroPlayback {
  constructor(count, paused = false) {
    this.count = count; this.index = 0; this.elapsed = 0; this.paused = paused;
    this.inView = false; this.onPage = false; this.tabVisible = true;
  }
  get playing() { return this.inView && this.onPage && this.tabVisible && !this.paused; }
  select(index) { this.index = ((index % this.count) + this.count) % this.count; this.elapsed = 0; }
  advance(milliseconds) {
    if (!this.playing) return false;
    this.elapsed += Math.max(0, Math.min(milliseconds, 250));
    if (this.elapsed < HERO_FORMAT.seconds * 1000) return false;
    this.select(this.index + 1); return true;
  }
}
