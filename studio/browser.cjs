// Developer-only Chromium tests. A synthetic serial device is installed in this browser
// context, never in the app bundle. The test cannot open a real serial port.
const {chromium} = require('playwright-core');
const axe = require('axe-core');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const base = process.env.BADGE_TEST_URL || 'http://127.0.0.1:8871/';
assert.equal(new URL(base).hostname,'127.0.0.1');
const fixture = Buffer.from('R0lGODlhKAAUAIEAAP///wAAAAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQAFAAAACwAAAAAKAAUAAAIUQADCBxIsKDBgwgTKlzIsKHDhwgBSJQIsWKAiRgtOsTIUeNCjiA9RgQZUmRBkiVNDkTZUeVKlhNdvoQJQOZMlDYJssx5MiXPmzV/Ch1KtOjQgAAh+QQBHgACACwEAAMAEwANAIH///8AAAAAAAAAAAAISAAFCBQQoGBBAQASJhzI0KBBhAoXNnQYYGBEiQQpMoQYMaPDjQIvAqBYEaRIkiA5KkRp8iLLjSI9PmQYU+DLmgNR4pz48CLDgAAh+QQBKAACACwKAAMAEwANAIH///8AAAAAAAAAAAAISAAFCBQQoGBBAQASJhzI0KBBhAoXNnQYYGBEiQQpMoQYMaPDjQIvAqBYEaRIkiA5KkRp8iLLjSI9PmQYU+DLmgNR4pz48CLDgAA7','base64');
const executablePath = process.argv[2];
const captures = process.argv[3];
const errors = [];
const violations = new Map();
const pages = ['start','profile','profile/identity','profile/links','profile/display','profile/lion',
  'profile/power','simulator','simulator/pair','art','people','manual','hardware','apps','about',
  'firmware','develop','develop/setup','apps/infrared',
  ...['first','usb','social','power','art','challenges','backup'].map(s=>'manual/'+s),
  ...['meet','games','tools','security','remote'].map(s=>'apps/'+s),
  ...Array.from({length:22},(_,i)=>'develop/'+(i+1))];
function observe(page) {
  page.setDefaultTimeout(6000);
  page.on('pageerror', err=>errors.push(page.url()+': '+err.message));
  page.on('console', msg=>{
    if(msg.type()==='error') errors.push(msg.text().slice(0,170));
  });
  page.on('request', req=>{
    if (/^https?:/.test(req.url()) && !req.url().startsWith(base)) errors.push('External request: '+req.url());
  });
  return page;
}
async function route(page,name) {
  await page.evaluate(key=>{
    if (location.hash==='#'+key) return;
    return new Promise(resolve=>{
      const observer=new MutationObserver(()=>{
        if(document.querySelector('#view h1')) {
          observer.disconnect();
          requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()));
        }
      });
      observer.observe(document.querySelector('#view'),{childList:true});
      location.hash=key;
    });
  },name);
  const title=await page.locator('#view h1').innerText();
  assert.ok(!/Unable to load|Section not found/.test(title),name+' failed');
}
async function shot(page,name) {
  if(captures) await page.screenshot({path:path.join(captures,name+'.png')});
}
async function sweep(page) {
  await page.goto(base+'#hardware');
  await page.waitForSelector('#part');
  const partKeys=await page.locator('#part option').evaluateAll(items=>items.map(el=>el.value));
  pages.push(...partKeys.map(k=>'hardware/'+k));
  const links=new Set();
  await page.evaluate(axe.source);
  for (const [width,height] of [[1440,925],[1280,720],[390,844],[320,650]]) {
    await page.setViewportSize({width,height});
    for (const name of pages) {
      await route(page,name);
      const result=await page.evaluate(()=>({
        links:[...document.querySelectorAll('a[href^="#"]')].map(el=>el.hash.slice(1)),
        width:document.documentElement.scrollWidth,
        ids:[...document.querySelectorAll('[id]')].map(e=>e.id)
      }));
      if(new Set(result.ids).size!==result.ids.length) errors.push('Duplicate id '+name);
      if(result.width>width+1) errors.push(`${name} ${width} overflow ${result.width}`);
      for(const target of result.links) links.add(target);
      if (width===1440 && ['start','profile','profile/links','profile/display','profile/lion',
          'profile/power','simulator/pair','art','people','hardware/oled','manual/first',
          'develop','develop/14','apps/remote','firmware','about'].includes(name)) {
        const issues=await page.evaluate(async()=>{
          const report=await axe.run(document,{runOnly:{type:'tag',values:['wcag2a','wcag2aa','wcag21a','wcag21aa']}});
          return report.violations.map(v=>({rule:v.id,count:v.nodes.length,examples:v.nodes.slice(0,3).map(n=>n.target.join(' '))}));
        });
        if(issues.length) violations.set(name,issues);
      }
      if(width===390 && name==='start') await shot(page,'mobile');
      if(width===1440 && ['start','hardware/switch','hardware/oled','develop','apps/games'].includes(name)) {
        await shot(page,'desktop-'+name.replace('/','-'));
      }
      if (name.startsWith('hardware/')) assert.equal(await page.locator('#part').inputValue(),name.slice(9));
      if (name==='hardware/oled') {
        const geometry=await page.evaluate(()=>{
          const rect=selector=>document.querySelector('#hardware '+selector).getBoundingClientRect();
          const board=rect('.device');
          const carrier=rect('[data-part=oled]');
          const active=rect('[data-part=oled] .oled');
          const scale=board.width/100;
          const moduleX=(carrier.left-board.left)/scale+50;
          const moduleY=(carrier.top-board.top)/scale+50;
          return [moduleX+17.7,moduleY+2,carrier.width/scale,carrier.height/scale,
                  (active.left-carrier.left)/scale,(active.top-carrier.top)/scale,
                  active.width/scale,active.height/scale];
        });
        [100,107,35.4,33.5,2.99,7.35,29.42,14.70].forEach((value,i)=>{
          assert.ok(Math.abs(geometry[i]-value)<0.04,`OLED registration at ${width}: ${geometry}`);
        });
      }
    }
    console.log('Routes:',pages.length,'at',width,height);
  }
  for(const target of links) {
    if(target!=='main' && !pages.includes(target)) errors.push('Unvisited link: '+target);
  }
  console.log('Parts:',partKeys.length,'internal links:',links.size,'axe:',JSON.stringify(Object.fromEntries(violations)));
  if(errors.length) console.error(errors.slice(0,20));
}
const waitText=(page,selector,text)=>page.waitForFunction(({selector,text})=>{
  return document.querySelector(selector)?.textContent.includes(text);
},{selector,text});
async function readDownload(page,selector) {
  const [save]=await Promise.all([page.waitForEvent('download'),page.click(selector)]);
  return fs.readFileSync(await save.path());
}
async function interact(page) {
  const click=selector=>page.click(selector);
  const live=(value,i='#device')=>waitText(page,i+' .live-page',value);
  const tap=async(key,i='#device')=>{
    await click(`${i} .stage-controls [data-key="${key}"]`);
    await page.waitForTimeout(185);
  };
  await page.goto(base+'#start');
  await live('Home');
  await click('#device [data-part=up]');
  await live('QR');
  await page.waitForTimeout(140);
  await tap(2);
  await live('Home');
  await click('.flip');
  await click('[data-part=switch]');
  await live('Off');
  await click('.power');
  await live('Home');
  await click('.flip');
  await click('[data-part=oled]');
  await page.waitForSelector('[name=layout]');
  await route(page,'hardware/oled');
  await click('#unplug');
  assert.ok(await page.locator('#hardware .device').evaluate(el=>el.classList.contains('unplugged')));
  await click('#unplug');
  await click('[data-part=ok]');
  await page.waitForFunction(()=>document.querySelector('#part')?.value==='ok');
  await route(page,'simulator');
  await page.focus('#main');
  await page.keyboard.press('Enter');
  await live('Main menu');
  await page.keyboard.down('Escape');
  await page.waitForTimeout(1120);
  await page.keyboard.up('Escape');
  await live('Home');
  await click('#pause');
  await tap(3);
  await live('Home');
  await click('#pause');
  await route(page,'simulator/pair');
  await live('Home','#second');
  await tap(1);
  await tap(1,'#second');
  await live('Swap cards');
  await live('Swap cards','#second');
  await page.waitForTimeout(1950);
  const pairScreens=await page.locator('.hot .oled').evaluateAll(items=>items.map(canvas=>canvas.toDataURL()));
  assert.equal(pairScreens.length,2);
  assert.equal(pairScreens[0],pairScreens[1],'The two four-digit confirmation screens must match');
  await shot(page,'exchange');
  await tap(3);
  await tap(3,'#second');
  await page.waitForTimeout(2150);
  await tap(3);
  await tap(3,'#second');
  await live('Meet people');
  await live('Meet people','#second');
  await click('#reset');
  await click('#confirm [value=yes]');
  await live('Home');
  assert.equal(await page.locator('.stage-controls').count(),2);
  console.log('PASS mouse, keyboard hold, pause, flip, power, bare socket, paired swap, reset');
  await route(page,'profile/identity');
  await page.fill('input[name=handle]','?');
  assert.ok(await page.locator('#save').isDisabled());
  await page.fill('input[name=handle]','Orion');
  await page.fill('input[name=name]','Orion');
  await page.fill('input[name=teamName]','Sentinels');
  await page.check('input[data-bit="1"]');
  await route(page,'profile/links');
  await page.fill('input[name=github]','http://example.org');
  assert.ok(await page.locator('#save').isDisabled());
  await page.fill('input[name=github]','https://example.org');
  await page.check('input[data-bit="8"]');
  await page.selectOption('select[name=primary]','1');
  await live('QR');
  const draft=JSON.parse((await readDownload(page,'#save')).toString());
  assert.equal(draft.profile.share,9);
  assert.equal(draft.profile.handle,'Orion');
  await page.click('#dismiss');
  await route(page,'profile/display');
  await page.selectOption('[name=layout]','5');
  await page.fill('[name=interval]','1');
  assert.ok(await page.locator('#save').isDisabled());
  await page.fill('[name=interval]','10');
  await page.selectOption('[name=layout]','1');
  await route(page,'profile/lion');
  await page.selectOption('[name=costume]','3');
  await page.selectOption('[name=mood]','6');
  await page.waitForTimeout(300);
  await shot(page,'companion');
  await route(page,'profile/power');
  await page.selectOption('[name=power]','2');
  assert.ok(await page.locator('[name=timeout]').isDisabled());
  await route(page,'profile/lion');
  await page.selectOption('[name=idle]','4');
  await waitText(page,'#idle-info','sleep first');
  await page.selectOption('[name=idle]','2');
  await route(page,'profile/power');
  await page.selectOption('[name=power]','1');
  await page.waitForTimeout(300);
  await route(page,'art');
  await click('#capture');
  await click('#copy-frame');
  await click('#clear-frame');
  await click('#undo');
  await click('#redo');
  await click('#undo');
  await click('#grid-on');
  await click('[data-mode=Line]');
  const canvas=await page.locator('#pixels').boundingBox();
  await page.mouse.move(canvas.x+15,canvas.y+5);
  await page.mouse.down();
  await page.mouse.move(canvas.x+canvas.width-18,canvas.y+5,{steps:12});
  await page.mouse.up();
  await click('#grid-on');
  await page.waitForTimeout(220);
  const matches=await page.evaluate(()=>{
    const pixels=id=>document.querySelector(id).getContext('2d').getImageData(0,0,128,64).data;
    const frame=pixels('#pixels');
    const displayed=pixels('#device .hot .oled');
    return frame.every((v,i)=>i%4!==0 || (v>64)===(displayed[i]>64));
  });
  assert.ok(matches,'Selected frame and OLED pixels differ');
  await shot(page,'artwork');
  await click('#outputs summary');
  const bytes=await readDownload(page,'#raw');
  assert.equal(bytes.length,1024);
  assert.ok(bytes.some(Boolean));
  const art=await readDownload(page,'#animation');
  assert.equal(art.length,2076);
  assert.equal(art[1],2);
  assert.ok((await readDownload(page,'#header')).toString().includes('artFrames[][1024]'));
  const png=await readDownload(page,'#png');
  assert.equal(png.readUInt32BE(16),128);
  assert.equal(png.readUInt32BE(20),64);
  await page.setInputFiles('#image-in',{name:'photo.png',mimeType:'image/png',buffer:png});
  await page.waitForSelector('#art-options');
  await page.selectOption('[data-opt=mode]','Atkinson');
  await page.selectOption('[data-opt=fit]','Fill');
  await page.check('[data-opt=invert]');
  await page.setInputFiles('#image-in',{name:'tiny.gif',mimeType:'image/gif',buffer:fixture});
  await waitText(page,'#storage','3 / 12 frames');
  assert.equal(await page.inputValue('#duration'),'200');
  await click('#show-preview');
  await click('#right');
  await click('#play');
  await page.waitForTimeout(250);
  await click('#play');
  await page.setInputFiles('#image-in',{name:'bad.bin',mimeType:'application/octet-stream',buffer:Buffer.from('wrong')});
  await waitText(page,'#notice','Invalid animation');
  await page.setInputFiles('#image-in',{name:'restore.oled',mimeType:'application/octet-stream',buffer:art});
  await waitText(page,'#storage','2 / 12 frames');
  await click('#send-art');
  await waitText(page,'#notice','Local preview applied');
  await route(page,'develop/16');
  const patch=await readDownload(page,'#download-example');
  assert.ok(patch.toString().includes('marker=0'));
  await route(page,'develop/22');
  assert.ok((await readDownload(page,'#download-example')).toString().includes('openPort'));
  console.log('PASS profile validation, export, lion, rotation, power, editor, PNG, GIF, raw, header, malformed input, lessons');
}


// A real second instance of the shared firmware core, with an in-memory CDC transport.
function installFixture() {
  const stub=window.testWire={mode:'cancel',requests:[],closed:0};
  Object.defineProperty(navigator,'serial',{configurable:true,value:{async requestPort(settings) {
    if (stub.mode==='cancel') throw new DOMException('Not selected','NotFoundError');
    if (settings.filters[0].usbVendorId!==0x303a) throw new Error('Expected Espressif filter');
    const {core}=await import('./device.js');
    const wasm=await WebAssembly.compile(await (await fetch('badge.wasm')).arrayBuffer());
    const engine=stub.engine??=await core(wasm);
    const {m}=engine;
    stub.clock??=1800;
    const tick=dt=>m.tick(stub.clock+=dt,0,0,0);
    tick(150);
    let input;
    const enc=new TextEncoder();
    const dec=new TextDecoder();
    const lineAt=ptr=>{
      const bytes=engine.read(ptr,620);
      return dec.decode(bytes.slice(0,bytes.indexOf(0)));
    };
    const emit=text=>{
      const response=enc.encode(text);
      input.enqueue(response.slice(0,4));
      input.enqueue(response.slice(4));
    };
    return {
      async open(options) {stub.baud=options.baudRate;},
      async setSignals(signals) {stub.signals=signals;},
      async close() {stub.closed++;},
      readable:new ReadableStream({start(controller){input=controller;}}),
      writable:new WritableStream({write(bytes) {
        const command=dec.decode(bytes).trimEnd();
        const verb=command.split(' ')[2];
        stub.requests.push(verb);
        if (stub.mode==='gone' && verb==='PART') {
          input.close();
          return;
        }
        const text=enc.encode(command+'\0');
        new Uint8Array(m.memory.buffer,m.buf(0),text.length).set(text);
        let line=lineAt(m.serial(0));
        if (verb==='HELLO') {
          // Only override simulator identity inside the disposable test context.
          if(stub.mode!=='wrong') line=line.replace('SENT-OTHER','SENT-R11-S3-N8-PLAYER-2');
          emit('Test device\r\nS2 4294967295 OK unrelated\n');
        }
        emit(line);
        if (line.endsWith(' WAIT\n')) {
          tick(250);
          const key=stub.mode==='denied'?2:['CLEAR','RESET'].includes(verb)?0:3;
          m.button(0,key);
          emit(lineAt(m.response(0)));
        }
        tick(10);
      }})
    };
  }}});
}
async function serialChecks(page) {
  await page.addInitScript(installFixture);
  await page.goto(base+'#start');
  const mode=value=>page.evaluate(v=>testWire.mode=v,value);
  const message=text=>waitText(page,'#notice',text);
  const connect=()=>page.click('#connect');
  await page.waitForSelector('#device .stage');
  await connect();
  await message('No port selected');
  await mode('wrong');
  await connect();
  await message('not a compatible');
  await mode('denied');
  await connect();
  await message('Declined');
  await mode('normal');
  await connect();
  await page.waitForSelector('#profile');
  assert.equal(await page.evaluate(()=>testWire.baud),115200);
  assert.deepEqual(await page.evaluate(()=>testWire.signals),{dataTerminalReady:true,requestToSend:true});
  await page.fill('[name=handle]','Drift');
  await page.click('#save');
  await message('Profile written and verified');
  assert.equal(await page.evaluate(()=>testWire.engine.profile().handle),'Drift');
  await route(page,'art');
  await page.click('#capture');
  await page.selectOption('#assign','none');
  await page.click('#send-art');
  await page.click('#confirm [value=yes]');
  await message('Artwork written and verified');
  await page.click('#load-art');
  await message('Artwork read and verified');
  await route(page,'people');
  await page.click('#load-book');
  await waitText(page,'#book','0 saved');
  await route(page,'firmware');
  const backup=JSON.parse((await readDownload(page,'#backup')).toString());
  assert.equal(backup.profile.handle,'Drift');
  assert.equal(backup.art.length,2104);
  await page.setInputFiles('#json',{name:'bad.json',mimeType:'application/json',buffer:Buffer.from('{}')});
  await message('Unknown backup');
  await page.setInputFiles('#image',{name:'rejected.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(66000)});
  await page.fill('#digest','a'.repeat(64));
  await page.click('#flash');
  await message('Digest mismatch');
  await page.setInputFiles('#json',{name:'valid.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(backup))});
  await page.click('#confirm [value=yes]');
  await page.waitForSelector('#profile');
  assert.equal(await page.inputValue('[name=handle]'),'Drift');
  await mode('gone');
  await page.fill('[name=handle]','Unverified');
  await page.click('#save');
  await waitText(page,'#usb-state','Not connected');
  await message('disconnect');
  assert.equal(await page.evaluate(()=>testWire.engine.profile().handle),'Drift');
  assert.equal(await page.innerText('#save'),'Save draft file');
  console.log('PASS Web Serial fixture: cancel, incompatible, denied, signal states, verified profile, art, backup, restore, digest rejection, disconnect mid-write');
}
async function cacheTest(page) {
  await page.addInitScript(()=>Object.defineProperty(navigator,'serial',{value:undefined}));
  await page.goto(base);
  await page.waitForSelector('#device');
  await page.click('#connect');
  await waitText(page,'#notice','Web Serial needs');
  const paths=await page.evaluate(async()=>{
    await navigator.serviceWorker.register('./worker.js');
    await navigator.serviceWorker.ready;
    if (!navigator.serviceWorker.controller) {
      await new Promise(done=>navigator.serviceWorker.addEventListener('controllerchange',done,{once:true}));
    }
    const keys=await caches.keys();
    const entries=await (await caches.open(keys[0])).keys();
    return entries.map(entry=>new URL(entry.url).pathname.split('/').pop());
  });
  assert.deepEqual(paths.sort(),fs.readdirSync(path.join(__dirname,'dist')).filter(n=>n!=='worker.js').sort());
  await page.context().setOffline(true);
  await page.reload({waitUntil:'domcontentloaded'});
  await page.waitForSelector('#device');
  await route(page,'develop/16');
  await page.waitForSelector('#download-example');
  await route(page,'art');
  await page.waitForSelector('#pixels');
  console.log('PASS unsupported browser fallback, app-only cache and offline reload including lazy views');
}

async function portalTest(page) {
  await page.goto(base+'#apps/security');
  const link=page.locator('a[href="./portal.html"]');
  await link.waitFor();
  const url=await link.evaluate(el=>el.href);
  for(const [width,height] of [[390,844],[320,568],[768,500],[1366,768]]) {
    await page.setViewportSize({width,height});
    await page.goto(url);
    assert.equal(await page.locator('input,form,script,iframe,textarea').count(),0);
    const heading=page.locator('h1:visible');
    assert.equal(await heading.innerText(),'Pair with Pocket Lion?');
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    if(width===390) await shot(page,'lion-portal');
    await page.getByRole('link',{name:'Pair for a snack'}).click();
    assert.equal(await heading.innerText(),'Emotionally paired.');
    await page.getByRole('link',{name:'Try again'}).click();
    await page.getByRole('link',{name:'Not meow'}).click();
    assert.equal(await heading.innerText(),'Understood.');
    await page.getByRole('link',{name:'Give it another chance'}).click();
    assert.equal(await heading.innerText(),'Pair with Pocket Lion?');
  }
  console.log('PASS: Lion Portal guide link, no login or scripts, both local choices, four viewport sizes');
}

async function run() {
  const browser=await chromium.launch({executablePath,headless:true});
  console.log('Testing',browser.version());
  const tests={portalTest,sweep,interact,serialChecks,cacheTest};
  const args=process.argv.slice(4);
  let bad=false;
  try {
    for(const [name,fn] of Object.entries(tests)) {
      if(args.length && !args.includes(name)) continue;
      const context=await browser.newContext({viewport:{width:1440,height:925},acceptDownloads:true});
      const page=observe(await context.newPage());
      try {
        await fn(page);
      } catch(e) {
        bad=true;
        console.error('FAIL',name,page.url(),e.stack?.slice(0,1200));
        await shot(page,'fail-'+name);
      } finally {
        await context.close();
      }
    }
    if(errors.length) console.error('Page errors',errors.slice(0,10));
    if(bad || errors.length || violations.size) process.exitCode=1;
    else console.log('PASS browser checks');
  } finally {
    await browser.close();
  }
}
run().catch(e=>{
  console.error(e);
  process.exitCode=1;
});
