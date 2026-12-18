#pragma once
#include <stdint.h>

// Simulert vaer per biom (des. 2026). Hver klokke trekker sitt eget vaer tilfeldig;
// det varer noen timer og trekkes paa nytt naar tiden er ute eller du reiser til et
// annet biom. Opphold (W_CLEAR) er vanligst og har ingen effekt.
enum Weather : uint8_t {
  W_CLEAR = 0,  // opphold: noytralt
  W_SUNNY,      // sol
  W_CLOUDY,     // overskyet (bare utseende)
  W_RAIN,       // regn
  W_STORM,      // storm (regn + lyn)
  W_FOG,        // taake
  W_HARSH_SUN,  // sterk sol (vulkan)
  W_WIND,       // vind
  W_SNOW,       // sno
  W_COUNT
};

#define WEATHER_MIN_MINUTES 120  // et vaer varer 2..5 timer
#define WEATHER_MAX_MINUTES 300
#define DARK_START_H 20          // morkt (himmel, spokelser, Umbreon): 20:00-06:00
#define DARK_END_H 6

static inline bool isDarkHour(int h) { return h >= 0 && (h >= DARK_START_H || h < DARK_END_H); }

const char *weatherName(uint8_t w);                  // "Rain", "Clear"...
uint8_t weatherRoll(uint8_t biome, uint32_t rng);    // vektet trekning for biomet
uint16_t weatherDurationMin(uint32_t rng);           // 120..300 minutter
bool weatherPossible(uint8_t biome, uint8_t w);      // finnes vaeret i dette biomet?
// sol om natta blir opphold (ingen sol aa sole seg i)
uint8_t weatherEffective(uint8_t w, bool dark);
// +1 = trives, -1 = mistrives, 0 = bryr seg ikke (typer: TYPE_*, 255 = ingen)
int8_t weatherMoodFor(uint8_t type1, uint8_t type2, uint8_t w, bool dark);
// typer som dukker oftere opp i villkamp i dette vaeret; returnerer antall (0..2)
uint8_t weatherBoostTypes(uint8_t w, uint8_t out[2]);
// skademultiplikator x10 i villkamp: regn styrker vann og svekker ild, sol omvendt
uint8_t weatherDamageMul10(uint8_t w, uint8_t moveType);
