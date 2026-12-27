// Development-only, no test transport is bundled in the published site.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {core} from './dist/device.js';
import {dither,sourceCode} from './dist/edit.js';
import {Client,VERSION,MODEL,pack,unpack,contact,picture,readPicture,crc32,asHex,exportBook} from './dist/serial.js';
const mod=await WebAssembly.compile(readFileSync(new URL('./dist/badge.wasm',import.meta.url)));
const engine=await core(mod);
const {m}=engine;
const enc=new TextEncoder(),dec=new TextDecoder();
let time=2000;
const step=(ms=40,a=0,b=0)=>m.tick(time+=ms,a,b,1);
const tap=(i,k)=>{m.button(i,k);step();};
step();
const original=engine.profile();
assert.equal(original.handle,'Lion8100');
assert.deepEqual(unpack(pack(original)),original);
assert.equal(crc32(enc.encode('123456789')),0xcbf43926);
function receive(ptr) {
  const bytes=engine.read(ptr,620);
  return dec.decode(bytes.slice(0,bytes.indexOf(0))).trimEnd();
}
let approve=true;
const call=(id,cmd)=>{
  const bytes=enc.encode(`S2 ${id} ${cmd}\0`);
  assert.ok(bytes.length<=320);
  new Uint8Array(m.memory.buffer,m.buf(0),bytes.length).set(bytes);
  let line=receive(m.serial(0));
  if(line.endsWith(' WAIT')) {
    step(250);
    tap(0,approve? (['CLEAR','RESET PLAYER'].includes(cmd)?0:3) :2);
    line=receive(m.response(0));
  }
  return line;
};
const client=new Client(async(id,cmd)=>{
  let reply=call(id,cmd);
  if(cmd==='HELLO') {
    assert.equal(reply,`S2 ${id} OK SentCTF 2 ${VERSION} SENT-OTHER 512 12 512`);
    reply=reply.replace('SENT-OTHER',MODEL); // physical target gate tested separately
  }
  if (!reply.startsWith(`S2 ${id} OK`)) throw Error(reply);
  return reply.split(' ').slice(3).join(' ');
});
assert.match(call(1,'CARD 0'),/LOCKED/);
assert.match(call(2,'OPEN abc'),/LOCKED/);
assert.deepEqual(await client.connect(),original);
const person={...original,handle:'Marigold',name:'May',teamName:'Bluebirds',team:1,status:'first time!',
  github:'https://github.com/ntus',website:'https://example.org',linkedin:'https://example.org/private',
  share:1+2+4+8+64,primary:1,layout:1,costume:5,power:0};
for(const mod of [{name:'|'}, {name:'a'.repeat(21)}, {led:9}, {handle:''}, {primary:2},
  {github:'javascript:alert(0)'}, {screens:0}, {team:255}, {idle:-1}, {panel:99}]) {
  assert.throws(()=>pack({...person,...mod}));
}
approve=false;
await assert.rejects(()=>client.write('C',pack(person)),/DENIED/);
assert.deepEqual(unpack(await client.read('C')),original);
approve=true;
await client.write('C',pack(person));
assert.deepEqual(engine.profile(),person);
assert.match(call(75,'BEGIN A 12317 0'),/SIZE/);
assert.match(call(76,'BEGIN C 512 0'),/OK/);
assert.match(call(77,'PART 1 ab'),/OFFSET/);
assert.match(call(78,'PART 0 zz'),/OFFSET/);
step(16000);
assert.match(call(79,'END'),/LOCKED/);
await client.connect();
const pictures=Array.from({length:12},(_,i)=>({bytes:Uint8Array.from({length:1024},(_,j)=>(i*13+j*101)&255),ms:250}));
const data=picture(pictures,false);
assert.deepEqual(readPicture(data),{frames:pictures,loop:false});
const corrupt=data.slice();
corrupt[1]=99;
assert.throws(()=>readPicture(corrupt));
await client.write('A',data);
await client.write('C',pack({...person,layout:3}));
assert.deepEqual(engine.frame(0),pictures[0].bytes);
step(500);
assert.deepEqual(engine.frame(0),pictures[2].bytes);
step(4000);
assert.deepEqual(engine.frame(0),pictures[11].bytes);
m.start(0,0,time);step(1700);
assert.deepEqual(engine.frame(0),pictures[0].bytes);
assert.deepEqual(await client.connect(),{...person,layout:3});
assert.deepEqual(await client.read('A'),data);
assert.match(call(80,'BEGIN F 3342337 0'),/SIZE/);
assert.match(call(81,'CLEAR'),/REQUEST/);
console.log('PASS JS to C++: real codec, approvals, rollback, timeout, ART max 12, reboot persistence, page bytes');
const saveFrame=(name,bytes)=>{if(process.argv[2])writeFileSync(join(process.argv[2],name+'.raw'),bytes);};
const homes=new Set();
for(let layout=0;layout<6;layout++) {
  engine.preview(pack({...person,layout,screens:7}));
  homes.add(crc32(engine.frame(0)));
  saveFrame('home'+layout,engine.frame(0));
  if(layout===5){step(10020);assert.ok(homes.has(crc32(engine.frame(0))) || m.info(0,0)===1);}
}
assert.equal(homes.size,5);
const sprites=new Set();
for(let costume=0;costume<12;costume++) {
  engine.preview(pack({...person,costume}));
  sprites.add(crc32(engine.frame(0)));
  saveFrame('mascot'+costume,engine.frame(0));
}
assert.equal(sprites.size,12);
for(const [i,link] of ['', 'https://a.co','https://github.com/ntus','https://ntu.edu.sg/'+'f'.repeat(53)].entries()) {
  engine.preview(pack({...person,github:link,primary:link?1:0}));
  tap(0,0);assert.equal(m.info(0,0),13);
  const qr=engine.frame(0);
  saveFrame('qr'+i,qr);
  for(let y=0;y<64;y++) for(let x=0;x<64;x++) {
    if (x<4 || x>=60 || y<4 || y>=60) assert.ok(qr[x+(y>>3)*128]&(1<<(y&7)));
  }
  tap(0,1);
  assert.notEqual(crc32(engine.frame(0)),crc32(qr));
  tap(0,2);
}
console.log('PASS six layouts, twelve distinct sprites, QR quiet zones and cycling');
engine.preview(pack({...person,layout:0}));
engine.preview(pack({...person,handle:'Poppy',name:'Poppy'}),1);
tap(0,1);tap(1,1);
for(let i=0;i<90;i++) step(50);
assert.equal(m.info(0,3),1);
assert.equal(m.info(1,3),1);
tap(0,3);
for(let i=0;i<12;i++) step(50);
assert.equal(m.info(1,2),0);
tap(1,3);
for(let i=0;i<70;i++) step(50);
for(let i=0;i<2;i++) {assert.equal(m.info(i,2),1);tap(i,4);}
await client.connect();
const contacts=await client.contacts(()=>{});
assert.equal(contacts.length,1);
assert.equal(contacts[0].name,'Poppy');
assert.equal(contacts[0].github,person.github);
assert.equal(contacts[0].linkedin,'');
assert.ok(exportBook(contacts,true).includes('END:VCARD'));
assert.ok(exportBook([{...contacts[0],name:'=1'}],false).includes("'=1"));
assert.throws(()=>contact('ff'));
assert.match(call(81,'REMOVE 0 123'),/REQUEST/);
await client.cmd(`REMOVE 0 ${contacts[0].id}`);
assert.equal(m.info(0,2),0);
assert.match(call(82,'CLEAR'),/OK/);
await client.cmd('RESET PLAYER');
assert.equal((await client.read('A')).length,0);
await client.disconnect();
console.log('PASS virtual optical handshake, two consents, extended card, privacy mask, exports, two destructive gates');
engine.preview(pack({...original,power:2}));
step(61000);
assert.equal(m.info(0,0),34);
tap(0,0);assert.equal(m.info(0,0),1);
step(30,8);step(30,8);step();step();
assert.equal(m.info(0,0),2);
step(30,4);step(30,4);step(1000,4);step();step();
assert.equal(m.info(0,0),1);
const source=Uint8Array.from({length:128*64*4},(_,n)=>n%4===3?255:(n>>2)%128*2);
const methods=['Bayer','Threshold','Ordered','Atkinson','Floyd-Steinberg'];
const hashes=new Set();
for(const mode of methods) {
  const opt={mode,brightness:0,contrast:100,threshold:128,invert:false};
  const p=dither(source,opt);
  hashes.add(crc32(p));
  assert.deepEqual(dither(source,{...opt,invert:true}),p.map(x=>255-x));
}
assert.equal(hashes.size,5);
assert.ok(sourceCode(pictures,true).includes('artFrames[][1024]'));
console.log('PASS sleep, wake, held BACK, all five conversions, invert, generated header');

// Enter the new app through the ordinary Security Lab menu. No simulated signal is broadcast.
m.start(0,0,time);
step(1700);
tap(0,3);
for(let i=0;i<10 && m.info(0,1)!==8;i++) tap(0,1);
assert.equal(m.info(0,1),8);
tap(0,3);
tap(0,0);
assert.equal(m.info(0,1),7);
tap(0,3);
assert.equal(m.info(0,6),0);
tap(0,3);
assert.equal(m.info(0,6),1);
step(60001);
assert.equal(m.info(0,6),0);
tap(0,4);
assert.equal(m.info(0,0),1);
console.log('PASS Lion Portal menu, explicit start, 60-second expiry and return home');

