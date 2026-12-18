#pragma once
#include <stdint.h>
#include "dex.h"

// RGB565 helper (samme bitformat som Arduino_GFX)
#define PB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

// 18 Pokéball-typer med ekte egenskaper i spillet (Bulbapedia / Gen 3+)
enum BallType : uint8_t {
  BALL_POKE = 0,
  BALL_GREAT,
  BALL_ULTRA,
  BALL_MASTER,
  BALL_FAST,
  BALL_LEVEL,
  BALL_HEAVY,
  BALL_MOON,
  BALL_FRIEND,
  BALL_LOVE,
  BALL_NET,
  BALL_NEST,
  BALL_REPEAT,
  BALL_TIMER,
  BALL_DIVE,
  BALL_LUXURY,
  BALL_DUSK,
  BALL_QUICK,
  BALL_TYPE_COUNT = 18
};

// 13 ingredienser: 8 vanlige (0..7) + 5 sjeldne kamp-ingredienser (8..12)
enum Ingredient : uint8_t {
  ING_APRI_RED = 0,
  ING_APRI_BLUE,
  ING_APRI_YELLOW,
  ING_APRI_GREEN,
  ING_APRI_PINK,
  ING_APRI_WHITE,
  ING_APRI_BLACK,
  ING_TUMBLESTONE,
  // Sjeldne kamp-ingredienser
  ING_IRON_ORE,
  ING_SPARK_CORE,
  ING_SEA_PEARL,
  ING_SHADOW_DUST,
  ING_HEART_DEW,
  ING_COUNT = 13,
  ING_COMMON_COUNT = 8,
  ING_RARE_START = 8,
  ING_NONE = 255
};

#define BAG_ING_MAX 99
#define MASTER_BALL_MAX 3
#define FORAGE_DAILY_CAP 10

struct IngDef {
  const char *name;
  const char *shortName;
  const char *source;
  uint16_t color;
  bool rare;
};

static const IngDef ING_TBL[ING_COUNT] = {
  { "Red Apricorn",    "Red Apri",   "Meadow/Forest",   PB565(0xe8, 0x38, 0x38), false },
  { "Blue Apricorn",   "Blue Apri",  "Beach/Snow",      PB565(0x38, 0x78, 0xf0), false },
  { "Yellow Apricorn", "Yel Apri",   "Meadow/Forest",   PB565(0xf0, 0xc8, 0x20), false },
  { "Green Apricorn",  "Grn Apri",   "Meadow/Forest",   PB565(0x38, 0xb8, 0x48), false },
  { "Pink Apricorn",   "Pink Apri",  "Meadow/Forest",   PB565(0xf0, 0x70, 0xa8), false },
  { "White Apricorn",  "Wht Apri",   "Beach/Peak/Snow", PB565(0xe8, 0xec, 0xf4), false },
  { "Black Apricorn",  "Blk Apri",   "Volcano/Peak",    PB565(0x38, 0x3c, 0x48), false },
  { "Tumblestone",     "Tumble",     "Volcano/Peak",    PB565(0xb8, 0x78, 0x48), false },
  { "Iron Ore",        "Iron Ore",   "Rock/Gnd/Steel",  PB565(0x90, 0x9c, 0xa8), true  },
  { "Spark Core",      "Spark",      "Elec/Fire/Drgn",  PB565(0xff, 0xa0, 0x18), true  },
  { "Sea Pearl",       "Pearl",      "Water/Ice/Bug",   PB565(0x50, 0xd0, 0xe8), true  },
  { "Shadow Dust",     "Shadow",     "Ghost/Dark/Psy",  PB565(0x88, 0x48, 0xc8), true  },
  { "Heart Dew",       "Heart Dew",  "Grass/Norm/Fgt",  PB565(0xf4, 0x64, 0x88), true  },
};

struct BallDef {
  const char *name;
  const char *tag;      // kort effekt-hint (UI)
  const char *desc;     // lengre beskrivelse (Item Bag)
  uint16_t colTop;
  uint16_t colBot;
  uint16_t colBand;
  uint8_t ing1;
  uint8_t ing2;
  bool craftable;
};

static const BallDef BALL_TBL[BALL_TYPE_COUNT] = {
  { "Poke Ball",   "1x",         "Standard 1.0x catch",
    PB565(0xe4, 0x38, 0x38), PB565(0xf8, 0xf8, 0xf8), PB565(0x20, 0x20, 0x24), ING_NONE, ING_NONE, true },
  { "Great Ball",  "1.5x",       "1.5x catch rate",
    PB565(0x2c, 0x78, 0xe8), PB565(0xf8, 0xf8, 0xf8), PB565(0xe4, 0x38, 0x38), ING_APRI_BLUE, ING_TUMBLESTONE, true },
  { "Ultra Ball",  "2x",         "2.0x catch rate",
    PB565(0x2c, 0x30, 0x38), PB565(0xf8, 0xf8, 0xf8), PB565(0xf4, 0xc8, 0x20), ING_APRI_BLACK, ING_IRON_ORE, true },
  { "Master Ball", "100%",       "Never fails (8th Gym prize)",
    PB565(0x80, 0x38, 0xc8), PB565(0xf8, 0xf8, 0xf8), PB565(0xe8, 0x48, 0x98), ING_NONE, ING_NONE, false },
  { "Fast Ball",   "4x SPD",     "4x if Base Speed >= 100",
    PB565(0xe8, 0x58, 0x20), PB565(0xf8, 0xf8, 0xf8), PB565(0xf8, 0xd8, 0x30), ING_APRI_WHITE, ING_SPARK_CORE, true },
  { "Level Ball",  "2-8x LV",    "2x/4x/8x vs lower level",
    PB565(0xe0, 0xa8, 0x28), PB565(0xf8, 0xf8, 0xf8), PB565(0xd8, 0x34, 0x34), ING_APRI_RED, ING_IRON_ORE, true },
  { "Heavy Ball",  "3x HVY",     "3x Rock/Steel or HP >= 100",
    PB565(0x68, 0x78, 0x8c), PB565(0xe8, 0xec, 0xf0), PB565(0x38, 0x60, 0xb0), ING_APRI_BLACK, ING_TUMBLESTONE, true },
  { "Moon Ball",   "4x MOON",    "4x Moon Stone evo lines",
    PB565(0x28, 0x48, 0x70), PB565(0xf0, 0xf4, 0xf8), PB565(0xf8, 0xd8, 0x30), ING_APRI_YELLOW, ING_SHADOW_DUST, true },
  { "Friend Ball", "200 FRD",    "Caught mon starts 200 friend",
    PB565(0x40, 0xb0, 0x48), PB565(0xf8, 0xf8, 0xf8), PB565(0xe4, 0x48, 0x38), ING_APRI_GREEN, ING_HEART_DEW, true },
  { "Love Ball",   "2-4x LOV",   "4x same line / 2x high bond",
    PB565(0xf4, 0x74, 0xa8), PB565(0xf8, 0xf0, 0xf4), PB565(0xff, 0xd0, 0xe4), ING_APRI_PINK, ING_HEART_DEW, true },
  { "Net Ball",    "3x W/B",     "3x Water or Bug Pokemon",
    PB565(0x28, 0xa8, 0xb8), PB565(0xf8, 0xf8, 0xf8), PB565(0x20, 0x24, 0x28), ING_APRI_GREEN, ING_SEA_PEARL, true },
  { "Nest Ball",   "<=3.9x LV",  "Stronger on low level (1-29)",
    PB565(0x68, 0xc0, 0x50), PB565(0xf8, 0xf8, 0xf0), PB565(0xc8, 0xa0, 0x38), ING_APRI_GREEN, ING_TUMBLESTONE, true },
  { "Repeat Ball", "3x DEX",     "3x if already in Pokedex",
    PB565(0xe0, 0x40, 0x28), PB565(0xf8, 0xf8, 0xf8), PB565(0xf0, 0xc8, 0x28), ING_APRI_RED, ING_HEART_DEW, true },
  { "Timer Ball",  "<=4x TRN",   "Stronger each turn (max 4x)",
    PB565(0xf0, 0xf0, 0xf0), PB565(0xf8, 0xf8, 0xf8), PB565(0xe0, 0x38, 0x30), ING_APRI_WHITE, ING_IRON_ORE, true },
  { "Dive Ball",   "3.5x SEA",   "3.5x at Beach/Sea biome",
    PB565(0x38, 0x98, 0xe8), PB565(0xd0, 0xec, 0xff), PB565(0x18, 0x50, 0x98), ING_APRI_BLUE, ING_SEA_PEARL, true },
  { "Luxury Ball", "1.2x+FRD",   "1.2x + 120 friend & full joy",
    PB565(0x24, 0x24, 0x2c), PB565(0x34, 0x34, 0x3c), PB565(0xe8, 0xb0, 0x28), ING_APRI_PINK, ING_SHADOW_DUST, true },
  { "Dusk Ball",   "3.5x NGT",   "3.5x at night or Volcano/Peak",
    PB565(0x28, 0x80, 0x40), PB565(0x20, 0x24, 0x28), PB565(0xd8, 0x38, 0x30), ING_APRI_BLACK, ING_SHADOW_DUST, true },
  { "Quick Ball",  "4x T1",      "4x on Turn 1 of wild battle",
    PB565(0x38, 0x90, 0xf0), PB565(0x38, 0x90, 0xf0), PB565(0xf8, 0xd8, 0x28), ING_APRI_YELLOW, ING_SPARK_CORE, true },
};

// Sjelden kamp-ingrediens bestemt av Pokémon-type (0..16)
static inline uint8_t rareIngredientForType(uint8_t t) {
  switch (t) {
    case 11: case 8: case 15:              return ING_IRON_ORE;    // Rock / Ground / Steel
    case 4:  case 1: case 13:              return ING_SPARK_CORE;  // Electric / Fire / Dragon
    case 2:  case 5: case 10:              return ING_SEA_PEARL;   // Water / Ice / Bug
    case 12: case 16: case 9:              return ING_SHADOW_DUST; // Ghost / Dark / Psychic
    default:                               return ING_HEART_DEW;   // Grass / Normal / Fighting / Poison / Flying
  }
}

// Biom-tilpasset vanlig ingrediens (0=Meadow, 1=Beach, 2=Forest, 3=Volcano, 4=Peak, 5=Snow)
static inline uint8_t pickBiomeCommonIngredient(uint8_t biome, uint32_t rng) {
  static const uint8_t MEADOW[]  = { ING_APRI_GREEN, ING_APRI_RED, ING_APRI_YELLOW, ING_APRI_PINK };
  static const uint8_t BEACH[]   = { ING_APRI_BLUE, ING_APRI_WHITE };
  static const uint8_t FOREST[]  = { ING_APRI_GREEN, ING_APRI_RED, ING_APRI_YELLOW, ING_APRI_PINK };
  static const uint8_t VOLCANO[] = { ING_APRI_BLACK, ING_TUMBLESTONE, ING_APRI_RED };
  static const uint8_t PEAK[]    = { ING_APRI_BLACK, ING_TUMBLESTONE, ING_APRI_WHITE };
  static const uint8_t SNOW[]    = { ING_APRI_WHITE, ING_APRI_BLUE, ING_TUMBLESTONE };
  switch (biome) {
    case 1: return BEACH[rng % 2];
    case 2: return FOREST[rng % 4];
    case 3: return VOLCANO[rng % 3];
    case 4: return PEAK[rng % 3];
    case 5: return SNOW[rng % 3];
    default: return MEADOW[rng % 4];
  }
}

// Moon Stone-evolusjonslinjer (Gen 1-3): Nidoran F/M, Clefairy, Jigglypuff, Skitty + evo/pre-evo
static inline bool isMoonBallSpecies(int16_t sp) {
  if (sp >= 29 && sp <= 36) return true;   // Nidoran F/M-linjene + Clefairy/Clefable
  if (sp == 39 || sp == 40) return true;   // Jigglypuff/Wigglytuff
  if (sp == 173 || sp == 174) return true; // Cleffa / Igglybuff
  if (sp == 300 || sp == 301) return true; // Skitty / Delcatty
  return false;
}

// Sjekker om to arter tilhører samme evolusjonslinje (inkl. forgrenede linjer som Eevee/Oddish/Tyrogue)
static inline bool sameEvoLine(int16_t a, int16_t b) {
  if (a < 1 || a > DEX_COUNT || b < 1 || b > DEX_COUNT) return false;
  if (a == b) return true;
  // Spesielle forgreninger som ikke kun er én lineær evolvesTo-kjede
  auto family = [](int16_t s) -> int16_t {
    if (s == 133 || s == 134 || s == 135 || s == 136 || s == 196 || s == 197) return 133;  // Eevee
    if (s == 43 || s == 44 || s == 45 || s == 182) return 43;                              // Oddish
    if (s == 60 || s == 61 || s == 62 || s == 186) return 60;                              // Poliwag
    if (s == 79 || s == 80 || s == 199) return 79;                                         // Slowpoke
    if (s == 236 || s == 106 || s == 107 || s == 237) return 236;                          // Tyrogue
    if (s >= 265 && s <= 269) return 265;                                                  // Wurmple
    if (s == 290 || s == 291 || s == 292) return 290;                                      // Nincada
    if (s == 366 || s == 367 || s == 368) return 366;                                      // Clamperl
    return 0;
  };
  int16_t fa = family(a), fb = family(b);
  if (fa && fa == fb) return true;
  // Følg evolvesTo opp til 3 steg fra begge sider
  int16_t cur = a;
  for (int i = 0; i < 3 && cur >= 1 && cur <= DEX_COUNT; i++) {
    cur = (int16_t)DEX_TBL[cur].evolvesTo;
    if (cur == b) return true;
  }
  cur = b;
  for (int i = 0; i < 3 && cur >= 1 && cur <= DEX_COUNT; i++) {
    cur = (int16_t)DEX_TBL[cur].evolvesTo;
    if (cur == a) return true;
  }
  return false;
}

// Fangstmultiplikator * 10 (10 = 1.0x, 15 = 1.5x, 35 = 3.5x, 40 = 4.0x, 80 = 8.0x).
// Master Ball håndteres separat (100 % garantert fangst, returnerer 255 som signal).
static inline uint16_t calcBallCatchMult10(
    uint8_t ball, int16_t wildSpec, uint16_t wildLv,
    int16_t activeSpec, uint16_t activeLv, uint8_t activeFriend,
    bool registered, uint8_t biome, bool night, uint8_t turn) {
  if (wildSpec < 1 || wildSpec > DEX_COUNT) return 10;
  const DexEntry &e = DEX_TBL[wildSpec];
  switch (ball) {
    case BALL_POKE:   return 10;
    case BALL_GREAT:  return 15;
    case BALL_ULTRA:  return 20;
    case BALL_MASTER: return 255;
    case BALL_FAST:   return e.bSpe >= 100 ? 40 : 10;
    case BALL_LEVEL:
      if (activeLv >= wildLv * 4u) return 80;
      if (activeLv >= wildLv * 2u) return 40;
      if (activeLv > wildLv) return 20;
      return 10;
    case BALL_HEAVY:
      return (e.type == 11 || e.type2 == 11 || e.type == 15 || e.type2 == 15 || e.bHp >= 100) ? 30 : 10;
    case BALL_MOON:
      return isMoonBallSpecies(wildSpec) ? 40 : 10;
    case BALL_FRIEND: return 10;
    case BALL_LOVE:
      if (sameEvoLine(wildSpec, activeSpec)) return 40;
      if (activeFriend >= 180) return 20;
      return 10;
    case BALL_NET:
      return (e.type == 2 || e.type2 == 2 || e.type == 10 || e.type2 == 10) ? 30 : 10;
    case BALL_NEST:
      // Bulbapedia Gen 3: max(1.0, (40 - level) / 10.0)
      return wildLv < 30 ? (uint16_t)(40 - wildLv) : 10;
    case BALL_REPEAT:
      return registered ? 30 : 10;
    case BALL_TIMER: {
      // 1.0 + 0.3 * turns, maks 4.0x ved 10+ turer
      uint16_t m = (uint16_t)(10 + (uint16_t)turn * 3u);
      return m > 40 ? 40 : m;
    }
    case BALL_DIVE:
      return (biome == 1) ? 35 : 10;  // Beach/Sea
    case BALL_LUXURY: return 12;
    case BALL_DUSK:
      return (night || biome == 3 || biome == 4) ? 35 : 10;  // Natt eller Volcano/Peak (grotte/fjell)
    case BALL_QUICK:
      return (turn == 0) ? 40 : 10;  // Tur 1 (før første tur er spilt)
    default: return 10;
  }
}
