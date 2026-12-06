#include "rooms.h"

#include <Preferences.h>

namespace {
String names[MAX_ROOMS];
const String none;
}

namespace Rooms {

void load() {
  Preferences p;
  p.begin("rooms", true);
  for (uint8_t i = 0; i < MAX_ROOMS; i++) {
    char k[8];
    snprintf(k, sizeof(k), "n%u", i);
    names[i] = p.isKey(k) ? p.getString(k) : String();
  }
  p.end();
}

const String &name(int r) { return r >= 1 && r <= MAX_ROOMS ? names[r - 1] : none; }

bool exists(int r) { return name(r).length() > 0; }

void setName(int r, const String &n) {
  if (r < 1 || r > MAX_ROOMS) return;
  names[r - 1] = n;
  Preferences p;
  p.begin("rooms", false);
  char k[8];
  snprintf(k, sizeof(k), "n%d", r - 1);
  if (n.length()) p.putString(k, n);
  else p.remove(k);
  p.end();
}

uint8_t freeSlot() {
  for (uint8_t i = 0; i < MAX_ROOMS; i++)
    if (!names[i].length()) return i + 1;
  return 0;
}

}
