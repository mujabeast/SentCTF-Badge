import {core,draw,parts,onBack,carrier} from './device.js';
import {pack,VERSION} from './serial.js';

const buttons='The four front keys are active low. UP is above, DOWN below, BACK left and OK right. The firmware waits for stable input for 22 ms. Short BACK acts on release; hold it for 900 ms to return home.';
const led='The three WS2812B-MINI-V6 pixels are daisy chained from GPIO 7 through R14. Each consumes a GRB word and passes the rest on. Their supply is the switched rail, not a spare GPIO. Use low brightness and avoid full white at high current.';
const hardware={
  cpu:['U1 · ESP32-S3-WROOM-1-N8','The module runs your badge software and handles 2.4 GHz Wi-Fi and Bluetooth LE. It has 8 MB of flash and no PSRAM. The radio antenna is at the bottom. Keep batteries and metal away from it.','develop/setup'],
  oled:['J3 · 1.3″ OLED','This blue plug-in display has 128 × 64 monochrome pixels. With the screen facing you and pins at the top, read left to right: VDD (3.3 V), GND, SCK (SCL, GPIO 9), SDA (GPIO 8). Check before fitting with power off. A reversed supply can damage the module.','profile/display'],
  receiver:['U6 · IRM-H638T/TR2','This eye receives approximately 38 kHz infrared light. The output on GPIO 5 is active low. It sees pulse envelopes, not camera images, colours or precise carrier frequency. Sunlight and reflective surfaces can interfere.','apps/infrared'],
  ir:['D5 · IR26-21C/L110/TR8','The opposite eye sends 940 nm pulses through Q1, an MMBT3904 driven by GPIO 4, and the 47 ohm R16. Leave pulse timing to the existing driver. Do not drive continuously or point directly at eyes.','apps/infrared'],
  strap:['H1 and H2 · 4 mm lanyard holes','Use a breakaway lanyard with nonconductive loops. Check the board edges for burrs and keep metal clips off the component pads.','manual'],
  uart:['J5 · unpopulated UART','Pins 1 to 4: 3.3 V, GND, TX GPIO 43 and RX GPIO 44. Not USB or RS-232. Use a common ground and a 3.3 V adapter with TX and RX crossed. Leave adapter power disconnected. The production BOM does not include an installed J5 header.','apps/tools'],
  switch:['SW3 · slide switch','SW3 controls the gate of Q2, an AO3401A load switch. It feeds VSW, then the LEDs and 3.3 V regulator. OFF does not isolate the charger or the cell. Charging can continue with the badge off.','manual/power'],
  battery:['J2 · 2-pin JST-PH','Supply a protected single-cell LiPo only. Pin 1 is positive. A matching plug does not guarantee polarity. Get an organiser to verify it before connection. Q3 provides reverse protection, not cell protection. Do not pull the wires.','manual/power'],
  pack:['Cell mounting area','The printed rectangle indicates where the protected pouch cell belongs. The cell is not a soldered component. Secure it without pinching the leads or covering the ESP antenna; avoid pressure and sharp objects. Do not bend, puncture or use a swollen cell.','manual/power'],
  usb:['J1 · TYPE-C-31-M-12','USB-C supplies 5 V and native USB data. CC1 and CC2 each have 5.1 kΩ pull-downs. GPIO 19 is D−, GPIO 20 is D+. One connection carries CDC serial and explicitly triggered HID reports in the player build. Use a data cable.','manual/usb'],
  qwiic:['J4 · 1 mm JST-SH','This connector shares the display and gauge bus. Pins 1 to 4: GND, 3.3 V through F1 and bridged JP1, SDA, SCL. The 200 mA PTC is protection, not a promise of available current. Use a low-current 3.3 V accessory and avoid address conflicts.','develop/18'],
  gauge:['U5 · MAX17048G+T10','The gauge is powered by the battery and reports voltage and estimated charge at 0x36 over I²C. No reading is shown if unavailable. It cannot tell the ESP whether the charger is actively charging.','develop/17'],
  charge:['U3 · BQ24074RGTR','The power-path charger supplies VSYS from USB or the battery, prioritising system load. USB input is designed around a 490 mA limit. R20 is a fixed TS resistor, not a temperature sensor on the pouch. Use the approved cell only.','manual/power'],
  indicator:['D1 · charge indicator','This red LED is wired to the charger status output. It is not one of the programmable pixels. A dark LED is not proof of a full battery. USB presence alone does not prove charging.','manual/power'],
  regulator:['U4 · AP7361C-33E-13','The linear regulator drops VSW to 3.3 V for the ESP32, OLED, IR and expansion bus. It cannot boost a depleted cell. The 1 A component rating is not the available accessory current.','manual/power'],
  reset:['SW1 · RESET','Momentarily pulls the ESP32 enable pin low. Any unsaved state can be lost. Use this only after completing a transfer. Hold BOOT during reset to enter the ROM loader.','firmware'],
  boot:['SW2 · BOOT','GPIO 0 is sampled at reset. Holding it while tapping RESET selects the ROM USB loader, useful when the application cannot start. It is not the front OK button.','firmware'],
  esd:['U2 · USBLC6-2SC6','This protection array shunts electrostatic transients on the USB data pair. R5 and R6 are 22 Ω series resistors. There is no spare UART connection through this chip.','manual/usb'],
  pads:['TP1 to TP8 · test points','For an organiser with a meter: TP1 ground, TP2 USB VBUS, TP3 VBAT, TP4 VSYS, TP5 VSW, TP6 IR transmit, TP7 IR receive, TP8 RGB data. Ground the meter at TP1. Never short adjacent pads or inject a supply here.','develop/setup']
};
for(const [i,k] of ['ok','back','up','down'].entries()) hardware[k]=[`SW${4+i} · ${k.toUpperCase()} on GPIO ${[1,2,6,10][i]}`,buttons,'develop/11'];
for(let i=1;i<=3;i++) hardware['led'+i]=[`D${1+i} · RGB pixel ${i}`,led,'profile/power'];
function hardwarePage(tab,{session,$,view,head}) {
  const active=Object.hasOwn(hardware,tab)?tab:'oled';
  const [part,description,next]=hardware[active];
  view.innerHTML=`${head('Hardware','Select a part on the board or choose it below. These buttons explain the device rather than operating it.')}
    <div class="stage-layout"><figure id="hardware"></figure><section class="reader stack">
    <label>Component<select id="part">${parts.map(([k,title])=>`<option value="${k}" ${k===active?'selected':''}>${title}</option>`).join('')}</select></label>
    <div><h2>${part}</h2><p>${description}</p><p><a href="#${next}">${next.startsWith('develop')?'Programming guide':next.startsWith('profile')?'Open settings':'Operating instructions'}</a></p></div>
    ${active==='oled'?`<div><button id="unplug" aria-pressed="false">Show bare socket</button>
    <details open><summary>Display &amp; fit</summary>
    <img class="module-detail" alt="Four-pin blue module: VDD GND SCK SDA, with pin 1 at the left" src="oled.svg">
    <p>J3 is the socket, not the display. This preview uses a nominal ${carrier.w} × ${carrier.h} mm carrier, ${carrier.pitch} mm pin spacing and a ${carrier.activeW} × ${carrier.activeH.toFixed(2)} mm lit area. The carrier is not a measured part. Check header height, button access and LED clearance on the first assembly.</p>
    <p>The player build defaults to SH1106. The schematic labels the display SSD1306. Both drivers support I²C at 0x3C or 0x3D. An address scan does not identify the controller. If columns are offset, try the other driver in Display. Hold UP and DOWN through RESET to switch without a working screen.</p>
    <p><a href="https://www.lcdwiki.com/1.3inch_IIC_OLED_Module_SKU:MC130VX">Reference module</a> · <a href="https://www.lcdwiki.com/images/d/d5/1.3OLED_Size.png">Mechanical drawing</a>. Use the drawing for size only. Its power pins are reversed compared with this badge.</p></details></div>`:''}
    <div><h2>Rev 1.1 connections</h2>
    <table><thead><tr><th>GPIO</th><th>Signal</th><th>Connection</th></tr></thead><tbody>${[
      ['0 / EN','Boot / reset','SW2 / SW1'],['1 / 2','OK / BACK','SW4 / SW5'],['4 / 5','IR TX / RX','Q1, D5 / U6'],['6 / 10','UP / DOWN','SW6 / SW7'],['7','GRB data','D2 → D3 → D4'],['8 / 9','I²C SDA / SCL','J3, J4, U5'],['19 / 20','USB D− / D+','R5 / R6 to U2'],['43 / 44','UART TX / RX','J5 pins 3 / 4']
    ].map(row=>'<tr>'+row.map(v=>`<td>${v}</td>`).join('')+'</tr>').join('')}</tbody></table></div>
    <p>Use 3.3 V logic only. The remaining unassigned module pads are not a general-purpose expansion header. The supported expansion points are J4 and the unpopulated J5. Avoid 0x36, the fitted display address and 0x42 when using the event station. R12 and R13 pull the shared bus high through 4.7 kΩ.</p>
    <details><summary>Board sources and datasheets</summary><p>The two views use the supplied JLCPCB PCBA colour previews registered to the production routing outline, pads, BOM and CPL. Components are drawn symbols, not an inspection photograph. Rails have been removed digitally. The silkscreen is not a colour proof. Nets were checked against the Rev 1.1 schematic and probe data.</p>
    <ul>${[
      ['ESP32-S3-WROOM-1','https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf'],['MAX17048','https://www.analog.com/en/products/max17048.html'],['BQ24074','https://www.ti.com/product/BQ24074'],['AP7361C','https://www.diodes.com/assets/Datasheets/AP7361C.pdf'],['USBLC6-2SC6','https://www.st.com/en/protections-emi-filters/usblc6-2sc6.html'],['Everlight IR parts','https://www.everlight.com/'],['Worldsemi pixels','https://www.world-semi.com/']
    ].map(([title,url])=>`<li><a href="${url}">${title}</a></li>`).join('')}</ul></details></section></div>`;
  session.sim.stage($('#hardware'),{explore:true,active:false,back:onBack(active),highlight:active});
  $('#part').onchange=e=>location.hash='hardware/'+e.target.value;
  if ($('#unplug')) $('#unplug').onclick=e=>{
    const open=$('#hardware .device').classList.toggle('unplugged');
    e.currentTarget.textContent=open?'Show fitted display':'Show bare socket';
    e.currentTarget.setAttribute('aria-pressed',String(open));
  };
}
const apps={
  meet:['Meet people',[
    ['Swap cards','Share a public profile with another person, with consent.','Two v2 badges with IR enabled.','Press DOWN from home on both badges. Point the lion eyes toward each other. Compare both four-digit codes and press OK on each only if identical. Keep still until both say Card saved.','No match? Move out of direct sunlight. BACK cancels. After 45 seconds choose OK to retry. The link is not encrypted or proof of identity.'],
    ['My contacts','Find someone again after the event.','One previous exchange.','Select a handle and OK. UP cycles details, status and shared channels. OK opens QR. UP or DOWN changes code. OK closes QR. On the detail screen, DOWN then OK removes that card.','BACK cancels deletion. Repeat exchanges update the existing ID. Older cards may contain a handle and just one URL.'],
    ['Nearby badges','Count nearby people who chose to open this mode.','Two or more badges, BLE enabled.','Open Nearby on both. Wait for the count and strongest signal. Move apart and watch the signal change.','Only opt-in broadcasts are counted. Radio strength is not distance. If none appear, check both are still in this room.'],
    ['Quick messages','Send short predefined greetings to an open room.','Two badges in Quick messages.','Choose a phrase with UP or DOWN. Press OK once and wait. Look for the phrase on the other screen.','A queued broadcast does not confirm delivery. Stay close and avoid sending repeatedly.'],
    ['Event beacon','Read a local organiser bulletin.','A live organiser beacon in range.','Open Event beacon, wait for a message and read the display. Enable Beacon clock only if you trust the venue and need a practice clock.','This is not CTFd. The bulletin channel is public and unauthenticated. Use the event site for official announcements.'],
    ['Achievements','Review local milestones from meeting people, play and learning.','Badge only.','Scroll through awards and press OK to see whether you qualify. Play games or swap cards to update progress.','These are local accomplishments, not competition points. Removing contacts can affect contact-based awards.'],
    ['USB export','Copy basic contacts to a terminal without Studio.','Trusted laptop with USB CDC terminal.','Disconnect Studio. Open the serial monitor at 115200. Choose CSV or vCard, then OK. Save the printed block locally. Use Studio Contacts instead for all extended fields.','Cancel with BACK. Close any other app that owns the port and do not leave a terminal log on a shared laptop.']
  ]],
  games:['Games',[
    ['Snake','Collect food and grow without hitting your tail.','Badge only.','Press OK to play. UP and DOWN steer vertically, BACK steers left, OK right. Plan turns before the next tick.','An immediate reversal is ignored. Hold BACK to quit during play.'],
    ['Echo Paws','Train your memory by repeating the light and key sequence.','Badge only.','OK starts a round. Watch until it is your turn, then repeat each of the four keys in order. A correct sequence grows longer.','During playback inputs are ignored. BACK is a game key, so hold it to leave.'],
    ['IR Duel','Play a head-to-head infrared match.','Two aligned badges with IR enabled.','Start on both with OK. Point the IR components at each other, press OK to fire and wait for the cooldown. Watch for hit feedback.','Align components, not your eyes. A missed acknowledgement may mean a blocked path. Avoid direct sunlight.'],
    ['Rock Paper Claw','Choose a move and resolve it with a nearby badge.','Two badges with IR enabled.','Press OK to play, UP or DOWN to select, then OK to lock. Keep the two lions facing until both receive the moves.','If one side is still waiting, check IR and start again together.'],
    ['Pocket Sentinel','See the same XP used by the companion layout.','Badge only.','Open the game and press OK to start if prompted. Press OK to give a treat. Try again after five seconds. Meet people, win games and complete badge challenges to grow from Cub to Guardian.','The level caps at nine and snacks at 99. It is not a separate account or online score.'],
    ['Spark Tag','Pass a virtual spark around a group.','At least two badges in this game.','Start the game together. One player presses UP to take the spark. OK attempts a pass. DOWN shows ranks, DOWN again returns.','Avoid several simultaneous starters. If the spark does not move, bring the badges closer and try again.'],
    ['Cloud Cub','Fly through openings without hitting a wall.','Badge only.','OK starts. Tap UP or OK to lift the cub and release to fall. Aim at the next opening, not the edge.','Short taps are enough. OK after a collision starts another round.'],
    ['Brick Patrol','Clear the bricks by bouncing the ball.','Badge only.','Start with OK. Move the paddle left with UP and right with DOWN. Keep it under the falling ball.','If you lose the ball, OK restarts. Hold a direction for repeated movement.']
  ]],
  tools:['Tools',[
    ['Event link','Check the local event packet path.','Another badge running Event link or an organiser beacon.','Open the tool on both. Press OK to ping and compare received packets with round-trip time.','Use at the event only. Channel 6 traffic and crowds can cause dropped replies. This is not a network scanner.'],
    ['Badge BLE','Check opt-in badge discoverability.','Another badge in Nearby and BLE enabled.','Open Badge BLE. Watch the count and signal, then move the other badge away.','This opens the same badge-only view as Nearby. It will not list everyone’s phone.'],
    ['IR bench','Test the badge-to-badge IR link.','Two badges running this tool, or an organiser beacon.','Point their IR eyes at one another. Press OK and wait for a reply. Swap roles to test both directions.','This uses badge messages. Use Security Lab → IR Analyser for a TV remote.'],
    ['I2C inventory','Check whether an accessory acknowledges its address.','Built-in I²C bus, optional compatible 3.3 V sensor.','Connect accessories with power off. Power up, open the inventory, tap OK to refresh, then UP or DOWN to page.','An ACK does not identify a chip. Disconnect an accessory if the display freezes. Never join devices with conflicting addresses.'],
    ['Serial bridge','Forward USB serial to the debug pads for an authorised bench test.','USB terminal and a correctly wired 3.3 V UART device.','Check J5 pinout first. Close Studio and open a 115200 8N1 terminal. OK enables forwarding, OK stops it.','Studio cannot share the bridge. Stop before unplugging. Never attach a 5 V UART, power lead or RS-232 interface.'],
    ['Logic trace','Inspect slow transitions on SDA and SCL.','USB serial monitor.','Open the tool and press OK for a short capture. Read the USB output.','Not a full-speed I²C decoder or oscilloscope. A quiet trace may simply mean no external activity during the sample.'],
    ['2FA practice','See time-based codes using a public training key.','Trusted practice clock or serial monitor.','Set the badge time with time followed by current Unix seconds on USB. Open the tool and watch the countdown and code change.','Never enrol it with a real account. A reset can lose the clock. This is not a secure authenticator.'],
    ['Data tools','Convert your own text on the device.','Trusted USB serial monitor at 115200.','Disconnect Studio. Open Data tools. Type help, then hex Hello or b64 Hello on a fresh line and read the result.','Use printable short text. Never type passwords. Unknown or malformed commands do not run host commands.'],
    ['Health','Inspect actual gauge, USB, heap and storage status.','Badge, optional laptop.','Open Health. Compare with Firmware → Refresh health while at home or send info in a serial terminal.','A missing gauge is not a 0% battery. If storage is unavailable do not reset or format; seek organiser help.']
  ]],
  security:['Security Lab',[
    ['Sentinel Radar','Observe changes in a Wi-Fi path using CSI, not RSSI.','Consent from everyone present, isolated 2.4 GHz WPA2 router you own, USB terminal.','Keep equipment fixed. In this app send wifi followed by a space, your SSID, a vertical bar and the passphrase. Use only temporary lab credentials. Stay still for at least six seconds and 60 accepted frames. UP or DOWN adjusts sensitivity; hold OK to recalibrate. Hold UP or DOWN for history, OK stops.','No CSI means unknown. Check router ICMP replies and usable OFDM frames. Green means quiet, yellow small change, red a trigger. Not a presence or safety detector.'],
    ['Wi-Fi Tripwire','Demonstrate propagation changes between two consenting badges.','Two fixed badges and permission in a private space.','Select Transmit with UP or DOWN on one, OK to start. On the other select Sense and OK. Enter the displayed code with UP, DOWN and OK per digit. Hold UP to go back. Let the receiver calibrate, then cross the path. Use the radar controls for history and recalibration.','One pair at a time. No router is needed. A blue status or no frames is not a clear path. Stop both sessions after use.'],
    ['BLE Spam Detector','See unusually high or repetitive BLE advertising rates.','BLE enabled.','Open to begin passive measurement. UP and DOWN change the warning level from 20 to 320 reports per second. OK pauses or resumes. Watch for repetition or a sudden rise.','These are observed reports, not identities or evidence of an attack. Ordinary beacons, radio sharing and hash collisions affect results.'],
    ['Wireless Dashboard','Compare nearby packet activity and choose a quieter channel.','BLE enabled for the combined view.','Open the dashboard, wait a full sweep, then use UP or DOWN to see channel counts, BLE history and RSSI bins. OK pauses or resumes.','Channels 1 to 11 are sampled in time. Suggestions compare 1, 6 and 11. This is not a spectrum analyser and does not measure noise energy.'],
    ['USB HID Lesson','See why an unfamiliar keyboard can be risky.','Your own authorised computer, US layout, blank plain-text editor.','Focus the empty editor. Only then select this app. Press OK to review and again within 15 seconds to authorise the fixed message. Watch the countdown. BACK cancels immediately.','Check focus first. Never use a terminal or secret field. No Enter or scripts are sent. Letters already typed cannot be recalled.'],
    ['IoT Playground','Compare a training lamp with and without application authentication.','Two consenting player badges or the dedicated lamp build and trusted USB terminals.','Choose Training lamp on one, OK. On the controller enter the displayed code as in Tripwire. UP or DOWN selects a colour, OK sends it, hold OK sends off. For AUTH have a facilitator provision a fresh classroom key using lampkey and 32 hex digits on the lamp. Press OK on the lamp to change mode. Observe denial, provision the same ephemeral key on the controller and try again.','Only use the dedicated classroom pair. Never reuse real keys. If connection fails exit both, start one pair and compare the new code.'],
    ['IR Analyser','Identify the envelope of a command from your own remote.','Owned IR remote, IR enabled, optional USB monitor.','Aim at U6, press one command and read protocol, bits, address and command. OK freezes. UP and DOWN browse history, hold them to shift the window. Hold OK to export timings over serial.','The display compresses pulse lengths. Common NEC, Sony, Samsung, RC5 and RC6 mode 0 are supported. Unknown frames have no inferred fields. Try again out of sunlight.'],
    ['Lion Portal','Open a Pocket Lion joke on a guest phone. This is an offline Wi-Fi page, not Bluetooth pairing.','Your own phone or a willing guest. No app or account needed.','Press OK to start a private 60-second hotspot. Join the SentCTF network named on the OLED with its temporary key. Open the Wi-Fi sign-in notice and choose Pair for a snack or Not meow. Neither action pairs a device. Press BACK on the badge to stop.','Stay on the network without internet and type http://192.168.4.1/ in a browser if the system window does not appear. Only one guest. Reopen the portal for a fresh key. The simulator does not broadcast.']
  ]],
  remote:['Remote Control',[
    ['Doomscroll','Control a feed without holding your phone.','A paired phone and an app that accepts HID navigation.','Choose arrows, iOS wheel or page keys with UP or DOWN. Hold OK to choose 3, 5, 8, 10, 15, 30 or 60 seconds. OK enters controls. Tap UP or DOWN to navigate. Hold either for volume. OK toggles playback, double OK sends L, hold OK toggles timed scrolling. BACK stops.','L only means Like in apps supporting that key. It may type a letter. A wheel is not a swipe. Test manual navigation before enabling automatic scrolling.'],
    ['Universal IR','Replay a saved command for the selected appliance.','An owned appliance, IR enabled, at least one learned command.','UP or DOWN selects a command, OK sends it, hold OK marks a favourite. Unmapped holds change devices. The ninth item changes profiles even if both holds are assigned. The most recently used device opens first.','For air conditioning store whole states such as Cool24, not assumed relative changes. Some toggle bits and very long or repeated frames cannot be reproduced.'],
    ['Learn IR','Build a personal six-device command library.','Your own remote, IR enabled.','Hold UP or DOWN to choose a device. Tap either to pick one of eight slots. Point at U6 and press a command once. Repeat unknown frames for verification. Press OK twice to save, or hold OK to clear capture.','Partial recordings are rejected. Move closer, avoid sunlight and do not learn access controls or safety-critical remotes. See remote naming below.'],
    ['Camera Shutter','Trigger a photo or interval sequence.','Paired phone, camera open and volume set to shutter.','UP or DOWN selects immediate, 3, 5 or 10 seconds. OK starts a single shot. Hold UP or DOWN for loop interval, hold OK to start repeated shots. BACK cancels, press again to exit.','This sends Volume Up, not camera access. Check the resulting image on the phone. Intervals are shared with Doomscroll.'],
    ['Media Controller','Change playback from your badge.','Paired media device and an active player.','UP previous, DOWN next, OK play or pause. Hold UP or DOWN for repeated volume, hold OK for mute.','The animation is not a playback meter. Some systems ignore mute or choose a different player. Open the intended app and retry.'],
    ['USB Macro Pad','Use a physical shortcut for a frequent action.','Own authorised computer, USB cable.','Choose Productivity, VS Code, Discord, OBS Studio, Browser or Media with UP or DOWN. Hold OK for Windows, Linux or macOS. OK arms. Read the tap and hold columns. Press one assigned key deliberately. BACK disarms.','Check the window and clipboard first. OBS needs F13 to F18 mapped. US key positions are assumed. No arbitrary macros or background execution.']
  ]]
};
function applications(topic,{view,head}) {
  const group=topic==='infrared'?'security':Object.hasOwn(apps,topic)?topic:'meet';
  const [menu,items]=apps[group];
  view.innerHTML=`<section class="reader">${head('Applications','Start at home, press OK and select a section. Use UP and DOWN to move, OK to open. BACK goes up one level. Hold BACK to leave any app.')}
    <div class="tabs">${Object.entries(apps).map(([k,[t]])=>`<a href="#apps/${k}" ${k===group?'aria-current="page"':''}>${t}</a>`).join('')}<a href="#manual/challenges">Challenges</a></div>
    <h2>${menu}</h2>
    ${group==='security'?'<p>Use only equipment and spaces you control, with permission. Stop the app to release its radios. Close Studio before opening a serial monitor.</p><p><a href="./portal.html" target="_blank" rel="noopener">Preview the Lion Portal joke</a> · The same page served by the real badge, without starting Wi-Fi.</p>':''}
    ${group==='remote'?'<p>For Bluetooth, enable BLE in Settings and open a remote app. Select <b>SentCTF Pad</b> on your phone and enter the displayed pairing code if prompted. Wait for ON. One host at a time. If it stalls, forget the device on the host and pair again. Reconnection is controlled by the host.</p>':''}
    ${items.map(([title,why,needs,steps,limitations],i)=>`<details ${(topic==='infrared'?i===6:i===0)?'open':''}><summary>${title}</summary><p>${why}</p><p><b>Path:</b> OK → ${menu} → ${title}</p><p><b>Needs:</b> ${needs}</p><p>${steps}</p><p><b>If it does not respond:</b> ${limitations}</p><p class="hint">Hold BACK to return home.</p></details>`).join('')}
    ${group==='remote'?`<h2>Phone setup</h2><p>On iPhone, try Settings → Accessibility → Touch → AssistiveTouch. Turn it on, then check Devices and scroll direction. For key navigation try Full Keyboard Access in the keyboard accessibility settings. On Android try arrows first, then page keys or wheel. Support varies by app and OS.</p>
    <h2>Remote naming and bindings</h2><p>With the relevant remote slot selected, disconnect Studio and use the USB serial monitor. Send <code>ir device DeskFan</code> or <code>ir rename SpeedOne</code>. Use short letters, numbers and underscores. In Universal IR, <code>ir bind up</code> or <code>ir bind down</code> maps the selected command to a hold, <code>ir unbind</code> clears bindings. A mapped hold transmits immediately. <code>ir delete</code> requires OK, or BACK to cancel.</p>
    <p>Before arming a USB or scrolling profile, <code>map export</code> prints mappings. Restore a printed line with <code>map</code>, its profile number and six action IDs, then approve on the device. The mapping table is in the repository user manual. Use only the allowlisted actions.</p>`:''}
    <div class="line"><a href="#simulator">Open simulator</a><a href="#manual">User guide</a></div></section>`;
}

const manual={
  first:['Your first few minutes',`<ol>
    <li>Check the lanyard holes and smooth edges. Make sure the display is seated straight and the battery is secured. If the battery or display arrived loose, ask a volunteer to verify its pin order before fitting it.</li>
    <li>Slide the back switch toward ON. Wait for the lion. The initial name is Lion plus four characters from the badge ID. You can use a nickname.</li>
    <li>Press OK for the menu. Try UP and DOWN, then hold BACK to return to the name tag. The left key is BACK and the right key is OK. On a sleeping unit press a front button, wait for home and press again for the shortcut.</li>
    <li>Connect a data cable and follow <a href="#manual/usb">USB setup</a>. Set your handle in <a href="#profile">My badge</a>. Save and confirm on the physical badge. No laptop? Choose Settings → Handle. Use UP or DOWN to choose a character, OK to add it. OK with the blank selection saves the name. BACK erases or exits.</li>
    <li>Add only the links you want to share. Test UP with your phone, then try DOWN with a friend. <a href="#manual/social">Sharing instructions</a></li>
    </ol><h2>Controls you will use most</h2><p>UP shows your default QR without opening a menu. DOWN goes straight into Swap cards. OK opens the main menu and remembers your last selection. From the first item, UP wraps to Remote Control and another UP reaches Security Lab. Hold BACK to return home even from a game.</p>
    <h2>Where to go next</h2><p>Open <a href="#apps/games">Games</a> for the arcade, <a href="#manual/challenges">Challenges</a> for the CTF or <a href="#profile/lion">Lion</a> to make a companion. The printed lion and its PCB colours are permanent; only pixels and lights change.</p>`],
  usb:['Connecting over USB-C',`<ol><li>Use a laptop with desktop Chrome or Edge. Load the approved Studio site over HTTPS or use localhost. Close serial monitors and other tabs controlling your badge.</li>
    <li>Use a known data cable, switch the badge on and hold BACK to show home. Choose <b>Connect badge</b>. The browser filters for Espressif USB devices. If several are listed, unplug other boards or check which port disappears when the badge is unplugged.</li>
    <li>Choose the badge and press OK on its OLED to allow profile reading. Press BACK to deny it. Studio shows your installed version only after a valid handshake. This is a local editing session, not a cloud login.</li>
    <li>Open <a href="#profile">My badge</a>. Change the handle, team or display. The simulator previews edits immediately. <b>Save to badge</b> sends the draft. Confirm on the physical badge within 30 seconds, then wait for a verified readback. Disconnect with the top button.</li></ol>
    <h2>When it does not connect</h2><ul>
    <li><b>No serial support:</b> switch to desktop Chrome or Edge on a secure page. The simulator and downloads still work without USB.</li>
    <li><b>Empty chooser:</b> try a data cable directly on the laptop. A lit charging LED does not prove a data connection. Switch ON and tap RESET. A board in BOOT mode may need <a href="#firmware">manual installation</a>.</li>
    <li><b>Busy or denied:</b> close other apps, check site permissions and OS serial permissions, reconnect. Cancelling the picker is harmless.</li>
    <li><b>Wrong firmware or no acknowledgement:</b> use the player build, not the companion or organiser. Hold BACK at home. Resetting, sleeping, changing pages on the badge or two minutes without USB requests can close the session. Use Disconnect then Connect again.</li>
    <li><b>Interrupted transfer:</b> reconnect, inspect what the badge reports and compare to your draft. Never assume an unverified write succeeded or failed. A profile and an artwork upload are separate operations. Download your draft before refreshing.</li></ul>`],
  social:['QR codes and contact exchange',`<p>Use a nickname in <a href="#profile">Profile</a>. Share is opt-in for your display name, team name, status and each URL. The handle, team colour, role and stable badge ID are always part of an accepted card. A field hidden from radio sharing can still be visible on your OLED. Do not enter secrets.</p>
    <ol><li>Open <a href="#profile/links">Sharing</a>. Paste full HTTPS links, tick Share, choose the default and save. Public optional text has a combined 168-character limit. Each link can be at most 72 ASCII characters.</li>
    <li>At home tap UP. Use UP or DOWN for another shared QR, BACK to close. A handle is plain text. A profile QR opens just that URL, not the entire card. Hold the badge steady and shade it from reflections. If scanning fails, shorten the URL or try the handle. Avoid letting others scan private links.</li>
    <li>To exchange cards choose DOWN on both home screens. Keep both pairs of IR eyes facing each other. Compare the code with the other person before each presses OK. Different codes? Press BACK immediately. Wait for both saves.</li>
    <li>Use Meet people → My contacts to browse, OK to open, UP for details and OK for QR. DOWN on the detail page asks before deleting. The format holds at most 512 cards; real capacity also depends on free, healthy storage.</li>
    <li>Open <a href="#people">Contacts</a>, choose Read contacts and approve. Keep your local CSV or vCard private. Confirm any deletion on the badge. A CSV or vCard is for your laptop, not a restorable contact image.</li></ol>
    <p>The IR handshake and mutual agreement reduce accidental exchanges. The radio card is not encrypted or authenticated. Verify the person and the link; roles and names are not identity proofs.</p>`],
  power:['Power and settings',`<p>Use the supplied protected 1S cell only. A volunteer should check that J2 pin 1 is positive. Charge over USB-C on a nonflammable surface with the cell visible. Do not charge a damaged, swollen or hot cell, or wear the badge while charging. Stop if it becomes abnormally warm. Do not charge unattended. The rear red indicator is wired to the charger. It can light while the badge is switched off. The gauge percentage is an estimate, not a runtime guarantee.</p>
    <h2>Wearing the badge</h2><p>Choose <a href="#profile/power">Power & LEDs</a>. Conference multiplies the sleep timer by six, Everyday uses the selected time, Battery saver caps brightness and sleeps after one minute. Off disables automatic sleep except for critical battery protection. Everyday defaults to five minutes, with the lion after 30 seconds. A dim or dark display saves power. Watch the charge level during a long session.</p>
    <p>Choose <a href="#profile/display">Display</a> for a name tag, companion, QR, uploaded artwork, status message or rotating selection. Keep at least one screen in rotation. Changing layouts and reducing brightness limit static OLED exposure. Turn off the display when storing it.</p>
    <p>Choose a <a href="#profile/lion">lion</a>, personality and animation frequency. Motion follows time and badge events, not walking. At home the idle mode can show the lion, artwork or alternate between lion and home. Keep the name visible for networking. Pocket Sentinel in Games uses the same progress.</p>
    <h2>Local settings</h2><p>Choose Settings on the badge. OK cycles an option. Role is organiser-set. The BLE and IR switches control their respective apps. Clock sync is optional. Self-test is for bench inspection. Return home and wait several seconds before switching off so pending state can save. Sleep can be selected from the main menu.</p>`],
  art:['Drawing for a 128 × 64 screen',`<ol><li>Open <a href="#art">Artwork</a>. Drop, paste or select a PNG, JPEG, WebP or GIF up to 8 MiB. Animated GIFs need browser ImageDecoder support. Use at most 12 frames. For a manual drawing start with the empty canvas.</li>
    <li>Compare Original and Converted. Fit keeps the whole image. Fill crops the edges. Move X and Y position the crop. Scale, rotate, flip, adjust contrast and change the conversion. Threshold suits logos, Floyd-Steinberg and Atkinson suit photographs, and the ordered patterns give a regular texture.</li>
    <li>Finish conversion before drawing: source adjustments reconvert all frames. Use pencil, eraser, line, rectangle, flood fill or Text. With Text selected, enter a short caption then tap its top-left corner. Arrow keys move the keyboard cursor, Space draws and Shift Space erases. Undo and Redo restore frames.</li>
    <li>Duplicate, add, reorder or remove frames. Choose 100 to 10,000 ms per frame. Loop restarts after the last image. The on-screen player and device can skip frames when dim or running in battery saver mode.</li>
    <li>Export the animation for later editing or save this frame as a PNG or page-packed bitmap. For firmware use <b>View generated code</b> and <a href="#develop/5">the bitmap tutorial</a>.</li>
    <li>Connect and choose Home screen, Screensaver or Store only. Send to badge replaces the single artwork slot. Approve on the OLED. If you chose a layout, also approve the separate profile write including any other pending edits. Reopen Read badge to verify the artwork after a power cycle.</li></ol>`],
  challenges:['Playing at SentCTF',`<p>Open OK → Challenges and select one of ten entries. Read the on-device instructions. Some require a serial connection, other badges or an organiser station. BACK exits, including closing a temporary training network. Record any flag privately and submit it on the official CTFd website. The badge is not a live scoreboard.</p>
    <p>Practice and event material are separate. The public simulator shows the menu and navigation only. It never checks submissions or gives out event data. If a challenge needs an event station, ask staff when that station is available. Do not attempt challenges on other participants’ devices or third-party systems.</p>
    <h2>Other activities</h2><p>Learn a game under <a href="#apps/games">Games</a>. For the virtual multiplayer walkthrough choose <a href="#simulator/pair">two badges</a>. The simulator uses local packets only. Wireless lab readings, infrared capture, remote key delivery and phone pairing require real devices.</p>`],
  backup:['Before you leave',`<ol><li>Choose <a href="#firmware">Firmware</a> and Back up badge. Store your local profile and artwork file privately. It includes unshared profile fields too.</li><li>Use <a href="#people">Contacts</a> and export separately. The backup does not reconstruct your address book, IR library or scores. Compatible player updates are designed to leave them on the device.</li><li>To restore a profile select Open local backup, inspect My badge, save and confirm. If a picture was included, open Artwork and send it separately.</li><li>Update the OS only through <a href="#firmware">Firmware</a> using a known release, never to change a name. A factory reset is destructive. Don’t use it to fix a charge-only cable.</li><li>Disconnect, close the tab on shared laptops and store your badge switched off. Keep exports out of your source repository.</li></ol>`]
};
async function userGuide(tab,{view,session,head}) {
  const key=Object.hasOwn(manual,tab)?tab:'first';
  const [title,text]=manual[key];
  const keys=Object.keys(manual);
  const idx=keys.indexOf(key);
  view.innerHTML=`<section class="reader">${head('User guide')}
    <div class="tabs">${keys.map((k,i)=>`<a href="#manual/${k}" ${k===key?'aria-current="page"':''}>${['First use','USB','Sharing','Power','Artwork','Challenges','Backup'][i]}</a>`).join('')}</div>
    <h2>${title}</h2><div class="strip" id="shots"></div>${text}<hr>
    <a href="#${idx<keys.length-1?'manual/'+keys[idx+1]:'apps'}">Next: ${idx<keys.length-1?manual[keys[idx+1]][0]:'Applications'} →</a></section>`;
  const node=view.querySelector('#shots');
  if (!['first','power','social','challenges'].includes(key)) return;
  // Render independent screenshots from a fresh WASM instance, never the connected person’s data.
  const sim=await core(session.sim.module);
  const {m}=sim;
  const snap=label=>{
    const fig=document.createElement('figure');
    fig.innerHTML=`<canvas width="128" height="64" class="oled" aria-label="${label}"></canvas><figcaption>${label} · simulator</figcaption>`;
    draw(fig.firstChild,sim.frame(0));
    node.append(fig);
  };
  m.tick(1800,0,0,0);
  const tap=n=>m.button(0,n);
  if (key==='first') {
    snap('Home'); tap(3); snap('Main menu'); tap(3); snap('Meet people');
  } else if (key==='social') {
    tap(0);snap('UP: QR');tap(2);tap(1);snap('DOWN: swap');
  } else if(key==='power') {
    for(const costume of [0,3,6]) {
      sim.preview(pack({...sim.profile(),layout:1,costume}));
      snap(['Original','','','Headphones','','','Laptop'][costume]);
    }
  } else {
    tap(3);tap(1);tap(3);snap('Challenges');tap(2);tap(1);tap(3);snap('Games');
  }
}
function about({view,head}) {
  view.innerHTML=`<section class="reader">${head('About SentCTF Badge Studio')}
    <p>NTU Sentinels<br>Hardware designed by Mujabeast with lots n lots of help from humans and clankers (tq guys)<br>Artwork by Pucaru</p>
    <h2>What runs here</h2><p>Studio ${VERSION} uses the portable badge firmware for its OLED, controls, games and local two-player simulation. The browser version has no event packs, challenge solutions or live hardware access. USB connections are opt-in and separate. The simulator is a local preview, not a remote view of the connected display.</p>
    <h2>Privacy</h2><p>No accounts, analytics or uploads. Profiles, contacts and artwork are processed locally. Only the app assets are stored for offline use. Local backups are unencrypted. Hosts serving the public page can still log normal requests. Avoid shared machines for private edits. Close the tab to clear working memory.</p>
    <h2>Source and credits</h2><p><a href="https://github.com/mujabeast/SentCTF-Badge">Project repository</a> · <a href="#develop">Build guide</a> · <a href="NOTICE.txt">Third-party notices</a></p>
    <p>The QR encoder is by Project Nayuki. Inter is served locally under the SIL Open Font License. The embedded build uses Arduino-ESP32 and NimBLE-Arduino. The simulator uses the WASI toolchain.</p>
    <p>Design references include <a href="https://badger.github.io/">GitHub Universe Badge</a>, <a href="https://github.com/badger/badgerpress">Badgerpress</a>, <a href="https://wootility.io/">Wootility</a>, <a href="https://34b.ninja/">34B</a>, <a href="https://defcon.nsakek.com/">DEF CON badge tools</a>, <a href="https://pixel.curious.supplies/blog/webserial/">Pixel</a>, <a href="https://badge.team/">badge.team</a> and <a href="https://github.com/ElectronicCats/jscon-2026-firmware">Electronic Cats</a>.</p></section>`;
}
export async function show(section,tab,ctx) {
  if(section==='hardware') return hardwarePage(tab,ctx);
  if(section==='apps') return applications(tab,ctx);
  if(section==='manual') return userGuide(tab,ctx);
  if(section==='about') return about(ctx);
  if(section==='develop') return (await import('./lessons.js')).develop(tab,ctx);
  ctx.view.innerHTML='<h1>Section not found</h1><p><a href="#start">Get started</a></p>';
}
