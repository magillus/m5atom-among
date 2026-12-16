#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <stdint.h>
#include <string.h>

namespace BleParty {

static constexpr uint8_t MAX_PLAYERS = 4;

static constexpr const char* SERVICE_UUID = "a3060001-5553-424c-4500-000000000001";
static constexpr const char* RX_CHAR_UUID = "a3060002-5553-424c-4500-000000000001";
static constexpr const char* TX_CHAR_UUID = "a3060003-5553-424c-4500-000000000001";

enum PktType : uint8_t {
  PKT_NONE         = 0,
  PKT_HELLO        = 1,
  PKT_SYNC_READY   = 2,
  PKT_MENU_SYNC    = 3,
  PKT_START_GAME   = 4,
  PKT_RETURN_MENU  = 5,
  PKT_AMONG_ROLL   = 6,
  PKT_HOCKEY_BALL  = 7,
  PKT_HOCKEY_STATE = 8,
  PKT_MAZE_POS     = 9,   // d0=playerId, d1=x, d2=y, d3=flags(1=dash,2=trap), d4=trapX, d5=trapY
  PKT_MAZE_WIN     = 10,  // d0=winnerId, extra=elapsedMs
  PKT_RLGL_LIGHT   = 11,  // d0=lightState (0=GREEN,1=YELLOW,2=RED), d1=seq
  PKT_RLGL_STATE   = 12,  // d0=playerId, d1=progress(0..100), d2=alive(0/1), d3=winnerId(255=none)
};

struct __attribute__((packed)) PartyPacket {
  uint8_t  type;
  uint8_t  senderId;
  uint8_t  d0;
  uint8_t  d1;
  uint8_t  d2;
  uint8_t  d3;
  uint8_t  d4;
  uint8_t  d5;
  uint32_t extra;
};
static_assert(sizeof(PartyPacket) == 12, "PartyPacket must be 12 bytes");

enum PairPhase : uint8_t {
  PAIR_IDLE       = 0,
  PAIR_DISCOVER   = 1,  // Broadcasting & scanning for all peers holding >4s
  PAIR_CONNECTING = 2,  // Forming BLE GATT star (1 host + up to 3 clients)
  PAIR_DONE_SYNC  = 3,  // Synced with 2..4 players!
  PAIR_DONE_SOLO  = 4,  // No other devices found -> Solo mode
};

struct PeerEntry {
  NimBLEAddress addr;
  uint8_t pref = 1;  // 0 = AtomS3R (preferred host), 1 = Atom Matrix/Lite
  bool valid = false;
};

// Lock-free SPSC/small volatile ring queue for incoming BLE packets
static constexpr uint8_t RX_QUEUE_LEN = 16;
static PartyPacket rxQueue[RX_QUEUE_LEN];
static volatile uint8_t rxHead = 0;
static volatile uint8_t rxTail = 0;

inline void pushRxPacket(const uint8_t* data, size_t len) {
  if (len != sizeof(PartyPacket)) return;
  uint8_t next = (rxHead + 1) % RX_QUEUE_LEN;
  if (next == rxTail) return;  // full
  memcpy(&rxQueue[rxHead], data, sizeof(PartyPacket));
  rxHead = next;
}

inline bool popPacket(PartyPacket& out) {
  if (rxTail == rxHead) return false;
  out = rxQueue[rxTail];
  rxTail = (rxTail + 1) % RX_QUEUE_LEN;
  return true;
}

static bool           bleInitialized  = false;
static PairPhase      pairPhase       = PAIR_IDLE;
static uint32_t       phaseStartMs    = 0;

static PeerEntry      peers[MAX_PLAYERS];
static uint8_t        peerCount       = 0;

static uint8_t        myPlayerId      = 0;
static uint8_t        playerCount     = 1;  // Active players (1..4)
static bool           isHostRole      = true;
static bool           partyConnected  = false;
static uint8_t        connectedMask   = 0x01;
static volatile int   serverConnCount = 0;
static uint8_t        expectedClients = 0;

static NimBLEServer*         pServer   = nullptr;
static NimBLECharacteristic* pRxChar   = nullptr;
static NimBLECharacteristic* pTxChar   = nullptr;
static NimBLEClient*         pClient   = nullptr;
static NimBLERemoteCharacteristic* pRemoteRx = nullptr;
static NimBLERemoteCharacteristic* pRemoteTx = nullptr;
static bool                  clientConnectTried = false;
static uint32_t              clientConnectAtMs  = 0;
static uint32_t              lastSyncPulseMs    = 0;

inline uint8_t myDevicePref() {
#if defined(TARGET_M5ATOMS3R)
  return 0;  // AtomS3R (LCD + Echo Base) prefers being Host / Menu Picker
#else
  return 1;
#endif
}

inline void addDiscoveredPeer(const NimBLEAddress& addr, uint8_t pref) {
  for (uint8_t i = 0; i < peerCount; ++i) {
    if (peers[i].valid && peers[i].addr == addr) {
      return;
    }
  }
  if (peerCount < MAX_PLAYERS) {
    peers[peerCount].addr  = addr;
    peers[peerCount].pref  = pref;
    peers[peerCount].valid = true;
    ++peerCount;
  }
}

inline void sortPeersDeterministic() {
  for (uint8_t i = 0; i < peerCount; ++i) {
    for (uint8_t j = i + 1; j < peerCount; ++j) {
      bool swap = false;
      if (peers[j].pref < peers[i].pref) {
        swap = true;
      } else if (peers[j].pref == peers[i].pref) {
        if (memcmp(peers[j].addr.getNative(), peers[i].addr.getNative(), 6) < 0) {
          swap = true;
        }
      }
      if (swap) {
        PeerEntry tmp = peers[i];
        peers[i] = peers[j];
        peers[j] = tmp;
      }
    }
  }
}

class PairingScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* dev) override {
    if (pairPhase != PAIR_DISCOVER) return;
    if (!dev->haveManufacturerData()) return;
    std::string md = dev->getManufacturerData();
    if (md.size() >= 10 &&
        static_cast<uint8_t>(md[0]) == 0x5A &&
        static_cast<uint8_t>(md[1]) == 0xA5 &&
        static_cast<uint8_t>(md[2]) == 0x42) {
      uint8_t pref = static_cast<uint8_t>(md[3]);
      addDiscoveredPeer(dev->getAddress(), pref);
    }
  }
};

class PartyServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, ble_gap_conn_desc* desc) override {
    serverConnCount = s->getConnectedCount();
    // Low-latency connection interval: 15ms..20ms (units of 1.25ms)
    s->updateConnParams(desc->conn_handle, 12, 16, 0, 120);
    if (serverConnCount < expectedClients && serverConnCount < (MAX_PLAYERS - 1)) {
      NimBLEDevice::startAdvertising();
    }
  }

  void onDisconnect(NimBLEServer* s) override {
    serverConnCount = s->getConnectedCount();
    if (pairPhase == PAIR_CONNECTING && serverConnCount < expectedClients) {
      NimBLEDevice::startAdvertising();
    }
  }
};

class PartyRxCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* ch) override {
    std::string v = ch->getValue();
    pushRxPacket(reinterpret_cast<const uint8_t*>(v.data()), v.size());
  }
};

static PairingScanCallbacks scanCallbacks;
static PartyServerCallbacks serverCallbacks;
static PartyRxCallbacks     rxCallbacks;

static void clientNotifyCb(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  pushRxPacket(data, len);
}

inline void init() {
  if (bleInitialized) return;
  NimBLEDevice::init("M5AtomParty");
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  NimBLEDevice::setMTU(64);
  bleInitialized = true;
  Serial.printf("[BLE] Ready. MAC=%s pref=%u\n",
                NimBLEDevice::getAddress().toString().c_str(),
                static_cast<unsigned>(myDevicePref()));
}

inline void stopAllLinks() {
  if (!bleInitialized) return;
  NimBLEScan* scan = NimBLEDevice::getScan();
  if (scan && scan->isScanning()) {
    scan->stop();
  }
  NimBLEDevice::getAdvertising()->stop();

  if (pClient) {
    if (pClient->isConnected()) {
      pClient->disconnect();
    }
    pRemoteRx = nullptr;
    pRemoteTx = nullptr;
  }

  if (pServer) {
    auto peerHandles = pServer->getPeerDevices();
    for (uint16_t handle : peerHandles) {
      pServer->disconnect(handle);
    }
  }

  partyConnected  = false;
  serverConnCount = 0;
  connectedMask   = 0x01;
  rxHead = rxTail = 0;
}

inline void startPairing() {
  init();
  stopAllLinks();

  peerCount = 0;
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) peers[i].valid = false;
  addDiscoveredPeer(NimBLEDevice::getAddress(), myDevicePref());

  // Build 10-byte pairing beacon: [0x5A, 0xA5, 0x42, pref, mac0..mac5]
  uint8_t md[10];
  md[0] = 0x5A;
  md[1] = 0xA5;
  md[2] = 0x42;
  md[3] = myDevicePref();
  memcpy(&md[4], NimBLEDevice::getAddress().getNative(), 6);

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->stop();
  adv->reset();
  adv->setManufacturerData(std::string(reinterpret_cast<const char*>(md), sizeof(md)));
  adv->setMinInterval(32);  // 20ms
  adv->setMaxInterval(48);  // 30ms
  adv->start();

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&scanCallbacks, true);
  scan->setActiveScan(true);
  scan->setInterval(45);
  scan->setWindow(30);
  scan->clearResults();
  scan->start(3, nullptr, false);  // Non-blocking 3s scan

  pairPhase = PAIR_DISCOVER;
  phaseStartMs = millis();
  Serial.println("[BLE] Pairing started (>4s hold): discovering peers...");
}

inline void ensureServerCreated() {
  if (pServer) return;
  pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(&serverCallbacks);
  pServer->advertiseOnDisconnect(false);

  NimBLEService* svc = pServer->createService(SERVICE_UUID);
  pRxChar = svc->createCharacteristic(
      RX_CHAR_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  pRxChar->setCallbacks(&rxCallbacks);

  pTxChar = svc->createCharacteristic(
      TX_CHAR_UUID, NIMBLE_PROPERTY::NOTIFY);

  svc->start();
}

inline void sendPacket(const PartyPacket& pktIn) {
  if (!partyConnected) return;
  PartyPacket pkt = pktIn;
  pkt.senderId = myPlayerId;

  if (isHostRole) {
    if (pTxChar && pServer && pServer->getConnectedCount() > 0) {
      pTxChar->setValue(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt));
      pTxChar->notify();
    }
  } else {
    if (pClient && pClient->isConnected() && pRemoteRx) {
      pRemoteRx->writeValue(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt), false);
    }
  }
}

// Host helper: rebroadcast a client-originated packet to all connected clients
inline void relayFromHost(const PartyPacket& pkt) {
  if (!isHostRole || !partyConnected) return;
  if (pTxChar && pServer && pServer->getConnectedCount() > 0) {
    pTxChar->setValue(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt));
    pTxChar->notify();
  }
}

inline void beginGattConnectPhase() {
  NimBLEDevice::getScan()->stop();
  NimBLEDevice::getAdvertising()->stop();

  sortPeersDeterministic();
  NimBLEAddress myAddr = NimBLEDevice::getAddress();
  myPlayerId = 0;
  for (uint8_t i = 0; i < peerCount; ++i) {
    if (peers[i].addr == myAddr) {
      myPlayerId = i;
      break;
    }
  }

  Serial.printf("[BLE] Discovery complete: %u device(s). My ID = P%u\n",
                static_cast<unsigned>(peerCount), static_cast<unsigned>(myPlayerId + 1));

  if (peerCount <= 1) {
    isHostRole     = true;
    myPlayerId     = 0;
    playerCount    = 1;
    partyConnected = false;
    connectedMask  = 0x01;
    pairPhase      = PAIR_DONE_SOLO;
    phaseStartMs   = millis();
    return;
  }

  expectedClients = peerCount - 1;
  isHostRole      = (myPlayerId == 0);
  connectedMask   = 0x01;
  pairPhase       = PAIR_CONNECTING;
  phaseStartMs    = millis();
  lastSyncPulseMs = 0;

  if (isHostRole) {
    ensureServerCreated();
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->stop();
    adv->reset();
    adv->addServiceUUID(SERVICE_UUID);
    adv->setScanResponse(true);
    adv->setMinInterval(32);
    adv->setMaxInterval(48);
    adv->start();
    Serial.printf("[BLE] HOST waiting for %u client(s)...\n", static_cast<unsigned>(expectedClients));
  } else {
    clientConnectTried = false;
    // Stagger client connections slightly so 2..3 clients don't collide
    clientConnectAtMs  = millis() + 200u + static_cast<uint32_t>(myPlayerId - 1) * 320u;
    Serial.printf("[BLE] CLIENT P%u will connect to host %s\n",
                  static_cast<unsigned>(myPlayerId + 1),
                  peers[0].addr.toString().c_str());
  }
}

inline bool connectClientToHost() {
  if (!pClient) {
    pClient = NimBLEDevice::createClient();
    pClient->setConnectionParams(12, 16, 0, 120);
    pClient->setConnectTimeout(3);
  }
  if (pClient->isConnected()) {
    pClient->disconnect();
  }
  if (!pClient->connect(peers[0].addr)) {
    Serial.println("[BLE] Client connect failed, will retry...");
    return false;
  }
  NimBLERemoteService* svc = pClient->getService(SERVICE_UUID);
  if (!svc) {
    pClient->disconnect();
    return false;
  }
  pRemoteRx = svc->getCharacteristic(RX_CHAR_UUID);
  pRemoteTx = svc->getCharacteristic(TX_CHAR_UUID);
  if (!pRemoteRx || !pRemoteTx) {
    pClient->disconnect();
    return false;
  }
  if (pRemoteTx->canNotify()) {
    pRemoteTx->subscribe(true, clientNotifyCb);
  }

  partyConnected = true;
  // Send HELLO so Host knows this player ID is online
  PartyPacket hello{};
  hello.type     = PKT_HELLO;
  hello.senderId = myPlayerId;
  hello.d0       = myPlayerId;
  hello.d1       = myDevicePref();
  sendPacket(hello);
  Serial.printf("[BLE] CLIENT P%u connected & sent HELLO!\n", static_cast<unsigned>(myPlayerId + 1));
  return true;
}

inline void update() {
  const uint32_t now = millis();

  if (pairPhase == PAIR_DISCOVER) {
    if (now - phaseStartMs >= 3200) {
      beginGattConnectPhase();
    }
    return;
  }

  if (pairPhase == PAIR_CONNECTING) {
    if (isHostRole) {
      // Process HELLO packets from arriving clients
      PartyPacket pkt;
      while (popPacket(pkt)) {
        if (pkt.type == PKT_HELLO && pkt.d0 < MAX_PLAYERS) {
          connectedMask |= (1u << pkt.d0);
          Serial.printf("[BLE] HOST got HELLO from P%u (mask=0x%02X)\n",
                        static_cast<unsigned>(pkt.d0 + 1), connectedMask);
        }
      }

      uint8_t joined = 0;
      for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
        if (connectedMask & (1u << i)) ++joined;
      }

      bool allJoined = (joined >= peerCount);
      bool timedOut  = (now - phaseStartMs >= 4500);

      if (allJoined || timedOut) {
        NimBLEDevice::getAdvertising()->stop();
        if (joined >= 2) {
          playerCount    = joined;
          partyConnected = true;
          PartyPacket syncPkt{};
          syncPkt.type = PKT_SYNC_READY;
          syncPkt.d0   = playerCount;
          syncPkt.d1   = connectedMask;
          sendPacket(syncPkt);
          delay(40);
          sendPacket(syncPkt);  // Redundant send for reliability
          pairPhase    = PAIR_DONE_SYNC;
          phaseStartMs = now;
          Serial.printf("[BLE] SYNCED! %u players ready!\n", static_cast<unsigned>(playerCount));
        } else {
          stopAllLinks();
          playerCount  = 1;
          myPlayerId   = 0;
          pairPhase    = PAIR_DONE_SOLO;
          phaseStartMs = now;
          Serial.println("[BLE] No clients completed handshake -> Solo mode.");
        }
      }
    } else {
      // Client side
      if (!clientConnectTried && now >= clientConnectAtMs) {
        clientConnectTried = true;
        if (!connectClientToHost()) {
          // Allow one retry before timeout
          clientConnectTried = false;
          clientConnectAtMs  = now + 500;
        }
      }

      PartyPacket pkt;
      while (popPacket(pkt)) {
        if (pkt.type == PKT_SYNC_READY) {
          playerCount    = pkt.d0;
          connectedMask  = pkt.d1;
          partyConnected = true;
          pairPhase      = PAIR_DONE_SYNC;
          phaseStartMs   = now;
          Serial.printf("[BLE] CLIENT P%u SYNCED! Total=%u players\n",
                        static_cast<unsigned>(myPlayerId + 1),
                        static_cast<unsigned>(playerCount));
          return;
        }
      }

      if (now - phaseStartMs >= 5200) {
        if (partyConnected && pClient && pClient->isConnected()) {
          // Connected to host even if SYNC missed -> treat as synced
          playerCount  = peerCount;
          pairPhase    = PAIR_DONE_SYNC;
          phaseStartMs = now;
        } else {
          stopAllLinks();
          isHostRole   = true;
          myPlayerId   = 0;
          playerCount  = 1;
          pairPhase    = PAIR_DONE_SOLO;
          phaseStartMs = now;
          Serial.println("[BLE] Client sync timed out -> Solo mode.");
        }
      }
    }
    return;
  }

  // Active party connection monitor: cleanly fall back to Solo if link drops
  if (partyConnected) {
    if (isHostRole) {
      if (!pServer || pServer->getConnectedCount() == 0) {
        Serial.println("[BLE] All clients disconnected -> Solo mode.");
        stopAllLinks();
        playerCount = 1;
        myPlayerId  = 0;
      }
    } else {
      if (!pClient || !pClient->isConnected()) {
        Serial.println("[BLE] Lost connection to Host -> Solo mode.");
        stopAllLinks();
        isHostRole  = true;
        playerCount = 1;
        myPlayerId  = 0;
      }
    }
  }
}

inline PairPhase getPairPhase()   { return pairPhase; }
inline void      clearPairPhase() { pairPhase = PAIR_IDLE; }
inline uint8_t   getDiscoveredCount() { return peerCount; }
inline uint8_t   getMyPlayerId()  { return myPlayerId; }
inline uint8_t   getPlayerCount() { return partyConnected ? playerCount : 1; }
inline bool      isHost()         { return !partyConnected || isHostRole; }
inline bool      isConnected()    { return partyConnected; }

}  // namespace BleParty
