#!/usr/bin/env python3
"""Check the moving weather (docs/living_world.md), or print where it is: --at 2026-04-12T12:00.

--find storm lists times and maps in the days after --at that have that weather (rain, "heavy rain", storm, snow, "heavy snow", fog)."""
import argparse
from collections import defaultdict
import datetime
import json
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
parser.add_argument('--at', type=datetime.datetime.fromisoformat, help='print the weather on every map at that time')
parser.add_argument('--find', metavar='WEATHER')
args = parser.parse_args()
build = args.build.resolve()
maps = (ROOT / 'generated/map_headers.txt').read_text().split()
commands = json.loads((build / 'compile_commands.json').read_text())
flags = shlex.split(next(c for c in commands if c['file'].endswith('/port/gameplay/moving_weather.c'))['command'])
flags = flags[:flags.index('-MD')]


def run(*arguments):
    return subprocess.run([str(executable), *map(str, arguments)], check=True, capture_output=True, text=True).stdout


def weather_at(time):
    seconds = (time - time.replace(hour=0, minute=0, second=0)).seconds
    lines = run((time.date() - datetime.date(2000, 1, 1)).days, seconds).splitlines()
    return {maps[int(line.split()[0])].removeprefix('MAP_HEADER_'): line.split(maxsplit=1)[1] for line in lines}


with tempfile.TemporaryDirectory(prefix='moving-weather-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags + ['-w', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', str(ROOT / 'tools/scripts/moving_weather_test.c'),
        '-Wl,--gc-sections', '-o', str(executable)], cwd=build, check=True)
    if args.find:
        start = args.at or datetime.datetime.now().replace(minute=0, second=0, microsecond=0)
        for hour in range(24 * 14):
            time = start + datetime.timedelta(hours=hour)
            found = [name for name, weather in weather_at(time).items() if weather == args.find]
            if found:
                print(time.isoformat(timespec='minutes'), *found)
    elif args.at:
        for name, weather in weather_at(args.at).items():
            print(f'{name:28} {weather}')
    else:
        cells = defaultdict(list)
        for z, row in enumerate(json.loads((ROOT / 'res/field/matrices/map_matrix_000.json').read_text())['headers']):
            for x, name in enumerate(row):
                cells[name].append((x * 32 + 16, z * 32 + 16))
        for line in run(-1).splitlines():
            index, x, z = map(int, line.split())
            tiles = cells.get(maps[index])
            if tiles:
                middle = [sum(tile[axis] for tile in tiles) / len(tiles) for axis in (0, 1)]
                assert abs(middle[0] - x) <= 1 and abs(middle[1] - z) <= 1, f'{maps[index]} is at {middle}, not {x},{z}'
        subprocess.run([str(executable)], check=True)
