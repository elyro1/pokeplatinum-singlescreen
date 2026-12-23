#!/usr/bin/env python3
"""Generate the species table of the living overworld (the Living world setting).

Per species: how it reacts to the player, when it is awake and whether it lives in herds. The lists below are choices by hand; everything
not listed follows its type. Writes src/port/gameplay/wild_behavior_data.h; --check only compares.
"""

import argparse
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "src/port/gameplay/wild_behavior_data.h"

# Run for cover when the player comes close.
TIMID = """
PIDGEY RATTATA PICHU PIKACHU NIDORAN_F NIDORAN_M CLEFFA CLEFAIRY CLEFABLE VULPIX IGGLYBUFF JIGGLYPUFF VENONAT DIGLETT
MEOWTH ABRA KADABRA PONYTA CHANSEY HAPPINY BLISSEY EEVEE DITTO SENTRET FURRET HOOTHOOT LEDYBA TOGEPI TOGETIC NATU MAREEP
AZURILL MARILL HOPPIP SKIPLOOM JUMPLUFF AIPOM SUNKERN WOOPER DUNSPARCE SNUBBULL SWINUB PHANPY STANTLER SMOOCHUM
ZIGZAGOON WURMPLE BEAUTIFLY TAILLOW WINGULL RALTS KIRLIA SURSKIT MASQUERAIN SHROOMISH NINCADA WHISMUR SKITTY PLUSLE MINUN
VOLBEAT ILLUMISE SPINDA SWABLU CHINGLING CHIMECHO WYNAUT SNORUNT FEEBAS LUVDISC STARLY KRICKETOT BURMY MOTHIM
COMBEE PACHIRISU CHERUBI CHERRIM SHELLOS BUDEW BUNEARY DRIFLOON GLAMEOW BONSLY MIME_JR CHATOT RIOLU FINNEON MANTYKE SNOVER
""".split()

# Chase a player they notice.
AGGRESSIVE = """
BEEDRILL FEAROW ARBOK NIDORINO NIDOQUEEN NIDOKING GOLBAT CROBAT PERSIAN MANKEY PRIMEAPE MACHAMP TENTACRUEL GENGAR
STEELIX RHYHORN RHYDON RHYPERIOR SCYTHER SCIZOR PINSIR ELECTABUZZ ELECTIVIRE MAGMAR MAGMORTAR TAUROS GYARADOS AERODACTYL
GRANBULL URSARING SNEASEL WEAVILE HOUNDOUR HOUNDOOM GLIGAR GLISCOR OCTILLERY TYRANITAR
MIGHTYENA VIGOROTH HARIYAMA MANECTRIC CARVANHA SHARPEDO CACTURNE ZANGOOSE SEVIPER CRAWDAUNT BANETTE ABSOL GLALIE
SALAMENCE METAGROSS STARAPTOR LUXIO LUXRAY RAMPARDOS VESPIQUEN FLOATZEL HONCHKROW PURUGLY SKUNTANK
GABITE GARCHOMP LUCARIO SKORUPI DRAPION TOXICROAK CARNIVINE ABOMASNOW MAMOSWINE DUSKNOIR FROSLASS GALLADE
""".split()

# Awake at dusk and at night, asleep by day.
NOCTURNAL = """
RATTATA RATICATE CLEFFA CLEFAIRY CLEFABLE ZUBAT GOLBAT CROBAT ODDISH GLOOM PARAS PARASECT VENONAT VENOMOTH MEOWTH PERSIAN
DROWZEE HYPNO CUBONE MAROWAK HOOTHOOT NOCTOWL SPINARAK ARIADOS WOOPER QUAGSIRE GLIGAR GLISCOR TEDDIURSA URSARING
POOCHYENA DUSTOX NINCADA VOLBEAT ILLUMISE CACNEA LUNATONE KRICKETOT KRICKETUNE STUNKY MISDREAVUS
""".split()

# Nap at any hour.
SLEEPY = "ABRA SNORLAX MUNCHLAX SLAKOTH SLAKING SLOWPOKE DROWZEE KOFFING GULPIN SPOINK HIPPOPOTAS".split()

# Live in herds, with their whole evolution line.
HERD_LINES = """
PIDGEY RATTATA SPEAROW SANDSHREW NIDORAN_F NIDORAN_M ODDISH PSYDUCK POLIWAG BELLSPROUT TENTACOOL PONYTA MAGNEMITE DODUO
SHELLDER KRABBY EXEGGCUTE HORSEA GOLDEEN STARYU TAUROS MAGIKARP LAPRAS SENTRET HOOTHOOT LEDYBA CHINCHOU PICHU CLEFFA MAREEP
AZURILL HOPPIP SUNKERN WOOPER GIRAFARIG SWINUB REMORAID MANTYKE HOUNDOUR PHANPY STANTLER MILTANK POOCHYENA ZIGZAGOON
LOTAD SEEDOT TAILLOW WINGULL RALTS SURSKIT MEDITITE ELECTRIKE CARVANHA WAILMER NUMEL SPHEAL SWABLU ARON BARBOACH
LUVDISC SNORUNT STARLY BIDOOF KRICKETOT SHINX BUDEW COMBEE PACHIRISU BUIZEL CHERUBI SHELLOS BUNEARY HIPPOPOTAS FINNEON SNOVER
""".split()

# Keep no hours: these types (water is always in motion, stone and metal don't tire).
RESTLESS_TYPES = {"TYPE_WATER", "TYPE_ROCK", "TYPE_STEEL", "TYPE_ICE"}
NIGHT_TYPES = {"TYPE_GHOST", "TYPE_DARK"}


def species_names():
    names = [line.strip() for line in (ROOT / "generated/species.txt").read_text().splitlines()]
    return [name[len("SPECIES_"):] for name in names[1:names.index("SPECIES_EGG")]]


def evolution_lines(names):
    """Each species' first form and its number of evolutions from there."""
    parent = {}
    for name in names:
        data = json.loads((ROOT / f"res/pokemon/{name.lower()}/data.json").read_text())
        for evolution in data.get("evolutions") or []:
            parent[evolution[-1][len("SPECIES_"):]] = name
    lines = {}
    for name in names:
        base, stage = name, 0
        while base in parent:
            base, stage = parent[base], stage + 1
        lines[name] = base, stage
    return lines


def rows():
    names = species_names()
    lines = evolution_lines(names)
    for name in HERD_LINES:
        assert lines[name] == (name, 0), f"HERD_LINES: {name} is not the first of its line"
    for label, group in (("TIMID", TIMID), ("AGGRESSIVE", AGGRESSIVE), ("NOCTURNAL", NOCTURNAL), ("SLEEPY", SLEEPY), ("HERD_LINES", HERD_LINES)):
        unknown = set(group) - set(names)
        assert not unknown, f"{label}: unknown species {sorted(unknown)}"
        assert len(group) == len(set(group)), f"{label}: listed twice {sorted(n for n in set(group) if group.count(n) > 1)}"
    assert not set(TIMID) & set(AGGRESSIVE), sorted(set(TIMID) & set(AGGRESSIVE))
    for name in names:
        types = set(json.loads((ROOT / f"res/pokemon/{name.lower()}/data.json").read_text())["types"])
        temper = "TIMID" if name in TIMID else "AGGRESSIVE" if name in AGGRESSIVE else "CALM"
        if name in SLEEPY:
            hours = "SLEEPY"
        elif name in NOCTURNAL or types & NIGHT_TYPES:
            hours = "NIGHT"
        elif types & RESTLESS_TYPES:
            hours = "ALWAYS"
        else:
            hours = "DAY"
        base, stage = lines[name]
        yield name, temper, hours, base, stage, base in HERD_LINES


def generate():
    lines = ["// Generated by tools/scripts/gen_wild_behavior.py; do not edit.", "",
             "static const WildBehavior sBehaviors[] = {"]
    lines += [f"    [SPECIES_{name}] = {{ WILD_TEMPER_{temper}, WILD_HOURS_{hours}, SPECIES_{base}, {stage}, {str(herd).upper()} }},"
              for name, temper, hours, base, stage, herd in rows()]
    return "\n".join(lines + ["};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail when the header is out of date")
    text = generate()
    if parser.parse_args().check:
        sys.exit(None if OUTPUT.read_text() == text else f"{OUTPUT} is out of date")
    OUTPUT.write_text(text)


if __name__ == "__main__":
    main()
