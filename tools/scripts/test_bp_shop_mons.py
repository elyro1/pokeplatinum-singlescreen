#!/usr/bin/env python3
"""Check the Pokemon the BP shop sells (bpShopStarters) and their prices."""

import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
STARTERS = ("BULBASAUR CHARMANDER SQUIRTLE CHIKORITA CYNDAQUIL TOTODILE TREECKO TORCHIC MUDKIP TURTWIG "
            "CHIMCHAR PIPLUP")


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
    sold = [names[int(line)] for line in output.split()]
    assert sold == [f"SPECIES_{s}" for s in STARTERS.split()], sold
    print(f"BP shop Pokemon: {len(sold)} species checked.")


if __name__ == "__main__":
    main()
