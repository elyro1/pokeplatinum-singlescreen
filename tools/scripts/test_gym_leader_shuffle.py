#!/usr/bin/env python3
"""Check shuffledGymLeaders: the generated gym trainer table is current, the 64 teams have the planned
sizes and ace levels, every trainer ID gets a permutation, and only story leaders and gym trainers change."""

import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/scripts"))

import gen_gym_leader_shuffle  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build_linux")
    build = parser.parse_args().build.resolve()

    assert gen_gym_leader_shuffle.OUTPUT.read_text() == gen_gym_leader_shuffle.generate(), \
        "gym_leader_shuffle_trainers.h is out of date; run tools/scripts/gen_gym_leader_shuffle.py"

    commands = json.loads((build / "compile_commands.json").read_text())
    entry = next(c for c in commands if c["file"].endswith("/src/port/gameplay/gym_leader_shuffle.c"))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    with tempfile.TemporaryDirectory(prefix="gym-leader-shuffle-") as directory:
        executable = Path(directory) / "test"
        # gc-sections drops BuildParty, whose Pokemon and heap calls the test doesn't link.
        subprocess.run(flags + ["-UNDEBUG", "-ffunction-sections", "-fdata-sections", "-I" + str(ROOT / "src/port/gameplay"),
                                str(ROOT / "tools/scripts/gym_leader_shuffle_test.c"), "-Wl,--gc-sections", "-o", str(executable)],
                       cwd=build, check=True)
        output = subprocess.run([str(executable)], check=True, capture_output=True, text=True).stdout

    trainer_ids = {k: int(v) for k, v in re.findall(r"#define (TRAINER_\w+)\s+(\d+)", (build / "generated/trainers.h").read_text())}
    listed = [tuple(map(int, line.split())) for line in output.strip().splitlines()]
    expected = [(trainer_ids[name], gym) for gym, (_, script) in enumerate(gen_gym_leader_shuffle.GYMS)
                for name, _ in gen_gym_leader_shuffle.gym_trainers(script)]
    assert listed == expected, "the table doesn't hold each gym's trainers"
    print(f"Gym leader shuffle: 64 teams and {len(listed)} gym trainers checked.")


if __name__ == "__main__":
    main()
