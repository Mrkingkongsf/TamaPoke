#include "battle.h"
#include "dex.h"
#include "audio.h"
#include "moves_data.h"
#include <stdio.h>
#include <string.h>

Battle gBattle;

static_assert(sizeof(LEARN_OFF) / sizeof(LEARN_OFF[0]) == DEX_COUNT + 1,
              "LEARN_OFF must have one offset per species plus the end");

uint8_t moveCount() { return (uint8_t)MOVE_COUNT; }

const MoveDef &moveDef(uint8_t id) {
  if (id >= MOVE_COUNT) return MOVE_TBL[0];
  return MOVE_TBL[id];
}

void fillLearnset(int16_t species, uint16_t level, uint8_t out[4], uint8_t pp[4]) {
  out[0] = out[1] = out[2] = out[3] = 0;
  pp[0] = pp[1] = pp[2] = pp[3] = moveDef(0).pp;
  if (species < 1 || species > DEX_COUNT) return;
  // LEARN_OFF has DEX_COUNT + 1 entries: species N is [LEARN_OFF[N-1], LEARN_OFF[N])
  // (tools/gen_moves.py starts offs at 0 for #1). [N, N+1) gave every species the next
  // one's moves and read past the end for Mew (#151).
  uint16_t a = LEARN_OFF[species - 1];
  uint16_t b = LEARN_OFF[species];
  uint8_t got[8];
  uint8_t n = 0;
  for (uint16_t i = a; i < b; i++) {
    if (LEARN_LV[i] > level) continue;
    uint8_t mv = LEARN_MV[i];
    bool dup = false;
    for (uint8_t k = 0; k < n; k++) if (got[k] == mv) { dup = true; break; }
    if (dup) continue;
    if (n < 8) got[n++] = mv;
    else {
      memmove(got, got + 1, 7);
      got[7] = mv;
    }
  }
  uint8_t start = n > 4 ? n - 4 : 0;
  uint8_t pick[4], k = 0;
  for (uint8_t i = start; i < n && k < 4; i++) pick[k++] = got[i];
  // Som ville Pokemon i spillene: minst to angrep. Med bare ett tok kampen samme
  // angrep hver runde; Growl (eller Tackle) fyller paa.
  if (k == 0) { pick[k++] = 0; pick[k++] = 1; }    // ingenting laert ennaa: Tackle + Growl
  else if (k == 1) pick[k++] = pick[0] == 1 ? 0 : 1;  // 1 = GROWL, 0 = TACKLE
  // Tackle (id 0) maa ligge paa plass 0, ellers leses den som tom plass (movesInUse)
  for (uint8_t i = 1; i < k; i++)
    if (pick[i] == 0) { pick[i] = pick[0]; pick[0] = 0; break; }
  for (uint8_t j = 0; j < k; j++) {
    out[j] = pick[j];
    pp[j] = moveDef(pick[j]).pp;
  }
}

uint8_t movesLearnedInRange(int16_t species, uint16_t fromLv, uint16_t toLv,
                            uint8_t *out, uint8_t cap) {
  if (!out || !cap || species < 1 || species > DEX_COUNT || toLv <= fromLv) return 0;
  // LEARN_OFF has DEX_COUNT + 1 entries: species N is [LEARN_OFF[N-1], LEARN_OFF[N])
  // (tools/gen_moves.py starts offs at 0 for #1). [N, N+1) gave every species the next
  // one's moves and read past the end for Mew (#151).
  uint16_t a = LEARN_OFF[species - 1];
  uint16_t b = LEARN_OFF[species];
  uint8_t n = 0;
  for (uint16_t i = a; i < b && n < cap; i++) {
    if (LEARN_LV[i] <= fromLv || LEARN_LV[i] > toLv) continue;
    uint8_t mv = LEARN_MV[i];
    bool dup = false;
    for (uint8_t k = 0; k < n; k++) if (out[k] == mv) { dup = true; break; }
    if (!dup) out[n++] = mv;
  }
  return n;
}

void battlerMoves(uint8_t type, uint16_t level, uint8_t out[4]) {
  uint8_t pp[4];
  int16_t spec = 19;
  for (int d = 1; d <= DEX_COUNT; d++)
    if (DEX_TBL[d].type == type) { spec = (int16_t)d; break; }
  fillLearnset(spec, level, out, pp);
}

// Gen 3 (FireRed/LeafGreen/Emerald) type chart (x10), 17 types.
static const uint8_t CHART[TYPE_COUNT][TYPE_COUNT] = {
  //                  N  Fi Wa Gr El Ic Fg Po Gd Ps Bu Ro Gh Dr Fl St Dk
  /* normal    */ { 10,10,10,10,10,10,10,10,10,10,10, 5, 0,10,10, 5,10 },
  /* fire      */ { 10, 5, 5,20,10,20,10,10,10,10,20, 5,10, 5,10,20,10 },
  /* water     */ { 10,20, 5, 5,10,10,10,10,20,10,10,20,10, 5,10,10,10 },
  /* grass     */ { 10, 5,20, 5,10,10,10, 5,20,10, 5,20,10, 5, 5, 5,10 },
  /* electric  */ { 10,10,20, 5, 5,10,10,10, 0,10,10,10,10, 5,20,10,10 },
  /* ice       */ { 10, 5, 5,20,10, 5,10,10,20,10,10,10,10,20,20, 5,10 },
  /* fighting  */ { 20,10,10,10,10,20,10, 5,10, 5, 5,20, 0,10, 5,20,20 },
  /* poison    */ { 10,10,10,20,10,10,10, 5, 5,10,10, 5, 5,10,10, 0,10 },
  /* ground    */ { 10,20,10, 5,20,10,10,20,10,10, 5,20,10,10, 0,20,10 },
  /* psychic   */ { 10,10,10,10,10,10,20,20,10, 5,10,10,10,10,10, 5, 0 },
  /* bug       */ { 10, 5,10,20,10,10, 5, 5,10,20,10,10, 5,10, 5, 5,20 },
  /* rock      */ { 10,20,10,10,10,20, 5,10, 5,10,20,10,10,10,20, 5,10 },
  /* ghost     */ {  0,10,10,10,10,10,10,10,10,20,10,10,20,10,10, 5, 5 },
  /* dragon    */ { 10,10,10,10,10,10,10,10,10,10,10,10,10,20,10, 5,10 },
  /* flying    */ { 10,10,10,20, 5,10,20,10,10,10,20, 5,10,10,10, 5,10 },
  /* steel     */ { 10, 5, 5,10, 5,20,10,10,10,10,10,20,10,10,10, 5,10 },
  /* dark      */ { 10,10,10,10,10,10, 5,10,10,20,10,10,20,10,10, 5, 5 },
};

uint8_t typeMul(uint8_t atkType, uint8_t defType) {
  if (atkType >= TYPE_COUNT || defType >= TYPE_COUNT) return 10;
  return CHART[atkType][defType];
}

uint8_t typeMul2(uint8_t atkType, uint8_t d1, uint8_t d2) {
  uint8_t a = typeMul(atkType, d1);
  if (d2 >= TYPE_COUNT) return a;
  uint8_t b = typeMul(atkType, d2);
  uint16_t p = (uint16_t)a * b / 10;
  if (p > 40) p = 40;
  return (uint8_t)p;
}

uint16_t stageMul(uint16_t stat, int8_t stage) {
  if (stage > 6) stage = 6;
  if (stage < -6) stage = -6;
  uint16_t num = 2, den = 2;
  if (stage > 0) num = (uint16_t)(2 + stage);
  else if (stage < 0) den = (uint16_t)(2 - stage);
  return (uint16_t)((uint32_t)stat * num / den);
}

uint16_t calcDamage(const Battler &atk, const Battler &def, const MoveDef &mv,
                    bool crit, uint8_t tmul, uint8_t roll) {
  if (mv.power == 0 || tmul == 0) return 0;
  // Gen 3: fysisk/spesiell bestemmes av typen, men Sp.Atk og Sp.Def er separate
  bool special = gen3SpecialType(mv.type);
  uint16_t A = special ? stageMul(atk.spa, atk.spaStage) : stageMul(atk.atk, atk.atkStage);
  uint16_t D = special ? stageMul(def.spd, def.spdStage) : stageMul(def.def, def.defStage);
  // Yellow: brann halverer fysisk angrep (ikke ved kritisk treff)
  if (!special && atk.status == ST_BURN && !crit) A = A / 2;
  if (A < 1) A = 1;
  if (D < 1) D = 1;
  uint32_t d = (2u * atk.level / 5u + 2u);
  d = d * mv.power * A / D;
  d = d / 50u + 2u;
  if (mv.type == atk.type || mv.type == atk.type2) d = d * 15 / 10;
  d = d * tmul / 10;
  if (crit) d *= 2;
  d = d * (85u + (roll % 16u)) / 100u;
  if (d < 1) d = 1;
  if (d > 999) d = 999;
  return (uint16_t)d;
}

uint16_t xpForWin(const Battler &foe, bool trainer) {
  const DexEntry &e = DEX_TBL[foe.species >= 1 && foe.species <= DEX_COUNT ? foe.species : 1];
  uint16_t sp = (uint16_t)((e.bSpa + e.bSpd) / 2);
  uint16_t base = (uint16_t)((e.bHp + e.bAtk + e.bDef + sp + e.bSpe) / 5);
  uint32_t xp = (uint32_t)base * foe.level / 7;
  if (trainer) xp = xp * 3 / 2;
  if (xp < 16) xp = 16;
  if (xp > 400) xp = 400;
  return (uint16_t)xp;
}

static uint16_t hpMaxOf(const DexEntry &e, uint16_t lvl, uint8_t gene) {
  return (uint16_t)e.bHp * gene / 100 + lvl * 2 + 10;
}

static uint16_t statOf(uint8_t base, uint8_t gene, uint16_t lvl, uint8_t tr) {
  return (uint16_t)base * gene / 100 + lvl + tr;
}

void battlerFromMon(Battler &out, const Pet &p, const Mon &m, uint8_t slot) {
  memset(&out, 0, sizeof(out));
  if (m.speciesId < 1 || m.speciesId > DEX_COUNT) return;
  const DexEntry &e = DEX_TBL[m.speciesId];
  uint16_t lv = Pet::monLevel(m);
  out.species = m.speciesId;
  out.shiny = m.shiny;
  out.level = lv;
  uint8_t geneHp = (uint8_t)((m.geneAtk + m.geneDef + m.geneSpe) / 3);
  out.hpMax = hpMaxOf(e, lv, geneHp);
  out.hp = m.curHp;  // 0 = besvimet. Klekking setter full HP.
  if (out.hp > out.hpMax) out.hp = out.hpMax;
  out.status = m.status;
  if (out.status > ST_FRZ) out.status = ST_NONE;
  out.atk = Pet::monAtk(m);
  out.def = Pet::monDef(m);
  uint8_t gSp = (uint8_t)((m.geneAtk + m.geneDef + m.geneSpe) / 3);
  uint8_t tSp = (uint8_t)((m.trAtk + m.trDef) / 2);
  uint8_t bSp = (uint8_t)((e.bSpa + e.bSpd) / 2);
  out.spa = out.spd = statOf(bSp, gSp, lv, tSp);
  out.spe = Pet::monSpe(m);
  out.critBonus = friendCritBonus(monFriendship(m));  // brukes bare utenfor PvP
  if (p.fullness < 30) {
    out.atk = out.atk * 8 / 10;
    out.spa = out.spa * 8 / 10;
    out.spd = out.spa;
  }
  if (p.energy < 30) out.spe = out.spe * 8 / 10;
  out.type = e.type;
  out.type2 = e.type2;
  memcpy(out.moves, m.moves, 4);
  memcpy(out.pp, m.pp, 4);
  bool empty = true;
  for (int i = 0; i < 4; i++) if (out.moves[i]) empty = false;
  if (empty) fillLearnset(m.speciesId, lv, out.moves, out.pp);
  strncpy(out.nick, m.nick[0] ? m.nick : e.name, sizeof(out.nick) - 1);
  out.partySlot = slot;
}

void battlerFromPet(Battler &out, const Pet &p) {
  battlerFromMon(out, p, p.party[p.active], p.active);
}

void monFromBattler(Mon &out, const Battler &b) {
  memset(&out, 0, sizeof(out));
  out.speciesId = b.species;
  out.shiny = b.shiny;
  out.xp = xpToReachLevel(b.level, (b.species >= 1 && b.species <= DEX_COUNT) ? DEX_TBL[b.species].growth : 0);
  out.geneAtk = out.geneDef = out.geneSpe = 100;
  memcpy(out.moves, b.moves, 4);
  memcpy(out.pp, b.pp, 4);
  strncpy(out.nick, b.nick, sizeof(out.nick) - 1);
}

// Regionale villtabeller (Kanto 0 / Johto 1 / Hoenn 2), 6 biomer, dag + natt + 1% spesial
static const int16_t WILD_DAY[3][6][10] = {
  // Region 0: KANTO (1-151)
  {
    { 16, 19, 21, 29, 32, 52, 39, 56, 84, 63 },      // MEADOW
    { 129, 72, 98, 54, 60, 118, 116, 90, 120, 79 },  // BEACH
    { 10, 13, 43, 69, 46, 48, 23, 102, 127, 123 },   // FOREST
    { 77, 58, 37, 109, 88, 81, 100, 92, 126, 125 },  // VOLCANO
    { 74, 41, 66, 27, 50, 104, 111, 95, 35, 96 },    // PEAK
    { 86, 90, 54, 79, 98, 61, 42, 124, 87, 91 },     // SNOW
  },
  // Region 1: JOHTO (152-251)
  {
    { 161, 163, 179, 187, 190, 203, 209, 234, 241, 177 },  // MEADOW: Sentret Hoothoot Mareep Hoppip Aipom Girafarig Snubbull Stantler Miltank Natu
    { 183, 194, 170, 222, 223, 211, 226, 195, 171, 224 },  // BEACH: Marill Wooper Chinchou Corsola Remoraid Qwilfish Mantine Quagsire Lanturn Octillery
    { 165, 167, 191, 193, 204, 198, 214, 185, 166, 168 },  // FOREST: Ledyba Spinarak Sunkern Yanma Pineco Murkrow Heracross Sudowoodo Ledian Ariados
    { 218, 228, 219, 229, 206, 207, 231, 205, 227, 246 },  // VOLCANO: Slugma Houndour Magcargo Houndoom Dunsparce Gligar Phanpy Forretress Skarmory Larvitar
    { 207, 213, 216, 231, 201, 200, 202, 227, 246, 217 },  // PEAK: Gligar Shuckle Teddiursa Phanpy Unown Misdreavus Wobbuffet Skarmory Larvitar Ursaring
    { 220, 225, 215, 221, 194, 183, 200, 216, 226, 215 },  // SNOW: Swinub Delibird Sneasel Piloswine Wooper Marill Misdreavus Teddiursa Mantine Sneasel
  },
  // Region 2: HOENN (252-386)
  {
    { 261, 263, 276, 300, 309, 311, 312, 315, 335, 336 },  // MEADOW: Poochyena Zigzagoon Taillow Skitty Electrike Plusle Minun Roselia Zangoose Seviper
    { 278, 270, 318, 320, 339, 341, 366, 370, 279, 319 },  // BEACH: Wingull Lotad Carvanha Wailmer Barboach Corphish Clamperl Luvdisc Pelipper Sharpedo
    { 265, 273, 283, 285, 287, 290, 313, 314, 331, 357 },  // FOREST: Wurmple Seedot Surskit Shroomish Slakoth Nincada Volbeat Illumise Cacnea Tropius
    { 322, 324, 325, 316, 328, 337, 338, 343, 323, 327 },  // VOLCANO: Numel Torkoal Spoink Gulpin Trapinch Lunatone Solrock Baltoy Camerupt Spinda
    { 293, 296, 299, 302, 303, 304, 307, 333, 353, 355 },  // PEAK: Whismur Makuhita Nosepass Sableye Mawile Aron Meditite Swablu Shuppet Duskull
    { 361, 363, 364, 362, 358, 359, 333, 355, 369, 361 },  // SNOW: Snorunt Spheal Sealeo Glalie Chimecho Absol Swablu Duskull Relicanth Snorunt
  },
};
static const int16_t WILD_NIGHT[3][6][4] = {
  // Region 0: KANTO
  {
    { 52, 92, 96, 63 },    { 120, 98, 41, 79 },   { 48, 46, 92, 102 },
    { 109, 92, 100, 126 }, { 41, 35, 96, 95 },    { 41, 42, 55, 80 },
  },
  // Region 1: JOHTO
  {
    { 163, 198, 200, 164 }, { 170, 194, 223, 171 }, { 167, 198, 168, 200 },
    { 228, 218, 229, 200 }, { 200, 215, 207, 202 }, { 215, 220, 225, 200 },
  },
  // Region 2: HOENN
  {
    { 261, 262, 353, 359 }, { 318, 270, 339, 319 }, { 353, 355, 302, 285 },
    { 337, 355, 322, 324 }, { 302, 353, 355, 337 }, { 361, 355, 359, 363 },
  },
};
static const char *const BIOME_NAME[6] = {
  "MEADOW", "BEACH", "FOREST", "VOLCANO", "PEAK", "SNOW"
};
static const char *const REGION_NAME[3] = { "KANTO", "JOHTO", "HOENN" };
static const uint16_t SLOT_AT[10] = { 51, 102, 141, 166, 191, 216, 229, 242, 253, 256 };

// 1 % spesial-pool per region og biom (5 arter hver)
static const int16_t SP_POOL[3][6][5] = {
  // Region 0: KANTO
  {
    { 145, 18, 22, 57, 85 },     // MEADOW: Zapdos
    { 130, 121, 73, 55, 99 },    // BEACH
    { 123, 127, 114, 12, 15 },   // FOREST
    { 146, 145, 59, 126, 125 },  // VOLCANO: Moltres Zapdos
    { 150, 112, 105, 36, 75 },   // PEAK: Mewtwo
    { 144, 87, 91, 124, 42 },    // SNOW: Articuno
  },
  // Region 1: JOHTO
  {
    { 243, 181, 241, 203, 178 }, // MEADOW: Raikou Ampharos Miltank Girafarig Xatu
    { 245, 249, 184, 171, 226 }, // BEACH: Suicune Lugia Azumarill Lanturn Mantine
    { 214, 212, 189, 193, 205 }, // FOREST: Heracross Scizor Jumpluff Yanma Forretress
    { 244, 250, 229, 219, 208 }, // VOLCANO: Entei Ho-Oh Houndoom Magcargo Steelix
    { 248, 227, 232, 217, 208 }, // PEAK: Tyranitar Skarmory Donphan Ursaring Steelix
    { 245, 221, 215, 225, 226 }, // SNOW: Suicune Piloswine Sneasel Delibird Mantine
  },
  // Region 2: HOENN
  {
    { 380, 381, 310, 277, 289 }, // MEADOW: Latias Latios Manectric Swellow Slaking
    { 382, 350, 321, 319, 342 }, // BEACH: Kyogre Milotic Wailord Sharpedo Crawdaunt
    { 384, 286, 357, 332, 275 }, // FOREST: Rayquaza Breloom Tropius Cacturne Shiftry
    { 383, 323, 324, 330, 306 }, // VOLCANO: Groudon Camerupt Torkoal Flygon Aggron
    { 377, 379, 373, 376, 306 }, // PEAK: Regirock Registeel Salamence Metagross Aggron
    { 378, 365, 362, 359, 334 }, // SNOW: Regice Walrein Glalie Absol Altaria
  },
};

static bool wildIsSpecial(uint32_t rng) { return (rng % 100) == 7; }

const char *battleBiomeName(uint8_t biome) {
  if (biome > 5) biome = 0;
  return BIOME_NAME[biome];
}

const char *battleRegionName(uint8_t region) {
  if (region > 2) region = 0;
  return REGION_NAME[region];
}

uint8_t battlePickTravelBiome(uint8_t currentBiome, uint32_t rng) {
  if (currentBiome > 5) currentBiome = 0;
  return (uint8_t)((currentBiome + 1u + (rng % 5u)) % 6u);
}

uint8_t battleWildSpecies16(uint8_t biome, bool night, bool special, int16_t *out, uint8_t cap, uint8_t region) {
  if (biome > 5) biome = 0;
  if (region > 2) region = 0;
  uint8_t n = 0;
  if (special) {
    for (uint8_t i = 0; i < 5 && n < cap; i++) out[n++] = SP_POOL[region][biome][i];
    return n;
  }
  for (uint8_t i = 0; i < 10 && n < cap; i++)
    out[n++] = (night && i >= 6) ? WILD_NIGHT[region][biome][i - 6] : WILD_DAY[region][biome][i];
  return n;
}

uint8_t battleWildSpecies(uint8_t biome, bool night, bool special, uint8_t *out, uint8_t cap) {
  int16_t tmp[10];
  uint8_t n = battleWildSpecies16(biome, night, special, tmp, cap > 10 ? 10 : cap, 0);
  for (uint8_t i = 0; i < n; i++) out[i] = (uint8_t)tmp[i];
  return n;
}

// for lavt nivå for en utviklet art: møt forformen i stedet (ingen Lv 6 Golbat)
static int16_t wildDevolve(int16_t spec, int16_t lv) {
  for (int guard = 0; guard < 3; guard++) {
    int16_t pre = 0;
    for (int16_t d = 1; d <= DEX_COUNT; d++)
      if (DEX_TBL[d].evolvesTo == spec) { pre = d; break; }
    if (!pre) break;
    const DexEntry &p = DEX_TBL[pre];
    int16_t need = (p.evoMethod == EVO_LEVEL && p.evolveLevel) ? (int16_t)p.evolveLevel : 30;
    if (lv >= need) break;
    spec = pre;
  }
  return spec;
}

// vaer: 40 % sjanse for at en art av vaerets typer fra stedets liste dukker opp i stedet
// (flere vann-Pokemon i regn osv.). Ingen art blir eksklusiv for et vaer.
int16_t weatherSpawn(int16_t spec, uint32_t rng, uint8_t biome, bool night, uint8_t region, uint8_t weather) {
  uint8_t types[2];
  uint8_t nt = weatherBoostTypes(weather, types);
  if (!nt || ((rng >> 12) % 100) >= WEATHER_SPAWN_PCT) return spec;
  int16_t pool[24];
  uint8_t n = 0;
  auto add = [&](int16_t s) {
    if (s < 1 || s > DEX_COUNT || n >= 24) return;
    const DexEntry &e = DEX_TBL[s];
    bool hit = false;
    for (uint8_t k = 0; k < nt; k++) hit = hit || e.type == types[k] || e.type2 == types[k];
    if (!hit) return;
    for (uint8_t k = 0; k < n; k++) if (pool[k] == s) return;
    pool[n++] = s;
  };
  for (uint8_t i = 0; i < 10; i++) add(WILD_DAY[region][biome][i]);
  if (night) for (uint8_t i = 0; i < 4; i++) add(WILD_NIGHT[region][biome][i]);
  // stedet har faa av typen (regn paa engen): vanlige arter av typen fra regionen
  if (n < 3) {
    int16_t lo = region == 0 ? 1 : (region == 1 ? DEX_KANTO_MAX + 1 : DEX_JOHTO_MAX + 1);
    int16_t hi = region == 0 ? DEX_KANTO_MAX : (region == 1 ? DEX_JOHTO_MAX : DEX_HOENN_MAX);
    for (int16_t d = lo; d <= hi; d++)
      if (DEX_TBL[d].rarity == R_COMUN && !isEggExclusive(d)) add(d);
  }
  if (!n) return spec;
  return pool[(rng >> 20) % n];
}

static void fillWild(Battler &out, uint16_t playerLevel, uint32_t rng,
                     uint8_t biome, bool night, uint8_t region, uint8_t weather = 0) {
  memset(&out, 0, sizeof(out));
  if (biome > 5) biome = 0;
  if (region > 2) region = 0;
  int16_t spec;
  int16_t lv = (int16_t)playerLevel - 3 + (int16_t)((rng >> 8) % 6);
  if (wildIsSpecial(rng)) {
    spec = SP_POOL[region][biome][(rng / 100) % 5];
    lv = (int16_t)playerLevel + (DEX_TBL[spec].rarity == R_LEGENDARIO ? 5 : 2);
  } else {
    uint8_t roll = (uint8_t)(rng & 255);
    uint8_t slot = 9;
    for (uint8_t i = 0; i < 10; i++) {
      if (roll < SLOT_AT[i]) { slot = i; break; }
    }
    spec = (night && slot >= 6) ? WILD_NIGHT[region][biome][slot - 6] : WILD_DAY[region][biome][slot];
    spec = weatherSpawn(spec, rng, biome, night, region, weather);
    if (slot >= 8) lv += 1;
    if (night) lv -= 1;
  }
  if (lv < 2) lv = 2;
  if (lv > 80) lv = 80;
  if (!wildIsSpecial(rng)) spec = wildDevolve(spec, lv);
  const DexEntry &e = DEX_TBL[spec];
  out.species = spec;
  out.level = (uint16_t)lv;
  uint8_t gene = 90 + (uint8_t)(rng % 21);
  out.hpMax = hpMaxOf(e, out.level, gene);
  out.hp = out.hpMax;
  out.atk = statOf(e.bAtk, gene, out.level, 0);
  out.def = statOf(e.bDef, gene, out.level, 0);
  out.spa = statOf(e.bSpa, gene, out.level, 0);
  out.spd = statOf(e.bSpd, gene, out.level, 0);
  out.spe = statOf(e.bSpe, gene, out.level, 0);
  out.type = e.type;
  out.type2 = e.type2;
  fillLearnset(spec, out.level, out.moves, out.pp);
  strncpy(out.nick, e.name, sizeof(out.nick) - 1);
}

void battlerMakeWild(Battler &out, uint16_t playerLevel, uint32_t rng) {
  fillWild(out, playerLevel, rng, 0, false, 0);
}

void battlerMakeWild(Battler &out, uint16_t playerLevel, uint32_t rng,
                     uint8_t biome, bool night, uint8_t region, uint8_t weather) {
  fillWild(out, playerLevel, rng, biome, night, region, weather);
}

// Authentic gym parties: Kanto (FireRed/LeafGreen), Johto (Gold/Silver/Crystal), Hoenn (Emerald).
struct GymSlot { int16_t species; uint8_t level; };
struct GymDef { const char *leader; const GymSlot *slot; uint8_t n; };
// Kanto Gym Leaders (Region 0 - FireRed/LeafGreen)
static const GymSlot G_BROCK[]    = { { 74, 12 }, { 95, 14 } };
static const GymSlot G_MISTY[]    = { { 120, 18 }, { 121, 21 } };
static const GymSlot G_SURGE[]    = { { 100, 21 }, { 25, 18 }, { 26, 24 } };
static const GymSlot G_ERIKA[]    = { { 71, 29 }, { 114, 24 }, { 45, 29 } };
static const GymSlot G_KOGA[]     = { { 109, 37 }, { 89, 39 }, { 109, 37 }, { 110, 43 } };
static const GymSlot G_SABRINA[]  = { { 64, 38 }, { 122, 37 }, { 49, 38 }, { 65, 43 } };
static const GymSlot G_BLAINE[]   = { { 58, 42 }, { 77, 40 }, { 78, 42 }, { 59, 47 } };
static const GymSlot G_GIOVANNI[] = { { 111, 45 }, { 51, 42 }, { 31, 44 }, { 34, 45 }, { 111, 50 } };
// Johto Gym Leaders (Region 1 - Gold/Silver/Crystal)
static const GymSlot G_FALKNER[]  = { { 16, 7 }, { 17, 9 } };
static const GymSlot G_BUGSY[]    = { { 11, 14 }, { 14, 14 }, { 123, 16 } };
static const GymSlot G_WHITNEY[]  = { { 35, 18 }, { 241, 20 } };
static const GymSlot G_MORTY[]    = { { 92, 21 }, { 93, 21 }, { 93, 23 }, { 94, 25 } };
static const GymSlot G_CHUCK[]    = { { 57, 27 }, { 62, 30 } };
static const GymSlot G_JASMINE[]  = { { 81, 30 }, { 81, 30 }, { 208, 35 } };
static const GymSlot G_PRYCE[]    = { { 86, 27 }, { 87, 29 }, { 221, 31 } };
static const GymSlot G_CLAIR[]    = { { 148, 37 }, { 148, 37 }, { 148, 37 }, { 230, 40 } };
// Hoenn Gym Leaders (Region 2 - Emerald)
static const GymSlot G_ROXANNE[]  = { { 74, 12 }, { 74, 12 }, { 299, 15 } };
static const GymSlot G_BRAWLY[]   = { { 66, 16 }, { 307, 16 }, { 296, 19 } };
static const GymSlot G_WATTSON[]  = { { 100, 20 }, { 309, 20 }, { 82, 22 }, { 310, 24 } };
static const GymSlot G_FLANNERY[] = { { 322, 24 }, { 218, 24 }, { 323, 26 }, { 324, 29 } };
static const GymSlot G_NORMAN[]   = { { 327, 27 }, { 288, 27 }, { 264, 29 }, { 289, 31 } };
static const GymSlot G_WINONA[]   = { { 333, 29 }, { 357, 29 }, { 279, 30 }, { 227, 31 }, { 334, 33 } };
static const GymSlot G_TATELIZA[] = { { 344, 41 }, { 178, 41 }, { 337, 42 }, { 338, 42 } };
static const GymSlot G_JUAN[]     = { { 370, 41 }, { 340, 41 }, { 364, 43 }, { 342, 43 }, { 230, 46 } };

static const GymDef GYM_TEAM[3][8] = {
  {
    { "Brock", G_BROCK, 2 },       { "Misty", G_MISTY, 2 },
    { "Surge", G_SURGE, 3 },       { "Erika", G_ERIKA, 3 },
    { "Koga", G_KOGA, 4 },         { "Sabrina", G_SABRINA, 4 },
    { "Blaine", G_BLAINE, 4 },     { "Giovanni", G_GIOVANNI, 5 },
  },
  {
    { "Falkner", G_FALKNER, 2 },   { "Bugsy", G_BUGSY, 3 },
    { "Whitney", G_WHITNEY, 2 },   { "Morty", G_MORTY, 4 },
    { "Chuck", G_CHUCK, 2 },       { "Jasmine", G_JASMINE, 3 },
    { "Pryce", G_PRYCE, 3 },       { "Clair", G_CLAIR, 4 },
  },
  {
    { "Roxanne", G_ROXANNE, 3 },   { "Brawly", G_BRAWLY, 3 },
    { "Wattson", G_WATTSON, 4 },   { "Flannery", G_FLANNERY, 4 },
    { "Norman", G_NORMAN, 4 },     { "Winona", G_WINONA, 5 },
    { "Tate&Liza", G_TATELIZA, 4 },{ "Juan", G_JUAN, 5 },
  },
};

const char *battleGymLeader(uint8_t gym, uint8_t region) {
  if (region > 2) region = 0;
  if (gym > 7) gym = 7;
  return GYM_TEAM[region][gym].leader;
}
uint8_t battleGymCount(uint8_t gym, uint8_t region) {
  if (region > 2) region = 0;
  if (gym > 7) gym = 7;
  return GYM_TEAM[region][gym].n;
}

static void fillGymMon(Battler &out, int16_t spec, uint16_t lv, uint8_t slot) {
  memset(&out, 0, sizeof(out));
  if (spec < 1 || spec > DEX_COUNT) spec = 1;
  const DexEntry &e = DEX_TBL[spec];
  out.species = spec;
  out.level = lv;
  uint8_t gene = 100;
  out.hpMax = hpMaxOf(e, lv, gene);
  out.hp = out.hpMax;
  out.atk = statOf(e.bAtk, gene, lv, 0);
  out.def = statOf(e.bDef, gene, lv, 0);
  out.spa = statOf(e.bSpa, gene, lv, 0);
  out.spd = statOf(e.bSpd, gene, lv, 0);
  out.spe = statOf(e.bSpe, gene, lv, 0);
  out.type = e.type;
  out.type2 = e.type2;
  fillLearnset(spec, lv, out.moves, out.pp);
  strncpy(out.nick, e.name, sizeof(out.nick) - 1);
  out.partySlot = slot;
}

void battlerMakeGym(Battler *out, uint8_t *n, uint8_t gym, uint8_t region) {
  if (region > 2) region = 0;
  if (gym > 7) gym = 7;
  const GymDef &t = GYM_TEAM[region][gym];
  *n = t.n;
  for (uint8_t i = 0; i < t.n && i < 6; i++)
    fillGymMon(out[i], t.slot[i].species, t.slot[i].level, i);
}

void battlerMakeTrainer(Battler out[3], uint8_t *n, uint16_t playerLevel, uint32_t rng) {
  static const int16_t POOL[12] = { 16, 19, 25, 4, 7, 1, 66, 74, 92, 54, 77, 129 };
  uint8_t count = 2;
  if (playerLevel >= 16) count = 3;
  *n = count;
  for (uint8_t i = 0; i < count; i++) {
    int16_t spec = POOL[(rng + i * 5) % 12];
    uint16_t lv = playerLevel - 1 + i;
    if (lv < 2) lv = 2;
    memset(&out[i], 0, sizeof(out[i]));
    const DexEntry &e = DEX_TBL[spec];
    out[i].species = spec;
    out[i].level = lv;
    out[i].hpMax = hpMaxOf(e, lv, 100);
    out[i].hp = out[i].hpMax;
    out[i].atk = (uint16_t)e.bAtk + lv;
    out[i].def = (uint16_t)e.bDef + lv;
    out[i].spa = (uint16_t)e.bSpa + lv;
    out[i].spd = (uint16_t)e.bSpd + lv;
    out[i].spe = (uint16_t)e.bSpe + lv;
    out[i].type = e.type;
    out[i].type2 = e.type2;
    fillLearnset(spec, lv, out[i].moves, out[i].pp);
    strncpy(out[i].nick, e.name, sizeof(out[i].nick) - 1);
    out[i].partySlot = i;
  }
}

static void resetBattle() {
  memset(&gBattle, 0, sizeof(gBattle));
  gBattle.phase = BP_IDLE;
}

void battleOpenMenu() {
  resetBattle();
  gBattle.phase = BP_MENU;
  gBattle.menuSel = 0;
}

void battleClose() { resetBattle(); }

bool battleBusy() { return gBattle.phase != BP_IDLE; }

static void loadSides() {
  gBattle.a = gBattle.partyA[gBattle.iA];
  gBattle.b = gBattle.partyB[gBattle.iB];
}

static void storeSides() {
  gBattle.partyA[gBattle.iA] = gBattle.a;
  gBattle.partyB[gBattle.iB] = gBattle.b;
}

// maxN: PvP sends at most 3 mons to the peer (battle_link.cpp radioSearch), so the
// local side must use the same first 3 or the slot numbers stop matching.
uint8_t battlePartyOrder(const Pet &p, uint8_t out[PARTY_SIZE]) {
  uint8_t n = 0;
  if (p.active < PARTY_SIZE && p.party[p.active].speciesId >= 1) out[n++] = p.active;
  for (uint8_t i = 0; i < PARTY_SIZE; i++)
    if (i != p.active && p.party[i].speciesId >= 1) out[n++] = i;
  return n;
}

static uint8_t fillPlayerParty(Pet &p, uint8_t maxN = PARTY_SIZE) {
  p.pushActive();
  uint8_t order[PARTY_SIZE];
  uint8_t cnt = battlePartyOrder(p, order);
  uint8_t n = 0;
  int8_t firstLive = -1;  // aktiv Pokemon ligger forst, saa den leder hvis den har HP
  for (uint8_t k = 0; k < cnt && n < maxN; k++) {
    uint8_t i = order[k];
    battlerFromMon(gBattle.partyA[n], p, p.party[i], i);
    if (gBattle.partyA[n].hp > 0 && firstLive < 0) firstLive = (int8_t)n;
    n++;
  }
  gBattle.nA = n;
  gBattle.iA = firstLive >= 0 ? (uint8_t)firstLive : 0;
  return firstLive >= 0 ? n : 0;  // hace falta al menos uno con HP
}

static void beginFight(bool pvp, bool host, bool wild) {
  gBattle.pvp = pvp;
  gBattle.host = host;
  gBattle.wild = wild;
  gBattle.usedPotion = false;
  gBattle.caught = false;
  gBattle.turn = 0;
  gBattle.moveSel = 0;
  gBattle.pendingMove = 0;
  gBattle.msg[0] = 0;
  gBattle.weather = W_CLEAR;
  loadSides();
  gBattle.phase = BP_INTRO;
  gBattle.phaseUntil = millis() + 1400;
  gBattle.logCount = 0;
  sfxPlay(SFX_FIGHT);
  // Defer cry to battleTick after intro — avoids SD load during fight start
  // (same bus as foe sprite load → intermittent reboot on AMOLED).
  snprintf(gBattle.msg, sizeof(gBattle.msg), "Wild %s appeared!",
           gBattle.b.nick[0] ? gBattle.b.nick : "?");
  if (!wild)
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s wants to fight!",
             gBattle.b.nick[0] ? gBattle.b.nick : "Foe");
}

void battleStartWild(Pet &p, uint8_t biome) {
  if (!fillPlayerParty(p)) return;
  Battler foe;
  uint8_t bio = biome < 6 ? biome : 0;
  bool night = p.sleeping || p.isDarkNow();  // lokal tid, samme som himmelen
  // vaeret gjelder bare der du er: reiser du til et annet biom, er det noytralt til det er trukket
  uint8_t wx = (bio == p.wildBiome % 6) ? p.weatherNow() : W_CLEAR;
  uint32_t rng = (uint32_t)millis() ^ ((uint32_t)p.speciesId << 8);
  uint8_t reg = p.region <= p.maxRegion() ? p.region : p.maxRegion();
  battlerMakeWild(foe, p.level(), rng, bio, night, reg, wx);
  gBattle.partyB[0] = foe;
  gBattle.nB = 1;
  gBattle.iB = 0;
  beginFight(false, true, true);
  gBattle.wildBiome = bio;
  gBattle.wildNight = night;
  gBattle.weather = wx;
  if (weatherDamageMul10(wx, TYPE_WATER) != 10) {  // bare regn og sol endrer kampen: si fra
    size_t l = strlen(gBattle.msg);
    snprintf(gBattle.msg + l, sizeof(gBattle.msg) - l, "%s",
             (wx == W_RAIN || wx == W_STORM) ? " It's raining!" : " The sun is harsh!");
  }
  gBattle.ballPage = 0;
  gBattle.selectedBall = BALL_POKE;
  if (wildIsSpecial(rng))
    snprintf(gBattle.msg, sizeof(gBattle.msg), "A rare %s appeared!",
             gBattle.b.nick[0] ? gBattle.b.nick : "?");
}

void battleStartCpu(Pet &p) {
  if (!fillPlayerParty(p)) return;
  battlerMakeTrainer(gBattle.partyB, &gBattle.nB, p.level(), (uint32_t)millis());
  gBattle.iB = 0;
  beginFight(false, true, false);
  static const char *LINES[] = {
    "Youngster Joey wants to battle!",
    "Bug Catcher challenges you!",
    "Lass wants to battle!",
    "Camper blocks the path!",
  };
  snprintf(gBattle.msg, sizeof(gBattle.msg), "%s", LINES[(millis() / 17) % 4]);
}

void battleStartGym(Pet &p, uint8_t gym) {
  if (gym > 7) gym = 7;
  if (!fillPlayerParty(p)) return;
  uint8_t reg = p.region <= p.maxRegion() ? p.region : p.maxRegion();
  battlerMakeGym(gBattle.partyB, &gBattle.nB, gym, reg);
  gBattle.iB = 0;
  gBattle.menuSel = (uint8_t)(reg * 8u + gym + 1u);  // 1..24 = region*8 + gym + 1
  beginFight(false, true, false);
  snprintf(gBattle.msg, sizeof(gBattle.msg), "%s wants to fight!", battleGymLeader(gym, reg));
}

void battleWriteback(Pet &p) {
  // gBattle.a er den levende kopien av aktiv Pokémon (partyA oppdateres bare ved
  // slutten av en runde). Uten dette ble HP tapt i siste runde, eller ved Run,
  // fangst eller Leave midt i en runde, ikke skrevet tilbake til hjemskjermen.
  if (gBattle.nA && gBattle.iA < gBattle.nA && gBattle.a.species >= 1)
    gBattle.partyA[gBattle.iA] = gBattle.a;
  p.pushActive();
  for (uint8_t i = 0; i < gBattle.nA; i++) {
    const Battler &b = gBattle.partyA[i];
    uint8_t slot = b.partySlot;
    if (slot >= PARTY_SIZE) continue;
    Mon &m = p.party[slot];
    if (m.speciesId < 1) continue;
    m.curHp = b.hp;
    m.status = b.status;
    memcpy(m.pp, b.pp, 4);
    memcpy(m.moves, b.moves, 4);
  }
  p.pullActive();
  p.markSave();
}

void battleStartVs(Pet &p, const Battler &foe, bool pvp, bool host) {
  Battler t[3];
  t[0] = foe;
  battleStartVsParty(p, t, 1, pvp, host);
}

void battleStartVsParty(Pet &p, const Battler foe[3], uint8_t nFoe, bool pvp, bool host) {
  if (!fillPlayerParty(p, pvp ? 3 : PARTY_SIZE)) return;
  gBattle.nB = nFoe > 3 ? 3 : nFoe;
  for (uint8_t i = 0; i < gBattle.nB; i++) gBattle.partyB[i] = foe[i];
  gBattle.iB = 0;
  // the peer starts with its first living mon (fillPlayerParty), not slot 0
  if (pvp)
    for (uint8_t i = 0; i < gBattle.nB; i++)
      if (gBattle.partyB[i].hp > 0 && gBattle.partyB[i].species >= 1) { gBattle.iB = i; break; }
  beginFight(pvp, host, false);
}

void battleSyncActive(Pet &p) {
  if (gBattle.nA && gBattle.iA < gBattle.nA)
    p.setActive(gBattle.partyA[gBattle.iA].partySlot);
}

static void clampStage(int8_t &s) {
  if (s > 6) s = 6;
  if (s < -6) s = -6;
}

// PvP re-siembra esto cada turno. Si no, cada reloj tira su propio random()
// y los PS (y quien se debilita) dejan de coincidir.
static uint32_t sRoll = 1;

static long roll(long n) {
  if (n <= 0) return 0;
  if (!gBattle.pvp) return random(n);
  sRoll = sRoll * 1664525u + 1013904223u;
  return (long)((sRoll >> 1) % (uint32_t)n);
}

static bool canAct(Battler &b, TurnLog &log) {
  if (b.flinch) {
    b.flinch = false;
    log.flinched = true;
    log.miss = true;
    return false;
  }
  if (b.status == ST_SLEEP) {
    log.miss = true;
    return false;
  }
  if (b.status == ST_FRZ) {
    // Yellow tiner bare ved Fire-treff; her også 10 %/runde så kampen aldri låser seg
    if (roll(10) == 0) {
      b.status = ST_NONE;
    } else {
      log.miss = true;
      return false;
    }
  }
  if (b.status == ST_PARA && (roll(4) == 0)) {  // Yellow: 25 % full lammelse
    log.miss = true;
    return false;
  }
  return true;
}

static void applyEndStatus(Battler &b) {
  if (b.status == ST_BURN || b.status == ST_PSN) {
    uint16_t chip = b.hpMax / 16;  // Yellow: 1/16 av maks-HP per runde
    if (chip < 1) chip = 1;
    if (b.hp > chip) b.hp -= chip;
    else b.hp = 0;
  }
  if (b.status == ST_SLEEP && b.statusTurns > 0) {
    b.statusTurns--;
    if (b.statusTurns == 0) b.status = ST_NONE;
  }
}

void battleFillMsg(const TurnLog &log, const Battler &user, const Battler &target) {
  const char *un = user.nick[0] ? user.nick : "?";
  const char *tn = target.nick[0] ? target.nick : "?";
  if (log.endStatus == ST_BURN) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s is hurt by burn!", un);
    return;
  }
  if (log.endStatus == ST_PSN) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s is hurt by poison!", un);
    return;
  }
  if (log.switched) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "Go! %s!", un);
    return;
  }
  if (log.flinched) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s flinched!", un);
    return;
  }
  if (log.miss && !log.moveId) {
    if (user.status == ST_SLEEP)
      snprintf(gBattle.msg, sizeof(gBattle.msg), "%s is fast asleep!", un);
    else if (user.status == ST_PARA)
      snprintf(gBattle.msg, sizeof(gBattle.msg), "%s is paralyzed!", un);
    else if (user.status == ST_FRZ)
      snprintf(gBattle.msg, sizeof(gBattle.msg), "%s is frozen solid!", un);
    else
      snprintf(gBattle.msg, sizeof(gBattle.msg), "%s can't move!", un);
    return;
  }
  const MoveDef &mv = moveDef(log.moveId);
  if (log.miss) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s's %s missed!", un, mv.name);
    return;
  }
  if (log.immune) {
    sfxPlay(SFX_HIT_WEAK);
    snprintf(gBattle.msg, sizeof(gBattle.msg), "It doesn't affect %s...", tn);
    return;
  }
  if (mv.power == 0) {
    if (mv.effect == EFF_HEAL)
      snprintf(gBattle.msg, sizeof(gBattle.msg), "%s recovered HP!", un);
    else
      snprintf(gBattle.msg, sizeof(gBattle.msg), "%s used %s!", un, mv.name);
    return;
  }
  // treff-lyd etter typeeffekt (som i spillene): supereffektivt, lite effektivt eller vanlig
  if (log.typeMul >= 20) sfxPlay(SFX_HIT_SUPER);
  else if (log.typeMul > 0 && log.typeMul < 10) sfxPlay(SFX_HIT_WEAK);
  else sfxPlay(SFX_HIT);
  char extra[24] = "";
  if (log.crit) strncpy(extra, " Critical!", sizeof(extra) - 1);
  else if (log.typeMul >= 20) strncpy(extra, " Super effective!", sizeof(extra) - 1);
  else if (log.typeMul > 0 && log.typeMul < 10) strncpy(extra, " Not very...", sizeof(extra) - 1);
  if (log.hits > 1)
    snprintf(gBattle.msg, sizeof(gBattle.msg), "Hit %u times!%s", log.hits, extra);
  else
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s used %s!%s", un, mv.name, extra);
  if (log.fainted)
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s used %s! %s fainted!", un, mv.name, tn);
}

static void doMove(Battler &atk, Battler &def, uint8_t moveSlot, TurnLog &log, uint8_t actor) {
  memset(&log, 0, sizeof(log));
  log.actor = actor;
  if (moveSlot > 3) moveSlot = 0;
  uint8_t id = atk.moves[moveSlot];
  // Struggle if no PP left on any move
  bool anyPp = false;
  for (uint8_t i = 0; i < movesInUse(atk.moves); i++) if (atk.pp[i] > 0) anyPp = true;
  if (!anyPp) {
    id = MOVE_STRUGGLE;
    moveSlot = 0;
  }
  log.moveId = id;
  const MoveDef &mv = moveDef(id);
  if (id != MOVE_STRUGGLE && atk.pp[moveSlot] > 0) atk.pp[moveSlot]--;

  if (!canAct(atk, log)) return;
  if ((uint8_t)roll(100) >= mv.acc) {
    log.miss = true;
    return;
  }
  uint8_t tmul = typeMul2(mv.type, def.type, def.type2);
  log.typeMul = tmul;

  if (id == 60 && mv.power == 0) {  // REST (Yellow): full HP, sover 2 runder
    atk.hp = atk.hpMax;
    atk.status = ST_SLEEP;
    atk.statusTurns = 2;
    log.appliedStatus = EFF_HEAL;
    return;
  }
  if (mv.effect == EFF_HEAL && mv.power == 0) {
    uint16_t heal = atk.hpMax / 2;
    atk.hp = (uint16_t)(atk.hp + heal);
    if (atk.hp > atk.hpMax) atk.hp = atk.hpMax;
    log.appliedStatus = EFF_HEAL;
    return;
  }
  if (mv.power == 0) {
    if (mv.effect == EFF_ATK_DOWN) { def.atkStage--; clampStage(def.atkStage); }
    else if (mv.effect == EFF_DEF_DOWN) { def.defStage--; clampStage(def.defStage); }
    else if (mv.effect == EFF_SPA_DOWN) { def.spaStage--; clampStage(def.spaStage); }
    else if (mv.effect == EFF_SPD_DOWN) { def.spdStage--; clampStage(def.spdStage); }
    else if (mv.effect == EFF_ATK_UP) { atk.atkStage += 2; clampStage(atk.atkStage); }
    else if (mv.effect == EFF_SPE_UP) { atk.speStage += 2; clampStage(atk.speStage); }
    else if (mv.effect == EFF_DEF_UP) { atk.defStage++; clampStage(atk.defStage); }
    else if (mv.effect == EFF_PARA && def.status == ST_NONE) {
      // Ground immune to Thunder Wave in Gen3
      if (!(mv.type == TYPE_ELECTRIC && (def.type == TYPE_GROUND || def.type2 == TYPE_GROUND)))
        def.status = ST_PARA;
    } else if (mv.effect == EFF_SLEEP && def.status == ST_NONE) {
      def.status = ST_SLEEP;
      def.statusTurns = (uint8_t)(1 + roll(7));  // Yellow: 1-7 runder
    }
    log.appliedStatus = mv.effect;
    return;
  }
  if (tmul == 0) {
    log.immune = true;
    return;
  }

  uint8_t hits = 1;
  if (mv.effect == EFF_MULTI) {
    // Gen3 multi-hit distribution approx: 2,3 more common than 4,5
    static const uint8_t HITS[6] = { 2, 2, 3, 3, 4, 5 };
    hits = HITS[roll(6)];
  } else if (id == 37) {  // TWINEEDLE = 2 hits
    hits = 2;
  }

  uint16_t total = 0;
  bool critAny = false;
  for (uint8_t h = 0; h < hits && def.hp > 0; h++) {
    uint8_t baseSpe = (atk.species >= 1 && atk.species <= DEX_COUNT) ? DEX_TBL[atk.species].bSpe : 50;
    // Pokemon Yellow CriticalHitTest: base Speed/2, x8 for Slash/Razor Leaf/Karate Chop
    uint16_t critT = baseSpe / 2;
    if (id == 5 || id == 17 || id == 26) critT = (uint16_t)(critT * 8);
    if (!gBattle.pvp) critT = (uint16_t)(critT + atk.critBonus);  // vennskap (aldri i PvP: delte terninger)
    if (critT > 255) critT = 255;
    bool crit = (roll(256) < critT);
    if (crit) critAny = true;
    uint16_t dmg = calcDamage(atk, def, mv, crit, tmul, (uint8_t)roll(16));
    uint8_t wmul = weatherDamageMul10(gBattle.weather, mv.type);  // regn/sol (bare villkamp)
    if (wmul != 10 && dmg) { dmg = (uint16_t)(dmg * wmul / 10); if (!dmg) dmg = 1; }
    if (mv.power == 1 && mv.type == TYPE_GHOST) dmg = atk.level; // Night Shade
    if (mv.power == 1 && mv.type == TYPE_DRAGON) dmg = 40;       // Dragon Rage
    if (mv.power == 1 && mv.type == TYPE_FIGHTING) dmg = atk.level; // Seismic Toss
    total = (uint16_t)(total + dmg);
    if (def.hp > dmg) def.hp -= dmg;
    else { def.hp = 0; log.fainted = true; }
  }
  log.dmg = total;
  log.crit = critAny;
  log.hits = hits;

  if (mv.effect == EFF_HEAL) {
    uint16_t heal = total / 2;
    atk.hp = (uint16_t)(atk.hp + heal);
    if (atk.hp > atk.hpMax) atk.hp = atk.hpMax;
  }
  if (mv.effect == EFF_RECOIL && total > 0) {
    uint16_t rec = total / 4;
    if (rec < 1) rec = 1;
    if (atk.hp > rec) atk.hp -= rec;
    else atk.hp = 0;
    log.recoiled = true;
    if (atk.hp == 0) log.fainted = true;  // attacker can KO self; keep foe faint flag separate in UI
  }
  // Yellow: Fire-treff tiner en frossen motstander
  if (def.hp > 0 && def.status == ST_FRZ && mv.type == TYPE_FIRE) def.status = ST_NONE;
  // Yellow: Bite 10 %, Rock Slide/Headbutt 30 %, Twister 20 %
  uint8_t flinchPct = (id == 6) ? 10 : (id == 42) ? 20 : 30;
  if (def.hp > 0 && mv.effect == EFF_FLINCH && roll(100) < flinchPct)
    def.flinch = true;
  // Yellow: skadelige Ice-moves fryser 10 % (ikke Ice-typer)
  if (def.hp > 0 && def.status == ST_NONE && mv.type == TYPE_ICE && mv.power > 1 &&
      mv.effect == EFF_NONE && def.type != TYPE_ICE && def.type2 != TYPE_ICE && roll(100) < 10) {
    def.status = ST_FRZ;
    log.appliedStatus = ST_FRZ;
  }
  if (def.hp > 0 && def.status == ST_NONE && mv.effect >= EFF_BURN && mv.effect <= EFF_PSN) {
    // Yellow-sjanser: 10 % (Ember, Flamethrower, Thunderbolt...), 30 % (Fire Blast,
    // Body Slam, Lick, Thunder? nei: 10), 20 % Poison Sting/Twineedle, 30 % Sludge
    uint8_t chance = 10;
    if (id == 11 || id == 3 || id == 40) chance = 30;
    else if (id == 29) chance = 30;
    else if (id == 28 || id == 37) chance = 20;
    if (roll(100) < chance) {
      // type immunities (basic Gen3)
      bool ok = true;
      if (mv.effect == EFF_BURN && (def.type == TYPE_FIRE || def.type2 == TYPE_FIRE)) ok = false;
      if (mv.effect == EFF_PSN && (def.type == TYPE_POISON || def.type2 == TYPE_POISON)) ok = false;
      if (mv.effect == EFF_PARA && mv.type == TYPE_ELECTRIC &&
          (def.type == TYPE_GROUND || def.type2 == TYPE_GROUND)) ok = false;
      if (ok) {
        def.status = mv.effect;
        if (mv.effect == EFF_SLEEP) def.statusTurns = (uint8_t)(1 + roll(7));
        log.appliedStatus = mv.effect;
      }
    }
  }
  if (def.hp > 0 && mv.effect == EFF_SPD_DOWN && roll(100) < 10) {
    def.spdStage--;
    clampStage(def.spdStage);
    log.appliedStatus = EFF_SPD_DOWN;
  }
  if (def.hp > 0 && mv.effect == EFF_DEF_DOWN && id == 49 && roll(100) < 30) {  // Iron Tail
    def.defStage--;
    clampStage(def.defStage);
  }
}

static int8_t nextLiving(Battler *party, uint8_t n, uint8_t cur) {
  for (uint8_t i = 0; i < n; i++) {
    uint8_t j = (uint8_t)((cur + 1 + i) % n);
    if (party[j].hp > 0 && party[j].species >= 1) return (int8_t)j;
  }
  return -1;
}

// Elige cambiar si el activo esta en mal matchup o muy bajo de HP y hay mejor.
static int8_t cpuWantSwitch() {
  if (gBattle.pvp || gBattle.nB < 2) return -1;
  uint8_t curMul = 10;
  for (uint8_t i = 0; i < movesInUse(gBattle.b.moves); i++) {
    if (!gBattle.b.pp[i]) continue;
    uint8_t tm = typeMul2(moveDef(gBattle.b.moves[i]).type, gBattle.a.type, gBattle.a.type2);
    if (tm > curMul) curMul = tm;
  }
  bool low = gBattle.b.hpMax && (gBattle.b.hp * 100 / gBattle.b.hpMax) < 30;
  bool bad = curMul <= 5;
  if (!low && !bad) return -1;
  int8_t best = -1;
  int bestScore = -1;
  for (uint8_t i = 0; i < gBattle.nB; i++) {
    if (i == gBattle.iB) continue;
    if (gBattle.partyB[i].hp == 0 || gBattle.partyB[i].species < 1) continue;
    int sc = 0;
    for (uint8_t m = 0; m < movesInUse(gBattle.partyB[i].moves); m++) {
      uint8_t tm = typeMul2(moveDef(gBattle.partyB[i].moves[m]).type,
                            gBattle.a.type, gBattle.a.type2);
      int s = moveDef(gBattle.partyB[i].moves[m]).power * tm / 10;
      if (s > sc) sc = s;
    }
    if (sc > bestScore) { bestScore = sc; best = (int8_t)i; }
  }
  if (best < 0) return -1;
  if (bad && bestScore > (int)curMul * 40) return best;
  if (low && bestScore > 0) return best;
  return -1;
}

// Poeng for et trekk fra trener-/gym-AI: forventet skade (styrke x typeeffekt x STAB
// x treffsikkerhet), eller nytte for statustrekk akkurat naa. 0 = ubrukelig.
uint16_t cpuMoveScore(const Battler &me, const Battler &foe, uint8_t id) {
  const MoveDef &mv = moveDef(id);
  if (mv.power > 0) {
    uint8_t tm = typeMul2(mv.type, foe.type, foe.type2);
    if (!tm) return 0;                                   // ingen effekt
    uint32_t s = (uint32_t)mv.power * tm / 10;           // 10 = noytral
    if (mv.type == me.type || mv.type == me.type2) s = s * 3 / 2;  // STAB
    s = s * mv.acc / 100;
    if (mv.effect == EFF_RECOIL && me.hp * 3 < me.hpMax) s /= 2;
    if (s > 400) s = 400;
    return s ? (uint16_t)s : 1;
  }
  switch (mv.effect) {
    case EFF_HEAL:
      if (me.hp * 2 < me.hpMax) return 120;
      return me.hp < me.hpMax ? 10 : 0;
    case EFF_SLEEP:
      return foe.status == ST_NONE ? 70 : 0;
    case EFF_PARA:
      if (foe.status != ST_NONE) return 0;
      if (mv.type == TYPE_ELECTRIC && (foe.type == TYPE_GROUND || foe.type2 == TYPE_GROUND)) return 0;
      return 55;
    case EFF_ATK_DOWN: return foe.atkStage > -2 ? 20 : 3;
    case EFF_DEF_DOWN: return foe.defStage > -2 ? 20 : 3;
    case EFF_SPA_DOWN: return foe.spaStage > -2 ? 20 : 3;
    case EFF_SPD_DOWN: return foe.spdStage > -2 ? 20 : 3;
    case EFF_ATK_UP:   return me.atkStage < 2 ? 30 : 3;
    case EFF_SPE_UP:   return me.speStage < 2 ? 25 : 3;
    case EFF_DEF_UP:   return me.defStage < 2 ? 20 : 3;
    default:           return 10;
  }
}

void battleCpuPick(bool allowSwitch) {
  int8_t sw = allowSwitch ? cpuWantSwitch() : -1;
  if (sw >= 0) {
    // 6..8 = switch slots in resolve protocol
    gBattle.pendingMove = (uint8_t)(6 + sw);
    return;
  }
  // Kalles bare for CPU (PvP bruker motstanderens valg fra lenken).
  int last = movesInUse(gBattle.b.moves) - 1;
  uint8_t cand[4], n = 0;
  for (int i = 0; i <= last; i++)
    if (gBattle.b.pp[i] > 0) cand[n++] = (uint8_t)i;
  if (!n) { gBattle.pendingMove = 0; return; }  // tomt for PP: doMove bruker Struggle
  // Ville Pokemon velger jevnt tilfeldig blant sine moves (som i spillene).
  if (gBattle.wild) { gBattle.pendingMove = cand[(uint8_t)random((long)n)]; return; }
  // Gymledere og trenere tenker: oftest det beste trekket mot din Pokemon,
  // ellers et tilfeldig av de nyttige, vektet etter poeng (ikke helt forutsigbart).
  uint16_t sc[4];
  uint8_t best = 0;
  uint32_t total = 0;
  for (uint8_t k = 0; k < n; k++) {
    sc[k] = cpuMoveScore(gBattle.b, gBattle.a, gBattle.b.moves[cand[k]]);
    total += sc[k];
    if (sc[k] > sc[best]) best = k;
  }
  if (!total) { gBattle.pendingMove = cand[(uint8_t)random((long)n)]; return; }
  if (random(100) < CPU_SMART_PCT) { gBattle.pendingMove = cand[best]; return; }
  uint32_t r = (uint32_t)random((long)total);
  for (uint8_t k = 0; k < n; k++) {
    if (r < sc[k]) { gBattle.pendingMove = cand[k]; return; }
    r -= sc[k];
  }
  gBattle.pendingMove = cand[best];
}

bool battleSwitchTo(uint8_t slot, Pet &p, bool forced) {
  (void)p;
  if (slot >= gBattle.nA) return false;
  if (slot == gBattle.iA) return false;
  if (gBattle.partyA[slot].hp == 0 || gBattle.partyA[slot].species < 1) return false;
  if (gBattle.pvp && !forced) {
    // PvP: a voluntary switch is this turn's action (6..8), sent to the peer and
    // resolved on both watches in battleResolveTurn. Switching here only changed
    // this watch, so the other one kept hitting the old mon.
    gBattle.moveSel = (uint8_t)(6 + slot);
    gBattle.pendingMove = gBattle.moveSel;
    gBattle.phase = BP_WAIT_PEER;
    return true;
  }
  storeSides();
  gBattle.iA = slot;
  loadSides();
  gBattle.a.atkStage = gBattle.a.defStage = gBattle.a.spaStage = gBattle.a.spdStage =
      gBattle.a.speStage = 0;
  gBattle.a.flinch = false;
  if (!forced && !gBattle.pvp) {
    battleCpuPick(false);
    memset(gBattle.log, 0, sizeof(gBattle.log));
    gBattle.logCount = 1;
    doMove(gBattle.b, gBattle.a, gBattle.pendingMove, gBattle.log[0], 1);
    battleFillMsg(gBattle.log[0], gBattle.b, gBattle.a);
    gBattle.logShow = 0;
    gBattle.phase = BP_RESOLVE;
    gBattle.phaseUntil = millis() + 1200;
  } else {
    // PvP double KO: wait until the peer's replacement arrives before choosing
    gBattle.phase = (gBattle.pvp && gBattle.b.hp == 0) ? BP_WAIT_PEER : BP_CMD;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "Go! %s!", gBattle.a.nick);
  }
  return true;
}

// PvP: the peer sent out 'slot' (forced switch after a KO, or its state packet
// shows another active mon). keepWaiting: our own move for this turn is still
// pending, so stay in BP_WAIT_PEER.
void battlePeerSwitch(uint8_t slot, bool keepWaiting) {
  if (!gBattle.pvp || slot >= gBattle.nB) return;
  if (gBattle.partyB[slot].hp == 0 || gBattle.partyB[slot].species < 1) return;
  if (slot != gBattle.iB) {
    storeSides();
    gBattle.iB = slot;
    loadSides();
    gBattle.b.atkStage = gBattle.b.defStage = gBattle.b.spaStage = gBattle.b.spdStage =
        gBattle.b.speStage = 0;
    gBattle.b.flinch = false;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s was sent out!", gBattle.b.nick);
  }
  if (gBattle.phase == BP_WAIT_PEER && !keepWaiting && gBattle.a.hp > 0) {
    gBattle.phase = BP_CMD;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "What will %s do?", gBattle.a.nick);
  }
}

// PvP: authoritative HP/status/PP of the peer's own team (it computes its side).
// Fixes any drift; if that makes the foe faint (or revive), re-run the end-of-turn
// checks so both watches agree on KO / win.
void battlePeerState(uint8_t n, const uint16_t *hp, const uint8_t *status,
                     const uint8_t pp[][4], bool keepWaiting) {
  if (!gBattle.pvp) return;
  bool wasDown = gBattle.b.hp == 0;
  storeSides();
  for (uint8_t i = 0; i < n && i < gBattle.nB; i++) {
    Battler &d = gBattle.partyB[i];
    d.hp = hp[i] > d.hpMax ? d.hpMax : hp[i];
    d.status = status[i];
    memcpy(d.pp, pp[i], 4);
  }
  gBattle.b.hp = gBattle.partyB[gBattle.iB].hp;
  gBattle.b.status = gBattle.partyB[gBattle.iB].status;
  memcpy(gBattle.b.pp, gBattle.partyB[gBattle.iB].pp, 4);
  bool isDown = gBattle.b.hp == 0;
  bool idle = gBattle.phase == BP_CMD || gBattle.phase == BP_FIGHT ||
              gBattle.phase == BP_CHOOSE || gBattle.phase == BP_PKMN ||
              (gBattle.phase == BP_WAIT_PEER && !keepWaiting);
  if (isDown && !wasDown && idle) {
    gBattle.phase = BP_RESOLVE;  // battleTick: faint / replacement / win checks
    gBattle.logCount = 0;
    gBattle.logShow = 0;
    gBattle.phaseUntil = millis();
  } else if (!isDown && wasDown && gBattle.phase == BP_WAIT_PEER && !keepWaiting &&
             gBattle.a.hp > 0) {
    gBattle.phase = BP_CMD;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "What will %s do?", gBattle.a.nick);
  }
}

// Gen3 catch: a = (3*HPmax - 2*HPcur) * catchRate * ballMult / (3*HPmax) * status
static bool tryCatch(Pet &p, uint8_t ballType) {
  if (!gBattle.wild) return false;
  if (p.emptySlot() < 0 && p.boxFree() < 0) return false;
  bool ok = false;
  if (ballType == BALL_MASTER) {
    ok = true;
  } else {
    const DexEntry &e = DEX_TBL[
        gBattle.b.species >= 1 && gBattle.b.species <= DEX_COUNT ? gBattle.b.species : 1];
    uint32_t maxhp = gBattle.b.hpMax ? gBattle.b.hpMax : 1;
    uint32_t cur = gBattle.b.hp;
    uint32_t rate = e.catchRate ? e.catchRate : 45;
    uint32_t mult10 = calcBallCatchMult10(
        ballType, gBattle.b.species, gBattle.b.level,
        gBattle.a.species, gBattle.a.level, p.friendship(),
        p.isRegistered(gBattle.b.species),
        gBattle.wildBiome, gBattle.wildNight, gBattle.turn);
    uint32_t a = ((3 * maxhp - 2 * cur) * rate * mult10) / (3 * maxhp) / 10;
    if (gBattle.b.status == ST_SLEEP || gBattle.b.status == ST_FRZ) a = a * 2;
    else if (gBattle.b.status == ST_PARA || gBattle.b.status == ST_BURN ||
             gBattle.b.status == ST_PSN) a = a * 15 / 10;
    if (a < 1) a = 1;
    if (a > 255) a = 255;
    ok = (a >= 255) || ((uint8_t)random(256) < (uint8_t)a);
    if (!ok && cur * 100 / maxhp <= 20 && (uint8_t)random(100) < 35) ok = true;
  }
  if (!ok) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "Oh no! The Pokemon broke free!");
    return false;
  }
  gBattle.caught = true;
  p.addCaught(gBattle.b.species, gBattle.b.level, gBattle.b.shiny, ballType);
  gBattle.phase = BP_WIN;
  gBattle.phaseUntil = millis() + 1800;
  gBattle.xpGain = xpForWin(gBattle.b, false);
  p.grantBattleXp(gBattle.xpGain, true);
  p.flushSave();
  snprintf(gBattle.msg, sizeof(gBattle.msg), "Gotcha! %s was caught!", gBattle.b.nick);
  return true;
}

bool battleThrowBall(uint8_t ballType, Pet &p) {
  if (!gBattle.wild) return false;
  if (gBattle.phase != BP_CMD && gBattle.phase != BP_BAG) return false;
  if (ballType >= BALL_TYPE_COUNT || p.ballCount(ballType) == 0) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "No balls!");
    gBattle.phase = BP_CMD;
    return false;
  }
  if (p.emptySlot() < 0 && p.boxFree() < 0) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "No room!");
    gBattle.phase = BP_CMD;
    return false;
  }
  gBattle.selectedBall = ballType;
  p.spendBall(ballType);
  if (tryCatch(p, ballType)) return true;
  gBattle.turn++;
  battleCpuPick(false);
  memset(gBattle.log, 0, sizeof(gBattle.log));
  gBattle.logCount = 1;
  doMove(gBattle.b, gBattle.a, gBattle.pendingMove, gBattle.log[0], 1);
  if (!gBattle.msg[0] || strstr(gBattle.msg, "broke") == nullptr)
    battleFillMsg(gBattle.log[0], gBattle.b, gBattle.a);
  gBattle.logShow = 0;
  gBattle.phase = BP_RESOLVE;
  gBattle.phaseUntil = millis() + 1200;
  return true;
}

bool battleCommand(uint8_t cmd, Pet &p) {
  if (gBattle.phase != BP_CMD) return false;
  if (cmd == 0) { gBattle.phase = BP_FIGHT; return true; }
  if (cmd == 1) {
    if (!gBattle.wild) return false;
    if (p.totalBalls() == 0) {
      snprintf(gBattle.msg, sizeof(gBattle.msg), "No balls!");
      return true;
    }
    if (p.emptySlot() < 0 && p.boxFree() < 0) {
      snprintf(gBattle.msg, sizeof(gBattle.msg), "No room!");
      return true;
    }
    uint8_t kinds = 0, only = BALL_POKE;
    for (uint8_t i = 0; i < BALL_TYPE_COUNT; i++) {
      if (p.ballCount(i) > 0) { kinds++; only = i; }
    }
    if (kinds == 1) return battleThrowBall(only, p);
    gBattle.ballPage = 0;
    gBattle.phase = BP_BAG;
    return true;
  }
  if (cmd == 2) { gBattle.phase = BP_PKMN; return true; }
  if (cmd == 3) {
    if (gBattle.pvp) return false;
    if (!gBattle.wild) {
      gBattle.phase = BP_LOSE;
      gBattle.phaseUntil = millis() + 1400;
      p.grantBattleXp(0, false);
      snprintf(gBattle.msg, sizeof(gBattle.msg), "You blacked out!");
      return true;
    }
    // Run fra villkamp lykkes ALLTID (ønske fra Anders), og HP/PP/status lagres
    battleWriteback(p);
    battleSyncActive(p);
    p.flushSave();
    battleClose();
    return true;
  }
  return false;
}

bool battlePick(uint8_t choice, Pet &p) {
  // Moves 0-3, run 5. Ingen potion: HP kommer av mat mellom kampene.
  if (gBattle.phase == BP_CMD) {
    if (choice == 5) return battleCommand(3, p);
    if (choice == 4) return false;
    if (choice > 3) return false;
    gBattle.phase = BP_FIGHT;
  }
  if (gBattle.phase == BP_BAG) {
    if (choice == 0) {
      gBattle.phase = BP_CMD;
      return false;
    }
    if (choice == 1) { // ball
      if (tryCatch(p, gBattle.selectedBall)) return true;
      // failed catch: foe gets a free turn
      battleCpuPick(false);
      memset(gBattle.log, 0, sizeof(gBattle.log));
      gBattle.logCount = 1;
      {
        TurnLog &L = gBattle.log[0];
        uint16_t a0 = gBattle.a.hp, b0 = gBattle.b.hp;
        uint8_t sa0 = gBattle.a.status, sb0 = gBattle.b.status;
        doMove(gBattle.b, gBattle.a, gBattle.pendingMove, L, 1);
        L.hpABefore = a0; L.hpBBefore = b0; L.stABefore = sa0; L.stBBefore = sb0;
        L.hpAAfter = gBattle.a.hp; L.hpBAfter = gBattle.b.hp;
        L.stAAfter = gBattle.a.status; L.stBAfter = gBattle.b.status;
      }
      // keep break-free msg if set; else fill attack msg
      if (!gBattle.msg[0] || strstr(gBattle.msg, "broke") == nullptr)
        battleFillMsg(gBattle.log[0], gBattle.b, gBattle.a);
      gBattle.logShow = 0;
      gBattle.phase = BP_RESOLVE;
      gBattle.stepStartMs = millis();
      gBattle.phaseUntil = gBattle.stepStartMs + 1400;
      return true;
    }
    gBattle.phase = BP_CMD;
    return true;
  }
  if (gBattle.phase == BP_PKMN || gBattle.phase == BP_MUST_SWITCH) {
    if (choice < gBattle.nA && choice < 6)
      return battleSwitchTo(choice, p, gBattle.phase == BP_MUST_SWITCH);
    if (gBattle.phase == BP_PKMN) gBattle.phase = BP_CMD;
    return false;
  }
  if (gBattle.phase != BP_FIGHT && gBattle.phase != BP_CHOOSE) return false;
  if (choice == 5) return battleCommand(3, p);
  if (choice > 3) return false;

  // Struggle if selected move empty PP
  bool anyPp = false;
  for (uint8_t i = 0; i < movesInUse(gBattle.a.moves); i++) if (gBattle.a.pp[i] > 0) anyPp = true;
  if (!anyPp) {
    gBattle.moveSel = 0;
    gBattle.pendingMove = 0;
    // force struggle via empty pp path in doMove
  } else {
    if (gBattle.a.pp[choice] == 0) return false;
    gBattle.moveSel = choice;
    gBattle.pendingMove = choice;
  }
  if (gBattle.pvp) {
    gBattle.phase = BP_WAIT_PEER;
    return true;
  }
  battleCpuPick();
  battleResolveTurn();
  return true;
}

void battleApplyPeerMove(uint8_t foeChoice) {
  gBattle.peerChoice = foeChoice;
}

void battleResolveTurn() {
  if (gBattle.pvp) {
    uint32_t s = gBattle.linkSeed ^ (0x9E3779B9u * ((uint32_t)gBattle.turn + 1u));
    sRoll = s ? s : 1u;
  }
  uint8_t my = gBattle.moveSel;
  uint8_t their = gBattle.pvp ? gBattle.peerChoice : gBattle.pendingMove;
  bool meSw = (my >= 6 && my <= 8);
  bool themSw = (their >= 6 && their <= 8);
  if (meSw) {
    uint8_t slot = (uint8_t)(my - 6);
    storeSides();
    if (slot < gBattle.nA && gBattle.partyA[slot].hp > 0) gBattle.iA = slot;
    loadSides();
    gBattle.a.atkStage = gBattle.a.defStage = gBattle.a.spaStage = gBattle.a.spdStage =
        gBattle.a.speStage = 0;
  }
  if (themSw) {
    uint8_t slot = (uint8_t)(their - 6);
    storeSides();
    if (slot < gBattle.nB && gBattle.partyB[slot].hp > 0) gBattle.iB = slot;
    loadSides();
    gBattle.b.atkStage = gBattle.b.defStage = gBattle.b.spaStage = gBattle.b.spdStage =
        gBattle.b.speStage = 0;
  }
  if (meSw && themSw) {
    // both switched: the turn still counts (PvP tags moves with gBattle.turn; not
    // advancing it re-used the same turn number on both watches)
    storeSides();
    gBattle.turn++;
    gBattle.phase = BP_CMD;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "What will %s do?", gBattle.a.nick);
    return;
  }
  bool foeSwitched = themSw;
  if (their > 3 && !themSw) their = 0;
  if (my > 3 && !meSw) my = 0;

  uint16_t speA = stageMul(gBattle.a.spe, gBattle.a.speStage);
  if (gBattle.a.status == ST_PARA) speA /= 4;  // Yellow: lammelse = 1/4 Speed
  uint16_t speB = stageMul(gBattle.b.spe, gBattle.b.speStage);
  if (gBattle.b.status == ST_PARA) speB /= 4;
  int prioA = (!meSw && my <= 3) ? moveDef(gBattle.a.moves[my]).prio : 0;
  int prioB = (!themSw && their <= 3) ? moveDef(gBattle.b.moves[their]).prio : 0;
  // Misma velocidad: el anfitrion pega primero. Si no, los dos creen que
  // pegan ellos y uno se debilita solo en el otro reloj.
  bool aFirst;
  if (prioA != prioB) aFirst = prioA > prioB;
  else if (speA != speB) aFirst = speA > speB;
  else aFirst = gBattle.pvp ? gBattle.host : true;

  auto runStep = [&](Battler &atk, Battler &def, uint8_t slot, uint8_t actor) {
    if (gBattle.logCount >= 4) return;
    uint16_t a0 = gBattle.a.hp, b0 = gBattle.b.hp;
    uint8_t sa0 = gBattle.a.status, sb0 = gBattle.b.status;
    TurnLog &L = gBattle.log[gBattle.logCount++];
    doMove(atk, def, slot, L, actor);
    L.hpABefore = a0; L.hpBBefore = b0; L.stABefore = sa0; L.stBBefore = sb0;
    L.hpAAfter = gBattle.a.hp; L.hpBAfter = gBattle.b.hp;
    L.stAAfter = gBattle.a.status; L.stBAfter = gBattle.b.status;
  };
  auto runEndStatus = [&](Battler &who, uint8_t actor) {
    if (who.hp == 0) return;
    uint8_t st = who.status;
    if (st != ST_BURN && st != ST_PSN) return;
    uint16_t a0 = gBattle.a.hp, b0 = gBattle.b.hp;
    uint8_t sa0 = gBattle.a.status, sb0 = gBattle.b.status;
    applyEndStatus(who);
    if (gBattle.logCount < 4 && (gBattle.a.hp != a0 || gBattle.b.hp != b0)) {
      TurnLog &L = gBattle.log[gBattle.logCount++];
      memset(&L, 0, sizeof(L));
      L.actor = actor;
      L.endStatus = st;
      L.dmg = actor == 0 ? (uint16_t)(a0 - gBattle.a.hp) : (uint16_t)(b0 - gBattle.b.hp);
      L.fainted = (who.hp == 0);
      L.hpABefore = a0; L.hpBBefore = b0; L.stABefore = sa0; L.stBBefore = sb0;
      L.hpAAfter = gBattle.a.hp; L.hpBAfter = gBattle.b.hp;
      L.stAAfter = gBattle.a.status; L.stBAfter = gBattle.b.status;
    }
  };

  memset(gBattle.log, 0, sizeof(gBattle.log));
  gBattle.logCount = 0;
  // Switch goes first; then the other side attacks
  if (meSw && !themSw && their <= 3 && gBattle.b.hp > 0) {
    runStep(gBattle.b, gBattle.a, their, 1);
  } else if (themSw && !meSw && my <= 3 && gBattle.a.hp > 0) {
    snprintf(gBattle.msg, sizeof(gBattle.msg), "%s was sent out!", gBattle.b.nick);
    runStep(gBattle.a, gBattle.b, my, 0);
  } else if (!meSw && !themSw && my <= 3 && their <= 3) {
    if (aFirst) {
      runStep(gBattle.a, gBattle.b, my, 0);
      if (gBattle.b.hp > 0 && gBattle.a.hp > 0)
        runStep(gBattle.b, gBattle.a, their, 1);
    } else {
      runStep(gBattle.b, gBattle.a, their, 1);
      if (gBattle.a.hp > 0 && gBattle.b.hp > 0)
        runStep(gBattle.a, gBattle.b, my, 0);
    }
  }
  (void)foeSwitched;
  runEndStatus(gBattle.a, 0);
  runEndStatus(gBattle.b, 1);
  storeSides();
  gBattle.turn++;
  gBattle.logShow = 0;
  if (gBattle.logCount)
    battleFillMsg(gBattle.log[0],
                  gBattle.log[0].actor == 0 ? gBattle.a : gBattle.b,
                  gBattle.log[0].actor == 0 ? gBattle.b : gBattle.a);
  gBattle.phase = BP_RESOLVE;
  gBattle.stepStartMs = millis();
  gBattle.phaseUntil = gBattle.stepStartMs + 1550;
}

void battleTick(uint32_t now, Pet &p) {
  if (gBattle.phase == BP_IDLE) return;
  if (gBattle.phase == BP_INTRO && now >= gBattle.phaseUntil) {
    if (gBattle.a.species > 0) cryPlay((uint16_t)gBattle.a.species);
    gBattle.phase = BP_CMD;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "What will %s do?", gBattle.a.nick);
    return;
  }
  if (gBattle.phase == BP_RESOLVE && now >= gBattle.phaseUntil) {
    if (gBattle.logShow + 1 < gBattle.logCount) {
      gBattle.logShow++;
      const TurnLog &L = gBattle.log[gBattle.logShow];
      battleFillMsg(L, L.actor == 0 ? gBattle.a : gBattle.b,
                    L.actor == 0 ? gBattle.b : gBattle.a);
      gBattle.stepStartMs = now;
      gBattle.phaseUntil = now + 1500;
      return;
    }
    storeSides();
    if (gBattle.a.hp == 0) {
      int8_t nxt = nextLiving(gBattle.partyA, gBattle.nA, gBattle.iA);
      if (nxt >= 0) {
        gBattle.phase = BP_MUST_SWITCH;
        snprintf(gBattle.msg, sizeof(gBattle.msg), "%s fainted!", gBattle.a.nick);
        return;
      }
      gBattle.phase = BP_LOSE;
      gBattle.phaseUntil = now + 2200;
      p.grantBattleXp(0, false);
      p.noteToughBattle(false, 0);  // kan bli skitten etter et tap
      snprintf(gBattle.msg, sizeof(gBattle.msg), "You blacked out!");
      return;
    }
    if (gBattle.b.hp == 0) {
      int8_t nxt = nextLiving(gBattle.partyB, gBattle.nB, gBattle.iB);
      if (nxt >= 0) {
        if (!gBattle.pvp) {
          storeSides();
          gBattle.iB = (uint8_t)nxt;
          loadSides();
          snprintf(gBattle.msg, sizeof(gBattle.msg), "%s was sent out!", gBattle.b.nick);
          gBattle.phase = BP_INTRO;
          gBattle.phaseUntil = now + 1000;
          return;
        }
        gBattle.phase = BP_WAIT_PEER;
        return;
      }
      gBattle.xpGain = xpForWin(gBattle.b, !gBattle.wild);
      gBattle.phase = BP_WIN;
      gBattle.phaseUntil = now + 2200;
      p.grantBattleXp(gBattle.xpGain, true);
      p.noteToughBattle(true, gBattle.a.hpMax ? (uint8_t)(gBattle.a.hp * 100u / gBattle.a.hpMax) : 100);
      uint8_t gymTm = 255;
      uint8_t unlocked = 0;
      bool gotMaster = false;
      uint8_t wildDrop = ING_NONE;
      if (gBattle.menuSel >= 1 && gBattle.menuSel <= 24) {
        uint8_t reg = (uint8_t)((gBattle.menuSel - 1) / 8);
        uint8_t g = (uint8_t)((gBattle.menuSel - 1) % 8);
        unlocked = p.markGymWon(reg, g);
        if (reg == 0) gymTm = p.grantGymTm(g);  // Kanto-arena gir TM
        if (g == 7) gotMaster = p.grantGymMasterBall(reg);  // 8. gym i hver region gir 1 Master Ball
      } else if (gBattle.wild) {
        wildDrop = p.wildWinIngredient(gBattle.b.species);
      }
      if (unlocked == 1)
        snprintf(gBattle.msg, sizeof(gBattle.msg), gotMaster ? "Johto + Master Ball!" : "Johto unlocked!");
      else if (unlocked == 2)
        snprintf(gBattle.msg, sizeof(gBattle.msg), gotMaster ? "Hoenn + Master Ball!" : "Hoenn unlocked!");
      else if (gotMaster)
        snprintf(gBattle.msg, sizeof(gBattle.msg), "Won Master Ball!");
      else if (gymTm != 255)
        snprintf(gBattle.msg, sizeof(gBattle.msg), "Won TM%02u %s!", yellowTmNumber(gymTm), moveDef(gymTm).name);
      else if (wildDrop != ING_NONE)
        snprintf(gBattle.msg, sizeof(gBattle.msg), "Got %s! (+%u EXP)", ING_TBL[wildDrop].shortName, gBattle.xpGain);
      else
        snprintf(gBattle.msg, sizeof(gBattle.msg), "%s gained %u EXP!", gBattle.a.nick,
                 gBattle.xpGain);
      battleSyncActive(p);
      return;
    }
    gBattle.phase = BP_CMD;
    snprintf(gBattle.msg, sizeof(gBattle.msg), "What will %s do?", gBattle.a.nick);
    return;
  }
  if ((gBattle.phase == BP_WIN || gBattle.phase == BP_LOSE || gBattle.phase == BP_DRAW) &&
      now >= gBattle.phaseUntil) {
    storeSides();
    battleWriteback(p);
    battleSyncActive(p);
    battleClose();
  }
}

// ---- Trinn-for-trinn HP/status/treff-animasjon i BP_RESOLVE ----
uint16_t battleDispHp(uint8_t side, uint32_t now) {
  uint16_t live = side == 0 ? gBattle.a.hp : gBattle.b.hp;
  if (gBattle.phase != BP_RESOLVE || gBattle.logCount == 0 || gBattle.logShow >= gBattle.logCount)
    return live;
  const TurnLog &L = gBattle.log[gBattle.logShow];
  uint16_t before = side == 0 ? L.hpABefore : L.hpBBefore;
  uint16_t after = side == 0 ? L.hpAAfter : L.hpBAfter;
  if (before == after) return after;
  uint32_t el = now >= gBattle.stepStartMs ? now - gBattle.stepStartMs : 0;
  if (el < 260) return before;
  if (el >= 760) return after;
  int32_t cur = (int32_t)before + (int32_t)(after - before) * (int32_t)(el - 260) / 500;
  if (cur < 0) cur = 0;
  return (uint16_t)cur;
}

uint8_t battleDispStatus(uint8_t side, uint32_t now) {
  uint8_t live = side == 0 ? gBattle.a.status : gBattle.b.status;
  if (gBattle.phase != BP_RESOLVE || gBattle.logCount == 0 || gBattle.logShow >= gBattle.logCount)
    return live;
  const TurnLog &L = gBattle.log[gBattle.logShow];
  uint32_t el = now >= gBattle.stepStartMs ? now - gBattle.stepStartMs : 0;
  if (el < 500) return side == 0 ? L.stABefore : L.stBBefore;
  return side == 0 ? L.stAAfter : L.stBAfter;
}

int8_t battleHitShake(uint8_t side, uint32_t now, bool *blinkOff) {
  if (blinkOff) *blinkOff = false;
  if (gBattle.phase != BP_RESOLVE || gBattle.logCount == 0 || gBattle.logShow >= gBattle.logCount)
    return 0;
  const TurnLog &L = gBattle.log[gBattle.logShow];
  uint16_t before = side == 0 ? L.hpABefore : L.hpBBefore;
  uint16_t after = side == 0 ? L.hpAAfter : L.hpBAfter;
  if (after >= before) return 0;
  uint32_t el = now >= gBattle.stepStartMs ? now - gBattle.stepStartMs : 0;
  if (el < 220 || el >= 540) return 0;
  if (blinkOff) *blinkOff = ((el / 70) & 1) != 0;
  return ((el / 45) & 1) ? 6 : -6;
}
