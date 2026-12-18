#pragma once
#include <stdint.h>
#include "i18n.h"  // gLang

// GENERADO para Gen 1-3 (386 especies, reglas Gen 3) - no editar a mano

#define DEX_COUNT 386
#define DEX_KANTO_MAX 151
#define DEX_JOHTO_MAX 251
#define DEX_HOENN_MAX 386
#define DEX_EEVEE 133  // ramas: 134/135/136 (piedra) y 196/197 (amistad en Johto)

// rareza: 0 = solo por evolucion, 1 = comun, 2 = raro, 3 = legendario
enum : uint8_t { R_EVO = 0, R_COMUN, R_RARO, R_LEGENDARIO };

enum : uint8_t { EVO_NONE = 0, EVO_LEVEL = 1, EVO_STONE = 2, EVO_TRADE = 3, EVO_FRIEND = 4 };
enum : uint8_t { STONE_NONE = 0, STONE_MOON = 1, STONE_FIRE = 2,
                 STONE_WATER = 3, STONE_THUNDER = 4, STONE_LEAF = 5,
                 STONE_SUN = 6 };

struct DexEntry {
  const char *name;
  uint16_t evolvesTo;   // numero de dex (1-386), 0 = forma final
  uint8_t evolveLevel;  // 0 si piedra, intercambio o amistad
  uint8_t evoMethod;    // EVO_NONE / LEVEL / STONE / TRADE / FRIEND
  uint8_t evoStone;     // STONE_* si metodo piedra
  uint8_t rarity;       // sale de huevo si > 0
  uint16_t accent;      // color RGB565 del tipo para la UI
  uint8_t bHp, bAtk, bDef, bSpa, bSpd, bSpe;  // Gen 3 base stats
  uint8_t catchRate;    // Gen 3 capture_rate (3-255)
  uint8_t biome;        // 0 pradera 1 playa 2 bosque 3 volcan 4 montana 5 nieve
  uint8_t type;         // tipo 1 (0-16, ver TYPE_*)
  uint8_t type2;        // tipo 2 o 255 = ninguno
  uint8_t growth;       // 0 med fast, 3 med slow, 4 fast, 5 slow
};

static const DexEntry DEX_TBL[DEX_COUNT + 1] = {
  { "?", 0, 0, EVO_NONE, 0, 0, 0x2946, 50, 50, 50, 50, 50, 50, 255, 0, 0, 255, 0 },  // 0
  { "BULBASAUR", 2, 16, EVO_LEVEL, 0, R_COMUN, 0x3C49, 45, 49, 49, 65, 65, 45, 45, 2, 3, 7, 3 },  // 1 planta
  { "IVYSAUR", 3, 32, EVO_LEVEL, 0, R_EVO, 0x3C49, 60, 62, 63, 80, 80, 60, 45, 2, 3, 7, 3 },  // 2 planta
  { "VENUSAUR", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 80, 82, 83, 100, 100, 80, 45, 2, 3, 7, 3 },  // 3 planta
  { "CHARMANDER", 5, 16, EVO_LEVEL, 0, R_COMUN, 0xEA87, 39, 52, 43, 60, 50, 65, 45, 3, 1, 255, 3 },  // 4 fuego
  { "CHARMELEON", 6, 36, EVO_LEVEL, 0, R_EVO, 0xEA87, 58, 64, 58, 80, 65, 80, 45, 3, 1, 255, 3 },  // 5 fuego
  { "CHARIZARD", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 78, 84, 78, 109, 85, 100, 45, 3, 1, 14, 3 },  // 6 fuego
  { "SQUIRTLE", 8, 16, EVO_LEVEL, 0, R_COMUN, 0x4C98, 44, 48, 65, 50, 64, 43, 45, 1, 2, 255, 3 },  // 7 agua
  { "WARTORTLE", 9, 36, EVO_LEVEL, 0, R_EVO, 0x4C98, 59, 63, 80, 65, 80, 58, 45, 1, 2, 255, 3 },  // 8 agua
  { "BLASTOISE", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 79, 83, 100, 85, 105, 78, 45, 1, 2, 255, 3 },  // 9 agua
  { "CATERPIE", 11, 7, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 45, 30, 35, 20, 20, 45, 255, 2, 10, 255, 0 },  // 10 bicho
  { "METAPOD", 12, 10, EVO_LEVEL, 0, R_EVO, 0x7CC4, 50, 20, 55, 25, 25, 30, 120, 2, 10, 255, 0 },  // 11 bicho
  { "BUTTERFREE", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 60, 45, 50, 80, 80, 70, 45, 2, 10, 14, 0 },  // 12 bicho
  { "WEEDLE", 14, 7, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 40, 35, 30, 20, 20, 50, 255, 2, 10, 7, 0 },  // 13 bicho
  { "KAKUNA", 15, 10, EVO_LEVEL, 0, R_EVO, 0x7CC4, 45, 25, 50, 25, 25, 35, 120, 2, 10, 7, 0 },  // 14 bicho
  { "BEEDRILL", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 65, 80, 40, 45, 80, 75, 45, 2, 10, 7, 0 },  // 15 bicho
  { "PIDGEY", 17, 18, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 40, 45, 40, 35, 35, 56, 255, 0, 0, 14, 3 },  // 16 normal
  { "PIDGEOTTO", 18, 36, EVO_LEVEL, 0, R_EVO, 0x8C4D, 63, 60, 55, 50, 50, 71, 120, 0, 0, 14, 3 },  // 17 normal
  { "PIDGEOT", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 83, 80, 75, 70, 70, 91, 45, 0, 0, 14, 3 },  // 18 normal
  { "RATTATA", 20, 20, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 30, 56, 35, 25, 35, 72, 255, 0, 0, 255, 0 },  // 19 normal
  { "RATICATE", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 55, 81, 60, 50, 70, 97, 127, 0, 0, 255, 0 },  // 20 normal
  { "SPEAROW", 22, 20, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 40, 60, 30, 31, 31, 70, 255, 0, 0, 14, 0 },  // 21 normal
  { "FEAROW", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 65, 90, 65, 61, 61, 100, 90, 0, 0, 14, 0 },  // 22 normal
  { "EKANS", 24, 22, EVO_LEVEL, 0, R_COMUN, 0x8A73, 35, 60, 44, 40, 54, 55, 255, 2, 7, 255, 0 },  // 23 veneno
  { "ARBOK", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 60, 95, 69, 65, 79, 80, 90, 2, 7, 255, 0 },  // 24 veneno
  { "PIKACHU", 26, 0, EVO_STONE, 4, R_RARO, 0xBCA1, 35, 55, 30, 50, 40, 90, 190, 0, 4, 255, 0 },  // 25 electrico
  { "RAICHU", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 60, 90, 55, 90, 80, 100, 75, 0, 4, 255, 0 },  // 26 electrico
  { "SANDSHREW", 28, 22, EVO_LEVEL, 0, R_COMUN, 0xB447, 50, 75, 85, 20, 30, 40, 255, 4, 8, 255, 0 },  // 27 tierra
  { "SANDSLASH", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 75, 100, 110, 45, 55, 65, 90, 4, 8, 255, 0 },  // 28 tierra
  { "NIDORAN H", 30, 16, EVO_LEVEL, 0, R_COMUN, 0x8A73, 55, 47, 52, 40, 40, 41, 235, 2, 7, 255, 3 },  // 29 veneno
  { "NIDORINA", 31, 0, EVO_STONE, 1, R_EVO, 0x8A73, 70, 62, 67, 55, 55, 56, 120, 2, 7, 255, 3 },  // 30 veneno
  { "NIDOQUEEN", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 90, 82, 87, 75, 85, 76, 45, 2, 7, 8, 3 },  // 31 veneno
  { "NIDORAN M", 33, 16, EVO_LEVEL, 0, R_COMUN, 0x8A73, 46, 57, 40, 40, 40, 50, 235, 2, 7, 255, 3 },  // 32 veneno
  { "NIDORINO", 34, 0, EVO_STONE, 1, R_EVO, 0x8A73, 61, 72, 57, 55, 55, 65, 120, 2, 7, 255, 3 },  // 33 veneno
  { "NIDOKING", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 81, 92, 77, 85, 75, 85, 45, 2, 7, 8, 3 },  // 34 veneno
  { "CLEFAIRY", 36, 0, EVO_STONE, 1, R_EVO, 0x8C4D, 70, 45, 48, 60, 65, 35, 150, 0, 0, 255, 4 },  // 35 normal
  { "CLEFABLE", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 95, 70, 73, 85, 90, 60, 25, 0, 0, 255, 4 },  // 36 normal
  { "VULPIX", 38, 0, EVO_STONE, 2, R_COMUN, 0xEA87, 38, 41, 40, 50, 65, 65, 190, 3, 1, 255, 0 },  // 37 fuego
  { "NINETALES", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 73, 76, 75, 81, 100, 100, 75, 3, 1, 255, 0 },  // 38 fuego
  { "JIGGLYPUFF", 40, 0, EVO_STONE, 1, R_EVO, 0x8C4D, 115, 45, 20, 45, 25, 20, 170, 0, 0, 255, 4 },  // 39 normal
  { "WIGGLYTUFF", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 140, 70, 45, 75, 50, 45, 50, 0, 0, 255, 4 },  // 40 normal
  { "ZUBAT", 42, 22, EVO_LEVEL, 0, R_COMUN, 0x8A73, 40, 45, 35, 30, 40, 55, 255, 2, 7, 14, 0 },  // 41 veneno
  { "GOLBAT", 169, 0, EVO_FRIEND, 0, R_EVO, 0x8A73, 75, 80, 70, 65, 75, 90, 90, 2, 7, 14, 0 },  // 42 veneno
  { "ODDISH", 44, 21, EVO_LEVEL, 0, R_COMUN, 0x3C49, 45, 50, 55, 75, 65, 30, 255, 2, 3, 7, 3 },  // 43 planta
  { "GLOOM", 45, 0, EVO_STONE, 5, R_EVO, 0x3C49, 60, 65, 70, 85, 75, 40, 120, 2, 3, 7, 3 },  // 44 planta
  { "VILEPLUME", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 75, 80, 85, 100, 90, 50, 45, 2, 3, 7, 3 },  // 45 planta
  { "PARAS", 47, 24, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 35, 70, 55, 45, 55, 25, 190, 2, 10, 3, 0 },  // 46 bicho
  { "PARASECT", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 60, 95, 80, 60, 80, 30, 75, 2, 10, 3, 0 },  // 47 bicho
  { "VENONAT", 49, 31, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 60, 55, 50, 40, 55, 45, 190, 2, 10, 7, 0 },  // 48 bicho
  { "VENOMOTH", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 70, 65, 60, 90, 75, 90, 75, 2, 10, 7, 0 },  // 49 bicho
  { "DIGLETT", 51, 26, EVO_LEVEL, 0, R_COMUN, 0xB447, 10, 55, 25, 35, 45, 95, 255, 4, 8, 255, 0 },  // 50 tierra
  { "DUGTRIO", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 35, 100, 50, 50, 70, 120, 50, 4, 8, 255, 0 },  // 51 tierra
  { "MEOWTH", 53, 28, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 40, 45, 35, 40, 40, 90, 255, 0, 0, 255, 0 },  // 52 normal
  { "PERSIAN", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 65, 70, 60, 65, 65, 115, 90, 0, 0, 255, 0 },  // 53 normal
  { "PSYDUCK", 55, 33, EVO_LEVEL, 0, R_COMUN, 0x4C98, 50, 52, 48, 65, 50, 55, 190, 1, 2, 255, 0 },  // 54 agua
  { "GOLDUCK", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 80, 82, 78, 95, 80, 85, 75, 1, 2, 255, 0 },  // 55 agua
  { "MANKEY", 57, 28, EVO_LEVEL, 0, R_COMUN, 0xA2A5, 40, 80, 35, 35, 45, 70, 190, 4, 6, 255, 0 },  // 56 lucha
  { "PRIMEAPE", 0, 0, EVO_NONE, 0, R_EVO, 0xA2A5, 65, 105, 60, 60, 70, 95, 75, 4, 6, 255, 0 },  // 57 lucha
  { "GROWLITHE", 59, 0, EVO_STONE, 2, R_RARO, 0xEA87, 55, 70, 45, 70, 50, 60, 190, 3, 1, 255, 5 },  // 58 fuego
  { "ARCANINE", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 90, 110, 80, 100, 80, 95, 75, 3, 1, 255, 5 },  // 59 fuego
  { "POLIWAG", 61, 25, EVO_LEVEL, 0, R_COMUN, 0x4C98, 40, 50, 40, 40, 40, 90, 255, 1, 2, 255, 3 },  // 60 agua
  { "POLIWHIRL", 62, 0, EVO_STONE, 3, R_EVO, 0x4C98, 65, 65, 65, 50, 50, 90, 120, 1, 2, 255, 3 },  // 61 agua
  { "POLIWRATH", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 90, 85, 95, 70, 90, 70, 45, 1, 2, 6, 3 },  // 62 agua
  { "ABRA", 64, 16, EVO_LEVEL, 0, R_COMUN, 0xD28F, 25, 20, 15, 105, 55, 90, 200, 0, 9, 255, 3 },  // 63 psiquico
  { "KADABRA", 65, 0, EVO_TRADE, 0, R_EVO, 0xD28F, 40, 35, 30, 120, 70, 105, 100, 0, 9, 255, 3 },  // 64 psiquico
  { "ALAKAZAM", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 55, 50, 45, 135, 85, 120, 50, 0, 9, 255, 3 },  // 65 psiquico
  { "MACHOP", 67, 28, EVO_LEVEL, 0, R_COMUN, 0xA2A5, 70, 80, 50, 35, 35, 35, 180, 4, 6, 255, 3 },  // 66 lucha
  { "MACHOKE", 68, 0, EVO_TRADE, 0, R_EVO, 0xA2A5, 80, 100, 70, 50, 60, 45, 90, 4, 6, 255, 3 },  // 67 lucha
  { "MACHAMP", 0, 0, EVO_NONE, 0, R_EVO, 0xA2A5, 90, 130, 80, 65, 85, 55, 45, 4, 6, 255, 3 },  // 68 lucha
  { "BELLSPROUT", 70, 21, EVO_LEVEL, 0, R_COMUN, 0x3C49, 50, 75, 35, 70, 30, 40, 255, 2, 3, 7, 3 },  // 69 planta
  { "WEEPINBELL", 71, 0, EVO_STONE, 5, R_EVO, 0x3C49, 65, 90, 50, 85, 45, 55, 120, 2, 3, 7, 3 },  // 70 planta
  { "VICTREEBEL", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 80, 105, 65, 100, 60, 70, 45, 2, 3, 7, 3 },  // 71 planta
  { "TENTACOOL", 73, 30, EVO_LEVEL, 0, R_COMUN, 0x4C98, 40, 40, 35, 50, 100, 70, 190, 1, 2, 7, 5 },  // 72 agua
  { "TENTACRUEL", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 80, 70, 65, 80, 120, 100, 60, 1, 2, 7, 5 },  // 73 agua
  { "GEODUDE", 75, 25, EVO_LEVEL, 0, R_COMUN, 0x9407, 40, 80, 100, 30, 30, 20, 255, 4, 11, 8, 3 },  // 74 roca
  { "GRAVELER", 76, 0, EVO_TRADE, 0, R_EVO, 0x9407, 55, 95, 115, 45, 45, 35, 120, 4, 11, 8, 3 },  // 75 roca
  { "GOLEM", 0, 0, EVO_NONE, 0, R_EVO, 0x9407, 80, 110, 130, 55, 65, 45, 45, 4, 11, 8, 3 },  // 76 roca
  { "PONYTA", 78, 40, EVO_LEVEL, 0, R_RARO, 0xEA87, 50, 85, 55, 65, 65, 90, 190, 3, 1, 255, 0 },  // 77 fuego
  { "RAPIDASH", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 65, 100, 70, 80, 80, 105, 60, 3, 1, 255, 0 },  // 78 fuego
  { "SLOWPOKE", 80, 37, EVO_LEVEL, 0, R_COMUN, 0x4C98, 90, 65, 65, 40, 40, 15, 190, 1, 2, 9, 0 },  // 79 agua
  { "SLOWBRO", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 95, 75, 110, 100, 80, 30, 75, 1, 2, 9, 0 },  // 80 agua
  { "MAGNEMITE", 82, 30, EVO_LEVEL, 0, R_COMUN, 0xBCA1, 25, 35, 70, 95, 55, 45, 190, 0, 4, 15, 0 },  // 81 electrico
  { "MAGNETON", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 50, 60, 95, 120, 70, 70, 60, 0, 4, 15, 0 },  // 82 electrico
  { "FARFETCHD", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 52, 90, 55, 58, 62, 60, 45, 0, 0, 14, 0 },  // 83 normal
  { "DODUO", 85, 31, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 35, 85, 45, 35, 35, 75, 190, 0, 0, 14, 0 },  // 84 normal
  { "DODRIO", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 60, 110, 70, 60, 60, 110, 45, 0, 0, 14, 0 },  // 85 normal
  { "SEEL", 87, 34, EVO_LEVEL, 0, R_COMUN, 0x4C98, 65, 45, 55, 45, 70, 45, 190, 1, 2, 255, 0 },  // 86 agua
  { "DEWGONG", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 90, 70, 80, 70, 95, 70, 75, 1, 2, 5, 0 },  // 87 agua
  { "GRIMER", 89, 38, EVO_LEVEL, 0, R_RARO, 0x8A73, 80, 80, 50, 40, 50, 25, 190, 2, 7, 255, 0 },  // 88 veneno
  { "MUK", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 105, 105, 75, 65, 100, 50, 75, 2, 7, 255, 0 },  // 89 veneno
  { "SHELLDER", 91, 0, EVO_STONE, 3, R_COMUN, 0x4C98, 30, 65, 100, 45, 25, 40, 190, 1, 2, 255, 5 },  // 90 agua
  { "CLOYSTER", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 50, 95, 180, 85, 45, 70, 60, 1, 2, 5, 5 },  // 91 agua
  { "GASTLY", 93, 25, EVO_LEVEL, 0, R_COMUN, 0x6AD3, 30, 35, 30, 100, 35, 80, 190, 2, 12, 7, 3 },  // 92 fantasma
  { "HAUNTER", 94, 0, EVO_TRADE, 0, R_EVO, 0x6AD3, 45, 50, 45, 115, 55, 95, 90, 2, 12, 7, 3 },  // 93 fantasma
  { "GENGAR", 0, 0, EVO_NONE, 0, R_EVO, 0x6AD3, 60, 65, 60, 130, 75, 110, 45, 2, 12, 7, 3 },  // 94 fantasma
  { "ONIX", 208, 0, EVO_TRADE, 0, R_RARO, 0x9407, 35, 45, 160, 30, 45, 70, 45, 4, 11, 8, 0 },  // 95 roca
  { "DROWZEE", 97, 26, EVO_LEVEL, 0, R_COMUN, 0xD28F, 60, 48, 45, 43, 90, 42, 190, 0, 9, 255, 0 },  // 96 psiquico
  { "HYPNO", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 85, 73, 70, 73, 115, 67, 75, 0, 9, 255, 0 },  // 97 psiquico
  { "KRABBY", 99, 28, EVO_LEVEL, 0, R_COMUN, 0x4C98, 30, 105, 90, 25, 25, 50, 225, 1, 2, 255, 0 },  // 98 agua
  { "KINGLER", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 55, 130, 115, 50, 50, 75, 60, 1, 2, 255, 0 },  // 99 agua
  { "VOLTORB", 101, 30, EVO_LEVEL, 0, R_COMUN, 0xBCA1, 40, 30, 50, 55, 55, 100, 190, 0, 4, 255, 0 },  // 100 electrico
  { "ELECTRODE", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 60, 50, 70, 80, 80, 150, 60, 0, 4, 255, 0 },  // 101 electrico
  { "EXEGGCUTE", 103, 0, EVO_STONE, 5, R_COMUN, 0x3C49, 60, 40, 80, 60, 45, 40, 90, 2, 3, 9, 5 },  // 102 planta
  { "EXEGGUTOR", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 95, 95, 85, 125, 75, 55, 45, 2, 3, 9, 5 },  // 103 planta
  { "CUBONE", 105, 28, EVO_LEVEL, 0, R_COMUN, 0xB447, 50, 50, 95, 40, 50, 35, 190, 4, 8, 255, 0 },  // 104 tierra
  { "MAROWAK", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 60, 80, 110, 50, 80, 45, 75, 4, 8, 255, 0 },  // 105 tierra
  { "HITMONLEE", 0, 0, EVO_NONE, 0, R_RARO, 0xA2A5, 50, 120, 53, 35, 110, 87, 45, 4, 6, 255, 0 },  // 106 lucha
  { "HITMONCHAN", 0, 0, EVO_NONE, 0, R_RARO, 0xA2A5, 50, 105, 79, 35, 110, 76, 45, 4, 6, 255, 0 },  // 107 lucha
  { "LICKITUNG", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 90, 55, 75, 60, 75, 30, 45, 0, 0, 255, 0 },  // 108 normal
  { "KOFFING", 110, 35, EVO_LEVEL, 0, R_COMUN, 0x8A73, 40, 65, 95, 60, 45, 35, 190, 2, 7, 255, 0 },  // 109 veneno
  { "WEEZING", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 65, 90, 120, 85, 70, 60, 60, 2, 7, 255, 0 },  // 110 veneno
  { "RHYHORN", 112, 42, EVO_LEVEL, 0, R_RARO, 0xB447, 80, 85, 95, 30, 30, 25, 120, 4, 8, 11, 5 },  // 111 tierra
  { "RHYDON", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 105, 130, 120, 45, 45, 40, 60, 4, 8, 11, 5 },  // 112 tierra
  { "CHANSEY", 242, 0, EVO_FRIEND, 0, R_RARO, 0x8C4D, 250, 5, 5, 35, 105, 50, 30, 0, 0, 255, 4 },  // 113 normal
  { "TANGELA", 0, 0, EVO_NONE, 0, R_RARO, 0x3C49, 65, 55, 115, 100, 40, 60, 45, 2, 3, 255, 0 },  // 114 planta
  { "KANGASKHAN", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 105, 95, 80, 40, 80, 90, 45, 0, 0, 255, 0 },  // 115 normal
  { "HORSEA", 117, 32, EVO_LEVEL, 0, R_COMUN, 0x4C98, 30, 40, 70, 70, 25, 60, 225, 1, 2, 255, 0 },  // 116 agua
  { "SEADRA", 230, 0, EVO_TRADE, 0, R_EVO, 0x4C98, 55, 65, 95, 95, 45, 85, 75, 1, 2, 255, 0 },  // 117 agua
  { "GOLDEEN", 119, 33, EVO_LEVEL, 0, R_COMUN, 0x4C98, 45, 67, 60, 35, 50, 63, 225, 1, 2, 255, 0 },  // 118 agua
  { "SEAKING", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 80, 92, 65, 65, 80, 68, 60, 1, 2, 255, 0 },  // 119 agua
  { "STARYU", 121, 0, EVO_STONE, 3, R_COMUN, 0x4C98, 30, 45, 55, 70, 55, 85, 225, 1, 2, 255, 5 },  // 120 agua
  { "STARMIE", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 60, 75, 85, 100, 85, 115, 60, 1, 2, 9, 5 },  // 121 agua
  { "MR. MIME", 0, 0, EVO_NONE, 0, R_RARO, 0xD28F, 40, 45, 65, 100, 120, 90, 45, 0, 9, 255, 0 },  // 122 psiquico
  { "SCYTHER", 212, 0, EVO_TRADE, 0, R_RARO, 0x7CC4, 70, 110, 80, 55, 80, 105, 45, 2, 10, 14, 0 },  // 123 bicho
  { "JYNX", 0, 0, EVO_NONE, 0, R_EVO, 0x4DB8, 65, 50, 35, 115, 95, 95, 45, 5, 5, 9, 0 },  // 124 hielo
  { "ELECTABUZZ", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 65, 83, 57, 95, 85, 105, 45, 0, 4, 255, 0 },  // 125 electrico
  { "MAGMAR", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 65, 95, 57, 100, 85, 93, 45, 3, 1, 255, 0 },  // 126 fuego
  { "PINSIR", 0, 0, EVO_NONE, 0, R_RARO, 0x7CC4, 65, 125, 100, 55, 70, 85, 45, 2, 10, 255, 5 },  // 127 bicho
  { "TAUROS", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 75, 100, 95, 40, 70, 110, 45, 0, 0, 255, 5 },  // 128 normal
  { "MAGIKARP", 130, 20, EVO_LEVEL, 0, R_COMUN, 0x4C98, 20, 10, 55, 15, 20, 80, 255, 1, 2, 255, 5 },  // 129 agua
  { "GYARADOS", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 95, 125, 79, 60, 100, 81, 45, 1, 2, 14, 5 },  // 130 agua
  { "LAPRAS", 0, 0, EVO_NONE, 0, R_RARO, 0x4C98, 130, 85, 80, 85, 95, 60, 45, 1, 2, 5, 5 },  // 131 agua
  { "DITTO", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 48, 48, 48, 48, 48, 48, 35, 0, 0, 255, 0 },  // 132 normal
  { "EEVEE", 134, 0, EVO_STONE, 0, R_COMUN, 0x8C4D, 55, 55, 50, 45, 65, 55, 45, 0, 0, 255, 0 },  // 133 normal
  { "VAPOREON", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 130, 65, 60, 110, 95, 65, 45, 1, 2, 255, 0 },  // 134 agua
  { "JOLTEON", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 65, 65, 60, 110, 95, 130, 45, 0, 4, 255, 0 },  // 135 electrico
  { "FLAREON", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 65, 130, 60, 95, 110, 65, 45, 3, 1, 255, 0 },  // 136 fuego
  { "PORYGON", 233, 0, EVO_TRADE, 0, R_RARO, 0x8C4D, 65, 60, 70, 85, 75, 40, 45, 0, 0, 255, 0 },  // 137 normal
  { "OMANYTE", 139, 40, EVO_LEVEL, 0, R_RARO, 0x9407, 35, 40, 100, 90, 55, 35, 45, 1, 11, 2, 0 },  // 138 roca
  { "OMASTAR", 0, 0, EVO_NONE, 0, R_EVO, 0x9407, 70, 60, 125, 115, 70, 55, 45, 1, 11, 2, 0 },  // 139 roca
  { "KABUTO", 141, 40, EVO_LEVEL, 0, R_RARO, 0x9407, 30, 80, 90, 55, 45, 55, 45, 1, 11, 2, 0 },  // 140 roca
  { "KABUTOPS", 0, 0, EVO_NONE, 0, R_EVO, 0x9407, 60, 115, 105, 65, 70, 80, 45, 1, 11, 2, 0 },  // 141 roca
  { "AERODACTYL", 0, 0, EVO_NONE, 0, R_RARO, 0x9407, 80, 105, 65, 60, 75, 130, 45, 4, 11, 14, 5 },  // 142 roca
  { "SNORLAX", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 160, 110, 65, 65, 110, 30, 25, 0, 0, 255, 5 },  // 143 normal
  { "ARTICUNO", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x4DB8, 90, 85, 100, 95, 125, 85, 3, 5, 5, 14, 5 },  // 144 hielo
  { "ZAPDOS", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xBCA1, 90, 90, 85, 125, 90, 100, 3, 0, 4, 14, 5 },  // 145 electrico
  { "MOLTRES", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xEA87, 90, 100, 90, 125, 85, 90, 3, 3, 1, 14, 5 },  // 146 fuego
  { "DRATINI", 148, 30, EVO_LEVEL, 0, R_RARO, 0x5A98, 41, 64, 45, 50, 50, 50, 45, 1, 13, 255, 5 },  // 147 dragon
  { "DRAGONAIR", 149, 55, EVO_LEVEL, 0, R_EVO, 0x5A98, 61, 84, 65, 70, 70, 70, 45, 1, 13, 255, 5 },  // 148 dragon
  { "DRAGONITE", 0, 0, EVO_NONE, 0, R_EVO, 0x5A98, 91, 134, 95, 100, 100, 80, 45, 1, 13, 14, 5 },  // 149 dragon
  { "MEWTWO", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xD28F, 106, 110, 90, 154, 90, 130, 3, 0, 9, 255, 5 },  // 150 psiquico
  { "MEW", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xD28F, 100, 100, 100, 100, 100, 100, 45, 0, 9, 255, 3 },  // 151 psiquico
  { "CHIKORITA", 153, 16, EVO_LEVEL, 0, R_RARO, 0x3C49, 45, 49, 65, 49, 65, 45, 45, 2, 3, 255, 3 },  // 152 planta
  { "BAYLEEF", 154, 32, EVO_LEVEL, 0, R_EVO, 0x3C49, 60, 62, 80, 63, 80, 60, 75, 2, 3, 255, 3 },  // 153 planta
  { "MEGANIUM", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 80, 82, 100, 83, 100, 80, 75, 2, 3, 255, 3 },  // 154 planta
  { "CYNDAQUIL", 156, 14, EVO_LEVEL, 0, R_RARO, 0xEA87, 39, 52, 43, 60, 50, 65, 45, 3, 1, 255, 3 },  // 155 fuego
  { "QUILAVA", 157, 36, EVO_LEVEL, 0, R_EVO, 0xEA87, 58, 64, 58, 80, 65, 80, 75, 3, 1, 255, 3 },  // 156 fuego
  { "TYPHLOSION", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 78, 84, 78, 109, 85, 100, 75, 3, 1, 255, 3 },  // 157 fuego
  { "TOTODILE", 159, 18, EVO_LEVEL, 0, R_RARO, 0x4C98, 50, 65, 64, 44, 48, 43, 45, 1, 2, 255, 3 },  // 158 agua
  { "CROCONAW", 160, 30, EVO_LEVEL, 0, R_EVO, 0x4C98, 65, 80, 80, 59, 63, 58, 75, 1, 2, 255, 3 },  // 159 agua
  { "FERALIGATR", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 85, 105, 100, 79, 83, 78, 75, 1, 2, 255, 3 },  // 160 agua
  { "SENTRET", 162, 15, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 35, 46, 34, 35, 45, 20, 190, 0, 0, 255, 0 },  // 161 normal
  { "FURRET", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 85, 76, 64, 45, 55, 90, 75, 0, 0, 255, 0 },  // 162 normal
  { "HOOTHOOT", 164, 20, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 60, 30, 30, 36, 56, 50, 190, 0, 0, 14, 0 },  // 163 normal
  { "NOCTOWL", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 100, 50, 50, 86, 96, 70, 75, 0, 0, 14, 0 },  // 164 normal
  { "LEDYBA", 166, 18, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 40, 20, 30, 40, 80, 55, 190, 2, 10, 14, 4 },  // 165 bicho
  { "LEDIAN", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 55, 35, 50, 55, 110, 85, 75, 2, 10, 14, 4 },  // 166 bicho
  { "SPINARAK", 168, 22, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 40, 60, 40, 40, 40, 30, 190, 2, 10, 7, 4 },  // 167 bicho
  { "ARIADOS", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 70, 90, 70, 60, 70, 40, 75, 2, 10, 7, 4 },  // 168 bicho
  { "CROBAT", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 85, 90, 80, 70, 80, 130, 75, 2, 7, 14, 0 },  // 169 veneno
  { "CHINCHOU", 171, 27, EVO_LEVEL, 0, R_COMUN, 0x4C98, 75, 38, 38, 56, 56, 67, 190, 1, 2, 4, 0 },  // 170 agua
  { "LANTURN", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 125, 58, 58, 76, 76, 67, 75, 1, 2, 4, 0 },  // 171 agua
  { "PICHU", 25, 0, EVO_FRIEND, 0, R_COMUN, 0xBCA1, 20, 40, 15, 35, 35, 60, 190, 0, 4, 255, 0 },  // 172 electrico
  { "CLEFFA", 35, 0, EVO_FRIEND, 0, R_COMUN, 0x8C4D, 50, 25, 28, 45, 55, 15, 190, 0, 0, 255, 4 },  // 173 normal
  { "IGGLYBUFF", 39, 0, EVO_FRIEND, 0, R_COMUN, 0x8C4D, 90, 30, 15, 40, 20, 15, 190, 0, 0, 255, 4 },  // 174 normal
  { "TOGEPI", 176, 0, EVO_FRIEND, 0, R_COMUN, 0x8C4D, 35, 20, 65, 40, 65, 20, 190, 0, 0, 255, 4 },  // 175 normal
  { "TOGETIC", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 55, 40, 85, 80, 105, 40, 75, 0, 0, 14, 4 },  // 176 normal
  { "NATU", 178, 25, EVO_LEVEL, 0, R_COMUN, 0xD28F, 40, 50, 45, 70, 45, 70, 190, 0, 9, 14, 0 },  // 177 psiquico
  { "XATU", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 65, 75, 70, 95, 70, 95, 75, 0, 9, 14, 0 },  // 178 psiquico
  { "MAREEP", 180, 15, EVO_LEVEL, 0, R_COMUN, 0xBCA1, 55, 40, 40, 65, 45, 35, 190, 0, 4, 255, 3 },  // 179 electrico
  { "FLAAFFY", 181, 30, EVO_LEVEL, 0, R_EVO, 0xBCA1, 70, 55, 55, 80, 60, 45, 75, 0, 4, 255, 3 },  // 180 electrico
  { "AMPHAROS", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 90, 75, 75, 115, 90, 55, 75, 0, 4, 255, 3 },  // 181 electrico
  { "BELLOSSOM", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 75, 80, 85, 90, 100, 50, 45, 2, 3, 255, 0 },  // 182 planta
  { "MARILL", 184, 18, EVO_LEVEL, 0, R_EVO, 0x4C98, 70, 20, 50, 20, 50, 40, 75, 1, 2, 255, 4 },  // 183 agua
  { "AZUMARILL", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 100, 50, 80, 50, 80, 50, 75, 1, 2, 255, 4 },  // 184 agua
  { "SUDOWOODO", 0, 0, EVO_NONE, 0, R_COMUN, 0x9407, 70, 100, 115, 30, 65, 30, 190, 4, 11, 255, 0 },  // 185 roca
  { "POLITOED", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 90, 75, 75, 90, 100, 70, 45, 1, 2, 255, 0 },  // 186 agua
  { "HOPPIP", 188, 18, EVO_LEVEL, 0, R_COMUN, 0x3C49, 35, 35, 40, 35, 55, 50, 190, 2, 3, 14, 3 },  // 187 planta
  { "SKIPLOOM", 189, 27, EVO_LEVEL, 0, R_EVO, 0x3C49, 55, 45, 50, 45, 65, 80, 75, 2, 3, 14, 3 },  // 188 planta
  { "JUMPLUFF", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 75, 55, 70, 55, 85, 110, 75, 2, 3, 14, 3 },  // 189 planta
  { "AIPOM", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 55, 70, 55, 40, 55, 85, 45, 0, 0, 255, 4 },  // 190 normal
  { "SUNKERN", 192, 0, EVO_STONE, 6, R_COMUN, 0x3C49, 30, 30, 30, 30, 30, 30, 190, 2, 3, 255, 3 },  // 191 planta
  { "SUNFLORA", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 75, 75, 55, 105, 85, 30, 75, 2, 3, 255, 3 },  // 192 planta
  { "YANMA", 0, 0, EVO_NONE, 0, R_COMUN, 0x7CC4, 65, 65, 45, 75, 45, 95, 190, 2, 10, 14, 0 },  // 193 bicho
  { "WOOPER", 195, 20, EVO_LEVEL, 0, R_COMUN, 0x4C98, 55, 45, 45, 25, 25, 15, 190, 1, 2, 8, 0 },  // 194 agua
  { "QUAGSIRE", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 95, 85, 85, 65, 65, 35, 75, 1, 2, 8, 0 },  // 195 agua
  { "ESPEON", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 65, 65, 60, 130, 95, 110, 45, 0, 9, 255, 0 },  // 196 psiquico
  { "UMBREON", 0, 0, EVO_NONE, 0, R_EVO, 0x5A47, 95, 65, 110, 60, 130, 65, 45, 2, 16, 255, 0 },  // 197 siniestro
  { "MURKROW", 0, 0, EVO_NONE, 0, R_RARO, 0x5A47, 60, 85, 42, 85, 42, 91, 45, 2, 16, 14, 0 },  // 198 siniestro
  { "SLOWKING", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 95, 75, 80, 100, 110, 30, 75, 1, 2, 9, 0 },  // 199 agua
  { "MISDREAVUS", 0, 0, EVO_NONE, 0, R_RARO, 0x6AD3, 60, 60, 60, 85, 85, 85, 45, 2, 12, 255, 4 },  // 200 fantasma
  { "UNOWN", 0, 0, EVO_NONE, 0, R_COMUN, 0xD28F, 48, 72, 48, 72, 48, 48, 190, 0, 9, 255, 0 },  // 201 psiquico
  { "WOBBUFFET", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 190, 33, 58, 33, 58, 33, 75, 0, 9, 255, 0 },  // 202 psiquico
  { "GIRAFARIG", 0, 0, EVO_NONE, 0, R_COMUN, 0x8C4D, 70, 80, 65, 90, 65, 85, 190, 0, 0, 9, 0 },  // 203 normal
  { "PINECO", 205, 31, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 50, 65, 90, 35, 35, 15, 190, 2, 10, 255, 5 },  // 204 bicho
  { "FORRETRESS", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 75, 90, 140, 60, 60, 40, 75, 2, 10, 15, 5 },  // 205 bicho
  { "DUNSPARCE", 0, 0, EVO_NONE, 0, R_COMUN, 0x8C4D, 100, 70, 70, 65, 65, 45, 190, 0, 0, 255, 0 },  // 206 normal
  { "GLIGAR", 0, 0, EVO_NONE, 0, R_COMUN, 0xB447, 65, 75, 105, 35, 65, 85, 190, 4, 8, 14, 0 },  // 207 tierra
  { "STEELIX", 0, 0, EVO_NONE, 0, R_EVO, 0x8C53, 75, 85, 200, 55, 65, 30, 75, 4, 15, 8, 0 },  // 208 acero
  { "SNUBBULL", 210, 23, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 60, 80, 50, 40, 40, 30, 190, 0, 0, 255, 4 },  // 209 normal
  { "GRANBULL", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 90, 120, 75, 60, 60, 45, 75, 0, 0, 255, 4 },  // 210 normal
  { "QWILFISH", 0, 0, EVO_NONE, 0, R_RARO, 0x4C98, 65, 95, 85, 55, 55, 85, 45, 1, 2, 7, 0 },  // 211 agua
  { "SCIZOR", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 70, 130, 100, 55, 80, 65, 75, 2, 10, 15, 0 },  // 212 bicho
  { "SHUCKLE", 0, 0, EVO_NONE, 0, R_COMUN, 0x7CC4, 20, 10, 230, 10, 230, 5, 190, 2, 10, 11, 0 },  // 213 bicho
  { "HERACROSS", 0, 0, EVO_NONE, 0, R_RARO, 0x7CC4, 80, 125, 75, 40, 95, 85, 45, 2, 10, 6, 5 },  // 214 bicho
  { "SNEASEL", 0, 0, EVO_NONE, 0, R_COMUN, 0x5A47, 55, 95, 55, 35, 75, 115, 190, 2, 16, 5, 0 },  // 215 siniestro
  { "TEDDIURSA", 217, 30, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 60, 80, 50, 50, 50, 40, 190, 0, 0, 255, 3 },  // 216 normal
  { "URSARING", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 90, 130, 75, 75, 75, 55, 75, 0, 0, 255, 3 },  // 217 normal
  { "SLUGMA", 219, 38, EVO_LEVEL, 0, R_COMUN, 0xEA87, 40, 40, 40, 70, 40, 20, 190, 3, 1, 255, 0 },  // 218 fuego
  { "MAGCARGO", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 60, 50, 120, 90, 80, 30, 75, 3, 1, 11, 0 },  // 219 fuego
  { "SWINUB", 221, 33, EVO_LEVEL, 0, R_COMUN, 0x4DB8, 50, 50, 40, 30, 30, 50, 190, 5, 5, 8, 5 },  // 220 hielo
  { "PILOSWINE", 0, 0, EVO_NONE, 0, R_EVO, 0x4DB8, 100, 100, 80, 60, 60, 50, 75, 5, 5, 8, 5 },  // 221 hielo
  { "CORSOLA", 0, 0, EVO_NONE, 0, R_COMUN, 0x4C98, 65, 55, 95, 65, 95, 35, 190, 1, 2, 11, 4 },  // 222 agua
  { "REMORAID", 224, 25, EVO_LEVEL, 0, R_COMUN, 0x4C98, 35, 65, 35, 65, 35, 65, 190, 1, 2, 255, 0 },  // 223 agua
  { "OCTILLERY", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 75, 105, 75, 105, 75, 45, 75, 1, 2, 255, 0 },  // 224 agua
  { "DELIBIRD", 0, 0, EVO_NONE, 0, R_RARO, 0x4DB8, 45, 55, 45, 65, 45, 75, 45, 5, 5, 14, 4 },  // 225 hielo
  { "MANTINE", 0, 0, EVO_NONE, 0, R_COMUN, 0x4C98, 85, 40, 70, 80, 140, 70, 190, 1, 2, 14, 5 },  // 226 agua
  { "SKARMORY", 0, 0, EVO_NONE, 0, R_RARO, 0x8C53, 65, 80, 140, 40, 70, 70, 45, 4, 15, 14, 5 },  // 227 acero
  { "HOUNDOUR", 229, 24, EVO_LEVEL, 0, R_COMUN, 0x5A47, 45, 60, 30, 80, 50, 65, 190, 2, 16, 1, 5 },  // 228 siniestro
  { "HOUNDOOM", 0, 0, EVO_NONE, 0, R_EVO, 0x5A47, 75, 90, 50, 110, 80, 95, 75, 2, 16, 1, 5 },  // 229 siniestro
  { "KINGDRA", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 75, 95, 95, 95, 95, 85, 75, 1, 2, 13, 0 },  // 230 agua
  { "PHANPY", 232, 25, EVO_LEVEL, 0, R_COMUN, 0xB447, 90, 60, 60, 40, 40, 40, 190, 4, 8, 255, 5 },  // 231 tierra
  { "DONPHAN", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 90, 120, 120, 60, 60, 50, 75, 4, 8, 255, 5 },  // 232 tierra
  { "PORYGON2", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 85, 80, 90, 105, 95, 60, 75, 0, 0, 255, 0 },  // 233 normal
  { "STANTLER", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 73, 95, 62, 85, 65, 85, 45, 0, 0, 255, 0 },  // 234 normal
  { "SMEARGLE", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 55, 20, 35, 20, 45, 75, 45, 0, 0, 255, 4 },  // 235 normal
  { "TYROGUE", 237, 20, EVO_LEVEL, 0, R_COMUN, 0xA2A5, 35, 35, 35, 35, 35, 35, 190, 4, 6, 255, 0 },  // 236 lucha
  { "HITMONTOP", 0, 0, EVO_NONE, 0, R_EVO, 0xA2A5, 50, 95, 95, 35, 110, 70, 45, 4, 6, 255, 0 },  // 237 lucha
  { "SMOOCHUM", 124, 30, EVO_LEVEL, 0, R_RARO, 0x4DB8, 45, 30, 15, 85, 65, 65, 45, 5, 5, 9, 0 },  // 238 hielo
  { "ELEKID", 125, 30, EVO_LEVEL, 0, R_RARO, 0xBCA1, 45, 63, 37, 65, 55, 95, 45, 0, 4, 255, 0 },  // 239 electrico
  { "MAGBY", 126, 30, EVO_LEVEL, 0, R_RARO, 0xEA87, 45, 75, 37, 70, 55, 83, 45, 3, 1, 255, 0 },  // 240 fuego
  { "MILTANK", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 95, 80, 105, 40, 70, 100, 45, 0, 0, 255, 0 },  // 241 normal
  { "BLISSEY", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 255, 10, 10, 75, 135, 55, 75, 0, 0, 255, 4 },  // 242 normal
  { "RAIKOU", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xBCA1, 90, 85, 75, 115, 100, 115, 3, 0, 4, 255, 5 },  // 243 electrico
  { "ENTEI", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xEA87, 115, 115, 85, 90, 75, 100, 3, 3, 1, 255, 5 },  // 244 fuego
  { "SUICUNE", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x4C98, 100, 75, 115, 90, 115, 85, 3, 1, 2, 255, 5 },  // 245 agua
  { "LARVITAR", 247, 30, EVO_LEVEL, 0, R_RARO, 0x9407, 50, 64, 50, 45, 50, 41, 45, 4, 11, 8, 5 },  // 246 roca
  { "PUPITAR", 248, 55, EVO_LEVEL, 0, R_EVO, 0x9407, 70, 84, 70, 65, 70, 51, 75, 4, 11, 8, 5 },  // 247 roca
  { "TYRANITAR", 0, 0, EVO_NONE, 0, R_EVO, 0x9407, 100, 134, 110, 95, 100, 61, 75, 4, 11, 16, 5 },  // 248 roca
  { "LUGIA", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xD28F, 106, 90, 130, 90, 154, 110, 3, 0, 9, 14, 5 },  // 249 psiquico
  { "HO-OH", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xEA87, 106, 130, 90, 110, 154, 90, 3, 3, 1, 14, 5 },  // 250 fuego
  { "CELEBI", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xD28F, 100, 100, 100, 100, 100, 100, 3, 0, 9, 3, 5 },  // 251 psiquico
  { "TREECKO", 253, 16, EVO_LEVEL, 0, R_RARO, 0x3C49, 40, 45, 35, 65, 55, 70, 45, 2, 3, 255, 3 },  // 252 planta
  { "GROVYLE", 254, 36, EVO_LEVEL, 0, R_EVO, 0x3C49, 50, 65, 45, 85, 65, 95, 75, 2, 3, 255, 3 },  // 253 planta
  { "SCEPTILE", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 70, 85, 65, 105, 85, 120, 75, 2, 3, 255, 3 },  // 254 planta
  { "TORCHIC", 256, 16, EVO_LEVEL, 0, R_RARO, 0xEA87, 45, 60, 40, 70, 50, 45, 45, 3, 1, 255, 3 },  // 255 fuego
  { "COMBUSKEN", 257, 36, EVO_LEVEL, 0, R_EVO, 0xEA87, 60, 85, 60, 85, 60, 55, 75, 3, 1, 6, 3 },  // 256 fuego
  { "BLAZIKEN", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 80, 120, 70, 110, 70, 80, 75, 3, 1, 6, 3 },  // 257 fuego
  { "MUDKIP", 259, 16, EVO_LEVEL, 0, R_RARO, 0x4C98, 50, 70, 50, 50, 50, 40, 45, 1, 2, 255, 3 },  // 258 agua
  { "MARSHTOMP", 260, 36, EVO_LEVEL, 0, R_EVO, 0x4C98, 70, 85, 70, 60, 70, 50, 75, 1, 2, 8, 3 },  // 259 agua
  { "SWAMPERT", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 100, 110, 90, 85, 90, 60, 75, 1, 2, 8, 3 },  // 260 agua
  { "POOCHYENA", 262, 18, EVO_LEVEL, 0, R_COMUN, 0x5A47, 35, 55, 35, 30, 30, 35, 190, 2, 16, 255, 0 },  // 261 siniestro
  { "MIGHTYENA", 0, 0, EVO_NONE, 0, R_EVO, 0x5A47, 70, 90, 70, 60, 60, 70, 75, 2, 16, 255, 0 },  // 262 siniestro
  { "ZIGZAGOON", 264, 20, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 38, 30, 41, 30, 41, 60, 190, 0, 0, 255, 0 },  // 263 normal
  { "LINOONE", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 78, 70, 61, 50, 61, 100, 75, 0, 0, 255, 0 },  // 264 normal
  { "WURMPLE", 266, 7, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 45, 45, 35, 20, 30, 20, 190, 2, 10, 255, 0 },  // 265 bicho
  { "SILCOON", 267, 10, EVO_LEVEL, 0, R_EVO, 0x7CC4, 50, 35, 55, 25, 25, 15, 75, 2, 10, 255, 0 },  // 266 bicho
  { "BEAUTIFLY", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 60, 70, 50, 90, 50, 65, 75, 2, 10, 14, 0 },  // 267 bicho
  { "CASCOON", 269, 10, EVO_LEVEL, 0, R_EVO, 0x7CC4, 50, 35, 55, 25, 25, 15, 75, 2, 10, 255, 0 },  // 268 bicho
  { "DUSTOX", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 60, 50, 70, 50, 90, 65, 75, 2, 10, 7, 0 },  // 269 bicho
  { "LOTAD", 271, 14, EVO_LEVEL, 0, R_COMUN, 0x4C98, 40, 30, 30, 40, 50, 30, 190, 1, 2, 3, 3 },  // 270 agua
  { "LOMBRE", 272, 0, EVO_STONE, 3, R_EVO, 0x4C98, 60, 50, 50, 60, 70, 50, 75, 1, 2, 3, 3 },  // 271 agua
  { "LUDICOLO", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 80, 70, 70, 90, 100, 70, 75, 1, 2, 3, 3 },  // 272 agua
  { "SEEDOT", 274, 14, EVO_LEVEL, 0, R_COMUN, 0x3C49, 40, 40, 50, 30, 30, 30, 190, 2, 3, 255, 3 },  // 273 planta
  { "NUZLEAF", 275, 0, EVO_STONE, 5, R_EVO, 0x3C49, 70, 70, 40, 60, 40, 60, 75, 2, 3, 16, 3 },  // 274 planta
  { "SHIFTRY", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 90, 100, 60, 90, 60, 80, 75, 2, 3, 16, 3 },  // 275 planta
  { "TAILLOW", 277, 22, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 40, 55, 30, 30, 30, 85, 190, 0, 0, 14, 3 },  // 276 normal
  { "SWELLOW", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 60, 85, 60, 75, 50, 125, 75, 0, 0, 14, 3 },  // 277 normal
  { "WINGULL", 279, 25, EVO_LEVEL, 0, R_COMUN, 0x4C98, 40, 30, 30, 55, 30, 85, 190, 1, 2, 14, 0 },  // 278 agua
  { "PELIPPER", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 60, 50, 100, 95, 70, 65, 75, 1, 2, 14, 0 },  // 279 agua
  { "RALTS", 281, 20, EVO_LEVEL, 0, R_COMUN, 0xD28F, 28, 25, 25, 45, 35, 40, 190, 0, 9, 255, 5 },  // 280 psiquico
  { "KIRLIA", 282, 30, EVO_LEVEL, 0, R_EVO, 0xD28F, 38, 35, 35, 65, 55, 50, 75, 0, 9, 255, 5 },  // 281 psiquico
  { "GARDEVOIR", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 68, 65, 65, 125, 115, 80, 75, 0, 9, 255, 5 },  // 282 psiquico
  { "SURSKIT", 284, 22, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 40, 30, 32, 50, 52, 65, 190, 2, 10, 2, 0 },  // 283 bicho
  { "MASQUERAIN", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 70, 60, 62, 100, 82, 80, 75, 2, 10, 14, 0 },  // 284 bicho
  { "SHROOMISH", 286, 23, EVO_LEVEL, 0, R_COMUN, 0x3C49, 60, 40, 60, 40, 60, 35, 190, 2, 3, 255, 3 },  // 285 planta
  { "BRELOOM", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 60, 130, 80, 60, 60, 70, 75, 2, 3, 6, 3 },  // 286 planta
  { "SLAKOTH", 288, 18, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 60, 60, 60, 35, 35, 30, 190, 0, 0, 255, 5 },  // 287 normal
  { "VIGOROTH", 289, 36, EVO_LEVEL, 0, R_EVO, 0x8C4D, 80, 80, 80, 55, 55, 90, 75, 0, 0, 255, 5 },  // 288 normal
  { "SLAKING", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 150, 160, 100, 95, 65, 100, 75, 0, 0, 255, 5 },  // 289 normal
  { "NINCADA", 291, 20, EVO_LEVEL, 0, R_COMUN, 0x7CC4, 31, 45, 90, 30, 30, 40, 190, 2, 10, 8, 0 },  // 290 bicho
  { "NINJASK", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 61, 90, 45, 50, 50, 160, 75, 2, 10, 14, 0 },  // 291 bicho
  { "SHEDINJA", 0, 0, EVO_NONE, 0, R_EVO, 0x7CC4, 1, 90, 45, 30, 30, 40, 45, 2, 10, 12, 0 },  // 292 bicho
  { "WHISMUR", 294, 20, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 64, 51, 23, 51, 23, 28, 190, 0, 0, 255, 3 },  // 293 normal
  { "LOUDRED", 295, 40, EVO_LEVEL, 0, R_EVO, 0x8C4D, 84, 71, 43, 71, 43, 48, 75, 0, 0, 255, 3 },  // 294 normal
  { "EXPLOUD", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 104, 91, 63, 91, 63, 68, 75, 0, 0, 255, 3 },  // 295 normal
  { "MAKUHITA", 297, 24, EVO_LEVEL, 0, R_COMUN, 0xA2A5, 72, 60, 30, 20, 30, 25, 190, 4, 6, 255, 5 },  // 296 lucha
  { "HARIYAMA", 0, 0, EVO_NONE, 0, R_EVO, 0xA2A5, 144, 120, 60, 40, 60, 50, 75, 4, 6, 255, 5 },  // 297 lucha
  { "AZURILL", 183, 0, EVO_FRIEND, 0, R_COMUN, 0x8C4D, 50, 20, 40, 20, 40, 20, 190, 0, 0, 255, 4 },  // 298 normal
  { "NOSEPASS", 0, 0, EVO_NONE, 0, R_COMUN, 0x9407, 30, 45, 135, 45, 90, 30, 190, 4, 11, 255, 0 },  // 299 roca
  { "SKITTY", 301, 0, EVO_STONE, 1, R_COMUN, 0x8C4D, 50, 45, 45, 35, 35, 50, 190, 0, 0, 255, 4 },  // 300 normal
  { "DELCATTY", 0, 0, EVO_NONE, 0, R_EVO, 0x8C4D, 70, 65, 65, 55, 55, 90, 75, 0, 0, 255, 4 },  // 301 normal
  { "SABLEYE", 0, 0, EVO_NONE, 0, R_RARO, 0x5A47, 50, 75, 75, 65, 65, 50, 45, 2, 16, 12, 0 },  // 302 siniestro
  { "MAWILE", 0, 0, EVO_NONE, 0, R_RARO, 0x8C53, 50, 85, 85, 55, 55, 50, 45, 4, 15, 255, 4 },  // 303 acero
  { "ARON", 305, 32, EVO_LEVEL, 0, R_COMUN, 0x8C53, 50, 70, 100, 40, 40, 30, 190, 4, 15, 11, 5 },  // 304 acero
  { "LAIRON", 306, 42, EVO_LEVEL, 0, R_EVO, 0x8C53, 60, 90, 140, 50, 50, 40, 75, 4, 15, 11, 5 },  // 305 acero
  { "AGGRON", 0, 0, EVO_NONE, 0, R_EVO, 0x8C53, 70, 110, 180, 60, 60, 50, 75, 4, 15, 11, 5 },  // 306 acero
  { "MEDITITE", 308, 37, EVO_LEVEL, 0, R_COMUN, 0xA2A5, 30, 40, 55, 40, 55, 60, 190, 4, 6, 9, 3 },  // 307 lucha
  { "MEDICHAM", 0, 0, EVO_NONE, 0, R_EVO, 0xA2A5, 60, 60, 75, 60, 75, 80, 75, 4, 6, 9, 3 },  // 308 lucha
  { "ELECTRIKE", 310, 26, EVO_LEVEL, 0, R_COMUN, 0xBCA1, 40, 45, 40, 65, 40, 65, 190, 0, 4, 255, 5 },  // 309 electrico
  { "MANECTRIC", 0, 0, EVO_NONE, 0, R_EVO, 0xBCA1, 70, 75, 60, 105, 60, 105, 75, 0, 4, 255, 5 },  // 310 electrico
  { "PLUSLE", 0, 0, EVO_NONE, 0, R_COMUN, 0xBCA1, 60, 50, 40, 85, 75, 95, 190, 0, 4, 255, 0 },  // 311 electrico
  { "MINUN", 0, 0, EVO_NONE, 0, R_COMUN, 0xBCA1, 60, 40, 50, 75, 85, 95, 190, 0, 4, 255, 0 },  // 312 electrico
  { "VOLBEAT", 0, 0, EVO_NONE, 0, R_COMUN, 0x7CC4, 65, 73, 75, 47, 85, 85, 190, 2, 10, 255, 0 },  // 313 bicho
  { "ILLUMISE", 0, 0, EVO_NONE, 0, R_COMUN, 0x7CC4, 65, 47, 75, 73, 85, 85, 190, 2, 10, 255, 0 },  // 314 bicho
  { "ROSELIA", 0, 0, EVO_NONE, 0, R_COMUN, 0x3C49, 50, 60, 45, 100, 80, 65, 190, 2, 3, 7, 3 },  // 315 planta
  { "GULPIN", 317, 26, EVO_LEVEL, 0, R_COMUN, 0x8A73, 70, 43, 53, 43, 53, 40, 190, 2, 7, 255, 4 },  // 316 veneno
  { "SWALOT", 0, 0, EVO_NONE, 0, R_EVO, 0x8A73, 100, 73, 83, 73, 83, 55, 75, 2, 7, 255, 4 },  // 317 veneno
  { "CARVANHA", 319, 30, EVO_LEVEL, 0, R_COMUN, 0x4C98, 45, 90, 20, 65, 20, 65, 190, 1, 2, 16, 5 },  // 318 agua
  { "SHARPEDO", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 70, 120, 40, 95, 40, 95, 75, 1, 2, 16, 5 },  // 319 agua
  { "WAILMER", 321, 40, EVO_LEVEL, 0, R_COMUN, 0x4C98, 130, 70, 35, 70, 35, 60, 190, 1, 2, 255, 5 },  // 320 agua
  { "WAILORD", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 170, 90, 45, 90, 45, 60, 75, 1, 2, 255, 5 },  // 321 agua
  { "NUMEL", 323, 33, EVO_LEVEL, 0, R_COMUN, 0xEA87, 60, 60, 40, 65, 45, 35, 190, 3, 1, 8, 0 },  // 322 fuego
  { "CAMERUPT", 0, 0, EVO_NONE, 0, R_EVO, 0xEA87, 70, 100, 70, 105, 75, 40, 75, 3, 1, 8, 0 },  // 323 fuego
  { "TORKOAL", 0, 0, EVO_NONE, 0, R_COMUN, 0xEA87, 70, 85, 140, 85, 70, 20, 190, 3, 1, 255, 0 },  // 324 fuego
  { "SPOINK", 326, 32, EVO_LEVEL, 0, R_COMUN, 0xD28F, 60, 25, 35, 70, 80, 60, 190, 0, 9, 255, 4 },  // 325 psiquico
  { "GRUMPIG", 0, 0, EVO_NONE, 0, R_EVO, 0xD28F, 80, 45, 65, 90, 110, 80, 75, 0, 9, 255, 4 },  // 326 psiquico
  { "SPINDA", 0, 0, EVO_NONE, 0, R_COMUN, 0x8C4D, 60, 60, 60, 60, 60, 60, 190, 0, 0, 255, 4 },  // 327 normal
  { "TRAPINCH", 329, 35, EVO_LEVEL, 0, R_COMUN, 0xB447, 45, 100, 45, 45, 45, 10, 190, 4, 8, 255, 3 },  // 328 tierra
  { "VIBRAVA", 330, 45, EVO_LEVEL, 0, R_EVO, 0xB447, 50, 70, 50, 50, 50, 70, 75, 4, 8, 13, 3 },  // 329 tierra
  { "FLYGON", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 80, 100, 80, 80, 80, 100, 75, 4, 8, 13, 3 },  // 330 tierra
  { "CACNEA", 332, 32, EVO_LEVEL, 0, R_COMUN, 0x3C49, 50, 85, 40, 85, 40, 35, 190, 2, 3, 255, 3 },  // 331 planta
  { "CACTURNE", 0, 0, EVO_NONE, 0, R_EVO, 0x3C49, 70, 115, 60, 115, 60, 55, 75, 2, 3, 16, 3 },  // 332 planta
  { "SWABLU", 334, 35, EVO_LEVEL, 0, R_COMUN, 0x8C4D, 45, 40, 60, 40, 75, 50, 190, 0, 0, 14, 5 },  // 333 normal
  { "ALTARIA", 0, 0, EVO_NONE, 0, R_EVO, 0x5A98, 75, 70, 90, 70, 105, 80, 75, 4, 13, 14, 5 },  // 334 dragon
  { "ZANGOOSE", 0, 0, EVO_NONE, 0, R_COMUN, 0x8C4D, 73, 115, 60, 60, 60, 90, 190, 0, 0, 255, 0 },  // 335 normal
  { "SEVIPER", 0, 0, EVO_NONE, 0, R_COMUN, 0x8A73, 73, 100, 60, 100, 60, 65, 190, 2, 7, 255, 0 },  // 336 veneno
  { "LUNATONE", 0, 0, EVO_NONE, 0, R_RARO, 0x9407, 90, 55, 65, 95, 85, 70, 45, 4, 11, 9, 0 },  // 337 roca
  { "SOLROCK", 0, 0, EVO_NONE, 0, R_RARO, 0x9407, 90, 95, 85, 55, 65, 70, 45, 4, 11, 9, 0 },  // 338 roca
  { "BARBOACH", 340, 30, EVO_LEVEL, 0, R_COMUN, 0x4C98, 50, 48, 43, 46, 41, 60, 190, 1, 2, 8, 0 },  // 339 agua
  { "WHISCASH", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 110, 78, 73, 76, 71, 60, 75, 1, 2, 8, 0 },  // 340 agua
  { "CORPHISH", 342, 30, EVO_LEVEL, 0, R_COMUN, 0x4C98, 43, 80, 65, 50, 35, 35, 190, 1, 2, 255, 0 },  // 341 agua
  { "CRAWDAUNT", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 63, 120, 85, 90, 55, 55, 75, 1, 2, 16, 0 },  // 342 agua
  { "BALTOY", 344, 36, EVO_LEVEL, 0, R_COMUN, 0xB447, 40, 40, 55, 40, 70, 55, 190, 4, 8, 9, 0 },  // 343 tierra
  { "CLAYDOL", 0, 0, EVO_NONE, 0, R_EVO, 0xB447, 60, 70, 105, 70, 120, 75, 75, 4, 8, 9, 0 },  // 344 tierra
  { "LILEEP", 346, 40, EVO_LEVEL, 0, R_RARO, 0x9407, 66, 41, 77, 61, 87, 23, 45, 4, 11, 3, 0 },  // 345 roca
  { "CRADILY", 0, 0, EVO_NONE, 0, R_EVO, 0x9407, 86, 81, 97, 81, 107, 43, 75, 4, 11, 3, 0 },  // 346 roca
  { "ANORITH", 348, 40, EVO_LEVEL, 0, R_RARO, 0x9407, 45, 95, 50, 40, 50, 75, 45, 4, 11, 10, 0 },  // 347 roca
  { "ARMALDO", 0, 0, EVO_NONE, 0, R_EVO, 0x9407, 75, 125, 100, 70, 80, 45, 75, 4, 11, 10, 0 },  // 348 roca
  { "FEEBAS", 350, 0, EVO_FRIEND, 0, R_COMUN, 0x4C98, 20, 15, 20, 10, 55, 80, 190, 1, 2, 255, 5 },  // 349 agua
  { "MILOTIC", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 95, 60, 79, 100, 125, 81, 75, 1, 2, 255, 5 },  // 350 agua
  { "CASTFORM", 0, 0, EVO_NONE, 0, R_RARO, 0x8C4D, 70, 70, 70, 70, 70, 70, 45, 0, 0, 255, 4 },  // 351 normal
  { "KECLEON", 0, 0, EVO_NONE, 0, R_COMUN, 0x8C4D, 60, 90, 70, 60, 120, 40, 190, 0, 0, 255, 0 },  // 352 normal
  { "SHUPPET", 354, 37, EVO_LEVEL, 0, R_COMUN, 0x6AD3, 44, 75, 35, 63, 33, 45, 190, 2, 12, 255, 4 },  // 353 fantasma
  { "BANETTE", 0, 0, EVO_NONE, 0, R_EVO, 0x6AD3, 64, 115, 65, 83, 63, 65, 75, 2, 12, 255, 4 },  // 354 fantasma
  { "DUSKULL", 356, 37, EVO_LEVEL, 0, R_COMUN, 0x6AD3, 20, 40, 90, 30, 90, 25, 190, 2, 12, 255, 4 },  // 355 fantasma
  { "DUSCLOPS", 0, 0, EVO_NONE, 0, R_EVO, 0x6AD3, 40, 70, 130, 60, 130, 25, 75, 2, 12, 255, 4 },  // 356 fantasma
  { "TROPIUS", 0, 0, EVO_NONE, 0, R_COMUN, 0x3C49, 99, 68, 83, 72, 87, 51, 190, 2, 3, 14, 5 },  // 357 planta
  { "CHIMECHO", 0, 0, EVO_NONE, 0, R_COMUN, 0xD28F, 75, 50, 80, 95, 90, 65, 190, 0, 9, 255, 4 },  // 358 psiquico
  { "ABSOL", 0, 0, EVO_NONE, 0, R_RARO, 0x5A47, 65, 130, 60, 75, 60, 75, 45, 2, 16, 255, 5 },  // 359 siniestro
  { "WYNAUT", 202, 15, EVO_LEVEL, 0, R_COMUN, 0xD28F, 95, 23, 48, 23, 48, 23, 190, 0, 9, 255, 0 },  // 360 psiquico
  { "SNORUNT", 362, 42, EVO_LEVEL, 0, R_COMUN, 0x4DB8, 50, 50, 50, 50, 50, 50, 190, 5, 5, 255, 0 },  // 361 hielo
  { "GLALIE", 0, 0, EVO_NONE, 0, R_EVO, 0x4DB8, 80, 80, 80, 80, 80, 80, 75, 5, 5, 255, 0 },  // 362 hielo
  { "SPHEAL", 364, 32, EVO_LEVEL, 0, R_COMUN, 0x4DB8, 70, 40, 50, 55, 50, 25, 190, 5, 5, 2, 3 },  // 363 hielo
  { "SEALEO", 365, 44, EVO_LEVEL, 0, R_EVO, 0x4DB8, 90, 60, 70, 75, 70, 45, 75, 5, 5, 2, 3 },  // 364 hielo
  { "WALREIN", 0, 0, EVO_NONE, 0, R_EVO, 0x4DB8, 110, 80, 90, 95, 90, 65, 75, 5, 5, 2, 3 },  // 365 hielo
  { "CLAMPERL", 367, 0, EVO_TRADE, 0, R_COMUN, 0x4C98, 35, 64, 85, 74, 55, 32, 190, 1, 2, 255, 0 },  // 366 agua
  { "HUNTAIL", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 55, 104, 105, 94, 75, 52, 75, 1, 2, 255, 0 },  // 367 agua
  { "GOREBYSS", 0, 0, EVO_NONE, 0, R_EVO, 0x4C98, 55, 84, 105, 114, 75, 52, 75, 1, 2, 255, 0 },  // 368 agua
  { "RELICANTH", 0, 0, EVO_NONE, 0, R_RARO, 0x4C98, 100, 90, 130, 45, 65, 55, 45, 1, 2, 11, 5 },  // 369 agua
  { "LUVDISC", 0, 0, EVO_NONE, 0, R_COMUN, 0x4C98, 43, 30, 55, 40, 65, 97, 190, 1, 2, 255, 4 },  // 370 agua
  { "BAGON", 372, 30, EVO_LEVEL, 0, R_RARO, 0x5A98, 45, 75, 60, 40, 30, 50, 45, 4, 13, 255, 5 },  // 371 dragon
  { "SHELGON", 373, 50, EVO_LEVEL, 0, R_EVO, 0x5A98, 65, 95, 100, 60, 50, 50, 75, 4, 13, 255, 5 },  // 372 dragon
  { "SALAMENCE", 0, 0, EVO_NONE, 0, R_EVO, 0x5A98, 95, 135, 80, 110, 80, 100, 75, 4, 13, 14, 5 },  // 373 dragon
  { "BELDUM", 375, 20, EVO_LEVEL, 0, R_RARO, 0x8C53, 40, 55, 80, 35, 60, 30, 45, 4, 15, 9, 5 },  // 374 acero
  { "METANG", 376, 45, EVO_LEVEL, 0, R_EVO, 0x8C53, 60, 75, 100, 55, 80, 50, 75, 4, 15, 9, 5 },  // 375 acero
  { "METAGROSS", 0, 0, EVO_NONE, 0, R_EVO, 0x8C53, 80, 135, 130, 95, 90, 70, 75, 4, 15, 9, 5 },  // 376 acero
  { "REGIROCK", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x9407, 80, 100, 200, 50, 100, 50, 3, 4, 11, 255, 5 },  // 377 roca
  { "REGICE", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x4DB8, 80, 50, 100, 100, 200, 50, 3, 5, 5, 255, 5 },  // 378 hielo
  { "REGISTEEL", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x8C53, 80, 75, 150, 75, 150, 50, 3, 4, 15, 255, 5 },  // 379 acero
  { "LATIAS", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x5A98, 80, 80, 90, 110, 130, 110, 3, 4, 13, 9, 5 },  // 380 dragon
  { "LATIOS", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x5A98, 80, 90, 80, 130, 110, 110, 3, 4, 13, 9, 5 },  // 381 dragon
  { "KYOGRE", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x4C98, 100, 100, 90, 150, 140, 90, 3, 1, 2, 255, 5 },  // 382 agua
  { "GROUDON", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xB447, 100, 150, 140, 100, 90, 90, 3, 4, 8, 255, 5 },  // 383 tierra
  { "RAYQUAZA", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x5A98, 105, 150, 90, 150, 90, 95, 3, 4, 13, 14, 5 },  // 384 dragon
  { "JIRACHI", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0x8C53, 100, 100, 100, 100, 100, 100, 3, 4, 15, 9, 3 },  // 385 acero
  { "DEOXYS", 0, 0, EVO_NONE, 0, R_LEGENDARIO, 0xD28F, 50, 150, 50, 150, 50, 150, 3, 0, 9, 255, 5 },  // 386 psiquico
};

static const char *const DEX_NAME_FR[DEX_COUNT + 1] = {
  nullptr, "BULBIZARRE", "HERBIZARRE", "FLORIZARRE",
  "SALAMECHE", "REPTINCEL", "DRACAUFEU", "CARAPUCE",
  "CARABAFFE", "TORTANK", "CHENIPAN", "CHRYSACIER",
  "PAPILUSION", "ASPICOT", "COCONFORT", "DARDARGNAN",
  "ROUCOOL", "ROUCOUPS", "ROUCARNAGE", nullptr,
  "RATTATAC", "PIAFABEC", "RAPASDEPIC", "ABO",
  nullptr, nullptr, nullptr, "SABELETTE",
  "SABLAIREAU", nullptr, nullptr, nullptr,
  nullptr, nullptr, nullptr, "MELOFEE",
  "MELODELFE", "GOUPIX", "FEUNARD", "RONDOUDOU",
  "GRODOUDOU", "NOSFERAPTI", "NOSFERALTO", "MYSTHERBE",
  "ORTIDE", "RAFFLESIA", nullptr, nullptr,
  "MIMITOSS", "AEROMITE", "TAUPIQUEUR", "TRIOPIKEUR",
  "MIAOUSS", nullptr, "PSYKOKWAK", "AKWAKWAK",
  "FEROSINGE", "COLOSSINGE", "CANINOS", "ARCANIN",
  "PTITARD", "TETARTE", "TARTARD", nullptr,
  nullptr, nullptr, "MACHOC", "MACHOPEUR",
  "MACKOGNEUR", "CHETIFLOR", "BOUSTIFLOR", "EMPIFLOR",
  nullptr, nullptr, "RACAILLOU", "GRAVALANCH",
  "GROLEM", nullptr, "GALOPA", "RAMOLOSS",
  "FLAGADOSS", "MAGNETI", nullptr, "CANARTICHO",
  nullptr, nullptr, "OTARIA", "LAMANTINE",
  "TADMORV", "GROTADMORV", "KOKIYAS", "CRUSTABRI",
  "FANTOMINUS", "SPECTRUM", "ECTOPLASMA", nullptr,
  "SOPORIFIK", "HYPNOMADE", nullptr, "KRABBOSS",
  "VOLTORBE", nullptr, "NOEUNOEUF", "NOADKOKO",
  "OSSELAIT", "OSSATUEUR", "KICKLEE", "TYGNON",
  "EXCELANGUE", "SMOGO", "SMOGOGO", "RHINOCORNE",
  "RHINOFEROS", "LEVEINARD", "SAQUEDENEU", "KANGOUREX",
  "HYPOTREMPE", "HYPOCEAN", "POISSIRENE", "POISSOROY",
  "STARI", "STAROSS", "M. MIME", "INSECATEUR",
  "LIPPOUTOU", "ELEKTEK", nullptr, "SCARABRUTE",
  nullptr, "MAGICARPE", "LEVIATOR", "LOKHLASS",
  "METAMORPH", "EVOLI", "AQUALI", "VOLTALI",
  "PYROLI", nullptr, "AMONITA", "AMONISTAR",
  nullptr, nullptr, "PTERA", "RONFLEX",
  "ARTIKODIN", "ELECTHOR", "SULFURA", "MINIDRACO",
  "DRACO", "DRACOLOSSE", nullptr, nullptr,
};

static const char *const DEX_NAME_DE[DEX_COUNT + 1] = {
  nullptr, "BISASAM", "BISAKNOSP", "BISAFLOR",
  "GLUMANDA", "GLUTEXO", "GLURAK", "SCHIGGY",
  "SCHILLOK", "TURTOK", "RAUPY", "SAFCON",
  "SMETTBO", "HORNLIU", "KOKUNA", "BIBOR",
  "TAUBSI", "TAUBOGA", "TAUBOSS", "RATTFRATZ",
  "RATTIKARL", "HABITAK", "IBITAK", "RETTAN",
  nullptr, nullptr, nullptr, "SANDAN",
  "SANDAMER", nullptr, nullptr, nullptr,
  nullptr, nullptr, nullptr, "PIEPI",
  "PIXI", nullptr, "VULNONA", "PUMMELUFF",
  "KNUDDELUFF", nullptr, nullptr, "MYRAPLA",
  "DUFLOR", "GIFLOR", nullptr, "PARASEK",
  "BLUZUK", "OMOT", "DIGDA", "DIGDRI",
  "MAUZI", "SNOBILIKAT", "ENTON", "ENTORON",
  "MENKI", "RASAFF", "FUKANO", "ARKANI",
  "QUAPSEL", "QUAPUTZI", "QUAPPO", nullptr,
  nullptr, "SIMSALA", "MACHOLLO", "MASCHOCK",
  "MACHOMEI", "KNOFENSA", "ULTRIGARIA", "SARZENIA",
  "TENTACHA", "TENTOXA", "KLEINSTEIN", "GEOROK",
  "GEOWAZ", "PONITA", "GALLOPA", "FLEGMON",
  "LAHMUS", "MAGNETILO", nullptr, "PORENTA",
  "DODU", "DODRI", "JUROB", "JUGONG",
  "SLEIMA", "SLEIMOK", "MUSCHAS", "AUSTOS",
  "NEBULAK", "ALPOLLO", nullptr, nullptr,
  "TRAUMATO", nullptr, nullptr, nullptr,
  "VOLTOBAL", "LEKTROBAL", "OWEI", "KOKOWEI",
  "TRAGOSSO", "KNOGGA", "KICKLEE", "NOCKCHAN",
  "SCHLURP", "SMOGON", "SMOGMOG", "RIHORN",
  "RIZEROS", "CHANEIRA", nullptr, "KANGAMA",
  "SEEPER", "SEEMON", "GOLDINI", "GOLKING",
  "STERNDU", nullptr, "PANTIMOS", "SICHLOR",
  "ROSSANA", "ELEKTEK", nullptr, nullptr,
  nullptr, "KARPADOR", "GARADOS", nullptr,
  nullptr, "EVOLI", "AQUANA", "BLITZA",
  "FLAMARA", nullptr, "AMONITAS", "AMOROSO",
  nullptr, nullptr, nullptr, "RELAXO",
  "ARKTOS", nullptr, "LAVADOS", nullptr,
  "DRAGONIR", "DRAGORAN", "MEWTU", nullptr,
};

static const char *const DEX_NAME_JA[DEX_COUNT + 1] = {
  nullptr, "フシギダネ", "フシギソウ", "フシギバナ",
  "ヒトカゲ", "リザード", "リザードン", "ゼニガメ",
  "カメール", "カメックス", "キャタピー", "トランセル",
  "バタフリー", "ビードル", "コクーン", "スピアー",
  "ポッポ", "ピジョン", "ピジョット", "コラッタ",
  "ラッタ", "オニスズメ", "オニドリル", "アーボ",
  "アーボック", "ピカチュウ", "ライチュウ", "サンド",
  "サンドパン", "ニドランF", "ニドリーナ", "ニドクイン",
  "ニドランM", "ニドリーノ", "ニドキング", "ピッピ",
  "ピクシー", "ロコン", "キュウコン", "プリン",
  "プクリン", "ズバット", "ゴルバット", "ナゾノクサ",
  "クサイハナ", "ラフレシア", "パラス", "パラセクト",
  "コンパン", "モルフォン", "ディグダ", "ダグトリオ",
  "ニャース", "ペルシアン", "コダック", "ゴルダック",
  "マンキー", "オコリザル", "ガーディ", "ウインディ",
  "ニョロモ", "ニョロゾ", "ニョロボン", "ケーシィ",
  "ユンゲラー", "フーディン", "ワンリキー", "ゴーリキー",
  "カイリキー", "マダツボミ", "ウツドン", "ウツボット",
  "メノクラゲ", "ドククラゲ", "イシツブテ", "ゴローン",
  "ゴローニャ", "ポニータ", "ギャロップ", "ヤドン",
  "ヤドラン", "コイル", "レアコイル", "カモネギ",
  "ドードー", "ドードリオ", "パウワウ", "ジュゴン",
  "ベトベター", "ベトベトン", "シェルダー", "パルシェン",
  "ゴース", "ゴースト", "ゲンガー", "イワーク",
  "スリープ", "スリーパー", "クラブ", "キングラー",
  "ビリリダマ", "マルマイン", "タマタマ", "ナッシー",
  "カラカラ", "ガラガラ", "サワムラー", "エビワラー",
  "ベロリンガ", "ドガース", "マタドガス", "サイホーン",
  "サイドン", "ラッキー", "モンジャラ", "ガルーラ",
  "タッツー", "シードラ", "トサキント", "アズマオウ",
  "ヒトデマン", "スターミー", "バリヤード", "ストライク",
  "ルージュラ", "エレブー", "ブーバー", "カイロス",
  "ケンタロス", "コイキング", "ギャラドス", "ラプラス",
  "メタモン", "イーブイ", "シャワーズ", "サンダース",
  "ブースター", "ポリゴン", "オムナイト", "オムスター",
  "カブト", "カブトプス", "プテラ", "カビゴン",
  "フリーザー", "サンダー", "ファイヤー", "ミニリュウ",
  "ハクリュー", "カイリュー", "ミュウツー", "ミュウ",
};

static const char *const DEX_NAME_KO[DEX_COUNT + 1] = {
  nullptr, "이상해씨", "이상해풀", "이상해꽃",
  "파이리", "리자드", "리자몽", "꼬부기",
  "어니부기", "거북왕", "캐터피", "단데기",
  "버터플", "뿔충이", "딱충이", "독침붕",
  "구구", "피죤", "피죤투", "꼬렛",
  "레트라", "깨비참", "깨비드릴조", "아보",
  "아보크", "피카츄", "라이츄", "모래두지",
  "고지", "니드런 암", "니드리나", "니드퀸",
  "니드런 수", "니드리노", "니드킹", "삐삐",
  "픽시", "식스테일", "나인테일", "푸린",
  "푸크린", "주뱃", "골뱃", "뚜벅쵸",
  "냄새꼬", "라플레시아", "파라스", "파라섹트",
  "콘팡", "도나리", "디그다", "닥트리오",
  "나옹", "페르시온", "고라파덕", "골덕",
  "망키", "성원숭", "가디", "윈디",
  "발챙이", "슈륙챙이", "강챙이", "캐이시",
  "윤겔라", "후딘", "알통몬", "근육몬",
  "괴력몬", "모다피", "우츠동", "우츠보트",
  "왕눈해", "독파리", "꼬마돌", "데구리",
  "딱구리", "포니타", "날쌩마", "야돈",
  "야도란", "코일", "레어코일", "파오리",
  "두두", "두트리오", "쥬쥬", "쥬레곤",
  "질퍽이", "질뻐기", "셀러", "파르셀",
  "고오스", "고우스트", "팬텀", "롱스톤",
  "슬리프", "슬리퍼", "크랩", "킹크랩",
  "찌리리공", "붐볼", "아라리", "나시",
  "탕구리", "텅구리", "시라소몬", "홍수몬",
  "내루미", "또가스", "또도가스", "뿔카노",
  "코뿌리", "럭키", "덩쿠리", "캥카",
  "쏘드라", "시드라", "콘치", "왕콘치",
  "별가사리", "아쿠스타", "마임맨", "스라크",
  "루주라", "에레브", "마그마", "쁘사이저",
  "켄타로스", "잉어킹", "갸라도스", "라프라스",
  "메타몽", "이브이", "샤미드", "쥬피썬더",
  "부스터", "폴리곤", "암나이트", "암스타",
  "투구", "투구푸스", "프테라", "잠만보",
  "프리져", "썬더", "파이어", "미뇽",
  "신뇽", "망나뇽", "뮤츠", "뮤",
};

static inline const char *dexName(int16_t dex) {
  if (dex < 1 || dex > DEX_COUNT) return DEX_TBL[0].name;
  const char *n = (dex <= 151) ? (
                  (gLang == LANG_FR)   ? DEX_NAME_FR[dex]
                  : (gLang == LANG_DE) ? DEX_NAME_DE[dex]
                  : (gLang == LANG_JA) ? DEX_NAME_JA[dex]
                  : (gLang == LANG_KO) ? DEX_NAME_KO[dex]
                                       : nullptr) : nullptr;
  return n ? n : DEX_TBL[dex].name;
}

static const int16_t CLASSIC_DEX[] = { 1, 4, 7, 25, 133 };
#define NUM_CLASSIC_DEX 5
