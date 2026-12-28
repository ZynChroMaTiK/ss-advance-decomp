import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createGraphicsView,filterGraphics,imageFor,uniqueGraphics,graphicsUrl,createGraphics,resolutionDescription} from '../site/graphics.js';
const data=JSON.parse(readFileSync(new URL('../site/data/graphics.json',import.meta.url)));
const html=readFileSync(new URL('../site/index.html',import.meta.url),'utf8');
class Element {
 constructor(tag='div'){Object.assign(this,{tag,children:[],attrs:{},dataset:{},style:{},value:'',hidden:false,textContent:''})}
 append(...nodes){this.children.push(...nodes)} replaceChildren(...nodes){this.children=nodes}
 setAttribute(k,v){this.attrs[k]=v} focus(options){this.focused=true;this.focusOptions=options} scrollIntoView(){this.scrolled=true}
}
const elements=new Map([...html.matchAll(/id="(graphics[^"]*)"/g)].map(m=>[m[1],new Element()]));
const $=id=>{assert(elements.has(id),`Missing markup: ${id}`);return elements.get(id)};
$('graphics-zoom').value='fit';
const doc={getElementById:$,createElement:tag=>new Element(tag)};
let links=[];
const gallery=createGraphicsView(data,doc,hash=>links.push(hash));
const wait=ms=>new Promise(resolve=>setTimeout(resolve,ms));
async function settleSearch() {
 for(let attempt=0;$('graphics-grid').attrs['aria-busy']==='true'&&attempt<100;++attempt)await wait(5);
 assert.notEqual($('graphics-grid').attrs['aria-busy'],'true','search finishes');
}
const follow=hash=>{const parts=hash.slice(1).split('/');gallery.open(parts[1]||'',{palette:parts[2]==='rome'?1:0})};
gallery.open();
for(const id of ['graphics-group','graphics-view','graphics-back-group','graphics-collection','graphics-detail-category','graphics-back-pictures','graphics-next-page','graphics-previous-page','graphics-page'])assert(!elements.has(id),'group labels, back button and pagination are removed');
assert(html.includes('<label>Category<select id="graphics-category">'));
assert.equal($('graphics-category').children[0].textContent,'All');
assert.match($('graphics-count').textContent,/pictures$/);
for(const query of ['colt','dual colts','shotgun'])assert(filterGraphics(data.entries,query,'weapons').length>0,query);
assert.equal($('graphics-controls').hidden,false);
assert.equal($('graphics-grid').children.length,uniqueGraphics(data.entries).length,'all pictures are in one continuous list');
const initialCards=$('graphics-grid').children;
const singleCard=$('graphics-grid').children[0];singleCard.onclick();follow(links.at(-1));
assert.equal($('graphics-detail').hidden,false,'a picture opens directly');
assert.equal($('graphics-grid').children,initialCards,'selection does not rebuild thumbnails or disturb the scroll anchor');
assert(!$('graphics-detail').scrolled,'selection must not scroll the document');
$('graphics-category').value='weapons';$('graphics-category').onchange();
const weaponPictures=uniqueGraphics(filterGraphics(data.entries,'','weapons'));
for(const [index,card] of $('graphics-grid').children.entries()){
 card.onclick();follow(links.at(-1));
 assert.equal($('graphics-preview').src,imageFor(weaponPictures[index]).path,'each weapon card opens its picture directly');
}
for(const category of data.usageSections){
 $('graphics-category').value=category.id;$('graphics-category').onchange();
 const pictures=uniqueGraphics(filterGraphics(data.entries,'',category.id));
 assert.equal($('graphics-grid').children.length,pictures.length);
 for(const card of $('graphics-grid').children)assert.match(card.children[2].textContent,/^\d+ × \d+$/,'cards show dimensions without group labels');
 for(const [index,card] of $('graphics-grid').children.entries()){
  const chips=card.children.find(child=>child.className==='graphics-chips')?.children || [];
  assert.equal(chips.some(child=>child.className==='graphics-unused'),pictures[index].unused,'only unused artwork receives a chip');
  const images=pictures[index].images;
  assert.equal(chips.some(child=>child.className==='graphics-palette-variant'),images.length>1&&images[0].path!==images[1].path,'only visibly different palettes receive a chip');
  for(const [field,css] of [['resolutionLabel','graphics-resolution'],['brightnessLabel','graphics-brightness']]){
   assert.equal(chips.find(child=>child.className===css)?.textContent,pictures[index][field]);
  }
 }
}
const actor=data.entries.find(e=>e.category==='actors'&&e.images[0].path!==e.images[1].path);
gallery.open(actor.id,{focus:true});
assert.equal($('graphics-palette-variant').hidden,false);
assert.equal($('graphics-palette-note').hidden,false);
assert.equal($('graphics-category').value,actor.uses[0].section);assert($('graphics-title').focused);
assert(!$('graphics-detail').scrolled);assert.equal($('graphics-title').focusOptions.preventScroll,true);assert.equal($('graphics-preview').src,actor.images[0].path);
$('graphics-palette').value='1';$('graphics-palette').onchange();
assert.equal(links.at(-1),graphicsUrl(actor.id,1),'palette persists in the URL');
follow(links.at(-1));
assert.equal($('graphics-preview').src,actor.images[1].path);
assert.equal($('graphics-palette-variant').hidden,false,'palette chip remains visible in Rome colours');
assert.equal($('graphics-download').href,actor.images[1].path);
assert.equal($('graphics-original').href,actor.images[1].path);
assert.equal($('graphics-download').download,actor.images[1].source.replaceAll('/','-'));
$('graphics-zoom').value='4';$('graphics-zoom').onchange();
assert.equal($('graphics-preview').style.width,`${actor.images[1].width*4}px`);
$('graphics-background').value='light';$('graphics-background').onchange();
assert.equal($('graphics-preview-area').dataset.background,'light');
$('graphics-next-image').onclick();assert(links.at(-1).startsWith('#graphics/actor-'));
follow(links.at(-1));
$('graphics-previous-image').onclick();assert.equal(links.at(-1),graphicsUrl(actor.id,1));
$('graphics-category').value='world';$('graphics-category').onchange();
assert($('graphics-detail').hidden,'changing categories clears an excluded preview');
assert($('graphics-palette-label').hidden,'palette control is hidden when it cannot change the pictures');
assert.equal(links.at(-1),graphicsUrl('',1),'excluded selection is removed from URL');
$('graphics-search').value='no-such-graphic-ever';$('graphics-search').oninput();
await settleSearch();
assert.equal($('graphics-grid').children.length,0);
assert($('graphics-next-image').disabled);assert.match($('graphics-count').textContent,/No pictures/);
$('graphics-clear').onclick();assert.equal($('graphics-category').value,'all');assert($('graphics-search').focused);
assert.equal($('graphics-grid').children[0],singleCard,'clearing filters reuses the original thumbnail');

// Rapid typing only commits the final query. Clearing, changing category and
// opening a direct link must not be undone by an earlier scheduled search.
for(const query of ['k','kami','shotgun']) {
 $('graphics-search').value=query;$('graphics-search').oninput();
}
await settleSearch();
assert.equal($('graphics-grid').children.length,uniqueGraphics(filterGraphics(data.entries,'shotgun')).length);
$('graphics-search').value='not-in-the-catalog';$('graphics-search').oninput();
$('graphics-clear').onclick();await wait(75);
assert.equal($('graphics-grid').children.length,uniqueGraphics(data.entries,1).length,'Clear cancels queued searches');
$('graphics-search').value='colt';$('graphics-search').oninput();
$('graphics-category').value='weapons';$('graphics-category').onchange();await wait(75);
assert.equal($('graphics-grid').children.length,uniqueGraphics(filterGraphics(data.entries,'colt','weapons'),1).length);
$('graphics-search').value='not-in-the-catalog';$('graphics-search').oninput();
gallery.open(actor.id);await wait(75);
assert.equal($('graphics-preview').src,actor.images[0].path,'a direct link cancels stale filtering');
assert(!$('graphics-detail').hidden);
$('graphics-clear').onclick();
const beforeComposition=$('graphics-grid').children;
$('graphics-search').oncompositionstart();
$('graphics-search').value='shotgun';$('graphics-search').oninput({isComposing:true});await wait(75);
assert.equal($('graphics-grid').children,beforeComposition,'IME composition does not filter partial text');
$('graphics-search').oncompositionend();await settleSearch();
assert.equal($('graphics-grid').children.length,uniqueGraphics(filterGraphics(data.entries,'shotgun')).length);
$('graphics-clear').onclick();
assert.equal($('graphics-grid').children[0],singleCard,'typing and composition keep cached thumbnails');
$('graphics-search').value='shotgun';$('graphics-search').oninput();
gallery.setActive(false);doc.title='Features';await wait(75);
assert.equal(doc.title,'Features','pending search cannot replace the title after leaving the gallery');
gallery.setActive(true);gallery.open();
assert.equal($('graphics-grid').children.length,uniqueGraphics(filterGraphics(data.entries,'shotgun')).length,'returning to the gallery applies the latest input');
$('graphics-clear').onclick();
gallery.open(actor.id);
const actorButton=$('graphics-grid').children.find(b=>b.attrs['aria-pressed']==='true');
actorButton.onclick();follow(links.at(-1));
assert.equal($('graphics-grid').children.find(b=>b.attrs['aria-pressed']==='true'),actorButton);
assert(!$('graphics-detail').scrolled && !actorButton.scrolled,'selection never requests scrolling');
const last=uniqueGraphics(data.entries).at(-1);gallery.open(last.id);
assert($('graphics-next-image').disabled);
assert.equal($('graphics-grid').children.length,uniqueGraphics(data.entries).length);
assert.equal(imageFor(last,1),last.images[0]);
$('graphics-grid').children.at(-1).onclick();assert.equal(links.at(-1),`#graphics/${last.id}`);
gallery.open('does-not-exist');assert.equal($('graphics-not-found').hidden,false);assert($('graphics-detail').hidden);
gallery.open();assert($('graphics-not-found').hidden);
for(const palette of [0,1]) {
 const unique=uniqueGraphics(data.entries,palette);
 const paths=unique.map(e=>imageFor(e,palette).path);
 assert.equal(new Set(paths).size,paths.length,'one thumbnail per visible image');
 assert.deepEqual(new Set(paths),new Set(data.entries.map(e=>imageFor(e,palette).path)),'all different images remain reachable');
}
const duplicate={id:'test-duplicate',images:data.entries[0].images};
assert.deepEqual(uniqueGraphics([data.entries[0],duplicate],0,duplicate),[duplicate],'keep a directly linked picture selected when its pixels are shared');
const alias='actor-033-001';gallery.open(alias,{palette:1});
const canonical=data.entries.find(e=>e.id===data.aliases[alias]);
assert(canonical && canonical.collection==='pickup-01','the old shotgun-table link now identifies the pistol it actually shows');
assert.equal($('graphics-preview').src,imageFor(canonical,1).path);
assert.equal($('graphics-not-found').hidden,true,'old duplicate links resolve');
assert.match($('graphics-usage').textContent,/Pistol/,'preview explains actual game usage');
const soldier=data.entries.find(e=>e.uses.some(u=>u.title==='Methug soldier · Attacking')&&e.uses.some(u=>u.title==='Methug soldier · Taking damage'));
assert(soldier,'shared poses retain both confirmed uses');
$('graphics-category').value='enemies';$('graphics-category').onchange();
gallery.open(soldier.id);
assert.match($('graphics-usage').textContent,/Attacking/);
assert.match($('graphics-usage').textContent,/Taking damage/);
assert.equal($('graphics-grid').children.filter(b=>b.children[0].children[0].src===imageFor(soldier).path).length,1,'shared poses appear once');
for(const action of ['attacking','taking damage'])assert(filterGraphics(data.entries,`Methug soldier ${action}`,'enemies').includes(soldier),'usage remains searchable');
const texture=data.entries.find(e=>e.category==='textures');
assert(filterGraphics(data.entries,texture.title.toUpperCase(),texture.uses[0].section).some(e=>e.id===texture.id));
for(const setting of ['Egypt','Rome']){
 const section='textures-'+setting.toLowerCase();
 assert.equal($('graphics-category').children.find(o=>o.value===section).textContent,`Textures · ${setting}`);
 const textures=filterGraphics(data.entries,'',section);
 assert(textures.length>0 && textures.every(e=>e.category==='textures'));
 $('graphics-category').value=section;$('graphics-category').onchange();
 $('graphics-grid').children[0].onclick();follow(links.at(-1));
 assert.match($('graphics-usage').textContent,new RegExp(`${setting} textures`));
 assert(!/ · (Walls|Doors)/.test($('graphics-usage').textContent));
}
assert.equal(filterGraphics(data.entries,'<script>not markup</script>').length,0);
assert(!data.usageSections.some(s=>s.id==='unconfirmed'));
const oldHud=filterGraphics(data.entries,'','old-hud');
assert(oldHud.length>0 && oldHud.every(e=>e.unused));
assert.deepEqual(filterGraphics(data.entries,'unused'),data.entries.filter(e=>e.unused));
assert.deepEqual(filterGraphics(data.entries,'palette variants'),data.entries.filter(e=>e.images.length>1&&e.images[0].path!==e.images[1].path));
assert.deepEqual(filterGraphics(data.entries,'brightness variants'),data.entries.filter(e=>e.brightnessLabel));
for(const category of ['textures-egypt','textures-rome']){
 const light=filterGraphics(data.entries,'light variant',category)[0];assert(light);
 gallery.open(light.id);
 assert.equal($('graphics-brightness').textContent,'Light variant');
 assert.equal($('graphics-resolution').textContent,'Full resolution');
 assert(!$('graphics-brightness').hidden && !$('graphics-brightness-note').hidden && !$('graphics-resolution').hidden);
 const variants=$('graphics-brightness-note').children.filter(child=>child.tag==='a');
 assert.equal(variants.length,light.brightnessVariants.length);
 variants.at(-1).onclick({preventDefault(){}});follow(links.at(-1));
 assert.equal($('graphics-brightness').textContent,'Dark variant','related texture link opens the darker version');
 assert.equal($('graphics-resolution').textContent,'Full resolution','brightness links preserve resolution');
}
const halfPickup=data.entries.find(e=>e.id==='actor-032-029');gallery.open(halfPickup.id);
assert.equal($('graphics-title').textContent,'Pistol pickup');
assert.equal($('graphics-resolution').textContent,'Half resolution');
assert(!$('graphics-resolution').hidden && $('graphics-brightness').hidden && $('graphics-brightness-note').hidden);
assert(filterGraphics(data.entries,'half resolution','pickups').includes(halfPickup));
for(const id of ['actor-015-001','actor-090-001','actor-092-002','actor-095-001','actor-131-001']){
 const projectile=data.entries.find(e=>e.id===id);assert(projectile);
 gallery.open(id);
 assert.equal($('graphics-resolution').textContent,'Single resolution');
 assert.match($('graphics-resolution-note').textContent,/One stored resolution/);
 assert(!$('graphics-resolution-note').hidden);
 assert.equal(resolutionDescription(projectile),$('graphics-resolution').title);
}
gallery.open('actor-096-004');
assert.equal($('graphics-resolution').textContent,'Half resolution');
assert.match($('graphics-resolution-note').textContent,/Mip level 1 · 50% scale.*2 stored sizes/);
gallery.open('actor-015-006');
assert($('graphics-resolution').hidden && $('graphics-resolution-note').hidden,'unselected stored rocket pictures do not invent mip levels');
const samePalette=data.entries.find(e=>e.images.length>1&&e.images[0].path===e.images[1].path);
assert(samePalette,'catalog includes sprites that look identical in both palettes');
gallery.open(samePalette.id);
assert($('graphics-palette-variant').hidden && $('graphics-palette-note').hidden,'identical palettes clear the chip and explanation');
gallery.open(oldHud[0].id);
assert($('graphics-resolution').hidden && $('graphics-brightness').hidden && $('graphics-brightness-note').hidden,'ordinary artwork clears resolution and brightness tags');
assert($('graphics-resolution-note').hidden,'screen artwork has no distance mip description');
assert($('graphics-palette-variant').hidden && $('graphics-palette-note').hidden,'single-image artwork has no palette chip');
assert.equal($('graphics-unused').hidden,false);
assert.equal($('graphics-unused-note').textContent,oldHud[0].unusedReason);
assert.match($('graphics-usage').textContent,/^Artwork:/);
gallery.open('sprite-293');
assert($('graphics-unused').hidden && $('graphics-unused-note').hidden,'active artwork clears the unused explanation');
assert(html.indexOf('<aside class="graphics-inspector"')<html.indexOf('<div class="graphics-browse"'),'mobile visual order matches reading order');
assert(!html.includes('data-route="wiki"'),'NETRICSA navigation stays removed');
assert(html.includes('European')&&html.includes('enable in Options → Extras'));
assert(html.includes('secret-sources.html')&&html.includes('/issues/new'));
globalThis.fetch=async()=>({ok:false});await assert.rejects(createGraphics,/unavailable/);
console.log(JSON.stringify({status:'PASS',checks:'continuous browsing without pagination, stable thumbnail nodes, selection without scrolling, category filters, unused chips, palette variants, old links, original downloads, zoom, retry'}));
