#include "framework.h"
#include "shim/Arduino.h"
#include "../battle.h"
#include "../dex.h"
#include "../pet.h"

TEST(battle, agua_es_eficaz_contra_fuego) {
  CHECK_EQ((int)typeMul(TYPE_WATER, TYPE_FIRE), 20);
  CHECK_EQ((int)typeMul(TYPE_FIRE, TYPE_WATER), 5);
  CHECK_EQ((int)typeMul(TYPE_ELECTRIC, TYPE_GROUND), 0);
  CHECK_EQ((int)typeMul(TYPE_NORMAL, TYPE_GHOST), 0);
}

TEST(battle, stab_y_eficacia_suben_el_dano) {
  Battler atk = {}, def = {};
  atk.level = 20;
  atk.atk = 80;
  atk.spa = 80;  // Water Gun is special (Gen3)
  atk.type = TYPE_WATER;
  def.def = 60;
  def.spd = 60;
  def.type = TYPE_FIRE;
  const MoveDef &gun = moveDef(12); // WATER GUN
  uint16_t n = calcDamage(atk, def, gun, false, 10, 0);
  uint16_t s = calcDamage(atk, def, gun, false, 20, 0);
  CHECK_MSG(s > n, "super eficaz tiene que hacer mas dano");
}

TEST(battle, special_usa_un_solo_stat) {
  Battler atk = {}, def = {};
  atk.level = 25;
  atk.atk = 10;
  atk.spa = 100;
  atk.type = TYPE_FIRE;
  def.def = 200;
  def.spa = 40;
  def.type = TYPE_GRASS;
  const MoveDef &ember = moveDef(9); // EMBER special
  uint16_t d = calcDamage(atk, def, ember, false, 20, 0);
  CHECK_MSG(d > 20, "special should use combined Special stat");
}

TEST(battle, roca_resiste_normal) {
  CHECK_EQ((int)typeMul(TYPE_NORMAL, TYPE_ROCK), 5);
  CHECK_EQ((int)typeMul(TYPE_FIGHTING, TYPE_ROCK), 20);
}

TEST(battle, xp_minima_y_bonus_entrenador) {
  Battler foe = {};
  foe.species = 4;
  foe.level = 16;
  uint16_t w = xpForWin(foe, false);
  uint16_t t = xpForWin(foe, true);
  CHECK_MSG(w >= 8, "xp minima");
  CHECK_MSG(t >= w, "entrenador da mas xp");
}

TEST(battle, mascota_llena_4_movimientos) {
  mockNvsReset();
  mockSetMillis(0);
  Pet p;
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  Battler b;
  battlerFromPet(b, p);
  CHECK_EQ(b.species, (int16_t)4);
  CHECK_EQ((int)b.type, (int)TYPE_FIRE);
  CHECK_MSG(b.hpMax > 0, "hp");
  CHECK_MSG(b.moves[0] || b.moves[1], "tiene movimientos");
}

TEST(battle, vill_bruker_stedets_tabell) {
  Battler b = {};
  battlerMakeWild(b, 20, 0, 0, false);
  CHECK_EQ(b.species, (int16_t)16);   // MEADOW, vanligste: Pidgey
  battlerMakeWild(b, 20, 230, 0, false);
  CHECK_EQ(b.species, (int16_t)56);   // MEADOW, slot 7: Mankey
  battlerMakeWild(b, 12, 0, 2, false);
  CHECK_EQ(b.species, (int16_t)10);   // FOREST: Caterpie
  battlerMakeWild(b, 12, 255, 4, false);
  CHECK_EQ(b.species, (int16_t)96);   // PEAK, siste slot: Drowzee
  battlerMakeWild(b, 12, 0, 1, false);
  CHECK_EQ(b.species, (int16_t)129);  // BEACH: Magikarp
}

TEST(battle, en_prosent_er_sjelden_eller_legendarisk) {
  Battler b = {};
  battlerMakeWild(b, 20, 7, 2, false);
  CHECK_EQ(b.species, (int16_t)123);  // skog: Scyther
  battlerMakeWild(b, 20, 107, 5, false);
  CHECK_EQ(b.species, (int16_t)87);   // snø: Dewgong
  battlerMakeWild(b, 20, 7, 4, false);
  CHECK_EQ(b.species, (int16_t)150);  // fjell: Mewtwo
}

TEST(battle, natt_senker_vill_niva) {
  Battler day = {}, night = {};
  battlerMakeWild(day, 20, 99, 0, false);
  battlerMakeWild(night, 20, 99, 0, true);
  CHECK_MSG(night.level < day.level,
            "natt-motstander er svakere");
}

TEST(battle, gym_har_fast_art) {
  Battler g[6] = {};
  uint8_t n = 0;
  // Kanto FRLG: Brock (Geodude 12, Onix 14) og Giovanni (Rhyhorn 45..Rhyhorn 50)
  battlerMakeGym(g, &n, 0, 0);
  CHECK_EQ(n, (uint8_t)2);
  CHECK_EQ(g[0].species, (int16_t)74);
  CHECK_EQ(g[0].level, (uint16_t)12);
  CHECK_EQ(g[1].species, (int16_t)95);
  CHECK_EQ(g[1].level, (uint16_t)14);
  battlerMakeGym(g, &n, 7, 0);
  CHECK_EQ(n, (uint8_t)5);
  CHECK_EQ(g[0].species, (int16_t)111);
  CHECK_EQ(g[4].species, (int16_t)111);
  CHECK_EQ(g[4].level, (uint16_t)50);
  // Johto GSC: Falkner (Pidgey 7, Pidgeotto 9) og Clair (3x Dragonair 37, Kingdra 40)
  battlerMakeGym(g, &n, 0, 1);
  CHECK_EQ(n, (uint8_t)2);
  CHECK_EQ(g[0].species, (int16_t)16); CHECK_EQ(g[0].level, (uint16_t)7);
  CHECK_EQ(g[1].species, (int16_t)17); CHECK_EQ(g[1].level, (uint16_t)9);
  battlerMakeGym(g, &n, 7, 1);
  CHECK_EQ(n, (uint8_t)4);
  CHECK_EQ(g[0].species, (int16_t)148); CHECK_EQ(g[0].level, (uint16_t)37);
  CHECK_EQ(g[3].species, (int16_t)230); CHECK_EQ(g[3].level, (uint16_t)40);
  // Hoenn Emerald: Roxanne (Geodude 12, Geodude 12, Nosepass 15), Winona (5), Juan (5)
  battlerMakeGym(g, &n, 0, 2);
  CHECK_EQ(n, (uint8_t)3);
  CHECK_EQ(g[2].species, (int16_t)299); CHECK_EQ(g[2].level, (uint16_t)15);
  battlerMakeGym(g, &n, 5, 2);
  CHECK_EQ(n, (uint8_t)5);
  CHECK_EQ(g[0].species, (int16_t)333); CHECK_EQ(g[1].species, (int16_t)357);
  CHECK_EQ(g[4].species, (int16_t)334); CHECK_EQ(g[4].level, (uint16_t)33);
  battlerMakeGym(g, &n, 7, 2);
  CHECK_EQ(n, (uint8_t)5);
  CHECK(strcmp(battleGymLeader(7, 2), "Juan") == 0);
  CHECK_EQ(g[0].species, (int16_t)370); CHECK_EQ(g[4].species, (int16_t)230);
  CHECK_EQ(g[4].level, (uint16_t)46);
  // Alle 24 gym-lag har gyldige arter og minst ett move med PP > 0
  for (uint8_t reg = 0; reg < 3; reg++) {
    for (uint8_t gym = 0; gym < 8; gym++) {
      battlerMakeGym(g, &n, gym, reg);
      CHECK(n >= 2 && n <= 5);
      for (uint8_t i = 0; i < n; i++) {
        CHECK(g[i].species >= 1 && g[i].species <= DEX_COUNT);
        CHECK(g[i].hpMax > 0);
        bool hasMove = false;
        for (uint8_t m = 0; m < 4; m++) if (g[i].pp[m] > 0) hasMove = true;
        CHECK(hasMove);
      }
    }
  }
}

TEST(battle, nivel_sube_con_exp_de_combate) {
  mockNvsReset();
  mockSetMillis(0);
  Pet p;
  p.begin();
  p.chooseStarter(1);
  p.eggTap(); p.eggTap(); p.eggTap();
  uint16_t lv0 = p.level();
  p.energy = 80;
  p.grantBattleXp((uint16_t)xpToReachLevel(2, DEX_TBL[p.speciesId].growth), true);
  CHECK_EQ(p.level(), (uint16_t)(lv0 + 1));
}

TEST(battle, poke_center_cura_hp_y_pp) {
  mockNvsReset();
  mockSetMillis(0);
  Pet p;
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.pushActive();
  Mon &m = p.party[p.active];
  m.curHp = 1;
  m.status = ST_BURN;
  m.pp[0] = 0;
  p.pullActive();
  p.healParty();
  p.pushActive();
  CHECK_MSG(p.party[p.active].curHp == Pet::monHp(p.party[p.active]), "HP full");
  CHECK_EQ(p.party[p.active].status, (uint8_t)0);
  CHECK_MSG(p.party[p.active].pp[0] > 0, "PP restored");
}

// ---- des. 2026: bugs fra live-testing ----
static void freshPet(Pet &p) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.energy = 90; p.fullness = 90; p.joy = 90; p.hygiene = 90;
  p.healParty();
}

TEST(battle, run_fra_villkamp_lykkes_alltid) {
  Pet p;
  freshPet(p);
  for (int i = 0; i < 40; i++) {
    battleStartWild(p, (uint8_t)(i % 4));
    CHECK_MSG(battleBusy(), "villkamp startet");
    gBattle.phase = BP_CMD;
    CHECK_MSG(battleCommand(3, p), "RUN behandlet");
    CHECK_MSG(!battleBusy(), "RUN avslutter kampen hver gang");
    p.healParty();
  }
}

TEST(battle, hp_tapt_i_kamp_vises_pa_hjemskjermen_etter_run) {
  Pet p;
  freshPet(p);
  battleStartWild(p, 0);
  gBattle.phase = BP_CMD;
  uint16_t full = gBattle.a.hp;
  CHECK_MSG(full > 4, "har HP");
  gBattle.a.hp = (uint16_t)(full - 3);  // skade på den levende kopien (ikke lagret i partyA ennå)
  battleCommand(3, p);
  CHECK_EQ((int)p.party[p.active].curHp, (int)(full - 3));
}

TEST(battle, hp_tapt_i_kamp_skrives_tilbake_ved_writeback) {
  Pet p;
  freshPet(p);
  battleStartWild(p, 1);
  gBattle.phase = BP_CMD;
  uint16_t full = gBattle.a.hp;
  gBattle.a.hp = (uint16_t)(full / 2);
  battleWriteback(p);
  battleSyncActive(p);
  battleClose();
  CHECK_EQ((int)p.party[p.active].curHp, (int)(full / 2));
  // og det overlever en lagring/omstart
  p.flushSave();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.party[q.active].curHp, (int)(full / 2));
}

// ---------------- trinn-for-trinn Speed-kamp (des. 2026) ----------------
static void setupStepBattle(uint16_t speA, uint16_t speB, uint16_t hpA, uint16_t hpB,
                            uint8_t mvA, uint8_t mvB) {
  memset(&gBattle, 0, sizeof(gBattle));
  gBattle.nA = gBattle.nB = 1;
  gBattle.iA = gBattle.iB = 0;
  gBattle.a.species = 25; gBattle.a.level = 30; gBattle.a.hp = gBattle.a.hpMax = hpA;
  gBattle.a.atk = 80; gBattle.a.def = 60; gBattle.a.spa = gBattle.a.spd = 80; gBattle.a.spe = speA;
  gBattle.a.type = TYPE_ELECTRIC; gBattle.a.type2 = 255;
  gBattle.a.moves[0] = mvA; gBattle.a.pp[0] = 30;
  strncpy(gBattle.a.nick, "PIKACHU", sizeof(gBattle.a.nick) - 1);

  gBattle.b.species = 16; gBattle.b.level = 30; gBattle.b.hp = gBattle.b.hpMax = hpB;
  gBattle.b.atk = 80; gBattle.b.def = 60; gBattle.b.spa = gBattle.b.spd = 80; gBattle.b.spe = speB;
  gBattle.b.type = TYPE_NORMAL; gBattle.b.type2 = TYPE_FLYING;
  gBattle.b.moves[0] = mvB; gBattle.b.pp[0] = 30;
  strncpy(gBattle.b.nick, "PIDGEY", sizeof(gBattle.b.nick) - 1);

  gBattle.partyA[0] = gBattle.a;
  gBattle.partyB[0] = gBattle.b;
  gBattle.moveSel = 0;
  gBattle.pendingMove = 0;
  mockSetMillis(1000);
}

TEST(battle, hoyere_speed_angriper_forst) {
  setupStepBattle(40, 120, 200, 200, 4, 4);
  battleResolveTurn();
  CHECK_EQ((int)gBattle.logCount, 2);
  CHECK_EQ((int)gBattle.log[0].actor, 1);  // raskere fiende slår først
  CHECK_EQ((int)gBattle.log[1].actor, 0);

  setupStepBattle(120, 40, 200, 200, 4, 4);
  battleResolveTurn();
  CHECK_EQ((int)gBattle.logCount, 2);
  CHECK_EQ((int)gBattle.log[0].actor, 0);  // raskere spiller slår først
  CHECK_EQ((int)gBattle.log[1].actor, 1);
}

TEST(battle, quick_attack_prioritet_slar_hoyere_speed) {
  // spiller er tregere (40 vs 140), men bruker Quick Attack (id 2, prio 1)
  setupStepBattle(40, 140, 200, 200, 2, 4);
  battleResolveTurn();
  CHECK_EQ((int)gBattle.logCount, 2);
  CHECK_EQ((int)gBattle.log[0].actor, 0);
  CHECK_EQ((int)gBattle.log[1].actor, 1);
}

TEST(battle, lammelse_senker_speed_sa_tregere_slar_forst) {
  // spiller har 120 Speed men er lammet (120/4 = 30 < 60)
  setupStepBattle(120, 60, 200, 200, 4, 4);
  gBattle.a.status = ST_PARA;
  gBattle.partyA[0].status = ST_PARA;
  battleResolveTurn();
  CHECK(gBattle.logCount >= 1);
  CHECK_EQ((int)gBattle.log[0].actor, 1);  // fienden slår først pga. PAR
}

TEST(battle, ko_pa_steg_1_hindrer_motangrep) {
  // spiller (raskere) KO-er fiende med 1 HP -> fiende får aldri slå tilbake
  setupStepBattle(120, 40, 200, 1, 4, 4);
  battleResolveTurn();
  CHECK_EQ((int)gBattle.logCount, 1);
  CHECK_EQ((int)gBattle.log[0].actor, 0);
  CHECK_EQ((int)gBattle.b.hp, 0);
  CHECK_EQ((int)gBattle.a.hp, 200);  // ingen skade fra KO-et fiende
}

TEST(battle, trinn_for_trinn_hp_animasjon_bare_forsvarer_taper_hp) {
  setupStepBattle(120, 40, 200, 200, 4, 4);
  battleResolveTurn();
  CHECK_EQ((int)gBattle.logCount, 2);
  uint32_t t0 = gBattle.stepStartMs;
  // Steg 0 (spiller angriper): spillerens HP skal være urørt (200) gjennom hele steg 0
  CHECK_EQ((int)battleDispHp(0, t0), 200);
  CHECK_EQ((int)battleDispHp(1, t0), 200);  // før treff-vindu: ennå ikke falt
  CHECK_EQ((int)battleDispHp(0, t0 + 800), 200);
  CHECK(battleDispHp(1, t0 + 800) < 200);   // bare fiendens HP har falt
  CHECK_EQ((int)battleDispHp(1, t0 + 800), (int)gBattle.b.hp);
  // midt i animasjonen: mellom før og etter
  uint16_t midB = battleDispHp(1, t0 + 510);
  CHECK(midB <= 200 && midB >= gBattle.b.hp);

  // Gå til steg 1 (fiende slår tilbake): nå faller spillerens HP
  Pet p;
  mockNvsReset();
  p.begin();
  uint32_t t1 = gBattle.phaseUntil + 10;
  battleTick(t1, p);
  CHECK_EQ((int)gBattle.logShow, 1);
  CHECK_EQ((int)battleDispHp(0, t1), 200);  // rett ved start av steg 1
  CHECK(battleDispHp(0, t1 + 800) < 200);   // etter steg 1 har spilleren tapt HP
  CHECK_EQ((int)battleDispHp(0, t1 + 800), (int)gBattle.a.hp);
}


// ---------------- PP-gjenoppretting + tilfeldig fiende-move (des. 2026) ----------------
static void drainPp(Pet &p) {
  for (int k = 0; k < 4; k++) p.party[p.active].pp[k] = 0;
}

static void drainPpAll(Mon &m) {
  for (int k = 0; k < 4; k++) m.pp[k] = 0;
}

TEST(pp, mating_gjenoppretter_ikke_hp_eller_pp) {
  Pet p;
  mockNvsReset();
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.sleeping = false;
  drainPp(p);
  p.pushActive();
  p.party[p.active].curHp = 1;
  uint16_t hpBefore = p.party[p.active].curHp;
  p.feedBerry(0);
  p.feedCandy();
  CHECK_EQ((int)p.party[p.active].curHp, (int)hpBefore);
  int last = -1;
  for (int k = 0; k < 4; k++) if (p.party[p.active].moves[k]) last = k;
  if (last < 0) last = 0;
  for (int k = 0; k <= last; k++) CHECK_EQ((int)p.party[p.active].pp[k], 0);
}

TEST(pokecenter, helbreder_hele_party) {
  Pet p;
  mockNvsReset();
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.sleeping = false;
  if (p.party[1].speciesId < 1) p.party[1] = p.party[0];
  p.party[2] = Mon();
  p.party[2].speciesId = 0;  // egg / tom plass
  for (int i = 0; i < 2; i++) {
    p.party[i].curHp = 1;
    p.party[i].status = ST_PSN;
    drainPpAll(p.party[i]);
  }
    p.healParty();
  p.markSave(); p.flushSave();
  for (int i = 0; i < 2; i++) {
    CHECK_EQ((int)p.party[i].curHp, (int)Pet::monHp(p.party[i]));
    CHECK_EQ((int)p.party[i].status, 0);
    int last = -1;
    for (int k = 0; k < 4; k++) if (p.party[i].moves[k]) last = k;
    if (last < 0) last = 0;
    for (int k = 0; k <= last; k++)
      CHECK_EQ((int)p.party[i].pp[k], (int)moveDef(p.party[i].moves[k]).pp);
  }
  CHECK_EQ((int)p.party[p.active].curHp, (int)Pet::monHp(p.party[p.active]));
  Pet q;
  q.begin();
  CHECK_EQ((int)q.party[1].curHp, (int)Pet::monHp(q.party[1]));
  CHECK_EQ((int)q.party[1].pp[0], (int)moveDef(q.party[1].moves[0]).pp);
}

TEST(pp, legge_seg_gjenoppretter_pp) {
  Pet p;
  mockNvsReset();
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.sleeping = false;
  drainPp(p);
  p.toggleLight();
  CHECK(p.sleeping);
  int last = -1;
  for (int k = 0; k < 4; k++) if (p.party[p.active].moves[k]) last = k;
  if (last < 0) last = 0;
  bool full = true;
  for (int k = 0; k <= last; k++)
    if (p.party[p.active].pp[k] != moveDef(p.party[p.active].moves[k]).pp) full = false;
  CHECK(full);
}

TEST(battle, vill_velger_tilfeldig_gym_velger_smart) {
  for (int gym = 0; gym < 2; gym++) {
    memset(&gBattle, 0, sizeof(gBattle));
    gBattle.wild = !gym;
    gBattle.nA = gBattle.nB = 1;
    gBattle.a.species = 25; gBattle.a.hp = gBattle.a.hpMax = 100;
    gBattle.a.type = TYPE_ELECTRIC; gBattle.a.type2 = 255;
    Battler &b = gBattle.b;
    b.species = 6; b.level = 40; b.hp = b.hpMax = 120;
    b.type = TYPE_FIRE; b.type2 = TYPE_FLYING;
    // egne moves: Tackle (id 0!), Flamethrower? bruk kjente id-er
    uint8_t mv[4] = { 0, 4, 17, 44 };
    for (int k = 0; k < 4; k++) { b.moves[k] = mv[k]; b.pp[k] = moveDef(mv[k]).pp; }
    gBattle.partyB[0] = b;
    randomSeed(1234 + gym);
    int cnt[4] = { 0 };
    for (int i = 0; i < 800; i++) {
      battleCpuPick(false);
      CHECK(gBattle.pendingMove < 4);
      cnt[gBattle.pendingMove]++;
    }
    if (!gym) {
      for (int k = 0; k < 4; k++) CHECK_MSG(cnt[k] > 120, "vill: hvert eget move skal velges");
    } else {
      // gym: det beste trekket dominerer, men alle nyttige trekk brukes av og til
      int best = 0;
      for (int k = 1; k < 4; k++)
        if (cpuMoveScore(b, gBattle.a, mv[k]) > cpuMoveScore(b, gBattle.a, mv[best])) best = k;
      CHECK_MSG(cnt[best] > 560, "gym: beste trekk velges oftest");
      for (int k = 0; k < 4; k++)
        if (cpuMoveScore(b, gBattle.a, mv[k]) > 0) CHECK_MSG(cnt[k] > 0, "gym: nyttige trekk brukes av og til");
    }
  }
}

TEST(battle, motstander_hopper_over_moves_uten_pp) {
  memset(&gBattle, 0, sizeof(gBattle));
  gBattle.nA = gBattle.nB = 1;
  Battler &b = gBattle.b;
  b.species = 16; b.moves[0] = 0; b.moves[1] = 4; b.moves[2] = 17;
  b.pp[0] = 5; b.pp[1] = 0; b.pp[2] = 0;
  randomSeed(7);
  for (int i = 0; i < 100; i++) { battleCpuPick(false); CHECK_EQ((int)gBattle.pendingMove, 0); }
}


// ---------------- HP folger nivaa-opp over tid (des. 2026) ----------------
// Maks-HP vokser hver time nivaaet gaar opp; okningen skal legges til naavaerende
// HP, ellers krymper HP-buen paa hjemskjermen av seg selv.
TEST(battle, nivaa_opp_over_tid_senker_ikke_hp_prosenten) {
  Pet p;
  freshPet(p);
  uint16_t mx0 = p.activeMaxHp();
  CHECK_MSG(mx0 > 10, "har HP");
  p.party[p.active].curHp = (uint16_t)(mx0 / 2);
  uint16_t lv0 = p.level();
  for (int h = 0; h < 6; h++) p.addXp(100000, false);  // flere nivaaer
  CHECK_MSG(p.level() > lv0, "nivaaet gikk opp");
  uint16_t mx1 = p.activeMaxHp();
  CHECK_MSG(mx1 > mx0, "maks-HP vokste");
  CHECK_EQ((int)p.party[p.active].curHp, (int)(mx0 / 2 + (mx1 - mx0)));
}

TEST(battle, nivaa_opp_vekker_ikke_en_besvimt_mon) {
  Pet p;
  freshPet(p);
  p.party[p.active].curHp = 0;
  uint16_t lv0 = p.level();
  p.addXp(100000, false);
  CHECK_MSG(p.level() > lv0, "nivaaet gikk opp");
  CHECK_EQ((int)p.party[p.active].curHp, 0);
}

TEST(battle, full_hp_forblir_full_etter_nivaa_opp) {
  Pet p;
  freshPet(p);
  p.party[p.active].curHp = p.activeMaxHp();
  p.addXp(100000, false);
  CHECK_EQ((int)p.party[p.active].curHp, (int)p.activeMaxHp());
}

// ---------------- aktiv Pokemon leder kampen (des. 2026) ----------------
// Bug: med Shellder aktiv startet kampen likevel med Charmander (slot 0).
TEST(battle, aktiv_pokemon_starter_villkampen) {
  Pet p;
  freshPet(p);                       // Charmander i slot 0
  CHECK(p.addCaught(90, 5, false));  // Shellder i slot 1
  p.healParty();
  CHECK(p.setActive(1));
  battleStartWild(p, 0);
  CHECK_EQ((int)gBattle.a.species, 90);
  CHECK_EQ((int)gBattle.a.partySlot, 1);
  // resten av party-et er med som reserve
  CHECK_EQ((int)gBattle.nA, 2);
  CHECK_EQ((int)gBattle.partyA[1].species, 4);
  battleClose();
}

TEST(battle, besvimt_aktiv_pokemon_lar_neste_lede) {
  Pet p;
  freshPet(p);
  CHECK(p.addCaught(90, 5, false));
  p.healParty();
  CHECK(p.setActive(1));
  p.party[1].curHp = 0;  // Shellder er besvimt
  battleStartWild(p, 0);
  CHECK_EQ((int)gBattle.a.species, 4);
  battleClose();
}

TEST(battle, pvp_og_vanlig_kamp_bruker_samme_rekkefolge) {
  Pet p;
  freshPet(p);
  CHECK(p.addCaught(90, 5, false));
  CHECK(p.addCaught(16, 5, false));
  CHECK(p.setActive(2));
  p.pushActive();
  uint8_t order[PARTY_SIZE];
  uint8_t n = battlePartyOrder(p, order);
  CHECK_EQ((int)n, 3);
  CHECK_EQ((int)order[0], 2);
  CHECK_EQ((int)order[1], 0);
  CHECK_EQ((int)order[2], 1);
}

// ---------------- motstanderen varierer angrepene (des. 2026) ----------------
// Tackle har id 0, som ogsaa betyr "tom plass". En Pokemon med bare Tackle ble
// lest som uten PP og brukte Struggle hver runde.
TEST(battle, bare_tackle_er_ikke_struggle) {
  uint8_t mv[4] = { 0, 0, 0, 0 };
  CHECK_EQ((int)movesInUse(mv), 1);
  uint8_t mv2[4] = { 0, 2, 6, 0 };
  CHECK_EQ((int)movesInUse(mv2), 3);
}

TEST(battle, ville_pokemon_kan_minst_to_angrep_og_tackle_ligger_forst) {
  for (int16_t sp = 1; sp <= DEX_COUNT; sp++) {
    for (uint16_t lv : { (uint16_t)2, (uint16_t)5, (uint16_t)15, (uint16_t)30, (uint16_t)60 }) {
      uint8_t mv[4], pp[4];
      fillLearnset(sp, lv, mv, pp);
      CHECK_MSG(movesInUse(mv) >= 2, "minst to angrep");
      for (int i = 1; i < 4; i++) CHECK_MSG(!(mv[i] == 0 && i < movesInUse(mv)), "Tackle bare paa plass 0");
    }
  }
}

TEST(battle, motstanderen_bruker_alle_angrepene_sine) {
  Pet p;
  freshPet(p);
  battleStartWild(p, 0);
  uint8_t mv[4] = { 0, 2, 6, 50 };
  memcpy(gBattle.b.moves, mv, 4);
  for (int i = 0; i < 4; i++) gBattle.b.pp[i] = 20;
  int seen[4] = { 0, 0, 0, 0 };
  for (int t = 0; t < 400; t++) {
    randomSeed((unsigned long)(t * 2654435761u + 1));
    battleCpuPick(false);
    CHECK(gBattle.pendingMove < 4);
    seen[gBattle.pendingMove]++;
  }
  for (int i = 0; i < 4; i++) CHECK_MSG(seen[i] > 40, "hvert angrep brukes jevnlig");
  battleClose();
}

static uint8_t moveIdByName(const char *name) {
  for (int i = 0; i < 255; i++)
    if (moveDef((uint8_t)i).name && strcmp(moveDef((uint8_t)i).name, name) == 0) return (uint8_t)i;
  return 255;
}

TEST(battle, gymleder_velger_oftest_supereffektivt_angrep) {
  Pet p;
  freshPet(p);
  battleStartWild(p, 0);
  gBattle.wild = false;  // gym/trener
  gBattle.a.type = TYPE_FIRE;
  gBattle.a.type2 = TYPE_FIRE;
  gBattle.b.type = TYPE_WATER;
  gBattle.b.type2 = TYPE_WATER;
  uint8_t wg = moveIdByName("WATER GUN"), gr = moveIdByName("GROWL");
  CHECK(wg != 255 && gr != 255);
  uint8_t mv[4] = { 0, gr, wg, 0 };
  memcpy(gBattle.b.moves, mv, 4);
  for (int i = 0; i < 4; i++) gBattle.b.pp[i] = 20;
  int seen[4] = { 0, 0, 0, 0 };
  for (int t = 0; t < 400; t++) {
    randomSeed((unsigned long)(t * 2654435761u + 7));
    battleCpuPick(false);
    CHECK(gBattle.pendingMove < 3);
    seen[gBattle.pendingMove]++;
  }
  CHECK_MSG(seen[2] > 300, "Water Gun mot ildtype skal velges oftest");
  CHECK_MSG(seen[0] > 0 && seen[1] > 0, "ikke helt forutsigbar: de andre brukes av og til");
  battleClose();
}

TEST(battle, gymleder_bruker_ikke_angrep_uten_effekt) {
  Pet p;
  freshPet(p);
  battleStartWild(p, 0);
  gBattle.wild = false;
  gBattle.a.type = TYPE_GROUND;
  gBattle.a.type2 = TYPE_GROUND;
  gBattle.a.status = ST_NONE;
  uint8_t tw = moveIdByName("THUNDER WAVE");
  CHECK(tw != 255);
  CHECK_EQ(cpuMoveScore(gBattle.b, gBattle.a, tw), 0);
  uint8_t mv[4] = { 0, tw, 0, 0 };
  memcpy(gBattle.b.moves, mv, 4);
  for (int i = 0; i < 4; i++) gBattle.b.pp[i] = 20;
  for (int t = 0; t < 200; t++) {
    randomSeed((unsigned long)(t * 2654435761u + 3));
    battleCpuPick(false);
    CHECK_EQ(gBattle.pendingMove, 0);
  }
  battleClose();
}
