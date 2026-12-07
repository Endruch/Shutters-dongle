# Shutters Dongle

<a href="https://buymeacoffee.com/migli"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me A Coffee" width="150"></a>

## What it does

Shutters Dongle is an ESP32 + CC1101 bridge that brings Somfy RTS and A-OK motorized shades, blinds and awnings into Home Assistant by radio — no cloud, no gateway subscription, no vendor app. Designed for one-way RF motors.

The dongle imitates a remote control. Every motor it's paired with sees it as one more remote next to the original, so physical remotes and wall switches keep working exactly as before — nothing is taken over or disabled.

With 128 channels on board, one or two dongles cover most homes.

- **128 channels** on one dongle. Each channel is an independent virtual remote that drives one motor or a whole group of motors, and channels can be grouped into rooms.
- **Two protocols**, freely mixed on the same dongle: **Somfy RTS** (433.42 MHz) and **A-OK** (433.92 MHz).
- **Range.** Depends on the CC1101 module, its antenna and the building. Indoors, typically 20–30 m through several walls and floors.
- **Low cost.** An ESP32 board and a CC1101 module are a fraction of the price of a single vendor hub, and a vendor hub usually handles far fewer channels.
- **Local only.** Setup and day-to-day control happen in the dongle's own web interface: no companion app, no account, nothing that depends on a vendor's servers staying online.

It comes in two versions with the same features, differing only in how they connect to your network:

- **[Wi-Fi](hardware/esp32/README.md)**
- **[Ethernet](hardware/wt32-eth01/README.md)**

The radio link is one-way: the dongle knows what it last sent, not the motor's real position. If someone drives a shade with the original remote, Home Assistant won't notice until the next command.

![Shutters Dongle](docs/images/banner.png)

## Getting started

### 1. Flash the dongle

Download the firmware from the [latest release](https://github.com/Endruch/Shutters-dongle/releases/latest).

| File | Used for |
|---|---|
| `shutters-dongle-<version>-esp32-wifi-full.bin`<br>`shutters-dongle-<version>-wt32-ethernet-full.bin` | the first flash over USB, written to address `0x0` |

```
esptool.py --chip esp32 write_flash 0x0 shutters-dongle-<version>-esp32-wifi-full.bin
```

The WT32-ETH01 has no USB port and needs a USB-UART adapter and a jumper on IO0 — see [Ethernet version](hardware/wt32-eth01/README.md#first-flash).

### 2. Log in

1. A freshly flashed dongle opens its own Wi-Fi access point **`ShuttersDongle-XXXXXX`**. Its password is **`shutters`**.
2. Connect to it and open **http://192.168.4.1**.
3. On the first visit replace `shutters` with your own password. The same password opens the web interface, logs in Home Assistant and protects the access point. The dongle restarts.
4. On the **System** page enter your Wi-Fi network (a second one can be added as a backup router; the stronger one is used). The Ethernet version needs no settings once the cable is plugged in.

After it joins your network the access point turns off, and the web interface is at the address your router gave it. If the network is lost, the access point comes back. Under **Device name** on the System page the `ShuttersDongle-XXXXXX` name can be replaced with your own, e.g. `shutter-kitchen`, so several dongles can run side by side.

### 3. Install the Home Assistant integration

[![Open your Home Assistant instance and open this repository in HACS.](https://my.home-assistant.io/badges/hacs_repository.svg)](https://my.home-assistant.io/redirect/hacs_repository/?owner=Endruch&repository=Shutters-dongle&category=integration)

The button above opens the repository in HACS directly. To add it by hand:

1. In HACS open the **⋮** menu in the top-right corner → **Custom repositories**.
2. Repository: `https://github.com/Endruch/Shutters-dongle`, type: **Integration** → **Add**.
3. Find **Shutters Dongle** in HACS → **Download**, then restart Home Assistant.
4. **Settings → Devices & services → Discovered** → **Add**, enter the dongle's password.

Every enabled channel becomes a cover in Home Assistant.

## Pairing a remote

A channel on the dongle is paired with a motor the same way a new physical remote would be: the original remote or a button on the motor opens its programming mode, then the dongle's channel sends its own programming command. The **Learn** button next to every channel on the **Shutter** page sends it.

First press **+ Add channel** on the Shutter page, give the channel a name and, under **more**, set its type to **Somfy RTS** or **A-OK**.

### Somfy RTS

1. On the original remote, select the motor (or its channel on a multi-channel remote).
2. Press and hold its **PROG** button on the back until the motor jogs up and down once.
3. Within two minutes press **Learn** on the dongle's channel. The motor jogs again — the channel is paired.

**Shade** sends the Somfy **My** command: the motor goes to its favourite position, set the usual way with the original remote.

### A-OK

1. Put the motor into programming mode in one of two ways:
   - press the **PROG** button on the motor head for about 1 second, or
   - on the original remote, select the motor's channel and hold **STOP** for about 5 seconds.

   The motor jogs once.
2. Within 10 seconds press **Learn** on the dongle's channel. The motor jogs once more — the channel is paired.

## Security

The access point and the web interface are available for 20 minutes after power-up. They can be re-enabled by power-cycling the dongle or from Home Assistant.

A TLS server is too resource-intensive to run reliably on the ESP32 alongside the network and radio stack, so the web interface is served over HTTP. Credentials and traffic are protected by application-layer encryption.
