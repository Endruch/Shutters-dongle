#pragma once

#ifdef BOARD_WT32_ETH01
#define BOARD_MODEL "WT32-ETH01+CC1101"
#define BOARD_ID "wt32-eth01"
#define BOARD_FILE "ethernet"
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
#define BOARD_FILE "wifi"
#define DEF_SCK 18
#define DEF_MISO 19
#define DEF_MOSI 23
#define DEF_CS 5
#define DEF_GDO0 4
#define HAS_LED 1
#endif
