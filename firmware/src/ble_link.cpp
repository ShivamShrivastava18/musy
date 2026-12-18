#include "ble_link.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <string.h>

#include "config.h"

namespace blelink {
namespace {

struct Packet {
  uint16_t len;
  char data[LINK_MAX_MSG];
};

QueueHandle_t rxQueue = nullptr;
NimBLECharacteristic* txChar = nullptr;
volatile bool linkUp = false;
volatile uint16_t connHandle = BLE_HS_CONN_HANDLE_NONE;

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, NimBLEConnInfo& info) override {
    connHandle = info.getConnHandle();
    // 15-30 ms interval keeps key presses snappy without much power.
    s->updateConnParams(info.getConnHandle(), 12, 24, 0, 400);
#if BLE_REQUIRE_PAIRING
    NimBLEDevice::startSecurity(info.getConnHandle());
#endif
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override {
    linkUp = false;
    connHandle = BLE_HS_CONN_HANDLE_NONE;
#if MUSY_DEBUG
    Serial.printf("[ble] disconnected (%d)\n", reason);
#endif
    // Advertising restarts by itself (advertiseOnDisconnect).
  }
};

class RxCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    NimBLEAttValue v = c->getValue();
    Packet p;
    p.len = v.length() > LINK_MAX_MSG ? LINK_MAX_MSG : v.length();
    memcpy(p.data, v.data(), p.len);
    xQueueSend(rxQueue, &p, 0);  // drop if full; the phone resends often
  }
};

class TxCb : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo&, uint16_t subValue) override {
    linkUp = subValue != 0;
#if MUSY_DEBUG
    Serial.printf("[ble] phone %s\n", linkUp ? "subscribed" : "unsubscribed");
#endif
  }
};

ServerCb serverCb;
RxCb rxCb;
TxCb txCb;

}  // namespace

void begin() {
  rxQueue = xQueueCreate(12, sizeof(Packet));

  NimBLEDevice::init(MUSY_BLE_NAME);
  NimBLEDevice::setMTU(247);
  NimBLEDevice::setPower(9);  // dBm
#if BLE_REQUIRE_PAIRING
  NimBLEDevice::setSecurityAuth(true, false, true);  // bond, no PIN, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
#endif

  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCb);
  server->advertiseOnDisconnect(true);

  NimBLEService* svc = server->createService(MUSY_SERVICE_UUID);
  uint32_t rxProps = NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR;
#if BLE_REQUIRE_PAIRING
  rxProps |= NIMBLE_PROPERTY::WRITE_ENC;
#endif
  NimBLECharacteristic* rx = svc->createCharacteristic(MUSY_RX_UUID, rxProps, LINK_MAX_MSG);
  rx->setCallbacks(&rxCb);
  txChar = svc->createCharacteristic(MUSY_TX_UUID, NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ);
  txChar->setCallbacks(&txCb);
  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setName(MUSY_BLE_NAME);
  adv->addServiceUUID(MUSY_SERVICE_UUID);
  adv->enableScanResponse(true);
  adv->start();
}

bool connected() { return linkUp; }

size_t poll(char* buf, size_t cap) {
  Packet p;
  if (!rxQueue || xQueueReceive(rxQueue, &p, 0) != pdTRUE) return 0;
  size_t n = p.len < cap ? p.len : cap;
  memcpy(buf, p.data, n);
  return n;
}

void send(const char* msg) {
  if (!txChar || !linkUp) return;
  txChar->setValue((const uint8_t*)msg, strlen(msg));
  txChar->notify();
#if MUSY_DEBUG
  Serial.printf("[ble] -> %s\n", msg);
#endif
}

}  // namespace blelink
