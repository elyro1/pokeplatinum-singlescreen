#!/usr/bin/env python3
"""Check the living world's species table and rules (docs/living_world.md)."""
import argparse
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/scripts'))

import gen_wild_behavior  # noqa: E402

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
build = parser.parse_args().build.resolve()
assert gen_wild_behavior.OUTPUT.read_text() == gen_wild_behavior.generate(), \
    'wild_behavior_data.h is out of date; run tools/scripts/gen_wild_behavior.py'
commands = json.loads((build / 'compile_commands.json').read_text())
flags = shlex.split(next(c for c in commands if c['file'].endswith('/port/gameplay/wild_behavior.c'))['command'])
flags = flags[:flags.index('-MD')]
with tempfile.TemporaryDirectory(prefix='wild-behavior-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections', str(ROOT / 'tools/scripts/wild_behavior_test.c'),
        str(ROOT / 'src/port/gameplay/wild_behavior.c'), str(ROOT / 'src/port/gameplay/wild_herds.c'),
        str(ROOT / 'src/port/gameplay/wild_tracks.c'), str(ROOT / 'src/port/gameplay/wild_visitors.c'), '-Wl,--gc-sections', '-lm', '-o', str(executable)], cwd=build, check=True)
    subprocess.run([str(executable)], check=True)
