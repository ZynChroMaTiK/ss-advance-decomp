import {HERO_SCENES, HERO_FORMAT, HeroPlayback} from './hero-scenes.js';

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
      // Repaint the retained camera pose once; do not resume the RAF loop.
      if (layer.player.draw(point.x, point.y, state.elapsed/1000)) {
        layer.element.classList.add('has-motion');
        if (layer === current) root.dataset.rendering = 'three';
      }
    }
  }
  function destroy(layer) { layer.disposed = true; clearTimeout(layer.timer); layer.player?.dispose(); layer.element.remove(); }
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
  async function ensurePlayer() {
    if (!current || current.attempted || !state.playing) return;
    const layer = current; layer.attempted = true; layer.pending = true;
    const fallback = () => {
      layer.pending = false; layer.element.classList.remove('has-motion');
      if (layer === current) root.dataset.rendering = 'poster';
    };
    try {
      // Reduced motion / Save-Data do not even download Three.js until Play.
      const {createWorldPlayer} = await import('./hero-world.js');
      if (disposed || layer.disposed || layer !== current) return;
      const canvas = document.createElement('canvas'); canvas.setAttribute('aria-hidden', 'true');
      layer.element.append(canvas);
      layer.player = createWorldPlayer(canvas, layer.scene, fallback);
      const ready = await layer.player.ready;
      if (disposed || layer.disposed || layer !== current) return;
      layer.pending = false;
      if (ready && state.onPage && state.inView && state.tabVisible) fit(layer);
    } catch { fallback(); }
  }
  function changeScene(announce = false, initial = false) {
    // Rapid manual input never leaves a backlog of worlds or delayed fades.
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
    current = {element, scene, attempted:false, pending:false, player:null}; layers.push(current);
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
    if (!current.pending && state.advance(delta)) changeScene();
    const ease = 1-Math.exp(-Math.min(delta, 100)/140);
    point.x += (target.x-point.x)*ease; point.y += (target.y-point.y)*ease;
    if (current.player?.draw(point.x, point.y, state.elapsed/1000)) {
      current.element.classList.add('has-motion'); root.dataset.rendering = 'three';
    }
    if (!raf) raf = requestAnimationFrame(animate);
  }
  function sync() {
    if (disposed) return;
    controls();
    if (state.playing) {
      ensurePlayer();
      if (!raf) raf = requestAnimationFrame(animate);
    } else {
      if (raf) cancelAnimationFrame(raf); raf = 0; lastTime = 0;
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
  return {inspect() { return current?.player?.inspect() ?? null; },dispose() {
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
