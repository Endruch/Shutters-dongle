# WT32-ETH01 + CC1101 (Ethernet)

## Parts

- Wireless-Tag WT32-ETH01 (ESP32 + LAN8720A Ethernet)
- CC1101 433 MHz module — EBYTE E07-M1101D-SMA — with antenna
- 3.3 V USB-UART adapter for the first flash
- 5 V power supply


![WT32-ETH01 + CC1101 wiring and flashing](wiring.png)

## First flash

The board has no USB port:

1. USB-UART TX → **RXD0 / IO3**, RX → **TXD0 / IO1**, GND → GND. Adapter VCC not connected; 5 V from the supply to the **5V** pin. (RXD2/TXD2 are IO5/IO17 — not for flashing.)
2. **IO0 → GND**, then power on.
3. `esptool.py --chip esp32 write_flash 0x0 shutters-dongle-<version>-wt32-ethernet-full.bin`
4. Remove the IO0 jumper and power-cycle.

## Network

Ethernet is the main link (DHCP or the static address from the System page); Wi-Fi stays off while the cable has an address. Without a cable it joins the Wi-Fi networks from the System page; with neither, it opens its own access point. There is no BOOT reset on this board (IO0 is the Ethernet clock): forgot the password — erase the flash and flash again.

## Adapter PCB

[`adapter/`](adapter/) — a KiCad board that stacks the CC1101 on top of the WT32-ETH01 with the pins above. **Not tested on a prototype yet.**
