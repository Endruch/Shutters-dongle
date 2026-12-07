#pragma once
#include <Arduino.h>

#define MAX_ROOMS 16
#define ROOM_NAME_LEN 32

namespace Rooms {

void load();
const String &name(int r);
bool exists(int r);
void setName(int r, const String &name);
uint8_t freeSlot();

}
