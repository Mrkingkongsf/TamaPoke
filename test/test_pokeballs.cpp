#include "framework.h"
#include "shim/Arduino.h"
#include "../pet.h"
#include "../dex.h"
#include "../battle.h"
#include "../pokeballs.h"
#include "../clockzone.h"

static void setupPet(Pet &p, int16_t sp = 25, uint16_t lv = 20) {
  mockNvsReset();
  mockSetMillis(0);
  p = Pet();
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.speciesId = sp;
  p.xp = xpToReachLevel(lv, DEX_TBL[sp].growth);
  p.careMistakes = 0;
  p.fullness = 90; p.joy = 90; p.energy = 90; p.hygiene = 90;
  p.sleeping = false;
  p.ceremony = CER_NONE;
  p.pushActive();
  p.healParty();
}

static uint32_t osloTs(int d, int h, int m) { return clockCivilEpoch(2026, 12, d, h, m, 0) - 3600; }

TEST(pokeballs, bulbapedia_gen3_multipliers) {
  CHECK_EQ((int)calcBallCatchMult10(BALL_POKE, 25, 10, 25, 20, 70, false, 0, false, 0), 10);
  CHECK_EQ((int)calcBallCatchMult10(BALL_GREAT, 25, 10, 25, 20, 70, false, 0, false, 0), 15);
  CHECK_EQ((int)calcBallCatchMult10(BALL_ULTRA, 25, 10, 25, 20, 70, false, 0, false, 0), 20);
  CHECK_EQ((int)calcBallCatchMult10(BALL_MASTER, 150, 70, 25, 20, 70, false, 0, false, 0), 255);

  // Net Ball: 3x Water/Bug
  CHECK_EQ((int)calcBallCatchMult10(BALL_NET, 7, 10, 25, 20, 70, false, 0, false, 0), 30);
  CHECK_EQ((int)calcBallCatchMult10(BALL_NET, 10, 10, 25, 20, 70, false, 0, false, 0), 30);
  CHECK_EQ((int)calcBallCatchMult10(BALL_NET, 25, 10, 25, 20, 70, false, 0, false, 0), 10);

  // Dive Ball: 3.5x Beach(1)
  CHECK_EQ((int)calcBallCatchMult10(BALL_DIVE, 7, 10, 25, 20, 70, false, 1, false, 0), 35);
  CHECK_EQ((int)calcBallCatchMult10(BALL_DIVE, 7, 10, 25, 20, 70, false, 0, false, 0), 10);

  // Nest Ball: max(1, (40 - level) / 10)
  CHECK_EQ((int)calcBallCatchMult10(BALL_NEST, 16, 10, 25, 20, 70, false, 0, false, 0), 30);
  CHECK_EQ((int)calcBallCatchMult10(BALL_NEST, 16, 20, 25, 20, 70, false, 0, false, 0), 20);
  CHECK_EQ((int)calcBallCatchMult10(BALL_NEST, 16, 35, 25, 20, 70, false, 0, false, 0), 10);

  // Repeat Ball: 3x owned in Pokedex
  CHECK_EQ((int)calcBallCatchMult10(BALL_REPEAT, 25, 10, 25, 20, 70, true, 0, false, 0), 30);
  CHECK_EQ((int)calcBallCatchMult10(BALL_REPEAT, 25, 10, 25, 20, 70, false, 0, false, 0), 10);

  // Timer Ball: min(4, 1 + 0.3 * turns)
  CHECK_EQ((int)calcBallCatchMult10(BALL_TIMER, 25, 10, 25, 20, 70, false, 0, false, 0), 10);
  CHECK_EQ((int)calcBallCatchMult10(BALL_TIMER, 25, 10, 25, 20, 70, false, 0, false, 5), 25);
  CHECK_EQ((int)calcBallCatchMult10(BALL_TIMER, 25, 10, 25, 20, 70, false, 0, false, 15), 40);

  // Dusk Ball: 3.5x night or Volcano(3)/Peak(4)
  CHECK_EQ((int)calcBallCatchMult10(BALL_DUSK, 25, 10, 25, 20, 70, false, 0, true, 0), 35);
  CHECK_EQ((int)calcBallCatchMult10(BALL_DUSK, 25, 10, 25, 20, 70, false, 3, false, 0), 35);
  CHECK_EQ((int)calcBallCatchMult10(BALL_DUSK, 25, 10, 25, 20, 70, false, 0, false, 0), 10);

  // Quick Ball: 4x turn 0
  CHECK_EQ((int)calcBallCatchMult10(BALL_QUICK, 25, 10, 25, 20, 70, false, 0, false, 0), 40);
  CHECK_EQ((int)calcBallCatchMult10(BALL_QUICK, 25, 10, 25, 20, 70, false, 0, false, 1), 10);

  // Fast Ball: 4x Base Speed >= 100
  CHECK_EQ((int)calcBallCatchMult10(BALL_FAST, 101, 20, 25, 20, 70, false, 0, false, 0), 40);
  CHECK_EQ((int)calcBallCatchMult10(BALL_FAST, 143, 20, 25, 20, 70, false, 0, false, 0), 10);

  // Level Ball: 8x / 4x / 2x / 1x
  CHECK_EQ((int)calcBallCatchMult10(BALL_LEVEL, 16, 10, 25, 40, 70, false, 0, false, 0), 80);
  CHECK_EQ((int)calcBallCatchMult10(BALL_LEVEL, 16, 10, 25, 20, 70, false, 0, false, 0), 40);
  CHECK_EQ((int)calcBallCatchMult10(BALL_LEVEL, 16, 10, 25, 15, 70, false, 0, false, 0), 20);
  CHECK_EQ((int)calcBallCatchMult10(BALL_LEVEL, 16, 20, 25, 20, 70, false, 0, false, 0), 10);

  // Moon Ball: 4x Moon Stone lines
  CHECK_EQ((int)calcBallCatchMult10(BALL_MOON, 35, 10, 25, 20, 70, false, 0, false, 0), 40);
  CHECK_EQ((int)calcBallCatchMult10(BALL_MOON, 300, 10, 25, 20, 70, false, 0, false, 0), 40);
  CHECK_EQ((int)calcBallCatchMult10(BALL_MOON, 25, 10, 25, 20, 70, false, 0, false, 0), 10);

  // Love Ball: 4x same evo line, 2x friendship>=180
  CHECK_EQ((int)calcBallCatchMult10(BALL_LOVE, 26, 20, 25, 20, 70, false, 0, false, 0), 40);
  CHECK_EQ((int)calcBallCatchMult10(BALL_LOVE, 16, 20, 25, 20, 200, false, 0, false, 0), 20);
  CHECK_EQ((int)calcBallCatchMult10(BALL_LOVE, 16, 20, 25, 20, 70, false, 0, false, 0), 10);

  // Heavy Ball: 3x Rock/Steel or bHp>=100
  CHECK_EQ((int)calcBallCatchMult10(BALL_HEAVY, 95, 20, 25, 20, 70, false, 0, false, 0), 30);
  CHECK_EQ((int)calcBallCatchMult10(BALL_HEAVY, 143, 20, 25, 20, 70, false, 0, false, 0), 30);
  CHECK_EQ((int)calcBallCatchMult10(BALL_HEAVY, 25, 20, 25, 20, 70, false, 0, false, 0), 10);

  // Friend 1x, Luxury 1.2x
  CHECK_EQ((int)calcBallCatchMult10(BALL_FRIEND, 25, 20, 25, 20, 70, false, 0, false, 0), 10);
  CHECK_EQ((int)calcBallCatchMult10(BALL_LUXURY, 25, 20, 25, 20, 70, false, 0, false, 0), 12);
}

TEST(pokeballs, master_ball_gym_max3_and_100pct_catch) {
  Pet p;
  setupPet(p, 25, 50);
  CHECK(!p.canCraftBall(BALL_MASTER));
  CHECK(p.grantGymMasterBall(0));
  CHECK(!p.grantGymMasterBall(0));
  CHECK(p.grantGymMasterBall(1));
  CHECK(p.grantGymMasterBall(2));
  CHECK(!p.grantGymMasterBall(2));
  CHECK_EQ((int)p.ballCount(BALL_MASTER), 3);

  battleStartWild(p, 4);
  gBattle.b.species = 150;
  gBattle.b.hp = gBattle.b.hpMax;
  gBattle.phase = BP_CMD;
  CHECK(battleThrowBall(BALL_MASTER, p));
  CHECK_EQ((int)gBattle.phase, (int)BP_WIN);
  CHECK_EQ((int)p.ballCount(BALL_MASTER), 2);
}

TEST(pokeballs, friend_and_luxury_catch_effects) {
  Pet p;
  setupPet(p, 25, 20);
  uint8_t s1 = p.addCaught(16, 10, false, BALL_FRIEND);
  CHECK_EQ(s1, (uint8_t)1);  // party
  CHECK_EQ((int)monFriendship(p.party[1]), 200);

  uint8_t s2 = p.addCaught(19, 10, false, BALL_LUXURY);
  CHECK_EQ(s2, (uint8_t)1);  // party
  CHECK_EQ((int)monFriendship(p.party[2]), 120);
  CHECK_EQ((int)p.careSnap[2].joy, 100);
}

TEST(pokeballs, craft_recipes_and_forage_daily_cap) {
  Pet p;
  setupPet(p, 25, 20);
  CHECK(p.canCraftBall(BALL_POKE));
  CHECK(!p.canCraftBall(BALL_ULTRA));
  uint8_t u1 = BALL_TBL[BALL_ULTRA].ing1, u2 = BALL_TBL[BALL_ULTRA].ing2;
  p.addIngredient(u1, 1);
  p.addIngredient(u2, 1);
  CHECK(p.canCraftBall(BALL_ULTRA));
  uint8_t made = p.craftBallResult(BALL_ULTRA, 6);
  CHECK_EQ((int)made, 3);
  CHECK_EQ((int)p.ballCount(BALL_ULTRA), 3);
  CHECK_EQ((int)p.ingBag[u1], 0);
  CHECK_EQ((int)p.ingBag[u2], 0);

  // FORAGE maks 10 per norsk døgn
  p.syncClock(osloTs(18, 12, 0));
  CHECK_EQ((int)p.forageLeftToday(), 10);
  uint8_t loot[4];
  for (int i = 0; i < 10; i++) {
    uint8_t n = p.forageResult(6, 0, loot, 4);
    CHECK(n >= 1);
  }
  CHECK_EQ((int)p.forageLeftToday(), 0);
  CHECK_EQ((int)p.forageResult(6, 0, loot, 4), 0);
  p.syncClock(osloTs(19, 0, 5));
  CHECK_EQ((int)p.forageLeftToday(), 10);

  uint8_t tl[2];
  CHECK(p.travelLoot(2, tl, 2) >= 1);
}

TEST(pokeballs, nvs_backwards_compat_old_save) {
  Pet p;
  setupPet(p, 25, 20);
  uint8_t basePoke = p.ballCount(BALL_POKE);
  p.addBall(BALL_POKE, 7);
  p.addBall(BALL_QUICK, 4);
  p.addIngredient(ING_SHADOW_DUST, 3);
  p.flushSave();

  {
    Pet p2;
    p2.begin();
    CHECK_EQ((int)p2.ballCount(BALL_POKE), (int)(basePoke + 7));
    CHECK_EQ((int)p2.bagBalls, (int)(basePoke + 7));
    CHECK_EQ((int)p2.ballCount(BALL_QUICK), 4);
    CHECK_EQ((int)p2.ingBag[ING_SHADOW_DUST], 3);
  }
  {
    Preferences pr;
    pr.begin("tamapoke", false);
    pr.remove("bbag");
    pr.putUChar("balls", 9);
    pr.end();
    Pet p3;
    p3.begin();
    CHECK_EQ((int)p3.ballCount(BALL_POKE), 9);
    CHECK_EQ((int)p3.bagBalls, 9);
  }
}

TEST(evolution_lock, strict_gen_lock_all_paths) {
  Pet p;
  // 1. Gloom + Sun Stone -> Bellossom (#182) blokkert før Johto
  setupPet(p, 44, 25);
  p.gymBits = 0;
  p.bagStones[STONE_SUN] = 2;
  CHECK_EQ((int)p.partySlotForStone(STONE_SUN), -1);
  CHECK_EQ((int)p.useStone(STONE_SUN), (int)Pet::ITEM_CANT);
  CHECK_EQ((int)p.speciesId, 44);
  CHECK_EQ((int)p.bagStones[STONE_SUN], 2);
  p.bagStones[STONE_LEAF] = 1;
  CHECK_EQ((int)p.partySlotForStone(STONE_LEAF), 0);
  p.gymBits = 0xFF;
  CHECK_EQ((int)p.partySlotForStone(STONE_SUN), 0);
  CHECK_EQ((int)p.useStone(STONE_SUN), (int)Pet::ITEM_OK);
  CHECK_EQ((int)p.speciesId, 182);

  // 2. Eevee vennskap -> Espeon/Umbreon blokkert før Johto
  setupPet(p, 133, 20);
  p.gymBits = 0;
  monSetFriendship(p.party[p.active], 200);
  CHECK(!p.canEvolveNow());
  p.gymBits = 0xFF;
  CHECK(p.canEvolveNow());
  p.evolve();
  CHECK(p.speciesId == 196 || p.speciesId == 197);

  // 3. Golbat (#42) vennskap -> Crobat (#169) blokkert før Johto
  setupPet(p, 42, 30);
  p.gymBits = 0;
  monSetFriendship(p.party[p.active], 200);
  CHECK(!p.canEvolveNow());
  p.gymBits = 0xFF;
  CHECK(p.canEvolveNow());

  // 4. Trade-evolusjon til Johto (Onix #95 -> Steelix #208) blokkert før Johto
  setupPet(p, 95, 25);
  p.gymBits = 0;
  p.applyTradeFlag();
  CHECK_EQ((int)p.speciesId, 95);
  p.gymBits = 0xFF;
  p.applyTradeFlag();
  CHECK_EQ((int)p.speciesId, 208);

  // 5. Clamperl (#366) trade -> Huntail/Gorebyss blokkert før Hoenn
  setupPet(p, 366, 25);
  p.gymBits = 0xFF; p.gymBits2 = 0;
  p.applyTradeFlag();
  CHECK_EQ((int)p.speciesId, 366);
  p.gymBits2 = 0xFF;
  p.applyTradeFlag();
  CHECK(p.speciesId == 367 || p.speciesId == 368);

  // 6. Nincada (#290) -> Ninjask (#291) + Shedinja (#292) i Hoenn!
  setupPet(p, 290, 20);
  p.gymBits = 0xFF; p.gymBits2 = 0xFF;
  CHECK(p.canEvolveNow());
  p.evolve();
  CHECK_EQ((int)p.speciesId, 291);
  CHECK(p.isRegistered(292));
  CHECK_EQ((int)p.party[1].speciesId, 292);
}

TEST(obtainability, all_386_pokemon_obtainable) {
  bool reach[DEX_COUNT + 1] = { false };
  int16_t buf[16];
  for (uint8_t reg = 0; reg < 3; reg++)
    for (uint8_t b = 0; b < 6; b++)
      for (int nt = 0; nt < 2; nt++)
        for (int sp = 0; sp < 2; sp++) {
          uint8_t n = battleWildSpecies16(b, nt != 0, sp != 0, buf, 16, reg);
          for (uint8_t i = 0; i < n; i++)
            if (buf[i] >= 1 && buf[i] <= DEX_COUNT) reach[buf[i]] = true;
        }
  Pet p;
  setupPet(p, 25, 20);
  p.gymBits = 0xFF; p.gymBits2 = 0xFF;
  for (uint8_t reg = 0; reg < 3; reg++) {
    p.region = reg;
    for (int i = 0; i < 6000; i++) {
      int16_t sp = p.pickBagEggSpecies();
      if (sp >= 1 && sp <= DEX_COUNT) reach[sp] = true;
    }
  }
  for (int pass = 0; pass < 5; pass++) {
    for (int d = 1; d <= DEX_COUNT; d++) {
      if (!reach[d]) continue;
      if (DEX_TBL[d].evolvesTo && DEX_TBL[d].evolvesTo <= DEX_COUNT) reach[DEX_TBL[d].evolvesTo] = true;
      for (uint8_t st = STONE_MOON; st <= STONE_SUN; st++) {
        int16_t t = Pet::stoneTarget(d, st);
        if (t >= 1 && t <= DEX_COUNT) reach[t] = true;
      }
      if (d == 133) { reach[196] = reach[197] = true; }
      if (d == 61) reach[186] = true;
      if (d == 79) reach[199] = true;
      if (d == 236) { reach[106] = reach[107] = reach[237] = true; }
      if (d == 265) { reach[266] = reach[268] = true; }
      if (d == 290) { reach[291] = reach[292] = true; }
      if (d == 366) { reach[367] = reach[368] = true; }
    }
  }
  int missing = 0;
  for (int d = 1; d <= DEX_COUNT; d++) {
    if (!reach[d]) {
      missing++;
      CHECK_MSG(false, std::string("ikke oppnåelig #") + std::to_string(d) + " " + DEX_TBL[d].name);
    }
  }
  CHECK_EQ(missing, 0);
}
