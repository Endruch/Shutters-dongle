#pragma once
#include <Arduino.h>
#include <mbedtls/md.h>

#define FW_SIG_MAGIC "SDFWSIG1"
#define FW_SIG_LEN 64
#define FW_TRAILER_LEN (FW_SIG_LEN + 8)

class FwVerifier {
 public:
  void begin();
  void feed(const uint8_t *data, size_t len);
  bool finish();
  void reset();

 private:
  mbedtls_md_context_t md_;
  uint8_t tail_[FW_TRAILER_LEN];
  size_t tailLen_ = 0;
  bool active_ = false;
};
