#include "crypto_util.h"

#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>

bool safeEq(const String &a, const String &b) {
  uint8_t diff = a.length() != b.length();
  for (size_t i = 0; i < a.length() && i < b.length(); i++) diff |= a[i] ^ b[i];
  return diff == 0;
}

String toHex(const uint8_t *b, size_t n) {
  static const char digits[] = "0123456789abcdef";
  String o;
  o.reserve(n * 2);
  for (size_t i = 0; i < n; i++) {
    o += digits[b[i] >> 4];
    o += digits[b[i] & 15];
  }
  return o;
}

static int hexDigit(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  return -1;
}

bool fromHex(const String &hex, uint8_t *out, size_t len) {
  if (hex.length() != len * 2) return false;
  for (size_t i = 0; i < len; i++) {
    int hi = hexDigit(hex[i * 2]), lo = hexDigit(hex[i * 2 + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (hi << 4) | lo;
  }
  return true;
}

String randomHex(uint8_t bytes) {
  uint8_t b[32];
  if (bytes > sizeof(b)) bytes = sizeof(b);
  esp_fill_random(b, bytes);
  return toHex(b, bytes);
}

static void hmacParts(const String &key, const uint8_t *a, size_t alen, const uint8_t *b, size_t blen, uint8_t out[32]) {
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  mbedtls_md_hmac_starts(&ctx, (const uint8_t *)key.c_str(), key.length());
  mbedtls_md_hmac_update(&ctx, a, alen);
  if (blen) mbedtls_md_hmac_update(&ctx, b, blen);
  mbedtls_md_hmac_finish(&ctx, out);
  mbedtls_md_free(&ctx);
}

void hmacRaw(const String &key, const String &msg, uint8_t out[32]) {
  hmacParts(key, (const uint8_t *)msg.c_str(), msg.length(), nullptr, 0, out);
}

String hmacHex(const String &key, const String &msg) {
  uint8_t out[32];
  hmacRaw(key, msg, out);
  return toHex(out, sizeof(out));
}

String hmacHex(const String &key, const String &head, const uint8_t *data, size_t len) {
  uint8_t out[32];
  hmacParts(key, (const uint8_t *)head.c_str(), head.length(), data, len, out);
  return toHex(out, sizeof(out));
}

String pbkdf2Hex(const String &pw, const String &salt, uint32_t rounds) {
  uint8_t out[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  mbedtls_pkcs5_pbkdf2_hmac(&ctx, (const uint8_t *)pw.c_str(), pw.length(), (const uint8_t *)salt.c_str(), salt.length(), rounds,
                            sizeof(out), out);
  mbedtls_md_free(&ctx);
  return toHex(out, sizeof(out));
}
