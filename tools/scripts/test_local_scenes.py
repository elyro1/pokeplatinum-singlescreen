#!/usr/bin/env python3
"""Check local scene schedules and walk their paths against the actual field maps."""
import argparse
import json
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile

from sinnoh_terrain import BRIDGES, ROOT, WATER, Terrain

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
build = parser.parse_args().build.resolve()
commands = json.loads((build / 'compile_commands.json').read_text())
source = ROOT / 'src/port/visuals/local_scene_schedule.c'
flags = shlex.split(next(c for c in commands if c['file'].endswith('/' + source.name))['command'])
terrain = Terrain()
maps = (ROOT / 'generated/map_headers.txt').read_text().split()
extra = {'MAP_HEADER_ETERNA_FOREST': '007', 'MAP_HEADER_BATTLE_FRONTIER': '256'}
places = {name for row in terrain.zones for name in row} - {'MAP_HEADER_EVERYWHERE'} | extra.keys()
with tempfile.TemporaryDirectory(prefix='local-scenes-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags[:flags.index('-MD')] + ['-UNDEBUG', str(ROOT / 'tools/scripts/local_scenes_test.c'),
        str(source), str(source.with_name('local_scene_places.c')), str(source.with_name('rare_events.c')),
        '-lm', '-o', str(executable)], cwd=build, check=True)
    ids = sorted(maps.index(name) for name in places)
    tiles = subprocess.check_output([executable, *map(str, ids)], text=True).splitlines()

extra['MAP_HEADER_OREBURGH_GATE_1F'] = '003'
matrices = {name: json.loads((ROOT / f'res/field/matrices/map_matrix_{number}.json').read_text())['maps']
            for name, number in extra.items()}
for line in tiles:
    header, x, z, water = map(int, line.split())
    place = maps[header]
    if place in matrices:
        chunk = matrices[place][z // 32][x // 32]
        data = (ROOT / f'res/field/maps/data/map_data_{chunk[4:]}.bin').read_bytes()
        assert not struct.unpack_from('<H', data, 16 + 2 * (z % 32 * 32 + x % 32))[0] & 0x8000, line
        continue
    assert terrain.zone(x, z) == place, line
    if water:
        assert terrain.behavior(x, z) in WATER, line
    elif place == 'MAP_HEADER_ROUTE_206':
        assert terrain.behavior(x, z) in BRIDGES, line
    else:
        assert terrain.is_open(x, z), line
    assert (x, z) not in terrain.warps and (x, z) not in terrain.triggers, line
print(f'local scenes: {len(places)} maps, three daily variants, rare discoveries and {len(set(tiles))} ground and water tiles passed')
