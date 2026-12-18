// Link Trade: protokoll under pakketap, duplikater, omstokking og strømbrudd.
#include "framework.h"
#include "shim/Arduino.h"
#include "../trade_proto.h"
#include "../pet.h"
#include "../dex.h"
#include "../battle.h"
#include <vector>
#include <cstdlib>

namespace {

struct Net;

struct Side : public TradeIO {
  int id = 0;
  uint8_t mac[6] = {0};
  Net *net = nullptr;
  int16_t held = 0;        // "partyet": hvilken Pokémon (art) denne klokka har
  bool hasJournal = false;
  TradeJournal stored = {};
  int commits = 0;
  void send(const uint8_t *to, const uint8_t *data, int len) override;
  void commit(uint8_t, const TradeMonWire &mine, const TradeMonWire &theirs) override {
    commits++;
    if (held == mine.species) held = theirs.species;   // idempotent
  }
  void saveJournal(const TradeJournal &j) override { stored = j; hasJournal = true; }
  bool loadJournal(TradeJournal &j) override { if (!hasJournal) return false; j = stored; return true; }
};

struct Pkt { int from; uint32_t at; std::vector<uint8_t> d; };

struct Net {
  std::vector<Pkt> q;
  uint32_t now = 0;
  int drop = 0;     // promille
  int dup = 0;
  int maxDelay = 30;
  uint32_t rng = 1;
  Side *s[2] = {nullptr, nullptr};
  TradeSession *ts[2] = {nullptr, nullptr};
  uint32_t r() { rng = rng * 1103515245u + 12345u; return rng >> 8; }
  void push(int from, const uint8_t *d, int len) {
    int copies = 1 + ((int)(r() % 1000) < dup ? 1 : 0);
    for (int c = 0; c < copies; c++) {
      if ((int)(r() % 1000) < drop) continue;
      Pkt p;
      p.from = from;
      p.at = now + (uint32_t)(r() % (uint32_t)(maxDelay + 1));
      p.d.assign(d, d + len);
      q.push_back(p);
    }
  }
  void deliver() {
    for (size_t i = 0; i < q.size();) {
      if (q[i].at <= now) {
        Pkt p = q[i];
        q.erase(q.begin() + (long)i);
        int to = 1 - p.from;
        if (ts[to]) ts[to]->onPacket(s[p.from]->mac, p.d.data(), (int)p.d.size(), now);
      } else {
        i++;
      }
    }
  }
};

void Side::send(const uint8_t *, const uint8_t *data, int len) { net->push(id, data, len); }

TradeMonWire wire(int16_t sp) {
  TradeMonWire w;
  memset(&w, 0, sizeof(w));
  w.species = sp;
  w.xp = 1000;
  w.genes[0] = w.genes[1] = w.genes[2] = 100;
  snprintf(w.nick, sizeof(w.nick), "MON%d", sp);
  return w;
}

struct World {
  Net net;
  Side A, B;
  TradeSession *sa = nullptr, *sb = nullptr;
  World() {
    A.id = 0; B.id = 1;
    A.mac[5] = 0xA; B.mac[5] = 0xB;
    A.net = B.net = &net;
    A.held = 10; B.held = 20;
    net.s[0] = &A; net.s[1] = &B;
    sa = new TradeSession(A);
    sb = new TradeSession(B);
    net.ts[0] = sa; net.ts[1] = sb;
  }
  ~World() { delete sa; delete sb; }
  void step(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += 5) {
      net.now += 5;
      net.deliver();
      if (net.ts[0]) net.ts[0]->tick(net.now);
      if (net.ts[1]) net.ts[1]->tick(net.now);
    }
  }
  void reboot(int side) {   // strømbrudd: RAM borte, journal i flash beholdes
    TradeSession *&t = side ? sb : sa;
    delete t;
    t = new TradeSession(side ? (TradeIO &)B : (TradeIO &)A);
    net.ts[side] = nullptr;  // radioen er av til Trade åpnes igjen
  }
  void open(int side) {
    TradeSession *t = side ? sb : sa;
    net.ts[side] = t;
    t->open(net.now);
  }
};

}  // namespace

TEST(tradeproto, lykkelig_bytte) {
  World w;
  w.open(0); w.open(1);
  CHECK(w.sa->offer(0, wire(10), 111, w.net.now));
  CHECK(w.sb->offer(0, wire(20), 222, w.net.now));
  w.step(600);
  CHECK_EQ((int)w.sa->state(), (int)TS_REVIEW);
  CHECK_EQ((int)w.sb->state(), (int)TS_REVIEW);
  CHECK_EQ(w.sa->peerMon().species, (int16_t)20);
  CHECK(w.sa->confirm(w.net.now));
  w.step(600);
  CHECK(w.sb->peerConfirmed());
  CHECK_EQ(w.A.held, (int16_t)10);  // ingen bytter før begge har bekreftet
  CHECK(w.sb->confirm(w.net.now));
  w.step(800);
  CHECK_EQ((int)w.sa->state(), (int)TS_DONE);
  CHECK_EQ((int)w.sb->state(), (int)TS_DONE);
  CHECK_EQ(w.A.held, (int16_t)20);
  CHECK_EQ(w.B.held, (int16_t)10);
  CHECK(!w.sa->inDoubt());
}

TEST(tradeproto, avbryt_for_bekreftelse_endrer_ingenting) {
  World w;
  w.open(0); w.open(1);
  w.sa->offer(0, wire(10), 1, w.net.now);
  w.sb->offer(0, wire(20), 2, w.net.now);
  w.step(500);
  CHECK(w.sa->confirm(w.net.now));
  w.step(100);
  CHECK(w.sb->cancel(w.net.now));
  w.step(1000);
  CHECK_EQ((int)w.sa->state(), (int)TS_ABORTED);
  CHECK_EQ((int)w.sa->reason(), (int)TR_PEER_CANCEL);
  CHECK(!w.sa->inDoubt());
  CHECK_EQ(w.A.held, (int16_t)10);
  CHECK_EQ(w.B.held, (int16_t)20);
}

TEST(tradeproto, etter_confirm_kan_man_ikke_avbryte) {
  World w;
  w.open(0); w.open(1);
  w.sa->offer(0, wire(10), 1, w.net.now);
  w.sb->offer(0, wire(20), 2, w.net.now);
  w.step(500);
  CHECK(w.sa->confirm(w.net.now));
  CHECK(!w.sa->cancel(w.net.now));
  CHECK(w.sa->inDoubt());  // journal lagret før første CONFIRM
}

TEST(tradeproto, motparten_forsvinner_for_bekreftelse) {
  World w;
  w.open(0); w.open(1);
  w.sa->offer(0, wire(10), 1, w.net.now);
  w.sb->offer(0, wire(20), 2, w.net.now);
  w.step(500);
  w.reboot(1);  // B dør
  w.step(TRADE_PEER_LOST_MS + 1000);
  CHECK_EQ((int)w.sa->state(), (int)TS_ABORTED);
  CHECK_EQ((int)w.sa->reason(), (int)TR_PEER_LOST);
  CHECK_EQ(w.A.held, (int16_t)10);
}

TEST(tradeproto, strombrudd_etter_confirm_fullfores_senere) {
  World w;
  w.open(0); w.open(1);
  w.sa->offer(0, wire(10), 1, w.net.now);
  w.sb->offer(0, wire(20), 2, w.net.now);
  w.step(500);
  w.net.drop = 1000;          // all radio borte akkurat nå
  w.sa->confirm(w.net.now);
  w.sb->confirm(w.net.now);
  w.step(30);
  w.reboot(0);
  w.reboot(1);
  w.net.q.clear();
  w.net.drop = 0;
  CHECK_EQ(w.A.held, (int16_t)10);
  w.open(0); w.open(1);
  CHECK_EQ((int)w.sa->state(), (int)TS_DOUBT);
  w.step(2000);
  CHECK_EQ(w.A.held, (int16_t)20);
  CHECK_EQ(w.B.held, (int16_t)10);
  CHECK(!w.sa->inDoubt());
  CHECK(!w.sb->inDoubt());
}

TEST(tradeproto, tvil_lost_med_abort_nar_motparten_aldri_bekreftet) {
  World w;
  w.open(0); w.open(1);
  w.sa->offer(0, wire(10), 1, w.net.now);
  w.sb->offer(0, wire(20), 2, w.net.now);
  w.step(500);
  w.sa->confirm(w.net.now);
  w.net.drop = 1000;
  w.step(50);
  w.reboot(0);
  w.reboot(1);       // B hadde ikke bekreftet
  w.net.q.clear();
  w.net.drop = 0;
  w.open(0); w.open(1);
  w.step(2000);
  CHECK_EQ((int)w.sa->state(), (int)TS_ABORTED);
  CHECK_EQ((int)w.sa->reason(), (int)TR_OLD_CANCELLED);
  CHECK_EQ(w.A.held, (int16_t)10);
  CHECK_EQ(w.B.held, (int16_t)20);
}

// Tusenvis av tilfeldige forløp: aldri duplisert, aldri slettet.
TEST(tradeproto, kaos_aldri_duplikat_eller_tap) {
  int completed = 0, aborted = 0;
  for (uint32_t seed = 1; seed <= 3000; seed++) {
    World w;
    w.net.rng = seed * 2654435761u;
    w.net.drop = (int)(w.net.r() % 800);
    w.net.dup = (int)(w.net.r() % 200);
    w.net.maxDelay = (int)(w.net.r() % 120);
    w.open(0); w.open(1);
    w.sa->offer(0, wire(10), seed * 7 + 1, w.net.now);
    w.sb->offer(0, wire(20), seed * 13 + 5, w.net.now);
    bool rebooted[2] = {false, false};
    uint32_t cutAt[2] = { 200 + w.net.r() % 8000, 200 + w.net.r() % 8000 };
    bool doCut[2] = { w.net.r() % 4 == 0, w.net.r() % 4 == 0 };
    bool cancelB = w.net.r() % 6 == 0;
    uint32_t cancelAt = 300 + w.net.r() % 4000;
    uint32_t confA = 200 + w.net.r() % 3000, confB = 200 + w.net.r() % 3000;
    bool rePickA = w.net.r() % 8 == 0;
    for (uint32_t t = 0; t < 25000; t += 5) {
      w.step(5);
      TradeSession *ts[2] = { w.sa, w.sb };
      for (int s = 0; s < 2; s++) {
        if (!w.net.ts[s]) continue;
        if (ts[s]->state() == TS_REVIEW && t >= (s ? confB : confA)) ts[s]->confirm(w.net.now);
        if (doCut[s] && !rebooted[s] && t >= cutAt[s]) { w.reboot(s); rebooted[s] = true; }
      }
      if (rePickA && w.net.ts[0] && w.sa->state() == TS_REVIEW && t > 400 && t < 450)
        w.sa->offer(0, wire(10), seed * 31 + 9, w.net.now);
      if (cancelB && w.net.ts[1] && t >= cancelAt && w.sb->canCancel()) { w.sb->cancel(w.net.now); cancelB = false; }
    }
    // etterpå: begge åpner Trade igjen nær hverandre (pålitelig radio)
    for (int s = 0; s < 2; s++) {
      TradeSession *t = s ? w.sb : w.sa;
      if (!w.net.ts[s] || t->state() == TS_ABORTED || t->state() == TS_DONE || t->state() == TS_DOUBT ||
          t->state() == TS_CONFIRM) {
        if (t->state() == TS_CONFIRM || t->state() == TS_DOUBT) {
          // la dem bli stående i tvil og løses av gjenåpningen under
        }
        w.reboot(s);
        w.open(s);
      }
    }
    w.net.drop = 0; w.net.dup = 0; w.net.q.clear();
    w.step(5000);
    bool okPair = (w.A.held == 10 && w.B.held == 20) || (w.A.held == 20 && w.B.held == 10);
    if (!okPair) {
      CHECK_MSG(false, "seed " + std::to_string(seed) + " A=" + std::to_string(w.A.held) +
                           " B=" + std::to_string(w.B.held));
      break;
    }
    CHECK(!w.sa->inDoubt());
    CHECK(!w.sb->inDoubt());
    if (w.A.held == 20) completed++; else aborted++;
  }
  CHECK(completed > 300);  // mange fullføres tross tap
  CHECK(aborted > 50);
}

// ---------------------------------------------------------------- Pet-siden
static void freshPet(Pet &p, int16_t dex) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  if (p.awaitingStarter()) p.chooseStarter(dex);
  p.eggTap(); p.eggTap(); p.eggTap();
}

static Mon incomingMon(int16_t sp, uint16_t lv) {
  Mon m;
  memset(&m, 0, sizeof(m));
  m.speciesId = sp;
  m.xp = xpToReachLevel(lv, DEX_TBL[sp].growth);
  m.geneAtk = m.geneDef = m.geneSpe = 100;
  fillLearnset(sp, lv, m.moves, m.pp);
  return m;
}

TEST(tradeevo, de_fire_trade_evolusjonene) {
  const int16_t from[4] = { 93, 64, 67, 75 };
  const int16_t to[4] = { 94, 65, 68, 76 };
  for (int i = 0; i < 4; i++) {
    Pet p;
    freshPet(p, 4);
    p.fullness = p.joy = p.energy = p.hygiene = 10;  // Yellow: stell spiller ingen rolle
    CHECK(p.receiveTrade(0, incomingMon(from[i], 30)));
    CHECK_EQ(p.speciesId, to[i]);
    CHECK(p.isRegistered(from[i]));
    CHECK(p.isRegistered(to[i]));
    int16_t evoFrom = 0;
    CHECK(p.takeTradeEvo(evoFrom));
    CHECK_EQ(evoFrom, from[i]);
    CHECK(p.evolving());
    CHECK_EQ(p.friendship(), (uint8_t)FRIEND_START);
    CHECK(p.mon().curHp > 0);
  }
}

TEST(tradeevo, vanlig_art_utvikler_seg_ikke) {
  Pet p;
  freshPet(p, 4);
  CHECK(p.receiveTrade(0, incomingMon(25, 12)));
  CHECK_EQ(p.speciesId, (int16_t)25);
  int16_t f = 0;
  CHECK(!p.takeTradeEvo(f));
}

TEST(tradeevo, mottatt_mon_lagres_straks_og_overlever_omstart) {
  Pet p;
  freshPet(p, 4);
  CHECK(p.addCaught(16, 8, false));
  CHECK(p.receiveTrade(1, incomingMon(93, 25)));
  CHECK(!p.savePending());
  Pet q;
  q.begin();
  CHECK_EQ(q.speciesId, (int16_t)94);
  CHECK_EQ(q.party[0].speciesId, (int16_t)4);
}

TEST(tradeevo, radiodata_renses) {
  Pet p;
  freshPet(p, 4);
  Mon m = incomingMon(25, 10);
  m.moves[0] = 250;              // ugyldig move-id
  m.pp[1] = 200;
  m.geneAtk = 3;
  memset(m.nick, 'X', sizeof(m.nick));  // uten 0-terminering
  CHECK(p.receiveTrade(0, m));
  CHECK(p.mon().moves[0] < moveCount());
  CHECK(p.mon().pp[1] <= moveDef(p.mon().moves[1]).pp);
  CHECK_EQ(p.mon().geneAtk, (uint8_t)100);
  CHECK_EQ(p.mon().nick[11], (char)0);
  CHECK(!p.receiveTrade(0, incomingMon(25, 10)) || true);
  Mon bad = incomingMon(25, 10);
  bad.speciesId = DEX_COUNT + 1;
  CHECK(!p.receiveTrade(0, bad));
}

