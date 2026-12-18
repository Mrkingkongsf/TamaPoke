#include "pet.h"
#include "dex.h"
#include "audio.h"
#include "battle.h"
#include "clockzone.h"
#include "yellow_tm.h"
#include <string.h>
#include <time.h>
#ifndef SIMULATOR
#include <FFat.h>
#endif

static uint8_t growthOf(int16_t id) {
  if (id < 1 || id > DEX_COUNT) return 0;
  return DEX_TBL[id].growth;
}

static void blankMon(Mon &m) {
  memset(&m, 0, sizeof(m));
  m.speciesId = MON_EMPTY;
  m.prevSpeciesId = -1;
}

static void defaultCare(CareSnap &c) {
  c.fullness = 80;
  c.joy = 80;
  c.energy = 80;
  c.hygiene = 100;
  c.poops = 0;
  c.weight = 0;
  c.sleeping = 0;
}

void Pet::stashCare() {
  if (active >= PARTY_SIZE) active = 0;
  CareSnap &c = careSnap[active];
  c.fullness = fullness;
  c.joy = joy;
  c.energy = energy;
  c.hygiene = hygiene;
  c.poops = poops;
  c.weight = weight;
  c.sleeping = sleeping ? 1 : 0;
}

void Pet::applyCare() {
  if (active >= PARTY_SIZE) active = 0;
  const CareSnap &c = careSnap[active];
  fullness = c.fullness;
  joy = c.joy;
  energy = c.energy;
  hygiene = c.hygiene;
  poops = c.poops > 3 ? 3 : c.poops;
  weight = c.weight;
  sleeping = c.sleeping != 0;
}

// PP gjenopprettes ved mating og når Pokémonen legger seg / våkner (PP ligger i party[active]).
static void restorePp(Mon &m) {
  if (m.speciesId < 1) return;
  int last = -1;
  for (int i = 0; i < 4; i++) if (m.moves[i]) last = i;
  if (last < 0) last = 0;  // bare Tackle (id 0) i slot 0
  for (int i = 0; i <= last; i++) m.pp[i] = moveDef(m.moves[i]).pp;
}

void Pet::pushActive() {
  if (active >= PARTY_SIZE) active = 0;
  Mon &m = party[active];
  m.speciesId = speciesId;
  m.prevSpeciesId = prevSpeciesId;
  m.eggTarget = eggTarget;
  m.xp = xp;
  m.ageMinutes = ageMinutes;
  m.medals = medals;
  m.evoDeclinedLv = evoDeclinedLv;
  m.geneAtk = geneAtk;
  m.geneDef = geneDef;
  m.geneSpe = geneSpe;
  m.trAtk = trAtk;
  m.trDef = trDef;
  m.trSpe = trSpe;
  m.careMistakes = careMistakes;
  m.bond = bond;
  m.eggTaps = eggTaps;
  m.shiny = shiny;
  m.eggShiny = eggShiny;
  m.berryKnown = berryKnown;
  m.monFlags = monFlags;
  strncpy(m.nick, nick, sizeof(m.nick) - 1);
  m.nick[sizeof(m.nick) - 1] = 0;
}

void Pet::pullActive() {
  if (active >= PARTY_SIZE) active = 0;
  const Mon &m = party[active];
  speciesId = m.speciesId;
  prevSpeciesId = m.prevSpeciesId;
  eggTarget = m.eggTarget;
  xp = m.xp;
  ageMinutes = m.ageMinutes;
  medals = m.medals;
  evoDeclinedLv = m.evoDeclinedLv;
  geneAtk = m.geneAtk;
  geneDef = m.geneDef;
  geneSpe = m.geneSpe;
  trAtk = m.trAtk;
  trDef = m.trDef;
  trSpe = m.trSpe;
  careMistakes = m.careMistakes;
  bond = m.bond;
  eggTaps = m.eggTaps;
  shiny = m.shiny;
  eggShiny = m.eggShiny;
  berryKnown = m.berryKnown;
  monFlags = m.monFlags;
  strncpy(nick, m.nick, sizeof(nick) - 1);
  nick[sizeof(nick) - 1] = 0;
}

int Pet::emptySlot() const {
  for (uint8_t i = 0; i < PARTY_SIZE; i++)
    if (party[i].speciesId == MON_EMPTY) return (int)i;
  return -1;
}

uint8_t Pet::partyCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < PARTY_SIZE; i++)
    if (party[i].speciesId != MON_EMPTY) n++;
  return n;
}

uint8_t Pet::hatchedCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < PARTY_SIZE; i++)
    if (party[i].speciesId >= 1) n++;
  return n;
}

void Pet::compactParty() {
  Mon tmp[PARTY_SIZE];
  CareSnap tc[PARTY_SIZE];
  uint8_t n = 0;
  uint8_t newAct = 0;
  for (uint8_t i = 0; i < PARTY_SIZE; i++) {
    if (party[i].speciesId == MON_EMPTY) continue;
    if (i == active) newAct = n;
    tmp[n] = party[i];
    tc[n] = careSnap[i];
    n++;
  }
  for (uint8_t i = 0; i < PARTY_SIZE; i++) {
    if (i < n) {
      party[i] = tmp[i];
      careSnap[i] = tc[i];
    } else {
      blankMon(party[i]);
      defaultCare(careSnap[i]);
    }
  }
  active = n ? newAct : 0;
}

bool Pet::setActive(uint8_t slot) {
  if (slot >= PARTY_SIZE || party[slot].speciesId == MON_EMPTY) return false;
  if (slot == active) return true;
  pushActive();
  stashCare();
  active = slot;
  pullActive();
  applyCare();
  markSave();  // never sync-NVS on tap (freezes ~1s → blink)
  return true;
}

// Move id 0 is TACKLE, and a spare slot is also 0. A slot is empty only past
// the last non-zero move, so Tackle in slot 0 survives next to later moves.
static int lastSetMove(const uint8_t m[4]) {
  int last = -1;
  for (int i = 0; i < 4; i++) if (m[i]) last = i;
  return last;
}

static int firstEmptyMove(const uint8_t m[4]) {
  int last = lastSetMove(m);
  return last >= 3 ? -1 : last + 1;
}

static bool knowsMove(const uint8_t m[4], uint8_t id) {
  if (!id) return lastSetMove(m) > 0 && m[0] == 0;
  for (int i = 0; i < 4; i++) if (m[i] == id) return true;
  return false;
}

void Pet::assignMoves() {
  if (speciesId < 1) return;
  if (lastSetMove(party[active].moves) >= 0) return;
  uint8_t nat[4], npp[4];
  fillLearnset(speciesId, level(), nat, npp);
  memcpy(party[active].moves, nat, 4);
  memcpy(party[active].pp, npp, 4);
}

void Pet::drainMoveQueue() {
  uint8_t kept[12];
  uint8_t n = 0;
  Mon &m = party[active];
  for (uint8_t i = 0; i < moveQn; i++) {
    uint8_t id = moveQ[i];
    if (!id || knowsMove(m.moves, id)) continue;
    int slot = firstEmptyMove(m.moves);
    if (slot >= 0) {
      m.moves[slot] = id;
      m.pp[slot] = moveDef(id).pp;
      continue;
    }
    if (n < sizeof(kept)) kept[n++] = id;
  }
  memcpy(moveQ, kept, n);
  moveQn = n;
}

void Pet::offerLevelMoves(uint16_t fromLv, uint16_t toLv) {
  if (speciesId < 1 || toLv <= fromLv) return;
  uint8_t got[16];
  uint8_t n = movesLearnedInRange(speciesId, fromLv, toLv, got, sizeof(got));
  for (uint8_t i = 0; i < n; i++) {
    uint8_t id = got[i];
    if (!id || knowsMove(party[active].moves, id)) continue;
    bool queued = false;
    for (uint8_t k = 0; k < moveQn; k++) if (moveQ[k] == id) queued = true;
    if (queued || moveQn >= sizeof(moveQ)) continue;
    moveQ[moveQn++] = id;
  }
  drainMoveQueue();
  markSave();
}

bool Pet::movePrompt() const {
  return moveQn > 0 && speciesId >= 1 && firstEmptyMove(party[active].moves) < 0;
}

uint8_t Pet::offeredMove() const { return moveQn ? moveQ[0] : 0; }

bool Pet::replaceOfferedMove(uint8_t slot) {
  if (!movePrompt() || slot > 3) return false;
  uint8_t id = moveQ[0];
  if (id == tmTeachPending && tmTeachPending) {  // TM fra bagen: brukes opp nå (HM ikke)
    if (!isHm(id)) bagTm[id >> 3] &= (uint8_t)~(1u << (id & 7));
    tmTeachPending = 0;
  }
  memmove(moveQ, moveQ + 1, --moveQn);
  party[active].moves[slot] = id;
  party[active].pp[slot] = moveDef(id).pp;
  drainMoveQueue();
  markSave();
  return true;
}

void Pet::skipOfferedMove() {
  if (!moveQn) return;
  if (moveQ[0] == tmTeachPending) tmTeachPending = 0;  // SKIP: TM-en beholdes
  memmove(moveQ, moveQ + 1, --moveQn);
  drainMoveQueue();
  markSave();
}

bool Pet::hasTm(uint8_t moveId) const {
  if (moveId >= BAG_TM_MAX) return false;
  return (bagTm[moveId >> 3] & (1u << (moveId & 7))) != 0;
}

bool Pet::addTm(uint8_t moveId) {
  if (moveId >= BAG_TM_MAX) return false;
  if (hasTm(moveId)) return false;
  bagTm[moveId >> 3] |= (uint8_t)(1u << (moveId & 7));
  return true;
}

uint8_t Pet::firstTm() const {
  for (uint8_t i = 0; i < BAG_TM_MAX; i++)
    if (hasTm(i)) return i;
  return 255;
}

uint8_t Pet::nextTm(uint8_t after) const {
  for (uint16_t i = (uint16_t)after + 1; i < BAG_TM_MAX; i++)
    if (hasTm((uint8_t)i)) return (uint8_t)i;
  return firstTm();  // wrap
}

uint8_t Pet::countTms() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < BAG_TM_MAX; i++) if (hasTm(i)) n++;
  return n;
}

bool Pet::teachTm(uint8_t moveId, uint8_t slot) {
  if (isEgg() || speciesId < 1 || !hasTm(moveId) || slot > 3) return false;
  for (int i = 0; i < 4; i++)
    if (party[active].moves[i] == moveId) return false;
  party[active].moves[slot] = moveId;
  party[active].pp[slot] = moveDef(moveId).pp;
  markSave();
  return true;
}

bool Pet::useRareCandy() { return useCandy() == ITEM_OK; }

bool Pet::canAcceptLoot(uint8_t kind, uint8_t payload) const {
  switch (kind) {
    case LOOT_BERRY: return true;
    case LOOT_POTION: return bagPotions < BAG_POTION_MAX;
    case LOOT_BALL: return bagBalls < BAG_BALL_MAX;
    case LOOT_STONE: {
      uint8_t st = payload ? payload : 1;
      if (st > STONE_SUN) st = STONE_SUN;
      return bagStones[st] < BAG_STONE_MAX;
    }
    case LOOT_CANDY: return bagCandy < BAG_CANDY_MAX;
    case LOOT_TM:
    case LOOT_HM: return payload < BAG_TM_MAX && !hasTm(payload);
    case LOOT_EGG: return emptySlot() >= 0 || boxFree() >= 0;
    default: return false;
  }
}

bool Pet::applyLoot(uint8_t kind, uint8_t payload) {
  if (!canAcceptLoot(kind, payload)) return false;
  bool ok = false;
  switch (kind) {
    case LOOT_BERRY:
      fullness = clamp100(fullness + 18);
      joy = clamp100(joy + 6);
      ok = true;
      break;
    case LOOT_POTION:
      bagPotions++;
      ok = true;
      break;
    case LOOT_BALL:
      bagBalls++;
      ok = true;
      break;
    case LOOT_STONE: {
      uint8_t st = payload ? payload : (uint8_t)(1 + random(STONE_SUN));
      if (st > STONE_SUN) st = STONE_SUN;
      bagStones[st]++;
      ok = true;
      break;
    }
    case LOOT_CANDY:
      bagCandy++;
      ok = true;
      break;
    case LOOT_EGG:
      ok = addMysteryEgg() != EGG_NONE;
      break;
    case LOOT_TM:
    case LOOT_HM:
      ok = addTm(payload);
      break;
    default:
      break;
  }
  if (ok) markSave();
  return ok;
}

bool Pet::usePotionOnActive() {
  return false;  // HP kommer av mat, ikke potion
}

uint16_t Pet::monLevel(const Mon &m) {
  uint16_t lo = 1, hi = 999, ans = 1;
  while (lo <= hi) {
    uint16_t mid = (uint16_t)((lo + hi) / 2);
    if (xpToReachLevel(mid, growthOf(m.speciesId)) <= m.xp) { ans = mid; lo = (uint16_t)(mid + 1); }
    else hi = (uint16_t)(mid - 1);
  }
  return ans;
}

static uint16_t calcStat(uint8_t base, uint8_t gene, uint16_t lvl, uint8_t tr);

uint16_t Pet::monAtk(const Mon &m) {
  if (m.speciesId < 1) return 0;
  return calcStat(DEX_TBL[m.speciesId].bAtk, m.geneAtk, monLevel(m), m.trAtk);
}
uint16_t Pet::monDef(const Mon &m) {
  if (m.speciesId < 1) return 0;
  return calcStat(DEX_TBL[m.speciesId].bDef, m.geneDef, monLevel(m), m.trDef);
}
uint16_t Pet::monSpe(const Mon &m) {
  if (m.speciesId < 1) return 0;
  return calcStat(DEX_TBL[m.speciesId].bSpe, m.geneSpe, monLevel(m), m.trSpe);
}
uint16_t Pet::monHp(const Mon &m) {
  if (m.speciesId < 1) return 0;
  uint8_t gene = (uint8_t)((m.geneAtk + m.geneDef + m.geneSpe) / 3);
  return (uint16_t)DEX_TBL[m.speciesId].bHp * gene / 100 + monLevel(m) * 2 + 10;
}

bool Pet::offerPartyEgg() {
  int s = emptySlot();
  if (s < 0) return false;
  pushActive();
  Mon &m = party[s];
  blankMon(m);
  m.speciesId = -1;
  m.eggTarget = pickEggSpecies();
  int shinyBase = (lastEnd == CER_FAREWELL ? 32 : 64) - careBonus();
  if (shinyBase < 16) shinyBase = 16;
  m.eggShiny = (random(shinyBase) == 0);
  pullActive();
  markSave();
  return true;
}

int Pet::boxFree() const {
  for (uint16_t i = 0; i < BOX_SLOTS; i++)
    if (boxMons[i].speciesId == MON_EMPTY || boxMons[i].speciesId == 0) return (int)i;
  return -1;
}

uint16_t Pet::boxCount() const {
  uint16_t n = 0;
  for (uint16_t i = 0; i < BOX_SLOTS; i++)
    if (boxMons[i].speciesId >= 1 || monIsMysteryEgg(boxMons[i])) n++;
  return n;
}

#ifndef SIMULATOR
static bool boxFsReady() {
  static int ready = 0;
  if (ready) return ready > 0;
  if (FFat.begin(false, "/ffat", 1, "ffat")) { ready = 1; return true; }
  if (FFat.begin(true, "/ffat", 1, "ffat")) { ready = 1; return true; }
  ready = -1;
  return false;
}
#endif

void Pet::boxClear() {
  for (uint16_t i = 0; i < BOX_SLOTS; i++) blankMon(boxMons[i]);
#ifndef SIMULATOR
  if (boxFsReady()) FFat.remove("/box.bin");
#endif
}

void Pet::boxSave() {
#ifndef SIMULATOR
  if (!boxFsReady()) return;
  File f = FFat.open("/box.bin", "w");
  if (!f) return;
  uint16_t magic = 0xB0C5;
  uint16_t n = BOX_SLOTS;
  f.write((const uint8_t *)&magic, 2);
  f.write((const uint8_t *)&n, 2);
  f.write((const uint8_t *)boxMons, sizeof(boxMons));
  f.close();
#endif
}

void Pet::boxLoad() {
  for (uint16_t i = 0; i < BOX_SLOTS; i++) blankMon(boxMons[i]);
#ifndef SIMULATOR
  if (!boxFsReady() || !FFat.exists("/box.bin")) return;
  File f = FFat.open("/box.bin", "r");
  if (!f) return;
  uint16_t magic = 0, n = 0;
  if (f.read((uint8_t *)&magic, 2) != 2 || f.read((uint8_t *)&n, 2) != 2 ||
      magic != 0xB0C5 || n != BOX_SLOTS) {
    f.close();
    return;
  }
  f.read((uint8_t *)boxMons, sizeof(boxMons));
  f.close();
  for (uint16_t i = 0; i < BOX_SLOTS; i++) {
    if (boxMons[i].speciesId == 0) boxMons[i].speciesId = MON_EMPTY;
  }
#endif
}

static bool boxPush(Pet &p, const Mon &m) {
  int s = p.boxFree();
  if (s < 0) return false;
  p.boxMons[s] = m;
  p.boxMons[s].speciesId = m.speciesId;
  p.boxSave();
  return true;
}

bool Pet::addCaught(int16_t spec, uint16_t lv, bool shy, uint8_t ballType) {
  if (spec < 1 || spec > DEX_COUNT) return false;
  Mon m;
  blankMon(m);
  m.speciesId = spec;
  m.shiny = shy;
  m.geneAtk = 90 + random(21);
  m.geneDef = 90 + random(21);
  m.geneSpe = 90 + random(21);
  if (lv < 1) lv = 1;
  if (lv > 100) lv = 100;
  m.xp = xpToReachLevel(lv, growthOf(spec));
  fillLearnset(spec, lv, m.moves, m.pp);
  m.curHp = monHp(m);
  m.status = 0;
  if (ballType == BALL_FRIEND) monSetFriendship(m, 200);
  else if (ballType == BALL_LUXURY) monSetFriendship(m, 120);
  else monSetFriendship(m, FRIEND_START);
  int s = emptySlot();
  if (s >= 0) {
    party[s] = m;
    defaultCare(careSnap[s]);
    if (ballType == BALL_LUXURY) careSnap[s].joy = 100;
  } else if (!boxPush(*this, m)) {
    return false;
  }
  // not registerSpecies(): it also marks the shiny dex when the *active* pet is
  // shiny, so a normal catch showed up as shiny in the dex
  dexReg[(spec - 1) >> 3] |= (1 << ((spec - 1) & 7));
  if (shy) dexShinyReg[(spec - 1) >> 3] |= (1 << ((spec - 1) & 7));
  markSave();
  return true;
}

bool Pet::depositActive() {
  if (partyCount() < 2 || (speciesId < 1 && !isMysteryEgg())) return false;
  if (boxFree() < 0) return false;
  pushActive();
  stashCare();
  if (!boxPush(*this, party[active])) return false;
  blankMon(party[active]);
  defaultCare(careSnap[active]);
  compactParty();
  pullActive();
  applyCare();
  markSave();
  return true;
}

bool Pet::withdrawBox(uint16_t idx) {
  if (idx >= BOX_SLOTS || (boxMons[idx].speciesId < 1 && !monIsMysteryEgg(boxMons[idx]))) return false;
  int s = emptySlot();
  if (s < 0) return false;
  pushActive();
  party[s] = boxMons[idx];
  defaultCare(careSnap[s]);
  blankMon(boxMons[idx]);
  boxSave();
  markSave();
  return true;
}

void Pet::factoryReset() {
  prefs.clear();
  {
    Preferences tp;  // Link Trade-journal (trade_proto.cpp)
    tp.begin("tptrade", false);
    tp.clear();
    tp.end();
  }
  boxClear();
}

bool Pet::tryUseStone(uint8_t stone) { return useStone(stone) == ITEM_OK; }

void Pet::applyTradeFlag() {
  pushActive();
  party[active].traded = true;
  pullActive();
  // Yellow: trade-evolusjon skjer med en gang, uavhengig av stell
  int16_t tradeNext = 0;
  if (speciesId >= 1 && speciesId <= DEX_COUNT) {
    int16_t cand = 0;
    if (speciesId == 61) cand = 186;       // Poliwhirl -> Politoed
    else if (speciesId == 79) cand = 199;  // Slowpoke -> Slowking
    else if (speciesId == 366) cand = random(2) ? 367 : 368;  // Clamperl -> Huntail / Gorebyss
    else if (DEX_TBL[speciesId].evoMethod == EVO_TRADE && DEX_TBL[speciesId].evolvesTo)
      cand = (int16_t)DEX_TBL[speciesId].evolvesTo;
    if (cand && speciesUnlocked(cand)) tradeNext = cand;
  }
  if (tradeNext) {
    prevSpeciesId = speciesId;
    tradeEvoFrom = speciesId;
    speciesId = tradeNext;
    party[active].traded = false;
    pushActive();
    triggerEvent(EV_TRADE_EVO);
    registerSpecies(speciesId);
    if (level() > 0) offerLevelMoves((uint16_t)(level() - 1), level());
    sfxPlay(SFX_EVOLVE);
    evolveUntil = millis() + EVOLVE_ANIM_MS;
  }
  markSave();
}

bool Pet::replaceSlot(uint8_t slot, const Mon &incoming) {
  if (slot >= PARTY_SIZE) return false;
  pushActive();
  party[slot] = incoming;
  party[slot].traded = true;
  if (slot == active) pullActive();
  if (incoming.speciesId >= 1) registerSpecies(incoming.speciesId);
  markSave();
  return true;
}

void Pet::begin() {
  prefs.begin("tamapoke", false);
  if (!prefs.getBool("init", false)) {
    prefs.putBool("init", true);
    bagPotions = 1;
    bagBalls = 5;
    memset(ballBag, 0, sizeof(ballBag));
    ballBag[BALL_POKE] = 5;
    memset(ingBag, 0, sizeof(ingBag));
    mballMask = 0;
    forageToday = 0;
    forageDay = 0;
    newEgg();
    boxClear();
  } else {
    load();
    boxLoad();
    // bakoverkompatibel migrering: gamle egg lagret i NVS "begg" flyttes til Party/Box
    struct LegacyBagEgg { uint32_t secsLeft; int16_t species; uint8_t shiny; uint8_t pad; };
    LegacyBagEgg leg[3] = {};
    if (prefs.getBytes("begg", leg, sizeof(leg)) == sizeof(leg)) {
      bool moved = false;
      for (int i = 0; i < 3; i++) {
        if (!leg[i].secsLeft || leg[i].species < 1 || leg[i].species > DEX_COUNT) continue;
        Mon m;
        blankMon(m);
        m.speciesId = -1;
        m.eggTarget = leg[i].species;
        m.eggShiny = leg[i].shiny != 0;
        m.xp = leg[i].secsLeft > BAG_EGG_SECS ? BAG_EGG_SECS : leg[i].secsLeft;
        m.monFlags = MF_MYSTERY_EGG;
        monSetFriendship(m, FRIEND_START);
        int s = emptySlot();
        if (s >= 0) {
          party[s] = m;
          defaultCare(careSnap[s]);
          moved = true;
        } else if (boxPush(*this, m)) {
          moved = true;
        }
      }
      prefs.remove("begg");
      if (moved) save();
    }
  }
  lastTick = millis();
}

void Pet::newEgg() {
  moveQn = 0;
  ceremony = CER_NONE;
  neglectTicks = 0;
  weight = 0;
  for (uint8_t i = 0; i < PARTY_SIZE; i++) blankMon(party[i]);
  active = 0;
  speciesId = -1;
  prevSpeciesId = -1;
  eggTarget = pickEggSpecies();  // especie oculta segun rareza y pokedex
  starterPick = (registeredCount() == 0);  // primera partida: el jugador elige inicial
  // shiny: 1/64 de base, mejor tras una despedida buena y con racha/vinculo
  int shinyBase = (lastEnd == CER_FAREWELL ? 32 : 64) - careBonus();
  if (shinyBase < 16) shinyBase = 16;
  eggShiny = (random(shinyBase) == 0);
  eggTaps = 0;
  fullness = 80;
  joy = 80;
  energy = 80;
  hygiene = 100;
  poops = 0;
  ageMinutes = 0;
  xp = 0;
  careMistakes = 0;
  mistakeCooldown = 0;
  sleeping = false;
  nick[0] = 0;
  for (uint8_t i = 0; i < PARTY_SIZE; i++) defaultCare(careSnap[i]);
  pushActive();
  stashCare();
  save();
}

// progresion offline: el tiempo paso aunque estuviera apagado, pero con
// piedad — las barras bajan con suelo en 15 (vuelve hambriento, no muerto),
// sin descuidos ni escapadas en ausencia
static uint8_t dropTo(uint8_t v, uint8_t d, uint8_t fl) {
  if (v <= fl) return v;
  return (v - fl > d) ? v - d : fl;
}

void Pet::setClock(uint32_t nowEpoch) {
  lastSeenEpoch = nowEpoch;
  if (nowEpoch) save();  // persiste ya: un corte de luz no pierde la referencia
}

void Pet::advanceWeather(uint32_t mins) {
  uint8_t b = wildBiome % 6;
  if (weatherBiome != b || mins >= weatherMins) {
    weather = weatherRoll(b, (uint32_t)random(1000000));
    weatherMins = weatherDurationMin((uint32_t)random(1000000));
    weatherBiome = b;
    return;
  }
  weatherMins = (uint16_t)(weatherMins - mins);
}

int8_t Pet::weatherMood() const {
  if (isEgg() || speciesId < 1 || speciesId > DEX_COUNT) return 0;
  const DexEntry &e = DEX_TBL[speciesId];
  return weatherMoodFor(e.type, e.type2, weather, isDarkNow());
}

void Pet::syncClock(uint32_t nowEpoch) {
  uint32_t seen = prefs.getUInt("seen", 0);
  lastSeenEpoch = nowEpoch;
  if (nowEpoch == 0) return;
  uint32_t mins = (seen && nowEpoch > seen) ? (nowEpoch - seen) / 60 : 0;
  if (mins < 2 || ceremony != CER_NONE || starterPick) {
    save();  // primera vez, sin tiempo que aplicar o aun eligiendo inicial
    return;
  }
  if (mins > 14UL * 24 * 60) mins = 14UL * 24 * 60;  // tope: 2 semanas
  advanceWeather(mins);  // vaeret gikk videre mens klokka var av
  int hh = -1, mm = 0;
  bool wokeOffline = false;
  {
    struct tm t0 = {};
    if (clockLocalTime(seen, t0)) { hh = t0.tm_hour; mm = t0.tm_min; }
  }

  for (uint32_t i = 0; i < mins; i++) {
    ageMinutes++;
    if (isEgg()) {
      if (isMysteryEgg()) { mysteryEggElapse(60); continue; }  // aktivt Mystery Egg ruger offline
      if (ageMinutes >= 3) hatch();  // eclosiona en tu ausencia
      continue;
    }
    // EXP per time etter hvor fornoyd den var (som i live). Kamp og godteri kommer i tillegg.
    accrueHourXp();
    // døgnrytme også mens klokka var av: legger seg kl. 23, våkner kl. 08
    if (hh >= 0) {
      if (++mm >= 60) { mm = 0; hh = (hh + 1) % 24; }
      bool night = isNightHour(hh);
      if (night && !sleeping && !(nightSnoozed && ageMinutes < nightSnoozeAge)) {
        sleeping = true;
        nightSleep = true;
      } else if (!night && sleeping && nightSleep) {
        sleeping = false;
        nightSleep = false;
        nightSnoozed = false;
        wokeOffline = true;
        pushActive();
        restorePp(party[active]);  // sov natta over mens klokka var av
      } else if (night && sleeping) {
        nightSleep = true;  // sovnet før kl. 23: vekkes også om morgenen
      }
    }
    if (sleeping) {  // descanso: la energia vuelve rapido, igual que en vivo
      sleepMinute(nightSleep);
      continue;
    }
    fullness = dropTo(fullness, 2, 15);
    energy = clamp100(energy + 1);  // despierta sube lento; el combate gasta aparte
    if (weight > 50) energy = clamp100(energy - 1);
    hygiene = dropTo(hygiene, 1, 15);
    joy = dropTo(joy, 1, 15);
  }
  if (!isEgg()) {
    if (!sleeping) {  // durmiendo no ensucia
      uint8_t p = poops + mins / 240;
      poops = p > 3 ? 3 : p;
    }
    // la evolucion NO se aplica offline: queda lista y la dispara el usuario
    // tocando al bicho cuando vuelve (para que vea la transformacion)
  }
  if (wokeOffline && !sleeping) triggerEvent(EV_MORNING);
  Serial.printf("offline: %u min aplicados (nv.%u)\n", mins, level());
  save();
}

void Pet::update(uint32_t nowMs) {
  // fin de ceremonia: la criatura se va y queda un huevo nuevo
  if (ceremony != CER_NONE && !timeLeft(ceremonyUntil)) {
    newEgg();
    return;
  }
  while (nowMs - lastTick >= PET_TICK_MS) {
    lastTick += PET_TICK_MS;
    tick();
    checkNeedAlert();  // bare live minutter: innhenting etter av-tid piper ikke
  }
}

// Varsellyd naar et behov er kritisk lavt: en gang naar det blir kritisk, saa hvert
// NEED_ALERT_REPEAT_MIN minutt saa lenge det varer. Aldri mens den sover eller er egg.
void Pet::checkNeedAlert() {
  bool crit = !isEgg() && !sleeping && ceremony == CER_NONE && !starterPick &&
              (fullness < NEED_ALERT_LOW || joy < NEED_ALERT_LOW ||
               energy < NEED_ALERT_LOW || hygiene < NEED_ALERT_LOW);
  if (!crit) {
    needAlertOn = false;
    needAlertMins = 0;
    return;
  }
  if (needAlertOn && ++needAlertMins < NEED_ALERT_REPEAT_MIN) return;
  needAlertOn = true;
  needAlertMins = 0;
  needAlerts++;
  sfxPlay(SFX_ALERT);
}

void Pet::tick() {
  if (ceremony != CER_NONE) return;  // el tiempo se detiene en la despedida
  if (starterPick) return;  // la partida no empieza hasta elegir inicial: si el
                            // tiempo corriera aqui, el huevo eclosionaria solo a
                            // los 3 min con la especie sorteada y se perderia la
                            // eleccion del jugador
  ageMinutes++;
  advanceWeather(1);

  if (isEgg()) {
    if (isMysteryEgg()) {  // 3-dagers egg: teller bare ned mens det er aktivt
      mysteryEggElapse(PET_TICK_MS / 1000);
      if (isEgg() && ++ticksSinceSave >= 5) pendingSave = true;
      return;
    }
    if (ageMinutes >= 3) hatch();  // si no lo tocas, eclosiona solo a los 3 min
    return;
  }

  // el sueño es descanso: la energia vuelve rapido (+30/min) y las necesidades
  // bajan MUCHO mas lento que despierto y con suelo (amanece pidiendo algo de
  // mimo, no a cero, sin descuidos ni escapadas). despierto: comida -2/min,
  // energia +1/min (el combate gasta 18), hig/joy -1/min.
  // El peso aun se quema; la racha de buen cuidado (goodTicks) queda en pausa.
  // EXP hver time, vaaken eller sovende, skalert etter hvor fornoyd den var i timen.
  accrueHourXp();

  if (sleeping) {
    if (weight > 0 && ageMinutes % 3 == 0) weight--;
    sleepMinute(nightSleep);  // natt: Joy/mat synker mye saktere, Ene henter seg inn
    checkMedals();
    if (++ticksSinceSave >= 5) pendingSave = true;
    return;
  }

  fullness = clamp100(fullness - 2);
  energy = clamp100(energy + 1);
  if (fullness > 40 && poops < 3 && random(100) < 15) poops++;

  hygiene = clamp100(hygiene - 1 - 4 * poops);
  // el sobrepeso da pereza: anula la recuperacion lenta
  if (weight > 50) energy = clamp100(energy - 1);
  if (weight > 0 && ageMinutes % 3 == 0) weight--;

  // la disciplina forja la defensa: 12 h seguidas bien cuidado = +1 DEF
  if (lowestStat() >= 40) {
    if (++goodTicks >= 720) {
      goodTicks = 0;
      if (trDef < 100) trDef++;
    }
  } else {
    goodTicks = 0;
  }

  int dJoy = -1;
  if (fullness < 30) dJoy -= 2;
  if (hygiene < 30) dJoy -= 2;
  // vaer og dognrytme: trives den, synker JOY halvparten saa fort; mistrives den, litt fortere
  int8_t wm = weatherMood();
  if (wm > 0 && ageMinutes % 2 == 0) dJoy += 1;
  else if (wm < 0 && ageMinutes % 3 == 0) dJoy -= 1;
  joy = clamp100(joy + dJoy);

  // Descuido: dejar una estadistica por los suelos cuenta como error de
  // cuidado (con enfriamiento para no contar el mismo descuido cada minuto)
  if (mistakeCooldown > 0) mistakeCooldown--;
  if (lowestStat() <= 10 && mistakeCooldown == 0) {
    if (careMistakes < 255) careMistakes++;  // uint8_t: med tak, ellers gaar den rundt til 0 (som #48)
    dailyFail++;
    mistakeCooldown = 60;
    addFriendship(-2);     // vennskap synker forsiktig ved forsømmelse
    if (bond > 1) bond--;  // el descuido enfria el vinculo, pero sin arrasarlo:
                           // a -3 cada 30 min se perdia mucho mas de lo que se
                           // podia ganar en todo un dia y el vinculo se atascaba
  }

  checkMedals();  // la evolucion la dispara el usuario (canEvolveNow + tap), no el tick

  // tilfeldige Tamagotchi-hendelser (bare dagtid og våken)
  if (eventId == EV_ATTENTION) {
    if (!timeLeft(attentionUntil)) {  // ble ikke klappet: litt trist
      joy = clamp100(joy - 5);
      eventId = EV_NONE;
    }
  } else if (eventId && !eventPending && !eventShowing()) {
    eventId = EV_NONE;
  }
  if (!nextEventAge || nextEventAge > ageMinutes + 240) nextEventAge = ageMinutes + 45 + (uint32_t)random(46);
  if (ageMinutes >= nextEventAge && eventId == EV_NONE) {
    nextEventAge = ageMinutes + 45 + (uint32_t)random(46);  // ca. hvert 45.-90. minutt
    int h = localHour();
    if (h < 0 || !isNightHour(h)) {
      long r = random(100);
      if (r < 4 && grantRandomTm() != 255) triggerEvent(EV_FOUND_TM);
      else if (r < 35) triggerEvent(EV_FOUND_BERRY);
      else if (r < 60 && bagBalls < 99) triggerEvent(EV_FOUND_BALL);
      else triggerEvent(EV_ATTENTION);
    }
  }

  // abandono total: con TODO a cero durante una hora queda lista para escaparse;
  // NO se va sola, la dispara el usuario con el boton (final triste, lo presencia)
  if (fullness == 0 && joy == 0 && energy == 0 && hygiene == 0) {
    if (neglectTicks < RUNAWAY_TICKS) neglectTicks++;
    if (neglectTicks == 30) addFriendship(-1);
  } else {
    neglectTicks = 0;  // un solo cuidado la salva
  }

  // autoguardado periodico: NO escribir a flash aqui (corre dentro del loop,
  // mientras se anima); solo marcar y dejar que el loop lo vuelque al atenuar
  if (++ticksSinceSave >= 5) pendingSave = true;
}

// vuelca el guardado periodico pendiente (lo llama el loop en un momento sin
// animacion para que el paron de la escritura a flash no se vea)
void Pet::flushSave() {
  if (pendingSave) save();
}

void Pet::markSave() {
  // Keep party[active] in sync even when we defer the NVS write — hatch/feed
  // etc. mutate Pet fields; save() used to pushActive() every time.
  pushActive();
  pendingSave = true;
  ticksSinceSave = 0;
}

void Pet::healParty() {
  pushActive();
  for (uint8_t i = 0; i < PARTY_SIZE; i++) {
    Mon &m = party[i];
    if (m.speciesId < 1) continue;
    m.curHp = monHp(m);
    m.status = 0;
    for (uint8_t k = 0; k < 4; k++) {
      if (m.moves[k]) m.pp[k] = moveDef(m.moves[k]).pp;
    }
  }
  pullActive();
  markSave();
}

// quedan miembros sin registrar en la linea evolutiva de esta base?
bool Pet::lineHasUnregistered(int16_t base) const {
  int16_t cur = base;
  for (int guard = 0; cur >= 1 && cur <= DEX_COUNT && guard < 6; guard++) {
    if (!isRegistered(cur)) return true;
    if (cur == DEX_EEVEE) {
      for (int16_t b = 134; b <= 136; b++)
        if (!isRegistered(b)) return true;
      return false;
    }
    cur = DEX_TBL[cur].evolvesTo;
  }
  return false;
}

uint8_t Pet::eggRarity() const {
  return (eggTarget >= 1 && eggTarget <= DEX_COUNT) ? DEX_TBL[eggTarget].rarity : R_COMUN;
}

uint16_t Pet::hatchWeight(int16_t d) const {
  if (d < 1 || d > dexCap()) return 0;
  const DexEntry &e = DEX_TBL[d];
  uint16_t w = 0;
  if (e.rarity == R_COMUN) w = 48;         // pidgey, rattata...
  else if (e.rarity == R_RARO) w = 10;     // fosiles, snorlax, dratini...
  else if (e.rarity == R_LEGENDARIO) w = 1; // aves, mew, mewtwo
  else return 0;  // utviklede former (R_EVO) kommer aldri fra egg: de faar man ved aa utvikle (des. 2026)

  if (lastEnd == CER_RUNAWAY) {
    if (e.rarity != R_COMUN) return 0;     // el abandono cierra lo raro
  } else if (lastEnd == CER_FAREWELL) {
    if (e.rarity == R_LEGENDARIO) w = (uint16_t)(w * 4);
    else if (e.rarity == R_RARO) w = (uint16_t)(w * 2);
  }
  if (!isRegistered(d)) w = (uint16_t)(w * 3);  // sesgo a lo que falta en la dex
  if (e.rarity >= R_RARO) w = (uint16_t)(w + careBonus());
  return w;
}

// elige la especie del huevo: bare grunnformer (ikke R_EVO), vektet etter sjeldenhet
int16_t Pet::pickEggSpecies() {
  if (registeredCount() == 0) {
    return CLASSIC_DEX[random(NUM_CLASSIC_DEX)];
  }

  uint32_t total = 0;
  int16_t cap = dexCap();
  for (int16_t d = 1; d <= cap; d++) total += hatchWeight(d);
  if (total == 0) return CLASSIC_DEX[random(NUM_CLASSIC_DEX)];
  uint32_t r = (uint32_t)random((long)total);
  for (int16_t d = 1; d <= cap; d++) {
    uint16_t w = hatchWeight(d);
    if (r < w) return d;
    r -= w;
  }
  return CLASSIC_DEX[random(NUM_CLASSIC_DEX)];
}

void Pet::registerSpecies(int16_t dex) {
  if (dex < 1 || dex > DEX_COUNT) return;
  dexReg[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
  if (shiny) dexShinyReg[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
}

// la racha y el vinculo mejoran el sorteo del huevo (0..~14)
int Pet::careBonus() const {
  int s = streak > 30 ? 30 : streak;
  return s / 3 + bond / 25;
}

// primer cuidado del dia: avanza la racha y afianza el vinculo
void Pet::bumpDailyCare() {
  uint32_t d = today();
  if (d && d != dailyDay) {
    dailyDay = d;
    dailyCare = dailyFight = dailyFail = 0;
    dailyDone = false;
  }
  if (dailyCare < 30) dailyCare++;
  checkDaily();
}

void Pet::checkDaily() {
  if (dailyDone || dailyFail || dailyCare < 3 || dailyFight < 1) return;
  dailyDone = true;
  newMedal = 0x8000;  // banner diario (no es medalla de bitmask)
  medalUntil = millis() + 4000;
  sfxPlay(SFX_MEDAL);
  offerPartyEgg();
}

void Pet::noteFightWin() {
  uint32_t d = today();
  if (d && d != dailyDay) {
    dailyDay = d;
    dailyCare = dailyFight = dailyFail = 0;
    dailyDone = false;
  }
  if (dailyFight < 20) dailyFight++;
  checkDaily();
}

void Pet::registerCare() {
  if (isEgg() || ceremony != CER_NONE) return;
  bumpDailyCare();
  uint32_t d = today();
  if (d == 0 || d == lastCareDay) return;  // sin reloj, o ya conto hoy
  if (lastCareDay == 0 || d == lastCareDay + 1) {
    streak++;
  } else {
    streak = 1;        // hubo un hueco de dias
    lastMilestone = 0;
  }
  lastCareDay = d;
  bondToday = 0;
  if (streak > bestStreak) bestStreak = streak;
  bond = clamp100(bond + 4);
  uint16_t ms = (streak >= 100) ? 100 : (streak >= 30) ? 30
              : (streak >= 7)   ? 7   : (streak >= 3)  ? 3 : 0;
  if (ms > lastMilestone) {
    lastMilestone = ms;
    milestoneUntil = millis() + 4500;
  }
  checkMedals();
  markSave();
}

void Pet::addBond(uint8_t amt) {
  if (bondToday >= 20) return;  // tope diario: el vinculo no se farmea
  bond = clamp100(bond + amt);
  bondToday += amt;
}

void Pet::checkMedals() {
  if (isEgg()) return;
  uint16_t before = medals;
  if (level() >= 10) medals |= MED_LV10;
  if (level() >= 25) medals |= MED_LV25;
  if (level() >= 50) medals |= MED_LV50;
  if (berryKnown) medals |= MED_BERRY;
  if (streak >= 7) medals |= MED_STREAK7;
  if (bond >= 100) medals |= MED_BOND;
  if (DEX_TBL[speciesId].evolvesTo == 0) medals |= MED_FINAL;
  if (weight == 0 && level() >= 5 && careMistakes == 0) medals |= MED_FIT;
  uint16_t gained = medals & ~before;
  if (gained) {
    for (uint16_t m = gained; m; m &= (m - 1)) totalMedals++;
    newMedal = gained;
    medalUntil = millis() + 4000;
    if (!sleeping) sfxPlay(SFX_MEDAL);
    markSave();
  }
}

void Pet::rename(const char *name) {
  strncpy(nick, name, sizeof(nick) - 1);
  nick[sizeof(nick) - 1] = 0;
  markSave();
}

static uint16_t calcStat(uint8_t base, uint8_t gene, uint16_t lvl, uint8_t tr) {
  return (uint16_t)base * gene / 100 + lvl + tr;
}

uint16_t Pet::atkStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bAtk, geneAtk, level(), trAtk);
}
uint16_t Pet::defStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bDef, geneDef, level(), trDef);
}
uint16_t Pet::speStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bSpe, geneSpe, level(), trSpe);
}
uint16_t Pet::hpStat() const {
  if (isEgg()) return 0;
  uint8_t gene = (uint8_t)((geneAtk + geneDef + geneSpe) / 3);
  return (uint16_t)DEX_TBL[speciesId].bHp * gene / 100 + level() * 2 + 10;
}

uint16_t Pet::level() const {
  uint16_t lo = 1, hi = 999, ans = 1;
  while (lo <= hi) {
    uint16_t mid = (uint16_t)((lo + hi) / 2);
    if (xpToReachLevel(mid, growthOf(speciesId)) <= xp) {
      ans = mid;
      lo = (uint16_t)(mid + 1);
    } else {
      hi = (uint16_t)(mid - 1);
    }
  }
  return ans;
}

uint32_t Pet::xpIntoLevel() const {
  uint16_t lv = level();
  if (lv >= 999) return xpToReachLevel(999, growthOf(speciesId));
  return xp - xpToReachLevel(lv, growthOf(speciesId));
}

uint32_t Pet::xpSpanThisLevel() const {
  uint16_t lv = level();
  if (lv >= 999) return 1;
  uint8_t g = growthOf(speciesId);
  return xpToReachLevel((uint16_t)(lv + 1), g) - xpToReachLevel(lv, g);
}

uint32_t Pet::xpToNextLevel() const {
  if (level() >= 999) return 0;
  uint32_t span = xpSpanThisLevel();
  uint32_t into = xpIntoLevel();
  return span > into ? span - into : 0;
}

uint8_t Pet::careXpPerMinute() const {
  if (isEgg() || ceremony != CER_NONE) return 0;
  uint8_t q = lowestStat();
  if (sleeping) return (q >= 30) ? 1 : 0;
  if (q >= 90) return 5;   // perfecto: 300 EXP/h
  if (q >= 70) return 3;   // buen cuidado
  if (q >= 40) return 2;   // suficiente para evolucionar
  if (q >= 20) return 1;   // descuidado
  return 0;                // abandono: no sube
}

uint32_t Pet::hourlyXpFor(uint8_t content) {
  if (content >= XP_FULL_MOOD) return XP_PER_HOUR;
  return (uint32_t)XP_PER_HOUR * content / XP_FULL_MOOD;
}

void Pet::accrueHourXp() {
  contentSum += contentPct();
  if (contentMins < 255) contentMins++;
  if (ageMinutes % 60 != 0) return;
  // snitt over minuttene vi har sett denne timen (etter omstart: bare de siste)
  uint8_t avg = contentMins ? (uint8_t)(contentSum / contentMins) : contentPct();
  contentSum = 0;
  contentMins = 0;
  addXp(hourlyXpFor(avg), false);
}

uint16_t Pet::activeMaxHp() {
  if (isEgg() || speciesId < 1) return 0;
  pushActive();
  return monHp(party[active]);
}

// Maks-HP vokser med nivaa og evolusjon. Som i spillene legges okningen til
// naavaerende HP; uten dette sank HP-prosenten litt for hvert nivaa (hver time).
// En besvimt mon (0 HP) forblir besvimt: den vekkes med mat.
void Pet::carryHpGain(uint16_t oldMax) {
  if (isEgg() || speciesId < 1) return;
  pushActive();
  Mon &m = party[active];
  uint16_t nm = monHp(m);
  if (m.curHp > 0 && nm > oldMax) m.curHp = (uint16_t)(m.curHp + (nm - oldMax));
  if (m.curHp > nm) m.curHp = nm;
}

void Pet::addXp(uint32_t amt, bool playSfx) {
  if (!amt || isEgg()) return;
  uint16_t before = level();
  uint32_t cap = xpToReachLevel(999, growthOf(speciesId));
  if (xp >= cap) {
    xp = cap;
    return;
  }
  uint16_t oldMax = activeMaxHp();
  if (amt > cap - xp) xp = cap;
  else xp += amt;
  if (playSfx && level() > before) sfxPlay(SFX_LEVEL);
  if (level() > before) {
    carryHpGain(oldMax);  // ellers krymper HP-buen hver time nivået gaar opp
    offerLevelMoves(before, level());
    checkMedals();
  }
}

void Pet::grantBattleXp(uint16_t gained, bool won) {
  if (isEgg()) return;
  energy = clamp100((int)energy - 18);
  hygiene = clamp100((int)hygiene - 6);
  if (won) {
    joy = clamp100((int)joy + 10);
    // høyt vennskap: litt ekstra EXP (Yellow-aktig belønning)
    uint32_t bonus = (uint32_t)gained * friendXpBonusPct(friendship()) / 100;
    addXp((uint32_t)gained + bonus, false);
    addBond(2);
    addFriendship(2);
    registerCare();
    noteFightWin();
    fightWins++;
    if (random(100) < 28) fullness = clamp100(fullness + 16);
    sfxPlay(SFX_WIN);
  } else {
    joy = clamp100((int)joy - 8);
    addFriendship(-1);  // Yellow: besvimelse koster litt vennskap
    sfxPlay(SFX_DENY);
  }
  checkMedals();
  markSave();
}

uint8_t Pet::grantWinLoot(uint16_t foeLevel, uint8_t kind) {
  (void)foeLevel;
  (void)kind;
  return 0;  // ingen items fra seier — mat fyller HP
}

uint16_t Pet::registeredCount() const {
  uint16_t n = 0;
  int16_t cap = dexCap();
  for (int i = 1; i <= cap; i++)
    if (isRegistered(i)) n++;
  return n;
}

// forma final que ya cumplio su ciclo (7 dias): lista para despedirse. La
// despedida la dispara el usuario con el boton (no salta sola, para que la vea)
bool Pet::canFarewellNow() const {
  // no hay muerte por vejez: la mascota no se despide sola por edad.
  // el ciclo termina solo por abandono (runaway) o si el jugador la suelta.
  return false;
}

// abandono total durante 1h: lista para escaparse. La dispara el usuario con el
// boton (final triste); cuidarla un solo tick la salva (neglectTicks se resetea)
bool Pet::canRunawayNow() const {
  // des. 2026: ingen Pokemon rømmer lenger. Forsømt blir den bare trist og sliten.
  return false;
}

void Pet::startFarewell() {
  return;  // des. 2026: ingen Pokemon drar eller dør (kun RELEASE etter eget valg)
  if (isEgg() || ceremony != CER_NONE) return;
  if (speciesId >= 1) restSpecies = speciesId;
  lastEnd = CER_FAREWELL;
  ceremony = CER_FAREWELL;
  ceremonyUntil = millis() + CEREMONY_MS;
  heartUntil = ceremonyUntil;  // corazones durante toda la despedida
  sfxPlay(SFX_BYE);
  markSave();
}

void Pet::startRunaway() {
  return;  // des. 2026: rømning er slått av
  if (isEgg() || ceremony != CER_NONE) return;
  lastEnd = CER_RUNAWAY;
  ceremony = CER_RUNAWAY;
  ceremonyUntil = millis() + CEREMONY_MS;
  sfxPlay(SFX_BYE);
  markSave();
}

void Pet::release() {
  if (isEgg() || ceremony != CER_NONE) return;
  if (speciesId >= 1) restSpecies = speciesId;
  lastEnd = CER_RELEASE;
  pushActive();
  stashCare();
  if (partyCount() > 1) {
    blankMon(party[active]);
    defaultCare(careSnap[active]);
    compactParty();
    pullActive();
    applyCare();
    sfxPlay(SFX_BYE);
    markSave();
    return;
  }
  ceremony = CER_RELEASE;
  ceremonyUntil = millis() + CEREMONY_MS;
  heartUntil = ceremonyUntil;
  sfxPlay(SFX_BYE);
  markSave();
}

void Pet::hatch() {
  speciesId = eggTarget;
  shiny = eggShiny;
  // genes del individuo: 90-110% por stat (cada crianza es unica)
  geneAtk = 90 + random(21);
  geneDef = 90 + random(21);
  geneSpe = 90 + random(21);
  trAtk = trDef = trSpe = 0;
  xp = 0;
  berryKnown = false;
  bond = 0;          // vinculo, medallas y nombre son del individuo
  bondToday = 0;
  medals = 0;
  newMedal = 0;
  nick[0] = 0;
  registerSpecies(speciesId);  // criado = registrado en la pokedex
  assignMoves();
  checkMedals();     // por si nace ya en forma final (legendario)
  // Arten må ligge på Mon før HP regnes ut. 0 HP er besvimet, ikke «full».
  pushActive();
  {
    Mon &m = party[active];
    m.curHp = monHp(m);
    m.status = 0;
    for (uint8_t k = 0; k < 4; k++) {
      if (m.moves[k]) m.pp[k] = moveDef(m.moves[k]).pp;
      else m.pp[k] = 0;
    }
  }
  sfxPlay(SFX_HATCH);
  if (speciesId > 0) cryPlay((uint16_t)speciesId);
  markSave();
}

// ¿se dan ya las condiciones para evolucionar? Cada descuido retrasa la
// evolucion 1 nivel, y ademas tiene que estar bien cuidado en ese momento
// (ninguna estadistica por debajo de 40). NO evoluciona sola: la dispara el
// usuario tocando al bicho (evolve()), para que vea la transformacion.
bool Pet::setRegion(uint8_t r) {
  if (r > maxRegion()) return false;
  region = r;
  markSave();
  return true;
}

uint8_t Pet::markGymWon(uint8_t r, uint8_t gym) {
  if (gym > 7 || r > 2) return 0;
  bool hadJohto = johtoUnlocked();
  bool hadHoenn = hoennUnlocked();
  if (r == 0) gymBits |= (uint8_t)(1u << gym);
  else if (r == 1) gymBits2 |= (uint8_t)(1u << gym);
  else gymBits3 |= (uint8_t)(1u << gym);
  markSave();
  if (!hadJohto && johtoUnlocked()) { regionUnlockPending = 1; return 1; }
  if (!hadHoenn && hoennUnlocked()) { regionUnlockPending = 2; return 2; }
  return 0;
}

void Pet::spawnShedinja(uint16_t lv) {
  if (!speciesUnlocked(292)) return;
  Mon sh;
  blankMon(sh);
  sh.speciesId = 292;
  sh.xp = xpToReachLevel(lv, DEX_TBL[292].growth);
  monSetFriendship(sh, FRIEND_START);
  sh.curHp = 1;
  int ps = emptySlot();
  if (ps >= 0) {
    party[ps] = sh;
    registerSpecies(292);
  } else if (boxPush(*this, sh)) {
    registerSpecies(292);
  }
}

bool Pet::canEvolveNow() const {
  if (isEgg() || sleeping || ceremony != CER_NONE || speciesId < 1 || speciesId > DEX_COUNT) return false;
  const DexEntry &d = DEX_TBL[speciesId];
  if (lowestStat() < 40) return false;
  // Eevee -> Espeon/Umbreon via vennskap kun når Johto er opplåst
  if (speciesId == DEX_EEVEE && speciesUnlocked(196) && friendship() >= 160) return true;
  if (d.evolvesTo == 0) return false;
  if (!speciesUnlocked((int16_t)d.evolvesTo)) return false;
  if (d.evoMethod == EVO_LEVEL)
    return level() >= (uint16_t)d.evolveLevel + careMistakes;
  if (d.evoMethod == EVO_TRADE)
    return party[active].traded;
  if (d.evoMethod == EVO_FRIEND)
    return friendship() >= 160;
  // stein-evolusjon skjer KUN med riktig stein fra Item Bag (useStone)
  return false;
}

void Pet::evolve() {
  if (!canEvolveNow()) return;
  const DexEntry &d = DEX_TBL[speciesId];
  int16_t next = (int16_t)d.evolvesTo;
  if (speciesId == DEX_EEVEE && speciesUnlocked(196) && friendship() >= 160) {
    struct tm lt = {};
    int h = (lastSeenEpoch && clockLocalTime(lastSeenEpoch, lt)) ? lt.tm_hour : 12;
    next = (h >= 6 && h < 20) ? 196 : 197;  // Espeon dag / Umbreon natt
  } else if (speciesId == 236) {  // Tyrogue -> Hitmonlee / Hitmonchan / Hitmontop
    static const int16_t TYR[3] = { 106, 107, 237 };
    next = TYR[random(3)];
  } else if (speciesId == 265) {  // Wurmple -> Silcoon / Cascoon
    next = random(2) ? 266 : 268;
  } else if (speciesId == 366) {  // Clamperl -> Huntail / Gorebyss
    next = random(2) ? 367 : 368;
  }
  if (!speciesUnlocked(next)) return;
  uint16_t oldMax = activeMaxHp();
  prevSpeciesId = speciesId;
  speciesId = next;
  party[active].traded = false;
  carryHpGain(oldMax);
  registerSpecies(speciesId);
  if (prevSpeciesId == 290 && speciesId == 291) spawnShedinja(level());
  if (level() > 0) offerLevelMoves((uint16_t)(level() - 1), level());
  sfxPlay(SFX_EVOLVE);
  evolveUntil = millis() + EVOLVE_ANIM_MS;
  markSave();
}

void Pet::feed() {
  feedBerry(0);
}

// Mat er helbredelsen: ingen potions. Prosent av maks-HP.
// curHp 0 er besvimet (ikke "full"), så et måltid vekker den igjen.
void Pet::healFromFood(uint8_t percent) {
  if (isEgg() || speciesId < 1 || percent == 0) return;
  pushActive();
  Mon &m = party[active];
  if (m.speciesId < 1) return;
  uint16_t mx = monHp(m);
  if (mx == 0 || m.curHp >= mx) return;
  uint16_t heal = (uint16_t)((uint32_t)mx * percent / 100);
  if (heal < 1) heal = 1;
  uint32_t sum = (uint32_t)m.curHp + heal;
  m.curHp = sum > mx ? mx : (uint16_t)sum;
}

void Pet::feedBerry(uint8_t color) {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  uint8_t hpPct = 30;
  if (lovesBerry(color)) {
    fullness = clamp100(fullness + 35);
    joy = clamp100(joy + 10);
    heartUntil = millis() + HEART_MS;  // "le encanta!"
    berryKnown = true;                 // descubierto: se muestra en la ficha
    addBond(2);
    hpPct = 50;
  } else {
    fullness = clamp100(fullness + 25);
  }
  // Mat gir bare metthet/glede. HP, status og PP helbredes i POKECENTER.
  (void)hpPct;
  eatUntil = millis() + EAT_ANIM_MS;
  addFriendship(1);
  registerCare();
  markSave();
}

void Pet::feedCandy() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  fullness = clamp100(fullness + 10);
  joy = clamp100(joy + 12);
  weight = clamp100(weight + 12);  // las chuches pasan factura
  // godteri gir ikke HP lenger (POKECENTER helbreder)
  eatUntil = millis() + EAT_ANIM_MS;
  addFriendship(1);
  registerCare();
  markSave();
}

void Pet::playResult(uint16_t fullScore) {
  if (ceremony != CER_NONE || isEgg()) return;
  // rekorden lagrer hele poengsummen; belonningene tas med tak paa 255 (#48)
  uint8_t score = fullScore > 255 ? 255 : (uint8_t)fullScore;
  uint8_t v = trSpe + score / 5;  // jugar entrena la velocidad
  trSpe = v > 100 ? 100 : v;
  joy = clamp100(joy + 5 + (score > 15 ? 30 : score * 2));
  fullness = dropTo(fullness, 5, 5);
  int burn = (int)weight - score * 2;  // el ejercicio quema peso
  weight = burn > 0 ? burn : 0;
  if (score >= 5) heartUntil = millis() + HEART_MS;
  if (fullScore > gameHi) gameHi = fullScore;  // nuevo record
  // minigame reward: Poke Balls so the bag never stays empty
  if (score >= 3) applyLoot(LOOT_BALL, 0);
  if (score >= 15) applyLoot(LOOT_BALL, 0);
  addBond(2);
  if (score >= 3) addFriendship(1);
  registerCare();
  markSave();
}

// saco de entrenamiento: los golpes entrenan la fuerza. Devuelve la subida.
uint32_t Pet::balanceExpFor(uint8_t score) const {
  if (isEgg() || ceremony != CER_NONE || score == 0) return 0;
  if (score > BALANCE_MAX_SCORE) score = BALANCE_MAX_SCORE;
  // full runde (40) = 10 % av EXP-en fra dette nivaet til neste (artens egen kurve),
  // lineart etter score. Multipliser for aa dele, og rund av.
  const uint32_t den = BALANCE_MAX_SCORE * 10;
  uint32_t e = (uint32_t)(((uint64_t)xpSpanThisLevel() * score + den / 2) / den);
  return e < 1 ? 1 : e;  // score > 0 her, saa minst 1
}

uint32_t Pet::awardBalanceExp(uint8_t score) {
  uint32_t e = balanceExpFor(score);
  if (!e) return 0;
  uint32_t before = xp;
  addXp(e, true);  // handterer niva-opp, nye moves og medaljer
  markSave();
  return xp - before;
}

uint8_t Pet::trainStrength(uint16_t hits) {
  if (ceremony != CER_NONE || isEgg()) return 0;
  uint8_t gain = hits / 4;          // ~4 golpes = 1 punto de entrenamiento
  if (gain > 18) gain = 18;         // tope por sesion: la FUE se forja a fuego lento
  uint8_t antes = trAtk;
  uint16_t v = (uint16_t)trAtk + gain;
  trAtk = v > 100 ? 100 : (uint8_t)v;
  gain = trAtk - antes;             // lo que de verdad entro: al topar en 100 la
                                    // pantalla anunciaba +18 aunque cupieran menos
  fullness = dropTo(fullness, 5, 5);
  int burn = (int)weight - hits / 3;  // tambien quema peso
  weight = burn > 0 ? burn : 0;
  joy = clamp100(joy + 6);
  if (hits >= 20) heartUntil = millis() + HEART_MS;
  if (hits > strHi) strHi = hits;   // record de golpes
  // minigame reward: Poke Balls so the bag never stays empty
  if (hits >= 10) applyLoot(LOOT_BALL, 0);
  if (hits >= 30) applyLoot(LOOT_BALL, 0);
  addBond(2);
  if (hits >= 10) addFriendship(1);
  registerCare();
  markSave();
  return gain;
}

void Pet::play() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  joy = clamp100(joy + 25);
  fullness = clamp100(fullness - 5);
  heartUntil = millis() + HEART_MS;
  addBond(2);
  addFriendship(1);
  registerCare();
  markSave();
}

void Pet::toggleLight() {
  if (ceremony != CER_NONE) return;
  if (isEgg()) return;
  sleeping = !sleeping;
  if (sleeping) {
    nightSleep = isNightNow();  // lagt seg om natta: vekkes automatisk kl. 08
    pushActive();
    restorePp(party[active]);   // legge seg gir full PP
  } else {
    // vekket om natta: får vere våken en stund før den legger seg igjen
    if (nightSleep || isNightNow()) {
      nightSnoozed = true;
      nightSnoozeAge = ageMinutes + 30;
    }
    nightSleep = false;
  }
  markSave();
}

void Pet::clean() {
  if (ceremony != CER_NONE) return;
  poops = 0;
  hygiene = 100;
  addBond(1);
  if (!isEgg()) addFriendship(1);
  if (eventId == EV_DIRTY) eventId = EV_NONE;
  registerCare();
  markSave();
}

void Pet::caress() {
  if (ceremony != CER_NONE) return;
  if (isEgg()) return;
  if (sleeping) {             // stryk forsiktig: den sover videre ("Shh...")
    shushUntil = millis() + 2000;
    return;
  }
  joy = clamp100(joy + 5);
  heartUntil = millis() + HEART_MS;
  addBond(1);
  if (wantsAttention()) {     // den ville ha kos: ekstra glad
    joy = clamp100(joy + 10);
    attentionUntil = 0;
    addFriendship(3);
    triggerEvent(EV_ATTENTION_OK);
  } else {
    petFriend();
  }
  registerCare();
}

void Pet::eggTap() {
  if (!isEgg() || isMysteryEgg()) return;  // Mystery Egg klekkes av tid, ikke trykk
  if (++eggTaps >= 3) hatch();
  else save();
}

PetMood Pet::mood() const {
  if (sleeping) return MOOD_SLEEPING;
  if (eating()) return MOOD_EATING;
  if (lowestStat() < 25) return MOOD_SAD;
  return MOOD_HAPPY;
}

void Pet::save() {
  ticksSinceSave = 0;
  pendingSave = false;
  pushActive();
  // curHp-formatet er i bruk: uten dette ble HP-en "helbredet" ved første omstart
  // (f.eks. vekking fra dyp dvale) etter ny klokke eller RESET
  prefs.putBool("hpv", true);
  prefs.putUChar("full", fullness);
  prefs.putUChar("joy", joy);
  prefs.putUChar("ene", energy);
  prefs.putUChar("hyg", hygiene);
  prefs.putUChar("poop", poops);
  prefs.putUChar("wgt", weight);
  prefs.putUChar("gatk", geneAtk);
  prefs.putUChar("gdef", geneDef);
  prefs.putUChar("gspe", geneSpe);
  prefs.putUChar("tatk", trAtk);
  prefs.putUChar("tdef", trDef);
  prefs.putUChar("tspe", trSpe);
  prefs.putBool("bk", berryKnown);
  prefs.putBool("shy", shiny);
  prefs.putBool("eshy", eggShiny);
  prefs.putBool("stpk", starterPick);
  prefs.putBytes("dexsh", dexShinyReg, sizeof(dexShinyReg));
  prefs.putUInt("age", ageMinutes);
  prefs.putShort("dexn", speciesId);
  prefs.putShort("eggT2", eggTarget);
  prefs.putUChar("crack", eggTaps);
  prefs.putUChar("mist", careMistakes);
  prefs.putBool("sleep", sleeping);
  prefs.putUChar("lend", lastEnd);
  prefs.putUChar("wbio", wildBiome % 6);
  prefs.putUChar("wthr", weather);
  prefs.putUChar("wthb", weatherBiome);
  prefs.putUShort("wthm", weatherMins);
  if (lastSeenEpoch) prefs.putUInt("seen", lastSeenEpoch);
  prefs.putBytes("dexreg", dexReg, sizeof(dexReg));
  prefs.putUShort("strk", streak);
  prefs.putUShort("bstrk", bestStreak);
  prefs.putUInt("cday", lastCareDay);
  prefs.putUChar("bond", bond);
  prefs.putUShort("medal", medals);
  prefs.putUShort("tmedal", totalMedals);
  prefs.putUShort("mstone", lastMilestone);
  prefs.putUShort("ghi", gameHi);
  prefs.putUShort("shi", strHi);
  prefs.putUInt("xp", xp);
  prefs.putUChar("dc", dailyCare);
  prefs.putUChar("df", dailyFight);
  prefs.putUChar("dfl", dailyFail);
  prefs.putUInt("dday", dailyDay);
  prefs.putBool("ddone", dailyDone);
  prefs.putShort("rest", restSpecies);
  prefs.putUChar("gyms", gymBits);
  prefs.putUChar("gyms2", gymBits2);
  prefs.putUChar("gyms3", gymBits3);
  prefs.putUChar("wreg", region);
  prefs.putBool("nslp", nightSleep);
  prefs.putUChar("crn", craftToday);
  prefs.putUInt("crd", craftDay);
  prefs.putUChar("bln", balanceToday);
  prefs.putUInt("bld", balanceDay);
  prefs.putUInt("itd", itemDay);  // daglig item (egen nøkkel, bakoverkompatibel)
  prefs.putString("nick", nick);
  prefs.putUChar("act", active);
  prefs.putUChar("pots", bagPotions);
  ballBag[BALL_POKE] = bagBalls;
  prefs.putUChar("balls", bagBalls);
  prefs.putBytes("bbag", ballBag, sizeof(ballBag));
  prefs.putBytes("ing", ingBag, sizeof(ingBag));
  prefs.putUChar("mbm", mballMask);
  prefs.putUChar("frn", forageToday);
  prefs.putUInt("frd", forageDay);
  prefs.putUChar("candy", bagCandy);
  prefs.putUChar("fwins", fightWins);
  prefs.putBytes("stn", bagStones, sizeof(bagStones));
  prefs.putBytes("tm", bagTm, sizeof(bagTm));
  stashCare();
  prefs.putBytes("party", party, sizeof(party));
  prefs.putBytes("care6", careSnap, sizeof(careSnap));
  prefs.putBytes("mvq", moveQ, sizeof(moveQ));
  prefs.putUChar("mvqn", moveQn);
}

void Pet::load() {
  moveQn = 0;
  if (prefs.getBytes("mvq", moveQ, sizeof(moveQ)) == sizeof(moveQ)) {
    uint8_t n = prefs.getUChar("mvqn", 0);
    moveQn = n <= sizeof(moveQ) ? n : 0;
  }
  fullness = prefs.getUChar("full", 80);
  joy = prefs.getUChar("joy", 80);
  energy = prefs.getUChar("ene", 80);
  hygiene = prefs.getUChar("hyg", 100);
  poops = prefs.getUChar("poop", 0);
  weight = prefs.getUChar("wgt", 0);
  geneAtk = prefs.getUChar("gatk", 0);
  geneDef = prefs.getUChar("gdef", 0);
  geneSpe = prefs.getUChar("gspe", 0);
  if (geneAtk == 0) {  // mascota anterior a los genes: tirada unica ahora
    geneAtk = 90 + random(21);
    geneDef = 90 + random(21);
    geneSpe = 90 + random(21);
  }
  trAtk = prefs.getUChar("tatk", 0);
  trDef = prefs.getUChar("tdef", 0);
  trSpe = prefs.getUChar("tspe", 0);
  berryKnown = prefs.getBool("bk", false);
  shiny = prefs.getBool("shy", false);
  eggShiny = prefs.getBool("eshy", false);
  starterPick = prefs.getBool("stpk", false);
  memset(dexShinyReg, 0, sizeof(dexShinyReg));
  prefs.getBytes("dexsh", dexShinyReg, sizeof(dexShinyReg));
  ageMinutes = prefs.getUInt("age", 0);
  if (prefs.isKey("dexn")) {
    speciesId = prefs.getShort("dexn", -1);
    eggTarget = prefs.getShort("eggT2", 4);
  } else {
    // migracion desde la version con indices de flash (0-8)
    static const uint8_t OLD2DEX[9] = { 4, 5, 6, 1, 2, 3, 7, 8, 9 };
    int8_t old = prefs.getChar("spec", -1);
    speciesId = (old >= 0 && old < 9) ? OLD2DEX[old] : -1;
    int8_t oldT = prefs.getChar("eggT", 0);
    eggTarget = (oldT >= 0 && oldT < 9) ? OLD2DEX[oldT] : 4;
  }
  eggTaps = prefs.getUChar("crack", 0);
  careMistakes = prefs.getUChar("mist", 0);
  sleeping = prefs.getBool("sleep", false);
  lastEnd = prefs.getUChar("lend", CER_NONE);
  wildBiome = prefs.getUChar("wbio", 0) % 6;
  weather = prefs.getUChar("wthr", W_CLEAR);
  if (weather >= W_COUNT) weather = W_CLEAR;
  weatherBiome = prefs.getUChar("wthb", 255);
  weatherMins = prefs.getUShort("wthm", 0);
  if (lastEnd == CER_RUNAWAY) lastEnd = CER_NONE;  // rømning finnes ikke lenger: ingen straff på egg
  memset(dexReg, 0, sizeof(dexReg));
  prefs.getBytes("dexreg", dexReg, sizeof(dexReg));
  streak = prefs.getUShort("strk", 0);
  bestStreak = prefs.getUShort("bstrk", 0);
  lastCareDay = prefs.getUInt("cday", 0);
  bond = prefs.getUChar("bond", 0);
  medals = prefs.getUShort("medal", 0);
  totalMedals = prefs.getUShort("tmedal", 0);
  lastMilestone = prefs.getUShort("mstone", 0);
  gameHi = prefs.getUShort("ghi", 0);
  strHi = prefs.getUShort("shi", 0);
  dailyCare = prefs.getUChar("dc", 0);
  dailyFight = prefs.getUChar("df", 0);
  dailyFail = prefs.getUChar("dfl", 0);
  dailyDay = prefs.getUInt("dday", 0);
  dailyDone = prefs.getBool("ddone", false);
  restSpecies = prefs.getShort("rest", 0);
  gymBits = prefs.getUChar("gyms", 0);
  gymBits2 = prefs.getUChar("gyms2", 0);
  gymBits3 = prefs.getUChar("gyms3", 0);
  region = prefs.getUChar("wreg", 0);
  if (region > maxRegion()) region = maxRegion();
  nightSleep = prefs.getBool("nslp", false);
  craftToday = prefs.getUChar("crn", 0);
  craftDay = prefs.getUInt("crd", 0);
  balanceToday = prefs.getUChar("bln", 0);
  balanceDay = prefs.getUInt("bld", 0);
  itemDay = prefs.getUInt("itd", 0);
  if (prefs.isKey("xp")) {
    xp = prefs.getUInt("xp", 0);
  } else {
    // guardados de v1.18: nivel lineal (1 por hora de edad+combate)
    uint32_t old = ageMinutes + prefs.getUInt("bxp", 0);
    uint16_t oldLv = (uint16_t)(1 + old / 60);
    if (oldLv > 999) oldLv = 999;
    uint8_t g = growthOf(speciesId);
    if (oldLv >= 999) {
      xp = xpToReachLevel(999, g);
    } else {
      uint32_t span = xpToReachLevel((uint16_t)(oldLv + 1), g) - xpToReachLevel(oldLv, g);
      xp = xpToReachLevel(oldLv, g) + span * (old % 60) / 60;
    }
  }
  prefs.getString("nick", nick, sizeof(nick));
  bagPotions = prefs.getUChar("pots", 1);
  bagBalls = prefs.getUChar("balls", 5);
  // one-time top-up for saves that ran out of balls before minigames gave balls
  if (!prefs.getBool("bfill1", false)) {
    if (bagBalls < 5) bagBalls = 5;
    prefs.putUChar("balls", bagBalls);
    prefs.putBool("bfill1", true);
  }
  memset(ballBag, 0, sizeof(ballBag));
  if (prefs.getBytes("bbag", ballBag, sizeof(ballBag)) != sizeof(ballBag))
    memset(ballBag, 0, sizeof(ballBag));
  ballBag[BALL_POKE] = bagBalls;  // bakoverkompatibel med gamle saves
  memset(ingBag, 0, sizeof(ingBag));
  if (prefs.getBytes("ing", ingBag, sizeof(ingBag)) != sizeof(ingBag))
    memset(ingBag, 0, sizeof(ingBag));
  mballMask = prefs.getUChar("mbm", 0);
  forageToday = prefs.getUChar("frn", 0);
  forageDay = prefs.getUInt("frd", 0);
  bagCandy = prefs.getUChar("candy", 0);
  fightWins = prefs.getUChar("fwins", 0);
  memset(bagStones, 0, sizeof(bagStones));
  {
    size_t n = prefs.getBytes("stn", bagStones, sizeof(bagStones));
    if (n != sizeof(bagStones) && n != 6) memset(bagStones, 0, sizeof(bagStones));
  }
  memset(bagTm, 0, sizeof(bagTm));
  {
    size_t n = prefs.getBytes("tm", bagTm, sizeof(bagTm));
    if (n != sizeof(bagTm) && n != 10) memset(bagTm, 0, sizeof(bagTm));
  }
  for (uint8_t i = 0; i < PARTY_SIZE; i++) blankMon(party[i]);
  {
    // Un lag fra da PARTY_SIZE var 1 er én Mon. Den blir stående i plass 0.
    size_t n = prefs.getBytes("party", party, sizeof(party));
    if (n == sizeof(party) || n == sizeof(Mon)) {
      active = prefs.getUChar("act", 0);
      if (active >= PARTY_SIZE || party[active].speciesId == MON_EMPTY) active = 0;
      pullActive();
    } else {
      active = 0;
      pushActive();
    }
  }
  if (prefs.getBytes("care6", careSnap, sizeof(careSnap)) != sizeof(careSnap)) {
    for (uint8_t i = 0; i < PARTY_SIZE; i++) defaultCare(careSnap[i]);
    stashCare();
  } else {
    applyCare();
  }
  // v1.39: Mon gano curHp/status — una curacion completa al migrar
  if (!prefs.getBool("hpv", false)) {
    healParty();
    prefs.putBool("hpv", true);
  } else {
    for (uint8_t i = 0; i < PARTY_SIZE; i++) {
      Mon &m = party[i];
      if (m.speciesId < 1) continue;
      uint16_t mx = monHp(m);
      if (m.curHp > mx) m.curHp = mx;
    }
  }
  // siembra: la mascota actual cuenta como criada (guardados antiguos)
  if (speciesId >= 1) registerSpecies(speciesId);
}


// ======================================================================
// v2 (des. 2026): vennskap, døgnrytme, hendelser, verksted, trade, TM
// ======================================================================

#define FRIEND_DAY_CAP 30       // maks vennskapsøkning per dag
#define PET_FRIEND_COOLDOWN_MS (3UL * 60UL * 1000UL)

void Pet::dayRollFriend() {
  uint32_t d = today();
  if (d != friendDay) {
    friendDay = d;
    friendToday = 0;
  }
}

void Pet::addFriendship(int delta) {
  if (isEgg() || speciesId < 1 || delta == 0) return;
  Mon &m = party[active];
  int cur = monFriendship(m);
  if (delta > 0) {
    dayRollFriend();
    int room = FRIEND_DAY_CAP - (int)friendToday;
    if (room <= 0) return;
    if (delta > room) delta = room;
    friendToday = (uint8_t)(friendToday + delta);
  }
  monSetFriendship(m, cur + delta);
}

bool Pet::petFriend() {
  if (isEgg() || sleeping || speciesId < 1) return false;
  uint32_t now = millis();
  if (lastPetMs && now - lastPetMs < PET_FRIEND_COOLDOWN_MS) return false;
  lastPetMs = now ? now : 1;
  uint8_t before = friendship();
  addFriendship(1);
  return friendship() > before;
}

int Pet::localHour() const {
  if (!lastSeenEpoch) return -1;
  struct tm t = {};
  if (!clockLocalTime(lastSeenEpoch, t)) return -1;
  return t.tm_hour;
}

void Pet::nightCheck(bool uiIdle) {
  if (isEgg() || ceremony != CER_NONE || starterPick || speciesId < 1) return;
  int h = localHour();
  if (h < 0) return;
  if (!isNightHour(h)) {
    nightSnoozed = false;
    if (sleeping && nightSleep) {  // god morgen!
      sleeping = false;
      pushActive();
      restorePp(party[active]);
      nightSleep = false;
      triggerEvent(EV_MORNING);
      markSave();
    }
    return;
  }
  if (sleeping) {
    if (!nightSleep) { nightSleep = true; markSave(); }  // vekkes også kl. 08
    return;
  }
  if (nightSnoozed && ageMinutes < nightSnoozeAge) return;
  if (!uiIdle || evolving()) return;
  sleeping = true;
  nightSleep = true;
  nightSnoozed = false;
  markSave();
}

// søvn-forfall per minutt. Natt: mye saktere (Joy -1/8 min, gulv 50),
// dagslur: som før (-1/2 min, gulv 35). Energien henter seg inn i begge.
void Pet::sleepMinute(bool night) {
  energy = clamp100(energy + 30);
  if (night) {
    if (ageMinutes % 4 == 0) fullness = dropTo(fullness, 1, 35);
    if (ageMinutes % 8 == 0) joy = dropTo(joy, 1, 50);
    if (ageMinutes % 6 == 0) hygiene = dropTo(hygiene, 1, 45);
  } else {
    if (ageMinutes % 2 == 0) {
      fullness = dropTo(fullness, 1, 30);
      joy = dropTo(joy, 1, 35);
    }
    if (ageMinutes % 3 == 0) hygiene = dropTo(hygiene, 1, 45);
  }
}

void Pet::triggerEvent(uint8_t id) {
  if (isEgg() || ceremony != CER_NONE) return;
  switch (id) {
    case EV_FOUND_BALL:
      if (bagBalls < 99) bagBalls++;
      joy = clamp100(joy + 4);
      sfxPlay(SFX_HEART);
      break;
    case EV_FOUND_BERRY:
      fullness = clamp100(fullness + 8);
      energy = clamp100(energy + 6);
      joy = clamp100(joy + 4);
      sfxPlay(SFX_HEART);
      break;
    case EV_ATTENTION:
      attentionUntil = millis() + ATTENTION_MS;
      if (!attentionUntil) attentionUntil = 1;
      sfxPlay(SFX_TAP);
      break;
    case EV_DIRTY:
      hygiene = clamp100((int)hygiene - 15);
      break;
    default:
      break;
  }
  eventId = id;
  eventPending = true;
  eventMsgUntil = 0;
  markSave();
}

void Pet::noteToughBattle(bool won, uint8_t hpPct) {
  if (isEgg() || speciesId < 1) return;
  bool tough = !won || hpPct < 35;
  if (!tough) return;
  if (eventId == EV_ATTENTION) return;  // ikke overstyr et kos-ønske
  if (random(100) < 60) triggerEvent(EV_DIRTY);
}

const char *Pet::eventText() const {
  switch (eventId) {
    case EV_FOUND_BALL: return "Found a Poke Ball!";
    case EV_FOUND_BERRY: return "Found a berry! Yum!";
    case EV_ATTENTION: return "Wants a pat! Tap me!";
    case EV_ATTENTION_OK: return "Yay! Thank you! <3";
    case EV_DIRTY: return "Got dirty! Bath time?";
    case EV_MORNING: return "Good morning!";
    case EV_TRADE_EVO: return "Trade evolution!";
    case EV_FOUND_TM: return "Found a TM! See card";
    default: return nullptr;
  }
}

uint32_t Pet::today() const {
  return lastSeenEpoch ? clockLocalDay(lastSeenEpoch) : 0;
}

uint32_t Pet::balanceLocalDay() const {
  return today();
}

uint8_t Pet::balanceLeftToday() {
  uint32_t d = balanceLocalDay();
  if (d != balanceDay) {
    balanceDay = d;
    balanceToday = 0;
  }
  return balanceToday >= BALANCE_DAILY_CAP ? 0 : (uint8_t)(BALANCE_DAILY_CAP - balanceToday);
}

void Pet::noteBalanceRun() {
  balanceLeftToday();
  if (balanceToday < 255) balanceToday++;
  markSave();
}

uint8_t Pet::craftLeftToday() {
  uint32_t d = today();
  if (d != craftDay) {
    craftDay = d;
    craftToday = 0;
  }
  return craftToday >= CRAFT_DAILY_CAP ? 0 : (uint8_t)(CRAFT_DAILY_CAP - craftToday);
}

uint8_t Pet::ballCount(uint8_t b) const {
  if (b >= BALL_TYPE_COUNT) return 0;
  return b == BALL_POKE ? bagBalls : ballBag[b];
}

uint16_t Pet::totalBalls() const {
  uint16_t s = bagBalls;
  for (uint8_t i = 1; i < BALL_TYPE_COUNT; i++) s += ballBag[i];
  return s;
}

bool Pet::addBall(uint8_t b, uint8_t n) {
  if (b >= BALL_TYPE_COUNT || n == 0) return false;
  uint8_t cap = (b == BALL_MASTER) ? MASTER_BALL_MAX : BAG_BALL_MAX;
  uint8_t cur = ballCount(b);
  if (cur >= cap) return false;
  uint8_t add = (uint8_t)(cur + n > cap ? cap - cur : n);
  if (b == BALL_POKE) {
    bagBalls = (uint8_t)(bagBalls + add);
    ballBag[BALL_POKE] = bagBalls;
  } else {
    ballBag[b] = (uint8_t)(ballBag[b] + add);
  }
  markSave();
  return true;
}

bool Pet::spendBall(uint8_t b) {
  if (b >= BALL_TYPE_COUNT) return false;
  if (b == BALL_POKE) {
    if (!bagBalls) return false;
    bagBalls--;
    ballBag[BALL_POKE] = bagBalls;
  } else {
    if (!ballBag[b]) return false;
    ballBag[b]--;
  }
  markSave();
  return true;
}

bool Pet::addIngredient(uint8_t ing, uint8_t n) {
  if (ing >= ING_COUNT || n == 0) return false;
  if (ingBag[ing] >= BAG_ING_MAX) return false;
  uint8_t add = (uint8_t)(ingBag[ing] + n > BAG_ING_MAX ? BAG_ING_MAX - ingBag[ing] : n);
  ingBag[ing] = (uint8_t)(ingBag[ing] + add);
  markSave();
  return true;
}

bool Pet::canCraftBall(uint8_t b) const {
  if (b >= BALL_TYPE_COUNT) return false;
  const BallDef &d = BALL_TBL[b];
  if (!d.craftable) return false;
  if (ballCount(b) >= BAG_BALL_MAX) return false;
  if (d.ing1 != ING_NONE && ingBag[d.ing1] == 0) return false;
  if (d.ing2 != ING_NONE) {
    uint8_t need = (d.ing2 == d.ing1) ? 2 : 1;
    if (ingBag[d.ing2] < need) return false;
  }
  return true;
}

bool Pet::grantGymMasterBall(uint8_t reg) {
  if (reg > 2) return false;
  uint8_t bit = (uint8_t)(1u << reg);
  if (mballMask & bit) return false;
  mballMask |= bit;
  addBall(BALL_MASTER, 1);
  markSave();
  return true;
}

uint8_t Pet::craftBallResult(uint8_t b, uint8_t score) {
  if (isEgg() || ceremony != CER_NONE) return 0;
  if (b >= BALL_TYPE_COUNT || !BALL_TBL[b].craftable) return 0;
  if (craftLeftToday() == 0) return 0;
  const BallDef &d = BALL_TBL[b];
  if (d.ing1 != ING_NONE) {
    if (ingBag[d.ing1] == 0) return 0;
    if (d.ing2 != ING_NONE && ingBag[d.ing2] < (d.ing2 == d.ing1 ? 2 : 1)) return 0;
    ingBag[d.ing1]--;
    if (d.ing2 != ING_NONE) ingBag[d.ing2]--;
  }
  uint8_t n = craftBallsFor(score);
  uint8_t cur = ballCount(b);
  if (cur >= BAG_BALL_MAX) n = 0;
  else if (n > BAG_BALL_MAX - cur) n = (uint8_t)(BAG_BALL_MAX - cur);
  if (n > 0) addBall(b, n);
  if (craftToday < 255) craftToday++;  // 1 forsøk per fullført runde (uavhengig av 0 baller / full bag)
  energy = clamp100((int)energy - CRAFT_ENERGY);
  joy = clamp100(joy + 4);
  if (score >= 4) heartUntil = millis() + HEART_MS;
  if (n) addFriendship(1);
  registerCare();
  markSave();
  return n;
}

uint8_t Pet::craftResult(uint8_t score) {
  return craftBallResult(BALL_POKE, score);
}

uint8_t Pet::forageLeftToday() {
  uint32_t d = today();
  if (d != forageDay) {
    forageDay = d;
    forageToday = 0;
  }
  return forageToday >= FORAGE_DAILY_CAP ? 0 : (uint8_t)(FORAGE_DAILY_CAP - forageToday);
}

uint8_t Pet::forageResult(uint8_t hits, uint8_t biome, uint8_t *outIng, uint8_t cap) {
  if (isEgg() || ceremony != CER_NONE) return 0;
  if (forageLeftToday() == 0) return 0;
  if (forageToday < 255) forageToday++;
  uint8_t got = 0;
  uint8_t commonN = hits >= 6 ? 3 : hits >= 3 ? 2 : hits >= 1 ? 1 : 0;
  for (uint8_t i = 0; i < commonN; i++) {
    uint8_t ing = pickBiomeCommonIngredient(biome, (uint32_t)random(10000));
    if (addIngredient(ing, 1) && outIng && got < cap) outIng[got++] = ing;
  }
  // ~10 % sjanse for 1 sjelden ingrediens ved bra score (>= 5 treff)
  if (hits >= 5 && random(100) < 10) {
    uint8_t rare = (uint8_t)(ING_RARE_START + random(ING_COUNT - ING_RARE_START));
    if (addIngredient(rare, 1) && outIng && got < cap) outIng[got++] = rare;
  }
  joy = clamp100(joy + 3);
  if (got) addFriendship(1);
  registerCare();
  markSave();
  return got;
}

uint8_t Pet::travelLoot(uint8_t biome, uint8_t *outIng, uint8_t cap) {
  uint8_t n = (uint8_t)(1 + random(2));  // 1-2 vanlige ingredienser for det nye biomet
  uint8_t got = 0;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t ing = pickBiomeCommonIngredient(biome, (uint32_t)random(10000));
    if (addIngredient(ing, 1) && outIng && got < cap) outIng[got++] = ing;
  }
  return got;
}

uint8_t Pet::wildWinIngredient(int16_t wildSpec) {
  if (wildSpec < 1 || wildSpec > DEX_COUNT) return ING_NONE;
  if (random(100) >= 35) return ING_NONE;  // ~35 % sjanse ved villkamp-KO
  const DexEntry &e = DEX_TBL[wildSpec];
  uint8_t t = (e.type2 != 255 && random(2)) ? e.type2 : e.type;
  uint8_t ing = rareIngredientForType(t);
  return addIngredient(ing, 1) ? ing : (uint8_t)ING_NONE;
}

bool Pet::receiveTrade(uint8_t slot, const Mon &incoming) {
  if (slot >= PARTY_SIZE) return false;
  if (incoming.speciesId < 1 || incoming.speciesId > DEX_COUNT) return false;
  pushActive();
  Mon m = incoming;
  // radiodata: rens alt som ikke følger med i et bytte
  m.prevSpeciesId = -1;
  m.eggTarget = 0;
  m.evoDeclinedLv = 0;
  m.medals = 0;
  m.bond = 0;
  m.eggTaps = 0;
  m.eggShiny = false;
  m.berryKnown = false;
  m.traded = true;
  m.monFlags = 0;
  m.nick[sizeof(m.nick) - 1] = 0;
  if (m.geneAtk < 50 || m.geneAtk > 150) m.geneAtk = 100;
  if (m.geneDef < 50 || m.geneDef > 150) m.geneDef = 100;
  if (m.geneSpe < 50 || m.geneSpe > 150) m.geneSpe = 100;
  if (m.trAtk > 100) m.trAtk = 100;
  if (m.trDef > 100) m.trDef = 100;
  if (m.trSpe > 100) m.trSpe = 100;
  bool anyMove = false;
  for (int i = 0; i < 4; i++) {
    if (m.moves[i] >= moveCount()) m.moves[i] = 0;
    uint8_t mx = moveDef(m.moves[i]).pp;
    if (m.pp[i] > mx) m.pp[i] = mx;
    if (m.moves[i]) anyMove = true;
  }
  if (!anyMove) fillLearnset(m.speciesId, monLevel(m), m.moves, m.pp);
  monSetFriendship(m, FRIEND_START);  // Yellow: nytt hjem, vennskapet starter på 70
  m.status = 0;
  uint16_t mx = monHp(m);
  if (m.curHp == 0 || m.curHp > mx) m.curHp = mx;
  party[slot] = m;
  if (slot == active) pullActive();
  else defaultCare(careSnap[slot]);
  int16_t sp = m.speciesId;
  dexReg[(sp - 1) >> 3] |= (uint8_t)(1 << ((sp - 1) & 7));
  if (m.shiny) dexShinyReg[(sp - 1) >> 3] |= (uint8_t)(1 << ((sp - 1) & 7));
  setActive(slot);
  applyTradeFlag();  // Haunter/Kadabra/Machoke/Graveler utvikler seg nå
  if (speciesId >= 1 && shiny)
    dexShinyReg[(speciesId - 1) >> 3] |= (uint8_t)(1 << ((speciesId - 1) & 7));
  save();            // straks til flash: et bytte skal aldri gå tapt
  return true;
}

// Yellow TM/HM som finnes i move-tabellen (Gen 1-nummer)
struct TmEntry { uint8_t no; uint8_t move; };
// Autentiske Gen 3 TM/HM (RS/Emerald/FRLG), samme rekkefølge som tools/gen_gen3_tm.py (bit i)
static const TmEntry YELLOW_TMS[] = {
  { 2,   86 },  // TM02 Dragon Claw
  { 4,  104 },  // TM04 Calm Mind
  { 13,  25 },  // TM13 Ice Beam
  { 14,  58 },  // TM14 Blizzard
  { 15,  54 },  // TM15 Hyper Beam
  { 19,  83 },  // TM19 Giga Drain
  { 22,  19 },  // TM22 SolarBeam
  { 23,  49 },  // TM23 Iron Tail
  { 24,  22 },  // TM24 Thunderbolt
  { 25,  57 },  // TM25 Thunder
  { 26,  31 },  // TM26 Earthquake
  { 28,  30 },  // TM28 Dig
  { 29,  33 },  // TM29 Psychic
  { 30,  71 },  // TM30 Shadow Ball
  { 31,  91 },  // TM31 Brick Break
  { 35,  10 },  // TM35 Flamethrower
  { 36,  93 },  // TM36 Sludge Bomb
  { 38,  11 },  // TM38 Fire Blast
  { 39,  89 },  // TM39 Rock Tomb
  { 40,  90 },  // TM40 Aerial Ace
  { 44,  60 },  // TM44 Rest
  { 46,  76 },  // TM46 Thief
  { 47,  73 },  // TM47 Steel Wing
  { 101, 69 },  // HM01 Cut
  { 102, 67 },  // HM02 Fly
  { 103, 14 },  // HM03 Surf
  { 104, 68 },  // HM04 Strength
  { 106, 70 },  // HM06 Rock Smash
  { 107, 98 },  // HM07 Waterfall
};

// TM-premie for Kanto-arena 0-7 (Gen 3 FRLG der TM-en finnes i tabellen, ellers nærmeste Gen 3 TM)
static const uint8_t GYM_TM[8] = { 89, 25, 22, 83, 93, 104, 11, 31 };
uint8_t Pet::grantGymTm(uint8_t gym) {
  if (gym >= 8) return 255;
  uint8_t mv = GYM_TM[gym];
  return addTm(mv) ? mv : 255;
}

uint8_t Pet::grantRandomTm() {
  uint8_t cand[sizeof(YELLOW_TMS) / sizeof(YELLOW_TMS[0])];
  uint8_t n = 0;
  for (const TmEntry &e : YELLOW_TMS)
    if (e.no < 100 && !hasTm(e.move)) cand[n++] = e.move;  // HM-er finnes ikke tilfeldig
  if (!n) return 255;
  uint8_t mv = cand[random(n)];
  return addTm(mv) ? mv : 255;
}

uint8_t yellowTmNumber(uint8_t moveId) {
  for (const TmEntry &e : YELLOW_TMS)
    if (e.move == moveId) return e.no;
  return 0;
}

// Lettvekts Yellow-inspirert kompatibilitet (hele 151x55-tabellen fra ROM-en er
// ikke med i firmwaren): samme type som Pokémon-en, de nesten universelle TM-ene
// (Take Down, Double-Edge, Rest), Hyper Beam for ferdigutviklede, og fysiske
// Normal/Fighting-TM-er for alle som ikke er Bug/Ghost. Magikarp, Ditto og
// Caterpie/Weedle-linjenes første trinn kan ingen TM, som i Gen 1.
static_assert(sizeof(YELLOW_TMS) / sizeof(YELLOW_TMS[0]) == YELLOW_TM_COUNT,
              "YELLOW_TMS og tools/gen_yellow_tm.py må ha samme liste/rekkefølge");

// Ekte Gen 3 TM/HM-kompatibilitet (RS/Emerald/FRLG) for alle 386 Pokémon,
// generert til yellow_tm.h (bit i = YELLOW_TMS[i]).
bool Pet::tmCompatibleSpecies(int16_t sp, uint8_t moveId) {
  if (sp < 1 || sp > DEX_COUNT) return false;
  for (uint8_t i = 0; i < YELLOW_TM_COUNT; i++)
    if (YELLOW_TMS[i].move == moveId) return (YELLOW_TM_MASK[sp] >> i) & 1u;
  return false;
}

bool Pet::isHm(uint8_t moveId) { return yellowTmNumber(moveId) > 100; }

// ---------------- Item Bag ----------------
const char *stoneName(uint8_t stone) {
  switch (stone) {
    case STONE_MOON: return "Moon Stone";
    case STONE_FIRE: return "Fire Stone";
    case STONE_WATER: return "Water Stone";
    case STONE_THUNDER: return "Thunder Stone";
    case STONE_LEAF: return "Leaf Stone";
    case STONE_SUN: return "Sun Stone";
    default: return "Stone";
  }
}

bool evoRequirementText(int16_t sp, char *buf, unsigned n) {
  if (sp < 1 || sp > DEX_COUNT || !buf || !n) return false;
  const DexEntry &d = DEX_TBL[sp];
  if (!d.evolvesTo) return false;
  if (d.evoMethod == EVO_STONE) {
    if (sp == DEX_EEVEE) snprintf(buf, n, "Needs Fire/Water/Thunder Stone");
    else if (sp == 44) snprintf(buf, n, "Needs Leaf/Sun Stone");
    else snprintf(buf, n, "Needs %s", stoneName(d.evoStone));
    return true;
  }
  if (d.evoMethod == EVO_TRADE) {
    snprintf(buf, n, "Needs Link Trade");
    return true;
  }
  return false;
}

int16_t Pet::stoneTarget(int16_t sp, uint8_t stone) {
  if (sp < 1 || sp > DEX_COUNT || stone < STONE_MOON || stone > STONE_SUN) return 0;
  const DexEntry &d = DEX_TBL[sp];
  if (d.evoMethod != EVO_STONE || !d.evolvesTo) return 0;
  if (sp == DEX_EEVEE) {
    if (stone == STONE_WATER) return 134;    // Vaporeon
    if (stone == STONE_THUNDER) return 135;  // Jolteon
    if (stone == STONE_FIRE) return 136;     // Flareon
    return 0;
  }
  if (sp == 44) {  // Gloom -> Vileplume (Leaf Stone) eller Bellossom (Sun Stone)
    if (stone == STONE_LEAF) return 45;
    if (stone == STONE_SUN) return 182;
    return 0;
  }
  return d.evoStone == stone ? d.evolvesTo : 0;
}

int8_t Pet::partySlotForStone(uint8_t stone) const {
  for (uint8_t i = 0; i < PARTY_SIZE; i++) {
    int16_t sp = (i == active) ? speciesId : party[i].speciesId;
    int16_t t = stoneTarget(sp, stone);
    if (t && speciesUnlocked(t)) return (int8_t)i;
  }
  return -1;
}

uint8_t Pet::useStone(uint8_t stone) {
  if (stone < STONE_MOON || stone > STONE_SUN) return ITEM_CANT;
  if (isEgg() || speciesId < 1 || ceremony != CER_NONE || evolving() || movePrompt()) return ITEM_BUSY;
  if (bagStones[stone] == 0) return ITEM_NONE;
  int16_t next = stoneTarget(speciesId, stone);
  if (!next || !speciesUnlocked(next)) return ITEM_CANT;
  bagStones[stone]--;
  if (sleeping) sleeping = false;  // vekkes for å se utviklingen
  uint16_t oldMax = activeMaxHp();
  prevSpeciesId = speciesId;
  speciesId = next;
  party[active].traded = false;
  carryHpGain(oldMax);
  registerSpecies(speciesId);
  if (level() > 0) offerLevelMoves((uint16_t)(level() - 1), level());
  sfxPlay(SFX_EVOLVE);
  evolveUntil = millis() + EVOLVE_ANIM_MS;
  checkMedals();
  markSave();
  return ITEM_OK;
}

uint8_t Pet::useCandy() {
  if (isEgg() || speciesId < 1 || ceremony != CER_NONE || evolving() || movePrompt()) return ITEM_BUSY;
  if (bagCandy == 0) return ITEM_NONE;
  uint16_t lv = level();
  if (lv >= 100) return ITEM_MAX;
  pushActive();
  uint16_t oldMax = monHp(party[active]);
  uint32_t need = xpToReachLevel((uint16_t)(lv + 1), growthOf(speciesId));
  if (xp < need) xp = need;
  bagCandy--;
  pushActive();
  {
    Mon &m = party[active];
    uint16_t nm = monHp(m);
    if (nm > oldMax) m.curHp = (uint16_t)(m.curHp + (nm - oldMax));  // som i Yellow: HP-økningen legges til
    if (m.curHp > nm) m.curHp = nm;
  }
  sfxPlay(SFX_LEVEL);
  offerLevelMoves(lv, level());
  checkMedals();
  // vanlig nivå-evolusjon kan utløses av Rare Candy (med streng generasjonssperre)
  const DexEntry &d = DEX_TBL[speciesId];
  if (d.evoMethod == EVO_LEVEL && d.evolvesTo && !sleeping &&
      level() >= (uint16_t)d.evolveLevel + careMistakes) {
    int16_t next = (int16_t)d.evolvesTo;
    if (speciesId == 236) {
      static const int16_t TYR[3] = { 106, 107, 237 };
      next = TYR[random(3)];
    } else if (speciesId == 265) {
      next = random(2) ? 266 : 268;
    }
    if (speciesUnlocked(next)) {
      prevSpeciesId = speciesId;
      speciesId = next;
      registerSpecies(speciesId);
      if (prevSpeciesId == 290 && speciesId == 291) spawnShedinja(level());
      offerLevelMoves((uint16_t)(level() - 1), level());
      sfxPlay(SFX_EVOLVE);
      evolveUntil = millis() + EVOLVE_ANIM_MS;
      checkMedals();
    }
  }
  pushActive();
  markSave();
  return ITEM_OK;
}

uint8_t Pet::teachTmFromBag(uint8_t moveId) {
  if (isEgg() || speciesId < 1 || ceremony != CER_NONE || movePrompt()) return ITEM_BUSY;
  if (!hasTm(moveId)) return ITEM_NONE;
  if (!tmCompatible(moveId)) return ITEM_CANT;
  pushActive();
  Mon &m = party[active];
  if (knowsMove(m.moves, moveId)) return ITEM_KNOWN;  // sløser ikke bort TM-en
  int slot = firstEmptyMove(m.moves);
  if (slot >= 0) {
    m.moves[slot] = moveId;
    m.pp[slot] = moveDef(moveId).pp;
    if (!isHm(moveId)) bagTm[moveId >> 3] &= (uint8_t)~(1u << (moveId & 7));  // TM brukes opp
    markSave();
    return ITEM_OK;
  }
  // 4 moves: spilleren velger hvilket som byttes (samme dialog som nivå-moves).
  // TM-en forbrukes først når et move faktisk byttes ut; SKIP beholder den.
  tmTeachPending = moveId;
  if (moveQn < sizeof(moveQ)) {
    memmove(moveQ + 1, moveQ, moveQn);
    moveQ[0] = moveId;
    moveQn++;
  }
  markSave();
  return ITEM_OK;
}

bool Pet::dailyItemLeft() const {
  if (!lastSeenEpoch) return false;
  return clockLocalDay(lastSeenEpoch) != itemDay;
}

uint8_t Pet::itemCount() const {
  uint16_t n = bagCandy + countTms();
  for (uint8_t i = STONE_MOON; i <= STONE_SUN; i++) n += bagStones[i];
  return n > 255 ? 255 : (uint8_t)n;
}

bool Pet::claimDailyItem(uint8_t &kind, uint8_t &payload) {
  kind = LOOT_NONE;
  payload = 0;
  if (!dailyItemLeft()) return false;
  // pott: 35 % stein, 30 % TM/HM, 20 % Rare Candy, 15 % 3-dagers Egg
  // (faller tilbake til neste type hvis bagen er full)
  long r = random(100);
  uint8_t order[4];
  if (r < 35)      { order[0] = LOOT_STONE; order[1] = LOOT_TM;    order[2] = LOOT_CANDY; order[3] = LOOT_EGG; }
  else if (r < 65) { order[0] = LOOT_TM;    order[1] = LOOT_STONE; order[2] = LOOT_CANDY; order[3] = LOOT_EGG; }
  else if (r < 85) { order[0] = LOOT_CANDY; order[1] = LOOT_STONE; order[2] = LOOT_TM;    order[3] = LOOT_EGG; }
  else             { order[0] = LOOT_EGG;   order[1] = LOOT_STONE; order[2] = LOOT_TM;    order[3] = LOOT_CANDY; }
  for (uint8_t k = 0; k < 4 && kind == LOOT_NONE; k++) {
    if (order[k] == LOOT_STONE) {
      uint8_t st = (uint8_t)(1 + random(STONE_SUN));
      for (uint8_t t = 0; t < STONE_SUN; t++, st = (uint8_t)(st % STONE_SUN + 1))
        if (bagStones[st] < BAG_STONE_MAX) { kind = LOOT_STONE; payload = st; break; }
    } else if (order[k] == LOOT_TM) {
      uint8_t cand[YELLOW_TM_COUNT], n = 0;
      for (const TmEntry &e : YELLOW_TMS)
        if (e.no < 100 && !hasTm(e.move)) cand[n++] = e.move;
      if (n) { kind = LOOT_TM; payload = cand[random(n)]; }
    } else if (order[k] == LOOT_EGG) {
      if (canAcceptLoot(LOOT_EGG, 0)) kind = LOOT_EGG;
    } else if (bagCandy < BAG_CANDY_MAX) {
      kind = LOOT_CANDY;
    }
  }
  if (kind == LOOT_NONE) return false;  // alt er fullt: ikke bruk opp dagen
  if (kind == LOOT_EGG) {
    uint8_t where = addMysteryEgg();
    if (where == EGG_NONE) { kind = LOOT_NONE; return false; }
    payload = where;  // EGG_PARTY eller EGG_BOX
  } else {
    if (!applyLoot(kind, payload)) { kind = LOOT_NONE; return false; }
  }
  itemDay = clockLocalDay(lastSeenEpoch);
  markSave();
  save();  // straks: omstart skal ikke gi et nytt item samme dag
  return true;
}

uint8_t Pet::nextUsableTm(uint8_t after) const {
  uint8_t id = (after == 255) ? firstTm() : nextTm(after);
  for (int guard = 0; id != 255 && guard < 80; guard++) {
    if (tmCompatible(id) && !knowsMove(party[active].moves, id)) return id;
    id = nextTm(id);
  }
  return 255;
}

bool Pet::useTm(uint8_t moveId) { return teachTmFromBag(moveId) == ITEM_OK; }



// ---------------------------------------------------------------- 3-dagers Egg
const uint8_t EGG_EXCLUSIVE[] = {
  1, 4, 7, 25, 133, 147, 131, 143, 113, 137, 138, 140, 142, 132,
  106, 107, 83, 122, 115, 128, 108, 151
};
const uint8_t EGG_EXCLUSIVE_N = sizeof(EGG_EXCLUSIVE);

bool isEggExclusive(int16_t species) {
  for (uint8_t i = 0; i < EGG_EXCLUSIVE_N; i++)
    if (EGG_EXCLUSIVE[i] == species) return true;
  return false;
}

static const int16_t EGG_JOHTO[] = {
  152, 155, 158, 172, 173, 174, 175, 179, 214, 227, 228, 235, 236, 238, 239, 240, 246
};
static const int16_t EGG_HOENN[] = {
  252, 255, 258, 280, 298, 328, 345, 347, 349, 351, 352, 359, 360, 369, 371, 374
};

// Regionalt Mystery Egg: Kanto (Mew ~1.5%), Johto (Celebi ~1.5%), Hoenn (Jirachi ~1.5%)
int16_t Pet::pickBagEggSpecies() {
  uint8_t reg = region <= maxRegion() ? region : maxRegion();
  if (reg == 1) {
    if (random(1000) < 15) return 251;  // Celebi
    uint16_t total = 0;
    for (size_t i = 0; i < sizeof(EGG_JOHTO) / sizeof(EGG_JOHTO[0]); i++)
      total += isRegistered(EGG_JOHTO[i]) ? 2 : 4;
    uint16_t r = (uint16_t)random(total);
    for (size_t i = 0; i < sizeof(EGG_JOHTO) / sizeof(EGG_JOHTO[0]); i++) {
      uint16_t w = isRegistered(EGG_JOHTO[i]) ? 2 : 4;
      if (r < w) return EGG_JOHTO[i];
      r -= w;
    }
    return 175;
  }
  if (reg == 2) {
    if (random(1000) < 15) return random(2) ? 385 : 386;  // Jirachi / Deoxys
    uint16_t total = 0;
    for (size_t i = 0; i < sizeof(EGG_HOENN) / sizeof(EGG_HOENN[0]); i++)
      total += isRegistered(EGG_HOENN[i]) ? 2 : 4;
    uint16_t r = (uint16_t)random(total);
    for (size_t i = 0; i < sizeof(EGG_HOENN) / sizeof(EGG_HOENN[0]); i++) {
      uint16_t w = isRegistered(EGG_HOENN[i]) ? 2 : 4;
      if (r < w) return EGG_HOENN[i];
      r -= w;
    }
    return 280;
  }
  if (random(1000) < 15) return 151;  // Mew
  uint16_t total = 0;
  for (uint8_t i = 0; i < EGG_EXCLUSIVE_N; i++) {
    if (EGG_EXCLUSIVE[i] == 151) continue;
    total += isRegistered(EGG_EXCLUSIVE[i]) ? 2 : 4;
  }
  uint16_t r = (uint16_t)random(total);
  for (uint8_t i = 0; i < EGG_EXCLUSIVE_N; i++) {
    if (EGG_EXCLUSIVE[i] == 151) continue;
    uint16_t w = isRegistered(EGG_EXCLUSIVE[i]) ? 2 : 4;
    if (r < w) return EGG_EXCLUSIVE[i];
    r -= w;
  }
  return 133;
}

uint8_t Pet::addMysteryEgg(int16_t forceSpecies) {
  int ps = emptySlot();
  int bs = ps < 0 ? boxFree() : -1;
  if (ps < 0 && bs < 0) return EGG_NONE;
  Mon m;
  blankMon(m);
  m.speciesId = -1;
  m.eggTarget = (forceSpecies >= 1 && forceSpecies <= DEX_COUNT) ? forceSpecies : pickBagEggSpecies();
  m.eggShiny = random(32) == 0 ? 1 : 0;
  m.xp = BAG_EGG_SECS;
  m.monFlags = MF_MYSTERY_EGG;
  monSetFriendship(m, FRIEND_START);
  pushActive();
  if (ps >= 0) {
    party[ps] = m;
    defaultCare(careSnap[ps]);
    markSave();
    return EGG_PARTY;
  }
  if (!boxPush(*this, m)) return EGG_NONE;
  markSave();
  return EGG_BOX;
}

void Pet::mysteryEggElapse(uint32_t secs) {
  if (!isMysteryEgg()) return;
  xp = xp > secs ? xp - secs : 0;
  if (xp > 0) return;
  // klekking: Lv 5, vennskap 70, Pokédex, riktige Yellow-moves for Lv 5
  monFlags = 0;
  sleeping = false;
  hatch();
  xp = xpToReachLevel(BAG_EGG_LEVEL, DEX_TBL[speciesId].growth);
  ageMinutes = 0;
  memset(party[active].moves, 0, 4);
  memset(party[active].pp, 0, 4);
  pushActive();
  assignMoves();
  {
    Mon &m = party[active];
    m.monFlags = 0;
    monSetFriendship(m, FRIEND_START);
    m.curHp = monHp(m);
    m.status = 0;
  }
  mysteryHatched = speciesId;
  heartUntil = millis() + 4000;
  save();  // straks i NVS
}
