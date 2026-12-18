#pragma once
#include <stdint.h>
#include "pet.h"

enum : uint8_t {
  TYPE_NORMAL = 0, TYPE_FIRE, TYPE_WATER, TYPE_GRASS, TYPE_ELECTRIC,
  TYPE_ICE, TYPE_FIGHTING, TYPE_POISON, TYPE_GROUND, TYPE_PSYCHIC,
  TYPE_BUG, TYPE_ROCK, TYPE_GHOST, TYPE_DRAGON, TYPE_FLYING,
  TYPE_STEEL, TYPE_DARK,
  TYPE_COUNT  // Gen 3 (17 types)
};

enum : uint8_t {
  EFF_NONE = 0,
  EFF_BURN = 1,
  EFF_PARA = 2,
  EFF_SLEEP = 3,
  EFF_PSN = 4,
  EFF_ATK_DOWN = 5,
  EFF_DEF_DOWN = 6
  // EFF_HEAL..EFF_SPD_DOWN viven en moves_data.h (generados)
};

enum : uint8_t {
  ST_NONE = 0, ST_BURN, ST_PARA, ST_SLEEP, ST_PSN, ST_FRZ
};
// Gen 3 (FireRed/Emerald): kategorien følger typen (inkludert Dark som spesiell)
static inline bool gen3SpecialType(uint8_t t) {
  return t == TYPE_FIRE || t == TYPE_WATER || t == TYPE_GRASS || t == TYPE_ELECTRIC ||
         t == TYPE_ICE || t == TYPE_PSYCHIC || t == TYPE_DRAGON || t == TYPE_DARK;
}
static inline bool gen1SpecialType(uint8_t t) { return gen3SpecialType(t); }

enum BattlePhase : uint8_t {
  BP_IDLE = 0,
  BP_MENU,
  BP_GYM_PICK,    // elegir arena 0..7 en el reloj
  BP_REGION_PICK, // velge region: Kanto / Johto / Hoenn
  BP_SEARCH,
  BP_TRADE_SEARCH,
  BP_TRADE_PICK,
  BP_TRADE_WAIT,
  BP_INTRO,
  BP_CMD,
  BP_FIGHT,
  BP_BAG,
  BP_PKMN,
  BP_CHOOSE,      // alias of fight moves (compat)
  BP_WAIT_PEER,
  BP_MUST_SWITCH,
  BP_RESOLVE,
  BP_WIN,
  BP_LOSE,
  BP_DRAW,
  BP_BIOME,       // velg sted for villkamp
  BP_WALK         // gå dit før tabellen byttes
};

struct MoveDef {
  const char *name;
  uint8_t type;
  uint8_t power;
  uint8_t acc;
  uint8_t pp;
  int8_t prio;
  uint8_t effect;
  uint8_t category;  // CAT_PHYS / CAT_SPEC / CAT_STATUS (moves_data.h)
};

struct Battler {
  int16_t species;
  bool shiny;
  uint16_t level;
  uint16_t hp, hpMax;
  uint16_t atk, def, spa, spd, spe;
  uint8_t type, type2;
  uint8_t moves[4];
  uint8_t pp[4];
  int8_t atkStage, defStage, spaStage, spdStage, speStage;
  uint8_t status;
  uint8_t statusTurns;
  char nick[12];
  uint8_t partySlot;
  bool flinch;  // se limpia al inicio del turno del bicho
  uint8_t critBonus;  // ekstra kritisk-sjanse /256 (vennskap; 0 i PvP)
};

struct TurnLog {
  uint8_t actor;
  uint8_t moveId;
  uint16_t dmg;
  uint8_t typeMul;
  bool crit;
  bool miss;
  bool immune;
  uint8_t appliedStatus;
  bool fainted;
  bool switched;
  uint8_t hits;       // multi-hit count (0 = single)
  bool recoiled;
  bool flinched;
  // trinn-for-trinn HP/status for animasjon i BP_RESOLVE (des. 2026)
  uint16_t hpABefore, hpBBefore;
  uint16_t hpAAfter, hpBAfter;
  uint8_t stABefore, stBBefore;
  uint8_t stAAfter, stBAfter;
  uint8_t endStatus;  // 0 = vanlig trekk, ST_BURN / ST_PSN = skade på slutten av runden
};

struct Battle {
  Battler a, b;
  Battler partyA[6], partyB[6];
  uint8_t nA, nB, iA, iB;
  BattlePhase phase;
  uint8_t menuSel;
  uint8_t moveSel;
  uint8_t pendingMove;
  uint8_t peerChoice;
  bool pvp;
  bool host;
  uint32_t linkSeed;  // semilla compartida: los dos relojes tiran los mismos dados
  bool wild;
  bool usedPotion;
  bool caught;
  uint8_t wildBiome;
  bool wildNight;
  uint8_t weather;  // W_* i villkamp (0 = opphold); gym og PvP er alltid noytralt
  uint8_t ballPage;
  uint8_t selectedBall;
  uint8_t turn;
  uint16_t xpGain;
  uint32_t phaseUntil;
  uint32_t stepStartMs; // starttid for gjeldende trinn i BP_RESOLVE
  TurnLog log[4];       // opptil 2 angrep + 2 statusskader på slutten av runden
  uint8_t logCount;
  uint8_t logShow;
  uint8_t tradeSlot;
  char msg[48];         // FireRed-style one-liner for UI
};

extern Battle gBattle;

const MoveDef &moveDef(uint8_t id);
// Move id 0 er TACKLE og ogsaa "tom plass". Samme regel som i pet.cpp: plassene
// 0..siste plass med id != 0 er i bruk, og plass 0 er alltid et ekte angrep.
// (Foer telte kampen ikke Tackle, saa en Pokemon med bare Tackle brukte Struggle.)
static inline uint8_t movesInUse(const uint8_t m[4]) {
  uint8_t n = 1;
  for (uint8_t i = 1; i < 4; i++) if (m[i]) n = (uint8_t)(i + 1);
  return n;
}
uint8_t moveCount();  // antall moves i MOVE_TBL (gyldige id-er: 0..moveCount()-1)
void fillLearnset(int16_t species, uint16_t level, uint8_t out[4], uint8_t pp[4]);
// Moves learned at levels (fromLv, toLv], in learnset order. Skips duplicates in the range.
uint8_t movesLearnedInRange(int16_t species, uint16_t fromLv, uint16_t toLv,
                            uint8_t *out, uint8_t cap);
void battlerMoves(uint8_t type, uint16_t level, uint8_t out[4]);
uint8_t typeMul(uint8_t atkType, uint8_t defType);
uint8_t typeMul2(uint8_t atkType, uint8_t d1, uint8_t d2);

void battlerFromMon(Battler &out, const Pet &p, const Mon &m, uint8_t slot);
// Rekkefolgen party-et gaar i kamp: aktiv Pokemon forst, deretter resten i
// party-rekkefolge. Brukes av vanlig kamp og PvP (de maa vaere enige). Kall
// p.pushActive() forst. Returnerer antall slots skrevet til out.
uint8_t battlePartyOrder(const Pet &p, uint8_t out[PARTY_SIZE]);
void battlerFromPet(Battler &out, const Pet &p);
void battlerMakeWild(Battler &out, uint16_t playerLevel, uint32_t rng);
void battlerMakeWild(Battler &out, uint16_t playerLevel, uint32_t rng,
                     uint8_t biome, bool night, uint8_t region = 0, uint8_t weather = 0);
void battlerMakeGym(Battler *out, uint8_t *n, uint8_t gym, uint8_t region = 0);
const char *battleGymLeader(uint8_t gym, uint8_t region = 0);
uint8_t battleGymCount(uint8_t gym, uint8_t region = 0);
const char *battleRegionName(uint8_t region);
void battlerMakeTrainer(Battler out[3], uint8_t *n, uint16_t playerLevel, uint32_t rng);

void battleOpenMenu();
void battleClose();
bool battleBusy();

void battleStartWild(Pet &p, uint8_t biome);
const char *battleBiomeName(uint8_t biome);
// velger jevnt tilfeldig blant de 5 andre stedene (aldri samme sted som nå)
uint8_t battlePickTravelBiome(uint8_t currentBiome, uint32_t rng);
// alle arter et sted kan gi (special = 1 %-poolen); for tester og Pokédex-hint
uint8_t battleWildSpecies(uint8_t biome, bool night, bool special, uint8_t *out, uint8_t cap);
uint8_t battleWildSpecies16(uint8_t biome, bool night, bool special, int16_t *out, uint8_t cap, uint8_t region = 0);
void battleStartCpu(Pet &p);
void battleStartGym(Pet &p, uint8_t gym);
void battleStartVsParty(Pet &p, const Battler foe[3], uint8_t nFoe, bool pvp, bool host);
void battleStartVs(Pet &p, const Battler &foe, bool pvp, bool host);
void battleWriteback(Pet &p);  // vuelca HP/PP/status del combate a Mon

bool battlePick(uint8_t choice, Pet &p);
bool battleCommand(uint8_t cmd, Pet &p);
bool battleThrowBall(uint8_t ballType, Pet &p);
bool battleSwitchTo(uint8_t slot, Pet &p, bool forced);
void battleCpuPick(bool allowSwitch = true);
void battleResolveTurn();
void battleApplyPeerMove(uint8_t foeChoice);
void battleTick(uint32_t now, Pet &p);
void battleSyncActive(Pet &p);
// PvP sync from battle_link.cpp
void battlePeerSwitch(uint8_t slot, bool keepWaiting);
void battlePeerState(uint8_t n, const uint16_t *hp, const uint8_t *status,
                     const uint8_t pp[][4], bool keepWaiting);

uint16_t stageMul(uint16_t stat, int8_t stage);
uint16_t calcDamage(const Battler &atk, const Battler &def, const MoveDef &mv,
                    bool crit, uint8_t tmul, uint8_t roll);
uint16_t xpForWin(const Battler &foe, bool trainer);
void monFromBattler(Mon &out, const Battler &b);
void battleFillMsg(const TurnLog &log, const Battler &user, const Battler &target);
// trener-/gym-AI: hvor ofte (%) den tar det beste trekket; ellers vektet tilfeldig
#define CPU_SMART_PCT 75
#define WEATHER_SPAWN_PCT 40  // villkamp: sjanse for en art av vaerets type
int16_t weatherSpawn(int16_t spec, uint32_t rng, uint8_t biome, bool night, uint8_t region, uint8_t weather);
uint16_t cpuMoveScore(const Battler &me, const Battler &foe, uint8_t id);
// Trinn-for-trinn visning i BP_RESOLVE: bare forsvarerens HP-bar tømmes under hvert steg
uint16_t battleDispHp(uint8_t side, uint32_t now);
uint8_t battleDispStatus(uint8_t side, uint32_t now);
int8_t battleHitShake(uint8_t side, uint32_t now, bool *blinkOff = nullptr);
