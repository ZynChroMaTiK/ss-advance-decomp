// Pure camera policy shared by the renderer and its regression checks.
// Native coordinates: x/y ground plane, z height. Three: x/z ground, y height.
export const toWorld = ([x,y,z]) => [x/64,z/64,-y/64];
export function heroCameraPose(world, seconds, pointer = {x:0,y:0}) {
  const phase = seconds * Math.PI * 2 / 16;
  const heading = world.heading * Math.PI * 2 / 65536;
  const yaw = Math.sin(phase) * .035 + pointer.x * .028;
  const pitch = Math.sin(phase*.7) * .008 + pointer.y * .018;
  if (world.firstPerson) {
    // Rotate at the actual prepared player eye. No orbit radius, lateral eye
    // displacement, camera bob, or mouse translation in first-person scenes.
    return {position:toWorld(world.viewOrigin), yaw:-heading-yaw, pitch:pitch-.025};
  }
  const [x,y,z] = world.player, fx=Math.sin(heading), fy=Math.cos(heading);
  const target=[x+fx*240,y+fy*240,z+54];
  // A modest shoulder offset keeps Sam and the opposing ledge in the same
  // central composition, including portrait crops and the ends of the orbit.
  const eye=[x-fx*170-Math.cos(heading)*110,y-fy*170+Math.sin(heading)*110,z+world.eyeHeight];
  const orbit=Math.sin(phase)*.15+pointer.x*.045, dx=eye[0]-target[0], dy=eye[1]-target[1];
  return {position:toWorld([target[0]+dx*Math.cos(orbit)-dy*Math.sin(orbit),
    target[1]+dx*Math.sin(orbit)+dy*Math.cos(orbit),eye[2]+Math.sin(phase)*5+pointer.y*6]),target:toWorld(target)};
}

// The ROM uses a mirrored 16-angle billboard family (or 8 complete decoration
// directions). Keep frozen animation frames; only choose the camera-facing art.
export function heroActorDirection(actor, camera) {
  const facing=actor.facing*Math.PI/128+((actor.flags&16)?Math.PI:0);
  const angle=Math.atan2(actor.position[0]-camera[0]*64,actor.position[1]+camera[2]*64);
  const turn=((facing-angle)/(2*Math.PI)%1+1)%1;
  if (actor.decorative && actor.directions===8) return {index:Math.floor(turn*8+.5)%8,flip:false};
  let index=Math.floor(turn*16+.5)%16,flip=index>8;
  if(flip)index=16-index;
  let directions=actor.directions-1;
  if(!directions)return {index:0,flip:false};
  while(directions<=7){directions*=2;index=Math.floor(index/2);}
  return {index,flip};
}
