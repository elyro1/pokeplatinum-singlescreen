#!/usr/bin/env python3
"""Check randomizedWildEncounters: the generated species table is current, every trainer ID gets a permutation of
the non-legendary species with similar base stat totals, fitted forms stay in the pool, and the early routes always
offer learners of the story HMs."""

import argparse
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/scripts"))

import gen_wild_randomizer  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build_linux")
    build = parser.parse_args().build.resolve()

    assert gen_wild_randomizer.OUTPUT.read_text() == gen_wild_randomizer.generate(), \
        "wild_randomizer_data.h is out of date; run tools/scripts/gen_wild_randomizer.py"

    commands = json.loads((build / "compile_commands.json").read_text())
    entry = next(c for c in commands if c["file"].endswith("/src/port/gameplay/wild_randomizer.c"))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    with tempfile.TemporaryDirectory(prefix="wild-randomizer-") as directory:
        executable = Path(directory) / "test"
        # gc-sections drops ApplyToTable's and the Pokedex helpers' unused callers.
        subprocess.run(flags + ["-UNDEBUG", "-ffunction-sections", "-fdata-sections", "-I" + str(ROOT / "src/port/gameplay"),
                                str(ROOT / "tools/scripts/wild_randomizer_test.c"), "-Wl,--gc-sections", "-o", str(executable)],
                       cwd=build, check=True)
        output = subprocess.run([str(executable)], check=True, stdout=subprocess.PIPE, text=True).stdout

    ids, within, total, worst = map(int, output.split())
    share = within / total
    assert share >= 0.99, f"only {share:.0%} of replacements are within 15% base stat total"
    # The HM repair may move a few species out to 25-70%.
    assert worst <= 70, f"a replacement is {worst}% off in base stat total"
    print(f"Wild randomizer: {ids} trainer IDs, {share:.1%} of replacements within 15% BST (worst {worst}%), HMs covered.")


if __name__ == "__main__":
    main()
