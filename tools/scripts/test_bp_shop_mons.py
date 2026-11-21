#!/usr/bin/env python3
"""Check the bpShop* Pokemon lists: the expected species, no duplicates, and no legendary or mythical that
Platinum already offers through a wild table or a script battle or gift."""

import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
GROUPS = {
    0: "BULBASAUR CHARMANDER SQUIRTLE CHIKORITA CYNDAQUIL TOTODILE TREECKO TORCHIC MUDKIP TURTWIG CHIMCHAR PIPLUP",
    1: "MEWTWO RAIKOU ENTEI SUICUNE LUGIA HO_OH LATIAS LATIOS KYOGRE GROUDON RAYQUAZA",
    2: "MEW CELEBI JIRACHI DEOXYS MANAPHY",
}
# Script commands that hand out or start a battle with a species
OBTAIN = re.compile(r"^\s*(GivePokemon|GiveEgg|StartLegendaryBattle|StartGiratinaOriginBattle|StartWildBattle\w*|StartFatefulEncounter)\s+(SPECIES_\w+)", re.M)


def wild_species(value):
    if isinstance(value, dict):
        return set().union(set(), *(wild_species(v) for v in value.values()))
    if isinstance(value, list):
        return set().union(set(), *(wild_species(v) for v in value))
    return {value} if isinstance(value, str) and value.startswith("SPECIES_") else set()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build_linux")
    build = parser.parse_args().build.resolve()

    commands = json.loads((build / "compile_commands.json").read_text())
    entry = next(c for c in commands if c["file"].endswith("/src/port/gameplay/bp_shop_mons.c"))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    with tempfile.TemporaryDirectory(prefix="bp-shop-mons-") as directory:
        executable = Path(directory) / "test"
        subprocess.run(flags + ["-UNDEBUG", str(ROOT / "tools/scripts/bp_shop_mons_test.c"), "-o", str(executable)], cwd=build, check=True)
        output = subprocess.run([str(executable)], check=True, capture_output=True, text=True).stdout

    names = {int(v): k for k, v in re.findall(r"#define (SPECIES_\w+)\s+(\d+)", (build / "generated/species.h").read_text())}
    sold = {}
    for line in output.split("\n"):
        if line:
            group, species = map(int, line.split())
            sold.setdefault(group, []).append(names[species])
    for group, expected in GROUPS.items():
        assert sold[group] == [f"SPECIES_{s}" for s in expected.split()], (group, sold[group])
    every = [s for group in sold.values() for s in group]
    assert len(every) == len(set(every)), "a species is sold twice"

    wild = set().union(*(wild_species(json.loads(p.read_text())) for p in (ROOT / "res/field/encounters").glob("*.json")))
    scripted = {m.group(2) for p in (ROOT / "res/field/scripts").glob("*.s") for m in OBTAIN.finditer(p.read_text())}
    for species in sold[1] + sold[2]:
        assert species not in wild, f"{species} has a wild slot"
        assert species not in scripted, f"{species} is given or fought in a script"
    print(f"BP shop Pokemon: {len(every)} species in {len(sold)} groups checked.")


if __name__ == "__main__":
    main()
