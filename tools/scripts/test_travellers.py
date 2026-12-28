#!/usr/bin/env python3
"""Check the travellers' timetable (docs/living_world.md), or print it: --at 2026-04-12T12:00."""
import argparse
import datetime
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/scripts'))

import gen_travellers  # noqa: E402

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
parser.add_argument('--at', type=datetime.datetime.fromisoformat, help='print who is on the road at that time')
args = parser.parse_args()
build = args.build.resolve()
if args.at is None:
    subprocess.run([sys.executable, gen_travellers.__file__, '--check'], check=True)
commands = json.loads((build / 'compile_commands.json').read_text())
flags = shlex.split(next(c for c in commands if c['file'].endswith('/port/gameplay/travellers.c'))['command'])
flags = flags[:flags.index('-MD')]
with tempfile.TemporaryDirectory(prefix='travellers-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags + ['-w', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', str(ROOT / 'tools/scripts/travellers_test.c'),
        str(ROOT / 'src/port/gameplay/travellers.c'), str(ROOT / 'src/port/gameplay/traveller_cast.c'), str(ROOT / 'src/map_object_move.c'), '-Wl,--gc-sections', '-o', str(executable)], cwd=build, check=True)
    when = [] if args.at is None else [str((args.at.date() - datetime.date(2000, 1, 1)).days), str(args.at.hour * 3600 + args.at.minute * 60 + args.at.second)]
    subprocess.run([str(executable), *when], check=True)
