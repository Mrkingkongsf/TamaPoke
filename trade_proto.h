#pragma once
// Link Trade: ren protokoll-logikk (ingen radio/Arduino), testbar på PC.
//
// Mål: pakketap, duplikater, omstokking, strømbrudd eller at noen går ut av
// skjermen skal ALDRI kunne duplisere eller slette en Pokémon.
//
// Regler (to-fase commit med varig journal):
//  1. Begge sender OFFER (egen nonce + Pokémon + ekko av motpartens nonce) til
//     de har sett hverandres tilbud. Så kan brukerne se tilbudet og bekrefte.
//  2. CONFIRM(K) der K = hash(begge nonces). Før første CONFIRM sendes, lagres
//     en journal ("in doubt": K, slot, begge Pokémon) i flash. Etter CONFIRM kan
//     denne siden ALDRI avbryte på egen hånd.
//  3. En side committer (bytter) først når den har sendt CONFIRM(K) OG mottatt
//     CONFIRM(K). Etter commit lagres K i en logg over fullførte bytter.
//  4. ABORT sendes bare av en side som ikke har bekreftet og aldri vil bekrefte
//     K (nonce kastes). Mottar man ABORT før man har committed, er det trygt å
//     avbryte. Får man CONFIRM(K) for en K man ikke kjenner, svarer man ABORT;
//     kjenner man K som fullført, svarer man CONFIRM(K).
//  5. Henger en side etter CONFIRM uten svar, går den til DOUBT og fortsetter å
//     sende CONFIRM(K) neste gang Trade åpnes på begge klokkene, til den får
//     CONFIRM(K) (commit) eller ABORT(K) (behold egen Pokémon).
#include <stdint.h>
#include <string.h>

#define TRADE_MAGIC 0x57
#define TRADE_VER 1
#define TRADE_RESEND_MS 250
#define TRADE_PEER_LOST_MS 15000   // stillhet før OFFER/REVIEW avbrytes
#define TRADE_CONFIRM_WAIT_MS 20000 // så lenge CONFIRM venter før DOUBT
#define TRADE_LINGER_MS 3000        // etter commit: send CONFIRM litt til
#define TRADE_LOG 8

struct __attribute__((packed)) TradeMonWire {
  int16_t species;
  uint32_t xp;
  uint8_t genes[3], tr[3], shiny, mistakes;
  uint8_t moves[4], pp[4];
  uint16_t curHp;
  char nick[12];
};

enum : uint8_t { TC_OFFER = 1, TC_CONFIRM = 2, TC_ABORT = 3 };

struct __attribute__((packed)) TradePkt {
  uint8_t magic, cmd, ver, slot;
  uint32_t myNonce, peerNonce, key;
  TradeMonWire mon;
  uint8_t sum;
};

struct __attribute__((packed)) TradeJournal {
  uint8_t ver;
  uint8_t inDoubt;
  uint8_t slot;
  uint8_t peerMac[6];
  uint32_t key, myNonce, peerNonce;
  TradeMonWire myMon, peerMon;
  uint32_t committed[TRADE_LOG];
  uint8_t logPos;
};

enum TradeState : uint8_t {
  TS_IDLE = 0,
  TS_PICK,      // radio på, velger Pokémon (svarer på gamle CONFIRM)
  TS_OFFER,     // vårt tilbud sendes, venter på motpartens
  TS_REVIEW,    // begge tilbud kjent: bekreft / avbryt
  TS_CONFIRM,   // vi har bekreftet, venter på motparten
  TS_DONE,      // byttet er fullført (sender CONFIRM en liten stund til)
  TS_ABORTED,   // avbrutt (ingen endring)
  TS_DOUBT,     // fullfører et tidligere bytte etter brudd
};

enum TradeReason : uint8_t {
  TR_NONE = 0, TR_USER, TR_PEER_CANCEL, TR_PEER_LOST, TR_OLD_CANCELLED, TR_PAUSED
};

class TradeIO {
public:
  virtual ~TradeIO() {}
  virtual void send(const uint8_t *mac, const uint8_t *data, int len) = 0;  // mac null = kringkast
  // utfør byttet lokalt og lagre spillet; må tåle å bli kalt på nytt (idempotent)
  virtual void commit(uint8_t slot, const TradeMonWire &mine, const TradeMonWire &theirs) = 0;
  virtual void saveJournal(const TradeJournal &j) = 0;
  virtual bool loadJournal(TradeJournal &j) = 0;
};

uint32_t tradeKey(uint32_t a, uint32_t b);
uint8_t tradeSum(const uint8_t *p, int n);

class TradeSession {
public:
  explicit TradeSession(TradeIO &io) : io_(io) {}
  // åpner Trade: laster journalen; DOUBT hvis et bytte henger, ellers PICK
  void open(uint32_t now);
  void close();                          // forlater skjermen (avbryter om lov)
  bool offer(uint8_t slot, const TradeMonWire &mon, uint32_t nonce, uint32_t now);
  bool confirm(uint32_t now);
  bool cancel(uint32_t now);             // bare før egen CONFIRM
  void onPacket(const uint8_t *mac, const uint8_t *data, int len, uint32_t now);
  void tick(uint32_t now);

  TradeState state() const { return st_; }
  TradeReason reason() const { return reason_; }
  bool canCancel() const { return st_ == TS_PICK || st_ == TS_OFFER || st_ == TS_REVIEW; }
  bool canConfirm() const { return st_ == TS_REVIEW; }
  bool peerConfirmed() const { return peerConfirmed_; }
  bool hasPeerOffer() const { return havePeerMon_; }
  const TradeMonWire &peerMon() const { return peerMon_; }
  const TradeMonWire &myMon() const { return myMon_; }
  uint8_t slot() const { return slot_; }
  bool inDoubt() const { return j_.inDoubt != 0; }
  uint32_t key() const { return key_; }
  bool committedKey(uint32_t k) const;

private:
  TradeIO &io_;
  TradeJournal j_ = {};
  TradeState st_ = TS_IDLE;
  TradeReason reason_ = TR_NONE;
  uint32_t myNonce_ = 0, peerNonce_ = 0, key_ = 0;
  uint8_t slot_ = 0;
  TradeMonWire myMon_ = {}, peerMon_ = {};
  bool havePeerMon_ = false, peerEcho_ = false, peerConfirmed_ = false;
  bool havePeer_ = false;
  uint8_t peer_[6] = {0};
  uint32_t nextSend_ = 0, lastHeard_ = 0, since_ = 0, lingerUntil_ = 0, lastReply_ = 0;

  void sendPkt(uint8_t cmd, uint32_t mine, uint32_t theirs, uint32_t key, const uint8_t *mac);
  void sendOffer();
  void sendConfirm(uint32_t mine, uint32_t theirs, uint32_t key);
  void doCommit(uint32_t now, uint8_t slot, const TradeMonWire &mine, const TradeMonWire &theirs,
                uint32_t key);
  void abortLocal(TradeReason r, bool tellPeer);
  void enter(TradeState s, uint32_t now) { st_ = s; since_ = now; nextSend_ = now; }
};

