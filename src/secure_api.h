#pragma once
#include <Arduino.h>

#define API_PROTO 2

struct ApiSession {
  String token;
  uint32_t at = 0;
  uint8_t enc[32];
  String mac;
  uint64_t last = 0;
  uint32_t window = 0;

  bool fresh(uint64_t seq) const;
  void mark(uint64_t seq);
  void clear();
};

void apiCrypt(const uint8_t key[32], char dir, uint64_t seq, uint8_t *buf, size_t len);
