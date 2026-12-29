#!/usr/bin/env python3
"""Check where townspeople are, and when (docs/living_world.md), or print who is elsewhere: --at 2026-04-12T18:30."""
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

import gen_town_nights  # noqa: E402

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
parser.add_argument('--at', type=datetime.datetime.fromisoformat, help='print who is not at their usual place at that time')
args = parser.parse_args()
build = args.build.resolve()
assert gen_town_nights.OUTPUT.read_text() == gen_town_nights.generate(), \
    'town_nights_data.h is out of date; run tools/scripts/gen_town_nights.py'
commands = json.loads((build / 'compile_commands.json').read_text())
flags = shlex.split(next(c for c in commands if c['file'].endswith('/port/gameplay/town_nights.c'))['command'])
flags = flags[:flags.index('-MD')]
with tempfile.TemporaryDirectory(prefix='town-nights-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags + ['-w', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', str(ROOT / 'tools/scripts/town_nights_test.c'),
        str(ROOT / 'src/port/gameplay/town_nights.c'), str(ROOT / 'src/port/gameplay/people_social.c'),
        str(ROOT / 'src/port/gameplay/traveller_cast.c'), '-Wl,--gc-sections', '-o', str(executable)], cwd=build, check=True)
    when = [] if args.at is None else [str((args.at.date() - datetime.date(2000, 1, 1)).days), str(args.at.hour * 60 + args.at.minute)]
    subprocess.run([str(executable), *when], check=True)
