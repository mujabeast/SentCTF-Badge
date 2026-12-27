#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Private, offline SoftAP only. No user inputs, external resources or Bluetooth API.
// Studio extracts the exact same page between the raw string delimiters.
namespace sent::portal {
inline constexpr char page[] = R"portal(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="referrer" content="no-referrer">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
<title>SentCTF | Pocket Lion</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:#12151c;color:#fff3e4;font:16px/1.5 system-ui,sans-serif;text-align:center;display:grid;min-height:100vh;place-items:center;padding:18px}
main{width:100%;max-width:365px}
article{background:#222630;border:1px solid #414854;border-radius:26px;padding:26px 20px 20px;box-shadow:0 15px 60px #0004}
small{font-size:12px;color:#ffcb86;font-weight:700;letter-spacing:.14em}
svg{display:block;margin:21px auto 18px;width:130px;height:auto}
h1,h2{font-size:1.52rem;line-height:1.18;margin:0;text-wrap:balance}
p{margin:12px auto 22px;max-width:27ch;color:#d3dae5;text-wrap:balance}
a{display:block;text-decoration:none;background:#ffcb86;color:#28211b;padding:12px;border-radius:14px;font-weight:700;margin-top:9px}
a.secondary{background:#343a47;color:#fff3e4}
a:focus-visible{outline:3px solid #9fe5d6;outline-offset:3px}
footer{color:#b1baca;font-size:14px;margin:18px 6px 0}
section{display:none}section:target,#ask{display:block}section:target~#ask{display:none}
@media(max-height:550px){svg{width:75px;margin:8px auto}article{padding:12px}p{margin:8px auto}}
</style></head><body><main>
<article><small>SENTCTF &nbsp; / &nbsp; WI-FI DEMO</small>
<svg viewBox="0 0 144 126" aria-hidden="true" xmlns="http://www.w3.org/2000/svg">
<circle cx="72" cy="62" r="59" fill="#aa6050"/><path fill="#824638" d="M20 37Q5 59 21 88Q51 136 110 108Q78 111 50 84Z"/>
<g fill="#ffca89"><circle cx="35" cy="30" r="16"/><circle cx="109" cy="30" r="16"/>
<path d="M32 48Q37 23 72 23Q107 23 112 48Q149 92 72 97Q-5 92 32 48Z"/></g>
<g fill="#aa6050"><circle cx="34" cy="30" r="8"/><circle cx="110" cy="30" r="8"/></g>
<circle cx="51" cy="55" r="6" fill="#201c24"/><circle cx="53" cy="53" r="2" fill="white"/>
<path d="M87 56Q93 48 99 56M58 70Q64 86 72 67Q80 86 86 70" stroke="#201c24" stroke-width="4" stroke-linecap="round" fill="none"/>
<path d="M72 101C51 83 39 109 72 124C105 109 93 83 72 101" fill="#ff846b"/>
<path d="M127 2L130 11L139 14L130 17L127 26L124 17L115 14L124 11Z" fill="#ffe08c"/></svg>
<section id="yes" tabindex="-1"><h1>Emotionally paired.</h1><p>Technically, still single. Your lion has claimed the warm spot on your keyboard.</p><a href="#ask">Try again</a></section>
<section id="no" tabindex="-1"><h1>Understood.</h1><p>Pocket Lion has gone back to pretending it cannot see you.</p><a href="#ask">Give it another chance</a></section>
<section id="ask" tabindex="-1"><h1>Pair with Pocket Lion?</h1><p>Requests access to your snacks and the occasional forehead scratch.</p>
<a href="#yes">Pair for a snack</a><a href="#no" class="secondary">Not meow</a></section>
</article><footer>Just a joke. No Bluetooth pairing or login.<br>Close this page and leave the badge Wi-Fi when done.</footer>
</main></body></html>)portal";

// Only answer a single uncompressed IN address question on the isolated badge
// network. Do not copy EDNS records, retain queries or forward anything upstream.
inline size_t dnsReply(uint8_t* data, size_t n, size_t capacity) {
    if (n<17 || n>capacity || (data[2]&0xf8) || data[4] || data[5]!=1 ||
        data[6] || data[7] || data[8] || data[9]) return 0;
    size_t end=12;
    while (end<n && data[end]) {
        const size_t len=data[end];
        if (len>63 || end+1+len>=n) return 0;
        end+=1+len;
    }
    if (end==12 || end>=12+255 || end+5>n) return 0;
    ++end;
    if (data[end] || data[end+2] || data[end+3]!=1) return 0;
    const uint8_t type=data[end+1];
    end+=4;
    constexpr uint8_t aRecord[]={0xc0,12,0,1,0,1,0,0,0,0,0,4,192,168,4,1};
    if (type==1 && end+sizeof(aRecord)>capacity) return 0;
    data[2]=0x84|(data[2]&1);
    data[3]=0;
    memset(data+6,0,6);
    if (type!=1) return end;  // No IPv6 or other RR data on this local network.
    data[7]=1;
    memcpy(data+end,aRecord,sizeof(aRecord));
    return end+sizeof(aRecord);
}

// Parse just the method, path and Host. Never reflect or store supplied values.
enum class Response { Waiting, Redirect, Page, Head, Reject };
struct Request {
    char line[128]{};
    size_t used=0, total=0;
    bool first=true, root=false, head=false, local=false, seenHost=false;
    Response feed(char c) {
        if (++total>4096 || !c) return Response::Reject;
        if (c=='\r') return Response::Waiting;
        if (c!='\n') {
            if (used<sizeof(line)-1) line[used++]=c;
            return Response::Waiting;
        }
        line[used]=0;
        if (first) {
            first=false;
            head=!strncmp(line,"HEAD /",6);
            if (!head && strncmp(line,"GET /",5)) return Response::Reject;
            root=line[head?6:5]==' ';
        } else if (!used) {
            if (!root || !local) return Response::Redirect;
            return head?Response::Head:Response::Page;
        } else if (used>=5 && (line[0]|32)=='h' && (line[1]|32)=='o' &&
                   (line[2]|32)=='s' && (line[3]|32)=='t' && line[4]==':') {
            if (seenHost) return Response::Reject;
            seenHost=true;
            const char* value=line+5;
            while (*value==' ' || *value=='\t') ++value;
            local=!strcmp(value,"192.168.4.1") || !strcmp(value,"192.168.4.1:80");
        }
        memset(line,0,sizeof(line));
        used=0;
        return Response::Waiting;
    }
};
}  // namespace sent::portal
