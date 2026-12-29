#!/usr/bin/env python3
"""Check social interactions with the test bridge and a copy of save 1."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def scene(build, location, clock, *steps, sixty=False):
    with tempfile.TemporaryDirectory(prefix='social-') as directory:
        subprocess.run([sys.executable, str(ROOT / 'tools/scripts/scene.py'), '--build', str(build),
                        '--out', directory, '--strict-config', '--no-bw2', '--map', location,
                        '--clock', '2026-04-12T' + clock, '--env', 'PLATINUM_DEBUG_WEATHER=0',
                        '--set', 'sim.General.InternalResolutionScale=1', '--set', 'sim.General.WindowWidth=512',
                        '--set', 'sim.General.WindowHeight=384', '--set', 'prj.General.LocalScenes=false',
                        '--set', 'prj.General.RareWorldEvents=false',
                        '--set', f'prj.General.60Fps={str(sixty).lower()}', *steps], check=True)
        return {p.stem: json.loads(p.read_text())['state']['field'] for p in Path(directory).glob('*.json')}


def duet(build):
    shots = scene(build, '86:498:705', '18:31', '--dump', 'call=field+89', '--dump', 'reply=field+154',
                  '--dump', 'done=field+290', sixty=True)
    for name in ('call', 'reply', 'done'):
        field = shots[name]
        assert not field['busy']
        people = {row[0]: row for row in field['social']}
        left, right = people[8], people[4]
        assert left[1] == 0 and right[1] == 4  # Friendly and musical, throughout.
        if name == 'done':
            assert not left[2] and not right[2]
        else:
            assert left[2:5] == [3, 4, 3] and right[2:5] == [3, 8, 2]
            assert [left[5], right[5]] == ([0, 3] if name == 'call' else [3, 0])
            assert left[7] == -right[7] != 0


def passing(build):
    shots = scene(build, '3:176:781', '09:34', '--dump', 'hello=field+13', '--dump', 'gone=field+58')
    assert any(p[2:5] == [5, -1, 3] for p in shots['hello']['social'])
    # The angler keeps moving on schedule, even while looking at the player.
    assert any(w[4:6] == [175, 781] and w[7] == 42 for w in shots['hello']['travellers'])
    assert any(w[4:6] == [177, 777] and w[7] == 42 for w in shots['gone']['travellers'])


def talk(build):
    shots = scene(build, '132:693:606', '09:22', '--set', 'prj.General.TravellerBattles=false',
                  '--key', 'field+4:down:17', '--dump', 'hello=field+40', '--key', 'field+46:a',
                  '--dump', 'talk=field+101', '--expect', 'text~every shadow',
                  '--key', 'field+115:a', '--dump', 'after=field+170')
    assert any(p[1:6] == [3, 6, -1, 0, 4] for p in shots['hello']['social'])
    assert shots['talk']['busy'] and not shots['talk']['social']
    assert not shots['after']['busy']
    assert any(p[0] >= 0xFE00 and p[1:3] == [3, 0] for p in shots['after']['social'])


def disabled(build):
    shots = scene(build, '86:498:705', '18:31', '--set', 'prj.General.SocialInteractions=false',
                  '--dump', 'off=field+45')
    assert shots['off']['objects'] and not shots['off']['social']


if __name__ == '__main__':
    cases = {case.__name__: case for case in (duet, passing, talk, disabled)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--case', choices=cases)
    args = parser.parse_args()
    for name in ([args.case] if args.case else cases):
        cases[name](args.build.resolve())
        print(f'Social interactions {name} passed')
