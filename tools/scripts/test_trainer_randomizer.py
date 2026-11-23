#!/usr/bin/env python3
"""Check randomizedTrainers: off changes nothing, leaders, the Elite Four and champions are excluded, and gym
trainers are left to the gym shuffle only while it is on."""

import argparse
import json
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build_linux")
    build = parser.parse_args().build.resolve()

    commands = json.loads((build / "compile_commands.json").read_text())
    entry = next(c for c in commands if c["file"].endswith("/src/port/gameplay/trainer_randomizer.c"))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    with tempfile.TemporaryDirectory(prefix="trainer-randomizer-") as directory:
        executable = Path(directory) / "test"
        subprocess.run(flags + ["-UNDEBUG", "-I" + str(ROOT / "src/port/gameplay"),
                                str(ROOT / "tools/scripts/trainer_randomizer_test.c"), "-o", str(executable)],
                       cwd=build, check=True)
        subprocess.run([str(executable)], check=True)
    print("Trainer randomizer: exclusions checked.")


if __name__ == "__main__":
    main()
