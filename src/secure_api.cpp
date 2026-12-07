#include "secure_api.h"

#include <mbedtls/aes.h>

bool ApiSession::fresh(uint64_t seq) const {
  if (!seq) return false;
  if (seq > last) return true;
  uint64_t back = last - seq;
  return back < 32 && !((window >> back) & 1);
}

void ApiSession::mark(uint64_t seq) {
  if (seq > last) {
    uint64_t shift = seq - last;
    window = shift >= 32 ? 0 : window << shift;
    window |= 1;
    last = seq;
  } else {
    window |= 1UL << (last - seq);
  }
}

void ApiSession::clear() {
  token = "";
  mac = "";
  at = 0;
  last = 0;
  window = 0;
  memset(enc, 0, sizeof(enc));
}

void apiCrypt(const uint8_t key[32], char dir, uint64_t seq, uint8_t *buf, size_t len) {
  uint8_t iv[16] = {0}, stream[16];
  iv[0] = (uint8_t)dir;
  for (int i = 0; i < 8; i++) iv[1 + i] = (uint8_t)(seq >> (56 - 8 * i));
  size_t off = 0;
  mbedtls_aes_context aes;
  mbedtls_aes_init(&aes);
  mbedtls_aes_setkey_enc(&aes, key, 256);
  mbedtls_aes_crypt_ctr(&aes, len, &off, iv, stream, buf, buf);
  mbedtls_aes_free(&aes);
}
