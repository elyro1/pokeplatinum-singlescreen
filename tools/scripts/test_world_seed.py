#!/usr/bin/env python3
"""Check the randomizer seeds: a seed still gives the world it always gave, share codes survive a round trip and
catch typos, published codes and daily worlds keep their meaning, and older saves keep the trainer ID as seed."""

import argparse
import json
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCES = ['src/port/gameplay/world_seed.c', 'src/port/gameplay/wild_randomizer.c',
           'src/port/gameplay/starter_randomizer.c', 'src/port/gameplay/gym_leader_shuffle.c',
           'src/port/gameplay/run_config.c', 'src/port/gameplay/gameplay_config.c', 'src/port/assets/file_commit.c',
           'subprojects/libntr/libraries/sim/src/config/ini.c',
           'subprojects/libntr/libraries/sim/src/config/config_check.c']
# Seed 18472951 with everything on and a hard cap, and the world of 2026-12-22.
PUBLISHED = '1FY0-8SVZ-VGSS 17R1-6DZY-0NDZ'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    build = parser.parse_args().build.resolve()

    commands = json.loads((build / 'compile_commands.json').read_text())
    entry = next(c for c in commands if c['file'].endswith('/src/port/gameplay/world_seed.c'))
    flags = shlex.split(entry['command'])
    flags = flags[:flags.index('-MD')]
    with tempfile.TemporaryDirectory(prefix='world-seed-') as directory:
        executable = Path(directory) / 'test'
        # gc-sections drops the callers of game code the test doesn't link.
        subprocess.run(flags + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections',
                                str(ROOT / 'tools/scripts/world_seed_test.c'), *(str(ROOT / s) for s in SOURCES),
                                '-Wl,--gc-sections', '-o', str(executable)], cwd=build, check=True)
        output = subprocess.run([str(executable)], cwd=directory, check=True, stdout=subprocess.PIPE, text=True).stdout
    assert output.strip() == PUBLISHED, f'codes changed their meaning: {output.strip()}'
    print('World seeds: golden worlds, share codes, daily worlds and older saves checked.')


if __name__ == '__main__':
    main()
