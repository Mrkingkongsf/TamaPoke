#include "framework.h"
#include "../pet.h"
#include "../dex.h"


// ---------------- Balance: poeng i gronn sone + EXP (des. 2026) ----------------
TEST(balance, stille_i_gronn_sone_gir_poeng_utenfor_gir_ikke) {
  BalanceClock c;
  balanceClockReset(c);
  uint8_t score = 0;
  uint32_t t = 1000;
  balanceClockTick(c, t, true, score);  // forste frame starter klokka
  // star helt stille inne i gronn sone i 3 s, frames hvert 85 ms
  for (int i = 0; i < 3000 / 85; i++) { t += 85; balanceClockTick(c, t, true, score); }
  CHECK_MSG(score >= 5 && score <= 6, "ca. 1 poeng per 0,5 s inne i gront");
  uint8_t before = score;
  // 3 s utenfor gronn sone: ingen poeng
  for (int i = 0; i < 3000 / 85; i++) { t += 85; balanceClockTick(c, t, false, score); }
  CHECK_EQ((int)score, (int)before);
  // tilbake i gront, i bevegelse eller ikke: poeng igjen
  for (int i = 0; i < 2000 / 85; i++) { t += 85; balanceClockTick(c, t, true, score); }
  CHECK(score >= before + 3);
  // gamle 30 ms-vinduet bommet ofte ved 85 ms frames; naa skal 20 s i gront gi maks 40
  BalanceClock d;
  balanceClockReset(d);
  uint8_t s2 = 0;
  t = 0;
  balanceClockTick(d, t, true, s2);
  for (int i = 0; i < 20000 / 85; i++) { t += 85; balanceClockTick(d, t, true, s2); }
  CHECK(s2 >= 39 && s2 <= 40);
}

static uint32_t expectBalanceExp(Pet &p, uint8_t score) {
  uint32_t den = 400;
  uint32_t e = (uint32_t)(((uint64_t)p.xpSpanThisLevel() * score + den / 2) / den);
  return score == 0 ? 0 : (e < 1 ? 1 : e);
}

static void setLevel(Pet &p, uint16_t lv) {
  p.xp = xpToReachLevel(lv, DEX_TBL[p.speciesId].growth);
  p.pushActive();
}

TEST(balance, exp_er_ti_prosent_av_niva_spennet_skalert_etter_score) {
  // Charmander Lv1 og Lv5, Growlithe (slow) — konkret mot artens egen kurve
  struct Case { int16_t sp; uint16_t lv; } cases[] = { {4, 1}, {4, 5}, {4, 14}, {58, 14}, {58, 5} };
  for (auto &c : cases) {
    Pet p;
    mockNvsReset();
    mockSetMillis(0);
    p.begin();
    p.chooseStarter(4);
    p.eggTap(); p.eggTap(); p.eggTap();
    p.speciesId = c.sp;
    p.pushActive();
    p.party[p.active].speciesId = c.sp;
    setLevel(p, c.lv);
    CHECK_EQ((int)p.level(), (int)c.lv);
    uint32_t span = p.xpSpanThisLevel();
    CHECK(span > 0);
    uint32_t e40 = p.balanceExpFor(40);
    uint32_t e20 = p.balanceExpFor(20);
    CHECK_EQ((unsigned long)e40, (unsigned long)expectBalanceExp(p, 40));
    CHECK_EQ((unsigned long)e20, (unsigned long)expectBalanceExp(p, 20));
    CHECK_EQ((int)p.balanceExpFor(0), 0);
    // 40 poeng er ca. 10 % av spennet (avrunding), aldri bare 1 nar 10 % er storre
    if (span >= 20) {
      CHECK(e40 >= span / 10 - 1 && e40 <= span / 10 + 1);
      CHECK(e40 > 1);
      CHECK(e20 >= span / 20 - 1 && e20 <= span / 20 + 1);
    }
    // faktisk tildelt
    uint32_t before = p.xp;
    uint32_t got = p.awardBalanceExp(40);
    CHECK_EQ((unsigned long)got, (unsigned long)e40);
    CHECK_EQ((unsigned long)(p.xp - before), (unsigned long)e40);
    printf("  species %d Lv%u span %lu: score40=%lu score20=%lu\n", (int)c.sp, (unsigned)c.lv,
           (unsigned long)span, (unsigned long)e40, (unsigned long)e20);
  }
}

TEST(balance, slutt_gir_exp_og_hopper_over_egg) {
  Pet p;
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  setLevel(p, 10);
  uint32_t xp0 = p.xp;
  uint32_t got = p.awardBalanceExp(40);
  CHECK(got > 1);
  CHECK_EQ((unsigned long)(p.xp - xp0), (unsigned long)got);
  CHECK_EQ((int)p.awardBalanceExp(0), 0);
  p.flushSave();
  Pet q;
  q.begin();
  CHECK_EQ((unsigned long)q.xp, (unsigned long)p.xp);

  Pet e;
  mockNvsReset();
  e.begin();
  e.chooseStarter(4);
  CHECK(e.isEgg());
  uint32_t ex = e.xp;
  CHECK_EQ((int)e.awardBalanceExp(40), 0);
  CHECK_EQ((unsigned long)e.xp, (unsigned long)ex);
}

TEST(balance, maks_10_runder_per_dag_og_nullstilles_neste_dag) {
  Pet p;
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.lastSeenEpoch = 1797550000;  // des. 2026
  CHECK_EQ((int)p.balanceLeftToday(), 10);
  for (int i = 0; i < 10; i++) {
    CHECK_EQ((int)p.balanceLeftToday(), 10 - i);
    p.noteBalanceRun();
  }
  CHECK_EQ((int)p.balanceLeftToday(), 0);
  p.noteBalanceRun();
  CHECK_EQ((int)p.balanceLeftToday(), 0);
  // lagres over omstart
  p.flushSave();
  Pet q;
  q.begin();
  q.lastSeenEpoch = p.lastSeenEpoch;
  CHECK_EQ((int)q.balanceLeftToday(), 0);
  // neste norske kalenderdag
  q.lastSeenEpoch = p.lastSeenEpoch + 86400;
  CHECK_EQ((int)q.balanceLeftToday(), 10);
}

// ---------------- Gen 2 & 3 (386 arter, Gen 3 regler, progresjon) ----------------
#include "../battle.h"

TEST(gen23, tabell_386_og_16bit_evolusjon) {
  CHECK_EQ((int)DEX_COUNT, 386);
  CHECK_EQ((int)DEX_TBL[255].evolvesTo, 256);  // Torchic -> Combusken (>255!)
  CHECK_EQ((int)DEX_TBL[256].evolvesTo, 257);  // Combusken -> Blaziken
  CHECK_EQ((int)DEX_TBL[42].evolvesTo, 169);   // Golbat -> Crobat
  CHECK_EQ((int)DEX_TBL[95].evolvesTo, 208);   // Onix -> Steelix
  for (int d = 1; d <= DEX_COUNT; d++) {
    CHECK(DEX_TBL[d].name != nullptr && DEX_TBL[d].name[0] != 0);
    CHECK(DEX_TBL[d].type < TYPE_COUNT);
    CHECK(DEX_TBL[d].type2 == 255 || DEX_TBL[d].type2 < TYPE_COUNT);
    CHECK(DEX_TBL[d].evolvesTo <= DEX_COUNT);
  }
}

TEST(gen23, gen3_typetabell_dark_og_steel) {
  CHECK_EQ((int)TYPE_COUNT, 17);
  CHECK_EQ((int)typeMul(TYPE_GHOST, TYPE_PSYCHIC), 20);   // Gen 3: 2x (ikke 0x som Gen 1)
  CHECK_EQ((int)typeMul(TYPE_DARK, TYPE_PSYCHIC), 20);
  CHECK_EQ((int)typeMul(TYPE_DARK, TYPE_GHOST), 20);
  CHECK_EQ((int)typeMul(TYPE_PSYCHIC, TYPE_DARK), 0);
  CHECK_EQ((int)typeMul(TYPE_POISON, TYPE_STEEL), 0);
  CHECK_EQ((int)typeMul(TYPE_FIRE, TYPE_STEEL), 20);
  CHECK_EQ((int)typeMul(TYPE_ICE, TYPE_FIRE), 5);         // Gen 3: 0.5x
  CHECK_EQ((int)typeMul(TYPE_BUG, TYPE_POISON), 5);       // Gen 3: 0.5x
  CHECK_EQ((int)typeMul(TYPE_POISON, TYPE_BUG), 10);      // Gen 3: 1x
  CHECK_EQ((int)typeMul(TYPE_STEEL, TYPE_ICE), 20);
  CHECK_EQ((int)typeMul(TYPE_STEEL, TYPE_ROCK), 20);
  CHECK(gen3SpecialType(TYPE_DARK));
  CHECK(!gen3SpecialType(TYPE_STEEL));
  // SpA/SpD-splitt: Dark-move (Bite, id 6) bruker def.spd, ikke def.spa
  Battler a = {}, dLow = {}, dHigh = {};
  a.level = 30; a.spa = 100; a.type = TYPE_DARK; a.type2 = 255;
  dLow.level = 30; dLow.spa = 150; dLow.spd = 40; dLow.type = TYPE_NORMAL; dLow.type2 = 255;
  dHigh = dLow; dHigh.spd = 140;
  uint16_t dmgLow = calcDamage(a, dLow, moveDef(6), false, 10, 100);
  uint16_t dmgHigh = calcDamage(a, dHigh, moveDef(6), false, 10, 100);
  CHECK(dmgLow > dmgHigh * 2);
}

TEST(gen23, nvs_migrering_19_til_49_bytes) {
  mockNvsReset();
  {
    Preferences prefs;
    prefs.begin("tamapoke", false);
    prefs.putBool("init", true);
    prefs.putShort("dexn", 58);  // Growlithe
    uint8_t old19[19] = { 0 };
    old19[(4 - 1) >> 3] |= (uint8_t)(1u << ((4 - 1) & 7));    // Charmander #4
    old19[(58 - 1) >> 3] |= (uint8_t)(1u << ((58 - 1) & 7));  // Growlithe #58
    prefs.putBytes("dexreg", old19, 19);
    prefs.putBytes("dexsh", old19, 19);
    prefs.end();
  }
  Pet p;
  p.begin();
  CHECK(p.isRegistered(4));
  CHECK(p.isRegistered(58));
  CHECK(p.isShinyRegistered(58));
  CHECK(!p.isRegistered(152));
  CHECK(!p.isRegistered(386));
}

TEST(gen23, progresjon_kanto_johto_hoenn_og_kryssgen_evolusjon) {
  mockNvsReset();
  Pet p;
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.sleeping = false;
  p.fullness = p.joy = p.energy = p.hygiene = 90;

  CHECK(!p.johtoUnlocked());
  CHECK(!p.hoennUnlocked());
  CHECK_EQ((int)p.dexCap(), 151);
  CHECK(!p.setRegion(1));
  CHECK(!p.setRegion(2));

  // Golbat (42) med hoyt vennskap kan IKKE utvikles til Crobat (169) for Johto er opplast
  p.speciesId = 42;
  p.pushActive();
  monSetFriendship(p.party[p.active], 200);
  CHECK(!p.canEvolveNow());

  // Sla 7 Kanto-gym -> fortsatt last
  for (uint8_t g = 0; g < 7; g++) CHECK_EQ((int)p.markGymWon(0, g), 0);
  CHECK(!p.johtoUnlocked());
  // 8. Kanto-gym -> Johto opplast!
  CHECK_EQ((int)p.markGymWon(0, 7), 1);
  CHECK(p.johtoUnlocked());
  CHECK(!p.hoennUnlocked());
  CHECK_EQ((int)p.dexCap(), 251);
  CHECK(p.setRegion(1));
  CHECK(!p.setRegion(2));
  // Na kan Golbat utvikle seg til Crobat (169)!
  CHECK(p.canEvolveNow());
  p.evolve();
  CHECK_EQ((int)p.speciesId, 169);

  // Sla alle 8 Johto-gym -> Hoenn opplast!
  for (uint8_t g = 0; g < 7; g++) CHECK_EQ((int)p.markGymWon(1, g), 0);
  CHECK_EQ((int)p.markGymWon(1, 7), 2);
  CHECK(p.hoennUnlocked());
  CHECK_EQ((int)p.dexCap(), 386);
  CHECK(p.setRegion(2));

  // Overlever omstart
  p.flushSave();
  Pet q;
  q.begin();
  CHECK(q.johtoUnlocked());
  CHECK(q.hoennUnlocked());
  CHECK_EQ((int)q.region, 2);
  CHECK_EQ((int)q.dexCap(), 386);
}

TEST(gen23, regionale_villkamper_egg_og_gym) {
  int16_t buf[10];
  for (uint8_t b = 0; b < 6; b++) {
    uint8_t n0 = battleWildSpecies16(b, false, false, buf, 10, 0);
    for (uint8_t i = 0; i < n0; i++) CHECK(buf[i] >= 1 && buf[i] <= 151);
    uint8_t n1 = battleWildSpecies16(b, false, false, buf, 10, 1);
    for (uint8_t i = 0; i < n1; i++) CHECK(buf[i] >= 152 && buf[i] <= 251);
    uint8_t n2 = battleWildSpecies16(b, false, false, buf, 10, 2);
    for (uint8_t i = 0; i < n2; i++) CHECK(buf[i] >= 252 && buf[i] <= 386);
  }
  // 24 gym har gyldige lag og moves
  for (uint8_t r = 0; r < 3; r++) {
    for (uint8_t g = 0; g < 8; g++) {
      Battler team[6];
      uint8_t n = 0;
      battlerMakeGym(team, &n, g, r);
      CHECK(n >= 1 && n <= 6);
      CHECK(battleGymLeader(g, r)[0] != 0);
      for (uint8_t i = 0; i < n; i++) {
        CHECK(team[i].species >= 1 && team[i].species <= DEX_COUNT);
        CHECK(team[i].hpMax > 0);
      }
    }
  }
  // Regionale Mystery Eggs
  mockNvsReset();
  Pet p;
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.gymBits = 0xFF;
  p.gymBits2 = 0xFF;
  p.setRegion(1);
  for (int k = 0; k < 20; k++) {
    int16_t sp = p.pickBagEggSpecies();
    CHECK(sp >= 152 && sp <= 251);
  }
  p.setRegion(2);
  for (int k = 0; k < 20; k++) {
    int16_t sp = p.pickBagEggSpecies();
    CHECK(sp >= 252 && sp <= 386);
  }
}
