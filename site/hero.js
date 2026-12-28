import {HERO_SCENES, HERO_FORMAT, HeroPlayback} from './hero-scenes.js';

// Two native-camera layers overlap only during a scene dissolve. Each layer
// owns its decoder/context, and releases both when it leaves. The small depth
// warp adds mouse parallax; it does not simulate the game or invent geometry.
function createDepthPlayer(canvas, scene, failed) {
  const gl = canvas.getContext('webgl', {alpha:false, antialias:false, depth:false, stencil:false, powerPreference:'low-power'});
  if (!gl) return null;
  const vertex = `attribute vec2 p; varying vec2 uv;
    void main(){uv=p*.5+.5;gl_Position=vec4(p,0.,1.);}`;
  const fragment = `precision mediump float;
    uniform sampler2D frame; uniform vec2 crop, pointer; uniform float anchor; varying vec2 uv;
    float depthAt(vec2 p){
      return texture2D(frame,vec2(.8+p.x*.2,.75+p.y*.25)).r;
    }
    void main(){
      vec2 base=(uv-.5)*crop*.97+vec2(.5+(1.-crop.x)*(anchor-.5),.5);
      vec2 shift=pointer*vec2(.035,.022);
      vec2 p=base+shift*depthAt(base);
      p=clamp(base+shift*depthAt(p),vec2(.002),vec2(.998));
      gl_FragColor=vec4(texture2D(frame,vec2(p.x*.8,p.y)).rgb,1.);
    }`;
  const shaders = [];
  function compile(type, source) {
    const shader = gl.createShader(type); shaders.push(shader);
    gl.shaderSource(shader, source); gl.compileShader(shader);
    if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) throw Error('Hero shader unavailable');
    return shader;
  }
  let program, buffer, texture, disposed = false, ready = false, broken = false;
  const video = document.createElement('video');
  video.muted = true; video.defaultMuted = true; video.loop = true; video.playsInline = true;
  video.preload = 'auto'; video.disablePictureInPicture = true;
  const release = () => {
    if (disposed) return;
    disposed = true; video.pause(); video.removeAttribute('src'); video.load();
    gl.deleteTexture(texture); gl.deleteBuffer(buffer); gl.deleteProgram(program);
    shaders.forEach(shader => gl.deleteShader(shader));
    gl.getExtension('WEBGL_lose_context')?.loseContext();
  };
  try {
    program = gl.createProgram();
    gl.attachShader(program, compile(gl.VERTEX_SHADER, vertex));
    gl.attachShader(program, compile(gl.FRAGMENT_SHADER, fragment));
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) throw Error('Hero program unavailable');
    gl.useProgram(program);
    gl.uniform1f(gl.getUniformLocation(program, 'anchor'), scene.focus);
    buffer = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1,-1,1,-1,-1,1,-1,1,1,-1,1,1]), gl.STATIC_DRAW);
    const p = gl.getAttribLocation(program, 'p');
    gl.enableVertexAttribArray(p); gl.vertexAttribPointer(p, 2, gl.FLOAT, false, 0, 0);
    texture = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, texture);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
  } catch { release(); return null; }
  const crop = gl.getUniformLocation(program, 'crop'), pointer = gl.getUniformLocation(program, 'pointer');
  let lastFrame = -1, lastX = NaN, lastY = NaN, resized = true, starting = false, wanted = false;
  const fail = () => {
    if (!disposed && !broken) {
      broken = true; video.pause(); video.removeAttribute('src'); video.load();
      failed();
    }
  };
  video.addEventListener('error', fail);
  canvas.addEventListener('webglcontextlost', event => { event.preventDefault(); fail(); });
  video.src = scene.video;
  function start() {
    if (disposed || broken || starting || !wanted || !video.paused) return;
    starting = true;
    video.play().catch(error => {
      // pause()/unload() may interrupt a pending play on a route change.
      if (error.name !== 'AbortError') fail();
    }).finally(() => {
      starting = false;
      // A fast hide/show can request play before the aborted promise settles.
      // Reapply the latest intent, never the intent that started that promise.
      if (wanted && video.paused && !broken && !disposed) start();
    });
  }
  return {
    video,
    play() { wanted = true; start(); },
    pause() { wanted = false; video.pause(); },
    resize(width, height) {
      const scale = Math.min(devicePixelRatio || 1, 1.5, 1920 / width, 1080 / height);
      canvas.width = Math.max(1, Math.round(width * scale)); canvas.height = Math.max(1, Math.round(height * scale));
      gl.viewport(0, 0, canvas.width, canvas.height);
      const ratio = width / height / (HERO_FORMAT.width / HERO_FORMAT.height);
      gl.uniform2f(crop, Math.min(1, ratio), Math.min(1, 1 / ratio)); resized = true;
    },
    draw(x, y) {
      if (disposed || broken || video.readyState < 2) return false;
      if (video.videoWidth !== HERO_FORMAT.packedWidth || video.videoHeight !== HERO_FORMAT.height) { fail(); return false; }
      const frame = video.getVideoPlaybackQuality?.().totalVideoFrames ?? Math.floor(video.currentTime * HERO_FORMAT.fps);
      if (frame !== lastFrame || !ready) {
        try { gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB, gl.RGB, gl.UNSIGNED_BYTE, video); }
        catch { fail(); return false; }
      } else if (!resized && Math.abs(lastX-x) < .0001 && Math.abs(lastY-y) < .0001) return ready;
      gl.uniform2f(pointer, x, y); gl.drawArrays(gl.TRIANGLES, 0, 6);
      lastFrame = frame; lastX = x; lastY = y; resized = false; ready = true;
      return true;
    },
    dispose:release
  };
}

export function createCombatHero(root) {
  const stage = root.querySelector('.hero-scenes'), page = root.closest('.page');
  const motion = matchMedia('(prefers-reduced-motion: reduce)');
  const state = new HeroPlayback(HERO_SCENES.length, motion.matches || !!navigator.connection?.saveData);
  const pause = root.querySelector('[data-hero-pause]'), name = root.querySelector('[data-hero-name]');
  const choices = [...root.querySelectorAll('[data-hero-scene]')], live = root.querySelector('[data-hero-status]');
  let layers = [], current, raf = 0, lastTime = 0, disposed = false;
  const target = {x:0,y:0}, point = {x:0,y:0};
  function fit(layer) {
    const {width, height} = stage.getBoundingClientRect();
    if (width && height && layer.player) {
      layer.player.resize(width, height);
      // Resizing clears a WebGL drawing buffer, even with playback paused.
      // Repaint the retained frame once; do not resume a decoder or RAF loop.
      layer.player.draw(point.x, point.y);
    }
  }
  function destroy(layer) { clearTimeout(layer.timer); layer.player?.dispose(); layer.element.remove(); }
  function controls() {
    name.textContent = HERO_SCENES[state.index].name;
    choices.forEach((button, index) => {
      if (index === state.index) button.setAttribute('aria-current', 'true');
      else button.removeAttribute('aria-current');
    });
    pause.textContent = state.paused ? 'Play scenes' : 'Pause scenes';
    pause.setAttribute('aria-label', state.paused ? 'Play scene motion and cycling' : 'Pause scene motion and cycling');
    root.dataset.playing = String(state.playing);
  }
  function ensurePlayer() {
    if (!current || current.attempted || !state.playing) return;
    const layer = current; layer.attempted = true;
    const canvas = document.createElement('canvas'); canvas.setAttribute('aria-hidden', 'true');
    layer.element.append(canvas);
    layer.player = createDepthPlayer(canvas, HERO_SCENES[state.index], () => {
      layer.element.classList.remove('has-motion');
      if (layer === current) root.dataset.rendering = 'poster';
    });
    if (!layer.player) { canvas.remove(); root.dataset.rendering = 'poster'; }
    fit(layer);
  }
  function changeScene(announce = false, initial = false) {
    // Rapid manual input never leaves a backlog of decoders or delayed fades.
    for (const layer of layers) if (layer !== current) destroy(layer);
    layers = current ? [current] : [];
    const scene = HERO_SCENES[state.index];
    let element = initial ? stage.querySelector('.hero-scene') : null;
    if (!element) {
      element = document.createElement('div'); element.className = 'hero-scene';
      const poster = document.createElement('img'); poster.src = scene.poster; poster.alt = scene.alt;
      poster.width = HERO_FORMAT.width; poster.height = HERO_FORMAT.height; element.append(poster); stage.append(element);
    }
    const previous = current;
    element.style.setProperty('--hero-focus', `${scene.focus*100}%`);
    previous?.player?.pause();
    current = {element, attempted:false, player:null}; layers.push(current);
    // Only the first still is eager. Other scenes load when actually selected.
    element.getBoundingClientRect(); element.classList.add('is-current');
    if (previous) {
      previous.element.classList.remove('is-current');
      previous.timer = setTimeout(() => { destroy(previous); layers = layers.filter(layer => layer !== previous); }, motion.matches ? 0 : 650);
    }
    point.x = point.y = target.x = target.y = 0;
    root.dataset.scene = scene.id; root.dataset.rendering = 'poster';
    if (announce) live.textContent = scene.name;
    controls(); sync();
  }
  function animate(time) {
    raf = 0;
    if (disposed || !state.playing) return;
    const delta = lastTime ? time-lastTime : 0; lastTime = time;
    if (state.advance(delta)) changeScene();
    const ease = 1-Math.exp(-Math.min(delta, 100)/140);
    point.x += (target.x-point.x)*ease; point.y += (target.y-point.y)*ease;
    if (current.player?.draw(point.x, point.y)) {
      current.element.classList.add('has-motion'); root.dataset.rendering = 'depth';
    }
    if (!raf) raf = requestAnimationFrame(animate);
  }
  function sync() {
    if (disposed) return;
    controls();
    if (state.playing) {
      ensurePlayer(); current.player?.play();
      if (!raf) raf = requestAnimationFrame(animate);
    } else {
      if (raf) cancelAnimationFrame(raf); raf = 0; lastTime = 0;
      for (const layer of layers) layer.player?.pause();
    }
  }
  function choose(index) { state.select(index); changeScene(true); }
  choices.forEach((button, index) => button.onclick = () => choose(index));
  root.querySelector('[data-hero-prev]').onclick = () => choose(state.index-1);
  root.querySelector('[data-hero-next]').onclick = () => choose(state.index+1);
  pause.onclick = () => { state.paused = !state.paused; sync(); };
  function route() { state.onPage = !page.hidden; sync(); }
  function visibility() { state.tabVisible = !document.hidden; sync(); }
  function preference() {
    if (motion.matches) state.paused = true;
    target.x = target.y = 0; sync();
  }
  function pointer(event) {
    // Actual input wins over the primary-pointer media query on hybrid devices.
    // Touch scrolling and pen input never move the camera.
    if (!state.playing || motion.matches || event.pointerType !== 'mouse') return;
    const rect = root.getBoundingClientRect();
    target.x = ((event.clientX-rect.left)/rect.width-.5)*2;
    target.y = -((event.clientY-rect.top)/rect.height-.5)*2;
  }
  function leave() { target.x = target.y = 0; }
  const routeObserver = new MutationObserver(route); routeObserver.observe(page, {attributes:true,attributeFilter:['hidden']});
  const intersection = new IntersectionObserver(entries => {
    state.inView = entries[0].isIntersecting; sync();
  }, {threshold:0});
  const resize = new ResizeObserver(() => { if (current) fit(current); });
  intersection.observe(root); resize.observe(stage);
  document.addEventListener('visibilitychange', visibility); motion.addEventListener('change', preference);
  root.addEventListener('pointermove', pointer); root.addEventListener('pointerleave', leave);
  changeScene(false, true); route(); visibility();
  root.querySelector('.hero-controls').hidden = false;
  return {dispose() {
    disposed = true; cancelAnimationFrame(raf); layers.forEach(destroy);
    routeObserver.disconnect(); intersection.disconnect(); resize.disconnect();
    document.removeEventListener('visibilitychange', visibility); motion.removeEventListener('change', preference);
    root.removeEventListener('pointermove', pointer); root.removeEventListener('pointerleave', leave);
  }};
}

if (typeof document !== 'undefined') {
  const hero = document.getElementById('combat-hero');
  if (hero) createCombatHero(hero);
}
