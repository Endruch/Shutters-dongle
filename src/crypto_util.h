#pragma once
#include <Arduino.h>

bool safeEq(const String &a, const String &b);
String toHex(const uint8_t *b, size_t n);
bool fromHex(const String &hex, uint8_t *out, size_t len);
String randomHex(uint8_t bytes);
void hmacRaw(const String &key, const String &msg, uint8_t out[32]);
String hmacHex(const String &key, const String &msg);
String hmacHex(const String &key, const String &head, const uint8_t *data, size_t len);
String pbkdf2Hex(const String &pw, const String &salt, uint32_t rounds);
