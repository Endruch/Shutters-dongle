#pragma once
#include <Arduino.h>

struct Travel {
  int8_t dir = 0;
  float from = 0;
  uint8_t target = 0;
  uint32_t start = 0;
  bool timed = false;
  int16_t then = -1;
};

namespace Position {

uint32_t msFor(float from, float to, uint32_t downMs, uint32_t upMs);
float at(const Travel &t, uint32_t now, uint32_t downMs, uint32_t upMs);
bool arrived(const Travel &t, uint32_t now, uint32_t downMs, uint32_t upMs);
uint8_t minStep(uint32_t fullMs, uint32_t radioMs, uint8_t floor);

}
