// Studio v2. All wire data is bounded, canonical ASCII. One request in flight per port.
const encoder = new TextEncoder();
const decoder = new TextDecoder('utf-8',{fatal:true});
export const MODEL='SENT-R11-S3-N8-PLAYER-2';
export const VERSION='2.0.0-rc1';
export const channels=['Handle','GitHub','LinkedIn','Telegram','Website','Other'];
export const teams=['Red','Blue','Green','Yellow'];
export const roles=['Player','Organiser','Sponsor'];
export const settings={
  schema:[1,1],team:[0,3],led:[0,5],contrast:[0,5],timeout:[0,4],effects:[0,2],
  ir:[0,1],ble:[0,1],clock:[0,1],layout:[0,5],power:[0,2],idle:[0,5],mood:[0,7],
  costume:[0,11],cadence:[0,3],react:[0,1],showName:[0,1],screens:[1,31],
  interval:[3,120],primary:[0,5],share:[0,255],panel:[0,2],saver:[0,2]
};
export const fields={handle:10,name:20,teamName:16,status:40,github:72,linkedin:72,telegram:72,website:72,custom:72};
export const shared=Object.keys(fields).slice(1);
export function check(condition,message='Invalid data from device. Reconnect the badge.') {
  if (!condition) throw new Error(message);
}
export function crc32(array) {
  let crc=-1;
  for (const value of array) {
    crc^=value;
    for(let i=0;i<8;i++) crc=(crc>>>1) ^ (-(crc&1)&0xedb88320);
  }
  return (~crc)>>>0;
}
export const asHex=array=>Array.from(array,n=>n.toString(16).padStart(2,'0')).join('');
export function fromHex(s) {
  check(typeof s==='string' && !(s.length%2) && !/[^a-f0-9]/.test(s) && s.length<=24632,'Invalid transfer encoding.');
  return Uint8Array.from({length:s.length/2},(_,i)=>parseInt(s.substring(2*i,2*i+2),16));
}
export const equal=(a,b)=>a.length===b.length && a.every((x,i)=>x===b[i]);
export function safeUrl(s) {
  if (!s) return true;
  if (!/^https:\/\/[\da-z-](?:[\da-z.\-]*[\da-z-])?(?:[/?#][^ <>"'`\\|]*)?$/i.test(s) || !s.startsWith('https://')) return false;
  try { return Boolean(new URL(s).hostname); } catch { return false; }
}
export function pack(p) {
  const out=new Uint8Array(512);
  let pos=0;
  for(const [key,[min,max]] of Object.entries(settings)) {
    const v=p[key];
    check(Number.isInteger(v) && v>=min && v<=max,`Choose ${min} to ${max} for ${key}.`);
    out[pos++]=v;
  }
  pos=32;
  for(const [key,len] of Object.entries(fields)) {
    const value=p[key];
    check(typeof value==='string' && value.length<=len && !/[^\x20-\x7e]|\|/.test(value),
      `${key}: use at most ${len} printable ASCII characters without |.`);
    if (len===72) check(safeUrl(value),`${key}: use an https:// address without credentials, port or spaces.`);
    out.set(encoder.encode(value),pos);
    pos+=len+1;
  }
  check(/^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,9}$/.test(p.handle),'Enter a handle of 1 to 10 letters, digits, _ . or -. Start with a letter, digit or _.');
  check(shared.reduce((sum,k,i)=>sum+((p.share>>i)&1 ? p[k].length : 0),0)<=168,'Your shared card exceeds 168 characters. Shorten a field or turn off sharing for it.');
  check(!p.primary || (p.share&(4<<p.primary)) && p[shared[p.primary+2]],'Choose a public link with a URL or select Handle for your QR.');
  return out;
}
export function unpack(bytes) {
  check(bytes.length===512);
  const result={};
  let pos=0;
  for(const key of Object.keys(settings)) result[key]=bytes[pos++];
  pos=32;
  for(const [key,len] of Object.entries(fields)) {
    const end=bytes.indexOf(0,pos);
    check(end>=pos && end<=pos+len);
    result[key]=decoder.decode(bytes.subarray(pos,end));
    pos+=len+1;
  }
  check(equal(bytes,pack(result)),'Noncanonical profile. Update Studio before editing.');
  return result;
}
export function picture(frames,loop=true) {
  check(frames.length>=1 && frames.length<=12,'Use 1 to 12 frames.');
  const out=new Uint8Array(28+frames.length*1024);
  out.set([1,frames.length,Number(loop)]);
  frames.forEach(({bytes,ms},i)=>{
    check(bytes.length===1024 && Number.isInteger(ms) && ms>=100 && ms<=10000,'Frame duration must be 100 to 10000 ms.');
    out[4+i*2]=ms;
    out[5+i*2]=ms>>8;
    out.set(bytes,28+i*1024);
  });
  return out;
}
export function readPicture(data) {
  check(data.length>=1052 && data.length<=12316 && data[1]<=12 && data[2]<2,'Invalid animation.');
  const frames=Array.from({length:data[1]},(_,i)=>({ms:data[4+2*i]+256*data[5+2*i],bytes:data.slice(28+i*1024,1052+i*1024)}));
  const loop=Boolean(data[2]);
  check(equal(picture(frames,loop),data),'Invalid artwork header.');
  return {frames,loop};
}
export function contact(encoded) {
  const line=decoder.decode(fromHex(encoded));
  check(!/[^\x20-\x7e]/.test(line));
  const parts=line.split('|');
  check(parts.length===13 || (parts.length===6 && !parts[5]));
  const [id,team,role,handle,link]=parts;
  check(/^[1-9]\d{0,9}$/.test(id) && Number(id)<=4294967295 && /^[0-3]$/.test(team) && /^[0-2]$/.test(role));
  check(/^[\w][\w.-]{0,9}$/.test(handle) && link.length<=32);
  const person={id,handle,team:teams[team],role:roles[role]};
  for(const [i,k] of shared.entries()) {
    const s=parts[5+i]||'';
    check(s.length<=fields[k]);
    person[k]=s;
  }
  if (link && !shared.slice(3).some(k=>person[k])) person.custom=link;
  return person;
}
export function exportBook(people,vcard) {
  const keys=['handle','team','role',...shared];
  const safe=x=>`"${String(x).replace(/^(?=\s*[=+@-])/ ,"'").replaceAll('"','""')}"`;
  if (!vcard) return [keys.join(','),...people.map(c=>keys.map(k=>safe(c[k])).join(','))].join('\r\n')+'\r\n';
  const esc=x=>x.replace(/[\\;,]/g,'\\$&');
  return people.map(c=>['BEGIN:VCARD','VERSION:3.0',`FN:${esc(c.name||c.handle)}`,`N:${esc(c.name||c.handle)};;;;`,
    `NICKNAME:${c.handle}`,`ORG:${esc(c.teamName||c.team)}`,`NOTE:${esc(c.status)}`,
    ...shared.slice(3).filter(k=>c[k] && safeUrl(c[k])).map(k=>'URL:'+esc(c[k])),'END:VCARD','']
    .map(line=>line.replace(/(.{74})(?=.)/g,'$1\r\n ')).join('\r\n')).join('');
}
const reasons={HOME:'Hold BACK on the physical badge to return home, then reconnect.',LOCKED:'Session ended. Reconnect and approve access.',
  DENIED:'Declined on the badge. Nothing confirmed.',STORAGE:'Storage error. Reconnect and check the saved state before retrying.',
  TIMEOUT:'Approval expired. Retry when the badge is in reach.',SIZE:'Incompatible data size, update target or battery state.',
  WRITE:'Flash write failed. Restart and check power.',RAM:'Not enough free memory. Close other applications on the badge.',
  INVALID:'Invalid data or checksum. The previous data was retained.',IMAGE:'Firmware verification failed. Use a trusted player image.',
  POWER:'Battery too low for an update. Recharge the badge before trying again.',
  OFFSET:'Unexpected transfer offset or encoding. Reconnect before retrying.',
  SHORT:'The image is incomplete. Reconnect and start the transfer again.',
  BUSY:'Another transfer or confirmation is pending.',REQUEST:'Unsupported operation. Check the firmware version.'};
export function supported() { return window.isSecureContext && Boolean(navigator.serial); }
export function connectionError(e) {
  return ({NotFoundError:'No port selected. Check the data cable and power, then try again.',SecurityError:'Serial permission blocked. Use a top-level HTTPS page and check site permissions.',
    NotAllowedError:'Access denied. Check browser permissions.',InvalidStateError:'Port already in use. Close serial monitors and other Studio tabs.',
    NetworkError:'Cannot open this port. Check power, OS permissions and other apps using the badge.'})[e.name]||e.message;
}
export async function openPort(onNotice,onLost) {
  check(supported(),'Web Serial needs desktop Chrome or Edge on HTTPS or localhost. You can still use the simulator and download edits.');
  const port=await navigator.serial.requestPort({filters:[{usbVendorId:0x303a}]});
  await port.open({baudRate:115200,bufferSize:4096});
  let closing=false, line='', pending=null, reader, writer;
  function finish(err,result) {
    if (!pending) return;
    clearTimeout(pending.timer);
    const waiter=pending;
    pending=null;
    if (err) waiter.reject(err);
    else waiter.resolve(result);
  }
  async function close() {
    if (closing) return;
    closing=true;
    finish(new Error('USB disconnected. Save not verified.'));
    try { await reader?.cancel(); } catch {}
    try { reader?.releaseLock(); } catch {}
    try { writer?.releaseLock(); } catch {}
    try { await port.close(); } catch {}
  }
  function deadline(ms) {
    clearTimeout(pending.timer);
    pending.timer=setTimeout(()=>finish(new Error('No acknowledgement. Check the port, badge firmware and power. Reconnect before retrying.')),ms);
  }
  function parseLine(s) {
    if (!s.startsWith('S2 ') || !pending) return;
    const match=/^S2 ([0-9]{1,10}) (OK|WAIT|ERR)(?: ([ -~]{1,550}))?$/.exec(s);
    if (!match) return finish(new Error('Malformed response. Check the firmware version.'));
    if (match[1]!==String(pending.id)) return;
    const value=match[3]||'';
    if (match[2]==='WAIT') {
      if (pending.waiting) return finish(new Error('Duplicate confirmation.'));
      pending.waiting=true;
      onNotice('Check the physical badge. Approve there or press BACK to cancel.');
      deadline(35000);
    } else if (match[2]==='ERR') finish(new Error(Object.hasOwn(reasons,value) ? reasons[value] : 'Request rejected. Check badge state.'));
    else finish(null,value);
  }
  async function readLoop() {
    try {
      while (!closing) {
        const {done,value}=await reader.read();
        if (done) break;
        for(const b of value) {
          if (b===10) { parseLine(line); line=''; }
          else if (b!==13) {
            check(line.length<640,'Serial response too long.');
            line+=String.fromCharCode(b);
          }
        }
      }
    } catch(e) { if (!closing) finish(e); }
    finally {
      if (!closing) { onLost(); await close(); }
    }
  }
  async function request(id,cmd) {
    check(!pending && !closing,'USB busy or disconnected.');
    return new Promise((resolve,reject)=>{
      pending={id,resolve,reject};
      deadline(6000);
      writer.write(encoder.encode(`S2 ${id} ${cmd}\n`)).catch(e=>finish(e));
    });
  }
  try {
    reader=port.readable.getReader();
    writer=port.writable.getWriter();
    await port.setSignals({dataTerminalReady:true,requestToSend:true});
    readLoop();
    return new Client(request,close);
  } catch(e) { await close(); throw e; }
}
export class Client {
  constructor(request,close=async()=>{}) {
    this.request=request;
    this.close=close;
    this.seq=crypto.getRandomValues(new Uint32Array(1))[0]>>>1;
  }
  async cmd(command) {
    check(/^[ -~]{1,296}$/.test(command),'Command out of bounds.');
    return this.request(++this.seq,command);
  }
  async connect() {
    const info=(await this.cmd('HELLO')).split(' ');
    check(info[0]==='SentCTF' && info[1]==='2' && /^[a-zA-Z0-9.-]{1,20}$/.test(info[2]) &&
      info[3]===MODEL && info.slice(4).join(' ')==='512 12 512','This is not a compatible SentCTF v2 player badge. See Firmware for installation.');
    this.version=info[2];
    await this.cmd('OPEN');
    return unpack(await this.read('C'));
  }
  async stats() {
    const response=(await this.cmd('STAT')).split(' ');
    check(response.length===11 && response.every(v=>/^-?\d{1,10}$/.test(v)));
    const [battery,mv,disk,oled,heap,minHeap,count,xp,solved,role,wins]=response.map(Number);
    check(count>=0 && count<=512 && battery>=-1 && battery<=100 && role>=0 && role<=2);
    return {battery,mv,disk,oled,heap,minHeap,count,xp,solved,role,wins};
  }
  async read(kind) {
    const meta=await this.cmd(`SIZE ${kind}`);
    check(/^\d{1,5} \d{1,10}$/.test(meta));
    const [size,sum]=meta.split(' ').map(Number);
    check(kind==='C'?size===512:size<=12316);
    const result=new Uint8Array(size);
    for(let offset=0;offset<size;offset+=128) {
      const part=fromHex(await this.cmd(`READ ${kind} ${offset}`));
      check(part.length===Math.min(128,size-offset));
      result.set(part,offset);
    }
    check(crc32(result)===sum,'Readback checksum mismatch. Reconnect to check what was saved.');
    return result;
  }
  async write(kind,bytes,progress=()=>{}) {
    if (kind==='C') unpack(bytes);
    else if (kind==='A') readPicture(bytes);
    else {
      check(kind==='F' && bytes.length>=65536 && bytes.length<=3342336 && bytes[0]===233 && bytes[1]>0 && bytes[1]<=16 &&
        bytes[12]===9 && !bytes[13] && new DataView(bytes.buffer,bytes.byteOffset).getUint32(32,true)===0xabcd5432 &&
        new TextDecoder().decode(bytes).includes(MODEL),'Choose a compatible Rev 1.1 S3 player application image (not a merged image).');
    }
    try {
      await this.cmd(`BEGIN ${kind} ${bytes.length} ${crc32(bytes)}`);
      for (let offset=0;offset<bytes.length;offset+=128) {
        const part=bytes.subarray(offset,offset+128);
        const ack=await this.cmd(`PART ${offset} ${asHex(part)}`);
        check(ack===String(offset+part.length),'Unexpected acknowledgement. Transfer stopped.');
        progress(offset+part.length,bytes.length);
      }
      const ack=await this.cmd('END');
      if (kind==='F') check(ack==='REBOOT','Firmware completion was not confirmed.');
      else check(ack==='' && equal(bytes,await this.read(kind)),'Write not verified. Reconnect and read the badge.');
    } catch(e) { try { await this.cmd('ABORT'); } catch {} throw e; }
  }
  async contacts(progress) {
    await this.cmd('BOOK');
    const {count}=await this.stats();
    const people=[];
    for(let i=0;i<count;i++) {
      people.push(contact(await this.cmd(`CARD ${i}`)));
      progress(i+1,count);
    }
    return people;
  }
  async disconnect() {
    try { await this.cmd('CLOSE'); } finally { await this.close(); }
  }
}
