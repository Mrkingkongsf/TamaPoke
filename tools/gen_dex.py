#!/usr/bin/env python3
"""Genera dex.h (tabla de la Pokedex para el firmware) desde dex_data.py.

  python3 tools/gen_dex.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from dex_data import (
    DEX, TYPE_ACCENTS, CLASSIC, RARE, LEGENDARY,
    EVO_INFO, EVO_NONE, EVO_LEVEL, EVO_STONE, EVO_TRADE, TYPE2,
)
from dex_stats import BASE_STATS, GROWTH
from dex_names import LOCAL_NAMES


def rgb565(hexcol):
    r, g, b = int(hexcol[1:3], 16), int(hexcol[3:5], 16), int(hexcol[5:7], 16)
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


# bioma de fondo por tipo (la luz la pone la hora real del RTC)
# 0 PRADERA, 1 PLAYA, 2 BOSQUE, 3 VOLCAN, 4 MONTANA, 5 NIEVE
TYPE_BIOME = {
    'agua': 1, 'planta': 2, 'bicho': 2, 'fuego': 3,
    'roca': 4, 'tierra': 4, 'dragon': 1, 'hielo': 5,  # los dragones gen1 (Dratini) viven en el agua
    'normal': 0, 'electrico': 0, 'lucha': 0, 'veneno': 0,
    'psiquico': 0, 'fantasma': 0, 'volador': 0,
}

# excepciones por dex# (el tipo no basta): fosiles marinos roca/agua -> playa
BIOME_OVERRIDE = {138: 1, 139: 1, 140: 1, 141: 1}  # Omanyte, Omastar, Kabuto, Kabutops


def main():
    out = []
    out.append("#pragma once\n#include <stdint.h>\n#include \"i18n.h\"  // gLang\n\n")
    out.append("// GENERADO por tools/gen_dex.py desde tools/dex_data.py - no editar\n\n")
    out.append("#define DEX_COUNT 151\n")
    out.append("#define DEX_EEVEE 133  // rama al azar: 134/135/136\n\n")
    out.append(
        "// rareza: 0 = solo por evolucion, 1 = comun, 2 = raro, 3 = legendario\n"
        "enum : uint8_t { R_EVO = 0, R_COMUN, R_RARO, R_LEGENDARIO };\n\n"
        "enum : uint8_t { EVO_NONE = 0, EVO_LEVEL = 1, EVO_STONE = 2, EVO_TRADE = 3 };\n"
        "enum : uint8_t { STONE_NONE = 0, STONE_MOON = 1, STONE_FIRE = 2,\n"
        "                 STONE_WATER = 3, STONE_THUNDER = 4, STONE_LEAF = 5 };\n\n"
        "struct DexEntry {\n"
        "  const char *name;\n"
        "  uint8_t evolvesTo;    // numero de dex, 0 = forma final\n"
        "  uint8_t evolveLevel;  // 0 si piedra o intercambio\n"
        "  uint8_t evoMethod;    // EVO_NONE / LEVEL / STONE / TRADE\n"
        "  uint8_t evoStone;     // STONE_* si metodo piedra\n"
        "  uint8_t rarity;       // sale de huevo si > 0\n"
        "  uint16_t accent;      // color RGB565 del tipo para la UI\n"
        "  uint8_t bHp, bAtk, bDef, bSpa, bSpd, bSpe;  // Yellow: bSpa and bSpd are both Special\n"
        "  uint8_t catchRate;    // FireRed capture_rate (3-255)\n"
        "  uint8_t biome;        // 0 pradera 1 playa 2 bosque 3 volcan 4 montana 5 nieve\n"
        "  uint8_t type;         // tipo 1 (0-16, ver TYPE_* )\n"
        "  uint8_t type2;        // tipo 2 o 255 = ninguno\n"
        "  uint8_t growth;       // Yellow: 0 med fast, 3 med slow, 4 fast, 5 slow\n"
        "};\n\n")
    TYPE_IDS = {
        'normal': 0, 'fuego': 1, 'agua': 2, 'planta': 3, 'electrico': 4,
        'hielo': 5, 'lucha': 6, 'veneno': 7, 'tierra': 8, 'psiquico': 9,
        'bicho': 10, 'roca': 11, 'fantasma': 12, 'dragon': 13, 'volador': 14,
        'acero': 15, 'siniestro': 16,
    }
    # formas base = las que no son evolucion de nadie (las ramas de Eevee si lo son)
    evolved = {evo for *_, evo, _lvl in [(d[4], d[5]) for d in DEX] for evo in [_[0] for _ in [(d[4],) for d in DEX]]}
    evolved = {d[4] for d in DEX if d[4]} | {135, 136}
    rarities = []
    out.append("static const DexEntry DEX_TBL[DEX_COUNT + 1] = {\n")
    out.append(
        '  { "?", 0, 0, EVO_NONE, 0, 0, 0x2946, 50, 50, 50, 50, 50, 50, 255, 0, 0, 255, 0 },'
        '  // 0: sin usar\n')
    for num, slug, display, typ, evo, lvl in DEX:
        acc = rgb565(TYPE_ACCENTS[typ])
        if num in evolved:
            rar = 'R_EVO'
        elif num in LEGENDARY:
            rar = 'R_LEGENDARIO'
        elif num in RARE:
            rar = 'R_RARO'
        else:
            rar = 'R_COMUN'
        rarities.append(rar)
        hp, atk, df, spa, spd, spe, catch = BASE_STATS[num]
        growth = GROWTH[num]
        bio = BIOME_OVERRIDE.get(num, TYPE_BIOME[typ])
        tid = TYPE_IDS[typ]
        t2n = TYPE2.get(num)
        t2 = TYPE_IDS[t2n] if t2n else 255
        if evo == 0:
            method, stone, out_lvl = 'EVO_NONE', 0, 0
        elif num in EVO_INFO:
            m, stone = EVO_INFO[num]
            names = {EVO_LEVEL: 'EVO_LEVEL', EVO_STONE: 'EVO_STONE', EVO_TRADE: 'EVO_TRADE'}
            method = names.get(m, 'EVO_LEVEL')
            out_lvl = lvl if m == EVO_LEVEL else 0
        else:
            method, stone, out_lvl = 'EVO_LEVEL', 0, lvl
        out.append(
            f'  {{ "{display}", {evo}, {out_lvl}, {method}, {stone}, {rar}, '
            f'0x{acc:04X}, {hp}, {atk}, {df}, {spa}, {spd}, {spe}, {catch}, '
            f'{bio}, {tid}, {t2}, {growth} }},  // {num} {typ}\n')
    out.append("};\n\n")

    # Solo FR y DE tienen nombre propio en gen 1; ES/IT/PT usan el ingles.
    out.append(
        "// Nombres oficiales por idioma. FR y DE son los unicos latinos que difieren\n"
        "// del ingles en gen 1 (ES/IT/PT usan el de DEX_TBL); JA y KO van en UTF-8,\n"
        "// que se pinta con la fuente U8g2. nullptr = sin nombre propio.\n")
    for lg in ('fr', 'de', 'ja', 'ko'):
        out.append(f"static const char *const DEX_NAME_{lg.upper()}[DEX_COUNT + 1] = {{\n")
        fila = []
        for num in range(0, 152):
            nm = LOCAL_NAMES.get(num, {}).get(lg)
            fila.append(f'"{nm}"' if nm else 'nullptr')
            if len(fila) == 4:
                out.append("  " + ", ".join(fila) + ",\n")
                fila = []
        if fila:
            out.append("  " + ", ".join(fila) + ",\n")
        out.append("};\n\n")
    out.append(
        "// Nombre de la especie en el idioma activo (cae al de DEX_TBL si ese\n"
        "// idioma no tiene nombre propio para ella).\n"
        "static inline const char *dexName(int16_t dex) {\n"
        "  if (dex < 1 || dex > DEX_COUNT) return DEX_TBL[0].name;\n"
        "  const char *n = (gLang == LANG_FR)   ? DEX_NAME_FR[dex]\n"
        "                  : (gLang == LANG_DE) ? DEX_NAME_DE[dex]\n"
        "                  : (gLang == LANG_JA) ? DEX_NAME_JA[dex]\n"
        "                  : (gLang == LANG_KO) ? DEX_NAME_KO[dex]\n"
        "                                       : nullptr;\n"
        "  return n ? n : DEX_TBL[dex].name;\n"
        "}\n\n")

    out.append("// el primer huevo de la partida: iniciales clasicos\n")
    out.append("static const int16_t CLASSIC_DEX[] = { %s };\n" % ", ".join(map(str, CLASSIC)))
    out.append(f"#define NUM_CLASSIC_DEX {len(CLASSIC)}\n")
    from collections import Counter
    c = Counter(rarities)
    print(f"bases: {c['R_COMUN']} comunes, {c['R_RARO']} raras, {c['R_LEGENDARIO']} legendarias, {c['R_EVO']} solo-evolucion")

    path = os.path.join(os.path.dirname(__file__), '..', 'dex.h')
    open(path, 'w').write(''.join(out))
    print(f"guardado {os.path.normpath(path)} ({len(DEX)} especies)")


if __name__ == '__main__':
    main()
