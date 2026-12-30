#!/usr/bin/env python3
"""Exercise ambient wildlife through scene.py in disposable copies of save 1."""
import argparse
import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def scene(build, location, species, *steps, clock='12:00'):
    if not any(k.startswith('prj.General.PokemonFollower=') for k in steps):
        steps += ('--set', 'prj.General.PokemonFollower=false')
    with tempfile.TemporaryDirectory(prefix='wildlife-') as directory:
        subprocess.run([sys.executable, str(ROOT / 'tools/scripts/scene.py'), '--build', str(build),
                        '--out', directory, '--strict-config', '--map', location, '--clock', clock,
                        '--set', 'sim.General.InternalResolutionScale=1', '--set', 'sim.General.WindowWidth=864',
                        '--set', 'sim.General.WindowHeight=400', '--set', 'prj.General.60Fps=false',
                        '--set', 'prj.General.Travellers=false', '--set', 'prj.General.LocalScenes=false',
                        '--set', 'prj.General.RareWorldEvents=false',
                        '--env', 'PLATINUM_DEBUG_WEATHER=0', '--env', f'PLATINUM_DEBUG_WILDLIFE={species}',
                        *steps], check=True)
        return {p.stem: json.loads(p.read_text())['state'] for p in Path(directory).glob('*.json')}


def actors(state, action):
    return [a for a in state['field']['wildlife'] if a[-1] == action]


def pond(build):
    shots = scene(build, '349:272:524', 456, '--dump', 'early=field+10', '--dump', 'late=field+336',
                  '--key', 'field+340:left:12', '--dump', 'moving=field+352')
    near = actors(shots['late'], 'approach')
    far = actors(shots['early'], 'school')
    assert len(near) == len(far) == 6
    assert sum(math.hypot(a[1] - 272.5, a[2] - 524.5) for a in near) < sum(
        math.hypot(a[1] - 272.5, a[2] - 524.5) for a in far)
    assert [shots[k]['field']['comfort'] for k in ('early', 'late', 'moving')] == [0, 1, 0]
    assert actors(shots['moving'], 'school')


def surf(build):
    shots = scene(build, '373:681:835', 456, '--env', 'PLATINUM_DEBUG_SURF=131',
                  '--key', 'field+151:down:68', '--dump', 'swim=field+180', '--dump', 'rest=field+296')
    assert shots['swim']['avatar_state'] == 2
    fish = actors(shots['swim'], 'scatter')
    assert any(a[1] < 680 for a in fish) and any(a[1] > 682 for a in fish)
    assert not actors(shots['rest'], 'scatter') and actors(shots['rest'], 'school')


def cave(build):
    shots = scene(build, '258:12:22', 41, '--dump', 'before=field+8', '--key', 'field+10:b+right:32',
                  '--dump', 'after=field+30')
    assert actors(shots['before'], 'roost') and not actors(shots['before'], 'fly')
    assert len(actors(shots['after'], 'fly')) >= 3


def forest(build):
    shots = scene(build, '203:24:80', 167, '--dump', 'before=field+9', '--key', 'field+11:b+left:13',
                  '--dump', 'rush=field+21', '--dump', 'hide=field+50', '--dump', 'rest=field+380')
    assert any(a[1] < 22 for a in actors(shots['before'], 'hang'))
    assert actors(shots['rush'], 'retract')
    assert not any(a[1] < 22 for a in actors(shots['hide'], 'hang'))
    assert any(a[1] < 22 for a in actors(shots['rest'], 'hang'))


def beach(build):
    shots = scene(build, '373:677:835', 98, '--dump', 'before=field+10', '--key', 'field+11:b+left:13',
                  '--dump', 'rush=field+32', '--dump', 'hide=field+60')
    # The pan brings another stretch of beach into view. Follow the same burrow.
    def near_burrow(animals):
        return any(abs(a[1] - 672.5) < 2 and abs(a[2] - 836.5) < 1 for a in animals)
    assert near_burrow(actors(shots['before'], 'amble'))
    assert near_burrow(actors(shots['rush'], 'scuttle'))
    assert not near_burrow(shots['hide']['field']['wildlife'])


def habitat(build):
    for location, species, action in [('383:306:404', 220, 'tunnel'), ('383:306:404', 361, 'peek'),
                                      ('203:24:80', 412, 'hang'), ('380:722:715', 77, 'gallop'),
                                      ('468:848:673', 321, 'glide'), ('468:848:673', 226, 'glide'),
                                      ('3:181:759', 431, 'patrol'), ('3:174:752', 269, 'circle')]:
        # Glameow pauses for three seconds at the end of each ridge.
        later = 116 if species == 431 else 24
        shots = scene(build, location, species, '--dump', 'first=field+5', '--dump', f'next=field+{later}',
                      clock='22:00' if species == 269 else '12:00')
        seen = actors(shots['first'], action) + actors(shots['next'], action)
        assert seen and all(a[0] == species for a in seen), (species, seen)
        if species == 226:
            assert len(actors(shots['next'], 'escort')) == 2
        if species in (77, 220, 321, 226, 269):
            assert seen[0][1:3] != seen[-1][1:3]


def flowers(build):
    shots = scene(build, '426:177:625', 267, '--key', 'field+49:b+left:13', '--dump', 'away=field+88',
                  '--dump', 'orbit=field+248', '--dump', 'hat=field+370',
                  '--key', 'field+386:right:13', '--dump', 'leave=field+402')
    assert actors(shots['away'], 'flutter') and actors(shots['orbit'], 'orbit')
    assert abs(actors(shots['hat'], 'perch')[0][1] - (shots['hat']['field']['x'] + 0.5)) < 0.1
    assert actors(shots['leave'], 'flutter') and shots['leave']['field']['comfort'] == 0


def haunt(build):
    shots = scene(build, '295:7:12', 93, '--key', 'field+41:right:13', '--key', 'field+93:left:2',
                  '--dump', 'turn=field+103', '--dump', 'eyes=field+155', '--dump', 'face=field+219',
                  '--dump', 'rise=field+260', '--dump', 'gone=field+369', clock='22:00')
    assert not shots['turn']['field']['wildlife'] and actors(shots['eyes'], 'shadow')
    assert actors(shots['face'], 'grin') and actors(shots['rise'], 'laugh')
    assert not shots['gone']['field']['wildlife']


def waterfall(build):
    shots = scene(build, '354:406:710', 129, '--key', 'field+74:b+right:17', '--dump', 'wait=field+150',
                  '--dump', 'miss=field+323', '--dump', 'rise=field+368', '--dump', 'top=field+381',
                  '--dump', 'land=field+390')
    assert len(actors(shots['wait'], 'hesitate')) == 3
    miss = actors(shots['miss'], 'leap')[0]
    rise, top, land = (actors(shots[k], 'crest')[0] for k in ('rise', 'top', 'land'))
    # Route 208's falls end at z=712. Leave room for the camera-facing sprite below the lip.
    for fish in (miss, rise):
        assert fish[2] > 712.5 and 25 < fish[3] < 104
    assert land[2] < top[2] < 712 and top[3] > land[3] >= 104


def mimic(build):
    shots = scene(build, '3:177:759', 439, '--dump', 'start=field+12', '--key', 'field+44:right:8',
                  '--dump', 'delay=field+54', '--dump', 'copy=field+78', '--dump', 'close=field+359')
    start = actors(shots['start'], 'watch')[0][1]
    assert abs(actors(shots['delay'], 'mimic')[0][1] - start) < 0.1
    assert actors(shots['copy'], 'mimic')[0][1] > start + 0.75
    assert actors(shots['close'], 'tilt')[0][1] > start + 2


def footprints(build):
    shots = scene(build, '383:299:403', 215, '--key', 'field+32:right:63', '--dump', 'tail=field+119',
                  '--dump', 'closer=field+362', '--key', 'field+384:left:2', '--dump', 'hide=field+410')
    assert actors(shots['tail'], 'track')[0][1] < actors(shots['closer'], 'creep')[0][1]
    assert not shots['hide']['field']['wildlife']


def cycling(build):
    shots = scene(build, '342:129:852', 193, '--env', 'PLATINUM_DEBUG_BIKE=1', '--key', 'field+55:right:32',
                  '--dump', 'race=field+68', '--dump', 'pass=field+92', '--dump', 'hover=field+153',
                  '--dump', 'gone=field+304')
    assert shots['race']['avatar_state'] == 1 and actors(shots['race'], 'race')
    assert actors(shots['pass'], 'overtake')[0][1] > shots['pass']['field']['x']
    assert actors(shots['hover'], 'hover') and not shots['gone']['field']['wildlife']


def partners(build):
    def group(partner, enabled):
        shots = scene(build, '371:498:840', 194, '--story', f'LEAD_{partner}=25',
                      '--set', 'prj.General.PokemonFollower=true', '--set', f'prj.General.FollowerWorld={enabled}',
                      '--key', 'field+49:b+down:3', '--dump', 'dive=field+83', '--dump', 'return=field+262')
        assert not shots['dive']['field']['wildlife']
        return shots['return']['field']

    friendly = group('PIPLUP', 'true')
    wary = group('GARCHOMP', 'true')
    neutral = group('GARCHOMP', 'false')
    assert friendly['walking_species'] == 393 and wary['walking_species'] == neutral['walking_species'] == 445
    assert len(friendly['wildlife']) == 5 and not wary['wildlife']
    assert 0 < len(neutral['wildlife']) < 5


def lights(build):
    shots = scene(build, '203:23:80', 313, '--key', 'field+72:b+left:13', '--dump', 'run=field+101',
                  '--dump', 'sync=field+240', '--dump', 'circle=field+357', clock='22:00')
    assert actors(shots['run'], 'scatter') and actors(shots['sync'], 'sync')
    ring = actors(shots['circle'], 'ring')
    assert sorted(a[0] for a in ring) == [313] * 5 + [314]
    for _, x, z, *_ in ring:
        assert abs(math.hypot(x - 20.5, z - 80.5) - 34 / 16) < 0.1


def walking(species):
    return ('--story', f'LEAD_{species}=25', '--set', 'prj.General.PokemonFollower=true',
            '--set', 'prj.General.FollowerWorld=true')


def ditto(build):
    shots = scene(build, '287:11:12', 132, *walking('PIPLUP'), '--key', 'field+36:right:50',
                  '--dump', 'copy=field+106', '--key', 'field+117:left:2', '--dump', 'turn=field+152',
                  '--dump', 'reveal=field+211', '--dump', 'run=field+245', '--dump', 'gone=field+310')
    assert actors(shots['copy'], 'disguise')[0][0] == shots['copy']['field']['walking_species'] == 393
    assert actors(shots['turn'], 'caught')[0][1] < shots['turn']['field']['follower']['x']
    assert shots['turn']['field']['follower']['dir'] != shots['copy']['field']['follower']['dir']
    revealed = actors(shots['reveal'], 'reveal')[0]
    assert revealed[0] == 132 and actors(shots['run'], 'flee')[0][1] < revealed[1]
    assert not shots['gone']['field']['wildlife']


def reflection(build):
    shots = scene(build, '349:275:520', 200, *walking('PIPLUP'), '--key', 'field+32:down:6',
                  '--dump', 'water=field+80', '--key', 'field+97:up:2', '--dump', 'turn=field+115',
                  '--dump', 'return=field+185', '--dump', 'rise=field+299', clock='22:00')
    assert actors(shots['water'], 'reflection') and not shots['turn']['field']['wildlife']
    assert actors(shots['return'], 'reflection') and not actors(shots['return'], 'surface')
    assert actors(shots['rise'], 'surface')[0][3] > actors(shots['rise'], 'reflection')[0][3] + 20


def snowballs(build):
    shots = scene(build, '165:367:227', 363, '--dump', 'roll=field+29', '--key', 'field+40:up:8',
                  '--dump', 'stop=field+60', '--dump', 'first=field+140', '--dump', 'signal=field+185',
                  '--dump', 'settle=field+230', '--dump', 'leave=field+320')
    assert actors(shots['roll'], 'roll') and actors(shots['stop'], 'brake')
    assert 0 < len(actors(shots['first'], 'nuzzle')) < len(actors(shots['settle'], 'nuzzle')) == 3
    assert actors(shots['leave'], 'roll')

    def group(name):
        return {p: (i, confidence, signal) for species, i, p, confidence, signal in shots[name]['field']['wildlife_group']
                if species == 363}

    first, signal, settled = (group(k) for k in ('first', 'signal', 'settle'))
    assert len(first) == 3 and first.keys() == signal.keys() == settled.keys()
    assert all(first[p][0] == signal[p][0] == settled[p][0] for p in first)
    shy, leader = min(first), max(first)
    assert first[shy][1] < first[leader][1] < 0.68 < signal[leader][1]
    assert first[shy][2] < 0.1 and signal[shy][2] > 0.25 and signal[leader][2] < 0.1
    # Compare equal intervals before and after the first Spheal settles.
    assert settled[shy][1] - signal[shy][1] > 2 * (signal[shy][1] - first[shy][1])


def berry(build):
    def observe(*extra):
        return scene(build, '367:460:794', 352, *extra, '--key', 'field+23:left:14',
                     '--dump', 'freeze=field+68', '--dump', 'fade=field+160', '--dump', 'reveal=field+211',
                     '--dump', 'eat=field+266')

    shots = observe()
    assert not shots['freeze']['field']['wildlife'] and actors(shots['fade'], 'camouflage')
    assert actors(shots['reveal'], 'visible') and actors(shots['eat'], 'chew')
    psychic = observe(*walking('ABRA'))
    assert actors(psychic['fade'], 'visible') and actors(psychic['reveal'], 'chew')


def skipping(build):
    shots = scene(build, '349:275:521', 418, *walking('BUIZEL'), '--key', 'field+56:right:11',
                  '--dump', 'pause=field+117', '--dump', 'wild=field+209', '--dump', 'buddy=field+310',
                  '--dump', 'again=field+410')
    assert actors(shots['pause'], 'pause') and actors(shots['wild'], 'skip')
    assert actors(shots['buddy'], 'partner') and shots['buddy']['field']['walking_species'] == 418
    assert actors(shots['again'], 'skip')


def shelter(build):
    def sheltering(*extra):
        shots = scene(build, '406:781:330', 331, *extra, '--key', 'field+60:left:11',
                      '--dump', 'step=field+91', '--dump', 'wait=field+299')
        assert actors(shots['step'], 'shuffle')
        return actors(shots['wait'], 'shelter')

    assert len(sheltering()) == 1
    together = sheltering(*walking('SNORLAX'))
    assert len(together) == 3 and all(a[1] < 781 for a in together)


def inscriptions(build):
    shots = scene(build, '226:5:8', 201, '--dump', 'wall=field+14', '--key', 'field+28:up:23',
                  '--dump', 'move=field+45', '--dump', 'float=field+211', '--dump', 'spell=field+361',
                  '--dump', 'gone=field+480')
    assert actors(shots['wall'], 'inscription') and actors(shots['move'], 'freeze')
    assert len(actors(shots['float'], 'orbit')) == 6 and len(actors(shots['spell'], 'initial')) > 6
    assert not shots['gone']['field']['wildlife']


def cloud(build):
    shots = scene(build, '342:129:852', 334, *walking('EEVEE'), '--key', 'field+46:right:25',
                  '--dump', 'open=field+113', '--dump', 'visit=field+240', '--dump', 'return=field+368')
    assert len(actors(shots['open'], 'flock')) == 4 and actors(shots['open'], 'glide')[0][0] == 334
    scout, = actors(shots['visit'], 'visit')
    partner = shots['visit']['field']['follower']
    assert scout[0] == 333 and math.hypot(scout[1] - partner['x'], scout[2] - partner['z']) < 2
    assert len(actors(shots['return'], 'depart')) == 5


def disabled(build):
    for flags in (['--no-bw2'], ['--set', 'prj.General.AmbientWildlife=false'],
                  ['--set', 'prj.General.LivingWorld=false'], ['--set', 'prj.Graphics.EnvironmentalParticles=false']):
        shot = scene(build, '349:272:524', 456, *flags, '--dump', 'off=field+15')['off']
        assert not shot['field']['wildlife'] and shot['field']['comfort'] == 0
    day = scene(build, '3:174:752', 269, '--dump', 'day=field+12')['day']
    assert not actors(day, 'circle')


if __name__ == '__main__':
    cases = {case.__name__: case for case in (pond, surf, cave, forest, beach, habitat, disabled,
                                               flowers, haunt, waterfall, mimic, footprints, cycling, partners, lights,
                                               ditto, reflection, snowballs, berry, skipping, shelter, inscriptions, cloud)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--case', choices=cases, action='append')
    args = parser.parse_args()
    for name in args.case or cases:
        cases[name](args.build.resolve())
        print(f'Ambient wildlife {name} passed', flush=True)
