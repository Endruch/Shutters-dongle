#pragma once
#include <Arduino.h>

// Rooms group shutters on the Shutter page and in Home Assistant. A shutter stores the
// room number (1..MAX_ROOMS, 0 = no room); its full name is "<room> <name>".
#define MAX_ROOMS 16
#define ROOM_NAME_LEN 32

namespace Rooms {

void load();
// Room r is 1..MAX_ROOMS. An empty name means the room does not exist.
const String &name(int r);
bool exists(int r);
void setName(int r, const String &name);
// First free room number, or 0 if all are used.
uint8_t freeSlot();

}
