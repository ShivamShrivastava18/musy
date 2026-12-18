// BLE link to the phone (Nordic-UART-like: one write, one notify).
#pragma once
#include <stddef.h>
#include <stdint.h>

#define MUSY_SERVICE_UUID "6d757379-0000-4c7a-9a39-1d2b3c4d5e60"
#define MUSY_RX_UUID      "6d757379-0001-4c7a-9a39-1d2b3c4d5e60"  // phone -> Musy (write)
#define MUSY_TX_UUID      "6d757379-0002-4c7a-9a39-1d2b3c4d5e60"  // Musy -> phone (notify)

#define LINK_MAX_MSG 244  // fits one write at MTU 247

namespace blelink {

void begin();
bool connected();       // a phone is connected and listening for notifications
// Pops one message from the phone. Returns its length, or 0 if none.
size_t poll(char* buf, size_t cap);
void send(const char* msg);

}  // namespace blelink
