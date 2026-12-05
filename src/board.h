#pragma once
// Per-board settings. The build picks the board: env:esp32 (default) or env:wt32-eth01 (-DBOARD_WT32_ETH01).
// DEF_* are the CC1101 pins on a fresh dongle; they can be changed on the System page.

#ifdef BOARD_WT32_ETH01
// WT32-ETH01: LAN8720 at PHY address 1, MDC 23, MDIO 18, oscillator enabled by GPIO16,
// 50 MHz clock into GPIO0. RMII also takes 19, 21, 22, 25, 26, 27. No user LED, and GPIO0
// is the Ethernet clock, so there is no status LED and no BOOT-button reset.
#define BOARD_MODEL "WT32-ETH01+CC1101"
#define BOARD_ID "wt32-eth01"
#define BOARD_FILE "ethernet"  // release files: shutters-dongle-<YYMMNN>-wt32-ethernet[-full].bin
#define ETH_ADDR 1
#define ETH_POWER_PIN 16
#define ETH_MDC_PIN 23
#define ETH_MDIO_PIN 18
#define DEF_SCK 14
#define DEF_MISO 35
#define DEF_MOSI 32
#define DEF_CS 33
#define DEF_GDO0 4
#define HAS_LED 0
#else
#define BOARD_MODEL "ESP32+CC1101"
#define BOARD_ID "esp32"
#define BOARD_FILE "wifi"  // release files: shutters-dongle-<YYMMNN>-esp32-wifi[-full].bin
#define DEF_SCK 18
#define DEF_MISO 19
#define DEF_MOSI 23
#define DEF_CS 5
#define DEF_GDO0 4
#define HAS_LED 1
#endif
