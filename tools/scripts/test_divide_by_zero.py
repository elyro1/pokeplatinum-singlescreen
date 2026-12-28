#!/usr/bin/env python3
"""Check battle divisions whose divisor can be 0: a DS lets them through, a PC ends the game."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CASES = {
    "SCRIPT": "/battle/battle_script.c",
    "CONTROLLER": "/battle/battle_controller.c",
    "AI": "/trainer_ai/trainer_ai.c",
    "DAMAGE": "/battle/battle_lib.c",
}


def run(case, build, commands, directory):
    entry = next(c for c in commands if c["file"].endswith(CASES[case]))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    executable = Path(directory) / case.lower()
    # Only what the test reaches has to link; the rest of the source file is dropped.
    subprocess.run(flags + ["-UNDEBUG", f"-DTEST_{case}", "-ffunction-sections", "-fdata-sections",
                            str(ROOT / "tools/scripts/divide_by_zero_test.c"),
                            "-Wl,--gc-sections", "-o", str(executable)], cwd=build, check=True)
    subprocess.run([str(executable)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build_linux")
    args = parser.parse_args()
    build = args.build.resolve()
    commands = json.loads((build / "compile_commands.json").read_text())
    with tempfile.TemporaryDirectory(prefix="divide-by-zero-") as directory:
        with ThreadPoolExecutor() as pool:
            list(pool.map(lambda case: run(case, build, commands, directory), CASES))


if __name__ == "__main__":
    main()
