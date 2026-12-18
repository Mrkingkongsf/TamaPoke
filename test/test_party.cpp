#include "framework.h"
#include "shim/Arduino.h"
#include "../pet.h"
#include "../dex.h"
#include "../battle.h"

static void hatchStarter(Pet &p, int16_t dex) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  if (p.awaitingStarter()) p.chooseStarter(dex);
  p.eggTap(); p.eggTap(); p.eggTap();
}

TEST(party, empieza_con_un_solo_huevo) {
  mockNvsReset();
  Pet p;
  p.begin();
  CHECK_EQ(p.partyCount(), (uint8_t)1);
  CHECK(p.emptySlot() >= 0);
  CHECK(p.isEgg());
}

TEST(party, cabe_un_segundo_y_el_resto_va_a_la_caja) {
  Pet p;
  hatchStarter(p, 4);
  CHECK_EQ(p.hatchedCount(), (uint8_t)1);
  CHECK(p.addCaught(16, 5, false));
  CHECK(p.setActive(1));
  CHECK_EQ(p.speciesId, (int16_t)16);
  CHECK(p.setActive(0));
  CHECK_EQ(p.speciesId, (int16_t)4);
  for (int i = 0; i < PARTY_SIZE && p.emptySlot() >= 0; i++)
    CHECK(p.addCaught(25, 5, false));
  CHECK_EQ(p.partyCount(), (uint8_t)PARTY_SIZE);
  CHECK(p.addCaught(143, 10, false));
  CHECK_EQ(p.boxCount(), (uint16_t)1);
  CHECK_EQ(p.boxMons[0].speciesId, (int16_t)143);
}

TEST(party, soltar_empieza_la_ceremonia) {
  Pet p;
  hatchStarter(p, 4);
  p.release();
  CHECK_EQ(p.ceremony, (uint8_t)CER_RELEASE);
  CHECK_EQ(p.speciesId, (int16_t)4);
  CHECK_EQ(p.hatchedCount(), (uint8_t)1);
}

TEST(party, persistencia_de_una) {
  {
    Pet p;
    hatchStarter(p, 4);
    p.flushSave();
  }
  Pet q;
  q.begin();
  CHECK_EQ(q.hatchedCount(), (uint8_t)1);
  CHECK_EQ(q.speciesId, (int16_t)4);
}

TEST(evo, pikachu_trenger_thunder_stone) {
  Pet p;
  hatchStarter(p, 25);
  p.xp = xpToReachLevel(30, DEX_TBL[p.speciesId].growth);
  p.fullness = p.joy = p.energy = p.hygiene = 80;
  CHECK(!p.canEvolveNow());  // des. 2026: ingen stein-evolusjon uten stein
  p.bagStones[STONE_THUNDER] = 1;
  CHECK_EQ((int)p.useStone(STONE_THUNDER), (int)Pet::ITEM_OK);
  CHECK_EQ(p.speciesId, (int16_t)26);
}

TEST(battle, dual_volador_resiste_planta) {
  uint8_t m = typeMul2(TYPE_GRASS, TYPE_FIRE, TYPE_FLYING);
  CHECK_MSG(m < 10, "charizard planta no es super");
}

TEST(trade, apply_flag_evoluciona_haunter) {
  Pet p;
  hatchStarter(p, 93);
  p.applyTradeFlag();
  CHECK_EQ(p.speciesId, (int16_t)94);
}
