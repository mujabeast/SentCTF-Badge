import {draw} from './device.js';
import {picture,readPicture,pack,check} from './serial.js';
const W=128,H=64;
const frame=(bytes=new Uint8Array(1024),ms=350)=>({bytes,ms});
function pixel(buf,x,y,value) {
  if(x<0 || y<0 || x>=W || y>=H) return false;
  const off=x+W*(y>>3), bit=1<<(y&7);
  if (value===undefined) return !!(buf[off]&bit);
  if (value) buf[off]|=bit;
  else buf[off]&=~bit;
}
function stroke(buf,x,y,a,b,value) {
  const steps=Math.max(Math.abs(x-a),Math.abs(y-b),1);
  for(let i=0;i<=steps;i++) pixel(buf,Math.round(x+(a-x)*i/steps),Math.round(y+(b-y)*i/steps),value);
}
function flood(data,x,y) {
  const value=pixel(data,x,y), queue=[x+y*W];
  while (queue.length) {
    const p=queue.pop(), x=p%W,y=p>>7;
    if (pixel(data,x,y)!==value) continue;
    pixel(data,x,y,!value);
    if(x) queue.push(p-1);
    if(x<W-1) queue.push(p+1);
    if(y) queue.push(p-W);
    if(y<H-1) queue.push(p+W);
  }
}
const bayer=[0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5];
const dots=[12,5,6,13,4,0,1,7,11,3,2,8,15,10,9,14];
const floyd=[[1,0,7],[-1,1,3],[0,1,5],[1,1,1]];
const atkinson=[[1,0,2],[2,0,2],[-1,1,2],[0,1,2],[1,1,2],[0,2,2]];
export function dither(rgba,opt) {
  const pixels=new Float32Array(W*H), out=new Uint8Array(1024);
  for(let n=0;n<pixels.length;n++) {
    const j=4*n;
    const gray=(rgba[j]*0.2126+rgba[j+1]*0.7152+rgba[j+2]*0.0722)*rgba[j+3]/255;
    pixels[n]=Math.max(0,Math.min(255,(gray-128)*opt.contrast/100+128+opt.brightness));
  }
  const pattern=opt.mode==='Bayer'?bayer:opt.mode==='Ordered'?dots:null;
  const kernel=opt.mode==='Atkinson'?atkinson:opt.mode==='Floyd-Steinberg'?floyd:null;
  for(let y=0;y<H;y++) for(let x=0;x<W;x++) {
    const idx=x+y*W;
    const limit=opt.threshold+(pattern?(pattern[(y%4)*4+x%4]-7.5)*14:0);
    const white=pixels[idx]>=limit;
    pixel(out,x,y,white!==opt.invert);
    if (kernel) {
      const error=(pixels[idx]-(white?255:0))/16;
      for(const [dx,dy,mult] of kernel) {
        if(x+dx>=0 && x+dx<W && y+dy<H) pixels[idx+dy*W+dx]+=error*mult;
      }
    }
  }
  return out;
}
export function sourceCode(frames,loop) {
  const rows=frames.map(({bytes})=>Array.from({length:64},(_,i)=>'    '+Array.from(bytes.slice(i*16,i*16+16),v=>'0x'+v.toString(16).padStart(2,'0')).join(', ')).join(',\n'));
  return `#pragma once\n#include <stdint.h>\n// OLED page bytes, bit zero at the top.\nstatic const bool artLoop = ${loop};\nstatic const uint16_t artDelay[] = {${frames.map(f=>f.ms).join(', ')}};\nstatic const uint8_t artFrames[][1024] = {\n  {\n${rows.join('\n  },\n  {\n')}\n  }\n};\n`;
}
async function decodeFile(file) {
  check(file.size<=8388608,'Use a file smaller than 8 MiB.');
  if (/\.(bin|oled)$/i.test(file.name)) {
    const bytes=new Uint8Array(await file.arrayBuffer());
    return bytes.length===1024 ? {frames:[frame(bytes)],loop:true} : readPicture(bytes);
  }
  const type=file.type;
  check(['image/gif','image/webp','image/png','image/jpeg'].includes(type),'Open a PNG, JPEG, WebP, GIF, OLED animation or 1024-byte bitmap.');
  const list=[];
  function capture(image,ms) {
    const w=image.displayWidth||image.width,h=image.displayHeight||image.height;
    check(w>0 && h>0 && w*h<=16000000 && w<=8192 && h<=8192,'Use a smaller image, up to 16 megapixels.');
    const scale=Math.min(1,1024/Math.max(w,h));
    const canvas=document.createElement('canvas');
    canvas.width=Math.max(1,Math.round(w*scale));
    canvas.height=Math.max(1,Math.round(h*scale));
    canvas.getContext('2d').drawImage(image,0,0,canvas.width,canvas.height);
    list.push({canvas,ms:Math.min(10000,Math.max(100,Math.round(ms||350)))});
  }
  if(type==='image/gif' && 'ImageDecoder' in globalThis && await ImageDecoder.isTypeSupported(type)) {
    const data=await file.arrayBuffer();
    const dim=new DataView(data);
    check(dim.getUint16(6,true)*dim.getUint16(8,true)<=4000000,'Reduce GIF dimensions to 4 megapixels or less.');
    const decoder=new ImageDecoder({data,type,preferAnimation:true});
    try {
      await decoder.tracks.ready;
      const count=decoder.tracks.selectedTrack.frameCount;
      check(count>=1 && count<=12,'Choose a GIF with 1 to 12 frames.');
      for(let i=0;i<count;i++) {
        const {image}=await decoder.decode({frameIndex:i});
        try { capture(image,image.duration/1000); } finally { image.close(); }
      }
    } finally {decoder.close();}
  } else {
    const image=await createImageBitmap(file);
    try {capture(image,350);} finally {image.close();}
  }
  return {list,still:type==='image/gif' && list.length===1};
}
const controls=[['size','Scale',10,400,100],['x','Move X',-128,128,0],['y','Move Y',-64,64,0],['angle','Rotation',-180,180,0],
  ['brightness','Brightness',-160,160,0],['contrast','Contrast',0,300,100],['threshold','Threshold',0,255,128]];
const tools=['Pencil','Eraser','Line','Rectangle','Fill','Text'];
const defaultOptions=()=>({size:100,x:0,y:0,angle:0,brightness:0,contrast:100,threshold:128,mode:'Floyd-Steinberg',fit:'Fit',invert:false,flipX:false,flipY:false});
function convert(canvas,opt) {
  const work=document.createElement('canvas');
  work.width=W; work.height=H;
  const ctx=work.getContext('2d',{willReadFrequently:true});
  ctx.translate(W/2+opt.x,H/2+opt.y);
  ctx.rotate(opt.angle*Math.PI/180);
  const scale=(opt.fit==='Fit'?Math.min:Math.max)(W/canvas.width,H/canvas.height)*opt.size/100;
  ctx.scale(opt.flipX?-scale:scale,opt.flipY?-scale:scale);
  ctx.imageSmoothingQuality='high';
  ctx.drawImage(canvas,-canvas.width/2,-canvas.height/2);
  return dither(ctx.getImageData(0,0,W,H).data,opt);
}
export function artwork({$,view,session:s,ask,notice,download,run,progress,save}) {
  const {sim}=s;
  let {frames,loop}=s.art ? readPicture(s.art) : {frames:[frame()],loop:true};
  let current=0, tool='Pencil', play=0, original=[], opt=defaultOptions(), drawing=null;
  let history=[],future=[],alive=true,rev=0;
  const snapshot=()=>({bytes:picture(frames,loop),current,opt:{...opt},original});
  function remember() {
    history.push(snapshot());
    if(history.length>32) history.shift();
    // Retain a single source image set in history, not dozens of decoded GIFs.
    for (const item of history) if (item.original!==original) item.original=[];
    future=[];
  }
  function restore(from,to) {
    if(!from.length) return;
    stop();
    to.push(snapshot());
    const prev=from.pop();
    ({frames,loop}=readPicture(prev.bytes));
    current=prev.current;
    opt=prev.opt;
    original=prev.original;
    syncOptions();
    refresh();
  }
  view.innerHTML=`<div class="head split"><h1>Artwork</h1><span id="storage" class="muted"></span></div>
    <div class="art-grid">
      <div class="stack" id="editor">
        <div class="toolbar"><button id="import">Open image</button><input type="file" id="image-in" accept="image/png,image/jpeg,image/webp,image/gif,.bin,.oled" hidden>
        <button id="capture">Capture simulator</button><button id="load-art" data-usb>Read badge</button><button id="undo">Undo</button><button id="redo">Redo</button></div>
        <div id="drop"><div id="scroller"><canvas id="pixels" tabindex="0" aria-label="Monochrome drawing surface. Arrow keys move, Space draws, Shift Space erases." width="128" height="64"></canvas><canvas id="grid" aria-hidden="true" width="1280" height="640"></canvas></div></div>
        <div class="split"><span class="hint">Drop or paste an image. Crop with Fill, scale and move.</span><div class="line"><label class="check"><input id="grid-on" type="checkbox">Grid</label><label class="check">View <select id="zoom" aria-label="Canvas zoom"><option value="1">1×</option><option value="2">2×</option><option value="4">4×</option></select></label></div></div>
        <div class="toolbar" id="tools">${tools.map(x=>`<button type="button" data-mode="${x}" aria-pressed="${tool===x}">${x}</button>`).join('')}<button id="clear-frame">Clear</button></div>
        <label id="text-tool" hidden>Stamp text<input id="stamp" value="SentCTF" maxlength="21"></label>
        <div class="split"><h2>Frames</h2><button id="play">Play</button></div>
        <div id="frames" class="line"></div>
        <div class="toolbar"><button id="add">Add</button><button id="copy-frame">Duplicate</button><button id="left" aria-label="Move frame earlier">←</button><button id="right" aria-label="Move frame later">→</button><button id="remove">Remove</button>
        <label class="check">ms <input type="number" id="duration" min="100" max="10000" step="10"></label><label class="check"><input type="checkbox" id="loop">Loop</label></div>
        <details id="outputs"><summary>Export artwork and view generated code</summary>
        <div class="line"><button id="png">PNG</button><button id="raw">Raw bitmap</button><button id="animation">Animation</button><button id="header">C++ header</button><button id="copy">Copy code</button></div>
        <p class="hint">PNG and raw export the current frame. The header contains all frames. <a href="#develop/5">Use it in firmware</a></p><pre id="code"></pre></details>
      </div>
      <div class="stack" id="adjust">
        <div class="tabs"><button id="show-preview" aria-pressed="true">Preview</button><button id="show-settings" aria-pressed="false">Adjust image</button></div>
        <div id="art-preview" class="stack"><figure id="device"></figure><div class="split"><span class="hint">128 × 64 pixels</span><canvas width="128" height="64" id="actual" aria-label="Actual pixel size"></canvas></div></div>
        <div id="art-options" class="stack sm" hidden><div class="pair"><figure><canvas id="original" width="256" height="128"></canvas><figcaption>Original</figcaption></figure><figure><canvas width="128" height="64" class="converted" id="result"></canvas><figcaption>Converted</figcaption></figure></div>
        <p id="reconvert" class="hint">Adjusting reconverts all source frames and replaces manual pixel edits. Undo is available.</p>
        <fieldset id="sliders" class="stack sm"><div class="pair"><label>Scale mode<select data-opt="fit"><option>Fit</option><option>Fill</option></select></label><label>Conversion<select data-opt="mode">${['Threshold','Floyd-Steinberg','Atkinson','Ordered','Bayer'].map(x=>`<option>${x}</option>`).join('')}</select></label></div>
        ${controls.map(([id,label,min,max,val])=>`<label class="slider">${label}<input data-opt="${id}" min="${min}" max="${max}" value="${val}" type="range"><output id="v-${id}"></output></label>`).join('')}
        <div class="line">${['Flip X','Flip Y','Invert'].map((label,i)=>`<label class="check"><input type="checkbox" data-opt="${['flipX','flipY','invert'][i]}">${label}</label>`).join('')}</div><button id="reset-image">Reset adjustments</button></fieldset></div>
        <label>After upload<select id="assign"><option value="3">Home screen</option><option value="idle">Screensaver</option><option value="none">Store only</option></select></label>
        <button id="send-art" class="primary">${s.client?'Send to badge':'Apply to simulator'}</button>
        <p class="hint">Your pictures stay local. One artwork slot, 12 frames maximum. ${s.client?'Confirm on the badge. Changing layout needs a second confirmation.':'Connect to transfer your art.'}</p>
      </div>
    </div>`;
  const canvas=$('#pixels'), grid=$('#grid');
  const initialScreen=sim.frame(0);
  const cursor=[0,0];
  sim.stage($('#device'),{active:false,highlight:'oled'});
  function syncOptions() {
    for(const node of view.querySelectorAll('[data-opt]')) {
      const key=node.dataset.opt;
      if(node.type==='checkbox') node.checked=opt[key];
      else node.value=opt[key];
      if(node.type==='range') $('#v-'+key).textContent=opt[key];
    }
    $('#sliders').disabled=!original.length;
    $('#reconvert').textContent=original.length?'Changing conversion replaces edits on all source frames. Undo is available.':'Open an image to enable adjustments.';
  }
  function setTab(settings) {
    $('#art-preview').hidden=settings;
    $('#art-options').hidden=!settings;
    $('#show-preview').setAttribute('aria-pressed',String(!settings));
    $('#show-settings').setAttribute('aria-pressed',String(settings));
  }
  $('#show-preview').onclick=()=>setTab(false);
  $('#show-settings').onclick=()=>setTab(true);
  function stop() {
    clearTimeout(play);
    play=0;
    if (alive) {
      $('#play').textContent='Play';
      if (frames[current]) sim.preview(picture([frames[current]],true));
    }
  }
  function paintGrid() {
    const ctx=grid.getContext('2d');
    ctx.clearRect(0,0,1280,640);
    if ($('#grid-on').checked) {
      ctx.fillStyle='#92979770';
      for(let x=0;x<1280;x+=10) ctx.fillRect(x,0,1,640);
      for(let y=0;y<640;y+=10) ctx.fillRect(0,y,1280,1);
    }
    if (document.activeElement===canvas) {
      ctx.strokeStyle='#ffb160';
      ctx.lineWidth=2;
      ctx.strokeRect(cursor[0]*10,cursor[1]*10,10,10);
    }
  }
  function renderCurrent() {
    for (const target of [canvas,$('#result'),$('#actual')]) draw(target,frames[current].bytes,255);
    // The editor plays the timeline locally and mirrors the selected frame, not frame zero.
    if (!play) sim.preview(picture([frames[current]],true));
    $('#duration').value=frames[current].ms;
    for (const [i,b] of Array.from($('#frames').children).entries()) b.setAttribute('aria-pressed',String(i===current));
    if(!original.length) $('#original').getContext('2d').clearRect(0,0,256,128);
    if(original.length) {
      const src=original[Math.min(current,original.length-1)].canvas;
      const ctx=$('#original').getContext('2d');
      const ratio=Math.min(256/src.width,128/src.height);
      const w=src.width*ratio,h=src.height*ratio;
      ctx.clearRect(0,0,256,128);
      ctx.drawImage(src,(256-w)/2,(128-h)/2,w,h);
    }
    paintGrid();
  }
  const previewProfile=()=>({...s.p,layout:3,idle:0,timeout:4,power:1});
  function refresh(dirty=true) {
    const data=picture(frames,loop);
    if (dirty || s.art) s.art=data;
    if (dirty) { s.artDirty=true; rev++; }
    $('#frames').replaceChildren();
    frames.forEach(({bytes},i)=>{
      const button=document.createElement('button');
      button.setAttribute('aria-label','Frame '+(i+1));
      const thumb=document.createElement('canvas');
      thumb.width=W; thumb.height=H;
      draw(thumb,bytes);
      button.append(thumb);
      button.onclick=()=>{ stop(); current=i; refresh(false); };
      $('#frames').append(button);
    });
    $('#storage').textContent=`${frames.length} / 12 frames · ${data.length.toLocaleString('en-US')} bytes · 12,320 bytes in flash`;
    $('#loop').checked=loop;
    $('#add').disabled=$('#copy-frame').disabled=frames.length===12;
    $('#remove').disabled=frames.length===1;
    $('#left').disabled=current===0;
    $('#right').disabled=current===frames.length-1;
    $('#undo').disabled=!history.length;
    $('#redo').disabled=!future.length;
    if ($('#outputs').open) $('#code').textContent=sourceCode(frames,loop);
    try {sim.apply(previewProfile());} catch {sim.apply({...s.defaults,layout:3,idle:0});}
    renderCurrent();
  }
  function transform() {
    frames=original.map(({canvas,ms})=>frame(convert(canvas,opt),ms));
    current=Math.min(frames.length-1,current);
    refresh();
  }
  async function load(file) {
    if(!file) return;
    const result=await decodeFile(file);
    if (!alive) return;
    stop(); remember(); current=0; opt=defaultOptions();
    original=result.list||[];
    syncOptions();
    if (result.frames) {
      ({frames,loop}=result); setTab(false); refresh();
    } else {
      loop=true;
      transform(); setTab(true);
      notice(result.still?'Only the first GIF frame is available in this browser.':'');
    }
  }
  const importFile=file=>run(()=>load(file));
  $('#import').onclick=()=>$('#image-in').click();
  $('#image-in').onchange=e=>{importFile(e.target.files[0]);e.target.value='';};
  const paste=e=>{if(e.clipboardData?.files[0]) { e.preventDefault(); importFile(e.clipboardData.files[0]); }};
  document.addEventListener('paste',paste);
  const drag=e=>{e.preventDefault();};
  const drop=e=>{e.preventDefault();importFile(e.dataTransfer.files[0]);};
  document.addEventListener('dragover',drag);
  document.addEventListener('drop',drop);
  $('#capture').onclick=()=>{stop();remember();frames[current].bytes=initialScreen.slice();refresh();};
  $('#load-art').onclick=()=>run(async()=>{
    const data=await s.client.read('A');
    check(data.length,'No artwork saved.');
    stop(); remember();
    s.art=data;
    ({frames,loop}=readPicture(data)); current=0; original=[];
    syncOptions(); refresh(false); s.artDirty=false;
    notice('Artwork read and verified.');
  });
  $('#sliders').oninput=e=>{
    const el=e.target;
    const key=el.dataset.opt;
    if (!key) return;
    stop(); remember();
    opt[key]=el.type==='checkbox'?el.checked:el.type==='range'?Number(el.value):el.value;
    if (el.type==='range') $('#v-'+key).textContent=el.value;
    transform();
  };
  $('#reset-image').onclick=()=>{stop(); remember(); opt=defaultOptions(); syncOptions(); transform();};
  $('#grid-on').onchange=paintGrid;
  $('#zoom').onchange=e=>$('#scroller').style.width=Number(e.target.value)*100+'%';
  $('#undo').onclick=()=>restore(history,future);
  $('#redo').onclick=()=>restore(future,history);
  $('#tools').onclick=e=>{
    if (!e.target.dataset.mode) return;
    tool=e.target.dataset.mode;
    $('#text-tool').hidden=tool!=='Text';
    for(const b of view.querySelectorAll('[data-mode]')) b.setAttribute('aria-pressed',String(b.dataset.mode===tool));
  };
  $('#clear-frame').onclick=()=>{stop(); remember(); frames[current].bytes.fill(0); refresh();};
  function stamp(data,x,y) {
    const temp=document.createElement('canvas');
    temp.width=128; temp.height=64;
    const ctx=temp.getContext('2d');
    ctx.font='bold 10px monospace';
    ctx.fillStyle='#fff';
    ctx.fillText($('#stamp').value,x,y+9);
    const pixels=ctx.getImageData(0,0,128,64).data;
    for(let j=0;j<8192;j++) if(pixels[4*j+3]>=85) pixel(data,j%128,j>>7,true);
  }
  function coords(e) {
    const r=canvas.getBoundingClientRect();
    return [Math.min(127,Math.max(0,Math.floor((e.clientX-r.left)*128/r.width))),Math.min(63,Math.max(0,Math.floor((e.clientY-r.top)*64/r.height)))];
  }
  function dragPixel(e) {
    if(!drawing || e.pointerId!==drawing.id) return;
    const [x,y]=coords(e);
    const [a,b]=drawing.start;
    const data=frames[current].bytes;
    if (tool==='Line' || tool==='Rectangle') {
      data.set(drawing.source);
      if (tool==='Line') stroke(data,a,b,x,y,true);
      else {
        for (const row of [b,y]) stroke(data,a,row,x,row,true);
        for (const col of [a,x]) stroke(data,col,b,col,y,true);
      }
    } else if (tool==='Pencil' || tool==='Eraser') {
      stroke(data,...drawing.last,x,y,tool!=='Eraser');
    }
    drawing.last=[x,y];
    renderCurrent();
  }
  canvas.onpointerdown=e=>{
    if (e.button || drawing) return;
    e.preventDefault(); stop(); remember();
    const [x,y]=coords(e);
    const buf=frames[current].bytes;
    canvas.setPointerCapture(e.pointerId);
    drawing={start:[x,y],last:[x,y],source:buf.slice(),id:e.pointerId};
    if (tool==='Fill') flood(buf,x,y);
    if (tool==='Text') stamp(buf,x,y);
    dragPixel(e);
  };
  canvas.onpointermove=dragPixel;
  canvas.onlostpointercapture=()=>{if (drawing) {drawing=null;refresh();}};
  canvas.onfocus=canvas.onblur=paintGrid;
  canvas.onkeydown=e=>{
    if (e.key.startsWith('Arrow')) {
      e.preventDefault();
      cursor[0]=Math.min(127,Math.max(0,cursor[0]+(e.key==='ArrowRight')-(e.key==='ArrowLeft')));
      cursor[1]=Math.min(63,Math.max(0,cursor[1]+(e.key==='ArrowDown')-(e.key==='ArrowUp')));
      paintGrid();
    } else if (e.key===' ') {
      e.preventDefault();stop();remember();pixel(frames[current].bytes,...cursor,!e.shiftKey);refresh();
    }
  };
  $('#play').onclick=()=>{
    if(play) return stop();
    current=0;
    play=-1;
    sim.preview(picture(frames,loop));
    $('#play').textContent='Pause';
    const next=()=>{
      renderCurrent();
      play=setTimeout(()=>{
        if(current===frames.length-1 && !loop) return stop();
        current=(current+1)%frames.length;next();
      },frames[current].ms);
    };
    next();
  };
  for(const id of ['add','copy-frame','remove','left','right']) $('#'+id).onclick=()=>{
    stop();
    if ((id==='add'||id==='copy-frame') && frames.length>=12) return;
    remember();
    if(id==='remove') {
      if (frames.length>1) frames.splice(current,1);
      current=Math.min(current,frames.length-1);
    } else if(id==='left'||id==='right') {
      const to=Math.min(frames.length-1,Math.max(0,current+(id==='left'?-1:1)));
      [frames[current],frames[to]]=[frames[to],frames[current]];
      current=to;
    } else {
      const duplicate=id==='add'?frame():frame(frames[current].bytes.slice(),frames[current].ms);
      frames.splice(++current,0,duplicate);
    }
    refresh();
  };
  $('#duration').onchange=e=>{stop(); remember();frames[current].ms=Math.max(100,Math.min(10000,Math.round(Number(e.target.value)||350)));refresh();};
  $('#loop').onchange=e=>{stop();remember();loop=e.target.checked;refresh();};
  $('#outputs').ontoggle=()=>{if(alive && $('#outputs').open) $('#code').textContent=sourceCode(frames,loop);};
  $('#copy').onclick=()=>run(async()=>{await navigator.clipboard.writeText(sourceCode(frames,loop));notice('C++ header copied.');});
  $('#raw').onclick=()=>download('sentctf-frame.bin',frames[current].bytes);
  $('#animation').onclick=()=>{download('sentctf-art.oled',picture(frames,loop));s.artDirty=false;};
  $('#header').onclick=()=>download('art.h',sourceCode(frames,loop),'text/plain');
  $('#png').onclick=()=>{
    const png=document.createElement('canvas');
    png.width=W; png.height=H;
    const ctx=png.getContext('2d');
    ctx.fillStyle='black';ctx.fillRect(0,0,W,H);
    ctx.fillStyle='white';
    for(let i=0;i<W*H;i++) if(pixel(frames[current].bytes,i%W,i>>7)) ctx.fillRect(i%W,i>>7,1,1);
    png.toBlob(blob=>download('sentctf-frame.png',blob));
  };
  $('#send-art').onclick=()=>run(async()=>{
    const data=picture(frames,loop);
    const assigning=$('#assign').value;
    const next={...s.p};
    const when=rev;
    if(assigning==='3') next.layout=3;
    if(assigning==='idle') {next.saver=1;next.idle=next.idle||2;}
    pack(next);
    if (s.client) {
      const also=assigning==='none'?'Only artwork will change.':'All draft profile settings will also be offered for saving. Confirm each operation separately.';
      if (!await ask('Replace badge artwork?',also,'Send')) return;
      notice('Sending artwork…');
      await s.client.write('A',data,progress);
      if (when===rev) s.artDirty=false;
      notice('Artwork written and verified.');
    }
    if (when===rev) s.art=data;
    if (assigning!=='none') {
      s.p=next;s.dirty=true;
      if (s.client) {
        try {await save();notice('Artwork and profile written and verified.');}
        catch (e) {throw new Error('Artwork verified, profile not verified. '+e.message);}
      }
    }
    if(!s.client) notice('Local preview applied. No transfer to a physical badge.');
  });
  syncOptions();refresh(false);
  return ()=>{
    alive=false;stop();
    document.removeEventListener('paste',paste);
    document.removeEventListener('dragover',drag);
    document.removeEventListener('drop',drop);
    try {
      if (s.art) sim.preview(s.art);
      sim.apply(s.p);
    } catch { /* Invalid draft stays in the editor. */ }
  };
}
