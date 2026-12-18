#!/usr/bin/env python3
"""Genererer yellow_tm.h: ekte Pokémon Yellow TM/HM-kompatibilitet per art.

Kilde: pret/pokeyellow (data/pokemon/base_stats/*.asm, tmhm-listene) og
constants/pokedex_constants.asm. Bare TM/HM-er hvis move finnes i spillets
move-tabell er med (se YELLOW_TMS i pet.cpp, samme rekkefølge = bit-nummer).

  python3 tools/gen_yellow_tm.py /sti/til/pokeyellow > yellow_tm.h
"""
import glob, os, re, sys

# (Gen 1-nr, pokeyellow-navn, vår move-id) i samme rekkefølge som YELLOW_TMS i pet.cpp
TMS = [
    (3, "SWORDS_DANCE", 55), (5, "MEGA_KICK", 66), (8, "BODY_SLAM", 3),
    (9, "TAKE_DOWN", 52), (10, "DOUBLE_EDGE", 53), (11, "BUBBLEBEAM", 64),
    (12, "WATER_GUN", 12), (13, "ICE_BEAM", 25), (14, "BLIZZARD", 58),
    (15, "HYPER_BEAM", 54), (19, "SEISMIC_TOSS", 59), (21, "MEGA_DRAIN", 18),
    (22, "SOLARBEAM", 19), (23, "DRAGON_RAGE", 43), (24, "THUNDERBOLT", 22),
    (25, "THUNDER", 57), (26, "EARTHQUAKE", 31), (28, "DIG", 30),
    (29, "PSYCHIC_M", 33), (38, "FIRE_BLAST", 11), (44, "REST", 60),
    (45, "THUNDER_WAVE", 23), (48, "ROCK_SLIDE", 39),
    (101, "CUT", 69), (102, "FLY", 67), (103, "SURF", 14), (104, "STRENGTH", 68),
]

root = sys.argv[1]
dexnum = {}
n = 0
for line in open(os.path.join(root, "constants/pokedex_constants.asm")):
    m = re.match(r"\s*const\s+(DEX_\w+)", line)
    if m:
        n += 1
        dexnum[m.group(1)] = n
masks = [0] * 152
for f in glob.glob(os.path.join(root, "data/pokemon/base_stats/*.asm")):
    txt = open(f).read()
    dex = dexnum[re.search(r"db\s+(DEX_\w+)", txt).group(1)]
    m = re.search(r"tmhm(.*?)\n\s*; end", txt, re.S)
    names = set(re.findall(r"[A-Z_0-9]+", m.group(1))) if m else set()
    mask = 0
    for bit, (_, nm, _) in enumerate(TMS):
        if nm in names:
            mask |= 1 << bit
    masks[dex] = mask
assert all(masks[i] or i in (10, 11, 13, 14, 129, 132) for i in range(1, 152)), "mangler art"
print("#pragma once")
print("// GENERERT av tools/gen_yellow_tm.py fra pret/pokeyellow - ikke rediger for hånd.")
print("// Bit i = YELLOW_TMS[i] i pet.cpp. Ekte Gen 1 Yellow TM/HM-kompatibilitet.")
print("#include <stdint.h>")
print("#define YELLOW_TM_COUNT %d" % len(TMS))
print("static const uint32_t YELLOW_TM_MASK[152] = {")
for i in range(0, 152, 6):
    print("  " + ", ".join("0x%07X" % masks[j] for j in range(i, min(i + 6, 152))) + ",")
print("};")

