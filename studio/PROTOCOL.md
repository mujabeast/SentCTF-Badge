# SentCTF Studio protocol 2

This is the host contract implemented by the player firmware and Studio. It is not a claim of physical USB interoperability until the first-board tests pass. Existing console tools, UART and Web Serial are separate interfaces. A PC with USB access is a trusted machine, not a verified identity.

## Transport and consent

Use the running Rev 1.1 player application on native USB CDC, 115200, 8N1, no hardware flow control, DTR and RTS asserted. The web client asks for an Espressif port (VID `303A`) on a user click, then identifies it by the handshake below. The VID alone is insufficient. Close monitors first. No automatic port opening, automatic update, background upload or reboot. HID reports are not part of this protocol. The installer is not a ROM flasher.

Send printable ASCII, single spaces, no leading or trailing space, and LF. A request has at most 319 bytes before LF. CR is also accepted by the console. One outstanding request per port; never pipeline requests. Numeric parameters are unsigned decimal, not hexadecimal, unless called HEX. Request IDs are nonzero, at most 4294967295. Choose a new ID for each request and ignore unrelated console lines and other IDs. Responses end in LF. Ignore CR and bound the receive buffer (Studio: 640 characters).

```text
S2 1 HELLO
S2 1 OK SentCTF 2 2.0.0-rc1 SENT-R11-S3-N8-PLAYER-2 512 12 512
S2 2 OPEN
S2 2 WAIT
S2 2 OK
S2 3 STAT
S2 3 OK 82 3920 1 60 152240 136600 0 0 0 0 0
S2 4 CLOSE
S2 4 OK
```

Alternating requests and replies above are an example, not a real sensor log. A `WAIT` is intermediate; the final `OK [payload]` or `ERR reason` has the **same ID**. `OK` with no payload still terminates in LF. The example `60` is a decimal address (0x3C).

Start at the name tag, not the serial bridge or a factory/organiser app. `OPEN` requires physical OK; it clears any previous book grant. It authorises reading the full profile, including unshared fields, health and stored artwork. A new `BOOK` approval is required for contacts. Every mutation needs a separate press. Press BACK to decline a prompt or cancel a transfer. Ignore accidental confirmation during the first 180 ms after a prompt. UP, not OK, authorises a complete contact clear or player reset. Confirmation expires in 30 s. The idle session expires in 120 s without a request. In-flight writes time out after 15 s between requests. Leaving home, loss of the player CDC connection, sleep or reset closes it. The browser uses a 6 s acknowledgement timeout, extended to 35 s on WAIT. It does not resend a destructive request after ambiguous failure. Reconnect, approve again and inspect saved state.

## Commands

| Request after ID | Success payload / effect |
|---|---|
| `HELLO` | Product, wire major, firmware version, target, config bytes, max frames, contact capacity. Require exact major, target and capacities. Non-player builds use `SENT-OTHER`. |
| `OPEN` | WAIT → OK. Profile/art/health access from home. |
| `STAT` | `percent millivolts disk oledAddress freeHeap minFreeHeap cardCount xp solvedMask role wins`. Battery/voltage unavailable is −1, disk is 0/1, OLED is a 7-bit decimal address or 0, heaps are bytes. The solved field is a bit mask, not a count. No software charging flag. |
| `SIZE C` / `SIZE A` | `length crc32`. No artwork: `0 0`. No firmware read API. |
| `READ C offset` / `READ A offset` | Lowercase HEX, at most 128 bytes before encoding. Offset is in **bytes**. Do not request beyond the final byte. Check total size and CRC before using. |
| `BEGIN kind length crc32` | Stage exactly one C, A or F transfer. C/A: immediate OK. F: WAIT for physical OK **before** flash writing. |
| `PART offset hex` | 1–128 bytes, two lowercase hex digits per byte. Strictly next byte offset. Returns total accepted bytes as decimal. For F, use 128 bytes in the first chunk. |
| `END` | C/A: verify length, CRC and content; WAIT for OK to save; a second read/compare is required for a verified write. F: validate and switch the next boot slot; expect `OK REBOOT`, then disconnect and tap RESET. |
| `ABORT` | Discard staged content and pending prompt, cancel an active OTA writer. A completed operation cannot be undone by ABORT. |
| `BOOK` | WAIT for permission to read contacts. Re-check `STAT` before enumerating. |
| `CARD index` | HEX of one ASCII record: `id|team|role|handle|shortLink|name|teamName|status|github|linkedin|telegram|website|custom`. Legacy short cards stop just after the separator following `shortLink`. Index starts at 0. Treat data as untrusted text, not HTML. |
| `REMOVE index id` | Requires book access and current matching ID. WAIT for OK. Re-enumerate after deletion: rows shift. |
| `CLEAR` | Requires book access. WAIT for UP to clear the address book. Verify count is zero. |
| `RESET PLAYER` | WAIT for UP. Resets player preferences, art, contact book, application records, scores and achievements. Does not clear installed event data, badge ID, firmware or OS Bluetooth bonds. Not a secure wipe. |
| `CLOSE` | Release the current session and discard uncommitted bytes. The host then closes its reader/writer locks and port. |

`C` means configuration, `A` artwork, `F` player application. CRC is CRC-32/ISO-HDLC over the exact binary bytes, reflected `0xEDB88320`, initial and final XOR `0xFFFFFFFF`. ASCII `123456789` gives decimal `3421780262`. CRC detects transfer errors, not malicious content. A truncated, overlong or syntactically malformed line may receive no S2 reply. On any mismatch abort or close; do not infer success. The browser only reports progress after matching acknowledgements, and distinguishes the profile and artwork commits.

| Error | Recovery |
|---|---|
| `LOCKED`, `HOME`, `DENIED`, `TIMEOUT` | Go home and reconnect when ready. Never simulate physical approval on the real device. |
| `BUSY`, `OFFSET`, `SHORT`, `INVALID`, `REQUEST` | Abort, verify version/format/checksum and start a fresh transfer. A SHORT or OFFSET can leave the transfer open. |
| `SIZE`, `POWER`, `RAM` | Verify target and allowed size. Charge first or free working memory. Never bypass a battery guard. |
| `STORAGE`, `WRITE`, `IMAGE` | Stop. Preserve the current data; check disk, power and a trusted application. Reconnect and verify state. A failure while clearing redundant records may follow a partially committed change. |

## Profile wire schema 1, exactly 512 bytes

Bytes 0–22 are single unsigned bytes in this order. Strings must be NUL terminated and zero padded; all reserved bytes are zero. Unknown/reserved values are rejected. No email, credentials, event pack, custom scripts, roles or arbitrary GPIO assignments are writable via this record.

| Offset | Field | Range / enumeration in order from zero |
|---:|---|---|
| 0 | schema | 1 |
| 1 | team | Red, Blue, Green, Yellow |
| 2 | led | 0–5; 0 is off |
| 3 | contrast | 0–5, panel codes 5, 44, 90, 150, 210, 255 |
| 4 | timeout | 60, 120, 300, 600 seconds, disabled |
| 5 | effects | steady, pulse, chase |
| 6–8 | ir, ble, clock | 0/1 each; receive event clock is opt-in |
| 9 | layout | conference, companion, networking QR, artwork, status, rotate |
| 10 | power | conference (sixfold timeout), everyday, battery saver (60 s, reduced brightness and refresh) |
| 11 | idle | off, 15, 30, 60, 120, 300 seconds |
| 12 | mood | friendly, sleepy, chaotic, curious, competitive, shy, playful, serious |
| 13 | costume | original, sleepy, happy, headphones, sunglasses, flag, laptop, crown, hoodie, heart, determined, celebration |
| 14 | cadence | still, occasional, normal, frequent |
| 15–16 | react, showName | 0/1 each |
| 17 | screens | nonzero mask 1–31, bits 0–4 of nonrotating layouts |
| 18 | interval | 3–120 seconds |
| 19 | primary | handle, GitHub, LinkedIn, Telegram, website, custom; any non-handle must be populated and shared |
| 20 | share | optional field mask 0–255, least significant bit first in the string order below excluding handle |
| 21 | panel | build default, SSD1306, SH1106 |
| 22 | saver | lion, artwork, alternate lion and home |
| 23–31 | reserved | zero |
| 32 | handle | 11 bytes, 1–10 characters; first ASCII alphanumeric or underscore, later also dot and hyphen |
| 43 | name | 21 bytes, 0–20 characters |
| 64 | teamName | 17 bytes, 0–16 characters |
| 81 | status | 41 bytes, 0–40 characters |
| 122, 195, 268, 341, 414 | GitHub, LinkedIn, Telegram, website, custom | 73 bytes per slot; 0–72 characters each |
| 487–511 | padding | zero |

Text is printable ASCII except vertical bar. Links start with lowercase `https://`, use an ASCII host (letters, digits, dot, hyphen), no port, credentials, whitespace or unsafe delimiters. Prefer short canonical links. The web client also checks URL parsing. Optional **shared** values have a combined 168-character budget. Unshared strings can appear on the badge, in a USB profile read or in a backup. The display name is not a substitute for the handle. QR codes encode the handle or one shared URL, not the full card.

## Artwork wire schema 1

Exactly `28 + count × 1024` bytes (1,052–12,316 bytes). Bytes 0–3: version 1, frame count 1–12, loop 0/1, zero. Bytes 4–27: twelve unsigned 16-bit little-endian frame times in milliseconds, 100–10,000 for active frames and zero for the rest. Frames follow consecutively. One 128 by 64 monochrome frame uses eight horizontal pages, each 128 bytes. Byte `x + 128 × floor(y/8)` contains the pixel at bit `y mod 8`, LSB at the top. A set bit lights a pixel. Single-run animation holds the last frame. A raw 1024-byte export has no header; Studio packages it before upload. The C++ header uses page bytes too, not the row format of `Screen::image`.

## Storage, compatibility and update limits

- Rev 1.1 N8, no external RAM: `default_8MB.csv` uses two app slots of 3,342,336 bytes each, at 0x10000 and 0x340000. LittleFS is 1,572,864 bytes at 0x670000, partition label `spiffs`. Leave partitioning, NVS, event records and crash partition alone. Only an entirely blank data partition may auto-format. Corruption is not permission to erase.
- Player journal: two alternating files. A 24-byte header covers magic, schema, generation, size, payload CRC, header CRC. The new body has 88 legacy bytes, 512-byte profile, 512 little-endian 16-bit stable slot references and the used 52-byte cards. Maximum body 28,248 bytes. Load the newest valid generation, falling back to the other. Schema 1 is read and migrated in memory, then stored as schema 2 on the next save. Older firmware cannot reliably recover schema 2. Do not downgrade without a backup/migration plan.
- One picture record at ID 50, fixed body 12,316 bytes plus 4-byte CRC. Public fields are stored separately in records 64–127, eight 180-byte entries per group plus a 4-byte record CRC. Owner IDs must match. Groups reuse unreferenced slots after deletion. A failed extended save can retain only the short card. File replacement uses a temporary file then rename; the contact journal and extended fields are not one cross-file transaction. Recheck after any interrupted operation. No forensic-deletion claim.
- Radio format 2 is **not compatible** with the old frame. Standardise the builds at an event. ESP-NOW data frames are 248 bytes: header, 50-byte short card fields, 176-byte optional card and CRC. Optional fields use eight positions separated by seven bars and NUL padding. Accepted cards always carry device ID, handle, colour team and role, and may include a short copy of the public primary URL. A shared four-digit code and consent reduce accidental swaps. The radio is not encrypted or an identity proof.
- Only the player accepts F. The host requires the SHA-256 of the selected **application-only** image from an independent trusted release source. The current player checks 65,536–3,342,336 bytes, battery, storage, chip ID, app header, marker `SENT-R11-S3-N8-PLAYER-2`, CRC, stream completion and the platform OTA result. Arduino Update uses the inactive app slot. The marker and digest comparison prevent accidents, **not publisher impersonation**. There is no secure-boot guarantee, automatic application rollback or browser recovery of empty boards. Never distribute an unqualified image. Use the ROM loader if the new application cannot run.
- `format: 2` JSON backup contains profile and optional lowercase HEX artwork only. Contact export is CSV or vCard and is not an import mechanism. Scores, remote records, badges met, radio bonds and organiser data are not included. Do not publish any export or place it under the static root.
