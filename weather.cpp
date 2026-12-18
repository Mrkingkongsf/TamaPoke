#include "weather.h"
#include "battle.h"

static const char *const W_NAME[W_COUNT] = {
  "Clear", "Sunny", "Cloudy", "Rain", "Storm", "Fog", "Harsh sun", "Windy", "Snow",
};

const char *weatherName(uint8_t w) { return w < W_COUNT ? W_NAME[w] : W_NAME[0]; }

// vekter per biom (0 Meadow, 1 Beach, 2 Forest, 3 Volcano, 4 Peak, 5 Snow); opphold vanligst
struct WeatherWeight { uint8_t w, weight; };
static const WeatherWeight BIOME_WEATHER[6][4] = {
  { { W_CLEAR, 45 }, { W_SUNNY, 25 }, { W_CLOUDY, 15 }, { W_RAIN, 15 } },
  { { W_CLEAR, 45 }, { W_SUNNY, 30 }, { W_RAIN, 15 }, { W_STORM, 10 } },
  { { W_CLEAR, 50 }, { W_RAIN, 30 }, { W_FOG, 20 }, { W_CLEAR, 0 } },
  { { W_CLEAR, 60 }, { W_HARSH_SUN, 40 }, { W_CLEAR, 0 }, { W_CLEAR, 0 } },
  { { W_CLEAR, 50 }, { W_WIND, 30 }, { W_SNOW, 20 }, { W_CLEAR, 0 } },
  { { W_CLEAR, 50 }, { W_SNOW, 50 }, { W_CLEAR, 0 }, { W_CLEAR, 0 } },
};

uint8_t weatherRoll(uint8_t biome, uint32_t rng) {
  if (biome > 5) biome = 0;
  uint16_t total = 0;
  for (const WeatherWeight &e : BIOME_WEATHER[biome]) total += e.weight;
  uint16_t r = (uint16_t)(rng % total);
  for (const WeatherWeight &e : BIOME_WEATHER[biome]) {
    if (r < e.weight) return e.w;
    r -= e.weight;
  }
  return W_CLEAR;
}

bool weatherPossible(uint8_t biome, uint8_t w) {
  if (biome > 5) biome = 0;
  for (const WeatherWeight &e : BIOME_WEATHER[biome])
    if (e.w == w && e.weight) return true;
  return false;
}

uint16_t weatherDurationMin(uint32_t rng) {
  return (uint16_t)(WEATHER_MIN_MINUTES + rng % (WEATHER_MAX_MINUTES - WEATHER_MIN_MINUTES + 1));
}

uint8_t weatherEffective(uint8_t w, bool dark) {
  if (w >= W_COUNT) return W_CLEAR;
  if (dark && (w == W_SUNNY || w == W_HARSH_SUN)) return W_CLEAR;
  return w;
}

static int8_t typeMood(uint8_t t, uint8_t w, bool dark) {
  int8_t s = 0;
  if (dark && (t == TYPE_GHOST || t == TYPE_DARK)) s++;
  switch (w) {
    case W_RAIN:
      if (t == TYPE_WATER || t == TYPE_GRASS) s++;
      if (t == TYPE_FIRE) s--;
      break;
    case W_STORM:
      if (t == TYPE_WATER || t == TYPE_ELECTRIC) s++;
      if (t == TYPE_FIRE) s--;
      break;
    case W_SUNNY:
      if (t == TYPE_FIRE || t == TYPE_GRASS) s++;
      if (t == TYPE_ICE) s--;
      break;
    case W_HARSH_SUN:
      if (t == TYPE_FIRE) s++;
      if (t == TYPE_ICE) s--;
      break;
    case W_SNOW:
      if (t == TYPE_ICE) s++;
      if (t == TYPE_FIRE) s--;
      break;
    case W_FOG:
      if (t == TYPE_GHOST) s++;
      break;
    case W_WIND:
      if (t == TYPE_FLYING) s++;
      break;
    default:
      break;
  }
  return s;
}

int8_t weatherMoodFor(uint8_t type1, uint8_t type2, uint8_t w, bool dark) {
  w = weatherEffective(w, dark);
  int s = 0;
  if (type1 < TYPE_COUNT) s += typeMood(type1, w, dark);
  if (type2 < TYPE_COUNT && type2 != type1) s += typeMood(type2, w, dark);
  return s > 0 ? 1 : (s < 0 ? -1 : 0);
}

uint8_t weatherBoostTypes(uint8_t w, uint8_t out[2]) {
  switch (w) {
    case W_RAIN:      out[0] = TYPE_WATER; out[1] = TYPE_GRASS; return 2;
    case W_STORM:     out[0] = TYPE_ELECTRIC; out[1] = TYPE_WATER; return 2;
    case W_SUNNY:     out[0] = TYPE_FIRE; out[1] = TYPE_GRASS; return 2;
    case W_HARSH_SUN: out[0] = TYPE_FIRE; return 1;
    case W_SNOW:      out[0] = TYPE_ICE; return 1;
    case W_FOG:       out[0] = TYPE_GHOST; return 1;
    case W_WIND:      out[0] = TYPE_FLYING; return 1;
    default:          return 0;
  }
}

uint8_t weatherDamageMul10(uint8_t w, uint8_t moveType) {
  bool rain = (w == W_RAIN || w == W_STORM);
  bool sun = (w == W_SUNNY || w == W_HARSH_SUN);
  if (rain && moveType == TYPE_WATER) return 15;
  if (rain && moveType == TYPE_FIRE) return 5;
  if (sun && moveType == TYPE_FIRE) return 15;
  if (sun && moveType == TYPE_WATER) return 5;
  return 10;
}
