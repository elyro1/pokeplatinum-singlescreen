#!/usr/bin/env python3
"""Check ambient follower interactions in isolated scene runs with save 1 and BW2 sprites."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def scene(build, *steps, sixty=False):
    with tempfile.TemporaryDirectory(prefix='follower-world-') as directory:
        subprocess.run([sys.executable, str(ROOT / 'tools/scripts/scene.py'), '--build', str(build),
                        '--out', directory, '--strict-config', '--set', 'sim.General.InternalResolutionScale=1',
                        '--set', 'sim.General.WindowWidth=512', '--set', 'sim.General.WindowHeight=384',
                        '--set', f'prj.General.60Fps={str(sixty).lower()}', *steps], check=True)
        return {p.stem: json.loads(p.read_text())['state']['field'] for p in Path(directory).glob('*.json')}


def play(build):
    # Keep the Continue frame fixed so the herd spawns on the same tiles.
    boot = ['--no-boot']
    for frame in (30, 210, 240, 270, 300, 360, 390):
        boot.extend(['--key', f'{frame}:{"b" if frame == 390 else "a"}:1'])
    shots = scene(build, '--map', '344:232:748', '--clock', '2026-04-12T14:00', '--story', 'LEAD_SHINX=25',
                  '--set', 'prj.Cheats.DisableRandomEncounters=false', '--set', 'prj.Developer.OverworldEncounterCount=14',
                  '--env', 'PLATINUM_DEBUG_VISIBLE_WILD=403:5', '--env', 'PLATINUM_DEBUG_WEATHER=0',
                  *boot, '--key', 'field+4:down:6', '--dump', 'play=field+90', '--key', 'field+127:left:11',
                  '--dump', 'leaving=field+133', '--dump', 'walk=field+150')
    pair = shots['play']
    follower = pair['follower']
    assert follower['interest'] == 2 and not pair['busy']
    assert any(mon[8] == 64 and mon[2:4] == follower['target'] for mon in pair['wild'])
    assert shots['leaving']['follower']['dir'] == follower['dir']
    walk = shots['walk']
    assert (walk['x'], walk['z']) == (231, 749)
    assert (walk['follower']['x'], walk['follower']['z']) == (232, 749)
    assert not walk['follower']['interest'] and all(mon[8] != 64 for mon in walk['wild'])


def tracks(build):
    shots = scene(build, '--map', '373:671:826', '--clock', '14:00', '--set', 'prj.Cheats.DisableRandomEncounters=false',
                  '--key', 'field+4:right:18', '--dump', 'prints=field+98', '--key', 'field+111:x', '--dump', 'menu', sixty=True)
    alert = shots['prints']['follower']
    assert alert['interest'] == 7 and alert['target'] != [alert['x'], alert['z']]
    assert not shots['menu']['follower']['interest']


def partner(build):
    for enabled in (True, False):
        shots = scene(build, '--map', '3:177:781', '--clock', '2026-04-12T09:34',
                      '--set', f'prj.General.FollowerWorld={str(enabled).lower()}',
                      '--key', 'field+4:right:9', '--dump', 'angler=field+58')
        field = shots['angler']
        assert any(t[3] for t in field['travellers'])
        assert field['follower']['interest'] == (6 if enabled else 0)


def nap(build):
    shots = scene(build, '--map', '3:174:752', '--clock', '14:00', '--set', 'prj.General.Travellers=false',
                  '--key', 'field+4:right:9', '--dump', 'rest=field+640', '--key', 'field+650:right:12',
                  '--dump', 'awake=field+681')
    assert shots['rest']['follower']['asleep'] and not shots['rest']['busy']
    assert not shots['awake']['follower']['asleep'] and shots['awake']['x'] > shots['rest']['x']


if __name__ == '__main__':
    cases = {test.__name__: test for test in (play, tracks, partner, nap)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--case', choices=cases)
    args = parser.parse_args()
    for case in ([args.case] if args.case else cases):
        cases[case](args.build.resolve())
        print(f'Follower {case} passed')
