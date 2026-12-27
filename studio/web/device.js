import {pack,unpack,check} from './serial.js';

// Millimetres, front view. Plug a representative carrier into the actual CPL origin of J3.
export const carrier={cx:100,cy:107,w:35.4,h:33.5,pitch:2.54,headerY:2,activeW:29.42,activeH:14.70,activeY:7.35};
const pins=[
  ['oled','1.3″ OLED',carrier.cx,carrier.cy-carrier.headerY+carrier.h/2,carrier.w,carrier.h],['receiver','IR receiver',87.2,85.3,7,7],['ir','IR transmitter',113,85.3,7,7],
  ['up','UP',129,115,6.2,6.2],['down','DOWN',129,128,6.2,6.2],['back','BACK',123,121.5,6.2,6.2],['ok','OK',135,121.5,6.2,6.2],
  ['led1','Left RGB LED',82.3,143,6,6],['led2','Middle RGB LED',100,143,6,6],['led3','Right RGB LED',117.7,143,6,6],
  ['uart','UART pads',146,89.31,5,12],['strap','Lanyard holes',67.5,64.75,8,8],['strap','Lanyard holes',132.5,64.75,8,8]
];
const reverse=[
  ['cpu','ESP32-S3',100,138.68,18,25.5],['switch','Power switch',146.468,100.59,6,10],
  ['usb','USB-C',55.397,95,10,11],['qwiic','Qwiic',141.6,77.78,9,7],['battery','Battery connector',62,80.475,11,8],
  ['pack','Battery area',100,88,56,30],['charge','Charger',72,112,6,6],['gauge','Fuel gauge',65.2,87.6,6,6],['regulator','3.3 V regulator',86.54,123.4,7,9],
  ['reset','RESET',82.5,137.2,7,7],['boot','BOOT',114.55,129.9,7,7],['indicator','Charge indicator',77.5,107.6,5,5],
  ['pads','Test pads',72.75,124.2,10,5],['esd','USB protection',61.7,95,3.5,5]
];
export const parts=[...new Map([...pins,...reverse].map(([key,title])=>[key,title]))];
export const onBack=key=>reverse.some(([part])=>part===key);
const names=['up','down','back','ok'];
const keys=['ArrowUp','ArrowDown','Escape','Enter','w','s','a','d'];
export function draw(canvas,bytes,contrast=200) {
  const ctx=canvas.getContext('2d');
  const picture=ctx.createImageData(128,64);
  const d=picture.data;
  const level=0.58+0.42*contrast/255;
  for(let y=0;y<64;y++) {
    for(let x=0;x<128;x++) {
      const offset=(x+y*128)*4;
      const bit=bytes && (bytes[x+128*(y>>3)] & (1<<(y&7)));
      d[offset]=bit ? 220*level : 5;
      d[offset+1]=bit ? 249*level : 13;
      d[offset+2]=bit ? 255*level : 18;
      d[offset+3]=255;
    }
  }
  ctx.putImageData(picture,0,0);
}
const wasi={fd_write:()=>8,fd_close:()=>8,fd_seek:()=>8,poll_oneoff:()=>52};
export async function core(module) {
  const instance=await WebAssembly.instantiate(module,{wasi_snapshot_preview1:wasi});
  const m=instance.exports;
  m._initialize();
  m.start(0,1,0);
  m.start(1,1,0);
  const read=(ptr,n)=>new Uint8Array(m.memory.buffer,ptr,n).slice();
  function preview(bytes,i=0) {
    check(bytes.length<=12316);
    new Uint8Array(m.memory.buffer,m.buf(i),bytes.length).set(bytes);
    check(m.preview(i,bytes.length),'Firmware rejected the preview.');
  }
  return {m,read,preview,profile:(i=0)=>unpack(read(m.profile(i),512)),frame:i=>read(m.frame(i),1024)};
}
export async function simulator(onPart) {
  const resp=await fetch('badge.wasm');
  check(resp.ok,'Cannot load the simulator. Reload while online.');
  const module=await WebAssembly.compile(await resp.arrayBuffer());
  const engine=await core(module);
  const {m}=engine;
  let ms=0, prev=performance.now(), painted=-100, paired=false, paused=false, views=[];
  const states=[0,0], on=[true,true], held=new Map();
  const resetKey=i=>{states[i]=0; for (const [k,t] of held) if (k.startsWith(i+':')) { clearTimeout(t.timeout); held.delete(k); }};
  function tick() { m.tick(ms,states[0],states[1],paired?1:0); }
  function key(i,code,press) {
    if (!on[i] || paused || code<0 || code>3) return;
    const k=i+':'+code;
    clearTimeout(held.get(k)?.timeout);
    if (press) {
      states[i]|=1<<code;
      held.set(k,{start:performance.now()});
      tick();
    } else {
      const pressed=held.get(k);
      if (!pressed || pressed.timeout) return;
      const wait=72-(performance.now()-pressed.start);
      const up=()=>{ states[i]&=~(1<<code); held.delete(k); tick(); };
      if (wait>0) held.set(k,{timeout:setTimeout(up,wait)});
      else up();
    }
  }
  function restart(i,erase=false) {
    resetKey(i);
    on[i]=true;
    m.start(i,erase,ms);
    views.find(v=>v.i===i)?.mount();
  }
  function power(i) {
    if (!on[i]) return restart(i);
    resetKey(i);
    on[i]=false;
    m.power(i);
    views.find(v=>v.i===i)?.mount();
  }
  function wire(node,i,code) {
    node.addEventListener('pointerdown',e=>{
      if (e.button!==0) return;
      node.setPointerCapture(e.pointerId);
      key(i,code,true);
    });
    node.addEventListener('lostpointercapture',()=>key(i,code,false));
    node.addEventListener('click',e=>{
      if (!e.detail) { key(i,code,true); key(i,code,false); }
    });
    node.oncontextmenu=e=>e.preventDefault();
  }
  function keyboard(e) {
    if (e.ctrlKey || e.altKey || e.metaKey || e.defaultPrevented || e.repeat || document.querySelector('dialog[open]') ||
        e.target.closest?.('input,select,textarea,[contenteditable],summary') ||
        (e.key==='Enter' && e.target.closest?.('a,button'))) return;
    const k=keys.indexOf(e.key);
    const i=k>=4 ? 1 : 0;
    if (k<0 || !views.some(v=>v.i===i && !v.explore && v.active)) return;
    e.preventDefault();
    key(i,k%4,e.type==='keydown');
  }
  window.addEventListener('keydown',keyboard);
  window.addEventListener('keyup',keyboard);
  const releaseAll=()=>{ resetKey(0); resetKey(1); };
  window.addEventListener('blur',releaseAll);
  document.addEventListener('visibilitychange',()=>{
    if(document.hidden) releaseAll();
    prev=performance.now();
  });
  function render(v) {
    const i=v.i;
    const pixels=on[i] ? engine.frame(i) : null;
    const light=new Uint32Array(m.memory.buffer,m.lights(i),3);
    const contrast=m.info(i,4);
    for (const cv of v.node.querySelectorAll('.oled:not([hidden])')) draw(cv,pixels,contrast);
    for (const el of v.node.querySelectorAll('.pixel')) {
      const c=light[Number(el.dataset.index)];
      const rgb=[16,8,0].map(shift=>Math.min(255,Math.round(255*Math.sqrt(((c>>shift)&255)/78))));
      el.style.backgroundColor=on[i] && c ? `rgb(${rgb.join(',')})` : '';
    }
    for (const b of v.node.querySelectorAll('[data-key]')) b.classList.toggle('held',Boolean(states[i]&(1<<b.dataset.key)));
    const live=v.node.querySelector('.live-page');
    const page=m.info(i,0);
    const chapter=['Starting','Home','Main menu','Meet people','Swap cards','Contacts','Profile','Delete','Export','Nearby','Messages','Event','Awards','QR','Challenges','Challenge','Games','Playing','Tools','Link','IR','I2C','UART','Trace','Clock','Codec','Health','Settings','Handle','Reset','Confirm','About','Self-test','Beacon','Asleep','Applications'];
    const text=on[i] ? chapter[page] : 'Off';
    if (live && live.textContent!==text) live.textContent=text;
  }
  function stage(node,{i=0,back=false,explore=false,active=true,highlight='',zoom=false}={}) {
    const v={node,i,explore,active,mount};
    function mount() {
      node.className='viewer';
      node.classList.toggle('editor-preview',!active && !explore);
      const spots=back?reverse:pins;
      const controls=explore ? '' : `<div class="stage-controls">${names.map((k,n)=>`<button data-key="${n}">${k.toUpperCase()}</button>`).join('')}</div>`;
      node.innerHTML=`<div class="stage"><div class="split"><strong>${explore?'Hardware':paired?'Simulator '+(i?'B':'A'):'Simulator'} · <span class="thin live-page" aria-live="polite"></span></strong>
        <div class="line">${explore?'':`<button class="quiet power">${on[i]?'Power off':'Power on'}</button>`}<button class="quiet flip">Flip to ${back?'front':'back'} ↻</button></div></div>
        <div class="device ${explore?'explore':''}"><img draggable="false" src="${back?'back':'front'}.webp" alt="SentCTF lion badge, ${back?'rear assembly':'front assembly'}">
        ${spots.map(([k,title,x,y,w,h])=>{
          const key=names.indexOf(k);
          const selected=k===highlight || (highlight==='leds' && k.startsWith('led'));
          return `<button type="button" data-part="${k}" class="hot${selected?' chosen':''}" ${key>=0 && !explore?`data-key="${key}"`:''} title="${title}" aria-label="${title}" style="left:${back?150-x:x-50}%;top:${(y-50)/1.05}%;width:${w}%;height:${h/1.05}%">
            ${k==='oled'?`<canvas class="oled" aria-label="128 by 64 OLED" width="128" height="64" style="left:${50-50*carrier.activeW/carrier.w}%;top:${100*carrier.activeY/carrier.h}%;width:${100*carrier.activeW/carrier.w}%;height:${100*carrier.activeH/carrier.h}%"></canvas>`:k.startsWith('led')?`<span class="pixel" data-index="${Number(k.at(-1))-1}"></span>`:''}</button>`;
        }).join('')}</div>${controls}</div>
        <figcaption>${explore?'Select a component to inspect it.':`<span>${i?'W / S / A / D':'↑ / ↓ / Esc / Enter'} · Hold BACK for home</span><button class="quiet enlarge">${zoom?'Hide':'Enlarge'} OLED</button>`}</figcaption>
        <canvas class="zoom oled" aria-label="Enlarged simulator screen" width="128" height="64" ${zoom?'':'hidden'}></canvas>`;
      node.querySelector('.flip').onclick=()=>{back=!back; mount();};
      if (!explore) {
        node.querySelector('.power').onclick=()=>power(i);
        node.querySelector('.enlarge').onclick=e=>{
          zoom=!zoom;
          node.querySelector('.zoom').hidden=!zoom;
          e.target.textContent=zoom?'Hide OLED':'Enlarge OLED';
        };
      }
      for(const btn of node.querySelectorAll('[data-key]')) wire(btn,i,Number(btn.dataset.key));
      for(const btn of node.querySelectorAll('.hot:not([data-key])')) btn.onclick=()=>{
        const k=btn.dataset.part;
        if (!explore && k==='switch') power(i);
        else if (!explore && k==='reset') restart(i);
        else onPart(k,explore);
      };
      render(v);
    }
    views.push(v);
    mount();
    return v;
  }
  function loop(time) {
    const dt=Math.min(200,time-prev);
    prev=time;
    if (!paused && views.length && !document.hidden) {
      ms+=Math.max(0,dt);
      tick();
      if (ms-painted>=33) { views.forEach(render); painted=ms; }
    }
    requestAnimationFrame(loop);
  }
  requestAnimationFrame(loop);
  return {...engine,module,stage,restart,power,key,
    pause:value=>{paused=value; resetKey(0); resetKey(1);},
    detach:()=>{views=[];paired=false;paused=false;resetKey(0);resetKey(1);},
    pair:value=>{paired=value;},
    apply:(p,i=0)=>{if (!on[i]) restart(i); engine.preview(pack(p),i);},
    home:(i=0)=>m.button(i,4),
    advance:seconds=>{ms+=1000*seconds;tick();views.forEach(render);}
  };
}
