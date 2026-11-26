#!/usr/bin/env python3
"""Exercise gameplay rule parsing, option metadata, BP pricing, vitamin EV boundaries, level caps, Feebas spots and berry growth."""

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
    args = parser.parse_args()
    build = args.build.resolve()
    commands = json.loads((build / "compile_commands.json").read_text())
    entry = next(c for c in commands if c["file"].endswith("/src/port/gameplay/gameplay_config.c"))
    flags = shlex.split(entry["command"])
    flags = flags[:flags.index("-MD")]
    with tempfile.TemporaryDirectory(prefix="gameplay-config-") as directory:
        executable = Path(directory) / "test"
        subprocess.run(flags + ["-UNDEBUG", "-ffunction-sections", "-fdata-sections",
                                str(ROOT / "tools/scripts/gameplay_config_test.c"),
                                str(ROOT / "src/port/gameplay/gameplay_config.c"),
                                str(ROOT / "src/port/gameplay/level_cap.c"),
                                str(ROOT / "src/port/gameplay/feebas_spots.c"),
                                str(ROOT / "subprojects/libntr/libraries/sim/src/config/ini.c"),
                                str(ROOT / "subprojects/libntr/libraries/sim/src/config/config_check.c"),
                                "-Wl,--gc-sections", "-o", str(executable)], cwd=build, check=True)
        subprocess.run([str(executable)], cwd=directory, check=True)

        berry = next(c for c in commands if c["file"].endswith("/src/berry_patches.c"))
        berry_flags = shlex.split(berry["command"])
        berry_flags = berry_flags[:berry_flags.index("-MD")]
        berry_executable = Path(directory) / "berry_test"
        subprocess.run(berry_flags + ["-UNDEBUG", "-ffunction-sections", "-fdata-sections",
                                      str(ROOT / "tools/scripts/berry_patches_test.c"),
                                      str(ROOT / "src/port/gameplay/gameplay_config.c"),
                                      str(ROOT / "src/port/gameplay/level_cap.c"),
                                      str(ROOT / "subprojects/libntr/libraries/sim/src/config/ini.c"),
                                      str(ROOT / "subprojects/libntr/libraries/sim/src/config/config_check.c"),
                                      "-Wl,--gc-sections", "-o", str(berry_executable)], cwd=build, check=True)
        subprocess.run([str(berry_executable)], cwd=directory, check=True)


if __name__ == "__main__":
    main()
