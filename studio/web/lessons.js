export const lessons = [
  {
    "title": "Change the boot message",
    "goal": "Personalise the first line you see when the player firmware starts.",
    "concept": "drawHome draws the left-hand lion and text separately. At scale 1 each character advances six pixels. Starting at x = 68 leaves room for ten. A 1,550 ms boot timer advances to the name tag without a delay loop.",
    "edits": [
      [
        "src/core/badge.cpp",
        "        display.text(68, 10, \"SentCTF\");",
        "        display.text(68, 10, \"Hi, NTU!\");"
      ]
    ],
    "verify": "Reset normally without holding any keys. Watch for Hi, NTU! to the right of the lion, followed by your normal home screen.",
    "fix": "If the self-test opens, release OK and reset again. Wake from sleep skips the splash. Check which USB port you uploaded to.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -673,7 +673,7 @@\n void Badge::drawHome() {\n     if (page == Boot) {\n         display.image(1, 5, splashLion, 64, 53);\n-        display.text(68, 10, \"SentCTF\");\n+        display.text(68, 10, \"Hi, NTU!\");\n         display.box(68, 21, 55, 1);\n         display.text(68, 27, \"BADGE OS\");\n         display.text(68, 39, eventMode ? \"EVENT\" : \"PRACTICE\");\n"
  },
  {
    "title": "Give the name tag a nickname",
    "goal": "Display a stage name without overwriting your handle or changing the card sent to other badges.",
    "concept": "A string literal lives for the lifetime of the program. Here it replaces only the local choice of label; the stored profile, QR and public card still come from db. For a real name change, use My badge instead.",
    "edits": [
      [
        "src/core/faces.cpp",
        "    const char* label=*p.name ? p.name : db.me.name;",
        "    const char* label=\"Orbit\";"
      ]
    ],
    "verify": "Choose Conference in My badge → Display. Home says Orbit. Press UP: the QR caption should retain your own handle.",
    "fix": "Artwork and Networking QR do not use this label. Return to Conference and keep it to 20 printable ASCII characters.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -236,7 +236,7 @@\n         return;\n     }\n     int drift=int((now/17000)%3)-1;\n-    const char* label=*p.name ? p.name : db.me.name;\n+    const char* label=\"Orbit\";\n     char text[48];\n     if (layout==1) {\n         bool solo=idle && !p.showName;\n"
  },
  {
    "title": "Draw text on the OLED",
    "goal": "Put a title, centred line and footer on the 128 × 64 display.",
    "concept": "The origin is the top left. x increases rightwards; y increases downwards. The bitmap font is 5 by 7 plus spacing. The renderer clears the frame before drawing. An early return replaces the face but leaves menus, USB prompts and buttons alone.",
    "edits": [
      [
        "src/core/faces.cpp",
        "void Badge::drawFace() {",
        "void Badge::drawFace() {\n    display.header(\"CLUB NIGHT\");\n    display.center(23, \"Hello!\", 2);\n    display.footer(\"OK opens the menu\");\n    return;"
      ]
    ],
    "verify": "Home shows the three lines. Press OK for the real menu, then hold BACK to return.",
    "fix": "At scale 2 use ten letters or fewer. Keep unsupported emoji and typographic quotes out of OLED strings.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -218,6 +218,10 @@\n     display.footer(\"UP info OK QR DN del\");\n }\n void Badge::drawFace() {\n+    display.header(\"CLUB NIGHT\");\n+    display.center(23, \"Hello!\", 2);\n+    display.footer(\"OK opens the menu\");\n+    return;\n     const auto& p=db.profile;\n     uint32_t elapsed=now-homeAt;\n     const bool idle=saverOn();\n"
  },
  {
    "title": "Build a face from shapes",
    "goal": "Draw a little robot without an image file.",
    "concept": "A border is hollow, a box is filled and the last argument false erases. A line takes two endpoints, not width and height. Draw in order: body, eyes, highlights, mouth, aerial.",
    "edits": [
      [
        "src/core/faces.cpp",
        "void Badge::drawFace() {",
        "void Badge::drawFace() {\n    display.border(35, 16, 58, 37);\n    for (int x : {48, 72}) {\n        display.box(x, 24, 9, 9);\n        display.dot(x+3, 27, false);\n    }\n    display.line(53, 42, 75, 42);\n    display.line(64, 10, 64, 16);\n    display.box(62, 6, 5, 5);\n    return;"
      ]
    ],
    "verify": "Check the thin outline and the dark dot in each white eye. Try moving the aerial three pixels to the right.",
    "fix": "The last valid coordinate is (127,63). Check any clipped shape and do not add a delay or direct I²C write here.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -218,6 +218,15 @@\n     display.footer(\"UP info OK QR DN del\");\n }\n void Badge::drawFace() {\n+    display.border(35, 16, 58, 37);\n+    for (int x : {48, 72}) {\n+        display.box(x, 24, 9, 9);\n+        display.dot(x+3, 27, false);\n+    }\n+    display.line(53, 42, 75, 42);\n+    display.line(64, 10, 64, 16);\n+    display.box(62, 6, 5, 5);\n+    return;\n     const auto& p=db.profile;\n     uint32_t elapsed=now-homeAt;\n     const bool idle=saverOn();\n"
  },
  {
    "title": "Show a static bitmap",
    "goal": "Draw a tiny heart and learn how a larger exported image differs.",
    "concept": "Screen::image reads horizontal rows with bit zero on the left of each group of eight. The eight bytes below are one row each. Studio exports full display pages instead: each bit takes a step down the screen. The two encodings are not interchangeable.",
    "edits": [
      [
        "src/core/faces.cpp",
        "void Badge::drawFace() {",
        "void Badge::drawFace() {\n    static constexpr uint8_t heart[8]={\n        0x66,0xff,0xff,0xff,0x7e,0x3c,0x18,0x00\n    };\n    display.image(60, 20, heart, 8, 8);\n    display.center(36, \"Sentinels\");\n    return;"
      ]
    ],
    "verify": "Check the heart is upright over Sentinels. For a full-screen image, export a C++ header in Artwork, put it in firmware/include and try the alternative below instead of the heart.",
    "fix": "Rotated stripes usually mean horizontal bytes were used for vertical pages. Check the frame has 1,024 bytes.",
    "extra": "// Alternative for the Studio header: put this include at file scope.\n#include \"art.h\"\n\n// Put these two lines at the start of drawFace instead.\nmemcpy(display.data, artFrames[0], sizeof(display.data));\nreturn;",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -218,6 +218,12 @@\n     display.footer(\"UP info OK QR DN del\");\n }\n void Badge::drawFace() {\n+    static constexpr uint8_t heart[8]={\n+        0x66,0xff,0xff,0xff,0x7e,0x3c,0x18,0x00\n+    };\n+    display.image(60, 20, heart, 8, 8);\n+    display.center(36, \"Sentinels\");\n+    return;\n     const auto& p=db.profile;\n     uint32_t elapsed=now-homeAt;\n     const bool idle=saverOn();\n"
  },
  {
    "title": "Read stored artwork",
    "goal": "Use a frame sent through Studio without compiling thousands of bytes into your app.",
    "concept": "The badge reads the art record at boot and checks its version, timing, size and checksum. art is a nullable pointer to the validated picture. Pick the first frame only; keep the stock face if no picture is installed.",
    "edits": [
      [
        "src/core/faces.cpp",
        "void Badge::drawFace() {",
        "void Badge::drawFace() {\n    if (art) {\n        memcpy(display.data, art->frames[0], sizeof(display.data));\n        return;\n    }"
      ]
    ],
    "verify": "Upload a two-frame image using Store only in Artwork. Return home. The first frame should stay on screen, including after a restart.",
    "fix": "Read badge in Artwork to confirm the file was actually written. Applying a design to the web simulator alone cannot change the hardware.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -218,6 +218,10 @@\n     display.footer(\"UP info OK QR DN del\");\n }\n void Badge::drawFace() {\n+    if (art) {\n+        memcpy(display.data, art->frames[0], sizeof(display.data));\n+        return;\n+    }\n     const auto& p=db.profile;\n     uint32_t elapsed=now-homeAt;\n     const bool idle=saverOn();\n"
  },
  {
    "title": "Animate without blocking input",
    "goal": "Play uploaded frames at their saved speeds and support a one-shot animation.",
    "concept": "frame() walks the duration table and obeys the loop flag. Unsigned subtraction tolerates the millisecond counter wrapping. Never call delay here: the radio, buttons and USB share the main loop.",
    "edits": [
      [
        "src/core/faces.cpp",
        "void Badge::drawFace() {",
        "void Badge::drawFace() {\n    if (art) {\n        const unsigned index = art->frame(now - homeAt);\n        memcpy(display.data, art->frames[index], 1024);\n        return;\n    }"
      ]
    ],
    "verify": "Upload two distinct frames at 300 and 700 ms with Loop on. Leave home and come back. With Loop off the last frame should hold.",
    "fix": "Use at least two distinct frames. Battery saver and low battery reduce the redraw rate. Test with stable power and Everyday selected.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -218,6 +218,11 @@\n     display.footer(\"UP info OK QR DN del\");\n }\n void Badge::drawFace() {\n+    if (art) {\n+        const unsigned index = art->frame(now - homeAt);\n+        memcpy(display.data, art->frames[index], 1024);\n+        return;\n+    }\n     const auto& p=db.profile;\n     uint32_t elapsed=now-homeAt;\n     const bool idle=saverOn();\n"
  },
  {
    "title": "Add a sparkle to the lion",
    "goal": "Extend the companion drawing without disturbing the menu or stored costume.",
    "concept": "lion draws relative to the body centre. x and cy already follow the bounce, and f is the current phase from 0 to 7. This star alternates between two sizes and stays behind the right edge of the text column.",
    "edits": [
      [
        "src/core/faces.cpp",
        "    if (action==8) s.text(x-30,cy-23,\"NTU\");",
        "    star(s, x+22, cy-16, (f < 4) ? 2 : 4);\n    if (action==8) s.text(x-30,cy-23,\"NTU\");"
      ]
    ],
    "verify": "Choose Companion, Original and Normal motion in Studio. A small white sparkle pulses beside the mane.",
    "fix": "If it looks still, check motion is enabled. Use Original rather than a costume with a flag or headphones.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -148,6 +148,7 @@\n         star(s,x+20,cy-15,1+(f+1)%3);\n         star(s,x-25,cy+2,2);\n     } else if (sleepy) s.text(x+18,cy-15-f,\"z\");\n+    star(s, x+22, cy-16, (f < 4) ? 2 : 4);\n     if (action==8) s.text(x-30,cy-23,\"NTU\");\n }\n }\n"
  },
  {
    "title": "Set three LED colours",
    "goal": "Give each pixel a different colour at home while preserving the low-battery and sleep limits.",
    "concept": "The core uses 0xRRGGBB. The board driver sends GRB on GPIO 7 to D2, D3 and D4; do not swap channels here. The final gain code scales all channels using the user brightness and safety limits.",
    "edits": [
      [
        "src/core/badge.cpp",
        "    if (db.profile.power==2) gain=std::min(gain,4);",
        "    if (page==Tagline) {\n        p[0]=0xff4800;\n        p[1]=0x22bd78;\n        p[2]=0x358cff;\n    }\n    if (db.profile.power==2) gain=std::min(gain,4);"
      ]
    ],
    "verify": "Set LEDs to level 2 and Steady. Look for orange, green and blue from the front, then set brightness Off and check all three turn off.",
    "fix": "Pulse still modulates gain. Check for dimming, sleep or low battery. Never wire extra pixels to the supply without checking current and logic levels.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -814,6 +814,11 @@\n         if (db.effects == 2) p[now / 320 % 3] = colours[db.me.team];\n         else p[0] = p[1] = p[2] = colours[db.me.team];\n     }\n+    if (page==Tagline) {\n+        p[0]=0xff4800;\n+        p[1]=0x22bd78;\n+        p[2]=0x358cff;\n+    }\n     if (db.profile.power==2) gain=std::min(gain,4);\n     if (low) gain = std::min(gain, 4);\n     if (dim || page == Sleep) gain = 0;\n"
  },
  {
    "title": "Animate a running light",
    "goal": "Move one warm pixel down the chain, then start again.",
    "concept": "Dividing elapsed milliseconds by 240 produces a time step. The remainder after division by three selects a safe pixel index. Clearing the other two pixels prevents a trail. Do this before, not after, the final brightness calculation.",
    "edits": [
      [
        "src/core/badge.cpp",
        "    if (db.profile.power==2) gain=std::min(gain,4);",
        "    if (page==Tagline) {\n        p[0]=p[1]=p[2]=0;\n        unsigned which=((now-homeAt)/240u)%3u;\n        p[which]=0xff7820;\n    }\n    if (db.profile.power==2) gain=std::min(gain,4);"
      ]
    ],
    "verify": "With low brightness and Steady selected, watch one pixel move left to right, then open the menu. Its normal colour should come back.",
    "fix": "A blocking loop will make navigation lag. Do not replace the gain or sleep branches; only change the colour selection.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -814,6 +814,11 @@\n         if (db.effects == 2) p[now / 320 % 3] = colours[db.me.team];\n         else p[0] = p[1] = p[2] = colours[db.me.team];\n     }\n+    if (page==Tagline) {\n+        p[0]=p[1]=p[2]=0;\n+        unsigned which=((now-homeAt)/240u)%3u;\n+        p[which]=0xff7820;\n+    }\n     if (db.profile.power==2) gain=std::min(gain,4);\n     if (low) gain = std::min(gain, 4);\n     if (dim || page == Sleep) gain = 0;\n"
  },
  {
    "title": "Handle a short press",
    "goal": "Give BACK a message at home while retaining hold-for-home everywhere else.",
    "concept": "The hardware abstraction has already inverted and debounced the active-low input. A short BACK arrives on release. Holding it for 900 ms generates Home instead. tell() schedules a temporary overlay without pausing any other task.",
    "edits": [
      [
        "src/core/badge.cpp",
        "    if (page == Tagline) {",
        "    if (page == Tagline) {\n        if (k==Back) tell(\"Hi from SW5\", 1100);"
      ]
    ],
    "verify": "Tap the left key once at home. Look for Hi from SW5 for about a second. Open the menu and hold BACK to return.",
    "fix": "Avoid reading GPIO 2 directly. A long hold is not a tap. The Desktop Lab can send logical keys directly; also test the real switch.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -498,6 +498,7 @@\n         return;\n     }\n     if (page == Tagline) {\n+        if (k==Back) tell(\"Hi from SW5\", 1100);\n         if (k == Up) {\n             selectedFrom = Tagline;\n             change(MyQr);\n"
  },
  {
    "title": "Detect a long OK",
    "goal": "Teach About a secondary OK action using the existing gesture detector.",
    "concept": "Gesture mode defers a short press until release. A hold of 550 ms produces LongOk and suppresses the short press. Only enable this on About and keep Extras in gesture mode. The hardware poller is not used by the browser build.",
    "edits": [
      [
        "src/hal/board.cpp",
        "    const Key pressed = keys.poll(buttons, ms, app.repeat(), app.current() == Extras);",
        "    const Key pressed = keys.poll(buttons, ms, app.repeat(),\n        app.current()==Extras || app.current()==About);"
      ],
      [
        "src/core/badge.cpp",
        "    if (page==About && k==Ok) {",
        "    if (page==About && k==LongOk) {\n        tell(\"Long press!\");\n        return;\n    }\n    if (page==About && k==Ok) {"
      ]
    ],
    "verify": "On the physical badge, open About. Tap OK to toggle information, then hold OK for one second. The message should appear once without also toggling on release.",
    "fix": "If OK fires immediately, make sure you changed both files and used a physical button rather than the simulator shortcut.",
    "extra": "",
    "patch": "--- a/firmware/src/hal/board.cpp\n+++ b/firmware/src/hal/board.cpp\n@@ -165,7 +165,8 @@\n     const auto buttons = readButtons();\n     pollHid();\n     if (app.current() == Extras && (buttons & (1 << Back))) app.toolsLab().interrupt();\n-    const Key pressed = keys.poll(buttons, ms, app.repeat(), app.current() == Extras);\n+    const Key pressed = keys.poll(buttons, ms, app.repeat(),\n+        app.current()==Extras || app.current()==About);\n     if (pressed != None && (!(buttons & (1 << Back)) || pressed==Home || app.current()!=Extras))\n         app.key(pressed, ms);\n     pollSerial(app);\n--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -433,6 +433,10 @@\n     fresh=true;\n     if (usb.pending!=Idle || usb.type) { studioKey(k); return; }\n     if (waking && db.profile.react) react(2);\n+    if (page==About && k==LongOk) {\n+        tell(\"Long press!\");\n+        return;\n+    }\n     if (page==About && k==Ok) {\n         dim=false;\n         presses = now-lastPress < 1000 ? presses+1 : 1;\n"
  },
  {
    "title": "Add a main menu entry",
    "goal": "Add an eleventh item called Club info that opens the existing About page.",
    "concept": "The label list and the destination list must stay in the same order. Appending your item preserves saved indices and the two special Extras groups. The menu length comes from the label array.",
    "edits": [
      [
        "src/core/badge.cpp",
        "static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\"};",
        "static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\", \"Club info\"};"
      ],
      [
        "src/core/badge.cpp",
        "        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};",
        "        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras, About};"
      ]
    ],
    "verify": "At home press OK. Move to the last row. Open Club info and press BACK. You should land on the same menu row.",
    "fix": "An incorrect page means the two lists are out of sync. Never insert only the label; that would index past the destinations.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -3,7 +3,7 @@\n #include <new>\n \n namespace sent {\n-static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\"};\n+static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\", \"Club info\"};\n static constexpr const char* social[] = {\"Swap cards\", \"My contacts\", \"Nearby badges\", \"Quick messages\", \"Event beacon\", \"Achievements\", \"USB export\"};\n static constexpr const char* tools[] = {\"Event link\", \"Badge BLE\", \"IR bench\", \"I2C inventory\", \"Serial bridge\", \"Logic trace\", \"2FA practice\", \"Data tools\", \"Health\"};\n static constexpr const char* settings[] = {\"Handle\", \"Team\", \"Role\", \"LED level\", \"LED effect\", \"Contrast\", \"Sleep after\", \"IR features\", \"BLE features\", \"Beacon clock\", \"Self-test\", \"Reset badge\"};\n@@ -307,7 +307,7 @@\n     int index = pos[page];\n     switch (page) {\n     case Main: {\n-        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};\n+        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras, About};\n         selectedFrom = page;\n         change(pages[index]);\n         if (page == Extras) lab.open(index == 9, db, now);\n"
  },
  {
    "title": "Write an app: a head counter",
    "goal": "Add a new page with a session counter for a club meeting.",
    "concept": "Add a page before Count so pos has an entry for it. Register its menu and parent. The input handler changes a bounded value. Drawing just reads that value. No number of repaints will change your count. BACK and Home still reach the shared handlers.",
    "edits": [
      [
        "src/core/badge.h",
        "    About, Factory, Beacon, Sleep, Extras, Count",
        "    About, Factory, Beacon, Sleep, Extras, Counter, Count"
      ],
      [
        "src/core/badge.cpp",
        "static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\"};",
        "static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\", \"Head count\"};"
      ],
      [
        "src/core/badge.cpp",
        "        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};",
        "        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras, Counter};"
      ],
      [
        "src/core/badge.cpp",
        "    case Social: case Quests: case Games: case Tools: case Setup: case About:",
        "    case Social: case Quests: case Games: case Tools: case Setup: case About: case Counter:"
      ],
      [
        "src/core/badge.cpp",
        "    if (page==About && k==Ok) {",
        "    if (page==Counter && (k==Up || k==Down || k==Ok)) {\n        int& people=pos[Counter];\n        if (k==Up && people<999) ++people;\n        if (k==Down && people>0) --people;\n        if (k==Ok) people=0;\n        return;\n    }\n    if (page==About && k==Ok) {"
      ],
      [
        "src/core/badge.cpp",
        "    case MyQr: case Detail: drawContact(); break;",
        "    case MyQr: case Detail: drawContact(); break;\n    case Counter:\n        display.header(\"HEAD COUNT\");\n        snprintf(tmp,sizeof(tmp),\"%d\",pos[Counter]);\n        display.center(21,tmp,2);\n        display.footer(\"UP + DN - OK clear\");\n        break;"
      ]
    ],
    "verify": "Open Head count. DOWN at zero must stay at zero. UP twice, DOWN once and OK should produce 1, 2, 1, 0. Try exiting and re-entering before a power cycle.",
    "fix": "Count must stay last in the enum. If BACK jumps home, check the case in parent. A reset losing the count is intentional; the next persistence lesson explains saving.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.h\n+++ b/firmware/src/core/badge.h\n@@ -12,7 +12,7 @@\n     Boot, Tagline, Main, Social, Swap, Cards, Detail, Delete, Export, Nearby, Messages,\n     Announcements, Medals, MyQr, Quests, Quest, Games, Playing, Tools, LinkMeter,\n     IrBench, Bus, Bridge, Logic, Clock, Codec, Health, Setup, EditName, Reset, Confirm,\n-    About, Factory, Beacon, Sleep, Extras, Count\n+    About, Factory, Beacon, Sleep, Extras, Counter, Count\n };\n \n enum class Output : uint8_t { Csv, Vcard, None };\n--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -3,7 +3,7 @@\n #include <new>\n \n namespace sent {\n-static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\"};\n+static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\", \"Head count\"};\n static constexpr const char* social[] = {\"Swap cards\", \"My contacts\", \"Nearby badges\", \"Quick messages\", \"Event beacon\", \"Achievements\", \"USB export\"};\n static constexpr const char* tools[] = {\"Event link\", \"Badge BLE\", \"IR bench\", \"I2C inventory\", \"Serial bridge\", \"Logic trace\", \"2FA practice\", \"Data tools\", \"Health\"};\n static constexpr const char* settings[] = {\"Handle\", \"Team\", \"Role\", \"LED level\", \"LED effect\", \"Contrast\", \"Sleep after\", \"IR features\", \"BLE features\", \"Beacon clock\", \"Self-test\", \"Reset badge\"};\n@@ -307,7 +307,7 @@\n     int index = pos[page];\n     switch (page) {\n     case Main: {\n-        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};\n+        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras, Counter};\n         selectedFrom = page;\n         change(pages[index]);\n         if (page == Extras) lab.open(index == 9, db, now);\n@@ -369,7 +369,7 @@\n \n void Badge::parent() {\n     switch (page) {\n-    case Social: case Quests: case Games: case Tools: case Setup: case About:\n+    case Social: case Quests: case Games: case Tools: case Setup: case About: case Counter:\n         change(Main);\n         break;\n     case MyQr:\n@@ -433,6 +433,13 @@\n     fresh=true;\n     if (usb.pending!=Idle || usb.type) { studioKey(k); return; }\n     if (waking && db.profile.react) react(2);\n+    if (page==Counter && (k==Up || k==Down || k==Ok)) {\n+        int& people=pos[Counter];\n+        if (k==Up && people<999) ++people;\n+        if (k==Down && people>0) --people;\n+        if (k==Ok) people=0;\n+        return;\n+    }\n     if (page==About && k==Ok) {\n         dim=false;\n         presses = now-lastPress < 1000 ? presses+1 : 1;\n@@ -721,6 +728,12 @@\n     char tmp[48];\n     switch (page) {\n     case MyQr: case Detail: drawContact(); break;\n+    case Counter:\n+        display.header(\"HEAD COUNT\");\n+        snprintf(tmp,sizeof(tmp),\"%d\",pos[Counter]);\n+        display.center(21,tmp,2);\n+        display.footer(\"UP + DN - OK clear\");\n+        break;\n     case Delete:\n         display.header(\"REMOVE CARD?\");\n         display.center(24, db.contacts[pos[Cards]].name, 2);\n"
  },
  {
    "title": "Build a timing game",
    "goal": "Catch a moving dot in a target using OK. Keep the score for this session.",
    "concept": "A game needs consistent time for both drawing and hit testing. Use the same expression for the two x positions. Each pass lasts about two seconds. One tap tests an inclusive target from 54 to 74. Capping the score avoids overflow. No radio, busy loop or new thread is needed.",
    "edits": [
      [
        "src/core/badge.h",
        "    About, Factory, Beacon, Sleep, Extras, Count",
        "    About, Factory, Beacon, Sleep, Extras, TargetGame, Count"
      ],
      [
        "src/core/badge.cpp",
        "static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\"};",
        "static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\", \"On target\"};"
      ],
      [
        "src/core/badge.cpp",
        "        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};",
        "        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras, TargetGame};"
      ],
      [
        "src/core/badge.cpp",
        "    case Social: case Quests: case Games: case Tools: case Setup: case About:",
        "    case Social: case Quests: case Games: case Tools: case Setup: case About: case TargetGame:"
      ],
      [
        "src/core/badge.cpp",
        "    if (page==About && k==Ok) {",
        "    if (page==TargetGame && k==Ok) {\n        const int x=4+int(((now-entered)/18u)%120u);\n        const bool hit=x>=54 && x<=74;\n        if (hit && pos[TargetGame]<999) ++pos[TargetGame];\n        tell(hit ? \"Hit!\" : \"Try again\",400);\n        return;\n    }\n    if (page==About && k==Ok) {"
      ],
      [
        "src/core/badge.cpp",
        "    case MyQr: case Detail: drawContact(); break;",
        "    case MyQr: case Detail: drawContact(); break;\n    case TargetGame: {\n        const int x=4+int(((now-entered)/18u)%120u);\n        snprintf(tmp,sizeof(tmp),\"%d\",pos[TargetGame]);\n        display.header(\"ON TARGET\",tmp);\n        display.border(53,18,23,23);\n        display.box(x-1,28,3,3);\n        display.footer(\"OK catch / BACK exit\");\n        break;\n    }"
      ]
    ],
    "verify": "Open On target. The dot sweeps from left to right. Press outside the box and then in its centre. Only a hit should add a point. BACK must always work.",
    "fix": "The screen refresh is slower than the software clock. Use a wider box for an easier game and change the hit range to match. Add a once-per-pass latch as an extension.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.h\n+++ b/firmware/src/core/badge.h\n@@ -12,7 +12,7 @@\n     Boot, Tagline, Main, Social, Swap, Cards, Detail, Delete, Export, Nearby, Messages,\n     Announcements, Medals, MyQr, Quests, Quest, Games, Playing, Tools, LinkMeter,\n     IrBench, Bus, Bridge, Logic, Clock, Codec, Health, Setup, EditName, Reset, Confirm,\n-    About, Factory, Beacon, Sleep, Extras, Count\n+    About, Factory, Beacon, Sleep, Extras, TargetGame, Count\n };\n \n enum class Output : uint8_t { Csv, Vcard, None };\n--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -3,7 +3,7 @@\n #include <new>\n \n namespace sent {\n-static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\"};\n+static constexpr const char* top[] = {\"Meet people\", \"Challenges\", \"Games\", \"Tools\", \"My QR\", \"Settings\", \"About\", \"Sleep\", \"Security Lab\", \"Remote Control\", \"On target\"};\n static constexpr const char* social[] = {\"Swap cards\", \"My contacts\", \"Nearby badges\", \"Quick messages\", \"Event beacon\", \"Achievements\", \"USB export\"};\n static constexpr const char* tools[] = {\"Event link\", \"Badge BLE\", \"IR bench\", \"I2C inventory\", \"Serial bridge\", \"Logic trace\", \"2FA practice\", \"Data tools\", \"Health\"};\n static constexpr const char* settings[] = {\"Handle\", \"Team\", \"Role\", \"LED level\", \"LED effect\", \"Contrast\", \"Sleep after\", \"IR features\", \"BLE features\", \"Beacon clock\", \"Self-test\", \"Reset badge\"};\n@@ -307,7 +307,7 @@\n     int index = pos[page];\n     switch (page) {\n     case Main: {\n-        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};\n+        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras, TargetGame};\n         selectedFrom = page;\n         change(pages[index]);\n         if (page == Extras) lab.open(index == 9, db, now);\n@@ -369,7 +369,7 @@\n \n void Badge::parent() {\n     switch (page) {\n-    case Social: case Quests: case Games: case Tools: case Setup: case About:\n+    case Social: case Quests: case Games: case Tools: case Setup: case About: case TargetGame:\n         change(Main);\n         break;\n     case MyQr:\n@@ -433,6 +433,13 @@\n     fresh=true;\n     if (usb.pending!=Idle || usb.type) { studioKey(k); return; }\n     if (waking && db.profile.react) react(2);\n+    if (page==TargetGame && k==Ok) {\n+        const int x=4+int(((now-entered)/18u)%120u);\n+        const bool hit=x>=54 && x<=74;\n+        if (hit && pos[TargetGame]<999) ++pos[TargetGame];\n+        tell(hit ? \"Hit!\" : \"Try again\",400);\n+        return;\n+    }\n     if (page==About && k==Ok) {\n         dim=false;\n         presses = now-lastPress < 1000 ? presses+1 : 1;\n@@ -721,6 +728,15 @@\n     char tmp[48];\n     switch (page) {\n     case MyQr: case Detail: drawContact(); break;\n+    case TargetGame: {\n+        const int x=4+int(((now-entered)/18u)%120u);\n+        snprintf(tmp,sizeof(tmp),\"%d\",pos[TargetGame]);\n+        display.header(\"ON TARGET\",tmp);\n+        display.border(53,18,23,23);\n+        display.box(x-1,28,3,3);\n+        display.footer(\"OK catch / BACK exit\");\n+        break;\n+    }\n     case Delete:\n         display.header(\"REMOVE CARD?\");\n         display.center(24, db.contacts[pos[Cards]].name, 2);\n"
  },
  {
    "title": "Save a custom preference",
    "goal": "Add a new home-screen corner marker that persists across power cycles.",
    "concept": "Use the platform record API rather than changing the binary layout of Data. This build leaves record 51 free. Read one byte once on boot. Save only a user change, check the result, then update the in-memory value. Include it in player reset. It is outside the standard profile backup.",
    "edits": [
      [
        "src/core/badge.h",
        "    bool gameOver=false;",
        "    bool gameOver=false;\n    uint8_t marker=0;"
      ],
      [
        "src/core/badge.cpp",
        "    readPicture();",
        "    readPicture();\n    uint8_t flag=0;\n    marker=hw.record(51,&flag,1,false) && flag==1;"
      ],
      [
        "src/core/badge.cpp",
        "    if (page == Tagline) {",
        "    if (page == Tagline) {\n        if (k==Back) {\n            uint8_t flag=marker ? 0 : 1;\n            if (hw.record(51,&flag,1,true)) {\n                marker=flag;\n                tell(marker ? \"Marker on\" : \"Marker off\");\n            } else tell(\"Not saved\");\n        }"
      ],
      [
        "src/core/badge.cpp",
        "    drawFace();",
        "    drawFace();\n    if (marker) display.box(1,48,3,3);"
      ],
      [
        "src/core/studio.cpp",
        "    lastAwards=0;",
        "    marker=0;\n    if (!hw.eraseRecord(51)) ok=false;\n    lastAwards=0;"
      ]
    ],
    "verify": "Tap BACK once at home, wait for Marker on, then reset. The 3 by 3 square should remain just above the footer. Tap BACK again to remove it.",
    "fix": "Turn the marker off before undoing the lesson. Do not reset a badge containing real data for this test. For an existing setting use the core mark and save path; never write from render.",
    "extra": "",
    "patch": "--- a/firmware/src/core/badge.h\n+++ b/firmware/src/core/badge.h\n@@ -69,6 +69,7 @@\n     int linkSlot=0, detailRow=0, secret=0, reaction=0, presses=0;\n     uint32_t reactionAt=0, lastPress=0, homeAt=0, lastAwards=0;\n     bool gameOver=false;\n+    uint8_t marker=0;\n     void studioCommand(const char* input);\n     void studioKey(Key key);\n     void studioDraw();\n--- a/firmware/src/core/badge.cpp\n+++ b/firmware/src/core/badge.cpp\n@@ -39,6 +39,8 @@\n     lastAwards=db.achievements();\n     reactionAt=homeAt=now;\n     readPicture();\n+    uint8_t flag=0;\n+    marker=hw.record(51,&flag,1,false) && flag==1;\n     solveFlash = nearPulse = lowSince = ms;\n #ifdef SENT_WEB\n     eventMode=false;\n@@ -498,6 +500,13 @@\n         return;\n     }\n     if (page == Tagline) {\n+        if (k==Back) {\n+            uint8_t flag=marker ? 0 : 1;\n+            if (hw.record(51,&flag,1,true)) {\n+                marker=flag;\n+                tell(marker ? \"Marker on\" : \"Marker off\");\n+            } else tell(\"Not saved\");\n+        }\n         if (k == Up) {\n             selectedFrom = Tagline;\n             change(MyQr);\n@@ -681,6 +690,7 @@\n         return;\n     }\n     drawFace();\n+    if (marker) display.box(1,48,3,3);\n }\n \n void Badge::drawMenu() {\n--- a/firmware/src/core/studio.cpp\n+++ b/firmware/src/core/studio.cpp\n@@ -110,6 +110,8 @@\n     bool ok=save();\n     art.reset();\n     for (int i=0;i<=127;++i) if ((i<=pictureId || i>=64) && !hw.eraseRecord(i)) ok=false;\n+    marker=0;\n+    if (!hw.eraseRecord(51)) ok=false;\n     lastAwards=0;\n     reaction=0;\n     return ok;\n"
  },
  {
    "title": "Show real battery data",
    "goal": "Draw the fuel-gauge percentage and voltage while distinguishing a missing reading from zero.",
    "concept": "U5 is a MAX17048 at address 0x36. The board layer reads it every four seconds. Values are a percentage estimate and millivolts. A missing reading is negative. The charger indicator is not software telemetry; USB presence alone cannot prove charging.",
    "edits": [
      [
        "src/core/faces.cpp",
        "void Badge::drawFace() {",
        "void Badge::drawFace() {\n    display.header(\"BATTERY\");\n    if (hw.hw.percent<0 || hw.hw.millivolts<0) {\n        display.center(26,\"Reading unavailable\");\n    } else {\n        char line[22];\n        snprintf(line,sizeof(line),\"%d%%   %d mV\",\n                 hw.hw.percent,hw.hw.millivolts);\n        display.center(22,line);\n        display.progress(14,39,100,hw.hw.percent,100);\n    }\n    return;"
      ]
    ],
    "verify": "Compare home with Tools → Health after two readings. A missing reading must not display a false 0%.",
    "fix": "Check the gauge entry in I²C inventory. Do not force-discharge a cell to test warnings. The simulator cannot validate hardware voltage.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -218,6 +218,17 @@\n     display.footer(\"UP info OK QR DN del\");\n }\n void Badge::drawFace() {\n+    display.header(\"BATTERY\");\n+    if (hw.hw.percent<0 || hw.hw.millivolts<0) {\n+        display.center(26,\"Reading unavailable\");\n+    } else {\n+        char line[22];\n+        snprintf(line,sizeof(line),\"%d%%   %d mV\",\n+                 hw.hw.percent,hw.hw.millivolts);\n+        display.center(22,line);\n+        display.progress(14,39,100,hw.hw.percent,100);\n+    }\n+    return;\n     const auto& p=db.profile;\n     uint32_t elapsed=now-homeAt;\n     const bool idle=saverOn();\n"
  },
  {
    "title": "Detect a Qwiic accessory",
    "goal": "Report whether a known 3.3 V board at address 0x48 acknowledges on J4.",
    "concept": "The existing Wire bus runs at 400 kHz on GPIO 8 SDA and 9 SCL. ack sends a 7-bit address and a STOP. It proves only that something answered. Power down before cabling, check the accessory pinout and do not attach 5 V pull-ups or another bus master.",
    "edits": [
      [
        "src/hal/board.cpp",
        "void Board::inventory() {",
        "void Board::inventory() {\n    if (ack(0x48)) Serial.println(\"Accessory at 0x48\");\n    else Serial.println(\"No reply at 0x48\");"
      ]
    ],
    "verify": "Close Studio, open the USB monitor at 115200, then visit Tools → I2C inventory. Compare with and without the accessory, turning off power before replugging.",
    "fix": "Use a known 400 kHz-compatible accessory. Check SDA/SCL order, accessory address, current draw and combined pull-ups. Avoid the display, gauge and event addresses. Do not use a general scan on an unknown live system.",
    "extra": "",
    "patch": "--- a/firmware/src/hal/board.cpp\n+++ b/firmware/src/hal/board.cpp\n@@ -82,6 +82,8 @@\n }\n \n void Board::inventory() {\n+    if (ack(0x48)) Serial.println(\"Accessory at 0x48\");\n+    else Serial.println(\"No reply at 0x48\");\n     hw.token = false;\n     hw.devices = 0;\n     memset(hw.bus, 0, sizeof(hw.bus));\n"
  },
  {
    "title": "Read a temperature sensor",
    "goal": "Read a separate TMP117 breakout on J4 and print temperature to the USB monitor.",
    "concept": "Use a confirmed TMP117 configured for continuous readings with ADD0 connected to GND, not an arbitrary 0x48 device. Register 0 is a signed big-endian word in units of 1/128 °C. The initial code 0x8000 is not a real temperature. The repeated START keeps the register read together.",
    "edits": [
      [
        "src/hal/board.cpp",
        "void Board::inventory() {",
        "void Board::inventory() {\n    constexpr uint8_t address=0x48;\n    Wire.beginTransmission(address);\n    Wire.write(uint8_t(0x00));\n    if (Wire.endTransmission(false)==0 &&\n        Wire.requestFrom(int(address),2)==2) {\n        int hi=Wire.read();\n        int lo=Wire.read();\n        int raw=(hi<<8)|lo;\n        if (raw & 0x8000) raw-=65536;\n        if (raw!=-32768) Serial.printf(\"TMP117 %.2f C\\n\",raw/128.0);\n        else Serial.println(\"Waiting for conversion\");\n    } else Serial.println(\"Sensor not ready\");"
      ]
    ],
    "verify": "After a few seconds of power, open I2C inventory with a 115200 monitor attached. A raw 0x0C80 represents 25.00 °C. Revisit to sample again.",
    "fix": "Repeat lesson 18 first if there is no ACK. Confirm the chip model and default register settings in the TI datasheet. This optional accessory does not measure the battery cell.",
    "extra": "",
    "patch": "--- a/firmware/src/hal/board.cpp\n+++ b/firmware/src/hal/board.cpp\n@@ -82,6 +82,18 @@\n }\n \n void Board::inventory() {\n+    constexpr uint8_t address=0x48;\n+    Wire.beginTransmission(address);\n+    Wire.write(uint8_t(0x00));\n+    if (Wire.endTransmission(false)==0 &&\n+        Wire.requestFrom(int(address),2)==2) {\n+        int hi=Wire.read();\n+        int lo=Wire.read();\n+        int raw=(hi<<8)|lo;\n+        if (raw & 0x8000) raw-=65536;\n+        if (raw!=-32768) Serial.printf(\"TMP117 %.2f C\\n\",raw/128.0);\n+        else Serial.println(\"Waiting for conversion\");\n+    } else Serial.println(\"Sensor not ready\");\n     hw.token = false;\n     hw.devices = 0;\n     memset(hw.bus, 0, sizeof(hw.bus));\n"
  },
  {
    "title": "Design a custom home face",
    "goal": "Turn just the Status layout into an event progress card. Leave the other layouts intact.",
    "concept": "Branch on the resolved layout after the rotation and idle policy have run. The badge has already applied any temporary reactions, QR or uploaded frame. Count solved bits and use challengeCount for the progress range instead of a magic maximum.",
    "edits": [
      [
        "src/core/faces.cpp",
        "    int drift=int((now/17000)%3)-1;",
        "    if (layout==4) {\n        char line[22];\n        int flagsFound=bits(db.solved);\n        display.header(\"MY DAY\",db.me.name);\n        snprintf(line,sizeof(line),\"%u friends\",unsigned(db.used));\n        display.center(17,line);\n        snprintf(line,sizeof(line),\"%d of %d flags\",flagsFound,challengeCount);\n        display.center(30,line);\n        display.progress(8,42,112,flagsFound,challengeCount);\n        display.footer(\"OK menu / UP QR\");\n        return;\n    }\n    int drift=int((now/17000)%3)-1;"
      ]
    ],
    "verify": "Select Status in My badge → Display. Open the QR and return. Try rotating between Status and Conference. Progress should reflect your badge, not a sample score.",
    "fix": "Make sure you actually saved the setting. Artwork, QR and the idle companion can override the current face temporarily.",
    "extra": "",
    "patch": "--- a/firmware/src/core/faces.cpp\n+++ b/firmware/src/core/faces.cpp\n@@ -233,6 +233,18 @@\n     if (layout==2) return drawQr(db.me,p.primary,p.qr(p.primary));\n     if (layout==3 && art) {\n         memcpy(display.data,art->frames[art->frame(elapsed)],1024);\n+        return;\n+    }\n+    if (layout==4) {\n+        char line[22];\n+        int flagsFound=bits(db.solved);\n+        display.header(\"MY DAY\",db.me.name);\n+        snprintf(line,sizeof(line),\"%u friends\",unsigned(db.used));\n+        display.center(17,line);\n+        snprintf(line,sizeof(line),\"%d of %d flags\",flagsFound,challengeCount);\n+        display.center(30,line);\n+        display.progress(8,42,112,flagsFound,challengeCount);\n+        display.footer(\"OK menu / UP QR\");\n         return;\n     }\n     int drift=int((now/17000)%3)-1;\n"
  },
  {
    "title": "Add a USB command",
    "goal": "Add a read-only club greeting to the existing line-oriented console.",
    "concept": "The dispatcher already bounds incoming lines and separates UART, Studio requests and USB. Match an exact command at home, return one line, and exit. Do not print profiles or mirror free-form input. For settings use the approved Studio protocol instead.",
    "edits": [
      [
        "src/core/console.cpp",
        "    if (page == Extras && lab.command(input)) return;",
        "    if (page==Tagline && !strcmp(input,\"hello-club\")) {\n        hw.print(\"OK Hello, Sentinels!\\n\");\n        return;\n    }\n    if (page == Extras && lab.command(input)) return;"
      ]
    ],
    "verify": "Close Studio and any other serial monitor. Open the USB console at 115200 on the player port with newline endings. At home send hello-club and look for one greeting.",
    "fix": "This is a human console command, not an S2 command. Check the cable, port, exact case and LF. Do not use the UART pads or the bootloader port.",
    "extra": "",
    "patch": "--- a/firmware/src/core/console.cpp\n+++ b/firmware/src/core/console.cpp\n@@ -123,2 +123,6 @@\n         }\n+        return;\n+    }\n+    if (page==Tagline && !strcmp(input,\"hello-club\")) {\n+        hw.print(\"OK Hello, Sentinels!\\n\");\n         return;\n"
  },
  {
    "title": "Make a Web Serial reader",
    "goal": "Create a separate local page that asks permission and reads battery status. This lesson needs no firmware changes.",
    "concept": "The browser only opens a port after a click. Reuse the Studio client: it checks the model, gets approval, verifies the profile and reads health. The profile is read into memory but not displayed or saved. The finally block releases the port even on cancellation.",
    "edits": [],
    "verify": "With Studio disconnected and your badge at home, open http://127.0.0.1:8872/reader.html in desktop Chrome or Edge. Click Read battery, choose the badge and approve on the OLED. Try BACK instead and confirm the button becomes available again.",
    "fix": "Use localhost, not a file URL. Close PlatformIO and other tabs using the port, then reconnect. No serial API? Use a supported desktop browser. Delete your local reader folder to undo.",
    "extra": "<!doctype html>\n<html lang=\"en\"><meta charset=\"utf-8\">\n<title>My badge reader</title>\n<button id=\"read\">Read battery</button>\n<output id=\"result\" aria-live=\"polite\"></output>\n<script type=\"module\">\nimport {openPort, connectionError} from './serial.js';\nconst read = document.querySelector('#read');\nconst result = document.querySelector('#result');\nconst show = message => { result.textContent = message; };\nread.onclick = async () => {\n  read.disabled = true;\n  let badge;\n  try {\n    badge = await openPort(show, () => show('Disconnected'));\n    await badge.connect(); // requests profile access; do not log it\n    const status = await badge.stats();\n    show(status.battery < 0 ? 'No reading' : `${status.battery}%`);\n  } catch (error) {\n    show(connectionError(error));\n  } finally {\n    if (badge) await badge.disconnect().catch(() => {});\n    read.disabled = false;\n  }\n};\n</script></html>",
    "patch": ""
  }
];
// lesson-ui


const groups=[
  ['Screen and artwork',1,8],['Lights and buttons',9,12],['Menus, apps and games',13,16],
  ['Power and expansion',17,19],['Custom interfaces',20,22]
];
const setup=`<h2>1. Start with the right hardware and source</h2>
<p>These examples target Studio 2.0.0-rc1 and the Rev 1.1 ESP32-S3-WROOM-1-N8 player. Start with a clean copy of the matching project from your organiser. An older public release will not have the anchors. Keep a known-good copy, make a local branch for experiments, and <a href="#firmware">back up your badge</a>. Leave the board, partition layout and event data alone.</p>
<p>The purchased OLED plugs into J3 with VDD first. A 1.3″ SH1106 typically needs a two-column offset. Some modules are SSD1306. Use the <a href="#hardware/oled">hardware guide</a> and compare the display pins before powering up.</p>
<h2>2. Build the stock player first</h2>
<p>Install <a href="https://code.visualstudio.com/">VS Code</a> and the <a href="https://docs.platformio.org/en/latest/integration/ide/vscode.html">PlatformIO IDE extension</a>. Open the firmware folder containing <code>platformio.ini</code>. Use the PlatformIO terminal for these commands. Allow the first run to install its pinned platform and libraries. No Arduino IDE or separate OLED library is needed.</p>
<pre>pio --version
pio run -e badge
pio device list</pre>
<p>Check for SUCCESS and select the USB port that appears for your badge. A first build can take several minutes. Do not select the sim, devkit, lamp, ranger or beacon environment for a player badge.</p>
<h2>3. Load a personal build</h2>
<p>Use a spare badge with stable power. Close Studio and any serial monitor first. Hold rear BOOT, tap rear RESET, then release BOOT. List ports again: the ROM loader may have a different number. Replace COM7 with your loader port, for example /dev/ttyACM0 on Linux. The bootloader, partition table and application will be written. Never upload a filesystem or run erase for this exercise.</p>
<pre>pio run -e badge -t upload --upload-port COM7</pre>
<p>Tap RESET without holding any keys. Wait for the name tag. List ports again and use the running application’s port for the console, e.g. <code>pio device monitor -p COM8 -b 115200</code>. Type <code>info</code> and press Enter. Close with Ctrl+C before returning to Studio.</p>
<p>If the loader is missing, check power and a known data cable, close other serial tools, repeat BOOT + RESET and compare the port list. Review <a href="https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/establish-serial-connection.html">Espressif’s USB setup</a>. If flash succeeded but the screen is blank, see <a href="#firmware">panel recovery</a>. A known-good build on the same storage schema is the safest rollback.</p>
<h2>4. Find the right layer</h2>
<dl class="data"><dt>src/core</dt><dd>Badge pages, input, preferences, OLED drawing, USB commands and settings validation</dd><dt>src/apps</dt><dd>Games, device tools, companion activities and diagnostics</dd><dt>src/net</dt><dd>IR-assisted matching and encoded event packets</dd><dt>include/pins.h</dt><dd>Pin assignments for the ordered board</dd><dt>src/hal</dt><dd>Physical display, lights, power, USB, IR and radios</dd><dt>test and sim</dt><dd>Native regression tests and two-player desktop lab</dd><dt>studio</dt><dd>Static page, serial client and portable firmware adapter in the project root</dd></dl>
<h2>5. Test locally without a badge</h2>
<p>Try the <a href="#simulator">web simulator</a> to learn the controls. It runs the already bundled firmware, not edits in your local project. For a changed core install Python 3, Pillow, Tk and GCC/G++ with C++17 support (64-bit MinGW on Windows). Run these commands in the firmware folder. Close the desktop lab before rebuilding its library.</p>
<pre>python tools/native.py
python tools/native.py --sim
python sim/lab.py</pre>
<p>Run the tests once before editing. Changes to the expected UI may need corresponding tests. Native tools do not include hardware drivers. Never treat a desktop pass as proof of USB, electrical, thermal, RF or charging behaviour.</p>
<h2>6. Make one change at a time</h2>
<p>Lessons are independent. Use a fresh working copy for each, or undo the last one. Use either a downloadable patch from the repository root or the manual instructions, not both. If the old line differs, check the version instead of forcing a patch. Rebuild and test before sharing a change. Never commit personal backups, provisioning data or organiser files.</p>`;

function downloads({$,download,notice},info,number) {
  const isWeb=number===22;
  $('#download-example').onclick=()=>download(isWeb?'reader.html':`lesson-${number}.patch`,isWeb?info.extra:info.patch,isWeb?'text/html':'text/plain');
  for (const button of document.querySelectorAll('button[data-copy]')) {
    button.onclick=async()=>{
      try {
        await navigator.clipboard.writeText(document.getElementById(button.dataset.copy).textContent);
        button.textContent='Copied';
      } catch {
        notice('Select the code and copy it manually, or use the download.');
      }
    };
  }
}
export function develop(tab,ctx) {
  const {view,esc,head,go}=ctx;
  const number=Number(tab);
  const valid=Number.isInteger(number) && number>0 && number<=lessons.length;
  const links=`<div class="tabs"><a href="#develop" ${!valid && tab!=='setup'?'aria-current="page"':''}>All lessons</a><a href="#develop/setup" ${tab==='setup'?'aria-current="page"':''}>Setup &amp; recovery</a><a href="#hardware">Hardware</a><a href="#simulator">Simulator</a></div>`;
  if(!valid) {
    const intro=tab==='setup' ? head('Set up the firmware','Build the player environment and keep a recovery copy.') :
      head('Develop','22 independent lessons, from editing your first line to reading a badge over USB.');
    const groupsList=groups.map(([title,first,last])=>`<h2>${title}</h2><ol class="lesson-list" start="${first}">${lessons.slice(first-1,last).map((ex,i)=>`<li><a href="#develop/${first+i}">${esc(ex.title)}</a></li>`).join('')}</ol>`).join('');
    view.innerHTML=`<section class="reader">${intro}${links}${tab==='setup'?setup+go('develop/1','Start lesson 1','Change the boot message'):go('develop/setup','Before you start','Set up PlatformIO, build the player and learn how to recover')+groupsList}</section>`;
    return;
  }
  const info=lessons[number-1];
  const code=(id,content)=>`<pre id="${id}">${esc(content)}</pre><button type="button" class="quiet" data-copy="${id}">Copy code</button>`;
  const manual=info.edits.map(([filename,before,after],i)=>`<h3>${i+1}. <code>firmware/${esc(filename)}</code></h3>
      <p>Find this complete line:</p><pre>${esc(before)}</pre><p>Replace it with:</p>${code('block'+i,after)}`).join('');
  const file=`lesson-${number}.patch`;
  const cpp=`<h2>Apply one example</h2>
    <p>Use a clean copy of the Studio 2.0.0-rc1 firmware. Save the patch in the project root, next to the firmware folder. Review it, then run:</p>
    <pre>git apply --check ${file}\ngit apply ${file}</pre>
    <details open><summary>Or make the ${info.edits.length===1?'edit':'edits'} by hand</summary>${manual}</details>
    ${info.extra?`<h3>Alternative: your <a href="#art">own artwork</a></h3>${code('extra',info.extra)}`:''}
    ${number===19?'<p><a href="https://www.ti.com/lit/ds/symlink/tmp117.pdf">TI TMP117 register reference</a></p>':''}
    <h2>Build and try it</h2><p>Use the PlatformIO terminal in the firmware folder. Close the serial monitor and Studio first. Build, check the port with <code>pio device list</code>, then upload to your own test badge. Replace COM7 with the ROM loader port. <a href="#develop/setup">Detailed setup</a></p>
    <pre>pio run -e badge\npio run -e badge -t upload --upload-port COM7</pre>`;
  const reader=`<h2>Run from localhost</h2><p>Create a separate folder with just this HTML and a copy of <a href="serial.js" download>the serial client</a>, named <code>serial.js</code>. In a terminal in that folder run:</p><pre>python -m http.server 8872 --bind 127.0.0.1</pre>
    <h3>reader.html</h3>${code('extra',info.extra)}<p>Only approved pages you trust should have serial access. Do not put a serial app in an untrusted iframe.</p>`;
  view.innerHTML=`<section class="reader lesson">${head(esc(info.title),`Lesson ${number} of 22 · ${esc(info.goal)}`)}${links}
    <p>${esc(info.concept)}</p><div class="line"><button class="primary" id="download-example">Download ${number===22?'reader.html':file}</button></div>
    ${number===22?reader:cpp}
    <h2>Check the result</h2><p>${esc(info.verify)}</p><h3>If it does not work</h3><p>${esc(info.fix)}</p>
    <h2>Undo</h2>${number===22?'<p>Stop the local server with Ctrl+C. The page has not changed the firmware.</p>':`<p>From the project root, reverse just this patch, or put the original lines back by hand. Check your changes before rebuilding and re-uploading the clean player. If you edited further, restore from your working copy instead of forcing a reversal.</p><pre>git apply -R --check ${file}\ngit apply -R ${file}</pre>`}
    <hr><div class="split"><a href="#develop/${number===1?'setup':number-1}">← ${number===1?'Setup':'Previous lesson'}</a>${number===22?'<a href="#develop">All lessons</a>':`<a href="#develop/${number+1}">Next: ${esc(lessons[number].title)} →</a>`}</div></section>`;
  downloads(ctx,info,number);
}
