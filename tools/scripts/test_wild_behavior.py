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
parser.add_argument('--live', action='store_true', help='also watch Routes 203, 212 and 221 with save 1 and BW2 sprites')
parser.add_argument('--live-quirks', action='store_true', help='check species-specific behaviour with save 1 and BW2 sprites')
args = parser.parse_args()
build = args.build.resolve()
assert gen_wild_behavior.OUTPUT.read_text() == gen_wild_behavior.generate(), \
    'wild_behavior_data.h is out of date; run tools/scripts/gen_wild_behavior.py'
commands = json.loads((build / 'compile_commands.json').read_text())
flags = shlex.split(next(c for c in commands if c['file'].endswith('/port/gameplay/wild_behavior.c'))['command'])
flags = flags[:flags.index('-MD')]
with tempfile.TemporaryDirectory(prefix='wild-behavior-') as directory:
    executable = Path(directory) / 'test'
    subprocess.run(flags + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections', str(ROOT / 'tools/scripts/wild_behavior_test.c'),
        str(ROOT / 'src/port/gameplay/follower_world.c'),
        str(ROOT / 'src/port/gameplay/wild_behavior.c'), str(ROOT / 'src/port/gameplay/wild_activity.c'),
        str(ROOT / 'src/port/gameplay/wild_herds.c'), str(ROOT / 'src/port/gameplay/wild_weather.c'),
        str(ROOT / 'src/port/gameplay/wild_nest.c'), str(ROOT / 'src/port/gameplay/wild_quirks.c'),
        str(ROOT / 'src/port/gameplay/wild_play.c'),
        str(ROOT / 'src/port/gameplay/wild_foraging.c'), str(ROOT / 'src/port/gameplay/wild_terrain.c'),
        str(ROOT / 'src/port/gameplay/wild_reactions.c'), str(ROOT / 'src/port/gameplay/wild_territory.c'),
        str(ROOT / 'src/port/gameplay/wild_tracks.c'), str(ROOT / 'src/port/gameplay/wild_visitors.c'), '-Wl,--gc-sections', '-lm', '-o', str(executable)], cwd=build, check=True)
    subprocess.run([str(executable)], check=True)

    if args.live or args.live_quirks:
        from sinnoh_terrain import STEPS, TALL_GRASS, VERY_TALL_GRASS, WATER, Terrain

        route203 = '344:232:748'
        route221 = '392:280:921'
        terrain = Terrain()

        def watch(location, species, weather, frames, chains=True, count=12, key=None, families=True, nesting=True,
                  feeding=True, hour=14, environmental_play=True, quirks=True, foraging=True):
            map_id = int(location.split(':')[0])
            out = Path(tempfile.mkdtemp(dir=directory))
            fixture = f'{species}:5' if isinstance(species, int) else species
            # The title cry can end either side of the frame-330 boot press. Use the same
            # Continue frame every time, since the game seeds encounters from the VBlank count.
            boot = ['--no-boot']
            for frame in (30, 210, 240, 270, 300, 360, 390):
                boot.extend(['--key', f'{frame}:{"b" if frame == 390 else "a"}:1'])
            subprocess.run([sys.executable, str(ROOT / 'tools/scripts/scene.py'), '--build', str(build), '--out', str(out), *boot,
                            '--map', location, '--clock', f'2026-04-12T{hour:02d}:00', '--strict-config', '--trace',
                            '--set', 'prj.Cheats.DisableRandomEncounters=false', '--set', f'prj.Developer.OverworldEncounterCount={count}',
                            '--set', 'sim.General.InternalResolutionScale=1', '--set', f'prj.General.WildPokemonForaging={str(foraging).lower()}',
                            '--set', f'prj.General.WildPokemonQuirks={str(quirks).lower()}',
                            '--set', f'prj.General.WildPokemonChainReactions={str(chains).lower()}',
                            '--set', f'prj.General.WildPokemonFamilies={str(families).lower()}',
                            '--set', f'prj.General.WildPokemonNesting={str(nesting).lower()}',
                            '--set', f'prj.General.WildPokemonFeeding={str(feeding).lower()}',
                            '--set', f'prj.General.WildPokemonEnvironmentalPlay={str(environmental_play).lower()}',
                            '--set', 'prj.General.WildPokemonTerritories=true', '--set', 'prj.General.WildPokemonChase=true',
                            '--set', 'prj.General.60Fps=false', '--env', f'PLATINUM_DEBUG_VISIBLE_WILD={fixture}',
                            '--env', f'PLATINUM_DEBUG_WEATHER={weather}', *(['--key', key] if key else []),
                            '--dump', f'field+{frames}'], check=True)
            with (out / 'trace.jsonl').open() as trace:
                for line in trace:
                    field = json.loads(line).get('field') or {}
                    if field.get('map') == map_id and field.get('weather') == weather:
                        tiles = [(mon[2], mon[3]) for mon in field['wild']]
                        assert len(tiles) == len(set(tiles)), field['wild']
                        witnesses = {w[0] for w in field['reactions']}
                        assert witnesses == {m[5] for m in field['wild'] if 24 <= m[8] <= 30}
                        assert chains or not witnesses
                        assert families or not field['families']
                        assert sum(m[4] == 11 for m in field['wild']) == int(bool(field['play']))
                        assert environmental_play or not field['play']
                        if not (families and nesting and feeding):
                            assert not field['feeding'] and all(m[8] != 35 for m in field['wild'])
                        sites = []
                        for pid, x, z, material, layers, phase in field['nests']:
                            assert nesting and len(sites) < 2 and any(m[5] == pid for m in field['wild'])
                            assert terrain.behavior(x, z) in (TALL_GRASS, VERY_TALL_GRASS)
                            assert all(abs(x - tx) + abs(z - tz) >= 5 for tx, tz in sites)
                            sites.append((x, z))
                        for pid, event, x, z, role in field['reactions']:
                            mon = next(m for m in field['wild'] if m[5] == pid)
                            assert not mon[7] and (mon[4] == 0 or (event == 8 and mon[4] == 9)), mon
                            assert role in (0, 1, 2) and 1 <= event <= 9
                        yield field

    if args.live_quirks:
        # Cries report the voice the sound system accepted, even with dummy audio.
        copied = headache = False
        for field in watch(route203, '441:5,54:5', 0, 360, nesting=False):
            wild = {m[5]: m for m in field['wild']}
            for pid, voice in field['cries']:
                copied |= wild[pid][0] == 441 and voice == 54
            for pid, still, _, accent, *_ in field['quirks']:
                headache |= still and accent == 6 and wild[pid][0] == 54 and wild[pid][8:10] == [7, 3]
        assert copied and headache, 'expected Chatot to copy Psyduck and Psyduck to pause and hold its head'

        calls = set()
        for field in watch(route203, 401, 0, 300, hour=18, environmental_play=False):
            calls.update(pid for pid, voice in field['cries'] if voice == 401)
        assert len(calls) >= 2, 'expected two Kricketot to call at dusk'

        # A fade must never despawn the encounter or turn it completely invisible.
        opacity = {}
        for field in watch(route203, '92:5,54:5', 0, 300, hour=22):
            for pid, _, alpha, *_ in field['quirks']:
                if alpha:
                    assert 0 < alpha <= 31
                    opacity.setdefault(pid, set()).add(alpha)
        assert any(min(a) < 12 and max(a) == 31 for a in opacity.values())

        for field in watch(route203, '185:5,92:5,54:5', 0, 200, quirks=False):
            assert not field['quirks'] and all(m[8] < 36 for m in field['wild'])

        start = {}
        ran = charged = False
        for field in watch(route203, '185:5,81:5', 4, 420):
            for m in field['wild']:
                if m[0] == 185:
                    start.setdefault(m[5], m[2:4])
                    ran |= m[4] == 3 and m[2:4] != start[m[5]]
                charged |= m[0] == 81 and m[8:10] == [38, 2]
        assert ran and charged, 'expected Sudowoodo to flee and Magnemite to gather in a storm'

        seen = set()
        for field in watch('385:310:265', '225:5,220:5', 7, 370):
            wild = {m[5]: m for m in field['wild']}
            for pid, _, _, effect, *_ in field['quirks']:
                seen.add((wild[pid][0], wild[pid][8], effect))
        assert {(225, 40, 1), (220, 41, 2)} <= seen, 'expected a parcel and a shower of snow'

        trained = sparred = second_tree = returned = False
        first = {}
        for field in watch(route203, '417:5,66:5', 0, 500, foraging=False):
            wild = {m[5]: m for m in field['wild']}
            sparred |= sum(m[0] == 66 and m[8:10] == [13, 5] for m in wild.values()) == 2
            for pid, _, _, _, leg, x, z in field['quirks']:
                m = wild[pid]
                if m[8] not in (36, 37):
                    continue
                assert m[4] == 12 and terrain.is_open(*m[2:4])
                if m[9] == 1:
                    dx, dz = STEPS[m[10]]
                    assert (x, z) == tuple(m[2:4]) and terrain.tile(x + dx, z + dz) & 0x8000
                    trained |= m[0] == 66 and m[8] == 37
                if m[8] == 36:
                    if leg == 0:
                        first[pid] = x, z
                    elif leg == 1:
                        second_tree |= (x, z) != first[pid] and m[9] == 1
                    elif leg == 2:
                        returned |= (x, z) == first[pid]
        assert trained and sparred and second_tree and returned

        positions = {}
        for field in watch('204:178:598', '418:5,129:5', 0, 540, environmental_play=False):
            racing = [m for m in field['wild'] if m[8] == 42 and m[9] > 0]
            if racing:
                assert len(racing) == 2 and racing[0][9] == racing[1][9]
                runner, swimmer = sorted(racing, key=lambda m: terrain.behavior(*m[2:4]) in WATER)
                assert runner[0] == 418 and terrain.is_open(*runner[2:4]) and terrain.behavior(*swimmer[2:4]) in WATER
                assert abs(runner[2] - swimmer[2]) + abs(runner[3] - swimmer[3]) == 1
                positions.setdefault((runner[5], swimmer[5]), set()).add(tuple(runner[2:4]))
        assert any(len(p) >= 3 for p in positions.values()), 'expected at least two parallel race steps'

        first = {}
        gathered = sparkled = False
        for field in watch('365:358:523', 35, 0, 420, hour=22):
            for m in field['wild']:
                if m[8] == 39:
                    first.setdefault(m[5], m[2:4])
                    gathered |= m[9] > 0 and m[2:4] != first[m[5]]
            sparkled |= any(q[3] == 4 for q in field['quirks'])
        assert gathered and sparkled, 'expected Clefairy to gather and dance near Mt. Coronet'
        # A teleport keeps the encounter and skips intermediate tiles.
        startled = {}
        blinked = False
        for field in watch(route203, 63, 0, 260, key='field+193:b+right:14'):
            for mon in field['wild']:
                if mon[0] != 63:
                    continue
                pid = mon[5]
                if mon[4] == 2:
                    startled[pid] = mon[2:4]
                elif pid in startled:
                    x, z = startled.pop(pid)
                    blinked |= mon[4] == 0 and 2 <= abs(x - mon[2]) + abs(z - mon[3]) <= 4
        assert blinked, 'expected a startled Abra to teleport'

        for location, species, statue, key in [(route203, '185:5,74:5', 185, 'field+214:right:18'),
                                               ('207:6:8', '74:5,66:5', 74, None)]:
            frozen = {}
            disturbed = False
            for field in watch(location, species, 0, 255, key=key):
                still = {pid for pid, stopped, *_ in field['quirks'] if stopped}
                for mon in field['wild']:
                    if mon[0] != statue:
                        continue
                    pid = mon[5]
                    if pid in still:
                        pose = (mon[2], mon[3], mon[10])
                        assert not mon[8] and frozen.setdefault(pid, pose) == pose
                    elif pid in frozen:
                        assert key and abs(field['x'] - mon[2]) + abs(field['z'] - mon[3]) <= 2
                        disturbed = True
                        del frozen[pid]
            assert frozen and (disturbed or not key), 'expected statues to keep still until approached'
        print('Live species behaviour tests passed.')

    if args.live:
        # Environmental play keeps a real, reachable tile under the participant.
        route212 = '371:453:851'
        for location, species, kind, duration, frames in [(route212, 418, 1, 160, 240), (route203, 77, 2, 168, 180),
                                                          (route203, 265, 3, 198, 410)]:
            participant = None
            ages = []
            returned = False
            for field in watch(location, species, 0, frames, count=8):
                if participant is not None and not field['play']:
                    mon = next(m for m in field['wild'] if m[5] == participant)
                    if mon[4] == 0 and terrain.behavior(*mon[2:4]) in (TALL_GRASS, VERY_TALL_GRASS):
                        returned = True
                        break
                    continue
                if not field['play']:
                    continue
                mon = next(m for m in field['wild'] if m[4] == 11)
                action, tx, tz, age = field['play']
                assert action == kind and mon[0] == species and not mon[7] and not mon[8], mon
                assert participant is None or participant == mon[5]
                participant = mon[5]
                x, z = mon[2:4]
                assert terrain.is_open(x, z)
                if age < 0:
                    continue
                ages.append(age)
                if kind == 3:
                    dx, dz = STEPS[mon[10]]
                    assert (tx, tz) == (x + dx, z + dz) and terrain.tile(tx, tz) & 0x8000
                else:
                    assert (tx, tz) == (x, z)
                    assert terrain.behavior(x, z) in ((0x16, 0x17) if kind == 1 else (TALL_GRASS, VERY_TALL_GRASS))
            assert ages == list(range(2, duration, 2)) and returned, (species, ages, returned)

        # Walk up beside a splashing Buizel. It should leave before its second hop.
        started = interrupted = False
        for field in watch(route212, 418, 0, 155, count=8, key='field+102:down:14'):
            if field['play']:
                assert field['play'][3] < 58
                started |= field['play'][3] > 0
            elif started:
                interrupted = True
        assert interrupted

        grazed = False
        for field in watch(route203, 77, 0, 300, count=8, environmental_play=False):
            grazed |= any(m[0] == 77 and m[8] == 1 for m in field['wild'])
        assert grazed, 'Ponyta should still graze with environmental play off'

        # Activity and step follow the original eight columns of field.wild.
        dart, greet, tag, mimic = 5, 11, 12, 16
        darted = played = relayed = False
        play, join = 6, 28
        for field in watch(route203, 403, 0, 600):
            wild = field['wild']
            for mon in wild:
                if mon[8]:
                    assert mon[4] == 0 and not mon[7], mon  # idle and untracked
                darted |= mon[0] == 403 and mon[8] == dart
            pair = [mon for mon in wild if greet <= mon[8] <= mimic]
            if pair:
                assert len(pair) == 2 and pair[0][8:10] == pair[1][8:10], pair
                played |= pair[0][8] == tag and pair[0][9] >= 6  # changed roles
            reactions = field['reactions']
            assert len(reactions) <= 3 and len({w[4] for w in reactions}) == len(reactions)
            for pid, event, x, z, role in reactions:
                if event == play and role == 2:
                    # The next witness responds to the first witness's hop.
                    if any(m[5] == pid and m[8:10] == [join, 0] for m in wild):
                        first = next(w[0] for w in reactions if w[4] == 0)
                        assert any(m[5] == first and m[2:4] == [x, z] and m[8:10] == [join, 2] for m in wild)
                    relayed |= any(m[5] == pid and m[8:10] == [join, 2] for m in wild)
        assert darted and played, 'expected Shinx darting and a pair playing tag (requires BW2 sprites)'
        assert relayed, 'expected another Shinx to join after seeing a neighbour hop'

        played = False
        for field in watch(route203, 403, 0, 200, chains=False):
            played |= any(m[8] == tag for m in field['wild'])
        assert played, 'disabling chain reactions should leave pair interactions active'

        starts = {}
        took_cover = False
        for field in watch(route203, 396, 3, 300):
            for mon in field['wild']:
                species, _, x, z, state, personality, _, track, activity, _, facing = mon
                if state not in (8, 9):
                    continue
                assert not activity and not track and terrain.is_open(x, z), mon
                if state == 8:
                    starts.setdefault(personality, (x, z))
                    continue
                dx, dz = STEPS[facing]
                assert terrain.tile(x - dx, z - dz) & 0x8000, mon  # facing away from solid cover
                took_cover |= species == 396 and personality in starts and starts[personality] != (x, z)
        assert took_cover, 'expected a Starly to walk to shelter in heavy rain'

        investigated = rustled = False
        for location, frames in [(route221, 300), (route203, 480)]:
            patches = None
            visitor = None
            returning = finished = False
            for field in watch(location, 417, 0, frames):
                if not field['wild']:
                    continue
                if patches is None:
                    patches = field['berry_patches']
                assert field['berry_patches'] == patches, 'foraging changed the harvest'
                for pid, event, x, z, role in field['reactions']:
                    if event == 1:  # Berry knocked loose
                        assert any(p[:2] == [x, z] and p[2] == 5 for p in patches)
                        investigated |= any(m[5] == pid and m[8:10] == [25, 4] for m in field['wild'])
                    if event == 9 and role == 2:  # relayed rustle from the visitor's search
                        rustled |= any(m[5] == pid and m[8:10] == [24, 2] for m in field['wild'])
                foragers = [mon for mon in field['wild'] if mon[4] == 10]
                assert len(foragers) == int(bool(field['forage'])), foragers
                if foragers:
                    species, _, x, z, _, personality, _, track, activity, _, facing = foragers[0]
                    tx, tz, berry, age = field['forage']
                    assert not activity and not track and species == 417, foragers
                    if location == route221:
                        assert berry and any(p[:4] == [tx, tz, 5, berry] and p[4] > 0 for p in patches), patches
                    else:
                        assert not berry and terrain.tile(tx, tz) & 0x8000, field['forage']
                    if age >= 0:
                        dx, dz = STEPS[facing]
                        assert (x + dx, z + dz) == (tx, tz), foragers
                    if age >= 78:
                        visitor = personality
                for mon in field['wild']:
                    if mon[5] == visitor:
                        returning |= mon[4] == 5
                        finished |= returning and mon[4] == 0
            assert finished, f'expected Pachirisu to forage and return at {location}'
        assert investigated and rustled, 'expected a Berry to draw a visitor whose rustle attracts attention'

        # Luxray patrol the grass, answer one another and drive off a Bidoof.
        targets = {}
        turned = answered = yielded = alarm = False
        start = None
        for field in watch(route221, '405:5,399:5', 0, 420):
            wild = {m[5]: m for m in field['wild']}
            for pid, left, top, right, bottom, tx, tz, challenging in field['territories']:
                guard = wild[pid]
                assert guard[0] == 405 and not guard[7]
                assert tx in (left, right) and tz in (top, bottom)
                if pid not in targets:
                    tiles = {terrain.behavior(x, z) for x in range(left, right + 1) for z in range(top, bottom + 1)}
                    assert len(tiles) == 1 and (right - left + 1) * (bottom - top + 1) >= 3
                if guard[4] == 0:
                    assert left <= guard[2] <= right and top <= guard[3] <= bottom, guard
                turned |= targets.get(pid) == guard[2:4] and targets[pid] != [tx, tz]
                targets[pid] = [tx, tz]
                if not challenging:
                    continue
                kind, step = guard[8:10]
                guest, = [m for m in wild.values() if m[5] != pid and m[8:10] == [kind, step]]
                assert not guard[6] or guest[6] != guard[6]
                if step == 0:
                    assert left <= guest[2] <= right and top <= guest[3] <= bottom
                    start = guest[2:4]
                if kind == 32:
                    assert guest[0] == 405 and start == guest[2:4]
                    answered |= step >= 3
                else:
                    assert kind == 31 and guest[0] == 399
                    yielded |= step >= 3 and start != guest[2:4]
                alarm |= any(event == 3 and [x, z] == guard[2:4] for _, event, x, z, _ in field['reactions'])
        assert turned and answered and yielded and alarm, 'expected patrol turns, a standoff, a retreat and an alarm'

        # Leave a Luxio's territory just after its warning expires.
        guard_id = None
        warning = 0
        pursued = returning = home = False
        for field in watch(route203, '404:50', 0, 220, count=6, key='field+110:up:8'):
            for pid, left, top, right, bottom, *_ in field['territories']:
                mon = next(m for m in field['wild'] if m[5] == pid)
                inside = left <= field['x'] <= right and top <= field['z'] <= bottom
                if guard_id is None and mon[4] == 2:
                    assert inside
                    guard_id = pid
                if pid != guard_id:
                    continue
                assert left <= mon[2] <= right and top <= mon[3] <= bottom
                warning += mon[4] == 2
                pursued |= mon[4] == 4 and warning >= 36
                returning |= pursued and not inside and mon[4] == 5
                home |= returning and mon[4] == 0
        assert home, 'expected a warning, a chase and a return to patrol after leaving the patch'

        # A family of five in the first slots and wandering Luxio in the last slots.
        family = ','.join(['400:16'] + ['399:5'] * 4 + ['404:5'] * 5)
        reunited = protected = resumed = defended_nest = False
        closest = initial = None
        for field in watch('344:231:751', family, 0, 820):
            wild = {m[5]: m for m in field['wild']}
            for parent, young, role in field['families']:
                adult, child = wild[parent], wild[young]
                assert adult[0] == 400 and child[0] == 399 and adult[6] and adult[6] == child[6]
                if role == 0:
                    resumed |= protected and young == closest
                    continue
                assert adult[8:10] == child[8:10] and adult[4] == child[4] == 0
                if role == 1:
                    assert adult[8] == 33
                    separation = abs(adult[2] - child[2]) + abs(adult[3] - child[3])
                    if adult[9] == 0:
                        initial = separation
                    reunited |= adult[9] == 7 and separation < initial
                else:
                    assert role == 3 and adult[8] == 34
                    hunter, = [m for m in wild.values() if m[8] == 34 and m[5] not in (parent, young)]
                    assert hunter[0] == 404 and hunter[6] != adult[6]
                    if adult[9] == 0:
                        closest = young
                        exposed = child[2:4]
                        approach = hunter[2:4]
                    if adult[9] == 4:
                        # The adult occupies the exposed tile and the hunter backs away.
                        protected |= adult[2:4] == exposed and child[2:4] != exposed and hunter[2:4] != approach
                        # A later intruder comes close to the nest, out of reach of the young.
                        for pid, x, z, material, layers, phase in field['nests']:
                            if pid == parent and layers == 3 and abs(approach[0] - x) + abs(approach[1] - z) <= 2:
                                defended_nest |= (abs(exposed[0] - x) + abs(exposed[1] - z) <= 2
                                                  and abs(approach[0] - exposed[0]) + abs(approach[1] - exposed[1]) > 2
                                                  and child[2:4] != exposed)
        assert reunited and protected and resumed, 'expected Bibarel to call, shield a Bidoof and let it rejoin the group'
        assert defended_nest, 'expected Bibarel to warn a Luxio approaching the nest'

        birds = '397:16,396:5,396:5'
        guarded = released = False
        for field in watch(route203, birds, 0, 185, count=6, key='field+78:b+right:8'):
            wild = {m[5]: m for m in field['wild']}
            for parent, young, role in field['families']:
                adult, child = wild[parent], wild[young]
                assert adult[4] == child[4] == 0
                if role == 2 and adult[8:10] == [34, 4]:
                    guarded |= field['x'] == adult[2] == child[2] and field['z'] < adult[3] < child[3]
                released |= guarded and adult[8] == 0 and role == 0
        assert guarded and released, 'expected Staravia to stand between the runner and Starly, then stand down'

        grouped = False
        for field in watch(route203, birds, 0, 110, count=6, families=False):
            grouped |= sum(bool(m[6]) for m in field['wild']) >= 3
            assert all(m[8] not in (33, 34) for m in field['wild'])
        assert grouped, 'disabling families should leave ordinary herds intact'

        gather, carry, weave, rest, away, returning = range(1, 7)
        trips = []
        site = None
        left = came_back = heard_gathering = False
        for field in watch(route203, birds, 0, 770, count=6):
            wild = {m[5]: m for m in field['wild']}
            for pid, x, z, material, layers, phase in field['nests']:
                builder = wild[pid]
                if builder[0] != 397:
                    continue
                if site is None:
                    site = (pid, x, z)
                assert material == 1 and site == (pid, x, z)
                home = builder[2:4] == [x, z]
                if phase in (gather, carry, weave) and (not trips or trips[-1] != (layers, phase)):
                    trips.append((layers, phase))
                if phase == gather:
                    assert not home
                    heard_gathering |= any(event == 9 and role != 2 and [tx, tz] == builder[2:4]
                                           for _, event, tx, tz, role in field['reactions'])
                if phase in (weave, rest):
                    assert home
                left |= layers == 3 and phase == away and not home
                came_back |= left and phase == rest and layers == 3
        assert trips == [(i, p) for i in range(3) for p in (gather, carry, weave)], trips
        assert came_back, 'expected Staravia to revisit the same nest after wandering'
        assert heard_gathering, 'expected a neighbour to hear Staravia gathering twigs'

        # Walk up to the nest while both Shinx are outside the ordinary warning range.
        guarded = settled = False
        for field in watch(route203, '404:16,403:5,403:5', 0, 500, count=6, key='field+332:down:29'):
            wild = {m[5]: m for m in field['wild']}
            for pid, x, z, material, layers, phase in field['nests']:
                adult = wild[pid]
                assert adult[0] == 404 and material == 2
                if not guarded and adult[8] == 34:
                    assert layers == 3 and phase == returning
                    assert abs(field['x'] - x) + abs(field['z'] - z) <= 2
                    for parent, young, role in field['families']:
                        child = wild[young]
                        assert abs(field['x'] - child[2]) + abs(field['z'] - child[3]) > 2
                        guarded |= parent == pid and role == 2 and child[8] == 34
                settled |= guarded and phase == rest and adult[2:4] == [x, z] and layers == 3
        assert settled, 'expected Luxio to protect a Shinx and return to the grass nest'

        family_seen = False
        for field in watch(route203, birds, 0, 235, count=6, nesting=False):
            family_seen |= bool(field['families'])
        assert family_seen, 'disabling nesting should leave families intact'

        # A family near the four ripe plants on Route 221 in the morning.
        breakfast = '392:275:921'
        harvest = picked = None
        carried = offered = eaten = finished = False
        for field in watch(breakfast, birds, 0, 600, count=6, hour=8):
            if not field['families']:
                continue
            if harvest is None:
                harvest = field['berry_patches']
            assert field['berry_patches'] == harvest
            wild = {m[5]: m for m in field['wild']}
            pid = field['families'][0][0]
            adult = wild[pid]
            site = next((n for n in field['nests'] if n[0] == pid), None)
            if adult[4] == 10 and field['forage'][3] >= 78:
                x, z, tag, age = field['forage']
                assert site and site[4] == 3 and any(p[:4] == [x, z, 5, tag] and p[4] for p in harvest)
                picked = tag
            if field['feeding']:
                assert picked and field['feeding'] == [[pid, picked]]
                carried |= adult[4] == 5 and adult[2:4] != site[1:3]
            if adult[8] == 35:
                assert carried and adult[2:4] == site[1:3] and site[4:] == [3, rest]
                child, = [wild[young] for parent, young, role in field['families'] if parent == pid and role == 4]
                assert child[0] == 396 and adult[8:10] == child[8:10]
                if adult[9] == 4:
                    assert abs(child[2] - adult[2]) + abs(child[3] - adult[3]) == 1
                    offered |= bool(field['feeding'])
                if adult[9] == 5:
                    eaten |= offered and not field['feeding']
            finished |= eaten and adult[8] == 0
        assert finished, 'expected Staravia to bring a ripe Berry home, feed a Starly and settle'

        nested = foraged = False
        for field in watch(breakfast, birds, 0, 550, count=6, hour=8, feeding=False):
            nested |= any(n[4] == 3 for n in field['nests'])
            foraged |= bool(field['forage'])
        assert nested and foraged, 'disabling feeding should leave nesting and foraging intact'
