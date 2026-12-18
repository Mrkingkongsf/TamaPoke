// Item Bag (des. 2026): steiner, Rare Candy, ekte Pokémon Yellow TM/HM, daglig item.
#include "framework.h"
#include "shim/Arduino.h"
#include "../pet.h"
#include "../dex.h"
#include "../battle.h"
#include "../clockzone.h"
#include <string.h>

static void makeMon(Pet &p, int16_t dex, uint16_t lv) {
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

// desember: Oslo = UTC+1
static uint32_t oslo(int d, int h, int m) { return clockCivilEpoch(2026, 12, d, h, m, 0) - 3600; }

// ---------------- lagring ----------------
TEST(items, bagen_lagres_og_lastes_i_egne_nokler) {
  Pet p;
  makeMon(p, 58, 20);
  uint32_t age = p.ageMinutes;
  p.bagStones[STONE_FIRE] = 2;
  p.bagStones[STONE_MOON] = 1;
  p.bagCandy = 3;
  p.addTm(22);  // TM24 Thunderbolt
  p.addTm(14);  // HM03 Surf
  p.itemDay = 12345;
  p.markSave(); p.flushSave();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.bagStones[STONE_FIRE], 2);
  CHECK_EQ((int)q.bagStones[STONE_MOON], 1);
  CHECK_EQ((int)q.bagCandy, 3);
  CHECK(q.hasTm(22) && q.hasTm(14));
  CHECK_EQ(q.itemDay, (uint32_t)12345);
  CHECK_EQ((int)q.speciesId, 58);
  CHECK_EQ(q.ageMinutes, age);
}

TEST(items, gammel_save_uten_itemnokler_gir_tom_bag) {
  Pet p;
  makeMon(p, 25, 10);
  p.markSave(); p.flushSave();
  // en save fra før Item Bag/daglig item fantes: nøklene mangler
  Preferences pr;
  pr.begin("tamapoke", false);
  pr.remove("itd");
  pr.remove("stn");
  pr.remove("candy");
  pr.end();
  Pet q;
  q.begin();
  CHECK_EQ(q.itemDay, (uint32_t)0);
  CHECK_EQ((int)q.bagCandy, 0);
  CHECK_EQ((int)q.bagStones[STONE_FIRE], 0);
  CHECK_EQ((int)q.speciesId, 25);
}

// ---------------- daglig item ----------------
TEST(items, maks_ett_item_per_norsk_kalenderdag) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  makeMon(p, 25, 10);
  p.setClock(oslo(17, 10, 0));
  CHECK(p.dailyItemLeft());
  uint8_t k = 0, pl = 0;
  uint8_t before = p.itemCount();
  CHECK(p.claimDailyItem(k, pl));
  CHECK(k == Pet::LOOT_STONE || k == Pet::LOOT_TM || k == Pet::LOOT_CANDY);
  CHECK_EQ((int)p.itemCount(), (int)before + 1);
  CHECK(!p.dailyItemLeft());
  CHECK(!p.claimDailyItem(k, pl));                 // andre forsøk samme dag
  CHECK_EQ((int)p.itemCount(), (int)before + 1);
  // omstart samme dag: fortsatt blokkert
  Pet q;
  q.begin();
  q.setClock(oslo(17, 23, 30));
  CHECK(!q.dailyItemLeft());
  CHECK(!q.claimDailyItem(k, pl));
  // 00:05 norsk tid = 23:05 UTC samme UTC-dag: ny NORSK dag åpner igjen
  q.setClock(oslo(18, 0, 5));
  CHECK(q.dailyItemLeft());
  CHECK(q.claimDailyItem(k, pl));
  CHECK(!q.claimDailyItem(k, pl));
}

TEST(items, daglig_pott_gir_alle_tre_typer) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  makeMon(p, 25, 10);
  int seen[16] = { 0 };
  for (int d = 0; d < 60; d++) {
    p.setClock(oslo(1, 12, 0) + (uint32_t)d * 86400);
    uint8_t k, pl;
    if (p.claimDailyItem(k, pl)) seen[k]++;
    p.bagCandy = 0;
    memset(p.bagStones, 0, sizeof(p.bagStones));
    for (int i = 1; i < PARTY_SIZE; i++) p.party[i].speciesId = MON_EMPTY;
    p.boxClear();
  }
  CHECK(seen[Pet::LOOT_STONE] > 0);
  CHECK(seen[Pet::LOOT_EGG] > 0);
  CHECK(seen[Pet::LOOT_TM] > 0);
  CHECK(seen[Pet::LOOT_CANDY] > 0);
  CHECK_EQ(seen[Pet::LOOT_POTION], 0);  // ingen potions
}

// ---------------- steiner ----------------
TEST(items, growlithe_og_fire_stone_blir_arcanine) {
  Pet p;
  makeMon(p, 58, 20);
  p.bagStones[STONE_FIRE] = 1;
  CHECK_EQ((int)p.useStone(STONE_FIRE), (int)Pet::ITEM_OK);
  CHECK_EQ((int)p.speciesId, 59);
  CHECK_EQ((int)p.bagStones[STONE_FIRE], 0);
  CHECK_EQ((int)p.party[p.active].speciesId, 59);
}

TEST(items, alle_fem_steiner_virker_pa_riktig_art) {
  struct { int16_t from, to; uint8_t stone; } cases[] = {
    { 37, 38, STONE_FIRE },     // Vulpix -> Ninetales
    { 61, 62, STONE_WATER },    // Poliwhirl -> Poliwrath
    { 25, 26, STONE_THUNDER },  // Pikachu -> Raichu
    { 44, 45, STONE_LEAF },     // Gloom -> Vileplume
    { 35, 36, STONE_MOON },     // Clefairy -> Clefable
    { 30, 31, STONE_MOON },     // Nidorina -> Nidoqueen
    { 120, 121, STONE_WATER },  // Staryu -> Starmie
    { 102, 103, STONE_LEAF },   // Exeggcute -> Exeggutor
  };
  for (auto &c : cases) {
    Pet p;
    makeMon(p, c.from, 25);
    p.bagStones[c.stone] = 1;
    CHECK_EQ((int)p.useStone(c.stone), (int)Pet::ITEM_OK);
    CHECK_EQ((int)p.speciesId, (int)c.to);
  }
}

TEST(items, eevee_med_alle_tre_steiner) {
  struct { uint8_t stone; int16_t to; } c[] = { { STONE_WATER, 134 }, { STONE_THUNDER, 135 }, { STONE_FIRE, 136 } };
  for (auto &e : c) {
    Pet p;
    makeMon(p, 133, 20);
    p.bagStones[e.stone] = 1;
    CHECK_EQ((int)p.useStone(e.stone), (int)Pet::ITEM_OK);
    CHECK_EQ((int)p.speciesId, (int)e.to);
  }
  Pet p;
  makeMon(p, 133, 20);
  p.bagStones[STONE_LEAF] = 1;
  CHECK_EQ((int)p.useStone(STONE_LEAF), (int)Pet::ITEM_CANT);
  CHECK_EQ((int)p.bagStones[STONE_LEAF], 1);
}

TEST(items, feil_art_eller_ingen_stein_avvises) {
  Pet p;
  makeMon(p, 58, 20);  // Growlithe
  p.bagStones[STONE_WATER] = 1;
  CHECK_EQ((int)p.useStone(STONE_WATER), (int)Pet::ITEM_CANT);
  CHECK_EQ((int)p.bagStones[STONE_WATER], 1);  // ikke brukt opp
  CHECK_EQ((int)p.speciesId, 58);
  CHECK_EQ((int)p.useStone(STONE_FIRE), (int)Pet::ITEM_NONE);  // har ingen
  Pet q;
  makeMon(q, 4, 20);  // Charmander: nivå-evolusjon, ingen stein
  q.bagStones[STONE_FIRE] = 1;
  CHECK_EQ((int)q.useStone(STONE_FIRE), (int)Pet::ITEM_CANT);
}

TEST(items, stein_evolusjon_skjer_ikke_uten_stein) {
  Pet p;
  makeMon(p, 58, 60);  // høyt nivå og godt stelt
  CHECK(!p.canEvolveNow());
}

// ---------------- Rare Candy ----------------
TEST(items, rare_candy_gir_et_niva_og_hp) {
  Pet p;
  makeMon(p, 7, 10);  // Squirtle
  p.bagCandy = 2;
  uint16_t mx0 = Pet::monHp(p.party[p.active]);
  CHECK_EQ((int)p.useCandy(), (int)Pet::ITEM_OK);
  CHECK_EQ((int)p.level(), 11);
  CHECK_EQ((int)p.bagCandy, 1);
  p.pushActive();
  CHECK(Pet::monHp(p.party[p.active]) >= mx0);
  CHECK_EQ((int)p.party[p.active].curHp, (int)Pet::monHp(p.party[p.active]));
}

TEST(items, rare_candy_laerer_nivamove) {
  // finn et nivå der Bulbasaur lærer et nytt move
  int16_t sp = 1;
  uint16_t lv = 0;
  uint8_t got[8];
  for (uint16_t l = 2; l < 60 && !lv; l++)
    if (movesLearnedInRange(sp, l - 1, l, got, sizeof(got))) lv = l;
  CHECK(lv > 1);
  Pet p;
  makeMon(p, sp, (uint16_t)(lv - 1));
  movesLearnedInRange(sp, lv - 1, lv, got, sizeof(got));
  p.pushActive();
  memset(p.party[p.active].moves, 0, 4);
  p.party[p.active].moves[0] = 0 == got[0] ? 1 : 0;  // TACKLE-plass
  p.bagCandy = 1;
  CHECK_EQ((int)p.useCandy(), (int)Pet::ITEM_OK);
  p.pushActive();
  bool learned = false;
  for (int i = 0; i < 4; i++) if (p.party[p.active].moves[i] == got[0]) learned = true;
  CHECK_MSG(learned, "Rare Candy skal lære nivå-movet");
}

TEST(items, rare_candy_utloser_niva_evolusjon) {
  Pet p;
  makeMon(p, 4, 15);  // Charmander, utvikler seg på 16
  p.bagCandy = 1;
  CHECK_EQ((int)p.useCandy(), (int)Pet::ITEM_OK);
  CHECK_EQ((int)p.level(), 16);
  CHECK_EQ((int)p.speciesId, 5);  // Charmeleon
}

TEST(items, rare_candy_stopper_pa_niva_100) {
  Pet p;
  makeMon(p, 143, 100);
  p.bagCandy = 1;
  CHECK_EQ((int)p.useCandy(), (int)Pet::ITEM_MAX);
  CHECK_EQ((int)p.bagCandy, 1);
  Pet q;
  makeMon(q, 143, 99);
  q.bagCandy = 2;
  CHECK_EQ((int)q.useCandy(), (int)Pet::ITEM_OK);
  CHECK_EQ((int)q.level(), 100);
  CHECK_EQ((int)q.useCandy(), (int)Pet::ITEM_MAX);
  Pet r;
  makeMon(r, 143, 20);
  CHECK_EQ((int)r.useCandy(), (int)Pet::ITEM_NONE);
}

// ---------------- TM/HM: ekte Gen 3 (RS/Emerald/FRLG) ----------------
enum { MV_FLAMETHROWER = 10, MV_FIRE_BLAST = 11, MV_SURF = 14, MV_THUNDERBOLT = 22, MV_ICE_BEAM = 25,
       MV_DIG = 30, MV_EARTHQUAKE = 31, MV_PSYCHIC = 33, MV_IRON_TAIL = 49, MV_THUNDER = 57,
       MV_REST = 60, MV_FLY = 67, MV_CUT = 69, MV_SHADOW_BALL = 71, MV_GIGA_DRAIN = 83,
       MV_DRAGON_CLAW = 86, MV_ROCK_TOMB = 89, MV_BRICK_BREAK = 91, MV_SLUDGE_BOMB = 93,
       MV_CALM_MIND = 104 };

TEST(items, gen3_tm_kompatibilitet_positive) {
  CHECK(Pet::tmCompatibleSpecies(58, MV_FIRE_BLAST));    // Growlithe
  CHECK(Pet::tmCompatibleSpecies(58, MV_FLAMETHROWER));
  CHECK(Pet::tmCompatibleSpecies(58, MV_IRON_TAIL));
  CHECK(Pet::tmCompatibleSpecies(58, MV_DIG));
  CHECK(Pet::tmCompatibleSpecies(25, MV_THUNDERBOLT));   // Pikachu
  CHECK(Pet::tmCompatibleSpecies(25, MV_THUNDER));
  CHECK(Pet::tmCompatibleSpecies(25, MV_IRON_TAIL));
  CHECK(Pet::tmCompatibleSpecies(6, MV_EARTHQUAKE));     // Charizard
  CHECK(Pet::tmCompatibleSpecies(6, MV_DRAGON_CLAW));
  CHECK(Pet::tmCompatibleSpecies(6, MV_FLY));
  CHECK(Pet::tmCompatibleSpecies(94, MV_PSYCHIC));       // Gengar
  CHECK(Pet::tmCompatibleSpecies(94, MV_THUNDERBOLT));
  CHECK(Pet::tmCompatibleSpecies(94, MV_GIGA_DRAIN));
  CHECK(Pet::tmCompatibleSpecies(94, MV_SHADOW_BALL));
  CHECK(Pet::tmCompatibleSpecies(94, MV_SLUDGE_BOMB));
  CHECK(Pet::tmCompatibleSpecies(131, MV_SURF));         // Lapras
  CHECK(Pet::tmCompatibleSpecies(131, MV_ICE_BEAM));
  CHECK(Pet::tmCompatibleSpecies(143, MV_FIRE_BLAST));   // Snorlax
  CHECK(Pet::tmCompatibleSpecies(143, MV_SURF));
  CHECK(Pet::tmCompatibleSpecies(149, MV_FLY));          // Dragonite kan Fly i Gen 3
  CHECK(Pet::tmCompatibleSpecies(151, MV_FLY));          // Mew kan alle 29
  CHECK(Pet::tmCompatibleSpecies(151, MV_CALM_MIND));
  // Gen 2 & Gen 3 arter
  CHECK(Pet::tmCompatibleSpecies(248, MV_EARTHQUAKE));   // Tyranitar
  CHECK(Pet::tmCompatibleSpecies(248, MV_ROCK_TOMB));
  CHECK(Pet::tmCompatibleSpecies(257, MV_BRICK_BREAK));  // Blaziken
  CHECK(Pet::tmCompatibleSpecies(257, MV_FLAMETHROWER));
  CHECK(Pet::tmCompatibleSpecies(260, MV_SURF));         // Swampert
  CHECK(Pet::tmCompatibleSpecies(260, MV_EARTHQUAKE));
  CHECK(Pet::tmCompatibleSpecies(260, MV_ICE_BEAM));
  CHECK(Pet::tmCompatibleSpecies(282, MV_CALM_MIND));    // Gardevoir
  CHECK(Pet::tmCompatibleSpecies(282, MV_PSYCHIC));
  CHECK(Pet::tmCompatibleSpecies(282, MV_THUNDERBOLT));
  CHECK(Pet::tmCompatibleSpecies(376, MV_EARTHQUAKE));   // Metagross
  CHECK(Pet::tmCompatibleSpecies(376, MV_SHADOW_BALL));
}

TEST(items, gen3_tm_kompatibilitet_negative) {
  CHECK(!Pet::tmCompatibleSpecies(58, MV_SURF));         // Growlithe
  CHECK(!Pet::tmCompatibleSpecies(58, MV_THUNDERBOLT));
  CHECK(!Pet::tmCompatibleSpecies(25, MV_SURF));         // Pikachu
  CHECK(!Pet::tmCompatibleSpecies(25, MV_FLY));
  CHECK(!Pet::tmCompatibleSpecies(94, MV_EARTHQUAKE));   // Gengar
  CHECK(!Pet::tmCompatibleSpecies(248, MV_CALM_MIND));   // Tyranitar kan ikke Calm Mind
  CHECK(!Pet::tmCompatibleSpecies(248, MV_FLY));
  CHECK(!Pet::tmCompatibleSpecies(129, MV_REST));        // Magikarp: ingen
  CHECK(!Pet::tmCompatibleSpecies(10, MV_REST));         // Caterpie: ingen
  CHECK(!Pet::tmCompatibleSpecies(132, MV_REST));        // Ditto: ingen
  CHECK(!Pet::tmCompatibleSpecies(201, MV_REST));        // Unown: ingen
  CHECK(!Pet::tmCompatibleSpecies(202, MV_REST));        // Wobbuffet: ingen
  CHECK(!Pet::tmCompatibleSpecies(25, 0));               // TACKLE er ingen TM
}

TEST(items, tm_laeres_forbrukes_og_kjent_move_sloses_ikke) {
  Pet p;
  makeMon(p, 25, 20);  // Pikachu
  p.pushActive();
  uint8_t *mv = p.party[p.active].moves;
  memset(mv, 0, 4);
  mv[0] = 21;  // THUNDERSHOCK
  p.addTm(MV_THUNDERBOLT);
  CHECK_EQ((int)p.teachTmFromBag(MV_THUNDERBOLT), (int)Pet::ITEM_OK);
  CHECK(!p.hasTm(MV_THUNDERBOLT));  // TM brukt opp
  bool has = false;
  for (int i = 0; i < 4; i++) if (p.party[p.active].moves[i] == MV_THUNDERBOLT) has = true;
  CHECK(has);
  // kjent move: TM-en beholdes
  p.addTm(MV_THUNDERBOLT);
  CHECK_EQ((int)p.teachTmFromBag(MV_THUNDERBOLT), (int)Pet::ITEM_KNOWN);
  CHECK(p.hasTm(MV_THUNDERBOLT));
  // inkompatibel: beholdes
  p.addTm(MV_SURF);
  CHECK_EQ((int)p.teachTmFromBag(MV_SURF), (int)Pet::ITEM_CANT);
  CHECK(p.hasTm(MV_SURF));
  CHECK_EQ((int)p.teachTmFromBag(MV_ICE_BEAM), (int)Pet::ITEM_NONE);
}

TEST(items, fire_moves_spiller_velger_slot_og_skip_beholder_tm) {
  Pet p;
  makeMon(p, 25, 20);
  p.pushActive();
  uint8_t full[4] = { 21, 0 + 1, 2, 23 };  // Thundershock, Growl, Quick Attack, Thunder Wave
  memcpy(p.party[p.active].moves, full, 4);
  p.addTm(MV_THUNDER);
  CHECK_EQ((int)p.teachTmFromBag(MV_THUNDER), (int)Pet::ITEM_OK);
  CHECK(p.movePrompt());
  p.skipOfferedMove();                       // SKIP
  CHECK(p.hasTm(MV_THUNDER));                // TM-en er ikke brukt
  CHECK_EQ((int)p.teachTmFromBag(MV_THUNDER), (int)Pet::ITEM_OK);
  CHECK(p.replaceOfferedMove(1));            // bytt ut Growl
  CHECK_EQ((int)p.party[p.active].moves[1], (int)MV_THUNDER);
  CHECK(!p.hasTm(MV_THUNDER));
}

TEST(items, hm_er_gjenbrukbar) {
  Pet p;
  makeMon(p, 6, 40);  // Charizard
  p.pushActive();
  memset(p.party[p.active].moves, 0, 4);
  p.party[p.active].moves[0] = 4;  // SCRATCH
  p.addTm(MV_CUT);
  CHECK(Pet::isHm(MV_CUT));
  CHECK_EQ((int)p.teachTmFromBag(MV_CUT), (int)Pet::ITEM_OK);
  CHECK(p.hasTm(MV_CUT));
}

// ---------------- Progress-tekst ----------------
TEST(items, progress_tekst_for_stein_og_bytte) {
  char b[40];
  CHECK(evoRequirementText(58, b, sizeof(b)));  CHECK(strcmp(b, "Needs Fire Stone") == 0);
  CHECK(evoRequirementText(37, b, sizeof(b)));  CHECK(strcmp(b, "Needs Fire Stone") == 0);
  CHECK(evoRequirementText(25, b, sizeof(b)));  CHECK(strcmp(b, "Needs Thunder Stone") == 0);
  CHECK(evoRequirementText(61, b, sizeof(b)));  CHECK(strcmp(b, "Needs Water Stone") == 0);
  CHECK(evoRequirementText(90, b, sizeof(b)));  CHECK(strcmp(b, "Needs Water Stone") == 0);
  CHECK(evoRequirementText(120, b, sizeof(b))); CHECK(strcmp(b, "Needs Water Stone") == 0);
  CHECK(evoRequirementText(44, b, sizeof(b)));  CHECK(strcmp(b, "Needs Leaf/Sun Stone") == 0);
  CHECK(evoRequirementText(191, b, sizeof(b))); CHECK(strcmp(b, "Needs Sun Stone") == 0);
  CHECK(evoRequirementText(70, b, sizeof(b)));  CHECK(strcmp(b, "Needs Leaf Stone") == 0);
  CHECK(evoRequirementText(102, b, sizeof(b))); CHECK(strcmp(b, "Needs Leaf Stone") == 0);
  CHECK(evoRequirementText(30, b, sizeof(b)));  CHECK(strcmp(b, "Needs Moon Stone") == 0);
  CHECK(evoRequirementText(33, b, sizeof(b)));  CHECK(strcmp(b, "Needs Moon Stone") == 0);
  CHECK(evoRequirementText(35, b, sizeof(b)));  CHECK(strcmp(b, "Needs Moon Stone") == 0);
  CHECK(evoRequirementText(39, b, sizeof(b)));  CHECK(strcmp(b, "Needs Moon Stone") == 0);
  CHECK(evoRequirementText(133, b, sizeof(b))); CHECK(strcmp(b, "Needs Fire/Water/Thunder Stone") == 0);
  for (int16_t t : { 64, 67, 75, 93 }) {
    CHECK(evoRequirementText(t, b, sizeof(b)));
    CHECK(strcmp(b, "Needs Link Trade") == 0);
  }
  CHECK(!evoRequirementText(4, b, sizeof(b)));   // nivå-evolusjon: vanlig tekst
  CHECK(!evoRequirementText(59, b, sizeof(b)));  // Arcanine: ferdig
}


// ---------------- Sun Stone + item-grenser + CRAFT 10/norsk døgn ----------------
TEST(items, sun_stone_sunkern_og_gloom_bellossom) {
  Pet p;
  makeMon(p, 191, 15);  // Sunkern
  p.gymBits = 0xFF;     // Johto opplåst (generasjonssperre) -> Sunflora med Sun Stone
  p.bagStones[STONE_SUN] = 1;
  CHECK_EQ((int)p.useStone(STONE_SUN), (int)Pet::ITEM_OK);
  CHECK_EQ((int)p.speciesId, 192);
  CHECK_EQ((int)p.bagStones[STONE_SUN], 0);

  // Sunkern skal IKKE utvikle seg med Leaf Stone lenger
  Pet p2;
  makeMon(p2, 191, 15);
  p2.bagStones[STONE_LEAF] = 1;
  CHECK_EQ((int)p2.useStone(STONE_LEAF), (int)Pet::ITEM_CANT);

  // Gloom + Sun Stone -> Bellossom (#182), Gloom + Leaf Stone -> Vileplume (#45)
  Pet g1;
  makeMon(g1, 44, 25);
  g1.gymBits = 0xFF;    // Johto opplåst for Bellossom (#182)
  g1.bagStones[STONE_SUN] = 1;
  CHECK_EQ((int)g1.useStone(STONE_SUN), (int)Pet::ITEM_OK);
  CHECK_EQ((int)g1.speciesId, 182);

  Pet g2;
  makeMon(g2, 44, 25);
  g2.bagStones[STONE_LEAF] = 1;
  CHECK_EQ((int)g2.useStone(STONE_LEAF), (int)Pet::ITEM_OK);
  CHECK_EQ((int)g2.speciesId, 45);
}

TEST(items, item_grenser_10_30_99_og_tm_maks_1) {
  Pet p;
  makeMon(p, 25, 10);
  // Pokéballs: maks 99
  p.bagBalls = 98;
  CHECK(p.canAcceptLoot(Pet::LOOT_BALL, 0));
  CHECK(p.applyLoot(Pet::LOOT_BALL, 0));
  CHECK_EQ((int)p.bagBalls, 99);
  CHECK(!p.canAcceptLoot(Pet::LOOT_BALL, 0));

  // Evolusjonssteiner: maks 10 per type inkl. Sun Stone
  p.bagStones[STONE_SUN] = 9;
  CHECK(p.canAcceptLoot(Pet::LOOT_STONE, STONE_SUN));
  CHECK(p.applyLoot(Pet::LOOT_STONE, STONE_SUN));
  CHECK_EQ((int)p.bagStones[STONE_SUN], 10);
  CHECK(!p.canAcceptLoot(Pet::LOOT_STONE, STONE_SUN));

  // Rare Candy: maks 30
  p.bagCandy = 29;
  CHECK(p.canAcceptLoot(Pet::LOOT_CANDY, 0));
  CHECK(p.applyLoot(Pet::LOOT_CANDY, 0));
  CHECK_EQ((int)p.bagCandy, 30);
  CHECK(!p.canAcceptLoot(Pet::LOOT_CANDY, 0));

  // TM/HM: maks 1 per TM/HM (også for moveId >= 80 som Calm Mind = 104)
  CHECK(p.canAcceptLoot(Pet::LOOT_TM, 104));
  CHECK(p.applyLoot(Pet::LOOT_TM, 104));
  CHECK(p.hasTm(104));
  CHECK(!p.canAcceptLoot(Pet::LOOT_TM, 104));
  CHECK(!p.addTm(104));
}

TEST(items, nvs_bakoverkompatibel_6_byte_stn_og_10_byte_tm) {
  Pet p;
  makeMon(p, 58, 14);
  p.markSave(); p.flushSave();
  // Skriv gammel 6-byte stn og 10-byte tm rett i NVS
  uint8_t oldStn[6] = { 0, 1, 2, 3, 4, 5 };
  uint8_t oldTm[10] = { 0 };
  oldTm[22 >> 3] |= (uint8_t)(1u << (22 & 7));  // Thunderbolt
  Preferences pr;
  pr.begin("tamapoke", false);
  pr.putBytes("stn", oldStn, sizeof(oldStn));
  pr.putBytes("tm", oldTm, sizeof(oldTm));
  pr.end();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.bagStones[STONE_MOON], 1);
  CHECK_EQ((int)q.bagStones[STONE_FIRE], 2);
  CHECK_EQ((int)q.bagStones[STONE_LEAF], 5);
  CHECK_EQ((int)q.bagStones[STONE_SUN], 0);
  CHECK(q.hasTm(22));
  CHECK(!q.hasTm(104));
}

TEST(items, craft_maks_10_forsok_per_norsk_dogn) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  makeMon(p, 25, 10);
  p.setClock(oslo(18, 23, 50));
  CHECK_EQ((int)p.craftLeftToday(), 10);
  // 0 poeng (0 baller) teller fortsatt som 1 forsøk!
  CHECK_EQ((int)p.craftResult(0), 0);
  CHECK_EQ((int)p.craftLeftToday(), 9);
  // Full 99-bag teller også som 1 forsøk!
  p.bagBalls = 99;
  CHECK_EQ((int)p.craftResult(6), 0);
  CHECK_EQ((int)p.craftLeftToday(), 8);
  // Bruk opp de siste 8 forsøkene
  p.bagBalls = 10;
  for (int i = 0; i < 8; i++) {
    p.energy = 90;
    CHECK_EQ((int)p.craftResult(6), 3);
  }
  CHECK_EQ((int)p.craftLeftToday(), 0);
  CHECK_EQ((int)p.craftResult(6), 0);  // blokkert ved 0 igjen
  p.flushSave();

  // Omstart før midnatt (23:55 norsk tid): fortsatt 0 igjen
  Pet q;
  q.begin();
  q.setClock(oslo(18, 23, 55));
  CHECK_EQ((int)q.craftLeftToday(), 0);

  // 00:05 norsk tid (= 23:05 UTC samme UTC-dag): ny norsk dag -> 10 igjen!
  q.setClock(oslo(19, 0, 5));
  CHECK_EQ((int)q.craftLeftToday(), 10);
}
