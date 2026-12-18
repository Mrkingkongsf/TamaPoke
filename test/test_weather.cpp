// Vaer og dognrytme (des. 2026): simulert vaer per biom, humor etter type,
// flere arter av vaerets type i villkamp, og regn/sol i villkamp.
#include "framework.h"
#include "shim/Arduino.h"
#include "../pet.h"
#include "../battle.h"
#include "../dex.h"
#include "../weather.h"
#include "../clockzone.h"

static void hatchPet(Pet &p) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.energy = 90; p.joy = 90; p.fullness = 90; p.hygiene = 90;
}

// desember: Oslo = UTC+1
static uint32_t oslo(int h, int m) { return clockCivilEpoch(2026, 12, 17, h - 1, m, 0); }

TEST(weather, hvert_biom_trekker_bare_sitt_eget_vaer_og_opphold_er_vanligst) {
  for (uint8_t b = 0; b < 6; b++) {
    int count[W_COUNT] = { 0 };
    for (uint32_t r = 0; r < 1000; r++) {
      uint8_t w = weatherRoll(b, r * 2654435761u);
      CHECK(w < W_COUNT);
      CHECK_MSG(weatherPossible(b, w), "vaeret skal finnes i biomet");
      count[w]++;
    }
    for (uint8_t w = 1; w < W_COUNT; w++)
      CHECK_MSG(count[W_CLEAR] >= count[w], "opphold skal vaere vanligst");
    CHECK(count[W_CLEAR] > 0);
  }
  CHECK(!weatherPossible(3, W_SNOW));    // ingen sno paa vulkanen
  CHECK(!weatherPossible(5, W_RAIN));    // ikke regn i snobiomet
  CHECK(weatherPossible(1, W_STORM));    // storm paa stranda
}

TEST(weather, varer_mellom_2_og_5_timer) {
  for (uint32_t r = 0; r < 500; r++) {
    uint16_t d = weatherDurationMin(r * 7919u);
    CHECK(d >= WEATHER_MIN_MINUTES && d <= WEATHER_MAX_MINUTES);
  }
}

TEST(weather, trekkes_paa_nytt_ved_utlop_og_nytt_biom) {
  Pet p;
  hatchPet(p);
  p.wildBiome = 3;
  p.advanceWeather(0);
  CHECK_EQ((int)p.weatherBiome, 3);
  CHECK(weatherPossible(3, p.weather));
  uint16_t left = p.weatherMins;
  p.advanceWeather(10);
  CHECK_EQ((int)p.weatherMins, (int)left - 10);   // samme vaer, teller ned
  p.wildBiome = 5;                                // reiser: nytt biom
  p.advanceWeather(1);
  CHECK_EQ((int)p.weatherBiome, 5);
  CHECK(weatherPossible(5, p.weather));
  p.advanceWeather(p.weatherMins);                // tiden ute: nytt vaer trukket
  CHECK(p.weatherMins >= WEATHER_MIN_MINUTES);
}

TEST(weather, sol_om_natta_blir_opphold) {
  CHECK_EQ((int)weatherEffective(W_SUNNY, true), (int)W_CLEAR);
  CHECK_EQ((int)weatherEffective(W_HARSH_SUN, true), (int)W_CLEAR);
  CHECK_EQ((int)weatherEffective(W_RAIN, true), (int)W_RAIN);
  CHECK_EQ((int)weatherEffective(W_SUNNY, false), (int)W_SUNNY);
}

TEST(weather, humor_etter_type) {
  CHECK_EQ(weatherMoodFor(TYPE_WATER, 255, W_RAIN, false), 1);
  CHECK_EQ(weatherMoodFor(TYPE_FIRE, 255, W_RAIN, false), -1);
  CHECK_EQ(weatherMoodFor(TYPE_FIRE, 255, W_SUNNY, false), 1);
  CHECK_EQ(weatherMoodFor(TYPE_ICE, 255, W_SNOW, false), 1);
  CHECK_EQ(weatherMoodFor(TYPE_ELECTRIC, 255, W_STORM, false), 1);
  CHECK_EQ(weatherMoodFor(TYPE_FLYING, TYPE_NORMAL, W_WIND, false), 1);
  CHECK_EQ(weatherMoodFor(TYPE_GHOST, TYPE_POISON, W_CLEAR, true), 1);   // spokelse om natta
  CHECK_EQ(weatherMoodFor(TYPE_GHOST, TYPE_POISON, W_CLEAR, false), 0);
  CHECK_EQ(weatherMoodFor(TYPE_NORMAL, 255, W_RAIN, false), 0);
  CHECK_EQ(weatherMoodFor(TYPE_FIRE, 255, W_SUNNY, true), 0);           // ingen sol om natta
  CHECK_EQ(weatherMoodFor(TYPE_WATER, TYPE_FIRE, W_RAIN, false), 0);    // liker og mistrives: noytral
  for (uint8_t t = 0; t < TYPE_COUNT; t++)
    CHECK_EQ(weatherMoodFor(t, 255, W_CLEAR, false), 0);                 // opphold: ingen effekt
}

TEST(weather, squirtle_i_regn_mister_joy_saktere_enn_charmander) {
  Pet a, b;
  hatchPet(a);
  a.speciesId = 7;   // Squirtle (vann)
  a.party[a.active].speciesId = 7;
  a.setClock(oslo(12, 0));
  a.wildBiome = 0; a.weatherBiome = 0; a.weather = W_RAIN; a.weatherMins = 300;
  CHECK_EQ(a.weatherMood(), 1);
  hatchPet(b);       // Charmander (ild)
  b.setClock(oslo(12, 0));
  b.wildBiome = 0; b.weatherBiome = 0; b.weather = W_RAIN; b.weatherMins = 300;
  CHECK_EQ(b.weatherMood(), -1);
  for (int m = 0; m < 30; m++) {
    a.fullness = b.fullness = 90; a.hygiene = b.hygiene = 90; a.energy = b.energy = 90;
    uint32_t now = (uint32_t)(m + 1) * PET_TICK_MS;
    mockSetMillis(now);
    a.update(now);
    b.update(now);
  }
  CHECK_MSG(a.joy > b.joy, "vann-Pokemon i regn skal vaere gladere enn ild-Pokemon");
}

TEST(weather, regn_gir_flere_vann_og_gress_pokemon_i_villkamp) {
  auto likesRain = [](int16_t s) {
    const DexEntry &e = DEX_TBL[s];
    return e.type == TYPE_WATER || e.type2 == TYPE_WATER || e.type == TYPE_GRASS || e.type2 == TYPE_GRASS;
  };
  int clear = 0, rain = 0;
  for (uint32_t r = 0; r < 2000; r++) {
    uint32_t rng = r * 2654435761u + 17;
    Battler a, b;
    battlerMakeWild(a, 20, rng, 0, false, 0, W_CLEAR);  // Meadow
    battlerMakeWild(b, 20, rng, 0, false, 0, W_RAIN);
    if (likesRain(a.species)) clear++;
    if (likesRain(b.species)) rain++;
  }
  CHECK_MSG(rain > clear, "regn skal gi flere vann- og gress-Pokemon");
}

TEST(weather, opphold_endrer_ikke_villkamp) {
  for (uint32_t r = 0; r < 300; r++) {
    Battler a, b;
    battlerMakeWild(a, 15, r * 7919u, 2, false, 0);
    battlerMakeWild(b, 15, r * 7919u, 2, false, 0, W_CLEAR);
    CHECK_EQ(a.species, b.species);
  }
}

TEST(weather, regn_og_sol_i_kamp) {
  CHECK_EQ(weatherDamageMul10(W_RAIN, TYPE_WATER), 15);
  CHECK_EQ(weatherDamageMul10(W_RAIN, TYPE_FIRE), 5);
  CHECK_EQ(weatherDamageMul10(W_STORM, TYPE_WATER), 15);
  CHECK_EQ(weatherDamageMul10(W_SUNNY, TYPE_FIRE), 15);
  CHECK_EQ(weatherDamageMul10(W_HARSH_SUN, TYPE_WATER), 5);
  CHECK_EQ(weatherDamageMul10(W_CLEAR, TYPE_WATER), 10);
  CHECK_EQ(weatherDamageMul10(W_SNOW, TYPE_FIRE), 10);
  CHECK_EQ(weatherDamageMul10(W_RAIN, TYPE_GRASS), 10);
}

TEST(weather, gymkamp_er_alltid_noytral) {
  Pet p;
  hatchPet(p);
  p.healParty();
  p.setClock(oslo(12, 0));
  p.wildBiome = 0; p.weatherBiome = 0; p.weather = W_RAIN; p.weatherMins = 300;
  battleStartWild(p, 0);
  CHECK_EQ((int)gBattle.weather, (int)W_RAIN);
  battleClose();
  battleStartGym(p, 0);
  CHECK_EQ((int)gBattle.weather, (int)W_CLEAR);
  battleClose();
}

TEST(weather, vaeret_lagres) {
  Pet p;
  hatchPet(p);
  p.wildBiome = 4; p.weatherBiome = 4; p.weather = W_SNOW; p.weatherMins = 222;
  p.flushSave();
  p.markSave();
  p.flushSave();
  Pet q;
  q.begin();
  CHECK_EQ((int)q.weather, (int)W_SNOW);
  CHECK_EQ((int)q.weatherBiome, 4);
  CHECK_EQ((int)q.weatherMins, 222);
}
