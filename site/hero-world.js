import * as T from './vendor/three.module.js';
import {floorPositions,wallBuffers} from './geometry.js';
import {heroCameraPose,heroActorDirection,toWorld} from './hero-camera.js';

const quadVertex=`varying vec2 uv0;
void main(){uv0=uv;gl_Position=vec4(position.xy,0.,1.);}`;
const skyFragment=`uniform sampler2D art;uniform float yaw,pitch,aspect,lensShift;varying vec2 uv0;
void main(){
 float u=yaw/6.28318530718+.09375+(uv0.x-.5-lensShift*.5)*aspect*.125;
 float v=.5-((1.-uv0.y)-1.071* tan(pitch))/.75*.5;
 gl_FragColor=texture2D(art,vec2(fract(u),clamp(v,.005,.995)));
 #include <colorspace_fragment>
}`;
const waterVertex=`uniform mat4 reflectionMatrix;varying vec4 projected;varying vec2 uv0;varying vec3 world;
void main(){uv0=uv;vec4 p=modelMatrix*vec4(position,1.);world=p.xyz;
 projected=reflectionMatrix*p;gl_Position=projectionMatrix*viewMatrix*p;}`;
const waterFragment=`uniform sampler2D art,reflection;varying vec4 projected;varying vec2 uv0;varying vec3 world;
void main(){vec3 base=texture2D(art,uv0).rgb;
 vec2 p=projected.xy/projected.w;
 // Frozen ripple phase: the world and its effects do not advance with the camera.
 p+=vec2(sin(world.x*7.+world.z*3.),cos(world.z*9.-world.x*2.))*.00065;
 float edge=step(0.,p.x)*step(p.x,1.)*step(0.,p.y)*step(p.y,1.);
 vec3 reflected=texture2D(reflection,clamp(p,vec2(.001),vec2(.999))).rgb;
 gl_FragColor=vec4(mix(base,reflected*.82+base*.18,.38*edge),1.);
 #include <colorspace_fragment>
}`;
const postFragment=`uniform sampler2D colorMap,depthMap;uniform mat4 inverseProjection,inverseViewProjection,previousViewProjection;
uniform vec2 pixel,sun;uniform float shafts;varying vec2 uv0;
vec3 viewAt(vec2 p,float d){vec4 v=inverseProjection*vec4(p*2.-1.,d*2.-1.,1.);return v.xyz/v.w;}
void main(){
 float depth=texture2D(depthMap,uv0).x;vec3 color=texture2D(colorMap,uv0).rgb;
 if(depth<.99999){
  vec3 p=viewAt(uv0,depth),normal=normalize(cross(dFdx(p),dFdy(p)));
  float occlusion=0.;float radius=clamp(55./max(.1,-p.z),2.,14.);
  for(int i=0;i<8;i++){
   float angle=float(i)*.7853981634+.23;vec2 q=clamp(uv0+vec2(cos(angle),sin(angle))*pixel*radius,vec2(.001),vec2(.999));
   float d=texture2D(depthMap,q).x;vec3 delta=viewAt(q,d)-p;float distance=length(delta);
   occlusion+=max(0.,dot(normal,delta/max(distance,.0001))-.12)*(1.-smoothstep(.03,.9,distance))*step(d,.99999);
  }
  color*=1.-clamp(occlusion*.14,0.,.32);
  // Camera-only motion blur, derived from real world depth. The foreground
  // weapon is drawn after this pass and never smears into the environment.
  vec4 world=inverseViewProjection*vec4(uv0*2.-1.,depth*2.-1.,1.);
  vec4 old=previousViewProjection*(world/world.w);
  vec2 velocity=clamp((uv0-(old.xy/old.w*.5+.5))*.30,vec2(-.004),vec2(.004));
  color=mix(color,(texture2D(colorMap,uv0-velocity).rgb+texture2D(colorMap,uv0-velocity*.5).rgb)*.5,.18);
 }
 if(shafts>0.){
  vec2 ray=(sun-uv0)/20.;float light=0.,decay=1.;
  for(int i=1;i<=20;i++){vec2 p=uv0+ray*float(i);
   float inside=step(0.,p.x)*step(p.x,1.)*step(0.,p.y)*step(p.y,1.);
   light+=step(.99999,texture2D(depthMap,clamp(p,vec2(.001),vec2(.999))).x)*decay*inside;decay*=.94;}
  color+=vec3(1.,.86,.56)*light*.0015*shafts;
 }
 gl_FragColor=vec4(color,1.);
 #include <colorspace_fragment>
}`;

// Each selected scene owns its renderer, world and textures until its dissolve
// finishes. Disposing also aborts pending requests; a late load cannot attach a
// stale scene or restart a hidden/paused hero. No game simulation runs here.
export function createWorldPlayer(canvas, specification, failed=()=>{}) {
  const renderer=new T.WebGLRenderer({canvas,antialias:false,alpha:false,powerPreference:'low-power'});
  renderer.outputColorSpace=T.SRGBColorSpace;renderer.autoClear=false;renderer.localClippingEnabled=true;
  const scene=new T.Scene(),camera=new T.PerspectiveCamera(50,1,.025,1200);
  const overlay=new T.Scene(),overlayCamera=new T.OrthographicCamera(0,1,1,0,-10,10);
  const background=new T.Scene(),postScene=new T.Scene(),flatCamera=new T.Camera();
  const resources=new Set(),textures=new Map(),actors=[],waterGroups=new Map(),abort=new AbortController();
  let data,disposed=false,broken=false,loaded=false,width=1,height=1,seconds=0,shift=0,firstFrame=true;
  const own=resource=>{resources.add(resource);return resource;};
  const sceneTarget=own(new T.WebGLRenderTarget(1,1,{samples:Math.min(4,renderer.capabilities.maxSamples),depthBuffer:true}));
  sceneTarget.depthTexture=own(new T.DepthTexture(1,1,T.UnsignedIntType));
  const previous=new T.Matrix4(),viewProjection=new T.Matrix4(),inverseViewProjection=new T.Matrix4();
  const fullscreen=own(new T.PlaneGeometry(2,2));
  const skyMaterial=own(new T.ShaderMaterial({vertexShader:quadVertex,fragmentShader:skyFragment,depthTest:false,depthWrite:false,
    uniforms:{art:{value:null},yaw:{value:0},pitch:{value:0},aspect:{value:1},lensShift:{value:0}}}));
  background.add(new T.Mesh(fullscreen,skyMaterial));
  const post=own(new T.ShaderMaterial({vertexShader:quadVertex,fragmentShader:postFragment,depthTest:false,depthWrite:false,
    uniforms:{colorMap:{value:sceneTarget.texture},depthMap:{value:sceneTarget.depthTexture},inverseProjection:{value:camera.projectionMatrixInverse},
      inverseViewProjection:{value:inverseViewProjection},previousViewProjection:{value:previous},pixel:{value:new T.Vector2(1,1)},sun:{value:new T.Vector2(.72,1.1)},shafts:{value:0}}}));
  postScene.add(new T.Mesh(fullscreen,post));
  let weapon;
  function geometry(positions,uvs,indices) {
    const g=own(new T.BufferGeometry());g.setAttribute('position',new T.Float32BufferAttribute(positions,3));
    if(uvs)g.setAttribute('uv',new T.Float32BufferAttribute(uvs,2));if(indices)g.setIndex(indices);
    g.computeBoundingSphere();return g;
  }
  function material(map,options={}) {return own(new T.MeshBasicMaterial({map,side:T.FrontSide,...options}));}
  async function loadTexture(path) {
    const response=await fetch(path,{signal:abort.signal});if(!response.ok)throw Error(`Hero texture ${response.status}`);
    const blob=await response.blob();const bitmap=await createImageBitmap(blob,{imageOrientation:'flipY',premultiplyAlpha:'none',colorSpaceConversion:'none'});
    if(disposed||broken){bitmap.close();throw new DOMException('Scene disposed','AbortError');}
    const texture=own(new T.Texture(bitmap));texture.colorSpace=T.SRGBColorSpace;texture.magFilter=T.NearestFilter;
    texture.minFilter=T.LinearMipmapLinearFilter;texture.anisotropy=Math.min(8,renderer.capabilities.getMaxAnisotropy());
    texture.wrapS=texture.wrapT=T.RepeatWrapping;texture.needsUpdate=true;textures.set(path,texture);return texture;
  }
  function atlasUV(id,u,v) {
    const image=data.images[id];if(!image.rect)return [u,v];
    const [x,y,w,h]=image.rect;return [(x+u*w)/2048,1-(y+(1-v)*h)/2048];
  }
  function imageTexture(id){const im=data.images[id];return textures.get(im.path||data.atlases[im.atlas]);}
  function imageQuad(id) {
    const uv=[...atlasUV(id,0,0),...atlasUV(id,1,0),...atlasUV(id,1,1),...atlasUV(id,0,1)];
    return geometry([0,0,0,1,0,0,1,1,0,0,1,0],uv,[0,1,2,0,2,3]);
  }
  function build() {
    const batches=new Map();
    for(const wall of data.walls){const key=wall.texture||'';if(!batches.has(key))batches.set(key,[]);batches.get(key).push(wall);}
    for(const [path,walls] of batches){const b=wallBuffers(walls);scene.add(new T.Mesh(geometry(b.positions,b.uvs,b.indices),material(textures.get(path)||null,{color:path?0xffffff:0})));}
    const surfaces=new Map();
    for(const surface of data.surfaces){const atlas=data.images[surface.image].atlas,key=`${atlas}/${surface.water?surface.height:'dry'}`;
      if(!surfaces.has(key))surfaces.set(key,{positions:[],uvs:[],indices:[],atlas,water:surface.water,height:surface.height});
      const b=surfaces.get(key),positions=floorPositions(surface.loops,surface.height),base=b.positions.length/3;
      const [x,y,w,h]=surface.bounds;b.positions.push(...positions);
      for(let i=0;i<positions.length;i+=3)b.uvs.push(...atlasUV(surface.image,(positions[i]*64-x)/w,1-(-positions[i+2]*64-y)/h));
      for(let i=0;i<positions.length/3;i+=3)b.indices.push(base+i,base+i+(surface.ceiling?2:1),base+i+(surface.ceiling?1:2));
    }
    for(const b of surfaces.values()){
      let mat;
      if(b.water){
        let water=waterGroups.get(b.height);
        if(!water){water={target:own(new T.WebGLRenderTarget(512,512,{depthBuffer:true})),height:b.height/64,
          matrix:new T.Matrix4(),camera:new T.PerspectiveCamera(),plane:new T.Plane(new T.Vector3(0,1,0),-b.height/64+.01),meshes:[]};waterGroups.set(b.height,water);}
        mat=own(new T.ShaderMaterial({vertexShader:waterVertex,fragmentShader:waterFragment,
          uniforms:{art:{value:textures.get(data.atlases[b.atlas])},reflection:{value:water.target.texture},reflectionMatrix:{value:water.matrix}}}));
      }else mat=material(textures.get(data.atlases[b.atlas]));
      const mesh=new T.Mesh(geometry(b.positions,b.uvs,b.indices),mat);scene.add(mesh);
      if(b.water)waterGroups.get(b.height).meshes.push(mesh);
    }
    for(const shadow of data.shadows){const mesh=new T.Mesh(imageQuad(shadow.image),material(imageTexture(shadow.image),{
      transparent:true,depthWrite:false,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1}));
      mesh.rotation.x=-Math.PI/2;const [x,y,z]=toWorld(shadow.position),r=shadow.radius/64;
      mesh.position.set(x-r,y+.008,z+r);mesh.scale.set(r*2,r*2,1);scene.add(mesh);
    }
    for(const actor of data.actors){
      const screen=!!(actor.flags&0x2000),parts=[];
      for(const frames of [actor.frames,actor.shirt].filter(Boolean)){
        const mesh=new T.Mesh(imageQuad(frames[0].image),material(imageTexture(frames[0].image),{
          alphaTest:.5,depthTest:!screen,depthWrite:!screen&&!parts.length,side:T.DoubleSide,
          polygonOffset:!!parts.length,polygonOffsetFactor:-1,polygonOffsetUnits:-1}));
        mesh.frustumCulled=false;if(parts.length)mesh.renderOrder=1;
        (screen?overlay:scene).add(mesh);parts.push({mesh,frames,index:-1,flip:false});
      }
      actors.push({actor,screen,parts});
    }
    if(data.weaponImage){weapon=new T.Mesh(imageQuad(data.weaponImage),material(imageTexture(data.weaponImage),{alphaTest:.5,depthTest:false,depthWrite:false}));
      weapon.renderOrder=10;overlay.add(weapon);}
    skyMaterial.uniforms.art.value=imageTexture('sky');
    // The native sky art is a backdrop. The walls, floors, ceilings, water and
    // actors in front of it are actual depth-tested world geometry.
    post.uniforms.shafts.value=data.openSky.length?1:0;
  }
  function billboard(view,screenOnly=false) {
    const position=view.position.toArray(),forward=new T.Vector3();view.getWorldDirection(forward);
    const right=new T.Vector3(-forward.z,0,forward.x).normalize();
    for(const {actor,screen,parts} of actors){if(screen!==screenOnly)continue;
      const direction=screen?{index:0,flip:!!(actor.flags&4096)}:heroActorDirection(actor,position);
      for(const part of parts){const frame=part.frames[direction.index]||part.frames[0],{mesh}=part;
        if(part.index!==direction.index||part.flip!==direction.flip){
          const uv=mesh.geometry.attributes.uv,coords=[[0,0],[1,0],[1,1],[0,1]];
          coords.forEach(([u,v],i)=>uv.setXY(i,...atlasUV(frame.image,direction.flip?1-u:u,v)));uv.needsUpdate=true;
          part.index=direction.index;part.flip=direction.flip;
        }
        const unit=screen?Math.min(height/160,width/240):actor.unit/64;
        const left=(direction.flip?-(frame.origin[0]+frame.size[0]):frame.origin[0])*unit;
        const bottom=-(frame.origin[1]+frame.size[1])*unit;
        if(screen){mesh.position.set(width*(.5+shift*.5)+left,80*unit+bottom,0);mesh.quaternion.identity();}
        else{mesh.position.fromArray(toWorld(actor.position));mesh.position.addScaledVector(right,left);mesh.position.y+=bottom;
          mesh.rotation.set(0,Math.atan2(-right.z,right.x),0);}
        mesh.scale.set(frame.size[0]*unit,frame.size[1]*unit,1);
      }
    }
  }
  function sky(view) {
    const dir=new T.Vector3();view.getWorldDirection(dir);
    skyMaterial.uniforms.yaw.value=Math.atan2(dir.x,-dir.z);
    skyMaterial.uniforms.pitch.value=Math.asin(T.MathUtils.clamp(dir.y,-1,1));
    skyMaterial.uniforms.aspect.value=view.aspect;skyMaterial.uniforms.lensShift.value=shift;renderer.render(background,flatCamera);
  }
  function fail(){if(!disposed&&!broken){broken=true;abort.abort();failed();release();}}
  function release(){for(const resource of resources){if(resource.isTexture)resource.image?.close?.();resource.dispose();}resources.clear();renderer.dispose();}
  const contextLost=event=>{event.preventDefault();fail();};canvas.addEventListener('webglcontextlost',contextLost);
  const ready=(async()=>{
    const response=await fetch(specification.world,{signal:abort.signal});if(!response.ok)throw Error(`Hero world ${response.status}`);
    data=await response.json();if(data.schema!==1||data.level!==specification.level)throw Error('Invalid hero world');
    const paths=new Set([...data.atlases,...data.walls.map(w=>w.texture).filter(Boolean),...Object.values(data.images).map(i=>i.path).filter(Boolean)]);
    const results=await Promise.allSettled([...paths].map(loadTexture));
    if(disposed||broken)return false;
    const error=results.find(r=>r.status==='rejected');if(error)throw error.reason;
    build();loaded=true;return true;
  })().catch(()=>{fail();return false;});
  return {
    ready,
    resize(w,h){if(disposed||broken)return;width=w;height=h;
      const scale=Math.min(devicePixelRatio||1,1.5,1600/w,1000/h);renderer.setPixelRatio(scale);renderer.setSize(w,h,false);
      sceneTarget.setSize(Math.max(1,Math.round(w*scale)),Math.max(1,Math.round(h*scale)));
      post.uniforms.pixel.value.set(1/sceneTarget.width,1/sceneTarget.height);
      camera.aspect=w/h;
      // Keep enough horizontal field of view on portrait screens without
      // pulling the first-person camera backwards out of the player.
      camera.fov=T.MathUtils.radToDeg(2*Math.atan(Math.tan(T.MathUtils.degToRad(25))*Math.max(1,1.35/camera.aspect)));
      camera.updateProjectionMatrix();
      // Off-axis framing leaves room for the desktop copy, without moving the
      // first-person eye away from the player. Gun and flash share this center.
      shift=w>=1000?.26:0;camera.projectionMatrix.elements[8]=-shift;
      camera.projectionMatrixInverse.copy(camera.projectionMatrix).invert();
      overlayCamera.right=w;overlayCamera.top=h;overlayCamera.updateProjectionMatrix();
      if(weapon){const scale=Math.min(h/160,w/240);weapon.position.set(w*(.5+shift*.5)-120*scale,0,0);weapon.scale.set(240*scale,160*scale,1);}
      for(const water of waterGroups.values())water.target.setSize(Math.min(768,sceneTarget.width),Math.max(1,Math.round(Math.min(768,sceneTarget.width)/camera.aspect)));
      firstFrame=true;
    },
    draw(x=0,y=0,time=seconds){if(!loaded||disposed||broken)return false;seconds=time;
      try{
        const pose=heroCameraPose(data,seconds,{x,y});camera.position.fromArray(pose.position);
        if(pose.target)camera.lookAt(...pose.target);else camera.rotation.set(pose.pitch,pose.yaw,0,'YXZ');
        camera.updateMatrixWorld();viewProjection.multiplyMatrices(camera.projectionMatrix,camera.matrixWorldInverse);
        inverseViewProjection.copy(viewProjection).invert();if(firstFrame)previous.copy(viewProjection);
        // Each water surface uses a real mirrored camera, depth and clipping;
        // reflection responds to the orbit even though the encounter is frozen.
        for(const water of waterGroups.values()){
          for(const w of waterGroups.values())for(const mesh of w.meshes)mesh.visible=false;
          const reflected=water.camera.copy(camera),direction=new T.Vector3();camera.getWorldDirection(direction);
          reflected.position.y=water.height*2-camera.position.y;direction.y=-direction.y;
          reflected.up.set(0,-1,0);reflected.lookAt(reflected.position.clone().add(direction));reflected.updateMatrixWorld();
          water.matrix.set(.5,0,0,.5,0,.5,0,.5,0,0,.5,.5,0,0,0,1)
            .multiply(reflected.projectionMatrix).multiply(reflected.matrixWorldInverse);
          renderer.setRenderTarget(water.target);renderer.clear();sky(reflected);
          renderer.clippingPlanes=[water.plane];
          billboard(reflected);renderer.render(scene,reflected);renderer.clippingPlanes=[];
        }
        for(const water of waterGroups.values())for(const mesh of water.meshes)mesh.visible=true;
        billboard(camera);renderer.setRenderTarget(sceneTarget);renderer.clear();sky(camera);renderer.render(scene,camera);
        renderer.setRenderTarget(null);renderer.clear();renderer.render(postScene,flatCamera);
        billboard(camera,true);renderer.clearDepth();renderer.render(overlay,overlayCamera);
        previous.copy(viewProjection);firstFrame=false;
        return true;
      }catch{fail();return false;}
    },
    // Useful for offline review and camera/geometry verification, no UI labels.
    inspect(){return {loaded,level:data?.level,actors:data?.actors.length,pickups:data?.pickups,firstPerson:data?.firstPerson,
      eye:camera.position.toArray(),quaternion:camera.quaternion.toArray(),viewOrigin:data?.viewOrigin,seconds,
      geometries:renderer.info.memory.geometries,textures:renderer.info.memory.textures,water:waterGroups.size};},
    dispose(){if(disposed)return;disposed=true;abort.abort();canvas.removeEventListener('webglcontextlost',contextLost);
      release();renderer.forceContextLoss();}
  };
}
