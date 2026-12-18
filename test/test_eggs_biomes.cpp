// Evig liv, 3-dagers Egg og nye ville steder (des. 2026)
#include "framework.h"
#include "shim/Arduino.h"
#include "../pet.h"
#include "../dex.h"
#include "../battle.h"
#include "../clockzone.h"
#include <string.h>
#include <set>

static void mk(Pet &p, int16_t dex, uint16_t lv) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.speciesId = dex;
  p.xp = xpToReachLevel(lv, DEX_TBL[dex].growth);
  p.careMistakes = 0;
  p.sleeping = false;
  p.energy = 90; p.joy = 90; p.fullness = 90; p.hygiene = 90;
  p.pushActive();
  p.healParty();
}

static const uint32_t T0 = 1797000000u;  // des. 2026

// ---------------- ingen død / rømning ----------------
TEST(forever, ingen_farvel_etter_mer_enn_3_dager) {
  Pet p;
  mk(p, 6, 50);  // Charizard, forma final
  p.ageMinutes = FAREWELL_AGE_MIN * 3;
  CHECK(!p.canFarewellNow());
  p.startFarewell();
  CHECK_EQ((int)p.ceremony, (int)CER_NONE);
  p.setClock(T0);
  p.syncClock(T0 + 5u * 86400);  // 5 dager av
  CHECK_EQ((int)p.ceremony, (int)CER_NONE);
  CHECK(!p.isEgg());
  CHECK_EQ((int)p.speciesId, 6);
}

TEST(forever, ingen_romning_etter_60_plus_forsomte_ticks) {
  Pet p;
  mk(p, 4, 10);
  for (int i = 0; i < 90; i++) {
    p.dbgRunawayReady();
    mockAdvanceMillis(60000);
    p.update(millis());
    CHECK(!p.canRunawayNow());
  }
  p.startRunaway();
  CHECK_EQ((int)p.ceremony, (int)CER_NONE);
  CHECK(!p.isEgg());
  CHECK_EQ((int)p.speciesId, 4);
}

TEST(forever, gammel_romning_i_save_ryddes_pent) {
  Pet p;
  mk(p, 4, 10);
  p.markSave(); p.flushSave();
  Preferences pr;
  pr.begin("tamapoke", false);
  pr.putUChar("lend", CER_RUNAWAY);
  pr.end();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.lastEnd, (int)CER_NONE);
  CHECK_EQ((int)q.ceremony, (int)CER_NONE);
  CHECK_EQ((int)q.speciesId, 4);
}

// ---------------- 3-dagers Mystery Egg (rett i Party / Box) ----------------
static void addAndActivateEgg(Pet &p, int16_t sp) {
  p.setClock(T0);
  CHECK_EQ((int)p.addMysteryEgg(sp), (int)Pet::EGG_PARTY);
  int slot = -1;
  for (int i = 0; i < PARTY_SIZE; i++) if (monIsMysteryEgg(p.party[i])) slot = i;
  CHECK(slot >= 0);
  p.party[slot].eggShiny = false;
  CHECK(p.setActive((uint8_t)slot));
}

TEST(eggbag, egg_gar_rett_i_party_uten_a_bytte_aktiv) {
  Pet p;
  mk(p, 25, 10);
  uint8_t bagBefore = p.itemCount();
  CHECK_EQ((int)p.addMysteryEgg(), (int)Pet::EGG_PARTY);
  CHECK_EQ((int)p.partyCount(), 2);
  CHECK_EQ((int)p.speciesId, 25);  // aktiv Pokémon er fortsatt Pikachu
  CHECK_EQ((int)p.itemCount(), (int)bagBefore);  // ikke i Item Bag
  CHECK(monIsMysteryEgg(p.party[1]));
  CHECK(isEggExclusive(p.party[1].eggTarget));
  CHECK_EQ(p.party[1].xp, (uint32_t)(3u * 86400));
  p.markSave(); p.flushSave();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.partyCount(), 2);
  CHECK_EQ((int)q.speciesId, 25);
  CHECK(monIsMysteryEgg(q.party[1]));
  CHECK_EQ(q.party[1].xp, (uint32_t)(3u * 86400));
}

TEST(eggbag, egg_gar_til_boks_nar_party_er_fullt) {
  Pet p;
  mk(p, 25, 10);
  while (p.partyCount() < PARTY_SIZE) p.addCaught(16, 5, false);
  uint16_t b0 = p.boxCount();
  CHECK_EQ((int)p.addMysteryEgg(133), (int)Pet::EGG_BOX);
  CHECK_EQ((int)p.boxCount(), (int)b0 + 1);
  CHECK_EQ((int)p.speciesId, 25);  // bytter ikke aktiv
  int idx = -1;
  for (int i = 0; i < BOX_SLOTS; i++) if (monIsMysteryEgg(p.boxMons[i])) idx = i;
  CHECK(idx >= 0);
  CHECK_EQ((int)p.boxMons[idx].eggTarget, 133);
  CHECK_EQ(p.boxMons[idx].xp, (uint32_t)(3u * 86400));
}

TEST(eggbag, fullt_party_og_boks_faller_tilbake_til_vanlig_item) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  mk(p, 25, 10);
  while (p.partyCount() < PARTY_SIZE) p.addCaught(16, 5, false);
  for (int i = 0; i < BOX_SLOTS; i++) p.boxMons[i].speciesId = 19;
  CHECK_EQ((int)p.addMysteryEgg(), (int)Pet::EGG_NONE);
  randomSeed(42);
  for (int d = 0; d < 40; d++) {
    p.setClock(T0 + (uint32_t)d * 86400);
    uint8_t k = 0, pl = 0;
    CHECK(p.claimDailyItem(k, pl));
    CHECK(k != Pet::LOOT_EGG);
    CHECK(k != Pet::LOOT_NONE);
    p.bagCandy = 0;
    memset(p.bagStones, 0, sizeof(p.bagStones));
    memset(p.bagTm, 0, sizeof(p.bagTm));
  }
}

TEST(eggbag, gammel_begg_migreres_til_party) {
  Pet p;
  mk(p, 25, 10);
  p.markSave(); p.flushSave();
  struct LegacyBagEgg { uint32_t secsLeft; int16_t species; uint8_t shiny; uint8_t pad; };
  LegacyBagEgg leg[3] = {};
  leg[0] = { 123456u, 147, 0, 0 };
  Preferences pr;
  pr.begin("tamapoke", false);
  pr.putBytes("begg", leg, sizeof(leg));
  pr.end();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.partyCount(), 2);
  CHECK(monIsMysteryEgg(q.party[1]));
  CHECK_EQ((int)q.party[1].eggTarget, 147);
  CHECK_EQ(q.party[1].xp, (uint32_t)123456u);
  // andre oppstart skal ikke duplisere egget
  Pet r;
  r.begin();
  CHECK_EQ((int)r.partyCount(), 2);
}

TEST(eggbag, startegget_er_ikke_mystery_egg) {
  mockNvsReset();
  Pet p;
  p.begin();
  CHECK(p.isEgg());
  CHECK(!p.isMysteryEgg());
}

TEST(eggbag, trykk_klekker_ikke_mystery_egg) {
  Pet p;
  mk(p, 25, 10);
  addAndActivateEgg(p, 133);
  CHECK(p.isMysteryEgg());
  CHECK(!p.canEvolveNow());
  p.eggTap(); p.eggTap(); p.eggTap();
  CHECK(p.isMysteryEgg());
}

TEST(eggbag, aktivt_egg_teller_ned_live_uten_forfall) {
  Pet p;
  mk(p, 25, 10);
  addAndActivateEgg(p, 133);
  uint8_t f = p.fullness, j = p.joy, h = p.hygiene;
  for (int i = 0; i < 60; i++) { mockAdvanceMillis(60000); p.update(millis()); }
  CHECK_EQ(p.mysteryEggSecsLeft(), (uint32_t)(3u * 86400 - 3600));
  CHECK_EQ((int)p.fullness, (int)f);
  CHECK_EQ((int)p.joy, (int)j);
  CHECK_EQ((int)p.hygiene, (int)h);
}

TEST(eggbag, aktivt_egg_teller_ned_med_rtc_innhenting) {
  Pet p;
  mk(p, 25, 10);
  addAndActivateEgg(p, 133);
  p.setClock(T0);
  p.syncClock(T0 + 86400);  // skjerm av / dvale i 1 døgn
  CHECK(p.isMysteryEgg());
  CHECK_EQ(p.mysteryEggSecsLeft(), (uint32_t)(2u * 86400));
}

TEST(eggbag, pauser_pa_benken_og_fortsetter_ved_bytte) {
  Pet p;
  mk(p, 25, 10);
  addAndActivateEgg(p, 133);
  for (int i = 0; i < 30; i++) { mockAdvanceMillis(60000); p.update(millis()); }
  uint32_t left = p.mysteryEggSecsLeft();
  CHECK_EQ(left, (uint32_t)(3u * 86400 - 1800));
  CHECK(p.setActive(0));  // tilbake til Pikachu
  CHECK_EQ((int)p.speciesId, 25);
  for (int i = 0; i < 120; i++) { mockAdvanceMillis(60000); p.update(millis()); }
  p.setClock(T0 + 100);
  p.syncClock(T0 + 100 + 2u * 86400);
  CHECK(monIsMysteryEgg(p.party[1]));
  CHECK_EQ(p.party[1].xp, left);  // benk: pauset
  CHECK(p.setActive(1));
  CHECK_EQ(p.mysteryEggSecsLeft(), left);  // fortsetter der den slapp
  p.mysteryEggElapse(left - 60);
  CHECK(p.isMysteryEgg());
  mockAdvanceMillis(60000); p.update(millis());
  CHECK(!p.isEgg());
  CHECK_EQ((int)p.speciesId, 133);
}

TEST(eggbag, pauser_i_pc_boksen) {
  Pet p;
  mk(p, 25, 10);
  addAndActivateEgg(p, 147);
  uint32_t left = p.mysteryEggSecsLeft();
  uint16_t b0 = p.boxCount();
  CHECK(p.depositActive());
  CHECK_EQ((int)p.boxCount(), (int)b0 + 1);
  CHECK_EQ((int)p.speciesId, 25);
  int idx = -1;
  for (int i = 0; i < BOX_SLOTS; i++) if (monIsMysteryEgg(p.boxMons[i])) idx = i;
  CHECK(idx >= 0);
  p.setClock(T0 + 10);
  p.syncClock(T0 + 10 + 3u * 86400);
  for (int i = 0; i < 90; i++) { mockAdvanceMillis(60000); p.update(millis()); }
  CHECK_EQ(p.boxMons[idx].xp, left);
  CHECK(p.withdrawBox((uint16_t)idx));
  int s = -1;
  for (int i = 0; i < PARTY_SIZE; i++) if (monIsMysteryEgg(p.party[i])) s = i;
  CHECK(s >= 0);
  CHECK(p.setActive((uint8_t)s));
  CHECK_EQ(p.mysteryEggSecsLeft(), left);
}

TEST(eggbag, klekkes_ved_0_til_lv5_og_lagres) {
  Pet p;
  mk(p, 25, 10);
  addAndActivateEgg(p, 133);
  p.setClock(T0);
  p.syncClock(T0 + 3u * 86400);  // akkurat 72 t som aktiv
  CHECK(!p.isEgg());
  CHECK_EQ((int)p.speciesId, 133);
  CHECK_EQ((int)p.level(), 5);
  const Mon &m = p.party[p.active];
  CHECK_EQ((int)m.speciesId, 133);
  CHECK_EQ((int)Pet::monLevel(m), 5);
  CHECK_EQ((int)monFriendship(m), 70);
  CHECK(m.pp[0] > 0);  // Lv 5-moves (Tackle har id 0)
  CHECK(m.curHp > 0);
  CHECK(p.isRegistered(133));
  int16_t hs = 0;
  CHECK(p.takeMysteryHatch(hs));
  CHECK_EQ((int)hs, 133);
  Pet q;
  q.begin();  // lagret straks
  CHECK_EQ((int)q.party[q.active].speciesId, 133);
  CHECK(!q.isEgg());
}


TEST(eggbag, egg_arter_er_eksklusive_og_mew_er_sjelden) {
  Pet p;
  mk(p, 25, 10);
  randomSeed(7);
  int mew = 0;
  std::set<int> seen;
  for (int i = 0; i < 4000; i++) {
    int16_t s = p.pickBagEggSpecies();
    CHECK(isEggExclusive(s));
    if (s == 151) mew++;
    seen.insert(s);
  }
  CHECK((int)seen.size() == (int)EGG_EXCLUSIVE_N);
  CHECK_RANGE(mew, 20, 110);  // ~1.5 %
}

TEST(eggbag, item_hunt_15_prosent_egg_og_maks_1_per_dag) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  mk(p, 25, 10);
  randomSeed(11);
  int seen[16] = { 0 };
  const int N = 2000;
  for (int d = 0; d < N; d++) {
    p.setClock(T0 + (uint32_t)d * 86400);
    uint8_t k, pl;
    CHECK(p.claimDailyItem(k, pl));
    uint8_t k2, pl2;
    CHECK(!p.claimDailyItem(k2, pl2));  // maks 1 per norsk dag
    if (k == Pet::LOOT_EGG) CHECK(pl == Pet::EGG_PARTY);
    if (k < 16) seen[k]++;
    p.bagCandy = 0;
    memset(p.bagStones, 0, sizeof(p.bagStones));
    memset(p.bagTm, 0, sizeof(p.bagTm));
    for (int i = 1; i < PARTY_SIZE; i++) p.party[i].speciesId = MON_EMPTY;
    p.boxClear();
  }
  CHECK_RANGE(seen[Pet::LOOT_EGG] * 100 / N, 12, 18);
  CHECK_RANGE(seen[Pet::LOOT_STONE] * 100 / N, 31, 39);
  CHECK_RANGE(seen[Pet::LOOT_TM] * 100 / N, 26, 34);
  CHECK_RANGE(seen[Pet::LOOT_CANDY] * 100 / N, 16, 24);
  CHECK_EQ(seen[Pet::LOOT_POTION], 0);
}

// ---------------- ville steder ----------------
TEST(wild, alle_seks_steder_har_mange_arter) {
  for (uint8_t b = 0; b < 6; b++) {
    std::set<int> s;
    for (uint32_t r = 0; r < 20000; r++) {
      Battler w = {};
      battlerMakeWild(w, 40, r, b, (r & 1) != 0);
      s.insert(w.species);
    }
    CHECK_MSG(s.size() >= 12, std::string("for få arter i ") + battleBiomeName(b));
  }
}

TEST(wild, egg_eksklusive_finnes_aldri_i_villkamp) {
  for (uint8_t b = 0; b < 6; b++)
    for (uint16_t lv : { 3, 20, 45, 70 })
      for (uint32_t r = 0; r < 5000; r++) {
        Battler w = {};
        battlerMakeWild(w, lv, r * 7919u, b, (r & 2) != 0);
        CHECK_MSG(!isEggExclusive(w.species), std::string("egg-art i villkamp: ") + DEX_TBL[w.species].name);
      }
}

TEST(wild, alle_151_er_oppnaelige) {
  bool reach[152] = { false };
  uint8_t buf[16];
  for (uint8_t b = 0; b < 6; b++)
    for (int nt = 0; nt < 2; nt++)
      for (int sp = 0; sp < 2; sp++) {
        uint8_t n = battleWildSpecies(b, nt, sp, buf, sizeof(buf));
        for (uint8_t i = 0; i < n; i++) reach[buf[i]] = true;
      }
  for (uint8_t i = 0; i < EGG_EXCLUSIVE_N; i++) reach[EGG_EXCLUSIVE[i]] = true;
  // nivå-evolusjon, steiner og Link Trade
  for (int pass = 0; pass < 5; pass++)
    for (int d = 1; d <= 151; d++) {
      if (!reach[d]) continue;
      if (DEX_TBL[d].evolvesTo && DEX_TBL[d].evolvesTo <= 151) reach[DEX_TBL[d].evolvesTo] = true;
      for (uint8_t st = 1; st <= 5; st++) {
        int16_t t = Pet::stoneTarget(d, st);
        if (t >= 1 && t <= 151) reach[t] = true;
      }
    }
  int miss = 0;
  for (int d = 1; d <= 151; d++)
    if (!reach[d]) { miss++; CHECK_MSG(false, std::string("kan ikke fås: ") + DEX_TBL[d].name); }
  CHECK_EQ(miss, 0);
}

TEST(wild, niva_skalerer_mykt_rundt_spilleren) {
  for (uint8_t b = 0; b < 6; b++)
    for (uint32_t r = 0; r < 3000; r++) {
      if ((r * 31u) % 100 == 7) continue;  // 1 %-poolen sjekkes under
      Battler w = {};
      battlerMakeWild(w, 35, r * 31u, b, false);
      CHECK_RANGE((int)w.level, 32, 38);
      battlerMakeWild(w, 5, r * 31u, b, false);
      CHECK_RANGE((int)w.level, 2, 8);
    }
  Battler l = {};
  battlerMakeWild(l, 20, 7, 3, false);  // 1 %: Moltres
  CHECK_RANGE((int)l.level, 20, 25);
}

TEST(wild, lavt_niva_gir_forform) {
  for (uint32_t r = 0; r < 4000; r++) {
    if (r % 100 == 7) continue;
    Battler w = {};
    battlerMakeWild(w, 6, r, 5, true);  // snø om natta, Lv ~6
    CHECK_MSG(w.species != 42 && w.species != 87 && w.species != 91 && w.species != 61,
              std::string("for utviklet for nivået: ") + DEX_TBL[w.species].name);
  }
}

TEST(wild, spesialpoolen_har_legendariske) {
  uint8_t buf[16];
  auto has = [&](uint8_t b, uint8_t sp) {
    uint8_t n = battleWildSpecies(b, false, true, buf, sizeof(buf));
    for (uint8_t i = 0; i < n; i++) if (buf[i] == sp) return true;
    return false;
  };
  CHECK(has(0, 145));  // Zapdos MEADOW
  CHECK(has(3, 146));  // Moltres VOLCANO
  CHECK(has(5, 144));  // Articuno SNOW
  CHECK(has(4, 150));  // Mewtwo PEAK
  CHECK(has(1, 130));  // Gyarados BEACH
}


// ---------------- tilfeldig reise + NVS-lagring av wildBiome ----------------
TEST(wild, tilfeldig_reise_aldri_samme_og_jevnt_fordelt) {
  int hits[6] = { 0 };
  for (uint8_t cur = 0; cur < 6; cur++) {
    int perCur[6] = { 0 };
    for (uint32_t r = 0; r < 500; r++) {
      uint8_t nxt = battlePickTravelBiome(cur, r);
      CHECK(nxt < 6);
      CHECK(nxt != cur);
      perCur[nxt]++;
      hits[nxt]++;
    }
    for (uint8_t b = 0; b < 6; b++) {
      if (b == cur) CHECK_EQ(perCur[b], 0);
      else CHECK_EQ(perCur[b], 100);  // helt jevnt fordelt på de 5 andre
    }
  }
  for (uint8_t b = 0; b < 6; b++) CHECK_EQ(hits[b], 500);
}

TEST(wild, wild_biome_lagres_og_lastes_i_nvs) {
  Pet p;
  mk(p, 25, 10);
  p.wildBiome = 5;  // SNOW
  p.markSave(); p.flushSave();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.wildBiome, 5);
  q.wildBiome = battlePickTravelBiome(q.wildBiome, 2);
  uint8_t moved = q.wildBiome;
  CHECK(moved != 5 && moved < 6);
  q.markSave(); q.flushSave();
  Pet r;
  r.begin();
  CHECK_EQ((int)r.wildBiome, (int)moved);
}

