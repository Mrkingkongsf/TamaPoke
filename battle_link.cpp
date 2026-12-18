#include "battle_link.h"
#include "dex.h"
#include <string.h>

// ---------------------------------------------------------------- Link Trade: felles
void tradeMonToWire(TradeMonWire &w, const Mon &m) {
  memset(&w, 0, sizeof(w));
  w.species = m.speciesId;
  w.xp = m.xp;
  w.genes[0] = m.geneAtk; w.genes[1] = m.geneDef; w.genes[2] = m.geneSpe;
  w.tr[0] = m.trAtk; w.tr[1] = m.trDef; w.tr[2] = m.trSpe;
  w.shiny = m.shiny ? 1 : 0;
  w.mistakes = m.careMistakes;
  memcpy(w.moves, m.moves, 4);
  memcpy(w.pp, m.pp, 4);
  w.curHp = m.curHp;
  memcpy(w.nick, m.nick, sizeof(w.nick));
  w.nick[sizeof(w.nick) - 1] = 0;
}

Mon tradeMonFromWire(const TradeMonWire &w) {
  Mon m;
  memset(&m, 0, sizeof(m));
  m.speciesId = w.species;
  m.prevSpeciesId = -1;
  m.xp = w.xp;
  m.geneAtk = w.genes[0]; m.geneDef = w.genes[1]; m.geneSpe = w.genes[2];
  m.trAtk = w.tr[0]; m.trDef = w.tr[1]; m.trSpe = w.tr[2];
  m.shiny = w.shiny != 0;
  m.careMistakes = w.mistakes;
  memcpy(m.moves, w.moves, 4);
  memcpy(m.pp, w.pp, 4);
  m.curHp = w.curHp;
  memcpy(m.nick, w.nick, sizeof(m.nick));
  m.nick[sizeof(m.nick) - 1] = 0;  // radiodata: stol aldri på terminatoren
  return m;
}

// samme individ? gener + shiny + kallenavn (arten kan ha utviklet seg imens)
bool tradeSameMon(const Mon &m, const TradeMonWire &w) {
  if (m.speciesId < 1) return false;
  char a[12], b[12];
  memcpy(a, m.nick, 12); a[11] = 0;
  memcpy(b, w.nick, 12); b[11] = 0;
  return m.geneAtk == w.genes[0] && m.geneDef == w.genes[1] && m.geneSpe == w.genes[2] &&
         (m.shiny ? 1 : 0) == (w.shiny ? 1 : 0) && strcmp(a, b) == 0;
}

void tradeApplyCommit(Pet &p, uint8_t slot, const TradeMonWire &mine, const TradeMonWire &theirs) {
  p.pushActive();
  // idempotent: finn vår tilbudte Pokémon (helst på samme plass)
  int where = -1;
  if (slot < PARTY_SIZE && tradeSameMon(p.party[slot], mine)) where = slot;
  for (int i = 0; where < 0 && i < PARTY_SIZE; i++)
    if (tradeSameMon(p.party[i], mine)) where = i;
  if (where < 0) {
    // allerede byttet (f.eks. strømbrudd mellom lagring og journal)? da ferdig
    for (int i = 0; i < PARTY_SIZE; i++)
      if (tradeSameMon(p.party[i], theirs) && p.party[i].traded) return;
    for (uint16_t i = 0; i < BOX_SLOTS; i++)
      if (tradeSameMon(p.boxMons[i], theirs)) return;
    // vår ble borte i mellomtiden (sluppet): legg den mottatte på ledig plass
    where = p.emptySlot();
    if (where < 0) {
      if (!p.depositActive()) return;
      where = p.emptySlot();
      if (where < 0) return;
    }
  }
  p.receiveTrade((uint8_t)where, tradeMonFromWire(theirs));
}

#ifdef SIMULATOR
static bool sTrade = false;
static bool sSearch = false;

void linkBegin() {}
void linkEnd() { sSearch = false; sTrade = false; }
bool linkSearching() { return sSearch; }
bool linkActive() { return false; }
void linkSendMove(uint8_t) {}
void linkSendSwitch(uint8_t) {}
void linkLeave() { sSearch = false; }
void linkTick(uint32_t, Pet &) {
  if (sSearch) sSearch = false;
}
void linkStartSearch(Pet &p) {
  Battler foe[3];
  uint8_t n = 0;
  battlerMakeTrainer(foe, &n, p.level() + 2, millis());
  battleStartVsParty(p, foe, n, true, true);
}
void tradeOpen(Pet &p) {
  sTrade = true;
  gBattle.phase = BP_TRADE_PICK;
  gBattle.tradeSlot = p.active;
}
void tradeStartSearch(Pet &p) { tradeOpen(p); }
bool tradeBusy() { return sTrade || gBattle.phase == BP_TRADE_PICK || gBattle.phase == BP_TRADE_WAIT; }
const TradeSession *tradeSession() { return nullptr; }
bool tradeConfirm() { return false; }
bool tradeCancel() { sTrade = false; gBattle.phase = BP_MENU; return true; }
void tradeClose() { sTrade = false; gBattle.phase = BP_IDLE; }
void tradeOffer(Pet &p, uint8_t slot) {
  if (slot >= PARTY_SIZE || p.party[slot].speciesId < 1) return;
  // sim: bytter med en tilfeldig art på samme nivå
  Mon incoming;
  memset(&incoming, 0, sizeof(incoming));
  incoming.speciesId = (int16_t)(16 + (millis() % 20));
  incoming.xp = p.party[slot].xp;
  incoming.geneAtk = incoming.geneDef = incoming.geneSpe = 100;
  fillLearnset(incoming.speciesId, Pet::monLevel(incoming), incoming.moves, incoming.pp);
  p.receiveTrade(slot, incoming);
  sTrade = false;
  gBattle.phase = BP_IDLE;
}
void tradePickSlot(Pet &p, uint8_t slot) { tradeOffer(p, slot); }
#else
#include <WiFi.h>
#include <Preferences.h>
#include <esp_random.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include "webui.h"

// PvP link over ESP-NOW. The radio callback (WiFi task) only copies packets into
// buffers under sMux; everything that touches gBattle runs in linkTick on the loop
// task. Moves and forced switches are resent every LINK_RESEND_MS until the peer
// ACKs them, each side sends its own team's HP/status/PP (PK_STATE) every
// LINK_STATE_MS as heartbeat and drift fix, and silence for LINK_LOST_MS (or a
// PK_BYE) ends the battle cleanly on this watch.
#define LINK_RESEND_MS 200
#define LINK_STATE_MS 1000
#define LINK_LOST_MS 12000
#define LINK_IDLE_MAX_MS 120000  // waiting this long with nothing arriving: leave

static portMUX_TYPE sMux = portMUX_INITIALIZER_UNLOCKED;
static bool sOn = false;
static bool sSearch = false;
static bool sLinked = false;
static bool sTrade = false;
static uint8_t sPeer[6] = {0};
static uint32_t sSearchUntil = 0;
static uint8_t sMyMove = 0xFF;   // our choice for gBattle.turn (0xFF = none yet)
static uint32_t sWaitSince = 0;  // BP_WAIT_PEER entered at
static Battler sLocal[3];
static uint8_t sLocalN = 0;
// ---- Link Trade over ESP-NOW (protokollen ligger i trade_proto.cpp) ----
struct TradeRx { uint8_t mac[6]; uint8_t len; uint8_t data[sizeof(TradePkt)]; };
static TradeRx sTradeRx[6];      // skrives av radio-callbacken (under sMux)
static uint8_t sTradeRxHead = 0, sTradeRxTail = 0;
static uint32_t sTradeDoneAt = 0;
static Pet *sTradePet = nullptr;

class EspTradeIO : public TradeIO {
public:
  void send(const uint8_t *mac, const uint8_t *data, int len) override;
  void commit(uint8_t slot, const TradeMonWire &mine, const TradeMonWire &theirs) override {
    if (sTradePet) tradeApplyCommit(*sTradePet, slot, mine, theirs);
  }
  void saveJournal(const TradeJournal &j) override {
    Preferences pr;
    if (!pr.begin("tptrade", false)) return;
    pr.putBytes("j", &j, sizeof(j));
    pr.end();
  }
  bool loadJournal(TradeJournal &j) override {
    Preferences pr;
    if (!pr.begin("tptrade", true)) return false;
    size_t n = pr.getBytes("j", &j, sizeof(j));
    pr.end();
    return n == sizeof(j);
  }
};
static EspTradeIO sTradeIO;
static TradeSession sTradeSess(sTradeIO);

#define PK_MAGIC 0x56  // v3: PP/status in PkMon, ACKed moves/switches, state sync
enum {
  PK_PING = 1, PK_PONG = 2, PK_MOVE = 3, PK_BYE = 4, PK_TRADE = 6, PK_TRADE_ACK = 7,
  PK_SWITCH = 8, PK_ACK = 9, PK_STATE = 10
};

struct __attribute__((packed)) PkMon {
  int16_t species;
  uint16_t level, hp, hpMax, atk, def, spa, spd, spe;
  uint8_t shiny, type, type2;
  uint8_t moves[4];
  uint8_t pp[4];
  uint8_t status;
  char nick[12];
};

struct __attribute__((packed)) PkHello {
  uint8_t magic, cmd, count;
  PkMon m[3];
};

// PK_MOVE / PK_SWITCH (choice = action/slot), PK_ACK (choice = acked cmd), PK_BYE
struct __attribute__((packed)) PkMove {
  uint8_t magic, cmd, turn, choice;
};

struct __attribute__((packed)) PkState {
  uint8_t magic, cmd, turn, active, n;
  uint16_t hp[3];
  uint8_t status[3];
  uint8_t pp[3][4];
};


static_assert(sizeof(PkHello) <= 250 && sizeof(PkState) <= 250 && sizeof(TradePkt) <= 250,
              "ESP-NOW payload limit");

// --- buffers written by the radio callback (guarded by sMux) ---
struct RxSlot { bool valid; uint8_t turn, val; };
static RxSlot sRxMove[4], sRxSwitch[4];  // indexed by turn & 3
static bool sHelloPending = false;
static uint8_t sHelloCmd = 0;
static uint8_t sHelloMac[6];
static PkHello sHelloBuf;
static bool sStatePending = false;
static PkState sStateBuf;
static bool sPeerLeft = false;
static uint32_t sLastHeard = 0;
static uint8_t sAckMask = 0;  // bit0: move acked, bit1: switch acked
static uint8_t sAckTurn[2] = {0, 0};

// --- reliable outgoing (loop task only) ---
struct TxItem { bool used; uint8_t cmd, turn, val; uint32_t next; };
static TxItem sTx[2];  // [0] move, [1] switch
static uint32_t sNextState = 0;

static int cmpMac(const uint8_t *a, const uint8_t *b) { return memcmp(a, b, 6); }

// XOR de las dos MAC: el mismo numero lo calcule quien lo calcule.
static uint32_t linkSeedFromMacs(const uint8_t *a, const uint8_t *b) {
  uint32_t s = 2166136261u;
  for (int i = 0; i < 6; i++) {
    s ^= (uint32_t)(a[i] ^ b[i]);
    s *= 16777619u;
  }
  return s ? s : 1u;
}

static void packMon(PkMon &pk, const Battler &b) {
  memset(&pk, 0, sizeof(pk));
  pk.species = b.species;
  pk.level = b.level;
  pk.hp = b.hp;
  pk.hpMax = b.hpMax;
  pk.atk = b.atk;
  pk.def = b.def;
  pk.spa = b.spa;
  pk.spd = b.spd;
  pk.spe = b.spe;
  pk.shiny = b.shiny ? 1 : 0;
  pk.type = b.type;
  pk.type2 = b.type2;
  memcpy(pk.moves, b.moves, 4);
  memcpy(pk.pp, b.pp, 4);
  pk.status = b.status;
  memcpy(pk.nick, b.nick, 12);
}

static void unpackMon(Battler &out, const PkMon &pk, uint8_t slot) {
  memset(&out, 0, sizeof(out));
  out.species = pk.species;
  out.level = pk.level;
  out.hpMax = pk.hpMax ? pk.hpMax : 1;
  out.hp = pk.hp > out.hpMax ? out.hpMax : pk.hp;
  out.atk = pk.atk;
  out.def = pk.def;
  out.spa = pk.spa;
  out.spd = pk.spd;
  out.spe = pk.spe;
  out.shiny = pk.shiny;
  out.type = pk.type;
  out.type2 = pk.type2;
  memcpy(out.moves, pk.moves, 4);
  // the peer's real PP (it was reset to full here, so Struggle/PP differed)
  for (int i = 0; i < 4; i++) {
    uint8_t mx = moveDef(out.moves[i]).pp;
    out.pp[i] = pk.pp[i] > mx ? mx : pk.pp[i];
  }
  out.status = pk.status <= ST_FRZ ? pk.status : ST_NONE;
  memcpy(out.nick, pk.nick, 12);
  out.nick[11] = 0;
  out.partySlot = slot;
}

static void fillHello(PkHello &pk, uint8_t cmd) {
  memset(&pk, 0, sizeof(pk));
  pk.magic = PK_MAGIC;
  pk.cmd = cmd;
  pk.count = sLocalN;
  for (uint8_t i = 0; i < sLocalN && i < 3; i++) packMon(pk.m[i], sLocal[i]);
}

static void tryAddPeer(const uint8_t *mac) {
  memcpy(sPeer, mac, 6);
  esp_now_peer_info_t info = {};
  memcpy(info.peer_addr, mac, 6);
  info.channel = 1;
  info.encrypt = false;
  if (!esp_now_is_peer_exist(mac)) esp_now_add_peer(&info);
}

static Pet *sPet = nullptr;
static bool sWantSearch = false;

static void resetLinkBuffers() {
  portENTER_CRITICAL(&sMux);
  memset(sRxMove, 0, sizeof(sRxMove));
  memset(sRxSwitch, 0, sizeof(sRxSwitch));
  sStatePending = false;
  sPeerLeft = false;
  sAckMask = 0;
  portEXIT_CRITICAL(&sMux);
  memset(sTx, 0, sizeof(sTx));
  sMyMove = 0xFF;
}

static void sendSmall(uint8_t cmd, uint8_t turn, uint8_t val) {
  if (!sOn || !(sPeer[0] | sPeer[1] | sPeer[2] | sPeer[3] | sPeer[4] | sPeer[5])) return;
  PkMove pk = { PK_MAGIC, cmd, turn, val };
  esp_now_send(sPeer, (uint8_t *)&pk, sizeof(pk));
}

static void onRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (info && data && sTrade && len == (int)sizeof(TradePkt) && data[0] == TRADE_MAGIC) {
    portENTER_CRITICAL(&sMux);
    uint8_t next = (uint8_t)((sTradeRxHead + 1) % 6);
    if (next != sTradeRxTail) {  // fullt: dropp (protokollen sender på nytt)
      TradeRx &r = sTradeRx[sTradeRxHead];
      memcpy(r.mac, info->src_addr, 6);
      r.len = (uint8_t)len;
      memcpy(r.data, data, (size_t)len);
      sTradeRxHead = next;
    }
    portEXIT_CRITICAL(&sMux);
    return;
  }
  if (!info || !data || len < 2 || data[0] != PK_MAGIC) return;
  const uint8_t *mac = info->src_addr;
  uint8_t cmd = data[1];
  bool fromPeer = sLinked && memcmp(mac, sPeer, 6) == 0;
  if ((cmd == PK_PING || cmd == PK_PONG) && len >= (int)sizeof(PkHello) && sSearch && !sLinked) {
    portENTER_CRITICAL(&sMux);
    if (!sHelloPending) {
      memcpy(&sHelloBuf, data, sizeof(PkHello));
      memcpy(sHelloMac, mac, 6);
      sHelloCmd = cmd;
      sHelloPending = true;
    }
    portEXIT_CRITICAL(&sMux);
    return;
  }
  if (fromPeer) {
    portENTER_CRITICAL(&sMux);
    sLastHeard = millis();
    portEXIT_CRITICAL(&sMux);
  }
  if ((cmd == PK_MOVE || cmd == PK_SWITCH) && len >= (int)sizeof(PkMove) && fromPeer) {
    PkMove mv;
    memcpy(&mv, data, sizeof(mv));
    // ACK even duplicates and old turns: the sender stops resending only on ACK
    sendSmall(PK_ACK, mv.turn, cmd);
    int8_t ahead = (int8_t)(mv.turn - gBattle.turn);
    if (ahead >= 0 && ahead < 4) {
      RxSlot *ring = cmd == PK_MOVE ? sRxMove : sRxSwitch;
      portENTER_CRITICAL(&sMux);
      RxSlot &s = ring[mv.turn & 3];
      if (!s.valid || s.turn != mv.turn) { s.valid = true; s.turn = mv.turn; s.val = mv.choice; }
      portEXIT_CRITICAL(&sMux);
    }
  } else if (cmd == PK_ACK && len >= (int)sizeof(PkMove) && fromPeer) {
    PkMove mv;
    memcpy(&mv, data, sizeof(mv));
    uint8_t bit = mv.choice == PK_MOVE ? 0 : mv.choice == PK_SWITCH ? 1 : 0xFF;
    if (bit != 0xFF) {
      portENTER_CRITICAL(&sMux);
      sAckMask |= (uint8_t)(1u << bit);
      sAckTurn[bit] = mv.turn;
      portEXIT_CRITICAL(&sMux);
    }
  } else if (cmd == PK_STATE && len >= (int)sizeof(PkState) && fromPeer) {
    portENTER_CRITICAL(&sMux);
    memcpy(&sStateBuf, data, sizeof(PkState));
    sStatePending = true;
    portEXIT_CRITICAL(&sMux);
  } else if (cmd == PK_BYE && fromPeer) {
    // handled in linkTick: never deinit ESP-NOW / touch gBattle from the radio task
    portENTER_CRITICAL(&sMux);
    sPeerLeft = true;
    portEXIT_CRITICAL(&sMux);
  }
}

void linkBegin() {
  if (sOn) return;
  if (webuiRadioUp()) {
    WiFi.mode(WIFI_AP_STA);
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
  }
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) {
    if (!webuiRadioUp()) WiFi.mode(WIFI_OFF);
    return;
  }
  esp_now_register_recv_cb(onRecv);
  sOn = true;
}

void linkEnd() {
  if (sLinked) {
    // no ACK for BYE: send it a few times so a single lost packet doesn't strand the peer
    for (int i = 0; i < 3; i++) {
      sendSmall(PK_BYE, 0, 0);
      delay(5);
    }
  }
  sSearch = false;
  sWantSearch = false;
  sLinked = false;
  if (sTrade) sTradeSess.close();  // før CONFIRM: ABORT til motparten; etter: journalen blir liggende
  sTrade = false;
  portENTER_CRITICAL(&sMux);
  sHelloPending = false;
  sTradeRxHead = sTradeRxTail = 0;
  portEXIT_CRITICAL(&sMux);
  resetLinkBuffers();
  if (sOn) {
    esp_now_deinit();
    if (!webuiRadioUp()) WiFi.mode(WIFI_OFF);
    sOn = false;
  }
}

void linkLeave() {
  linkEnd();  // sends PK_BYE to the peer while linked
}

bool linkSearching() { return sSearch; }
bool linkActive() { return sLinked; }
bool tradeBusy() {
  return sTrade || gBattle.phase == BP_TRADE_SEARCH || gBattle.phase == BP_TRADE_PICK ||
         gBattle.phase == BP_TRADE_WAIT;
}

void EspTradeIO::send(const uint8_t *mac, const uint8_t *data, int len) {
  if (!sOn) return;
  static const uint8_t bcast[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
  const uint8_t *to = mac ? mac : bcast;
  if (!esp_now_is_peer_exist(to)) {
    esp_now_peer_info_t info = {};
    memcpy(info.peer_addr, to, 6);
    info.channel = 1;
    info.encrypt = false;
    esp_now_add_peer(&info);
  }
  esp_now_send(to, data, len);
}

const TradeSession *tradeSession() { return sTrade ? &sTradeSess : nullptr; }

void tradeOpen(Pet &p) {
  sPet = &p;
  sTradePet = &p;
  p.pushActive();
  linkBegin();
  if (!sOn) { gBattle.phase = BP_MENU; return; }
  portENTER_CRITICAL(&sMux);
  sTradeRxHead = sTradeRxTail = 0;
  portEXIT_CRITICAL(&sMux);
  sSearch = false;
  sLinked = false;
  sTrade = true;
  sTradeDoneAt = 0;
  sTradeSess.open(millis());
  gBattle.phase = sTradeSess.state() == TS_DOUBT ? BP_TRADE_WAIT : BP_TRADE_PICK;
}

void tradeOffer(Pet &p, uint8_t slot) {
  if (!sTrade || slot >= PARTY_SIZE) return;
  p.pushActive();
  if (p.party[slot].speciesId < 1) return;  // egg/tom plass kan ikke byttes
  TradeMonWire w;
  tradeMonToWire(w, p.party[slot]);
  uint32_t nonce = esp_random();
  if (!nonce) nonce = 0xC0FFEEu;
  if (sTradeSess.offer(slot, w, nonce, millis())) {
    gBattle.phase = BP_TRADE_WAIT;
    gBattle.tradeSlot = slot;
  }
}

bool tradeConfirm() { return sTrade && sTradeSess.confirm(millis()); }

bool tradeCancel() {
  if (!sTrade) return false;
  if (sTradeSess.state() == TS_ABORTED) {  // "velg på nytt"
    sTradeSess.open(millis());
    gBattle.phase = BP_TRADE_PICK;
    return true;
  }
  if (!sTradeSess.cancel(millis())) return false;
  gBattle.phase = BP_TRADE_PICK;
  sTradeSess.open(millis());  // tilbake til valg; radioen står på
  return true;
}

void tradeClose() {
  linkEnd();
  gBattle.phase = BP_IDLE;
}

static void radioSearch(Pet &p, bool trade) {
  sPet = &p;
  p.pushActive();
  sLocalN = 0;
  // must pick the same first 3, in the same order, as fillPlayerParty(p, 3) in battle.cpp
  uint8_t order[PARTY_SIZE];
  uint8_t cnt = battlePartyOrder(p, order);
  for (uint8_t k = 0; k < cnt && sLocalN < 3; k++) {
    uint8_t i = order[k];
    battlerFromMon(sLocal[sLocalN], p, p.party[i], i);
    sLocalN++;
  }
  linkBegin();
  if (!sOn) {
    gBattle.phase = BP_MENU;
    return;
  }
  sSearch = !trade;
  sTrade = trade;
  sLinked = false;
  sSearchUntil = millis() + 15000;
  gBattle.phase = trade ? BP_TRADE_SEARCH : BP_SEARCH;
  gBattle.phaseUntil = sSearchUntil;
  uint8_t bcast[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
  esp_now_peer_info_t info = {};
  memcpy(info.peer_addr, bcast, 6);
  info.channel = 1;
  info.encrypt = false;
  if (!esp_now_is_peer_exist(bcast)) esp_now_add_peer(&info);
  PkHello pk;
  fillHello(pk, PK_PING);
  esp_now_send(bcast, (uint8_t *)&pk, sizeof(pk));
}

void linkStartSearch(Pet &p) {
  sPet = &p;
  sWantSearch = true;
  gBattle.phase = BP_SEARCH;
}

void tradeStartSearch(Pet &p) { tradeOpen(p); }
void tradePickSlot(Pet &p, uint8_t slot) { tradeOffer(p, slot); }

static void queueTx(uint8_t idx, uint8_t cmd, uint8_t turn, uint8_t val) {
  portENTER_CRITICAL(&sMux);
  sAckMask &= (uint8_t)~(1u << idx);
  portEXIT_CRITICAL(&sMux);
  sTx[idx] = { true, cmd, turn, val, 0 };  // next = 0: send on the next linkTick
}

void linkSendMove(uint8_t choice) {
  if (!sLinked || !sOn) return;
  sMyMove = choice;
  queueTx(0, PK_MOVE, gBattle.turn, choice);
  sendSmall(PK_MOVE, gBattle.turn, choice);
  sTx[0].next = millis() + LINK_RESEND_MS;
  gBattle.phase = BP_WAIT_PEER;
}

void linkSendSwitch(uint8_t slot) {
  if (!sLinked || !sOn) return;
  queueTx(1, PK_SWITCH, gBattle.turn, slot);
  sendSmall(PK_SWITCH, gBattle.turn, slot);
  sTx[1].next = millis() + LINK_RESEND_MS;
}

static void sendState() {
  PkState st;
  memset(&st, 0, sizeof(st));
  st.magic = PK_MAGIC;
  st.cmd = PK_STATE;
  st.turn = gBattle.turn;
  st.active = gBattle.iA;
  st.n = gBattle.nA > 3 ? 3 : gBattle.nA;
  for (uint8_t i = 0; i < st.n; i++) {
    // the active mon's live values are in gBattle.a until storeSides()
    const Battler &b = i == gBattle.iA ? gBattle.a : gBattle.partyA[i];
    st.hp[i] = b.hp;
    st.status[i] = b.status;
    memcpy(st.pp[i], b.pp, 4);
  }
  esp_now_send(sPeer, (uint8_t *)&st, sizeof(st));
}

// end the battle on this watch with a message, back to the pet afterwards
static void endLinkedBattle(const char *msg) {
  linkEnd();
  if (gBattle.phase == BP_IDLE) return;
  if (gBattle.phase == BP_WIN || gBattle.phase == BP_LOSE || gBattle.phase == BP_DRAW) return;
  if (gBattle.phase == BP_SEARCH || gBattle.phase == BP_MENU) { gBattle.phase = BP_MENU; return; }
  gBattle.phase = BP_DRAW;  // battleTick writes HP/PP back and closes it
  gBattle.phaseUntil = millis() + 2200;
  snprintf(gBattle.msg, sizeof(gBattle.msg), "%s", msg);
}

static bool battleSettled() {
  return gBattle.phase != BP_RESOLVE && gBattle.phase != BP_INTRO;
}

static bool battleSettled();

static void linkedTick(uint32_t now, Pet &p) {
  // peer left / link lost
  bool left;
  uint32_t heard;
  portENTER_CRITICAL(&sMux);
  left = sPeerLeft;
  heard = sLastHeard;
  portEXIT_CRITICAL(&sMux);
  bool lost = (int32_t)(now - heard) > (int32_t)LINK_LOST_MS;
  // the winner leaves (PK_BYE) as soon as its WIN screen ends; if this watch is
  // still animating the last turn, let it reach its own WIN/LOSE first
  if ((left || lost) && battleSettled()) {
    endLinkedBattle(left ? "Opponent left!" : "Link lost!");
    return;
  }
  if (lost && now - heard > 3 * LINK_LOST_MS) { endLinkedBattle("Link lost!"); return; }

  if (gBattle.phase == BP_WAIT_PEER) {
    if (!sWaitSince) sWaitSince = now ? now : 1;
    else if (now - sWaitSince > LINK_IDLE_MAX_MS) { endLinkedBattle("Opponent left!"); return; }
  } else {
    sWaitSince = 0;
  }

  // ACKs and resends
  uint8_t acks;
  uint8_t ackTurn[2];
  portENTER_CRITICAL(&sMux);
  acks = sAckMask;
  ackTurn[0] = sAckTurn[0];
  ackTurn[1] = sAckTurn[1];
  portEXIT_CRITICAL(&sMux);
  for (uint8_t i = 0; i < 2; i++) {
    TxItem &t = sTx[i];
    if (!t.used) continue;
    if ((acks & (1u << i)) && ackTurn[i] == t.turn) { t.used = false; continue; }
    if ((int32_t)(now - t.next) >= 0) {
      sendSmall(t.cmd, t.turn, t.val);
      t.next = now + LINK_RESEND_MS;
    }
  }

  // heartbeat + authoritative state of our own team
  if ((int32_t)(now - sNextState) >= 0) {
    sNextState = now + LINK_STATE_MS;
    sendState();
  }

  if (!battleSettled()) return;  // apply peer data only between turn animations
  uint8_t t = gBattle.turn;
  bool keepWaiting = sMyMove != 0xFF;

  // peer state (same turn only)
  PkState st;
  bool haveState = false;
  portENTER_CRITICAL(&sMux);
  if (sStatePending) { st = sStateBuf; sStatePending = false; haveState = true; }
  portEXIT_CRITICAL(&sMux);
  if (haveState && st.turn == t && st.n <= 3) {
    battlePeerState(st.n, st.hp, st.status, st.pp, keepWaiting);
    if (st.active != gBattle.iB && gBattle.phase != BP_RESOLVE)
      battlePeerSwitch(st.active, keepWaiting);
  }
  if (!battleSettled()) return;

  // forced replacement from the peer
  RxSlot sw;
  portENTER_CRITICAL(&sMux);
  sw = sRxSwitch[t & 3];
  if (sw.valid && sw.turn == t) sRxSwitch[t & 3].valid = false;
  portEXIT_CRITICAL(&sMux);
  if (sw.valid && sw.turn == t) battlePeerSwitch(sw.val, keepWaiting);

  // both actions for this turn: resolve
  if (sMyMove != 0xFF &&
      (gBattle.phase == BP_WAIT_PEER || gBattle.phase == BP_FIGHT || gBattle.phase == BP_CHOOSE)) {
    RxSlot mv;
    portENTER_CRITICAL(&sMux);
    mv = sRxMove[t & 3];
    if (mv.valid && mv.turn == t) sRxMove[t & 3].valid = false;
    portEXIT_CRITICAL(&sMux);
    if (mv.valid && mv.turn == t) {
      uint8_t mine = sMyMove;
      sMyMove = 0xFF;
      gBattle.moveSel = mine;
      gBattle.peerChoice = mv.val;
      gBattle.pendingMove = mv.val;
      battleResolveTurn();
      sNextState = now;  // send the post-turn state right away
    }
  }
  (void)p;
}

static void handleHello(uint32_t now, Pet &p) {
  PkHello theirs;
  uint8_t mac[6];
  uint8_t cmd;
  portENTER_CRITICAL(&sMux);
  bool have = sHelloPending;
  if (have) {
    theirs = sHelloBuf;
    memcpy(mac, sHelloMac, 6);
    cmd = sHelloCmd;
    sHelloPending = false;
  }
  portEXIT_CRITICAL(&sMux);
  if (!have || !sSearch || sLinked) return;
  tryAddPeer(mac);
  Battler foe[3];
  uint8_t n = theirs.count > 3 ? 3 : theirs.count;
  if (!n) n = 1;
  for (uint8_t i = 0; i < n; i++) unpackMon(foe[i], theirs.m[i], i);
  uint8_t myMac[6];
  WiFi.macAddress(myMac);
  bool host = cmpMac(myMac, mac) > 0;
  if (cmd == PK_PING) {
    PkHello reply;
    fillHello(reply, PK_PONG);
    esp_now_send(mac, (uint8_t *)&reply, sizeof(reply));
  }
  resetLinkBuffers();
  portENTER_CRITICAL(&sMux);
  sLastHeard = now;
  portEXIT_CRITICAL(&sMux);
  sLinked = true;
  sSearch = false;
  sWaitSince = 0;
  sNextState = now + LINK_STATE_MS;
  battleStartVsParty(p, foe, n, true, host);
  if (gBattle.phase != BP_INTRO) {  // could not start (no mon with HP): tell the peer
    linkEnd();
    gBattle.phase = BP_MENU;
    return;
  }
  gBattle.linkSeed = linkSeedFromMacs(myMac, mac);
}

void linkTick(uint32_t now, Pet &p) {
  sPet = &p;
  handleHello(now, p);
  if (sLinked) {
    linkedTick(now, p);
    if (sLinked && !battleBusy()) linkEnd();
  }
  if (sWantSearch && gBattle.phase == BP_SEARCH) {
    sWantSearch = false;
    radioSearch(p, false);
  }
  if (sSearch && now >= sSearchUntil && !sLinked) {
    sSearch = false;
    linkEnd();
    gBattle.phase = BP_MENU;
  }
  if (sTrade) {
    sTradePet = &p;
    for (int guard = 0; guard < 6; guard++) {
      TradeRx r;
      bool have = false;
      portENTER_CRITICAL(&sMux);
      if (sTradeRxTail != sTradeRxHead) {
        r = sTradeRx[sTradeRxTail];
        sTradeRxTail = (uint8_t)((sTradeRxTail + 1) % 6);
        have = true;
      }
      portEXIT_CRITICAL(&sMux);
      if (!have) break;
      sTradeSess.onPacket(r.mac, r.data, r.len, now);
    }
    sTradeSess.tick(now);
    if (sTradeSess.state() == TS_DONE) {
      if (!sTradeDoneAt) sTradeDoneAt = now ? now : 1;
      // vis "Trade complete!" og send CONFIRM litt til, så tilbake til hovedskjermen
      // der en eventuell trade-evolusjon vises
      if (now - sTradeDoneAt > TRADE_LINGER_MS + 600) tradeClose();
    }
  }
}
#endif
