#!/usr/bin/env python3
"""Check the travellers who battle (docs/living_world.md): their teams at every stage of the game, and that all get out."""
import argparse
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
args = parser.parse_args()
build = args.build.resolve()
subprocess.run([sys.executable, str(ROOT / 'tools/scripts/gen_traveller_cast.py'), '--check'], check=True)
commands = json.loads((build / 'compile_commands.json').read_text())
flags = shlex.split(next(c for c in commands if c['file'].endswith('/port/gameplay/traveller_cast.c'))['command'])
flags = flags[:flags.index('-MD')]
sources = ['tools/scripts/traveller_battles_test.c', 'src/port/gameplay/traveller_cast.c', 'src/port/gameplay/wild_randomizer.c',
    'src/port/gameplay/travellers.c', 'src/map_object_move.c']
with tempfile.TemporaryDirectory(prefix='traveller-battles-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags + ['-w', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', *(str(ROOT / source) for source in sources),
        '-Wl,--gc-sections', '-o', str(executable)], cwd=build, check=True)
    subprocess.run([str(executable)], check=True)
