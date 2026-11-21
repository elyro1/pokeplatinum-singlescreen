#!/usr/bin/env python3
"""Check missingWildSpecies against the retail encounter tables: each patched slot holds the expected
species, the replaced species stays reachable, and the added species had no wild slot before."""

import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
ENCOUNTERS = ROOT / "res/field/encounters"
KINDS = ["land", "day", "night", "surf"]
GBA_KEYS = ["ruby", "sapphire", "emerald", "firered", "leafgreen"]


def table_species(table):
    names = set()
    for key, value in table.items():
        if isinstance(value, list):
            for entry in value:
                if isinstance(entry, dict):
                    entry = entry.get("species")
                if isinstance(entry, str) and entry.startswith("SPECIES_") and entry != "SPECIES_NONE":
                    names.add(entry)
    return names


def slot(table, kind, index):
    if kind == "land":
        return table["land_encounters"][index]["species"]
    if kind == "surf":
        return table["surf_encounters"][index]["species"]
    return table[kind][index]


def set_slot(table, kind, index, species):
    if kind in ("land", "surf"):
        table[f"{kind}_encounters"][index]["species"] = species
    else:
        table[kind][index] = species


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build_linux")
    build = parser.parse_args().build.resolve()

    commands = json.loads((build / "compile_commands.json").read_text())
    entry = next(c for c in commands if c["file"].endswith("/src/port/gameplay/wild_species_patch.c"))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    with tempfile.TemporaryDirectory(prefix="wild-species-patch-") as directory:
        executable = Path(directory) / "test"
        subprocess.run(flags + ["-UNDEBUG", str(ROOT / "tools/scripts/wild_species_patch_test.c"), "-o", str(executable)], cwd=build, check=True)
        output = subprocess.run([str(executable)], check=True, capture_output=True, text=True).stdout

    species_names = {int(v): k for k, v in re.findall(r"#define (SPECIES_\w+)\s+(\d+)", (build / "generated/species.h").read_text())}
    archive_names = {int(v): k for k, v in re.findall(r"#define (encounters_\w+) (\d+)", (build / "res/field/encounters/pl_enc_data.naix").read_text())}
    tables = {path.stem: json.loads(path.read_text()) for path in ENCOUNTERS.glob("encounters_*.json")}
    retail_wild = set().union(*(table_species(t) for t in tables.values()))

    patched = {}
    added = set()
    for line in output.strip().splitlines():
        archive, kind, index, retail, species = map(int, line.split())
        name, kind, retail, species = archive_names[archive], KINDS[kind], species_names[retail], species_names[species]
        table = tables[name]
        assert slot(table, kind, index) == retail, f"{name} {kind}[{index}] is {slot(table, kind, index)}, not {retail}"
        assert species not in retail_wild, f"{species} already has a wild slot"
        assert not (name == "encounters_route_228" and kind == "land" and index in (8, 9)), "GBA pairs replace grass slots 8 and 9"
        patched.setdefault(name, json.loads(json.dumps(table)))
        set_slot(patched[name], kind, index, species)
        added.add(species)

    # Every replaced species still has a slot in its own table or in some other table.
    for name, table in patched.items():
        lost = table_species(tables[name]) - table_species(table)
        everywhere = set().union(*(table_species(patched.get(n, t)) for n, t in tables.items()))
        for species in lost:
            assert species in everywhere, f"{name} removes the last {species}"

    expected = {f"SPECIES_{s}" for s in "MURKROW MISDREAVUS STUNKY SKUNTANK GLAMEOW PURUGLY TRAPINCH VIBRAVA FLYGON CLAMPERL".split()}
    assert added == expected, added ^ expected
    print(f"Wild species patch: {len(output.strip().splitlines())} slots in {len(patched)} tables checked.")


if __name__ == "__main__":
    main()
