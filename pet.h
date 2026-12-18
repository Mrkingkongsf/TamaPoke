#pragma once
#include "weather.h"
#include <Arduino.h>
#include <Preferences.h>
#include "dex.h"
#include "pokeballs.h"

// 1 tick = 1 minuto de juego. Baja este valor para probar mas rapido
// (p. ej. 5000UL = las estadisticas caen 12x mas rapido).
#define PET_TICK_MS 60000UL
// Curva de EXP de Yellow, por especie (DexEntry::growth). Tope de nivel: 999.
// XP_PER_HOUR es un ingreso plano: en Medium Fast, 48*24 = 1152 llega a Nv.10
// (1000) en un dia, y 48*168 = 8064 llega a Nv.20 (8000) en una semana.
#define XP_PER_HOUR 48
// Des. 2026: EXP per time folger hvor fornoyd den har vaert gjennom timen
// (snittet av FOOD/JOY/ENE/HYG, malt hvert minutt). Snitt >= XP_FULL_MOOD gir
// full XP_PER_HOUR; under det synker den lineaert mot 0.
#define XP_FULL_MOOD 80
// varsellyd naar FOOD/JOY/ENE/HYG er under denne (samme grense som "sulten"-meldingene)
#define NEED_ALERT_LOW 25
#define NEED_ALERT_REPEAT_MIN 30  // gjenta hvert 30. minutt mens det fortsatt er kritisk
#define EAT_ANIM_MS 2500UL
#define HEART_MS 1500UL
#define EVOLVE_ANIM_MS 5200UL              // animacion de evolucion (mas larga = mas epica)
#define CEREMONY_MS 10000UL                // duracion de la despedida en pantalla
#define FAREWELL_AGE_MIN (3UL * 24 * 60)   // se despide a los 3 dias de juego (en forma final)
#define RUNAWAY_TICKS 60                   // se escapa tras 1 h con TODO a cero

// milisegundos que faltan hasta `deadline` (0 si ya paso, o si deadline==0:
// "temporizador inactivo"). Todos los temporizadores del juego (dialogos,
// animaciones) se guardan como un instante absoluto "deadline = millis() +
// duracion" y se comparaban con millis() < deadline / millis() > deadline;
// eso se rompe cuando millis() da la vuelta a los ~49,7 dias de uptime. La
// resta sin signo, reinterpretada como con signo, es segura frente a esa
// vuelta mientras el intervalo real sea muy inferior a ~24,8 dias (aqui el
// temporizador mas largo son ~12 s), sin cambiar como se guarda el deadline.
static inline uint32_t timeLeft(uint32_t deadline) {
  if (!deadline) return 0;
  int32_t left = (int32_t)(deadline - millis());
  return left > 0 ? (uint32_t)left : 0;
}

// ceremonias de fin de ciclo
enum : uint8_t { CER_NONE = 0, CER_FAREWELL, CER_RUNAWAY, CER_RELEASE };

enum PetMood : uint8_t { MOOD_HAPPY, MOOD_SAD, MOOD_EATING, MOOD_SLEEPING };

// medallas del individuo (bitmask)
enum : uint16_t {
  MED_LV10 = 1 << 0, MED_LV25 = 1 << 1, MED_LV50 = 1 << 2,
  MED_BERRY = 1 << 3, MED_STREAK7 = 1 << 4, MED_BOND = 1 << 5,
  MED_FINAL = 1 << 6, MED_FIT = 1 << 7,
};
#define MED_COUNT 8
#define PARTY_SIZE 6
#define BOX_SLOTS 151
#define MON_EMPTY ((int16_t)-2)

// Stell som følger individet når man bytter hvem som står på skjermen.
struct CareSnap {
  uint8_t fullness, joy, energy, hygiene, poops, weight, sleeping;
};

struct Mon {
  int16_t speciesId;       // MON_EMPTY, -1 huevo, 1-151
  int16_t prevSpeciesId;
  int16_t eggTarget;
  uint32_t xp;
  uint32_t ageMinutes;
  uint16_t medals;
  uint16_t evoDeclinedLv;
  uint8_t geneAtk, geneDef, geneSpe;
  uint8_t trAtk, trDef, trSpe;
  uint8_t careMistakes;
  uint8_t bond;
  uint8_t eggTaps;
  uint8_t moves[4];
  uint8_t pp[4];
  uint16_t curHp;          // HP actual (0 = KO). Se escribe al salir del combate.
  uint8_t status;          // ST_* (battle.h); 0 = sano
  char nick[12];
  bool shiny;
  bool eggShiny;
  bool berryKnown;
  bool traded;             // acaba de llegar por intercambio
  // v2 (des. 2026): vennskap som i Pokémon Yellow, lagt i de 3 padding-bytene
  // på slutten av structen, så sizeof(Mon) er uendret (60) og gamle "party"-blober
  // og boks-filen lastes som før. friendChk = friendship ^ FRIEND_CHK markerer at
  // verdien er gyldig; gamle lagringer (søppel/0 i paddingen) leses som 70.
  uint8_t friendship;
  uint8_t friendChk;
  uint8_t monFlags;        // reservert (0)
};
static_assert(sizeof(Mon) == 60, "Mon ma vere 60 byte: party-blob og boks-fil er lagret med denne storrelsen");

#define FRIEND_START 70
#define FRIEND_MAX 255
#define FRIEND_CHK 0x5A
static inline uint8_t monFriendship(const Mon &m) {
  return (uint8_t)(m.friendship ^ FRIEND_CHK) == m.friendChk ? m.friendship : (uint8_t)FRIEND_START;
}
static inline void monSetFriendship(Mon &m, int v) {
  if (v < 0) v = 0;
  if (v > FRIEND_MAX) v = FRIEND_MAX;
  m.friendship = (uint8_t)v;
  m.friendChk = (uint8_t)(m.friendship ^ FRIEND_CHK);
}
// 0..5 hjerter (Yellow-aktige terskler)
static inline uint8_t friendHearts(uint8_t f) {
  return f >= 250 ? 5 : f >= 200 ? 4 : f >= 150 ? 3 : f >= 100 ? 2 : f >= 50 ? 1 : 0;
}
// bonus i prosent på kamp-EXP ved høyt vennskap
static inline uint8_t friendXpBonusPct(uint8_t f) { return f >= 220 ? 20 : f >= 150 ? 10 : 0; }
// ekstra kritisk-sjanse (av 256) ved høyt vennskap (kun ikke-PvP: PvP må vere deterministisk)
static inline uint8_t friendCritBonus(uint8_t f) { return f >= 220 ? 16 : f >= 150 ? 8 : 0; }

// døgnrytme: natt = 23:00-07:59 lokal norsk tid. Pokémon-en sovner KUN
// automatisk i dette vinduet (Sleep-knappen virker fortsatt når som helst).
#define NIGHT_START_H 23
#define NIGHT_END_H 8
static inline bool isNightHour(int h) { return h >= 0 && (h >= NIGHT_START_H || h < NIGHT_END_H); }

// tilfeldige Tamagotchi-hendelser (Pet::eventId). 1-3 er eldre, usynlige id-er.
enum : uint8_t {
  EV_NONE = 0, EV_OLD_BERRY = 1, EV_OLD_SLEEPY = 2, EV_OLD_LAZY = 3,
  EV_FOUND_BALL = 4, EV_FOUND_BERRY = 5, EV_ATTENTION = 6, EV_DIRTY = 7,
  EV_ATTENTION_OK = 8, EV_MORNING = 9, EV_FRIEND_UP = 10, EV_TRADE_EVO = 11,
  EV_FOUND_TM = 12
};
#define ATTENTION_MS (15UL * 60UL * 1000UL)
#define CRAFT_DAILY_CAP 10   // maks CRAFT-forsøk per norsk døgn
#define BAG_BALL_MAX 99
#define BAG_STONE_MAX 10
#define BAG_CANDY_MAX 30
#define BAG_POTION_MAX 9
#define BAG_TM_MAX 112
#define CRAFT_ENERGY 8       // energikostnad per verksted-runde
// Yellow TM/HM-nummer for en move-id (TM01-50 = 1..50, HM01-05 = 101..105), 0 = ikke TM
uint8_t yellowTmNumber(uint8_t moveId);
// "Needs Fire Stone" / "Needs Link Trade" for stein-/bytte-evolusjoner (false = vanlig nivå)
bool evoRequirementText(int16_t species, char *buf, unsigned n);
const char *stoneName(uint8_t stone);  // "Fire Stone"
// antall baller for en verksted-score (0-6): 0-1 -> 0, 2-3 -> 1, 4-5 -> 2, 6 -> 3
static inline uint8_t craftBallsFor(uint8_t score) {
  return score >= 6 ? 3 : score >= 4 ? 2 : score >= 2 ? 1 : 0;
}

// 3-dagers Mystery Egg (rett i Party eller PC-boks, ikke i Item Bag)
#define BAG_EGG_SECS (3UL * 86400UL)
#define BAG_EGG_LEVEL 5
// Mon.monFlags for et Mystery Egg i party/boks: speciesId = -1, eggTarget = art,
// eggShiny = shiny, xp = gjenværende sekunder. Teller bare ned når egget er AKTIVT.
#define MF_MYSTERY_EGG 0xE6
static inline bool monIsMysteryEgg(const Mon &m) { return m.speciesId == -1 && m.monFlags == MF_MYSTERY_EGG; }
// arter som bare kommer fra 3-dagers Egg (aldri i vanlig villkamp); Mew er ekstra sjelden
extern const uint8_t EGG_EXCLUSIVE[];
extern const uint8_t EGG_EXCLUSIVE_N;
bool isEggExclusive(int16_t species);

class Pet {
public:
  Mon party[PARTY_SIZE];
  CareSnap careSnap[PARTY_SIZE] = {};
  Mon boxMons[BOX_SLOTS];
  uint8_t active = 0;
  uint8_t bagPotions = 1;
  uint8_t bagBalls = 5;  // speiler ballBag[BALL_POKE] (NVS-bakoverkompatibel)
  uint8_t ballBag[BALL_TYPE_COUNT] = { 5, 0 };
  uint8_t ingBag[ING_COUNT] = { 0 };
  uint8_t mballMask = 0;  // 3-bit flagg: Kanto/Johto/Hoenn 8. gym Master Ball (maks 3)
  uint8_t bagStones[7] = { 0, 0, 0, 0, 0, 0, 0 };  // index STONE_* (0..STONE_SUN)
  uint8_t bagCandy = 0;          // Rare Candy (instant +1 level)
  uint8_t bagTm[14] = { 0 };     // bitset of owned TMs/HMs (MOVE_COUNT <= 112)
  uint8_t fightWins = 0;
  uint8_t wildBiome = 0;         // gjeldende sted (0..5), lagret i NVS "wbio" 

  // Quest expedition loot kinds (Pokémon Quest-style finds)
  enum : uint8_t {
    LOOT_NONE = 0, LOOT_BERRY, LOOT_POTION, LOOT_BALL,
    LOOT_STONE, LOOT_CANDY, LOOT_TM, LOOT_HM, LOOT_EGG
  };
  // Estadisticas 0..100
  uint8_t fullness = 80;  // comida
  uint8_t joy = 80;       // felicidad
  uint8_t energy = 80;    // energia
  uint8_t hygiene = 100;  // limpieza
  uint8_t poops = 0;      // cacas en pantalla (max 3)
  uint8_t weight = 0;     // 0-100: las chuches engordan, el minijuego quema
  // genes (90-110%, se tiran al eclosionar) y entrenamiento (0-100)
  uint8_t geneAtk = 100, geneDef = 100, geneSpe = 100;
  uint8_t trAtk = 0, trDef = 0, trSpe = 0;
  bool berryKnown = false;  // ya descubrio su baya favorita
  bool shiny = false;       // variante de color rara (se sortea en el huevo)
  uint32_t ageMinutes = 0;
  int16_t speciesId = -1;      // numero de Pokedex (1-151), -1 = huevo
  int16_t prevSpeciesId = -1;  // para la animacion de evolucion
  uint8_t careMistakes = 0;   // descuidos: cada uno retrasa la evolucion 1 nivel
  bool sleeping = false;
  uint32_t lastSeenEpoch = 0;   // ultima hora RTC vista (para progresion offline)
  uint8_t ceremony = CER_NONE;  // despedida/escapada/liberacion en curso
  uint8_t lastEnd = CER_NONE;   // como acabo la anterior (afecta al huevo)
  static constexpr size_t DEX_REG_BYTES = (DEX_COUNT + 7) / 8;  // 49 bytes (386 bits)
  uint8_t dexReg[DEX_REG_BYTES] = { 0 };       // pokedex de criados (bitmap 386 bits)
  uint8_t dexShinyReg[DEX_REG_BYTES] = { 0 };  // criados en version shiny
  // racha de cuidado diario (del jugador: persiste entre crianzas)
  uint16_t streak = 0, bestStreak = 0;
  uint32_t lastCareDay = 0;
  // vinculo (del bicho: sube lento con cuidado, se resetea al nacer otro)
  uint8_t bond = 0;
  char nick[12] = "";    // apodo (vacio = nombre de especie)
  // medallas: del individuo + contador acumulado entre todas las crianzas
  uint16_t medals = 0, totalMedals = 0;
  uint16_t newMedal = 0;   // recien conseguida(s), para celebrar
  uint16_t lastMilestone = 0;  // hito de racha ya celebrado
  uint16_t gameHi = 0;     // record del minijuego (del jugador)
  uint16_t strHi = 0;      // record de golpes al saco
  uint32_t xp = 0;         // EXP total (cuidado por minuto + combates). Nivel = cubica.
  uint8_t eventId = 0;     // 1 baya 2 sueno 3 perezoso
  uint32_t eventUntil = 0;
  uint8_t dailyCare = 0, dailyFight = 0, dailyFail = 0;
  uint32_t dailyDay = 0;
  bool dailyDone = false;
  int16_t restSpecies = 0; // ultima despedida (cosmetica)
  uint8_t gymBits = 0;      // Kanto badges (bits 0..7)
  uint8_t gymBits2 = 0;     // Johto badges (bits 0..7)
  uint8_t gymBits3 = 0;     // Hoenn badges (bits 0..7)
  uint8_t region = 0;       // 0=Kanto, 1=Johto, 2=Hoenn
  uint8_t regionUnlockPending = 0;  // 1=Johto unlocked, 2=Hoenn unlocked (toast)

  void begin();                 // carga estado de NVS (o crea el primer huevo)
  void update(uint32_t nowMs);  // llamar en cada loop()

  // Acciones (botones tactiles)
  void feed();              // baya roja (compatibilidad)
  void feedBerry(uint8_t color);  // 0 roja, 1 azul, 2 verde. Sube fullness y HP.
  void feedCandy();         // sube fullness un poco, y un poco de HP
  void healFromFood(uint8_t percent);  // % de HP max del activo (0 = desmayado)
  bool lovesBerry(uint8_t color) const {
    return speciesId >= 1 && (speciesId % 3) == color;
  }
  void playResult(uint16_t fullScore);  // recompensa del minijuego (entrena VEL)
  // Balance: EXP etter score (opptil 1/4 av nivaet ved 40 poeng). 0 for egg.
  uint32_t balanceExpFor(uint8_t score) const;
  uint32_t awardBalanceExp(uint8_t score);  // gir EXP via addXp, lagrer; returnerer gitt EXP
  uint8_t trainStrength(uint16_t hits);  // saco de entrenamiento (entrena FUE)
  bool applyLoot(uint8_t kind, uint8_t payload);  // grant one Quest find
  bool canAcceptLoot(uint8_t kind, uint8_t payload) const;  // bag not full / TM new
  bool useRareCandy();                   // bag -> +1 level
  bool usePotionOnActive();              // out of battle: +1/2 HPMax, costs 1 potion
  bool hasTm(uint8_t moveId) const;
  bool addTm(uint8_t moveId);
  bool teachTm(uint8_t moveId, uint8_t slot);  // overwrite party move slot 0-3
  uint8_t firstTm() const;               // first owned TM move id, or 255
  uint8_t nextTm(uint8_t after) const;   // next owned TM after `after`, or 255
  uint8_t countTms() const;
  void noteFightWin();
  void checkDaily();
  void bumpDailyCare();
  bool showEvent() const { return timeLeft(eventUntil) > 0 && eventId; }

  // ---- vennskap (Pokémon Yellow, 0-255, start 70) for aktiv Pokémon ----
  uint8_t friendship() const { return monFriendship(party[active]); }
  void addFriendship(int delta);  // positiv økning har daglig tak (FRIEND_DAY_CAP)
  bool petFriend();               // stryking på hovedskjermen: +1 med nedkjøling

  // ---- døgnrytme ----
  bool nightSleep = false;        // sover fordi det er natt (vekkes 08:00)
  int localHour() const;          // 0-23 fra RTC-tiden, -1 uten klokke
  bool isNightNow() const { return isNightHour(localHour()); }
  bool isDarkNow() const { return isDarkHour(localHour()); }  // himmel/spokelser: 20-06
  // ---- vaer (weather.h): trekkes tilfeldig per biom, varer 2-5 timer ----
  uint8_t weather = W_CLEAR;     // trukket vaer (lagret)
  uint8_t weatherBiome = 255;    // biomet vaeret ble trukket for (255 = ikke trukket)
  uint16_t weatherMins = 0;      // minutter igjen av vaeret
  void advanceWeather(uint32_t mins);  // teller ned; trekker nytt ved utlop eller nytt biom
  uint8_t weatherNow() const { return weatherEffective(weather, isDarkNow()); }
  int8_t weatherMood() const;    // aktiv Pokemon: +1 trives, -1 mistrives, 0 noytral
  // kalles fra loop(): legger seg kl. 23 (når UI er i ro), våkner kl. 08
  void nightCheck(bool uiIdle);
  bool showShush() const { return timeLeft(shushUntil) > 0; }

  // ---- tilfeldige hendelser ----
  bool eventPending = false;      // ny hendelse som ikke er vist enda
  uint32_t eventMsgUntil = 0;     // beskjed vises på hovedskjermen til hit
  const char *eventText() const;  // kort beskjed for eventId (nullptr = ingen)
  bool eventShowing() const { return eventId && timeLeft(eventMsgUntil) > 0; }
  void showPendingEvent() {       // hovedskjermen er synlig: start visningen nå
    if (!eventPending) return;
    eventPending = false;
    eventMsgUntil = millis() + (eventId == EV_ATTENTION ? 12000UL : 6000UL);
  }
  bool wantsAttention() const { return eventId == EV_ATTENTION && timeLeft(attentionUntil) > 0; }
  void triggerEvent(uint8_t id);  // public for tester / seriekonsoll
  void noteToughBattle(bool won, uint8_t hpPct);  // kan gjøre Pokémon-en skitten

  // ---- Pokéball-verksted ----
  uint8_t craftToday = 0;
  uint8_t balanceToday = 0;   // Balance-runder i dag
  uint32_t balanceDay = 0;    // lokal dag for balanceToday
  uint32_t craftDay = 0;
  uint8_t craftLeftToday();
  uint8_t balanceLeftToday();  // Balance: 10 runder per norsk kalenderdag
  void noteBalanceRun();       // tell en fullfort Balance-runde
  uint32_t balanceLocalDay() const;
  uint8_t forageToday = 0;
  uint32_t forageDay = 0;
  uint8_t forageLeftToday();
  bool canForage() const { return !isEgg() && !sleeping && ceremony == CER_NONE; }
  uint8_t forageResult(uint8_t hits, uint8_t biome, uint8_t *outIng = nullptr, uint8_t cap = 0);
  uint8_t travelLoot(uint8_t biome, uint8_t *outIng = nullptr, uint8_t cap = 0);
  uint8_t wildWinIngredient(int16_t wildSpec);

  uint8_t ballCount(uint8_t ballType) const;
  uint16_t totalBalls() const;
  bool addBall(uint8_t ballType, uint8_t n = 1);
  bool spendBall(uint8_t ballType);
  bool addIngredient(uint8_t ing, uint8_t n = 1);
  bool canCraftBall(uint8_t ballType) const;
  bool grantGymMasterBall(uint8_t region);  // 1 engangspremie per regions 8. gym (maks 3)

  bool canCraft() const { return !isEgg() && !sleeping && ceremony == CER_NONE && energy >= CRAFT_ENERGY; }
  uint8_t craftBallResult(uint8_t ballType, uint8_t score);  // score 0-6 -> 0-3 valgt balltype
  uint8_t craftResult(uint8_t score);  // alias for craftBallResult(BALL_POKE, score)

  // ---- Link Trade ----
  bool receiveTrade(uint8_t slot, const Mon &incoming);  // bytter ut slot, lagrer straks
  bool takeTradeEvo(int16_t &from) {
    if (!tradeEvoFrom) return false;
    from = tradeEvoFrom;
    tradeEvoFrom = 0;
    return true;
  }
  int16_t tradeEvoFrom = 0;       // art før trade-evolusjon (for sprite-animasjonen)

  // ---- Item Bag (des. 2026): steiner, Rare Candy, TM/HM. Ingen potions. ----
  // Resultatkoder for bruk av items
  enum : uint8_t { ITEM_OK = 0, ITEM_NONE, ITEM_CANT, ITEM_KNOWN, ITEM_BUSY, ITEM_MAX };
  static int16_t stoneTarget(int16_t species, uint8_t stone);  // art etter stein, 0 = virker ikke
  uint8_t useStone(uint8_t stone);          // aktiv Pokémon; forbruker 1 stein ved suksess
  int8_t partySlotForStone(uint8_t stone) const;  // hvem i laget kan bruke steinen (-1 = ingen)
  uint8_t useCandy();                       // +1 nivå (maks 100), moves + nivå-evolusjon
  uint8_t teachTmFromBag(uint8_t moveId);   // ekte Yellow-kompatibilitet; TM forbrukes, HM ikke
  static bool isHm(uint8_t moveId);
  uint8_t tmTeachPending = 0;               // TM som venter på valg av move-slot
  // daglig item-minispill: maks 1 item per norsk kalenderdag (NVS "itd")
  uint32_t itemDay = 0;
  bool dailyItemLeft() const;
  bool claimDailyItem(uint8_t &kind, uint8_t &payload);  // false = allerede hentet i dag
  uint8_t itemCount() const;                // totalt antall items i bagen
  // ---- 3-dagers Mystery Egg (rett i Party eller PC-boks) ----
  enum : uint8_t { EGG_NONE = 0, EGG_PARTY = 1, EGG_BOX = 2 };
  int16_t pickBagEggSpecies();               // egg-eksklusive arter (+ sjelden Mew), heller mot nye
  uint8_t addMysteryEgg(int16_t forceSpecies = 0);  // legger i Party (eller Box); bytter IKKE aktiv
  // Mystery Egg som aktiv Pokémon: nedtellingen går bare da (live ticks + RTC-innhenting)
  bool isMysteryEgg() const { return isEgg() && monFlags == MF_MYSTERY_EGG; }
  uint32_t mysteryEggSecsLeft() const { return isMysteryEgg() ? xp : 0; }
  void mysteryEggElapse(uint32_t secs);      // trekker fra tid; klekker ved 0
  bool takeMysteryHatch(int16_t &sp) { if (!mysteryHatched) return false; sp = mysteryHatched; mysteryHatched = 0; return true; }
  int16_t mysteryHatched = 0;
  uint8_t monFlags = 0;                      // aktiv kopi av Mon.monFlags
  // TM/HM: ekte Pokémon Yellow-kompatibilitet (yellow_tm.h, generert fra pokeyellow)
  static bool tmCompatibleSpecies(int16_t species, uint8_t moveId);
  bool tmCompatible(uint8_t moveId) const { return tmCompatibleSpecies(speciesId, moveId); }
  uint8_t nextUsableTm(uint8_t after) const;  // neste eide + kompatible TM (255 = ingen)
  bool useTm(uint8_t moveId);                 // lærer bort via samme dialog som nivå-moves
  uint8_t grantGymTm(uint8_t gym);            // TM-premie for arena-seier (255 = hadde den)
  uint8_t grantRandomTm();                    // sjelden funnet TM (255 = ingen ny)

  // stats de combate: base real de gen 1 x genes + nivel + entrenamiento
  uint16_t atkStat() const;
  uint16_t defStat() const;
  uint16_t speStat() const;
  uint16_t hpStat() const;
  void grantBattleXp(uint16_t xp, bool won);  // combate: EXP + cansancio
  // Win loot: kind WIN_WILD / WIN_TRAINER / WIN_GYM; scaled by foe level.
  // Returns how many bag items were actually added.
  enum : uint8_t { WIN_WILD = 0, WIN_TRAINER = 1, WIN_GYM = 2 };
  uint8_t grantWinLoot(uint16_t foeLevel, uint8_t kind);
  void healParty();  // Poké Center: HP/PP/status de todo el equipo
  void markSave();   // NVS diferido (anti-parpadeo: no congela el loop al tocar)
  void play();
  void toggleLight();  // dormir / despertar
  void clean();
  void caress();  // tocar al bicho
  void eggTap();  // tocar el huevo: 3 toques y eclosiona
  void newEgg();   // huevo nuevo (sorteo ponderado innenfor opplaste regioner)
  bool johtoUnlocked() const { return gymBits == 0xFF; }
  bool hoennUnlocked() const { return johtoUnlocked() && gymBits2 == 0xFF; }
  bool speciesUnlocked(int16_t sp) const {
    if (sp < 1 || sp > DEX_COUNT) return false;
    if (sp <= DEX_KANTO_MAX) return true;
    if (sp <= DEX_JOHTO_MAX) return johtoUnlocked();
    return hoennUnlocked();
  }
  uint8_t maxRegion() const { return hoennUnlocked() ? 2 : (johtoUnlocked() ? 1 : 0); }
  int16_t dexCap() const { return hoennUnlocked() ? DEX_HOENN_MAX : (johtoUnlocked() ? DEX_JOHTO_MAX : DEX_KANTO_MAX); }
  uint8_t regionGymBits(uint8_t r) const { return r == 0 ? gymBits : (r == 1 ? gymBits2 : (r == 2 ? gymBits3 : 0)); }
  bool setRegion(uint8_t r);
  uint8_t markGymWon(uint8_t r, uint8_t gym);  // 0=ingen ny region, 1=Johto, 2=Hoenn
  uint8_t takeRegionUnlock() { uint8_t v = regionUnlockPending; regionUnlockPending = 0; return v; }
  bool isSpeciesUnlocked(int16_t sp) const { return sp >= 1 && sp <= dexCap(); }
  void release();  // soltar (ajustes o pulsacion larga + confirmar)
  void syncClock(uint32_t nowEpoch);  // aplica el tiempo transcurrido apagado
  void setClock(uint32_t nowEpoch);   // fija la hora sin aplicar progresion
  void startFarewell();  // tambien usable desde la consola serie (BYE)
  void startRunaway();   // tambien usable desde la consola serie (RUN)

  bool isEgg() const { return speciesId < 0 && speciesId != MON_EMPTY; }
  bool slotEmpty() const { return speciesId == MON_EMPTY; }
  Mon &mon() { return party[active]; }
  const Mon &mon() const { return party[active]; }
  void pushActive();
  void pullActive();
  void stashCare();
  void applyCare();
  bool setActive(uint8_t slot);
  int emptySlot() const;
  uint8_t partyCount() const;
  uint8_t hatchedCount() const;
  bool offerPartyEgg();
  bool addCaught(int16_t spec, uint16_t lv, bool shiny, uint8_t ballType = BALL_POKE);
  int boxFree() const;
  uint16_t boxCount() const;
  bool depositActive();
  bool withdrawBox(uint16_t idx);
  void boxClear();
  void boxLoad();
  void boxSave();
  bool tryUseStone(uint8_t stone);
  void assignMoves();
  // Yellow level-up: moves learned on (fromLv, toLv]. Empty slots fill
  // themselves; a full set of 4 waits for replaceOfferedMove / skipOfferedMove.
  void offerLevelMoves(uint16_t fromLv, uint16_t toLv);
  bool movePrompt() const;
  uint8_t offeredMove() const;
  bool replaceOfferedMove(uint8_t slot);
  void skipOfferedMove();
  void applyTradeFlag();
  bool replaceSlot(uint8_t slot, const Mon &incoming);
  void compactParty();
  static uint16_t monLevel(const Mon &m);
  static uint16_t monAtk(const Mon &m);
  static uint16_t monDef(const Mon &m);
  static uint16_t monSpe(const Mon &m);
  static uint16_t monHp(const Mon &m);
  uint8_t eggCracks() const { return eggTaps; }
  bool eating() const { return timeLeft(eatUntil) > 0; }
  bool showHeart() const { return timeLeft(heartUntil) > 0; }
  bool evolving() const { return timeLeft(evolveUntil) > 0; }
  float evolveT() const {     // progreso de la animacion de evolucion 0..1
    return 1.0f - (float)timeLeft(evolveUntil) / (float)EVOLVE_ANIM_MS;
  }
  bool canEvolveNow() const;  // condiciones de evolucion cumplidas (lista)
  void evolve();              // dispara la transformacion (la llama un toque del usuario)
  bool canFarewellNow() const;  // siempre false: no hay muerte por vejez
  bool canRunawayNow() const;   // abandono total 1h: lista para escaparse (boton triste)
  // el usuario decide en un dialogo; "mantener" pospone y re-ofrece luego
  bool wantEvolveButton() const { return canEvolveNow() && level() > evoDeclinedLv; }
  bool wantFarewellButton() const { return canFarewellNow(); }
  void declineEvolve() { evoDeclinedLv = level(); }              // re-ofrece al subir de nivel
  void declineFarewell() { farDeclinedAge = ageMinutes + 1440; } // re-ofrece dentro de 1 dia
  // primera partida: el jugador elige inicial (Bulbasaur/Charmander/Squirtle)
  bool awaitingStarter() const { return starterPick; }
  void chooseStarter(int16_t dex) { eggTarget = dex; starterPick = false; save(); }
  void factoryReset();  // NVS y el archivo de la caja. No toca la microSD.
  void dbgRunawayReady() { fullness = joy = energy = hygiene = 0; neglectTicks = RUNAWAY_TICKS; }  // test
  // uint16_t, no uint8_t: la curva cubica llega a Nv.256 sin problema y se
  // topa en 999 en vez de desbordar.
  uint16_t level() const;
  uint32_t xpIntoLevel() const;      // EXP ya ganada dentro del nivel actual
  uint32_t xpSpanThisLevel() const;  // EXP que cuesta este nivel (hasta el siguiente)
  uint32_t xpToNextLevel() const;    // EXP que falta para el siguiente
  uint8_t careXpPerMinute() const;   // EXP/min segun lo bien cuidado que esta
  void addXp(uint32_t amt, bool playSfx);
  uint16_t activeMaxHp();              // maks-HP for aktiv mon (synker party[active] forst)
  void carryHpGain(uint16_t oldMax);  // legg maks-HP-okningen til naavaerende HP
  bool isRegistered(int16_t dex) const {
    return dex >= 1 && dex <= DEX_COUNT && (dexReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  bool isShinyRegistered(int16_t dex) const {
    return dex >= 1 && dex <= DEX_COUNT && (dexShinyReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  uint16_t registeredCount() const;
  bool lineHasUnregistered(int16_t base) const;
  uint8_t eggRarity() const;       // rareza del huevo actual (sin revelar especie)
  int16_t pickEggSpecies();        // publica para poder simular tiradas (EGGS)
  uint16_t hatchWeight(int16_t dex) const;  // peso del sorteo (0 = no sale)
  uint8_t lowestStat() const { return min(min(fullness, joy), min(energy, hygiene)); }
  uint8_t contentPct() const { return (uint8_t)(((uint16_t)fullness + joy + energy + hygiene) / 4); }
  static uint32_t hourlyXpFor(uint8_t content);  // EXP for en time med dette snittet
  PetMood mood() const;
  // progreso de la ceremonia de despedida/escapada, 0..1 (para animarla)
  float ceremonyT() const {
    if (ceremony == CER_NONE) return 0.0f;
    return 1.0f - (float)timeLeft(ceremonyUntil) / (float)CEREMONY_MS;
  }

  // racha / vinculo / medallas / nombre
  void rename(const char *name);
  bool hasMedal(uint16_t m) const { return medals & m; }
  bool showMedal() const { return timeLeft(medalUntil) > 0; }
  bool showMilestone() const { return timeLeft(milestoneUntil) > 0; }
  int careBonus() const;  // mejora del huevo por racha + vinculo

  // guardado periodico diferido: tick() marca pendiente y el loop lo vuelca
  // cuando la pantalla esta atenuada/apagada (la escritura a flash congela
  // ~1s ambos cores: asi no se ve ni corta el tactil)
  bool savePending() const { return pendingSave; }
  // ultima hora real persistida; sirve para resembrar un RTC que perdio la hora
  uint32_t savedEpoch() { return prefs.getUInt("seen", 0); }
  void flushSave();
  void checkNeedAlert();     // kalles hvert live minutt (update); piper ved kritisk behov
  uint16_t needAlerts = 0;   // antall varsler spilt (kun RAM, for test/serial)

private:
  Preferences prefs;
  uint32_t contentSum = 0;  // sum av contentPct() hvert minutt i inneværende time (kun RAM)
  uint8_t contentMins = 0;
  void accrueHourXp();      // kalles hvert spillminutt; gir EXP ved hel time
  bool needAlertOn = false; // et behov er kritisk og varselet har lydt (kun RAM)
  uint8_t needAlertMins = 0;
  uint32_t lastTick = 0;
  uint32_t eatUntil = 0;
  uint32_t heartUntil = 0;
  uint32_t evolveUntil = 0;
  int16_t eggTarget = 1;       // dex oculto que saldra del huevo
  bool eggShiny = false;       // sorpresa sorteada al crear el huevo
  uint8_t eggTaps = 0;
  uint8_t mistakeCooldown = 0;
  uint8_t ticksSinceSave = 0;
  bool pendingSave = false;     // guardado periodico pendiente de volcar
  uint16_t evoDeclinedLv = 0;   // "mantener forma": no ofrecer evolucion hasta subir de nivel
  uint32_t farDeclinedAge = 0;  // "quedaros juntos": no ofrecer despedida hasta esta edad
  bool starterPick = false;     // primera partida: esperando que el jugador elija inicial
  uint8_t moveQ[12] = { 0 };
  uint8_t moveQn = 0;
  void drainMoveQueue();
  uint8_t neglectTicks = 0;
  uint16_t goodTicks = 0;  // racha bien cuidado: forja la DEF
  uint32_t ceremonyUntil = 0;
  uint8_t bondToday = 0;       // tope diario de subida de vinculo
  uint32_t medalUntil = 0;     // celebracion de medalla en pantalla
  uint32_t milestoneUntil = 0; // celebracion de hito de racha
  uint32_t shushUntil = 0;     // "Shh..." når man stryker en sovende Pokémon
  uint32_t attentionUntil = 0; // EV_ATTENTION: vil ha kos til hit
  uint32_t lastPetMs = 0;      // nedkjøling for vennskap fra stryking
  uint8_t friendToday = 0;     // daglig tak på vennskapsøkning
  uint32_t friendDay = 0;
  uint32_t nextEventAge = 0;   // ageMinutes for neste tilfeldige hendelse
  uint32_t nightSnoozeAge = 0; // vekket manuelt om natta: ikke legg deg igjen før denne alderen
  bool nightSnoozed = false;
  void sleepMinute(bool night);  // felles søvn-forfall (live og offline)
  void dayRollFriend();
  uint32_t today() const;
  void registerCare();   // primer cuidado del dia: racha + vinculo
  void addBond(uint8_t amt);
  void checkMedals();
  void tick();
  void hatch();
  void registerSpecies(int16_t dex);
  void spawnShedinja(uint16_t lv);
  void save();
  void load();
  static uint8_t clamp100(int v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
};

// EXP acumulada para estar en el nivel `lv`. Nv.1 = 0. `growth` es el byte de
// Yellow (GrowthRateTable): el termino cubico se divide en enteros, como
// CalcExperience. Medium Slow incluye el -140.
// 0 med fast n^3, 3 med slow, 4 fast 4/5 n^3, 5 slow 5/4 n^3.
// 1 y 2 estan en la ROM y no los usa ninguna especie de gen 1.
static inline uint32_t xpToReachLevel(uint16_t lv, uint8_t growth) {
  if (lv <= 1) return 0;
  if (lv > 999) lv = 999;
  uint64_t n = lv;
  uint64_t n2 = n * n;
  uint64_t n3 = n2 * n;
  int64_t xp;
  switch (growth) {
    case 4: xp = (int64_t)((n3 * 4) / 5); break;
    case 5: xp = (int64_t)((n3 * 5) / 4); break;
    case 3: xp = (int64_t)((n3 * 6) / 5) - (int64_t)(15 * n2) + (int64_t)(100 * n) - 140; break;
    case 1: xp = (int64_t)((n3 * 3) / 4) + (int64_t)(10 * n2) - 30; break;
    case 2: xp = (int64_t)((n3 * 3) / 4) + (int64_t)(20 * n2) - 70; break;
    default: xp = (int64_t)n3; break;
  }
  if (xp < 0) return 0;
  return (uint32_t)xp;
}

// Balance-poeng: 1 poeng per 500 ms indikatoren er innenfor gronn sone, uansett
// om den star stille eller er i bevegelse. Tid utenfor telles ikke (og nullstilles ikke).
#define BALANCE_TICK_MS 500
#define BALANCE_MAX_SCORE 40
struct BalanceClock {
  uint32_t lastMs;
  uint32_t greenMs;
  bool started;
};
static inline void balanceClockReset(BalanceClock &c) { c.lastMs = 0; c.greenMs = 0; c.started = false; }
static inline void balanceClockTick(BalanceClock &c, uint32_t now, bool inside, uint8_t &score) {
  if (!c.started) { c.started = true; c.lastMs = now; return; }
  uint32_t dt = now - c.lastMs;
  c.lastMs = now;
  if (dt > 250) dt = 250;  // langt hakk (heng) skal ikke gi gratis poeng
  if (!inside) return;
  c.greenMs += dt;
  while (c.greenMs >= BALANCE_TICK_MS) {
    c.greenMs -= BALANCE_TICK_MS;
    if (score < BALANCE_MAX_SCORE) score++;
  }
}

#define BALANCE_DAILY_CAP 10
