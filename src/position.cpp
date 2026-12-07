#include "position.h"

namespace Position {

uint32_t msFor(float from, float to, uint32_t downMs, uint32_t upMs) {
  float delta = to - from;
  uint32_t full = delta > 0 ? downMs : upMs;
  return (uint32_t)(fabsf(delta) * (float)full / 100.0f);
}

float at(const Travel &t, uint32_t now, uint32_t downMs, uint32_t upMs) {
  if (!t.dir) return t.from;
  uint32_t full = t.dir > 0 ? downMs : upMs;
  if (!full) return t.target;
  float p = t.from + t.dir * 100.0f * (float)(uint32_t)(now - t.start) / (float)full;
  return constrain(p, 0.0f, 100.0f);
}

bool arrived(const Travel &t, uint32_t now, uint32_t downMs, uint32_t upMs) {
  return t.dir && (uint32_t)(now - t.start) >= msFor(t.from, t.target, downMs, upMs);
}

uint8_t minStep(uint32_t fullMs, uint32_t radioMs, uint8_t floor) {
  if (!fullMs) return floor;
  uint32_t radio = (radioMs * 100 + fullMs - 1) / fullMs;
  return radio > floor ? (uint8_t)min<uint32_t>(radio, 100) : floor;
}

}
