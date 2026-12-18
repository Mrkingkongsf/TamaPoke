#!/usr/bin/env python3
"""Genera moves_data.h: trekk Gen3/FireRed-aktig for firmware."""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from dex_data import DEX, TYPE2

TYPE_IDS = {
    'normal': 0, 'fuego': 1, 'agua': 2, 'planta': 3, 'electrico': 4,
    'hielo': 5, 'lucha': 6, 'veneno': 7, 'tierra': 8, 'psiquico': 9,
    'bicho': 10, 'roca': 11, 'fantasma': 12, 'dragon': 13, 'volador': 14,
    'acero': 15, 'siniestro': 16,
}

PHYS = {
    'normal', 'lucha', 'volador', 'veneno', 'tierra', 'roca', 'bicho',
    'fantasma', 'acero',
}
SPEC = {
    'fuego', 'agua', 'planta', 'electrico', 'psiquico', 'hielo', 'dragon',
    'siniestro',
}

# name, type, power, acc, pp, prio, effect
# effects: 0 none 1 burn 2 para 3 sleep 4 psn 5 atk- 6 def- 7 heal
#          8 recoil 9 multi 10 flinch 11 spa- 12 spd- 13 atk+ 14 spe+ 15 def+
MOVES = [
    ("TACKLE", "normal", 40, 100, 35, 0, 0),
    ("GROWL", "normal", 0, 100, 40, 0, 5),
    ("QUICK ATTACK", "normal", 40, 100, 30, 1, 0),
    ("BODY SLAM", "normal", 85, 100, 15, 0, 2),
    ("SCRATCH", "normal", 40, 100, 35, 0, 0),
    ("SLASH", "normal", 70, 100, 20, 0, 0),
    ("BITE", "siniestro", 60, 100, 25, 0, 10),
    ("LEER", "normal", 0, 100, 30, 0, 6),
    ("SPLASH", "normal", 0, 100, 40, 0, 0),
    ("EMBER", "fuego", 40, 100, 25, 0, 1),
    ("FLAMETHROWER", "fuego", 90, 100, 15, 0, 1),
    ("FIRE BLAST", "fuego", 110, 85, 5, 0, 1),
    ("WATER GUN", "agua", 40, 100, 25, 0, 0),
    ("BUBBLE", "agua", 20, 100, 30, 0, 0),
    ("SURF", "agua", 90, 100, 15, 0, 0),
    ("HYDRO PUMP", "agua", 110, 80, 5, 0, 0),
    ("VINE WHIP", "planta", 45, 100, 25, 0, 0),
    ("RAZOR LEAF", "planta", 55, 95, 25, 0, 0),
    ("MEGA DRAIN", "planta", 40, 100, 15, 0, 7),
    ("SOLAR BEAM", "planta", 120, 100, 10, 0, 0),
    ("SLEEP POWDER", "planta", 0, 75, 15, 0, 3),
    ("THUNDERSHOCK", "electrico", 40, 100, 30, 0, 2),
    ("THUNDERBOLT", "electrico", 90, 100, 15, 0, 2),
    ("THUNDER WAVE", "electrico", 0, 90, 20, 0, 2),
    ("POWDER SNOW", "hielo", 40, 100, 25, 0, 0),
    ("ICE BEAM", "hielo", 90, 100, 10, 0, 0),
    ("KARATE CHOP", "lucha", 50, 100, 25, 0, 0),
    ("SUBMISSION", "lucha", 80, 80, 20, 0, 8),
    ("POISON STING", "veneno", 15, 100, 35, 0, 4),
    ("SLUDGE", "veneno", 65, 100, 20, 0, 4),
    ("DIG", "tierra", 80, 100, 10, 0, 0),
    ("EARTHQUAKE", "tierra", 100, 100, 10, 0, 0),
    ("CONFUSION", "psiquico", 50, 100, 25, 0, 0),
    ("PSYCHIC", "psiquico", 90, 100, 10, 0, 12),
    ("HYPNOSIS", "psiquico", 0, 60, 20, 0, 3),
    ("RECOVER", "psiquico", 0, 100, 10, 0, 7),
    ("PIN MISSILE", "bicho", 25, 95, 20, 0, 9),
    ("TWINEEDLE", "bicho", 25, 100, 20, 0, 4),
    ("ROCK THROW", "roca", 50, 90, 15, 0, 0),
    ("ROCK SLIDE", "roca", 75, 90, 10, 0, 10),
    ("LICK", "fantasma", 30, 100, 30, 0, 2),
    ("NIGHT SHADE", "fantasma", 1, 100, 15, 0, 0),
    ("TWISTER", "dragon", 40, 100, 20, 0, 10),
    ("DRAGON RAGE", "dragon", 1, 100, 10, 0, 0),
    ("GUST", "volador", 40, 100, 35, 0, 0),
    ("WING ATTACK", "volador", 60, 100, 35, 0, 0),
    ("PECK", "volador", 35, 100, 35, 0, 0),
    ("DRILL PECK", "volador", 80, 100, 20, 0, 0),
    ("METAL CLAW", "acero", 50, 95, 35, 0, 0),
    ("IRON TAIL", "acero", 100, 75, 15, 0, 6),
    ("CRUNCH", "siniestro", 80, 100, 15, 0, 12),
    ("PURSUIT", "siniestro", 40, 100, 20, 0, 0),
    # expanded FR-ish kit
    ("TAKE DOWN", "normal", 90, 85, 20, 0, 8),
    ("DOUBLE-EDGE", "normal", 120, 100, 15, 0, 8),
    ("HYPER BEAM", "normal", 150, 90, 5, 0, 0),
    ("SWORDS DANCE", "normal", 0, 100, 30, 0, 13),
    ("AGILITY", "psiquico", 0, 100, 30, 0, 14),
    ("THUNDER", "electrico", 120, 70, 10, 0, 2),
    ("BLIZZARD", "hielo", 120, 70, 5, 0, 0),
    ("SEISMIC TOSS", "lucha", 1, 100, 20, 0, 0),
    ("REST", "psiquico", 0, 100, 10, 0, 7),
    ("SCREECH", "normal", 0, 85, 40, 0, 6),
    ("HARDEN", "normal", 0, 100, 30, 0, 15),
    ("WITHDRAW", "agua", 0, 100, 40, 0, 15),
    ("BUBBLEBEAM", "agua", 65, 100, 20, 0, 0),
    ("AURORA BEAM", "hielo", 65, 100, 20, 0, 5),
    ("MEGA KICK", "normal", 120, 75, 5, 0, 0),
    ("FLY", "volador", 90, 95, 15, 0, 0),
    ("STRENGTH", "normal", 80, 100, 15, 0, 0),
    ("CUT", "normal", 50, 95, 30, 0, 0),
    ("ROCK SMASH", "lucha", 40, 100, 15, 0, 6),
    ("SHADOW BALL", "fantasma", 80, 100, 15, 0, 12),
    ("STRUGGLE", "normal", 50, 100, 1, 0, 8),
]

# index helpers after list built
IDX = {m[0]: i for i, m in enumerate(MOVES)}
STRUGGLE_I = IDX["STRUGGLE"]

STAB = {
    0: (IDX["TACKLE"], IDX["BODY SLAM"]),
    1: (IDX["EMBER"], IDX["FLAMETHROWER"]),
    2: (IDX["WATER GUN"], IDX["SURF"]),
    3: (IDX["VINE WHIP"], IDX["RAZOR LEAF"]),
    4: (IDX["THUNDERSHOCK"], IDX["THUNDERBOLT"]),
    5: (IDX["POWDER SNOW"], IDX["ICE BEAM"]),
    6: (IDX["KARATE CHOP"], IDX["SUBMISSION"]),
    7: (IDX["POISON STING"], IDX["SLUDGE"]),
    8: (IDX["DIG"], IDX["EARTHQUAKE"]),
    9: (IDX["CONFUSION"], IDX["PSYCHIC"]),
    10: (IDX["PIN MISSILE"], IDX["TWINEEDLE"]),
    11: (IDX["ROCK THROW"], IDX["ROCK SLIDE"]),
    12: (IDX["LICK"], IDX["SHADOW BALL"]),
    13: (IDX["TWISTER"], IDX["DRAGON RAGE"]),
    14: (IDX["GUST"], IDX["WING ATTACK"]),
    15: (IDX["METAL CLAW"], IDX["IRON TAIL"]),
    16: (IDX["BITE"], IDX["CRUNCH"]),
}

# FireRed-leaning learnsets for key species (level, move_index)
EXTRAS = {
    # starters
    1: [(1, IDX["TACKLE"]), (1, IDX["GROWL"]), (7, IDX["VINE WHIP"]),
        (13, IDX["SLEEP POWDER"]), (20, IDX["RAZOR LEAF"]), (27, IDX["MEGA DRAIN"]),
        (34, IDX["GROWL"]), (41, IDX["SOLAR BEAM"])],
    2: [(1, IDX["TACKLE"]), (1, IDX["GROWL"]), (7, IDX["VINE WHIP"]),
        (13, IDX["SLEEP POWDER"]), (22, IDX["RAZOR LEAF"]), (30, IDX["MEGA DRAIN"]),
        (38, IDX["SOLAR BEAM"])],
    3: [(1, IDX["VINE WHIP"]), (1, IDX["SLEEP POWDER"]), (1, IDX["RAZOR LEAF"]),
        (22, IDX["MEGA DRAIN"]), (41, IDX["SOLAR BEAM"]), (50, IDX["BODY SLAM"])],
    4: [(1, IDX["SCRATCH"]), (1, IDX["GROWL"]), (7, IDX["EMBER"]),
        (13, IDX["LEER"]), (19, IDX["BITE"]),
        (25, IDX["SLASH"]), (31, IDX["FLAMETHROWER"]), (37, IDX["FIRE BLAST"])],
    5: [(1, IDX["SCRATCH"]), (1, IDX["EMBER"]), (13, IDX["LEER"]),
        (20, IDX["BITE"]), (27, IDX["SLASH"]), (34, IDX["FLAMETHROWER"]),
        (41, IDX["FIRE BLAST"])],
    6: [(1, IDX["SCRATCH"]), (1, IDX["EMBER"]), (1, IDX["WING ATTACK"]),
        (20, IDX["BITE"]), (27, IDX["SLASH"]), (34, IDX["FLAMETHROWER"]),
        (36, IDX["WING ATTACK"]), (44, IDX["FIRE BLAST"]), (54, IDX["FLY"])],
    7: [(1, IDX["TACKLE"]), (1, IDX["LEER"]),
        (7, IDX["BUBBLE"]), (13, IDX["WATER GUN"]), (19, IDX["BITE"]),
        (25, IDX["BUBBLEBEAM"]), (31, IDX["WITHDRAW"]), (37, IDX["SURF"]),
        (43, IDX["HYDRO PUMP"])],
    8: [(1, IDX["TACKLE"]), (1, IDX["BUBBLE"]), (13, IDX["WATER GUN"]),
        (20, IDX["BITE"]), (27, IDX["BUBBLEBEAM"]), (35, IDX["SURF"]),
        (42, IDX["HYDRO PUMP"])],
    9: [(1, IDX["WATER GUN"]), (1, IDX["BITE"]), (1, IDX["BUBBLEBEAM"]),
        (28, IDX["SURF"]), (42, IDX["HYDRO PUMP"]), (52, IDX["BODY SLAM"])],
    # Pikachu line
    25: [(1, IDX["THUNDERSHOCK"]), (1, IDX["GROWL"]), (6, IDX["QUICK ATTACK"]),
         (8, IDX["THUNDER WAVE"]), (15, IDX["BODY SLAM"]),
         (20, IDX["AGILITY"]), (26, IDX["THUNDERBOLT"]), (33, IDX["THUNDER"]),
         (41, IDX["IRON TAIL"])],
    26: [(1, IDX["THUNDERSHOCK"]), (1, IDX["QUICK ATTACK"]), (1, IDX["THUNDERBOLT"]),
         (1, IDX["THUNDER"])],
    # Abra line
    63: [(1, IDX["CONFUSION"])],
    64: [(1, IDX["CONFUSION"]), (16, IDX["CONFUSION"]), (20, IDX["PSYCHIC"]),
         (27, IDX["RECOVER"]), (38, IDX["PSYCHIC"])],
    65: [(1, IDX["CONFUSION"]), (1, IDX["PSYCHIC"]), (1, IDX["RECOVER"]),
         (20, IDX["PSYCHIC"]), (33, IDX["RECOVER"]), (42, IDX["PSYCHIC"])],
    # Machop
    66: [(1, IDX["KARATE CHOP"]), (1, IDX["LEER"]), (13, IDX["KARATE CHOP"]),
         (20, IDX["SEISMIC TOSS"]), (25, IDX["SUBMISSION"]), (34, IDX["ROCK SMASH"]),
         (43, IDX["STRENGTH"])],
    67: [(1, IDX["KARATE CHOP"]), (1, IDX["SEISMIC TOSS"]), (25, IDX["SUBMISSION"]),
         (36, IDX["STRENGTH"])],
    68: [(1, IDX["KARATE CHOP"]), (1, IDX["SUBMISSION"]), (1, IDX["STRENGTH"]),
         (36, IDX["ROCK SMASH"])],
    # Gastly line
    92: [(1, IDX["LICK"]), (1, IDX["HYPNOSIS"]), (13, IDX["NIGHT SHADE"]),
         (21, IDX["SHADOW BALL"]), (28, IDX["HYPNOSIS"]), (33, IDX["SHADOW BALL"])],
    93: [(1, IDX["LICK"]), (1, IDX["HYPNOSIS"]), (1, IDX["NIGHT SHADE"]),
         (21, IDX["SHADOW BALL"]), (31, IDX["SHADOW BALL"])],
    94: [(1, IDX["LICK"]), (1, IDX["HYPNOSIS"]), (1, IDX["NIGHT SHADE"]),
         (1, IDX["SHADOW BALL"]), (31, IDX["SHADOW BALL"]), (45, IDX["PSYCHIC"])],
    # Magnemite
    81: [(1, IDX["TACKLE"]), (1, IDX["THUNDERSHOCK"]), (11, IDX["THUNDER WAVE"]),
         (16, IDX["METAL CLAW"]), (21, IDX["THUNDERBOLT"]), (32, IDX["IRON TAIL"]),
         (38, IDX["THUNDER"])],
    82: [(1, IDX["THUNDERSHOCK"]), (1, IDX["THUNDER WAVE"]), (1, IDX["METAL CLAW"]),
         (21, IDX["THUNDERBOLT"]), (35, IDX["IRON TAIL"]), (44, IDX["THUNDER"])],
    # Magikarp / Gyarados
    129: [(1, IDX["SPLASH"]), (15, IDX["TACKLE"])],
    130: [(1, IDX["BITE"]), (1, IDX["LEER"]), (20, IDX["TWISTER"]),
          (25, IDX["DRAGON RAGE"]), (30, IDX["CRUNCH"]), (35, IDX["HYDRO PUMP"]),
          (40, IDX["HYPER BEAM"]), (45, IDX["SURF"])],
    # Eevee
    133: [(1, IDX["TACKLE"]), (1, IDX["GROWL"]),
          (8, IDX["QUICK ATTACK"]), (16, IDX["BITE"]), (23, IDX["TAKE DOWN"]),
          (30, IDX["BODY SLAM"])],
    134: [(1, IDX["TACKLE"]), (1, IDX["WATER GUN"]), (8, IDX["QUICK ATTACK"]),
          (16, IDX["BUBBLEBEAM"]), (30, IDX["AURORA BEAM"]), (36, IDX["SURF"]),
          (42, IDX["HYDRO PUMP"])],
    135: [(1, IDX["TACKLE"]), (1, IDX["THUNDERSHOCK"]), (8, IDX["QUICK ATTACK"]),
          (16, IDX["THUNDER WAVE"]), (30, IDX["THUNDERBOLT"]), (36, IDX["AGILITY"]),
          (42, IDX["THUNDER"])],
    136: [(1, IDX["TACKLE"]), (1, IDX["EMBER"]), (8, IDX["QUICK ATTACK"]),
          (16, IDX["BITE"]), (30, IDX["FLAMETHROWER"]), (36, IDX["FIRE BLAST"]),
          (42, IDX["TAKE DOWN"])],
    # legends / late
    144: [(1, IDX["GUST"]), (1, IDX["POWDER SNOW"]), (13, IDX["ICE BEAM"]),
          (25, IDX["AGILITY"]), (37, IDX["BLIZZARD"]), (49, IDX["FLY"])],
    145: [(1, IDX["PECK"]), (1, IDX["THUNDERSHOCK"]), (13, IDX["THUNDER WAVE"]),
          (25, IDX["AGILITY"]), (37, IDX["THUNDERBOLT"]), (49, IDX["THUNDER"]),
          (55, IDX["DRILL PECK"])],
    146: [(1, IDX["WING ATTACK"]), (1, IDX["EMBER"]), (13, IDX["FIRE BLAST"]),
          (25, IDX["AGILITY"]), (37, IDX["FLAMETHROWER"]), (49, IDX["FLY"])],
    149: [(1, IDX["TWISTER"]), (1, IDX["THUNDER WAVE"]), (1, IDX["WING ATTACK"]),
          (20, IDX["DRAGON RAGE"]), (30, IDX["AGILITY"]), (40, IDX["HYPER BEAM"]),
          (50, IDX["FLY"])],
    150: [(1, IDX["CONFUSION"]), (1, IDX["SWORDS DANCE"]),
          (11, IDX["PSYCHIC"]), (22, IDX["RECOVER"]), (33, IDX["PSYCHIC"]),
          (44, IDX["SHADOW BALL"]), (55, IDX["HYPER BEAM"])],
    151: [(1, IDX["TACKLE"]), (10, IDX["MEGA DRAIN"]),
          (20, IDX["PSYCHIC"]), (30, IDX["RECOVER"]),
          (40, IDX["PSYCHIC"]), (50, IDX["HYPER BEAM"])],
}


def category(typ, pwr):
    if pwr == 0:
        return 2
    if typ in PHYS:
        return 0
    if typ in SPEC:
        return 1
    return 2


def learnset(num, typ, t2):
    if num in EXTRAS:
        return EXTRAS[num]
    tid = TYPE_IDS[typ]
    w, s = STAB[tid]
    moves = [(1, IDX["TACKLE"]), (1, IDX["GROWL"]), (6, w), (12, IDX["LEER"]), (18, s)]
    if t2 is not None and t2 in TYPE_IDS:
        w2, s2 = STAB[TYPE_IDS[t2]]
        moves += [(8, w2), (24, s2)]
    if num == 129:
        return [(1, IDX["SPLASH"]), (15, IDX["TACKLE"])]
    return sorted(moves, key=lambda x: (x[0], x[1]))


def main():
    lines = []
    lines.append("#pragma once\n#include <stdint.h>\n\n")
    lines.append("// GENERADO por tools/gen_moves.py — no editar a mano\n\n")
    lines.append(
        "enum : uint8_t {\n"
        "  EFF_HEAL = 7, EFF_RECOIL = 8, EFF_MULTI = 9, EFF_FLINCH = 10,\n"
        "  EFF_SPA_DOWN = 11, EFF_SPD_DOWN = 12, EFF_ATK_UP = 13, EFF_SPE_UP = 14,\n"
        "  EFF_DEF_UP = 15\n"
        "};\n"
        "enum : uint8_t { CAT_PHYS = 0, CAT_SPEC = 1, CAT_STATUS = 2 };\n\n"
        f"#define MOVE_STRUGGLE {STRUGGLE_I}\n\n"
    )
    lines.append("static const MoveDef MOVE_TBL[] = {\n")
    for name, typ, pwr, acc, pp, prio, eff in MOVES:
        tid = TYPE_IDS[typ]
        cat = category(typ, pwr)
        lines.append(
            f'  {{ "{name}", {tid}, {pwr}, {acc}, {pp}, {prio}, {eff}, {cat} }},\n')
    lines.append("};\n")
    lines.append(f"#define MOVE_COUNT {len(MOVES)}\n\n")

    lv_all, mv_all, offs = [], [], [0]
    for num, slug, display, typ, evo, lvl in DEX:
        ls = learnset(num, typ, TYPE2.get(num))
        for lv, mid in ls:
            lv_all.append(lv)
            mv_all.append(mid)
        offs.append(len(lv_all))

    def dump_u8(name, arr):
        lines.append(f"static const uint8_t {name}[] = {{\n")
        for i in range(0, len(arr), 16):
            chunk = ", ".join(str(x) for x in arr[i:i + 16])
            lines.append(f"  {chunk},\n")
        lines.append("};\n\n")

    def dump_u16(name, arr):
        lines.append(f"static const uint16_t {name}[] = {{\n")
        for i in range(0, len(arr), 12):
            chunk = ", ".join(str(x) for x in arr[i:i + 12])
            lines.append(f"  {chunk},\n")
        lines.append("};\n\n")

    dump_u8("LEARN_LV", lv_all)
    dump_u8("LEARN_MV", mv_all)
    dump_u16("LEARN_OFF", offs)

    path = os.path.join(os.path.dirname(__file__), "..", "moves_data.h")
    open(path, "w").write("".join(lines))
    print(f"guardado {path} ({len(MOVES)} moves, struggle={STRUGGLE_I}, {len(lv_all)} learn)")


if __name__ == "__main__":
    main()
