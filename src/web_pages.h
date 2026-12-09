#pragma once
#include <Arduino.h>

#ifdef BOARD_WT32_ETH01
#define NET_STATUS \
  "<h2>Network</h2>\n" \
  "<p id=\"net\">checking...</p>\n" \
  "<script>\n" \
  "async function net(){const e=document.getElementById('net');\n" \
  " try{const n=await(await fetch('/api/net')).json(),p=[];\n" \
  "  if(n.eth)p.push(n.eth.up?'<span class=\"dot ok\"></span>Ethernet: <b>'+n.eth.ip+'</b> ('+n.eth.speed+' Mbit/s'+(n.eth.full?', full duplex':'')+')':'<span class=\"dot bad\"></span>Ethernet: '+(n.eth.link?'cable connected, waiting for an address':'no cable'));\n" \
  "  p.push(n.wifi.up?'<span class=\"dot ok\"></span>Wi-Fi: <b>'+n.wifi.ip+'</b> on '+n.wifi.ssid.replace(/[<>&]/g,'')+' ('+n.wifi.rssi+' dBm)':'<span class=\"dot\"></span>Wi-Fi: '+(n.eth&&n.eth.up?'off, Ethernet is used':'not connected'));\n" \
  "  if(n.ap)p.push('<span class=\"dot ok\"></span>Own access point is on (192.168.4.1)');\n" \
  "  e.innerHTML=p.join('<br>');\n" \
  " }catch(x){e.textContent='no link to the dongle'}\n" \
  " setTimeout(net,5000)}\n" \
  "net();\n" \
  "</script>\n"
#endif

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Shutters Dongle</title>
<style>
:root{--bg:#0d0d0d;--fg:#f4f1ea;--surface:#1c1c1c;--surface2:#242424;--border:#2a2a2a;--accent:#e2863a;--accent2:#f4b860;--muted:#a8a29b}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{font-family:system-ui,-apple-system,"Segoe UI",sans-serif;font-size:15px;margin:0;background:var(--bg);color:var(--fg);line-height:1.4;overflow-x:hidden}
nav{display:flex;flex-wrap:wrap;gap:4px;background:var(--surface);border-bottom:1px solid var(--border);padding:6px 10px}
nav a{color:var(--muted);font-weight:600;text-decoration:none;padding:4px 10px;border-radius:6px}
nav a:hover{color:var(--accent)}
nav a.on{color:#0d0d0d;background:var(--accent)}
main{max-width:900px;margin:0 auto;padding:10px 12px;overflow-wrap:anywhere}
h1,h2{color:var(--accent2);font-family:Georgia,"Times New Roman",serif;font-size:1.1em;margin:14px 0 4px}
h1:first-child,h2:first-child{margin-top:0}
p{color:var(--muted);margin:6px 0}
b,code{color:var(--fg)}
pre{background:var(--surface);border:1px solid var(--border);border-radius:8px;padding:8px 10px;margin:6px 0;white-space:pre-wrap;word-break:break-all;color:var(--fg)}
label{display:block;margin-top:8px;font-weight:600;color:var(--fg)}
input,select{font:inherit;color:var(--fg);background:var(--surface2);border:1px solid var(--border);border-radius:8px;padding:5px 8px;max-width:100%}
input[type=text],input[type=password],input[type=number],input[type=search],select{width:100%}
input[type=checkbox]{width:auto;accent-color:var(--accent)}
input[type=file]{width:100%;margin:6px 0}
button{font:inherit;font-weight:600;color:#0d0d0d;background:var(--accent);border:0;border-radius:8px;padding:6px 12px;margin:2px 3px 2px 0;cursor:pointer}
button:hover{background:var(--accent2)}
button.net{display:block;width:100%;text-align:left;background:var(--surface2);color:var(--fg);border:1px solid var(--border)}
button.net:hover{background:var(--surface);color:var(--accent2)}
button.danger{background:#c0392b;color:#fff}
button.danger:hover{background:#d84a3a;color:#fff}
button.ghost{background:var(--surface2);color:var(--fg);border:1px solid var(--border)}
small{color:var(--muted);display:block;margin-top:2px}
.err{color:#e2553a}
.dot{display:inline-block;width:.75em;height:.75em;border-radius:50%;background:var(--muted);margin-right:.5em}
.dot.ok{background:#3fb950}
.dot.bad{background:#c0392b}
.blink{animation:bl 1s steps(1,end) infinite}
@keyframes bl{50%{opacity:.35}}
details{margin-top:2px}
summary{color:var(--muted);cursor:pointer}
.conf{background:var(--surface2);border:1px solid var(--border);border-radius:8px;padding:8px;margin-top:6px}
.sv{color:var(--accent2);font-size:.85em;margin-left:8px}
.top{display:flex;flex-wrap:wrap;align-items:center;gap:4px 12px;margin:0 0 6px}
.top a{color:var(--accent2)}
.top .cnt{color:var(--muted)}
table{border-collapse:collapse;width:100%}
th{color:var(--muted);text-align:left;font-weight:600;padding:3px 6px}
td{border-top:1px solid var(--border);padding:4px 6px;vertical-align:middle}
td:first-child{white-space:nowrap;vertical-align:top}
.main>div{margin:0 0 6px}
.nm{display:flex;align-items:center;gap:8px}
.nm b{min-width:1.5em;text-align:right}
.nm input{flex:1;min-width:10em}
.two{display:flex;gap:8px}.two>div{flex:1;min-width:0}
.nm .sv{margin:0}.nm .sv:empty{display:none}
[hidden]{display:none!important}
.room{background:var(--surface);border:1px solid var(--border);border-radius:12px;padding:4px 8px;margin:0 0 8px}
.room>summary{color:var(--muted);padding:4px 0}
.room>summary .rs{display:inline-flex;flex-wrap:wrap;align-items:center;gap:4px 10px;width:calc(100% - 1.5em);vertical-align:middle;color:var(--fg);font-weight:600}
.room>summary .rn{color:var(--accent2)}
.room>summary .rc{color:var(--muted);font-weight:400}
.room>summary .rb{margin-left:auto}
.room>summary .rh{margin:0 0 0 auto}
.room>summary .rp{margin:6px 0 2px 1.5em}
.room>.nm{margin:2px 0 4px}
.room>.rmore{margin:0 0 6px}
.pos{display:flex;align-items:center;gap:8px}
.pos input{flex:1;accent-color:var(--accent)}
.pos span{min-width:5.5em;color:var(--muted)}
.calib{background:var(--surface2);border:1px solid var(--border);border-radius:8px;padding:8px;margin-top:6px}
.calib>div{display:flex;align-items:center;gap:8px;margin-top:4px}
.calib>div span{min-width:3em;color:var(--muted)}
.calib>div b{min-width:5em}
.calib>div b.ed{cursor:pointer;text-decoration:underline dotted;text-underline-offset:3px}
.calib>div b input{width:6em}
.tag{background:var(--surface2);border:1px solid var(--border);border-radius:6px;padding:0 6px;font-size:.8em;color:var(--accent2)}
@media(max-width:720px){
 table,thead,tbody,tr,td{display:block;width:100%}
 thead{display:none}
 tr{background:var(--surface);border:1px solid var(--border);border-radius:12px;padding:6px 8px;margin:0 0 8px}
 td{border:0;padding:2px 0}
 button{padding:8px 11px}
}
</style></head><body>
<nav><a href="/index.html">Home</a><a href="/system.html">System</a><a href="/shutter.html">Shutter</a><a href="/log.html">Log</a></nav><main>)HTML";

static const char PAGE_TAIL[] PROGMEM = "</main><script>document.querySelectorAll('nav a').forEach(function(a){var p=location.pathname;if(p==='/')p='/index.html';if(a.getAttribute('href')===p)a.classList.add('on')})</script></body></html>";

static const char PAGE_HOME[] PROGMEM = R"HTML(
<h2>Shutters Dongle</h2>
)HTML"
#ifdef BOARD_WT32_ETH01
NET_STATUS
#endif
R"HTML(<p>Bridges <b>Somfy RTS</b> and <b>A-OK</b> shutter motors to MQTT and Home Assistant. Created by Endruch &mdash;
source code, hardware files and the 3D-printable case are on
<a href="https://github.com/Endruch/Shutters-dongle" target="_blank" rel="noopener noreferrer">GitHub</a>. If this dongle is
useful to you, you're welcome to
<a href="https://buymeacoffee.com/endruch" target="_blank" rel="noopener noreferrer">buy me a coffee</a>.</p>

<h2>Access &amp; passwords</h2>
)HTML"
#ifdef BOARD_WT32_ETH01
R"HTML(<p>Ethernet is the main connection: plug in the cable and the dongle gets an address by DHCP (or the static address from the System page).
Without a cable it joins the Wi-Fi networks set on the System page as a fallback, and switches back to Ethernet as soon as the cable has an address.
Until it is set up and with no cable, it runs its own access point <b>ShuttersDongle-XXXXXX</b> (six characters unique to this dongle) for setup at 192.168.4.1;
later the Wi-Fi access point switch in Home Assistant opens it for 20 minutes (or closes it right away).
The first password is <code>shutters</code> and must be replaced within 20 minutes after the dongle is powered on.
The Web interface switch in Home Assistant turns this web interface off; it still opens after the dongle is powered on and closes again once it has not been used for 20 minutes.
Forgot the password? This board has no usable BOOT button (GPIO0 is the Ethernet clock): erase the flash and flash the firmware again.
The <b>ShuttersDongle-XXXXXX</b> name itself can be replaced with something friendlier, like <code>shutter-kitchen</code>, under Device name on the System page.</p>
)HTML"
#else
R"HTML(<p>Until it is set up the dongle runs its own access point <b>ShuttersDongle-XXXXXX</b> (six characters unique to this dongle, the LED on the board is lit while it is on).
The first password is <code>shutters</code> and must be replaced within 20 minutes after the dongle is powered on or BOOT is pressed. After it joins your Wi-Fi the access
point turns off and does not come back by itself: press BOOT briefly or use the Wi-Fi access point switch in Home Assistant to open it for 20 minutes (or close it right away). Two Wi-Fi networks can be configured, the stronger one is used.
The Web interface switch in Home Assistant turns this web interface off; it still opens after the dongle is powered on or BOOT is pressed briefly and closes again once it has not been used for 20 minutes.
Forgot the password? Hold the BOOT button for 10 seconds while the dongle is running: Wi-Fi settings and password are reset (channels and MQTT settings are kept).
The <b>ShuttersDongle-XXXXXX</b> name itself can be replaced with something friendlier, like <code>shutter-kitchen</code>, under Device name on the System page.</p>
)HTML"
#endif
#ifdef BOARD_WT32_ETH01
R"HTML(
<h2>CC1101 wiring (WT32-ETH01)</h2>
<p>Radio module on the free header pins. Pins are editable on the System page.</p>
<div style="max-width:380px;margin:6px auto"><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 372" width="100%" role="img" aria-label="Wiring: WT32-ETH01 GPIO4/33/14/32/35 to CC1101 GDO0/CSN/SCK/MOSI/MISO, 3V3 to VCC, GND to GND; GDO2 not connected."><title>WT32-ETH01 + CC1101 wiring</title><style>text{font-family:system-ui,-apple-system,Helvetica,Arial,sans-serif;fill:#f4f1ea}.dim{fill:#a8a29b}.hd{font-weight:700;font-size:15px}</style><rect x="1" y="1" width="398" height="370" rx="16" fill="#1c1c1c" stroke="#2a2a2a"/><text x="32" y="38" class="hd">WT32-ETH01</text><text x="368" y="38" class="hd" text-anchor="end">CC1101</text><text x="32" y="52" font-size="11" class="dim">header pins</text><text x="368" y="52" font-size="11" class="dim" text-anchor="end">8-pin header</text><text x="200.0" y="52" font-size="10.5" class="dim" text-anchor="middle">check the pin labels on your module</text><circle cx="130" cy="88" r="4" fill="#8b8b8b"/><circle cx="270" cy="88" r="4" fill="#8b8b8b"/><line x1="136" y1="88" x2="264" y2="88" stroke="#8b8b8b" stroke-width="3" stroke-linecap="round"/><text x="32" y="93" font-size="15" font-weight="600" text-anchor="start">GND</text><text x="368" y="93" font-size="15" font-weight="600" text-anchor="end">GND</text><text x="200.0" y="80" font-size="11" class="dim" text-anchor="middle">ground</text><circle cx="130" cy="126" r="4" fill="#ef6a5f"/><circle cx="270" cy="126" r="4" fill="#ef6a5f"/><line x1="136" y1="126" x2="264" y2="126" stroke="#ef6a5f" stroke-width="3" stroke-linecap="round"/><text x="32" y="131" font-size="15" font-weight="600" text-anchor="start">3V3</text><text x="368" y="131" font-size="15" font-weight="600" text-anchor="end">VCC</text><text x="200.0" y="118" font-size="11" class="dim" text-anchor="middle">3.3 V power</text><circle cx="130" cy="164" r="4" fill="#e2863a"/><circle cx="270" cy="164" r="4" fill="#e2863a"/><line x1="136" y1="164" x2="264" y2="164" stroke="#e2863a" stroke-width="3" stroke-linecap="round"/><text x="32" y="169" font-size="15" font-weight="600" text-anchor="start">GPIO4</text><text x="368" y="169" font-size="15" font-weight="600" text-anchor="end">GDO0</text><text x="200.0" y="156" font-size="11" class="dim" text-anchor="middle">TX data</text><circle cx="130" cy="202" r="4" fill="#b083f0"/><circle cx="270" cy="202" r="4" fill="#b083f0"/><line x1="136" y1="202" x2="264" y2="202" stroke="#b083f0" stroke-width="3" stroke-linecap="round"/><text x="32" y="207" font-size="15" font-weight="600" text-anchor="start">GPIO33</text><text x="368" y="207" font-size="15" font-weight="600" text-anchor="end">CSN</text><text x="200.0" y="194" font-size="11" class="dim" text-anchor="middle">chip select</text><circle cx="130" cy="240" r="4" fill="#e0b830"/><circle cx="270" cy="240" r="4" fill="#e0b830"/><line x1="136" y1="240" x2="264" y2="240" stroke="#e0b830" stroke-width="3" stroke-linecap="round"/><text x="32" y="245" font-size="15" font-weight="600" text-anchor="start">GPIO14</text><text x="368" y="245" font-size="15" font-weight="600" text-anchor="end">SCK</text><text x="200.0" y="232" font-size="11" class="dim" text-anchor="middle">SPI clock</text><circle cx="130" cy="278" r="4" fill="#4c9eee"/><circle cx="270" cy="278" r="4" fill="#4c9eee"/><line x1="136" y1="278" x2="264" y2="278" stroke="#4c9eee" stroke-width="3" stroke-linecap="round"/><text x="32" y="283" font-size="15" font-weight="600" text-anchor="start">GPIO32</text><text x="368" y="283" font-size="15" font-weight="600" text-anchor="end">MOSI (SI)</text><text x="200.0" y="270" font-size="11" class="dim" text-anchor="middle">ESP32 -&gt; module</text><circle cx="130" cy="316" r="4" fill="#3fb950"/><circle cx="270" cy="316" r="4" fill="#3fb950"/><line x1="136" y1="316" x2="264" y2="316" stroke="#3fb950" stroke-width="3" stroke-linecap="round"/><text x="32" y="321" font-size="15" font-weight="600" text-anchor="start">GPIO35</text><text x="368" y="321" font-size="15" font-weight="600" text-anchor="end">MISO (SO)</text><text x="200.0" y="308" font-size="11" class="dim" text-anchor="middle">module -&gt; ESP32</text><text x="368" y="350" font-size="13" class="dim" text-anchor="end">GDO2 &#183; not connected</text><text x="32" y="380" font-size="11" class="dim">Pins 0, 16, 18, 19, 21-23, 25-27 belong to Ethernet.</text><text x="32" y="396" font-size="11" class="dim">Use the 3V3 pin, not 5V, for the CC1101.</text></svg></div>
)HTML"
#else
R"HTML(
<h2>CC1101 wiring</h2>
<p>Radio module and the Wi-Fi status LED. Pins are editable on the System page.</p>
<div style="max-width:380px;margin:6px auto"><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 486" width="100%" role="img" aria-label="Wiring: ESP32 GPIO4/5/18/23/19 to CC1101 GDO0/CSN/SCK/MOSI/MISO, 3V3 to VCC, GND to GND; GDO2 not connected. Status LED: GPIO2 through a 330 ohm resistor to the LED anode, cathode to GND."><title>ESP32 + CC1101 wiring, and the status LED</title><style>text{font-family:system-ui,-apple-system,Helvetica,Arial,sans-serif;fill:#f4f1ea}.dim{fill:#a8a29b}.mono{font-family:Menlo,Consolas,monospace}.hd{font-weight:700;font-size:15px}</style><rect x="1" y="1" width="398" height="484" rx="16" fill="#1c1c1c" stroke="#2a2a2a"/><text x="32" y="38" class="hd">ESP32</text><text x="368" y="38" class="hd" text-anchor="end">CC1101</text><text x="32" y="52" font-size="11" class="dim">38-pin board</text><text x="368" y="52" font-size="11" class="dim" text-anchor="end">8-pin header</text><text x="200.0" y="52" font-size="10.5" class="dim" text-anchor="middle">check the pin labels on your module</text><circle cx="130" cy="88" r="4" fill="#8b8b8b"/><circle cx="270" cy="88" r="4" fill="#8b8b8b"/><line x1="136" y1="88" x2="264" y2="88" stroke="#8b8b8b" stroke-width="3" stroke-linecap="round"/><text x="32" y="93" font-size="15" font-weight="600" text-anchor="start">GND</text><text x="368" y="93" font-size="15" font-weight="600" text-anchor="end">GND</text><text x="200.0" y="80" font-size="11" class="dim" text-anchor="middle">ground</text><circle cx="130" cy="126" r="4" fill="#ef6a5f"/><circle cx="270" cy="126" r="4" fill="#ef6a5f"/><line x1="136" y1="126" x2="264" y2="126" stroke="#ef6a5f" stroke-width="3" stroke-linecap="round"/><text x="32" y="131" font-size="15" font-weight="600" text-anchor="start">3V3</text><text x="368" y="131" font-size="15" font-weight="600" text-anchor="end">VCC</text><text x="200.0" y="118" font-size="11" class="dim" text-anchor="middle">3.3 V power</text><circle cx="130" cy="164" r="4" fill="#e2863a"/><circle cx="270" cy="164" r="4" fill="#e2863a"/><line x1="136" y1="164" x2="264" y2="164" stroke="#e2863a" stroke-width="3" stroke-linecap="round"/><text x="32" y="169" font-size="15" font-weight="600" text-anchor="start">GPIO4</text><text x="368" y="169" font-size="15" font-weight="600" text-anchor="end">GDO0</text><text x="200.0" y="156" font-size="11" class="dim" text-anchor="middle">TX data</text><circle cx="130" cy="202" r="4" fill="#b083f0"/><circle cx="270" cy="202" r="4" fill="#b083f0"/><line x1="136" y1="202" x2="264" y2="202" stroke="#b083f0" stroke-width="3" stroke-linecap="round"/><text x="32" y="207" font-size="15" font-weight="600" text-anchor="start">GPIO5</text><text x="368" y="207" font-size="15" font-weight="600" text-anchor="end">CSN</text><text x="200.0" y="194" font-size="11" class="dim" text-anchor="middle">chip select</text><circle cx="130" cy="240" r="4" fill="#e0b830"/><circle cx="270" cy="240" r="4" fill="#e0b830"/><line x1="136" y1="240" x2="264" y2="240" stroke="#e0b830" stroke-width="3" stroke-linecap="round"/><text x="32" y="245" font-size="15" font-weight="600" text-anchor="start">GPIO18</text><text x="368" y="245" font-size="15" font-weight="600" text-anchor="end">SCK</text><text x="200.0" y="232" font-size="11" class="dim" text-anchor="middle">SPI clock</text><circle cx="130" cy="278" r="4" fill="#4c9eee"/><circle cx="270" cy="278" r="4" fill="#4c9eee"/><line x1="136" y1="278" x2="264" y2="278" stroke="#4c9eee" stroke-width="3" stroke-linecap="round"/><text x="32" y="283" font-size="15" font-weight="600" text-anchor="start">GPIO23</text><text x="368" y="283" font-size="15" font-weight="600" text-anchor="end">MOSI (SI)</text><text x="200.0" y="270" font-size="11" class="dim" text-anchor="middle">ESP32 -&gt; module</text><circle cx="130" cy="316" r="4" fill="#3fb950"/><circle cx="270" cy="316" r="4" fill="#3fb950"/><line x1="136" y1="316" x2="264" y2="316" stroke="#3fb950" stroke-width="3" stroke-linecap="round"/><text x="32" y="321" font-size="15" font-weight="600" text-anchor="start">GPIO19</text><text x="368" y="321" font-size="15" font-weight="600" text-anchor="end">MISO (SO)</text><text x="200.0" y="308" font-size="11" class="dim" text-anchor="middle">module -&gt; ESP32</text><text x="368" y="350" font-size="13" class="dim" text-anchor="end">GDO2 &#183; not connected</text><line x1="32" y1="368" x2="368" y2="368" stroke="#2a2a2a" stroke-width="1"/><text x="32" y="396" class="hd" font-size="14">Status LED</text><text x="368" y="396" font-size="11" class="dim" text-anchor="end">lit while own Wi-Fi is on</text><circle cx="32" cy="442" r="4" fill="#f4b860"/><text x="32" y="464" font-size="12" text-anchor="start">GPIO2</text><line x1="32" y1="442" x2="78" y2="442" stroke="#f4b860" stroke-width="3"/><polyline points="78.0,442 89.0,452 100.0,432 111.0,452 122.0,432 133.0,452 144.0,442" fill="none" stroke="#f4b860" stroke-width="3" stroke-linejoin="round"/><text x="111.0" y="424" font-size="11" class="dim" text-anchor="middle">330 &#937;</text><line x1="144" y1="442" x2="184" y2="442" stroke="#f4b860" stroke-width="3"/><polygon points="184,431 184,453 204,442" fill="none" stroke="#f4f1ea" stroke-width="2.5"/><line x1="204" y1="429" x2="204" y2="455" stroke="#f4f1ea" stroke-width="3"/><text x="194" y="470" font-size="10" class="dim" text-anchor="middle">anode +</text><text x="204" y="422" font-size="10" class="dim" text-anchor="middle">cathode &#8722;</text><line x1="204" y1="442" x2="368" y2="442" stroke="#a8a29b" stroke-width="3"/><circle cx="368" cy="442" r="4" fill="#a8a29b"/><text x="368" y="464" font-size="12" text-anchor="end">GND</text></svg></div>
)HTML"
#endif
R"HTML(

<h2>Home Assistant integration</h2>
<p>With the <b>Shutters Dongle</b> integration installed in Home Assistant (custom_components/shutters_dongle from GitHub, or via HACS)
this dongle is found automatically once it is on your network: it shows up under Settings &rarr; Devices &amp; services as discovered,
you enter this web interface's password and every enabled channel becomes a cover. No MQTT broker needed &mdash; MQTT is off
by default (broker address 0.0.0.0). If you turn it on, leave "HA discovery" on the System page off, otherwise every shutter shows up twice.</p>

<h2>MQTT topics</h2>
<p>Topics are <code>cmd|stat|tele / &lt;device topic&gt; / shutter / &lt;channel&gt;</code>. The device topic is unique per dongle by default, so several dongles never collide. Payloads for <code>cmd</code>:
<b>UP, DOWN, STOP, SHADE, LEARN</b> (case-insensitive; OPEN and CLOSE are accepted as aliases).</p>
<pre>cmd/%T%/shutter/0 UP
cmd/%T%/shutter/4 DOWN
cmd/%T%/shutter/2 STOP
cmd/%T%/shutter/6 SHADE
cmd/%T%/shutter/12 LEARN</pre>
<p>Status: <code>stat/%T%/shutter/N</code> = 0 open, 90 shade, 100 closed. Availability: <code>tele/%T%/LWT</code> = Online / Offline.
With "HA discovery" enabled on the System page, enabled channels appear in Home Assistant automatically &mdash; the manual example
below is only needed if discovery is off.</p>
<pre>mqtt:
  cover:
    - name: "Living room"
      command_topic: "cmd/%T%/shutter/1"
      state_topic: "stat/%T%/shutter/1"
      availability_topic: "tele/%T%/LWT"
      payload_open: "UP"
      payload_close: "DOWN"
      payload_stop: "STOP"
      state_open: "0"
      state_closed: "100"
      payload_available: "Online"
      payload_not_available: "Offline"</pre>
<script>fetch('/api/config').then(r=>r.json()).then(c=>{document.body.innerHTML=document.body.innerHTML.split('%T%').join(c.topic)})</script>
)HTML";

static const char PAGE_SYSTEM[] PROGMEM = R"HTML(
)HTML"
#ifdef BOARD_WT32_ETH01
NET_STATUS
#endif
R"HTML(<form id="f">
<h2>Device name</h2>
<label>name</label><input type="text" name="device_name" placeholder="e.g. kitchen, living-room" autocapitalize="off" autocorrect="off">
<small>Letters, digits and hyphens only.</small>
)HTML"
#ifdef BOARD_WT32_ETH01
R"HTML(<small>Ethernet needs no settings. Wi-Fi below is only used while the cable is unplugged.</small>
)HTML"
#endif
R"HTML(<h2>Wi-Fi 1</h2>
<label>network name (SSID)</label><input type="text" name="ssid" id="ssid1" autocapitalize="off" autocorrect="off">
<p><button type="button" data-scan="1">Search networks</button></p><div id="nets1"></div>
<label>password</label><input type="password" name="pass" placeholder="(unchanged)">
<h2>Wi-Fi 2 (optional backup router)</h2>
<label>network name (SSID)</label><input type="text" name="ssid2" id="ssid2" autocapitalize="off" autocorrect="off">
<p><button type="button" data-scan="2">Search networks</button></p><div id="nets2"></div>
<label>password</label><input type="password" name="pass2" placeholder="(unchanged)">
<label><input type="checkbox" name="dhcp" value="1"> use DHCP</label>
)HTML"
#ifdef BOARD_WT32_ETH01
R"HTML(<small>Static address settings below apply to Ethernet and Wi-Fi 1.</small>
)HTML"
#else
R"HTML(<small>Static address settings below apply to Wi-Fi 1 only.</small>
)HTML"
#endif
R"HTML(
<label>ip address</label><input type="text" name="ip">
<label>network mask</label><input type="text" name="mask">
<label>gateway</label><input type="text" name="gw">
<h2>Home Assistant connection</h2>
<select name="link" id="link"><option value="0">Integration (found automatically, no MQTT)</option><option value="1">MQTT</option></select>
<small id="linkhint"></small>
<div id="mq">
<h2>MQTT configuration</h2>
<label>broker address</label><input type="text" name="mqtt_host">
<small>0.0.0.0 (the default) disables MQTT.</small>
<label>broker port</label><input type="number" name="mqtt_port">
<label>username (optional)</label><input type="text" name="mqtt_user">
<label>password (optional)</label><input type="password" name="mqtt_pass" placeholder="(unchanged)">
<label>client id</label><input type="text" name="client_id">
<label>device topic</label><input type="text" name="topic">
<label><input type="checkbox" name="discovery" value="1"> Home Assistant MQTT discovery</label>
</div>
<h2>Radio (CC1101)</h2>
<p style="margin:2px 0"><span id="dot" class="dot"></span><b id="rtxt">checking...</b></p>
<label>Somfy RTS frequency MHz</label><input type="text" name="freq">
<label>A-OK frequency MHz</label><input type="text" name="freq_aok">
<label>SCK / MISO / MOSI / CS / GDO0 pins</label>
<input type="text" name="pins">
<p><button type="submit">Save &amp; reboot</button> <span id="fm" class="err"></span></p>
</form>
<h2>Password</h2>
<form id="pf">
<label>current password</label><input type="password" name="old" autocomplete="current-password">
<label>new password (10-63 characters)</label><input type="password" name="pw" autocomplete="new-password">
<small>Use a random password, not words.</small>
<label>repeat password</label><input type="password" name="pw2" autocomplete="new-password">
<p><button type="submit">Change password</button> <span id="pm" class="err"></span></p>
</form>
<h2>Firmware update</h2>
<form method="POST" action="/update" enctype="multipart/form-data">
<input type="file" name="fw" accept=".bin"><button type="submit">Upload</button></form>
<script src="/auth.js"></script>
<script>
const f=document.getElementById('f');
async function radio(){
 try{const r=await(await fetch('/api/radio')).json();
  document.getElementById('dot').className='dot '+(r.ok?'ok':'bad');
  document.getElementById('rtxt').textContent=r.ok?'CC1101 connected (chip version 0x'+r.ver.toString(16).toUpperCase().padStart(2,'0')+')':'CC1101 not found - check wiring and power';
 }catch(e){document.getElementById('dot').className='dot';document.getElementById('rtxt').textContent='no link to the dongle'}
 setTimeout(radio,3000)}
radio();
document.querySelectorAll('[data-scan]').forEach(b=>b.onclick=()=>scan(b.dataset.scan,b));
async function scan(n,btn){
 const box=document.getElementById('nets'+n),inp=document.getElementById('ssid'+n);
 btn.disabled=true;btn.textContent='Searching...';box.innerHTML='';
 await fetch('/api/scan/start',{method:'POST'});
 for(let i=0;i<20;i++){
  await new Promise(r=>setTimeout(r,1000));
  const r=await(await fetch('/api/scan')).json();
  if(r.status==='done'){
   r.nets.sort((a,b)=>b.rssi-a.rssi);
   r.nets.forEach(x=>{const e=document.createElement('button');e.type='button';e.className='net';
    e.textContent=x.ssid+'  ('+x.rssi+' dBm'+(x.lock?', secured':', open')+')';
    e.onclick=()=>{inp.value=x.ssid;box.innerHTML=''};box.appendChild(e)});
   if(!r.nets.length)box.textContent='No networks found.';
   break;
  }
 }
 btn.disabled=false;btn.textContent='Search networks';
}
document.getElementById('pf').onsubmit=async e=>{e.preventDefault();
 const p=e.target,m=document.getElementById('pm'),v=k=>p.elements[k].value;
 const err=DongleAuth.check(v('pw'),v('pw2'));if(err){m.textContent=err;return}
 m.textContent='Saving...';
 try{const r=await DongleAuth.setpw(v('old'),v('pw'));
  if(r.ok){document.body.innerHTML='<main><h2>Password changed</h2><p>The dongle is restarting. Reconnect to its Wi-Fi with the new password.</p></main>'}
  else m.textContent=await r.text();
 }catch(x){m.textContent='No link to the dongle'}};
const link=document.getElementById('link');
function linkUi(){const m=link.value==='1';document.getElementById('mq').hidden=!m;
 document.getElementById('linkhint').textContent=m?'The Home Assistant integration and network announcement (mDNS) are off.':'Home Assistant finds the dongle on its own. MQTT is off.';}
link.onchange=linkUi;
fetch('/api/config').then(r=>r.json()).then(c=>{
 for(const k in c){const e=f.elements[k];if(!e)continue;if(e.type==='checkbox')e.checked=!!c[k];else e.value=c[k];}
 linkUi();
});
f.onsubmit=async e=>{e.preventDefault();
 const d=new URLSearchParams(new FormData(f)),m=document.getElementById('fm'),v=['pass','pass2','mqtt_pass'].map(k=>d.get(k)||'');
 m.textContent='';
 try{if(v.some(x=>x)){const s=await DongleAuth.sealCfg(v);for(const k in s)d.set(k,s[k])}}
 catch(x){if(x.message==='long'){m.textContent='Passwords can be at most 95 characters';return}location.href='/login.html';return}
 const r=await fetch('/api/config',{method:'POST',body:d});
 if(r.status===401){location.href='/login.html';return}
 if(!r.ok){m.textContent=await r.text();return}
 document.body.innerHTML='<main><h2>Saved. Rebooting...</h2></main>';setTimeout(()=>location.href='/',8000)};
</script>
)HTML";

static const char PAGE_SHUTTER[] PROGMEM = R"HTML(
<div class="top">
<span class="cnt">Channels: <b id="cnt">0</b> / <span id="tot">0</span></span>
</div>
<p style="margin:0 0 6px"><input type="search" id="q" placeholder="Search by name, room or channel number" aria-label="search shutters" autocapitalize="off" autocorrect="off"></p>
<p id="none" style="margin:0 0 6px;color:var(--muted)" hidden>No shutters match.</p>
<p style="margin:0 0 4px"><button id="add">+ Add channel</button><button id="addroom" class="ghost">+ Add room</button></p>
<p id="newroom" class="nm" hidden><input type="text" maxlength="32" placeholder="Room name, e.g. Living room" aria-label="new room name"><button data-a="mk">Create</button><button class="ghost" data-a="no">Cancel</button></p>
<div id="rooms"></div>
<h2 id="norh" hidden>No room</h2>
<table id="t"><thead><tr><th>channel</th><th></th></tr></thead><tbody></tbody></table>
<script>
const tb=document.querySelector('#t tbody'),roomsEl=document.getElementById('rooms');
const B=(c,t,x)=>`<button data-c=${c} ${x||''}>${t}</button>`;
const secs=ms=>ms?(ms/1000).toFixed(1)+' s':'not set';
const ready=s=>s.pe&&s.dm&&s.um;
const post=(u,b)=>fetch(u,{method:'POST',body:new URLSearchParams(b)});
let shown=0,data=[],rooms=[],active=false;
let keepMore=-1;
const openRooms=new Set(JSON.parse(localStorage.getItem('openRooms')||'[]'));
const keepOpen=()=>localStorage.setItem('openRooms',JSON.stringify([...openRooms]));
const roomName=r=>(rooms.find(x=>x.room==r)||{}).name||'';
async function cmd(ch,c){const r=await post('/api/shutter/cmd',{ch,cmd:c});if(r.ok)sync();return r.ok}
async function sync(){await new Promise(r=>setTimeout(r,300));const r=await fetch('/api/state');if(!r.ok)return;
 for(const s of (await r.json()).ch){const d=data.find(x=>x.ch==s.ch);if(d)d.state=s.state;
  const tr=document.querySelector(`tr[data-ch="${s.ch}"]`),pos=tr&&tr.querySelector('.f-pos');if(!pos||s.state<0)continue;
  pos.value=100-s.state;tr.querySelector('.pv').textContent=(100-s.state)+'% open'}
 document.querySelectorAll('.room').forEach(roomPos)}
const roomReady=r=>data.filter(s=>s.room==r&&!s.grp&&ready(s));
function roomPos(d){const rp=d.querySelector(':scope>summary .rp');if(!rp||rp.dataset.drag)return;
 const k=roomReady(+d.dataset.room).filter(s=>s.state>=0);
 const v=k.length?Math.round(k.reduce((a,s)=>a+100-s.state,0)/k.length):null;
 rp.querySelector('input').value=v??0;rp.querySelector('span').textContent=v===null?'unknown':v+'% open'}
function row(s,open){
 if(s.ch===keepMore)open=true;
 const tr=document.createElement('tr');tr.dataset.ch=s.ch;
 const ropts='<option value=0>no room</option>'+rooms.map(r=>`<option value=${r.room} ${s.room==r.room?'selected':''}>${r.name}</option>`).join('');
 tr.innerHTML=`<td class=main><div class=nm><b>${s.ch}</b><input type=text class=f-name maxlength=64 value="${s.name}" aria-label="name of channel ${s.ch}">${s.grp?'<span class=tag>room</span>':''}<span class=sv></span></div>
 <div>${B('UP','&#9650;')}${B('STOP','&#9632;')}${B('DOWN','&#9660;')}${B('SHADE','Shade')}${B('LEARN','Learn')}</div>
 ${ready(s)?`<div class=pos><input type=range class=f-pos min=0 max=100 value=${s.state<0?0:100-s.state} aria-label="position of channel ${s.ch}"><span class=pv>${s.state<0?'unknown':(100-s.state)+'% open'}</span></div>`:''}</td>
 <td><details ${open?'open':''}><summary>more</summary>
  <div class=roomsel ${rooms.length?'':'hidden'}><label>room</label><select class=f-room>${ropts}</select>
  <label class=grpl><input type=checkbox class=f-grp ${s.grp?'checked':''}> common channel of the room (shown on the room header)</label></div>
  <label>type</label><select class=f-proto><option value=0 ${s.proto?'':'selected'}>Somfy RTS</option><option value=1 ${s.proto?'selected':''}>A-OK</option></select>
  <div class=two><div><label>remote ID (hex)</label><input type=text class=f-id value="${s.id}"></div>
  <div><label>rolling code</label><input type=text class=f-code value="${s.code}"></div></div>
  <small>rolling code (Somfy) / channel address (A-OK). Leave as is unless cloning a remote or grouping A-OK channels.</small>
  <label><input type=checkbox class=f-en ${s.en?'checked':''}> enabled (show in Home Assistant)</label>
  <label><input type=checkbox class=f-pe ${s.pe?'checked':''}> position (slider in percent)</label>
  <div class=calib ${s.pe?'':'hidden'}>
   <small>Start with the shade fully open. Press Down and press Stop the moment the shade reaches its lower limit, then do the same with Up. Stop only saves the time and sends nothing to the motor.</small>
   <div><span>down</span><b class="c-dm ${s.dm?'ed':''}" data-d=down ${s.dm?'title="click to edit"':''}>${secs(s.dm)}</b><button class=ghost data-k=down>&#9660; Down</button></div>
   <div><span>up</span><b class="c-um ${s.um?'ed':''}" data-d=up ${s.um?'title="click to edit"':''}>${secs(s.um)}</b><button class=ghost data-k=up>&#9650; Up</button></div>
   <div class=c-run ${s.cal?'':'hidden'}><span>timing</span><b class=c-t>${s.cal?'...':'0.0 s'}</b><button data-k=done>&#9632; Stop</button><button class=ghost data-k=cancel>Cancel</button></div>
   <small class="c-err err"></small>
  </div>
  <div class=pairsel><small>A-OK pairing command (UP is the official one; PROGRAM for some motors)</small>
  <select class=f-pair><option value=0 ${s.pair?'':'selected'}>UP</option><option value=1 ${s.pair?'selected':''}>PROGRAM</option></select></div>
  <p><button class="danger" data-c=DEL>Delete motor</button></p>
  <div class=conf hidden><b>Delete channel ${s.ch}?</b>
   <small>"Delete and unpair" makes the dongle do what a remote does to remove itself from the motor (channel removed from every motor on it, limits are kept). Takes a few seconds.</small>
   <p><button class="danger" data-c=UNPAIR>Delete and unpair from motor</button>
   <button class="ghost" data-c=DELONLY>Delete from dongle only</button>
   <button class="ghost" data-c=CANCEL>Cancel</button></p></div>
 </details></td>`;
 const q=c=>tr.querySelector('.f-'+c);
 const name=q('name'),id=q('id'),code=q('code'),en=q('en'),proto=q('proto'),pair=q('pair'),room=q('room'),grp=q('grp');
 const sv=tr.querySelector('.sv');
 let codeEdited=false;code.addEventListener('input',()=>{codeEdited=true});
 const grpUi=()=>{tr.querySelector('.grpl').style.display=room.value==='0'?'none':''};grpUi();
 const save=async()=>{const b={ch:s.ch,en:en.checked?1:0,name:name.value,proto:proto.value,pair:pair.value,id:id.value,room:room.value,grp:grp.checked&&room.value!=='0'?1:0};
  if(codeEdited){b.code=code.value;codeEdited=false}
  await post('/api/shutter/save',b);
  sv.textContent='saved';setTimeout(()=>sv.textContent='',1500);};
 [name,id,en,code,proto,pair].forEach(e=>e.onchange=save);
 room.onchange=async()=>{grpUi();if(room.value!=='0')openRooms.add(+room.value),keepOpen();keepMore=s.ch;await save();load()};
 grp.onchange=async()=>{keepMore=s.ch;await save();load()};
 en.addEventListener('change',()=>{s.en=en.checked;count()});
 name.addEventListener('change',()=>{s.name=name.value;count();filt()});
 const upd=()=>{const so=proto.value==='0';
  tr.querySelectorAll('[data-c=SHADE]').forEach(b=>b.style.display=so?'':'none');
  tr.querySelector('.pairsel').style.display=so?'none':'';};
 proto.addEventListener('change',upd);upd();
 const pe=q('pe'),pos=q('pos'),cb=tr.querySelector('.calib'),run=tr.querySelector('.c-run'),ct=tr.querySelector('.c-t'),cerr=tr.querySelector('.c-err');
 pe.onchange=async()=>{keepMore=s.ch;await post('/api/shutter/pos',{ch:s.ch,on:pe.checked?1:0});load()};
 if(pos){const pv=tr.querySelector('.pv');pos.oninput=()=>{pv.textContent=pos.value+'% open'};
  pos.onchange=async()=>{if((await post('/api/shutter/cmd',{ch:s.ch,cmd:'POS',pos:100-pos.value})).ok)sync()}}
 let timer=0,t0=0;
 const stopTimer=()=>{clearInterval(timer);timer=0;run.hidden=true};
 cb.querySelectorAll('button[data-k]').forEach(b=>b.onclick=async()=>{const k=b.dataset.k;cerr.textContent='';
  const r=await post('/api/shutter/calib',{ch:s.ch,step:k});
  if(!r.ok){cerr.textContent=await r.text();if(k==='done')stopTimer();return}
  if(k==='down'||k==='up'){run.dataset.k=k;t0=performance.now();run.hidden=false;clearInterval(timer);
   timer=setInterval(()=>{ct.textContent=((performance.now()-t0)/1000).toFixed(1)+' s'},100);return}
  stopTimer();
  if(k==='done'){keepMore=s.ch;load()}});
 cb.querySelectorAll('b[data-d]').forEach(t=>t.onclick=()=>{const k=t.dataset.d==='down'?'dm':'um';
  if(!s[k]||t.querySelector('input'))return;cerr.textContent='';
  const i=document.createElement('input');i.type='number';i.step='0.1';i.min='1';i.max='300';i.value=(s[k]/1000).toFixed(1);
  t.textContent='';t.appendChild(i);i.focus();i.select();
  let busy=false;const close=()=>{t.textContent=secs(s[k])};
  const commit=async()=>{if(busy)return;busy=true;const v=+i.value;
   if(!i.value||!(v>=1&&v<=300)){cerr.textContent='travel time must be between 1 and 300 seconds';close();return}
   const ms=Math.round(v*10)*100;
   if(ms===s[k]){close();return}
   const r=await post('/api/shutter/calib',{ch:s.ch,step:'set',dir:t.dataset.d,ms});
   if(r.ok)s[k]=ms;else cerr.textContent=await r.text();
   close()};
  i.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();commit()}else if(e.key==='Escape'){busy=true;close()}};
  i.onblur=commit});
 const conf=tr.querySelector('.conf');
 tr.querySelectorAll('button[data-c]').forEach(b=>b.onclick=async()=>{
  const c=b.dataset.c;
  if(c==='DEL'){conf.hidden=false;return}
  if(c==='CANCEL'){conf.hidden=true;return}
  if(c==='DELONLY'){await post('/api/shutter/delete',{ch:s.ch});load();return}
  if(c==='UNPAIR'){conf.hidden=true;await post('/api/shutter/unpair',{ch:s.ch});tick();return}
  const ok=await cmd(s.ch,c);
  if(ok&&proto.value==='0')code.value=(+code.value||0)+1;
  if(c==='LEARN')flash(b,'PROG sent',3000);
 });
 return tr;
}
function roomBox(r){
 const members=data.filter(s=>s.room==r.room&&used(s));
 const g=members.find(s=>s.grp);
 const d=document.createElement('details');d.className='room';d.dataset.room=r.room;d.open=openRooms.has(r.room);
 d.innerHTML=`<summary><span class=rs><span class=rn>${r.name}</span> <span class=rc>${members.length}</span>
  ${g?`<span class=rb>${B('UP','&#9650;')}${B('STOP','&#9632;')}${B('DOWN','&#9660;')}</span>`:'<small class=rh>no common channel yet</small>'}</span>
  ${roomReady(r.room).length?`<div class="pos rp"><input type=range min=0 max=100 aria-label="position of room ${r.name}"><span></span></div>`:''}</summary>
  <div class=nm><input type=text maxlength=32 value="${r.name}" aria-label="room name"><span class=sv></span></div>
  <details class=rmore><summary>more</summary>
   <p class=rdel><button class=danger data-a=del>Delete room</button></p>
   <div class=conf hidden><b>Delete room ${r.name}?</b>
    <small>Its shutters stay: they move to "No room" and lose the room name in front of theirs.</small>
    <p><button class=danger data-a=yes>Yes, delete</button><button class=ghost data-a=no>Cancel</button></p></div>
  </details>
  <table><tbody></tbody></table>`;
 const body=d.querySelector('tbody');
 if(g)body.appendChild(row(g,false));
 members.filter(s=>!s.grp).forEach(s=>body.appendChild(row(s,false)));
 d.addEventListener('toggle',()=>{if(q.value.trim())return;d.open?openRooms.add(r.room):openRooms.delete(r.room);keepOpen()});
 d.querySelectorAll('summary button').forEach(b=>b.onclick=async e=>{e.preventDefault();e.stopPropagation();
  if(await cmd(g.ch,b.dataset.c))flash(b,b.innerHTML,600)});
 const rp=d.querySelector(':scope>summary .rp');
 if(rp){const ri=rp.querySelector('input'),rv=rp.querySelector('span');roomPos(d);
  rp.onclick=e=>{e.preventDefault();e.stopPropagation()};
  rp.onkeyup=e=>{if(e.key===' ')e.preventDefault()};
  ri.oninput=()=>{rp.dataset.drag=1;rv.textContent=ri.value+'% open'};
  ri.onchange=async()=>{const r2=await post('/api/room/pos',{room:r.room,pos:100-ri.value});delete rp.dataset.drag;
   if(r2.ok){roomReady(r.room).forEach(s=>s.state=100-ri.value);sync()}else{rv.textContent=await r2.text();setTimeout(()=>roomPos(d),2000)}}}
 const inp=d.querySelector(':scope>.nm input'),sv=d.querySelector(':scope>.nm .sv'),ask=d.querySelector(':scope>.rmore .conf');
 inp.onchange=async()=>{if(!inp.value.trim()){inp.value=r.name;return}
  const res=await post('/api/room/save',{room:r.room,name:inp.value});
  if(res.ok){sv.textContent='saved';setTimeout(load,800)}};
 d.querySelectorAll('[data-a]').forEach(b=>b.onclick=async()=>{const a=b.dataset.a;
  const first=d.querySelector(':scope>.rmore .rdel');
  if(a==='del'){ask.hidden=false;first.hidden=true}
  else if(a==='no'){ask.hidden=true;first.hidden=false}
  else if(a==='yes'){openRooms.delete(r.room);keepOpen();await post('/api/room/delete',{room:r.room});load()}});
 return d;
}
function flash(b,t,ms){const o=b.innerHTML;b.classList.add('blink');b.innerHTML=t;setTimeout(()=>{b.classList.remove('blink');b.innerHTML=o},ms)}
const used=s=>s.en||s.room||s.pe||s.dm||s.um||s.code!=1||s.state!=-1||s.name!==`Shutter ${s.ch}`;
function count(){document.getElementById('cnt').textContent=data.filter(used).length;document.getElementById('tot').textContent=data.length}
function render(){count();roomsEl.innerHTML='';rooms.forEach(r=>roomsEl.appendChild(roomBox(r)));
 tb.innerHTML='';data.forEach(s=>{if(!s.room&&(used(s)||s.ch<shown))tb.appendChild(row(s,!used(s)))});
 filt()}
const q=document.getElementById('q');
function filt(){const v=q.value.trim().toLowerCase();let n=0;
 const hit=s=>!v||String(s.ch)===v||s.name.toLowerCase().includes(v)||roomName(s.room).toLowerCase().includes(v);
 document.querySelectorAll('tr[data-ch]').forEach(tr=>{const s=data.find(x=>x.ch==tr.dataset.ch);
  const ok=hit(s);tr.style.display=ok?'':'none';if(ok)n++});
 roomsEl.querySelectorAll('details.room').forEach(d=>{const m=d.querySelectorAll('tr[data-ch]:not([style*="none"])').length;
  const nameHit=v&&roomName(d.dataset.room).toLowerCase().includes(v);
  d.style.display=!v||m||nameHit?'':'none';d.open=v?(m>0||nameHit):openRooms.has(+d.dataset.room)});
 const loose=[...tb.querySelectorAll('tr')].some(tr=>tr.style.display!=='none');
 document.getElementById('norh').hidden=!rooms.length||!loose;document.getElementById('t').hidden=!loose&&rooms.length>0;
 document.getElementById('none').hidden=!v||n>0}
q.addEventListener('input',filt);
async function load(){const [a,r]=await Promise.all([fetch('/api/shutters').then(x=>x.json()),fetch('/api/rooms').then(x=>x.json())]);
 data=a;rooms=r;render();tick()}
document.getElementById('add').onclick=()=>{const n=data.find(s=>!used(s)&&s.ch>=shown);if(n){shown=n.ch+1;q.value='';render()}};
const nr=document.getElementById('newroom'),nri=nr.querySelector('input');
document.getElementById('addroom').onclick=()=>{nr.hidden=false;nri.focus()};
nr.querySelectorAll('button').forEach(b=>b.onclick=async()=>{
 if(b.dataset.a==='mk'&&nri.value.trim()){const r=await post('/api/room/save',{room:0,name:nri.value});
  if(!r.ok){alert(await r.text());return}
  openRooms.add((await r.json()).room);keepOpen();load()}
 nri.value='';nr.hidden=true});
async function tick(){
 const r=await(await fetch('/api/seq')).json();
 document.querySelectorAll('button.danger[data-c=DEL]').forEach(b=>{if(b.dataset.t){b.classList.remove('blink');b.textContent=b.dataset.t;delete b.dataset.t}});
 if(r.active){
  active=true;
  const b=document.querySelector(`tr[data-ch="${r.ch}"] button.danger[data-c=DEL]`);
  if(b){b.dataset.t='Delete motor';b.classList.add('blink');b.textContent='Unpairing... '+r.left}
  setTimeout(tick,700);
 }else if(active){active=false;load()}
}
load();
</script>
)HTML";

static const char PAGE_LOG[] PROGMEM = R"HTML(
<pre id="l" style="margin:0;height:calc(100vh - 64px);height:calc(100dvh - 64px);overflow:auto"></pre>
<script>
const l=document.getElementById('l');
function u(){fetch('/api/log').then(r=>r.text()).then(t=>{
 const end=l.scrollTop+l.clientHeight>=l.scrollHeight-8;
 l.textContent=t;if(end)l.scrollTop=l.scrollHeight})}
u();setInterval(u,2000);
</script>
)HTML";

static const char PAGE_LOGIN[] PROGMEM = R"HTML(
<style>nav{display:none}</style>
<h2>Shutters dongle</h2>
<form id="f">
<label>Password</label><input type="password" name="password" autofocus autocomplete="current-password">
<p><button type="submit">Enter</button> <span id="m" class="err"></span></p>
</form>
<script src="/auth.js"></script>
<script>
document.getElementById('f').onsubmit=async e=>{e.preventDefault();
 const m=document.getElementById('m'),b=e.target.querySelector('button');b.disabled=true;m.textContent='';
 try{const r=await DongleAuth.login(e.target.password.value);
  if(r.ok){location.href='/';return}
  m.textContent=r.status===429?'Too many attempts, wait a moment':r.status===400?'Took too long, try again':'Wrong password';
 }catch(x){m.textContent='No link to the dongle'}
 b.disabled=false};
</script>
)HTML";

static const char PAGE_SETPW[] PROGMEM = R"HTML(
<style>nav{display:none}</style>
<h2>Set a password</h2>
<p>This is the first start. Choose a password (10 or more characters) within 20 minutes after the dongle was powered on. It protects the dongle's own Wi-Fi
access point <b>ShuttersDongle-XXXXXX</b> and this web interface. The dongle will restart afterwards and the access point
will use the new password, so reconnect your phone with it (you may need to "forget" the old network entry first).</p>
<form id="f">
<label>current password</label><input type="password" name="old" autocomplete="current-password">
<label>new password</label><input type="password" name="pw" autocomplete="new-password">
<small>Use a random password, not words.</small>
<label>repeat password</label><input type="password" name="pw2" autocomplete="new-password">
<p><button type="submit">Save password</button> <span id="m" class="err"></span></p>
</form>
<script src="/auth.js"></script>
<script>
document.getElementById('f').onsubmit=async e=>{e.preventDefault();
 const f=e.target,m=document.getElementById('m'),v=k=>f.elements[k].value;
 const err=DongleAuth.check(v('pw'),v('pw2'));if(err){m.textContent=err;return}
 m.textContent='Saving...';
 try{const r=await DongleAuth.setpw(v('old'),v('pw'));
  if(r.ok)document.body.innerHTML=location.hostname==='192.168.4.1'?'<main><h2>Saved</h2><p>The dongle is restarting. Reconnect to <b>ShuttersDongle-XXXXXX</b> with your new password, then open http://192.168.4.1/</p></main>':'<main><h2>Saved</h2><p>The dongle is restarting. Open this page again in a few seconds and log in with your new password.</p></main>';
  else m.textContent=await r.text();
 }catch(x){m.textContent='No link to the dongle'}};
</script>
)HTML";
