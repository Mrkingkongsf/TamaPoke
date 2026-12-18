#!/usr/bin/env python3
"""Genererer yellow_tm.h: ekte Gen 3 (Ruby/Sapphire/Emerald/FireRed/LeafGreen)
TM/HM-kompatibilitet for alle 386 Pokémon (#1-#386).

Kilde: PokéAPI CSV (data/v2/csv/pokemon_moves.csv, version_group_id in {5, 6, 7},
pokemon_move_method_id == 4 [machine]).
Rekkefølgen på TMS må matche YELLOW_TMS i pet.cpp (bit i = YELLOW_TMS[i]).

  python3 tools/gen_gen3_tm.py /tmp/pokeapi_gen3 > yellow_tm.h
"""
import csv, os, sys

# (Gen 3 TM/HM-nr [HM = 100+nr], PokéAPI move_id, navn, vår move-id i moves_data.h)
TMS = [
    (2,   337, "DRAGON_CLAW",  86),
    (4,   347, "CALM_MIND",   104),
    (13,   58, "ICE_BEAM",     25),
    (14,   59, "BLIZZARD",     58),
    (15,   63, "HYPER_BEAM",   54),
    (19,  202, "GIGA_DRAIN",   83),
    (22,   76, "SOLAR_BEAM",   19),
    (23,  231, "IRON_TAIL",    49),
    (24,   85, "THUNDERBOLT",  22),
    (25,   87, "THUNDER",      57),
    (26,   89, "EARTHQUAKE",   31),
    (28,   91, "DIG",          30),
    (29,   94, "PSYCHIC",      33),
    (30,  247, "SHADOW_BALL",  71),
    (31,  280, "BRICK_BREAK",  91),
    (35,   53, "FLAMETHROWER", 10),
    (36,  188, "SLUDGE_BOMB",  93),
    (38,  126, "FIRE_BLAST",   11),
    (39,  317, "ROCK_TOMB",    89),
    (40,  332, "AERIAL_ACE",   90),
    (44,  156, "REST",         60),
    (46,  168, "THIEF",        76),
    (47,  211, "STEEL_WING",   73),
    (101,  15, "CUT",          69),
    (102,  19, "FLY",          67),
    (103,  57, "SURF",         14),
    (104,  70, "STRENGTH",     68),
    (106, 249, "ROCK_SMASH",   70),
    (107, 127, "WATERFALL",    98),
]

api_to_bit = {api_id: bit for bit, (_, api_id, _, _) in enumerate(TMS)}
root = sys.argv[1]
masks = [0] * 387

with open(os.path.join(root, "pokemon_moves.csv")) as f:
    for row in csv.DictReader(f):
        pid = int(row["pokemon_id"])
        if pid < 1 or pid > 386:
            continue
        vg = int(row["version_group_id"])
        if vg not in (5, 6, 7):  # RS, Emerald, FRLG
            continue
        if int(row["pokemon_move_method_id"]) != 4:  # machine (TM/HM)
            continue
        mid = int(row["move_id"])
        bit = api_to_bit.get(mid)
        if bit is not None:
            masks[pid] |= (1 << bit)

# Sanity checks
assert masks[151] == (1 << len(TMS)) - 1, f"Mew should learn all {len(TMS)} TMs, got {bin(masks[151])}"
for no_tm in (10, 11, 13, 14, 129, 132, 201, 202, 265, 266, 268, 360):
    assert masks[no_tm] == 0, f"#{no_tm} should learn no TMs, got {hex(masks[no_tm])}"
# Ensure almost all other species have at least 1 TM
zeros = [i for i in range(1, 387) if masks[i] == 0]
assert len(zeros) <= 20, f"Unexpectedly many zero-TM species: {zeros}"

print("#pragma once")
print("// GENERERT av tools/gen_gen3_tm.py fra PokéAPI (Gen 3: RS/Emerald/FRLG) - ikke rediger for hånd.")
print("// Bit i = YELLOW_TMS[i] i pet.cpp. Ekte Gen 3 TM/HM-kompatibilitet for #1-#386.")
print("#include <stdint.h>")
print("#define YELLOW_TM_COUNT %d" % len(TMS))
print("static const uint32_t YELLOW_TM_MASK[387] = {")
for i in range(0, 387, 6):
    print("  " + ", ".join("0x%08X" % masks[j] for j in range(i, min(i + 6, 387))) + ",")
print("};")
