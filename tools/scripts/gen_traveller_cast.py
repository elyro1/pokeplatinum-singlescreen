#!/usr/bin/env python3
"""Generate the travellers who battle: their names, and the Pokémon each of them raises (docs/living_world.md).

Everybody has six families, in the order they join: the first one is theirs from the start and walks along, the second
comes early, the third is a surprise outside of their usual types, and the others are stronger. Veterans have a
pseudo-legendary family in the fourth place, and some of them a legendary Pokémon. Families are given by the first stage;
the game shows the stage that fits the level.

Writes src/port/gameplay/traveller_cast_data.h. --check only compares; --list prints the teams at some levels.
"""
import argparse
import json
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_wild_randomizer as species_data  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "src/port/gameplay/traveller_cast_data.h"
TEXT = ROOT / "res/text/travellers.json"

TEAM = 6
NAME_LENGTH = 7  # TRAINER_NAME_LEN
FAMILY_USES = 5  # Of all the people, so many at most have a family besides their first one.

# Sprite: trainer class, veteran, usual types
KINDS = {
    "HIKER": ("HIKER", False, "ROCK GROUND FIGHTING"),
    "JOGGER": ("JOGGER", False, "NORMAL FLYING ELECTRIC"),
    "POKEMON_BREEDER_M": ("BREEDER_MALE", False, "NORMAL GRASS FIRE"),
    "POKEMON_BREEDER_F": ("BREEDER_FEMALE", False, "NORMAL WATER GRASS"),
    "ACE_TRAINER_M": ("ACE_TRAINER_MALE", True, "ELECTRIC FIRE PSYCHIC FLYING FIGHTING"),
    "ACE_TRAINER_F": ("ACE_TRAINER_FEMALE", True, "WATER GRASS GHOST PSYCHIC ICE"),
    "COLLECTOR": ("COLLECTOR", True, "NORMAL PSYCHIC ELECTRIC GHOST"),
    "EXPERT_M": ("VETERAN", True, "FIGHTING PSYCHIC STEEL ROCK"),
    "POKEFAN_M": ("POKEFAN_MALE", False, "NORMAL ELECTRIC WATER"),
    "POKEFAN_F": ("POKEFAN_FEMALE", False, "NORMAL ELECTRIC GRASS"),
    "GENTLEMAN": ("GENTLEMAN", False, "NORMAL FIRE PSYCHIC"),
    "WORKER": ("WORKER", False, "STEEL ROCK FIGHTING ELECTRIC"),
    "RANCHER": ("RANCHER", False, "NORMAL GROUND FIRE"),
    "COWGIRL": ("COWGIRL", False, "NORMAL FIRE GROUND"),
    "PARASOL_LADY": ("PARASOL_LADY", False, "WATER GRASS"),
    "CAMPER": ("CAMPER", False, "FIRE GROUND BUG NORMAL"),
    "PICNICKER": ("PICNICKER", False, "GRASS ELECTRIC BUG NORMAL"),
    "YOUNGSTER": ("YOUNGSTER", False, "NORMAL FLYING POISON"),
    "LASS": ("LASS", False, "NORMAL GRASS PSYCHIC"),
    "FISHERMAN": ("FISHERMAN", False, "WATER"),
    "RUIN_MANIAC": ("RUIN_MANIAC", False, "GROUND ROCK STEEL GHOST"),
    "ARTIST": ("ARTIST", False, "PSYCHIC NORMAL GRASS"),
    "BLACK_BELT": ("BLACK_BELT", False, "FIGHTING"),
    "POLICEMAN": ("POLICEMAN", False, "FIRE ELECTRIC DARK FIGHTING"),
    "ACE_TRAINER_SNOW_M": ("ACE_TRAINER_SNOW_MALE", True, "ICE DARK STEEL"),
    "ACE_TRAINER_SNOW_F": ("ACE_TRAINER_SNOW_FEMALE", True, "ICE WATER GHOST"),
    "SKIER_M": ("SKIER_MALE", False, "ICE WATER"),
    "SKIER_F": ("SKIER_FEMALE", False, "ICE PSYCHIC WATER"),
}

# Sprite, name, the first family; for veterans a pseudo-legendary family, and maybe a legendary Pokémon
PEOPLE = [
    ("HIKER", "Bodo", "GEODUDE"), ("HIKER", "Magnus", "MACHOP"),
    ("JOGGER", "Lasse", "STARLY"), ("JOGGER", "Quincy", "PONYTA"),
    ("POKEMON_BREEDER_M", "Emil", "BUDEW"), ("POKEMON_BREEDER_M", "Otis", "BONSLY"),
    ("POKEMON_BREEDER_F", "Marit", "PACHIRISU"), ("POKEMON_BREEDER_F", "Tilda", "BUNEARY"),
    ("ACE_TRAINER_M", "Corvin", "SHINX", "BAGON", "ZAPDOS"), ("ACE_TRAINER_M", "Leandro", "ABRA", "LARVITAR", "RAIKOU"),
    ("ACE_TRAINER_M", "Yannick", "RIOLU", "GIBLE"),
    ("ACE_TRAINER_F", "Ilka", "BUDEW", "DRATINI", "SUICUNE"), ("ACE_TRAINER_F", "Ronja", "PONYTA", "BAGON", "MOLTRES"),
    ("ACE_TRAINER_F", "Selina", "BUIZEL", "BELDUM", "LATIAS"),
    ("COLLECTOR", "Fabio", "PIKACHU", "DRATINI", "ENTEI"), ("COLLECTOR", "Ignaz", "CLEFAIRY", "LARVITAR", "LATIOS"),
    ("COLLECTOR", "Percy", "EEVEE", "GIBLE"),
    ("EXPERT_M", "Anselm", "MEDITITE", "BELDUM", "REGISTEEL"), ("EXPERT_M", "Tadeo", "CHINGLING", "LARVITAR", "REGIROCK"),
    ("POKEFAN_M", "Bruno", "PIKACHU"), ("POKEFAN_M", "Kaspar", "PSYDUCK"),
    ("POKEFAN_F", "Doris", "PACHIRISU"), ("POKEFAN_F", "Wilma", "CLEFAIRY"),
    ("GENTLEMAN", "Alaric", "MEOWTH"), ("GENTLEMAN", "Casimir", "EEVEE"),
    ("WORKER", "Hanno", "MACHOP"), ("WORKER", "Mirko", "MAGNEMITE"),
    ("RANCHER", "Clem", "PONYTA"), ("RANCHER", "Wendell", "BIDOOF"),
    ("COWGIRL", "Dakota", "PONYTA"), ("COWGIRL", "Junia", "BUNEARY"),
    ("PARASOL_LADY", "Amelie", "SHELLOS"), ("PARASOL_LADY", "Odette", "CHERUBI"),
    ("CAMPER", "Finn", "SHINX"), ("CAMPER", "Nico", "AIPOM"),
    ("PICNICKER", "Leni", "BUDEW"), ("PICNICKER", "Pia", "PACHIRISU"),
    ("YOUNGSTER", "Mats", "STARLY"), ("YOUNGSTER", "Theo", "BIDOOF"),
    ("LASS", "Frieda", "BUNEARY"), ("LASS", "Nele", "GLAMEOW"),
    ("FISHERMAN", "Knut", "WOOPER"), ("FISHERMAN", "Raimund", "BUIZEL"),
    ("RUIN_MANIAC", "Balthus", "BRONZOR"), ("RUIN_MANIAC", "Egon", "GEODUDE"),
    ("ARTIST", "Matisse", "MIME_JR"), ("ARTIST", "Valerio", "AIPOM"),
    ("BLACK_BELT", "Goran", "CROAGUNK"), ("BLACK_BELT", "Kenta", "MACHOP"),
    ("POLICEMAN", "Rufus", "GROWLITHE"), ("POLICEMAN", "Viktor", "SHINX"),
    ("ACE_TRAINER_SNOW_M", "Joris", "SNEASEL", "BELDUM", "ARTICUNO"), ("ACE_TRAINER_SNOW_M", "Soren", "SNOVER", "GIBLE"),
    ("ACE_TRAINER_SNOW_F", "Freja", "SNORUNT", "DRATINI", "REGICE"), ("ACE_TRAINER_SNOW_F", "Yuna", "SWINUB", "BAGON"),
    ("SKIER_M", "Anders", "SWINUB"), ("SKIER_M", "Lukka", "SNEASEL"),
    ("SKIER_F", "Livia", "SNOVER"), ("SKIER_F", "Solveig", "SNORUNT"),
]

PSEUDO = {"DRATINI", "LARVITAR", "BAGON", "BELDUM", "GIBLE"}
# Too weak to be anybody's, too special, or without an attack for most of their life. Babies nobody would hatch for this.
LEFT_OUT = PSEUDO | {
    "FEEBAS", "MAGIKARP", "DITTO", "SMEARGLE", "WYNAUT", "WOBBUFFET", "ABRA", "CATERPIE", "WEEDLE", "WURMPLE", "NINCADA", "KRICKETOT", "BURMY",
    "SPIRITOMB", "ROTOM", "TYROGUE", "CASTFORM", "CHATOT", "LUVDISC", "DELIBIRD", "SLAKOTH", "SHUCKLE", "SPINDA", "PORYGON",
    "BULBASAUR", "CHARMANDER", "SQUIRTLE", "CHIKORITA", "CYNDAQUIL", "TOTODILE", "TREECKO", "TORCHIC", "MUDKIP",
    "TURTWIG", "CHIMCHAR", "PIPLUP", "OMANYTE", "KABUTO", "AERODACTYL", "LILEEP", "ANORITH", "CRANIDOS", "SHIELDON",
}
# For each place after the first: the first stage's strength at most, and the last stage's at least and at most. The strength is the sum of the base stats.
PLACES = [None, (340, 425, 510), (430, 450, 530), (480, 480, 540), (540, 485, 550), (540, 490, 560)]
SURPRISE = 2
PSEUDO_PLACE = 3


class Families:
    def __init__(self):
        self.data = {name[len("SPECIES_"):]: species_data.load(name) for name in species_data.species_names()}
        self.next = {name: self.evolutions(name) for name in self.data}
        evolved = {target for name in self.data for target, _, _ in self.next[name]}
        # Also what a baby grows into counts as evolved, so a family has one first stage.
        self.first = [name for name in self.data if name not in evolved and name not in species_data.EXCLUDED and name not in LEFT_OUT]

    def evolutions(self, name):
        found = []
        for evolution in self.data[name].get("evolutions", []):
            if evolution[0] != "EVO_NONE" and evolution[-1] != "SPECIES_NONE":
                up, _ = species_data.edge_levels(evolution[0], evolution[1] if len(evolution) == 3 else None)
                found.append((evolution[-1][len("SPECIES_"):], up, evolution[0] not in species_data.NO_UPWARD))
        return found

    def strength(self, name):
        return sum(self.data[name]["base_stats"].values())

    def last(self, name):
        """The last stage it reaches by itself; the first of several"""
        grown = [target for target, _, upward in self.next[name] if upward]
        return self.last(grown[0]) if grown else name

    def types(self, name):
        return {entry[len("TYPE_"):] for entry in self.data[name]["types"]}

    def at(self, name, level):
        grown = [target for target, up, upward in self.next[name] if upward and level >= up]
        return self.at(grown[0], level) if grown else name


def number(*parts):
    """A hash that never changes"""
    value = 2166136261
    for byte in "/".join(map(str, parts)).encode():
        value = (value ^ byte) * 16777619 & 0xFFFFFFFF
    value ^= value >> 15
    return value * 0x2C1B3C6D % (1 << 32) >> 8


def cast(families):
    uses = {}
    people = []
    for kind, name, first, *special in PEOPLE:
        _, veteran, usual = KINDS[kind]
        usual = set(usual.split())
        assert veteran == bool(special), name
        team = [first]
        for place in range(1, TEAM):
            if veteran and place == PSEUDO_PLACE:
                team.append(special[0])
                continue
            most, least_last, most_last = PLACES[place]
            fitting = []
            for family in families.first:
                last = families.last(family)
                known = {t for other in team if place != SURPRISE for t in families.types(families.last(other))}
                fits = bool(families.types(last) & usual)
                if families.strength(family) <= most and least_last <= families.strength(last) <= most_last and fits == (place != SURPRISE) \
                        and family not in team and last not in map(families.last, team) and uses.get(family, 0) < FAMILY_USES:
                    # Rather one that brings a new type
                    fitting.append((uses.get(family, 0) + (not families.types(last) - known), number(name, place, family), family))
            assert fitting, (name, place)
            family = min(fitting)[2]
            uses[family] = uses.get(family, 0) + 1
            team.append(family)
        people.append((kind, name, team, special[1] if len(special) > 1 else "NONE"))
    return people


def message(name):
    return f"Travellers_Text_Name{name}"


def generate(people):
    lines = ["// Generated by tools/scripts/gen_traveller_cast.py; do not edit.", "",
             "// Sprite, class, name, veteran, legendary Pokemon, and the families in the order they join", "static const TravellerPerson sPeople[] = {"]
    for kind, name, team, legendary in people:
        trainer_class, veteran, _ = KINDS[kind]
        species = ", ".join(f"SPECIES_{family}" for family in team)
        lines.append(f"    {{ OBJ_EVENT_GFX_{kind}, TRAINER_CLASS_{trainer_class}, {message(name)}, {'TRUE' if veteran else 'FALSE'}, SPECIES_{legendary}, {{ {species} }} }},")
    return "\n".join(lines + ["};", ""])


def check_names():
    """The names are messages of the travellers' text bank."""
    messages = {entry["id"]: entry["en_US"] for entry in json.loads(TEXT.read_text())["messages"]}
    names = [entry[1] for entry in PEOPLE]
    assert len(set(names)) == len(names)
    for name in names:
        assert len(name) <= NAME_LENGTH, name
        text = messages.get(message(name))
        assert ("".join(text) if isinstance(text, list) else text) == name, f"{TEXT.name} needs {message(name)}"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="fail if the committed table is out of date")
    parser.add_argument("--list", action="store_true", help="print everybody's team at some levels")
    args = parser.parse_args()
    families = Families()
    people = cast(families)
    if args.list:
        for kind, name, team, legendary in people:
            print(f"{KINDS[kind][0].title().replace('_', ' ')} {name}" + (f" ({legendary})" if legendary != "NONE" else ""))
            for level in (12, 35, 60):
                print(f"   {level}: " + ", ".join(families.at(family, level) for family in team).lower())
        return 0
    check_names()
    text = generate(people)
    if args.check:
        if OUTPUT.exists() and OUTPUT.read_text() == text:
            return 0
        print(f"{OUTPUT.relative_to(ROOT)} is out of date: run {Path(__file__).name}", file=sys.stderr)
        return 1
    OUTPUT.write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
