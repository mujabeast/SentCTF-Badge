import {Client,openPort,supported,connectionError,pack,unpack,fields,shared,channels,teams,roles,check,exportBook,asHex,fromHex,readPicture,VERSION,MODEL} from './serial.js';
import {simulator} from './device.js';
const $=selector=>document.querySelector(selector);
const view=$('#view');
const session={client:null,p:null,stats:null,backup:null,dirty:false,artDirty:false,book:null,art:null,busy:false,sim:null};
let cleanup,routeSerial=0,simPromise;
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const head=(title,text='')=>`<div class="head"><h1>${title}</h1>${text?`<p>${text}</p>`:''}</div>`;
const go=(url,title,desc)=>`<a class="go" href="#${url}"><span>${title}<small>${desc}</small></span></a>`;
function notice(text='',error=false) {
  $('#message').hidden=!text;
  $('#progress').hidden=true;
  $('#notice').textContent=text;
  $('#message').classList.toggle('error',error);
}
function progress(n,total) {
  const bar=$('#progress');
  bar.hidden=false;
  bar.max=total;
  bar.value=n;
}
function ask(title,text,yes='Continue') {
  const d=$('#confirm');
  d.returnValue='no';
  d.querySelector('h2').textContent=title;
  d.querySelector('p').textContent=text;
  d.querySelector('[value=yes]').textContent=yes;
  return new Promise(resolve=>{
    d.onclose=()=>resolve(d.returnValue==='yes');
    d.showModal();
  });
}
function linkState() {
  const {client,stats,busy}=session;
  $('#connect').textContent=client?'Disconnect':'Connect badge';
  $('#connect').disabled=busy;
  $('#usb-state').classList.toggle('live',!!client);
  $('#usb-state').textContent=client ? 'Connected · '+client.version+(stats && stats.battery>=0 ? ` · ${stats.battery}%`:'') : 'Not connected';
  for (const b of document.querySelectorAll('[data-usb]')) b.disabled=busy || !client;
}
async function run(fn) {
  if (session.busy) return;
  session.busy=true;
  linkState();
  try { await fn(); }
  catch(e) { notice(connectionError(e),true); }
  finally { session.busy=false; linkState(); }
}
function download(filename,content,type='application/octet-stream') {
  const a=document.createElement('a');
  a.href=URL.createObjectURL(content instanceof Blob ? content : new Blob([content],{type}));
  a.download=filename;
  a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),10000);
}
function leave() {
  session.client=null;
  session.stats=null;
  session.book=null;
  session.backup=null;
  linkState();
  if ($('#book')) $('#book').replaceChildren();
}
async function connect() {
  if (session.client) {
    const client=session.client;
    leave();
    await client.disconnect();
    notice('Disconnected. Local edits remain in this tab.');
    return render();
  }
  let client;
  try {
    client=await openPort(notice,()=>{
      leave();
      notice('USB disconnected. Check power and reconnect to verify the saved data.',true);
      render();
    });
    notice('Identifying the player badge. Hold BACK to return home.');
    const p=await client.connect();
    const stats=await client.stats();
    const keep=session.dirty && await ask('Keep unsaved edits?',
      'Keep the local draft to review it against this badge. Cancel loads the connected profile instead. Nothing will be written yet.','Keep edits');
    session.client=client;
    session.stats=stats;
    session.backup={...p};
    if (!keep) { session.p=p; session.dirty=false; }
    try { session.sim?.apply(session.p); }
    catch { /* The invalid local draft stays editable; no bytes were sent. */ }
    notice(stats.disk ? 'Connected. Review changes before saving.' : 'Storage is offline. Do not erase the badge.',!stats.disk);
    if (['#start','#main',''].includes(location.hash)) location.hash='profile';
    else await render();
  } catch(e) {
    if (client) await client.close();
    leave();
    throw e;
  }
}
async function save() {
  const p={...session.p};
  const data=pack(p);
  notice('Sending profile…');
  const client=session.client;
  check(client && session.stats?.disk,'Reconnect a badge with working storage before saving.');
  await client.write('C',data,progress);
  session.backup=p;
  if (JSON.stringify(p)===JSON.stringify(session.p)) session.dirty=false;
  notice('Profile written and verified on the badge.');
  if ($('#save-status')) $('#save-status').textContent=session.dirty?'Further edits not saved':'Verified on badge';
}
function startPage() {
  view.innerHTML=`<div class="stage-layout start"><figure id="device"></figure><section class="welcome">
    <h1>Your SentCTF badge</h1>
    <p>A wearable name tag for NTU Sentinels. Try the buttons on the lion, or connect your own badge.</p>
    <h2>First connection</h2>
    <ol class="steps">
    <li><b>Turn the badge on.</b><span>Slide the rear switch to ON. Connect a USB-C data cable to your laptop.</span></li>
    <li><b>Choose Connect badge above.</b><span>In desktop Chrome or Edge, select the Espressif USB serial port. Press OK on your badge.</span></li>
    <li><b>Set your name and public links.</b><span>Save to badge, then confirm on the OLED. Your details stay on your devices.</span></li></ol>
    <div class="line" style="margin:19px 0 23px"><a href="#manual/usb">Connection help</a></div>
    ${go('profile','Personalise your badge','Name, QR codes, lion and display')}
    ${go('simulator','Try the simulator','Explore the menus or swap cards with a second lion')}
    ${go('manual','Read the user guide','Charging, navigation and event activities')}
    </section></div>`;
  session.sim.stage($('#device'));
}
function simPage(pair) {
  const sim=session.sim;
  sim.pair(pair);
  view.innerHTML=`${head('Simulator','Real menu and game code, running locally. No USB actions, live sensors, real radio traffic or challenge answers.')}
    <div class="line" style="margin-bottom:18px"><a class="button" href="#simulator${pair?'':'/pair'}">${pair?'One badge':'Add a second badge'}</a>
    <button id="pause">Pause</button><button id="advance">Skip 30 s</button><button id="restart">Power cycle</button><button id="reset">Reset simulator</button></div>
    <div class="${pair?'pair devices':'stage-layout'}"><figure id="device"></figure>${pair?'<figure id="second"></figure>':''}
    <div class="stack" ${pair?'hidden':''}><h2>At home</h2><dl class="data"><dt>UP</dt><dd>Default QR, then cycle with UP or DOWN</dd><dt>DOWN</dt><dd>Swap a public card</dd><dt>OK</dt><dd>Browse applications</dd><dt>BACK</dt><dd>Go back, or hold for home</dd></dl>
    <p>Press the virtual buttons, use arrow keys, Enter and Escape, or touch and hold. The first press wakes a sleeping badge. Simulator edits and scores last for this tab only.</p>
    <div>${go('profile/display','Change the home screen','Try the lion or a rotating layout')}${go('apps','Application guide','Controls and hardware requirements')}</div></div></div>
    ${pair?'<h2 style="margin:22px 0 8px">Swap cards</h2><p>At both home screens choose DOWN. Compare the four digits, then press OK on each badge. You can also try IR Duel, Rock Paper Claw and Spark Tag. The paired simulators relay only local game and exchange packets.</p>':''}`;
  sim.stage($('#device'),{i:0,zoom:!pair});
  if (pair) sim.stage($('#second'),{i:1});
  $('#pause').onclick=e=>{const stop=e.target.textContent==='Pause'; sim.pause(stop); e.target.textContent=stop?'Resume':'Pause';};
  $('#advance').onclick=()=>sim.advance(30);
  $('#restart').onclick=()=>{sim.restart(0); if (pair) sim.restart(1);};
  $('#reset').onclick=async()=>{
    if (!await ask('Reset the simulator?','Clear the virtual contacts, scores and settings on both simulators. This does not erase your physical badge or draft.','Reset')) return;
    sim.detach();
    sim.restart(0,true);
    sim.restart(1,true);
    simPage(pair);
  };
}
const layouts=['Conference','Companion','Networking QR','My artwork','Status','Rotate'];
const looks=['Original','Sleepy','Happy','Headphones','Sunglasses','CTF flag','Laptop','Crown','Hoodie','Heart','Determined','Celebration'];
const moods=['Friendly','Sleepy','Chaotic','Curious','Competitive','Shy','Playful','Serious'];
const fieldNames=['Display name','Team name','Short status','GitHub URL','LinkedIn URL','Telegram URL','Personal website','Custom URL'];
const tabNames={identity:'Profile',links:'Sharing',display:'Display',lion:'Lion',power:'Power & LEDs'};
function profilePage(tab) {
  if (!Object.hasOwn(tabNames,tab)) tab='identity';
  const p=session.p;
  const select=(key,label,options)=>`<label>${label}<select name="${key}">${options.map((v,i)=>`<option value="${i}" ${p[key]===i?'selected':''}>${v}</option>`).join('')}</select></label>`;
  const checkbox=(key,label,bit=0)=>`<label class="check"><input name="${key}" data-bit="${bit}" type="checkbox" ${bit ? (p[key]&bit?'checked':'') : p[key]?'checked':''}>${label}</label>`;
  function field(i) {
    const key=shared[i];
    return `<div class="entry"><label>${fieldNames[i]}<input type="text" name="${key}" value="${esc(p[key])}" maxlength="${fields[key]}" placeholder="${i>=3?'https://':'Optional'}" spellcheck="false" autocomplete="off"></label>${checkbox('share',`<span aria-hidden="true">Share</span><span class="sr">Share ${fieldNames[i]}</span>`,1<<i)}</div>`;
  }
  const contents={
    identity:`<h2>Identity</h2><div class="pair fields"><label>Handle<input name="handle" maxlength="10" required value="${esc(p.handle)}" autocomplete="off"></label>${select('team','Team colour',teams)}</div>
      <p class="hint">Your handle, team colour, badge ID and role travel with every accepted card. Use a nickname. Select Share to add optional fields.</p>${field(0)}${field(1)}${field(2)}
      <p class="hint">Unshared text can still appear on your display. Use printable English characters, without |.</p><a href="#profile/links">Set public links and QR</a>`,
    links:`<h2>QR & public card</h2>${select('primary','Default QR on UP',channels)}${[3,4,5,6,7].map(field).join('')}
      <p class="hint">Only shared links appear in the QR list. Up to 72 characters per link. Short links of 17 bytes or less use larger pixels. Longer codes need a close scan. Review every URL before sharing.</p>`,
    display:`<h2>Home screen</h2>${select('layout','Layout',layouts)}<div id="rotation" class="stack sm" ${p.layout!==5?'hidden':''}>
      ${layouts.slice(0,5).map((label,i)=>checkbox('screens',label,1<<i)).join('')}<label>Seconds per screen<input type="number" name="interval" value="${p.interval}" min="3" max="120"></label></div>
      <div class="pair">${select('contrast','OLED brightness',['Lowest','Low','Medium','Bright','High','Maximum'])}${select('panel','OLED controller',['Build default','SSD1306','SH1106'])}</div>
      <p class="hint">Choose the controller printed on your plug-in display module. An I²C address alone cannot identify it. A wrong setting may blank the screen.</p>
      ${go('art','Create artwork','Edit or import a 128 × 64 image')}${go('profile/lion','Set the screensaver','Choose a companion, mood or idle artwork')}`,
    lion:`<h2>Pocket Sentinel</h2><div class="pair">${select('costume','Lion',looks)}${select('mood','Personality',moods)}${select('cadence','Motion',['Still','Occasional','Normal','Frequent'])}${select('idle','Idle timeout',['Off','15 seconds','30 seconds','1 minute','2 minutes','5 minutes'])}</div>
      ${select('saver','When idle',['Show lion','Show artwork','Alternate lion and home'])}${checkbox('showName','Keep my name beside the lion')}${checkbox('react','React to badge events and battery level')}
      <p class="hint">The preview shows your companion. Set Companion in Display for a permanent home screen. The idle timer runs at home; it never interrupts a game.</p>
      <span class="hint" id="idle-info"></span>
      <button type="button" id="idle">Preview inactivity</button>`,
    power:`<h2>Power & LEDs</h2>${select('power','Power profile',['Conference','Everyday','Battery saver'])}${select('timeout','Sleep after',['1 minute','2 minutes','5 minutes','10 minutes','Off'])}
      <p class="hint" id="sleep-info"></p><div class="pair">${select('led','LED level',['Off','1','2','3','4','5'])}${select('effects','Pattern',['Steady','Pulse','Chase'])}</div>
      ${checkbox('ir','Enable infrared')}${checkbox('ble','Enable Bluetooth features')}${checkbox('clock','Accept public event clock broadcasts')}
      <p class="hint">Radios run on demand. Sleep turns the display and LEDs off. Low battery can override these settings.</p><a href="#develop/10">Program your own LED animation</a>`
  };
  view.innerHTML=`<div class="head split"><h1>My badge</h1><span class="muted">${session.client?'Editing a local copy of the connected profile':'Local draft · not connected'}</span></div>
    <div class="stage-layout"><figure id="device"></figure><section><div class="tabs">${Object.entries(tabNames).map(([k,label])=>`<a href="#profile/${k}" ${k===tab?'aria-current="page"':''}>${label}</a>`).join('')}</div>
    <form class="stack" id="profile" autocomplete="off">${contents[tab]}<small id="budget"></small><span role="alert" id="invalid" class="warn"></span></form>
    <div class="editor-actions"><span id="save-status" class="hint"></span><div class="line"><button id="rollback">Revert</button><button id="save" class="primary">${session.client?'Save to badge':'Save draft file'}</button></div></div></section></div>`;
  const sim=session.sim;
  sim.stage($('#device'),{highlight:tab==='power'?'leds':'oled',zoom:true,active:false});
  function preview() {
    $('#save-status').textContent=session.dirty?'Unsaved changes':session.client?'Read from badge':'Preview only';
    $('#budget').textContent=['identity','links'].includes(tab)?`${shared.reduce((sum,k,i)=>sum+((p.share>>i)&1 ? p[k].length : 0),0)} / 168 public characters`:'';
    if ($('#sleep-info')) {
      const minutes=[1,2,5,10,0][p.timeout]*(p.power===0?6:1);
      $('#sleep-info').textContent=p.power===2?'Battery saver forces one minute of idle time and reduces brightness.':(minutes?`Effective sleep timeout: ${minutes} min.`:'Automatic sleep disabled. Use Sleep from the menu to protect the OLED.')+(p.power===0?' Conference extends the selected timer sixfold.':'');
      $('[name=timeout]').disabled=p.power===2;
    }
    if ($('#rotation')) $('#rotation').hidden=p.layout!==5;
    if ($('#idle')) {
      const seconds=[0,15,30,60,120,300][p.idle];
      const limit=p.power===2 ? 60 : [60,120,300,600,0][p.timeout]*(p.power===0 ? 6 : 1);
      $('#idle').disabled=!seconds;
      $('#idle-info').textContent=!seconds?'The idle screen is off.':
        (limit && seconds>=limit)?'The badge will sleep first. Choose an earlier idle timeout or extend Sleep after under Power & LEDs.':
        p.saver===1 && !session.art ? 'This preview has no picture yet. Read or create one in Artwork.':'';
    }
    try {
      pack(p);
      sim.apply(tab==='lion'?{...p,layout:1}:p);
      if (tab==='links') sim.m.button(0,0);
      $('#invalid').textContent='';
      $('#save').disabled=false;
    } catch(e) { $('#invalid').textContent=e.message; $('#save').disabled=true; }
  }
  preview();
  $('#profile').onsubmit=e=>e.preventDefault();
  $('#profile').oninput=e=>{
    const {name,type,value,checked,dataset}=e.target;
    const bit=Number(dataset.bit);
    p[name]=type==='checkbox' ? (bit ? ((p[name]&~bit)|(checked?bit:0)) : Number(checked)) : type==='text'?value:Number(value);
    session.dirty=true;
    preview();
  };
  if ($('#idle')) $('#idle').onclick=()=>{
    try {
      sim.apply(p);
      sim.advance([0,15,30,60,120,300][p.idle]+1);
    } catch (err) { notice(err.message,true); }
  };
  $('#rollback').onclick=async()=>{
    if (session.dirty && !await ask('Discard your profile edits?','Return to the last profile read from the badge, or the initial simulator profile.','Discard')) return;
    session.p={...(session.backup||session.defaults)};
    session.dirty=false;
    render();
  };
  $('#save').onclick=()=>run(async()=>{
    if (!session.client) { pack(p); download('sentctf-profile.json',JSON.stringify({format:2,profile:p},null,2),'application/json'); notice('Local file created. Open it later under Firmware, even when offline.'); return; }
    if (p.panel!==session.backup?.panel && !await ask('Change OLED controller?','Confirm the module type before saving. An incompatible controller can leave the OLED blank.','Use this controller')) return;
    await save();
  });
  return ()=>{try { sim.apply(p); } catch { /* retain last valid simulator frame */ }};
}
function peoplePage() {
  view.innerHTML=`<section class="reader">${head('Contacts','Read the contacts you collected with DOWN. They stay in memory in this tab until you disconnect.')}
    ${session.client?'':'<p>Connect your badge to load its address book. <a href="#simulator/pair">Practice swapping cards</a></p>'}
    <div class="line"><button class="primary" id="load-book" data-usb>Read contacts</button><button id="csv">Export CSV</button><button id="vcf">Export vCard</button><button id="clear" class="danger" data-usb>Clear all</button></div>
    <p class="hint">Ask before exporting or sharing someone else’s information. Links are displayed as text. Do not trust a link based on a badge name alone.</p><div id="book"></div></section>`;
  function list() {
    $('#csv').disabled=$('#vcf').disabled=!session.book?.length;
    const node=$('#book');
    node.replaceChildren();
    if (!session.book) return;
    const summary=document.createElement('h2');
    summary.textContent=`${session.book.length} saved`;
    node.append(summary);
    session.book.forEach((c,index)=>{
      const row=document.createElement('div');
      row.className='person';
      row.innerHTML=`<div><h3></h3><p></p></div><button class="danger" data-usb>Remove</button>`;
      row.querySelector('h3').textContent=[c.name,c.handle].filter(Boolean).join(' / ');
      row.querySelector('p').textContent=[c.teamName,c.team,c.role,c.status].filter(Boolean).join(' · ');
      shared.slice(3).forEach((k,i)=>{
        if (!c[k]) return;
        const url=document.createElement('p');
        url.textContent=`${channels[i+1]}: ${c[k]}`;
        row.firstElementChild.append(url);
      });
      row.querySelector('button').onclick=()=>run(async()=>{
        if (!await ask('Remove this contact?',c.handle+' will be removed from your badge.','Remove')) return;
        await session.client.cmd(`REMOVE ${index} ${c.id}`);
        session.book.splice(index,1);
        list();
        notice('Badge confirmed removal.');
      });
      node.append(row);
    });
  }
  $('#load-book').onclick=()=>run(async()=>{
    session.book=await session.client.contacts(progress);
    list(); notice('Contacts read.');
  });
  $('#clear').onclick=()=>run(async()=>{
    if (!session.book) return notice('Read your contacts first so you can back them up.',true);
    if (!await ask('Clear your entire address book?','This cannot be undone. Confirm with UP on your physical badge.','Clear all')) return;
    await session.client.cmd('CLEAR');
    check((await session.client.stats()).count===0);
    session.book=[]; list(); notice('The badge reports an empty address book.');
  });
  for (const type of ['csv','vcf']) $('#'+type).onclick=()=>download('sentctf-contacts.'+type,exportBook(session.book,type==='vcf'),type==='csv'?'text/csv':'text/vcard');
  list();
}
function firmwarePage() {
  const {stats,client}=session;
  const health=stats?`<dt>Battery</dt><dd>${stats.battery<0?'Unavailable':`${stats.battery}% · ${stats.mv} mV`}</dd><dt>Storage</dt><dd>${stats.disk?'Online':'Unavailable'}</dd><dt>OLED address</dt><dd>${stats.oled?'0x'+stats.oled.toString(16):'Not detected'}</dd><dt>Free heap</dt><dd>${stats.heap} bytes</dd><dt>Saved cards</dt><dd>${stats.count}</dd>`:'';
  view.innerHTML=`<section class="reader">${head('Firmware','Use My badge for settings and Artwork for images. Neither requires reinstalling the operating system.')}
    <dl class="data"><dt>Connected version</dt><dd>${client?esc(client.version):'Not connected'}</dd><dt>Local release</dt><dd>${VERSION} · candidate, not hardware qualified</dd>${health}</dl>
    <div class="line"><button id="refresh" data-usb>Refresh health</button></div>
    <details><summary>Release notes</summary><p>Studio protocol 2, profile sharing, animation storage, power modes and companion layouts. Existing player journals migrate on the first save. Use the same air protocol on badges and beacons. Older builds cannot read the migrated journal.</p></details>
    <h2>Backup and restore</h2><p>Download your profile and any artwork as an unencrypted local file. Contacts are <a href="#people">exported separately</a>. This file does not contain organisers’ data, radio bonds, remote records, achievements or game progress.</p>
    <div class="line"><button id="backup" data-usb>Back up badge</button><button id="restore">Open local backup</button><input id="json" type="file" accept=".json" hidden></div>
    <h2>Install a player update</h2><p>Obtain the official application image and digest from NTU Sentinels. This page does not fetch releases or verify the publisher. Only install a trusted player image on Rev 1.1. Select the application alone, not a complete flash dump. Connect stable power and stay on this page.</p>
    <div class="stack"><label>Application image<input id="image" type="file" accept=".bin"></label><label>Published SHA-256 digest<input id="digest" spellcheck="false" maxlength="64" autocomplete="off"></label><div><button id="flash" data-usb>Verify and install</button></div></div>
    <h2>Manual installation and recovery</h2><p>For an empty board, a pre-Studio build or an interrupted first install, use <a href="#develop/setup">PlatformIO</a>. Close Studio, hold BOOT, tap RESET, release BOOT and choose the new USB port. Upload the badge environment, then tap RESET. Do not erase flash or upload a filesystem.</p>
    <p>If the screen is blank after a panel change, hold UP and DOWN together while resetting to try the alternate driver. Check the module pin order with power off.</p>
    <h2>Reset player data</h2><p>Deletes profile, artwork, contacts, learned commands, preferences, scores and achievements. Keeps the badge ID, event pack and OS Bluetooth bonds. This is not a forensic wipe.</p>
    <div class="line"><button class="danger" id="factory" data-usb>Reset player data</button></div></section>`;
  $('#refresh').onclick=()=>run(async()=>{session.stats=await client.stats(); await render();});
  $('#backup').onclick=()=>run(async()=>{
    const p=unpack(await client.read('C'));
    const data=await client.read('A');
    if (data.length) readPicture(data);
    download('sentctf-backup.json',JSON.stringify({format:2,profile:p,art:asHex(data)},null,2),'application/json');
    notice('Verified profile and artwork downloaded.');
  });
  $('#restore').onclick=()=>$('#json').click();
  $('#json').onchange=e=>run(async()=>{
    const file=e.target.files[0];
    if (!file) return;
    check(file.size<=32000,'Backup too large.');
    const contents=JSON.parse(await file.text());
    check(contents?.format===2 && contents.profile,'Unknown backup format.');
    const p=unpack(pack(contents.profile));
    const data=fromHex(contents.art??'');
    if (data.length) readPicture(data);
    if (!await ask('Load this backup?',`Replace the local draft with ${p.handle}. ${data.length?'Includes artwork. ':''}Review before saving to your badge.`,'Load draft')) return;
    session.p=p;
    session.dirty=true;
    if (data.length) {
      session.art=data;
      session.artDirty=true;
      session.sim.preview(data);
    }
    location.hash='profile';
    notice(data.length?'Draft loaded. Save the profile and send artwork separately from Artwork.':'Draft loaded. Review and save to badge.');
  });
  $('#factory').onclick=()=>run(async()=>{
    if (!await ask('Erase player data?','Back up first. Press UP on your badge to erase, BACK to cancel.','Request reset')) return;
    await client.cmd('RESET PLAYER');
    session.p=unpack(await client.read('C'));
    session.backup={...session.p};
    session.book=session.art=null;
    session.artDirty=session.dirty=false;
    session.stats=await client.stats();
    session.sim.restart(0,true);
    session.sim.apply(session.p);
    notice('Badge confirmed player reset.');
    await render();
  });
  $('#flash').onclick=()=>run(async()=>{
    check(stats?.disk,'Storage offline. Inspect this badge before a firmware change.');
    check(stats.battery<0 || stats.battery>8,'Battery too low. Recharge and refresh health before installing.');
    const f=$('#image').files[0];
    check(f && f.size>=65536 && f.size<=3342336,'Choose a player application image.');
    const bytes=new Uint8Array(await f.arrayBuffer());
    const sum=asHex(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)));
    check(sum===$('#digest').value.trim().toLowerCase(),'Digest mismatch. Obtain the expected SHA-256 from a trusted release.');
    if (!await ask('Install this firmware?',`Install ${f.name} into the inactive slot? Back up first. Do not unplug during installation.`,'Install')) return;
    notice('Sending firmware. Do not unplug or navigate away.');
    await client.write('F',bytes,(n,total)=>{progress(n,total);$('#notice').textContent=`Writing firmware: ${Math.floor(100*n/total)}%. Do not unplug.`;});
    notice('Badge accepted the image. Disconnect, tap RESET and reconnect to check the new version.');
  });
}
function choosePart(k,explore) {
  if (!explore && k==='oled') location.hash='profile/display';
  else if (!explore && k.startsWith('led')) location.hash='profile/power';
  else location.hash='hardware/'+k;
}
const helpers={session,$,view,run,notice,progress,esc,ask,head,go,download,save,linkState};
async function render() {
  const serial=++routeSerial;
  cleanup?.();
  cleanup=null;
  session.sim?.detach();
  const [section='start',tab='']=(location.hash.slice(1)||'start').split('/');
  for (const a of document.querySelectorAll('#rail a')) {
    if (a.hash==='#'+section) a.setAttribute('aria-current','page');
    else a.removeAttribute('aria-current');
  }
  $('#rail').classList.remove('visible');
  $('#nav-toggle').setAttribute('aria-expanded','false');
  try {
    if (!session.sim) {
      simPromise??=simulator(choosePart);
      session.sim=await simPromise;
      session.p??=session.sim.profile();
      session.defaults??={...session.p};
    }
    if (serial!==routeSerial) return;
    if (section==='start' || section==='main') startPage();
    else if (section==='profile') cleanup=profilePage(tab);
    else if (section==='simulator') simPage(tab==='pair');
    else if (section==='people') peoplePage();
    else if (section==='firmware') firmwarePage();
    else if (section==='art') {
      const edit=await import('./edit.js');
      if (serial!==routeSerial) return;
      cleanup=edit.artwork(helpers);
    } else {
      const guide=await import('./guide.js');
      if (serial!==routeSerial) return;
      await guide.show(section,tab,helpers);
    }
    linkState();
    window.scrollTo(0,0);
    document.title=($('#view h1')?.textContent||'SentCTF')+' | SentCTF Badge Studio';
  } catch(e) {
    view.innerHTML='<h1>Unable to load this view</h1><p>Serve Studio over HTTPS or localhost, then refresh.</p>';
    notice(e.message,true);
    console.error(e);
  }
}
$('#dismiss').onclick=()=>notice();
$('#connect').onclick=()=>run(connect);
$('#nav-toggle').onclick=e=>{e.currentTarget.setAttribute('aria-expanded',String($('#rail').classList.toggle('visible')));};
$('#rail').onclick=()=>{ $('#rail').classList.remove('visible'); $('#nav-toggle').setAttribute('aria-expanded','false'); };
window.addEventListener('hashchange',()=>{render(); $('#main').focus({preventScroll:true});});
window.addEventListener('beforeunload',e=>{if (session.dirty || session.artDirty || session.busy) {e.preventDefault(); e.returnValue=true;}});
window.addEventListener('pagehide',()=>session.client?.close());
document.addEventListener('click',e=>{
  if (e.target.closest('.skip')) {
    e.preventDefault();
    $('#main').focus();
    return;
  }
  if (session.busy && e.target.closest('a[href^="#"]')) { e.preventDefault(); notice('Finish the USB operation or cancel on the badge first.'); }
});
if (!supported()) notice('Editing offline. To connect, use desktop Chrome or Edge over HTTPS or localhost.');
if ('serviceWorker' in navigator && !['localhost','127.0.0.1'].includes(location.hostname)) navigator.serviceWorker.register('./worker.js').catch(()=>notice('Offline cache unavailable. Keep this tab open.'));
render();
