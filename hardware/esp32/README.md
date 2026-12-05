# ESP32 + CC1101 (Wi-Fi)

## Parts

- ESP32-WROOM-32U dev board, 38-pin, with an external antenna
- CC1101 433 MHz module — EBYTE E07-M1101D-SMA — with antenna
- LED + 330 Ω resistor (status light)
- panel-mount 5 V DC jack
- optional 3D-printed enclosure — [`case/`](case/)

## Wiring

| ESP32 | CC1101 |
|---|---|
| 3V3 | VCC |
| GND | GND |
| GPIO4 | GDO0 |
| GPIO5 | CSN |
| GPIO18 | SCK |
| GPIO23 | MOSI (SI) |
| GPIO19 | MISO (SO) |
| — | GDO2 (not connected) |

Status LED: GPIO2 → 330 Ω → LED → GND, lit while the dongle's own access point is on. Pins can be changed on the System page.

![ESP32 + CC1101 wiring](wiring.png)

## First flash

Connect the board by USB:

```
esptool.py --chip esp32 write_flash 0x0 shutters-dongle-<version>-esp32-wifi-full.bin
```

Holding **BOOT** for 10 s while running resets Wi-Fi and the password (channels and MQTT settings are kept).

## Adapter PCB

[`adapter/`](adapter/) — a KiCad board that stacks the CC1101 on top of the ESP32 with the pins above. **Not tested on a prototype yet.**
