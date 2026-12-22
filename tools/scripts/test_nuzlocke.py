#!/usr/bin/env python3
"""Check the run file (save1.bin.run.ini) and the Nuzlocke bookkeeping: round trip, save sessions, the area state
for every battle result, the dupes clause and its reroll limit, the Graveyard box overflow, the setup screen's
config, and that areas (location names) group the maps they should."""

import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]

# Maps one area must cover: all of Mt. Coronet and both halves of Route 205 are one location name each.
GROUPS = {
    'LocationNames_Text_MtCoronet': r'MAP_HEADER_MT_CORONET_\w+',
    'LocationNames_Text_Route205': r'MAP_HEADER_ROUTE_205_(NORTH|SOUTH)',
    'LocationNames_Text_EternaForest': r'MAP_HEADER_ETERNA_FOREST',
    'LocationNames_Text_GreatMarsh': r'MAP_HEADER_GREAT_MARSH_\w+',
}


def check_areas(build):
    labels = dict(re.findall(r'\[(MAP_HEADER_\w+)\] = \{.*?\.mapLabelTextID = (\w+)',
                             (ROOT / 'include/data/map_headers.h').read_text(), re.S))
    for label, pattern in GROUPS.items():
        maps = [m for m in labels if re.fullmatch(pattern, m)]
        assert maps, f'no maps match {pattern}'
        wrong = [m for m in maps if labels[m] != label]
        assert not wrong, f'{wrong} are not {label}'
    ids = dict(re.findall(r'#define (LocationNames_Text_\w+) (\d+)',
                          (build / 'res/text/bank/location_names.h').read_text()))
    run_area_count = int(re.search(r'#define RUN_AREA_COUNT\s+(\d+)',
                                   (ROOT / 'include/port/gameplay/run_config.h').read_text()).group(1))
    assert max(int(v) for v in ids.values()) < run_area_count, 'a location name ID is past RUN_AREA_COUNT'
    return len(labels)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    build = parser.parse_args().build.resolve()

    maps = check_areas(build)

    commands = json.loads((build / 'compile_commands.json').read_text())
    entry = next(c for c in commands if c['file'].endswith('/src/port/gameplay/run_config.c'))
    flags = shlex.split(entry['command'])
    flags = flags[:flags.index('-MD')]
    with tempfile.TemporaryDirectory(prefix='nuzlocke-') as directory:
        executable = Path(directory) / 'test'
        subprocess.run(flags + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections',
                                str(ROOT / 'tools/scripts/nuzlocke_test.c'),
                                str(ROOT / 'src/port/gameplay/run_config.c'),
                                str(ROOT / 'src/port/gameplay/world_seed.c'),
                                str(ROOT / 'src/port/gameplay/gameplay_config.c'),
                                str(ROOT / 'src/port/assets/file_commit.c'),
                                str(ROOT / 'subprojects/libntr/libraries/sim/src/config/ini.c'),
                                str(ROOT / 'subprojects/libntr/libraries/sim/src/config/config_check.c'),
                                '-Wl,--gc-sections', '-o', str(executable)], cwd=build, check=True)
        print(subprocess.run([str(executable)], cwd=directory, check=True, capture_output=True,
                             text=True).stdout.strip())
    print(f'Nuzlocke areas: {maps} map headers, groups checked.')


if __name__ == '__main__':
    main()
