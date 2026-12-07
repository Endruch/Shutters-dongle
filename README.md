<p align="center">
  <img src="docs/images/logo.png" alt="Shutters Dongle for Home Assistant" width="420">
</p>

## What it does

Shutters Dongle is an ESP32 + CC1101 radio bridge for Somfy RTS and A-OK motorized shades, blinds and awnings with one-way RF control. Built primarily for Home Assistant, it also works with other MQTT-compatible platforms through an MQTT broker — no cloud, vendor hub or subscription required.

The dongle acts as an additional remote control, so your existing remotes and wall switches keep working as usual.

- **128 channels.** Each channel acts as an independent virtual remote for one motor or a group of motors. Channels can also be organized into rooms.
- **Two protocols.** Somfy RTS (433.42 MHz) and A-OK (433.92 MHz), freely mixed on the same dongle.
- **Position control.** Set shades to your preferred opening level, even with one-way RF motors.
- **Range.** Typically 20–30 m indoors, depending on the CC1101 module, antenna and building layout. One or two dongles cover most homes.
- **Low-cost hardware.** Built from readily available ESP32 boards and CC1101 radio modules.
- **Fully local.** Configure the dongle through its built-in web interface and control your shades through Home Assistant or MQTT. No vendor app, cloud account or external servers required.

Two hardware versions offer the same features with different network connections:

- **[Wi-Fi](hardware/esp32/README.md)**
- **[Ethernet](hardware/wt32-eth01/README.md)**

**Position tracking:** The radio link is one-way, so the dongle maintains an estimated position rather than receiving position feedback from the motor. Changes made with an original remote or wall switch are not detected and may cause the estimated position to differ from the actual position.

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

## MQTT

MQTT is an alternative to the native Home Assistant integration and allows the dongle to work with other MQTT-compatible platforms.

To enable it, open the dongle's **System** page:

1. Switch the connection mode from **Integration** to **MQTT**.
2. Enter your broker address, port and credentials if required.
3. For automatic setup in Home Assistant, enable **Home Assistant MQTT discovery** and connect Home Assistant's MQTT integration to the same broker. Enabled channels will appear automatically. For other platforms, use compatible discovery or configure the topics below manually.
4. Save the settings and reboot the dongle.

**The two connection modes are mutually exclusive.** MQTT mode disables the native Shutters Dongle integration connection and its network discovery. Switching back to **Integration** disables MQTT.

### Topics and commands

Replace `<device topic>` with the topic configured on the System page and `<N>` with the channel number, starting at `0`.

| Purpose | Topic | Payload |
|---|---|---|
| Control | `cmd/<device topic>/shutter/<N>` | `UP`, `DOWN`, `STOP`, `SHADE` |
| Set position | `cmd/<device topic>/shutter/<N>` | A number from `0` to `100` |
| Position updates | `stat/<device topic>/shutter/<N>` | `0` = fully open, `100` = fully closed |
| Availability | `tele/<device topic>/LWT` | `Online` or `Offline` |

Position commands require position control to be enabled and calibrated for that channel. Reported positions are estimates, since the motors do not provide position feedback.

## Pairing with motors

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

## Position calibration

To enable percentage-based position control, calibrate each channel in the dongle's web interface:

1. On the **Shutter** page, expand **more** for the channel and enable **position (slider in percent)**.
2. Fully open the shade.
3. In the calibration section, press **Down**, then press **Stop** as soon as the shade reaches its fully closed position.
4. Press **Up**, then press **Stop** as soon as the shade reaches its fully open position.

The calibration **Stop** button only records the travel time; it does not stop the motor. The motor's opening and closing limits must already be configured.

Both travel times are saved automatically. Once both are recorded, the position slider becomes available. Position is estimated from travel time, since the motor provides no position feedback.

## Security

Security has been a priority throughout development. The firmware and Home Assistant integration include multiple layers of protection and have undergone code review and practical security testing. These measures reduce risk, but do not guarantee complete security.

Shutters Dongle is intended for local network use. Do not expose it directly to the internet or forward ports to it. Use a strong, unique password.

For better protection, keep IoT devices on a separate network or VLAN, isolated from your main devices. Allow only the connections needed for Home Assistant and device management.


## Support the project

If you find Shutters Dongle useful, consider buying me a coffee ☕
Your support helps me keep improving the firmware and Home Assistant integration.

<a href="https://buymeacoffee.com/endruch"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me A Coffee" width="150"></a>