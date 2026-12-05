# Shutters Dongle

<a href="https://buymeacoffee.com/migli"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me A Coffee" width="150"></a>

An ESP32 + CC1101 bridge that puts motorized shades and blinds on MQTT and Home Assistant by radio — no cloud, no gateway subscription, no vendor app.

## What it does

The dongle imitates a remote control. Every motor it's paired with sees it as one more remote sitting next to the original — physical remotes keep working exactly as before, nothing is taken over or disabled.

It comes in two versions with the same features, differing only in how they connect to your network:

- **[Wi-Fi](hardware/esp32/README.md)** — ESP32 + CC1101
- **[Ethernet](hardware/wt32-eth01/README.md)** — WT32-ETH01 + CC1101, with Wi-Fi as a fallback

Up to **128 channels**, each an independent virtual remote that can drive one motor or a whole group of motors. Two protocols, freely mixed on the same dongle:

- **Somfy RTS** — 433.42 MHz
- **A-OK** — 433.92 MHz

Setup and day-to-day control both happen through the dongle's own web interface: no companion app, no account, nothing that depends on a vendor's servers staying online. Once it's on the network, Home Assistant discovers it automatically.

The radio link is one-way: the dongle knows what it last sent, not the motor's real position. If someone drives a shade with the original remote, Home Assistant won't notice until the next command.

## Home Assistant

1. HACS → **Add from link** → `https://github.com/Endruch/Shutters-dongle` → **Add**.
2. **Install**, then restart Home Assistant.
3. **Settings → Devices & services → Discovered** → **Add**, enter the dongle's web password.

## First flash and updates

- `…-full.bin` — the first flash over USB, written to address `0x0`.
- `….bin` — updates: Home Assistant offers them by itself (it picks the file for your board), or upload under System → Firmware update. The dongle refuses a file built for the other board.

From source: `pio run -e esp32 -t upload` or `pio run -e wt32-eth01 -t upload`; over the network add `-ota` to the environment name.

## Access and configuration

A freshly flashed dongle with no network opens its own Wi-Fi access point `ShuttersDongle-XXXXXX` with the password `shutters`, which you're forced to replace on first connection. Two Wi-Fi networks can be configured; it joins the stronger one and re-opens its access point if the network is lost. The name can be replaced with your own (e.g. `shutter-kitchen`) on the System page, so several dongles can run side by side.



## MQTT

Topics follow `cmd|stat|tele/<device topic>/shutter/<channel>`. The device topic is unique per dongle by default (or follows the device name once one is set), so multiple dongles never collide on the same broker.

Commands, sent as the payload of `cmd/.../shutter/<n>`: `UP`, `DOWN`, `STOP`, `SHADE`, `LEARN` (case-insensitive; `OPEN`/`CLOSE` accepted as aliases for `UP`/`DOWN`). `SHADE` — go to the favourite position — exists only for Somfy.

Off by default; enter a broker address on the System page to turn it on. Don't combine *Home Assistant MQTT discovery* with the integration, or every shutter shows up twice.
