// Exercise the actual router, with an injected viewer and a minimal DOM.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createApp} from '../site/app.js';
class Element {
 constructor(id=''){Object.assign(this,{id,dataset:{},attrs:{},listeners:{},children:[],value:'',hidden:false,messages:[]});this.contentWindow={postMessage:(message,origin)=>this.messages.push({message,origin})}}
 append(x){this.children.push(x)} setAttribute(k,v){this.attrs[k]=v}
 replaceChildren(...children){this.children=children} focus(){this.focused=true} scrollIntoView(){this.scrolled=true}
 querySelector(){return this.heading??=new Element()}
 toggleAttribute(k,v){if(v)this.attrs[k]='';else delete this.attrs[k]}
 addEventListener(k,f){this.listeners[k]=f}
}
const pages=['project','features','levels','development','wiki','graphics'].map(id=>new Element(id));
const links=pages.map(p=>{const e=new Element();e.dataset.route=p.id;return e});
const selects=[new Element()];
const elements=new Map(pages.map(p=>[p.id,p]));
for(const id of ['explorer-panel','view-message','level-status','wiki-article','main','skip-content','graphics-status','graphics-status-text','graphics-retry'])elements.set(id,new Element(id));
const supported=Number(readFileSync(new URL('../site/index.html',import.meta.url),'utf8').match(/data-native-campaign-levels="(\d+)"/)[1]);
pages[0].dataset.nativeCampaignLevels=String(supported);
let hash='#project';globalThis.location={get hash(){return hash},set hash(v){hash=v.startsWith('#')?v:'#'+v},origin:'https://example.test'};
globalThis.history={replaceState:(_a,_b,path)=>location.hash=path};
globalThis.document={getElementById:id=>elements.get(id),createElement:()=>new Element(),querySelectorAll:s=>({'.page':pages,'[data-route]':links,'.level-select':selects}[s])};
const events={};globalThis.window={addEventListener:(name,fn)=>events[name]=fn};
const catalog=JSON.parse(readFileSync(new URL('../site/data/catalog.json',import.meta.url)));
let loads=[],active=false,resolveViewer;const viewer={setActive:v=>active=v,load:async(n,e)=>loads.push([n,e.level])};
let resolveWiki,openedWiki=[];
let resolveGraphics,openedGraphics=[],graphicsActive=false;
const app=createApp(catalog,()=>new Promise(resolve=>resolveViewer=resolve),()=>new Promise(resolve=>resolveWiki=resolve),()=>new Promise(resolve=>resolveGraphics=resolve));
assert.equal(selects[0].children.length,16);assert.equal(pages[0].hidden,false);
// A late viewer initialization must not reactivate a hidden page.
location.hash='#atlas/16';const pending=app.render();assert.equal(location.hash,'#levels/16/3d');
location.hash='#features';await app.render();resolveViewer(viewer);await pending;assert.equal(active,false);assert.equal(loads.length,0);
assert.equal(events.message,undefined,'obsolete iframe bridge is removed');
location.hash='#atlas/16';await app.render();assert.deepEqual(loads.at(-1),[15,15]);assert.match(elements.get('level-status').textContent,/Multiplayer/);
selects[0].value='2';selects[0].onchange();await app.render();assert.equal(location.hash,'#levels/3/3d');assert.deepEqual(loads.at(-1),[2,2]);
location.hash='#levels/6/2d';await app.render();assert.equal(location.hash,'#levels/6/3d');assert.deepEqual(loads.at(-1),[5,5]);
location.hash='#explorer/11';await app.render();assert.equal(location.hash,'#levels/11/3d');assert.equal(active,true);assert.deepEqual(loads.at(-1),[10,10]);assert.match(elements.get('level-status').textContent,supported>10?/available in the PC game/:/not yet playable/);
location.hash='#levels/999/3d';await app.render();assert.equal(selects[0].value,10);assert.equal(location.hash,'#levels/11/3d');
location.hash='#development';await app.render();assert.equal(pages[3].hidden,false);assert.equal(active,false);
assert.equal(document.title,'Download & Help — Serious Sam Advance');
location.hash='#wiki/weapon-pistol';const pendingWiki=app.render();location.hash='#project';await app.render();resolveWiki({open:id=>openedWiki.push(id)});await pendingWiki;assert.equal(openedWiki.length,0);
location.hash='#wiki/weapon-pistol';await app.render();assert.equal(pages[4].hidden,false);assert.equal(pages[0].hidden,true);assert.equal(openedWiki.at(-1),'weapon-pistol');assert.equal(active,false);
location.hash='#wiki';await app.render();assert.equal(openedWiki.at(-1),'field-guide');assert.equal(links[4].attrs['aria-current'],'page');
assert.equal(pages[4].heading.focused,true,'route change moves focus into the new page');
location.hash='#graphics/actor-063-001';const pendingGraphics=app.render();location.hash='#project';await app.render();
resolveGraphics({open:(id,options)=>openedGraphics.push({id,options}),setActive:active=>graphicsActive=active});await pendingGraphics;assert.equal(openedGraphics.length,0);
location.hash='#graphics/actor-063-001';await app.render();assert.equal(pages[5].hidden,false);assert.equal(active,false);
assert.equal(openedGraphics.at(-1).id,'actor-063-001');assert(openedGraphics.at(-1).options.focus);
location.hash='#graphics/actor-063-001/rome';const paletteRender=app.render();assert(elements.get('graphics-status').hidden,'loaded gallery selections must not flash a loading message and shift the page');await paletteRender;assert.equal(openedGraphics.at(-1).options.palette,1);
assert.equal(openedGraphics.at(-1).options.focus,false,'palette links retain selection focus');
assert.equal(links[5].attrs['aria-current'],'page');assert(elements.get('graphics-status').hidden);
location.hash='#graphics';await app.render();assert.equal(openedGraphics.at(-1).id,'');
location.hash='#wiki';await app.render();
assert.equal(graphicsActive,false,'leaving the gallery cancels pending search work');
let prevented=false;elements.get('skip-content').onclick({preventDefault:()=>prevented=true});assert(prevented);assert.equal(location.hash,'#wiki');assert.equal(elements.get('main').focused,true,'skip must not route back home');
const missing=createApp([],()=>Promise.reject(Error('must not load viewer without catalog')),async()=>({open:id=>openedWiki.push(id)}));
await missing.catalogFailed();location.hash='#features';await missing.render();assert.equal(pages[1].hidden,false);
location.hash='#wiki/weapon-pistol';await missing.render();assert.equal(openedWiki.at(-1),'weapon-pistol');
location.hash='#levels/8/3d';await missing.render();assert.match(elements.get('view-message').textContent,/could not load/);assert.equal(selects[0].disabled,true);
location.hash='#levels/8/2d';await missing.render();assert.equal(location.hash,'#levels/8/3d');assert.match(elements.get('view-message').textContent,/could not load/);
assert.throws(()=>missing.setCatalog([]),/Invalid level catalog/);await missing.setCatalog(catalog);assert.equal(selects[0].disabled,false);assert.equal(selects[0].children.length,16);
location.hash=`#levels/${supported}/2d`;await missing.render();assert.match(elements.get('level-status').textContent,/available in the PC game/);
location.hash=`#levels/${supported+1}/2d`;await missing.render();assert.match(elements.get('level-status').textContent,supported<12?/not yet playable/:/Multiplayer map.*playable in Beta 2 deathmatch/);
let graphicsAttempts=0;
const recovery=createApp(catalog,async()=>viewer,async()=>({open(){}}),async()=>{
 if(++graphicsAttempts===1)throw Error('offline');return {open:id=>openedGraphics.push({id})};
});
location.hash='#graphics/sprite-000';await recovery.render();assert.equal(elements.get('graphics-retry').hidden,false);
assert.match(elements.get('graphics-status-text').textContent,/try again/);
await elements.get('graphics-retry').onclick();assert.equal(graphicsAttempts,2);assert(elements.get('graphics-status').hidden);
assert.equal(openedGraphics.at(-1).id,'sprite-000');
console.log(JSON.stringify({status:'PASS',level_options:16,checks:'3D-only maps, legacy 2D links redirect to 3D, selection, async guards, no iframe bridge, route focus, skip link, catalog failure/recovery, homepage support boundary'}));
