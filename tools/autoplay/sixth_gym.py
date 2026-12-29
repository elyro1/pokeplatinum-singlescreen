#!/usr/bin/env python3
"""Extend the normal story route through Byron's Mine Badge in Platinum."""
from collections import deque
import re

from first_gym import A, B, DIRECTIONS, DOWN, LEFT, POKEMON_ACTOR_LOCAL_ID, RIGHT, ROOT, UP, StoryFailure, main
from fifth_gym import Controller as FifthGymController

MINE_BADGE = 5
TROPIUS = 357  # The fixture's Fly user
TILE = 16 * 4096  # One map tile in fx32 world units
# Fly destinations as town map blocks (world tile // 32) of each town's arrival tile.
FLY_BLOCKS = {town: (int(x, 16) // 32, int(z, 16) // 32) for town, x, z in re.findall(
    r'MAP_HEADER_(\w+), (0x[0-9A-F]+), (0x[0-9A-F]+), 0x1, 0x[01], FIRST_ARRIVAL',
    (ROOT / 'src/spawn_locations.c').read_text())}
CANALAVE_BYRON = 2  # CanalaveGym_Byron


class CanalaveGym:
    """Byron's gym: lifts carry the player between their two stops, and up to
    four floors. Collision per floor and the lift paths come from
    overlay008/gym_features.c; stepping onto a lift's current stop rides it."""

    FLOOR_HEIGHT = 10  # CANALAVE_DIST_BETWEEN_FLOORS, in tiles

    def __init__(self):
        source = (ROOT / 'src/overlay008/gym_features.c').read_text()
        body = source[source.index('sCanalaveGymCollisionMaps['):]
        body = body[body.index('{') + 1:body.index('};')]
        floors = body.split('}')[:4]
        self.collision = [[int(v) for v in re.findall(r'\d+', floor)] for floor in floors]
        if any(len(floor) != 32 * 32 for floor in self.collision):
            raise StoryFailure('unexpected Canalave gym collision data')
        paths = source[source.index('sCanalavePlatformPaths['):]
        paths = paths[:paths.index('};')]
        self.platforms = [((int(ax), int(ay), int(az)), (int(bx), int(by), int(bz)))
                          for ax, ay, az, bx, by, bz in re.findall(
                              r'\.positionA = \{ \.x = (\d+), \.y = (\d+), \.z = (\d+) \},\s*'
                              r'\.positionB = \{ \.x = (\d+), \.y = (\d+), \.z = (\d+) \}', paths)]

    def stop(self, index, states):
        return self.platforms[index][states >> index & 1]

    def plan(self, start, states, people, goals):
        """Shortest walk to a goal as [(tile stepped onto, (x, z, floor) after it, states after it)].

        start and goals are (x, z, floor); people are (x, z, floor) too.
        """
        first = start, states
        previous = {first: None}
        queue = deque([first])
        while queue:
            state = queue.popleft()
            (x, z, floor), states = state
            if (x, z, floor) in goals:
                steps = []
                while previous[state]:
                    state, step = previous[state]
                    steps.append(step)
                return steps[::-1]
            for dx, dz, _ in DIRECTIONS:
                tx, tz = x + dx, z + dz
                if not (0 <= tx < 32 and 0 <= tz < 32) or self.collision[floor][tx + tz * 32]:
                    continue
                if (tx, tz, floor) in people:
                    continue
                land, after = (tx, tz, floor), states
                for i in range(len(self.platforms)):
                    px, py, pz = self.stop(i, states)
                    if (px, pz) == (tx, tz) and py == floor * self.FLOOR_HEIGHT:
                        after = states ^ 1 << i
                        px, py, pz = self.stop(i, after)
                        land = px, pz, py // self.FLOOR_HEIGHT
                        break
                key = land, after
                if key not in previous:
                    previous[key] = state, ((tx, tz), land, after)
                    queue.append(key)
        return None


class Controller(FifthGymController):
    max_frames = 1100000
    timeout = 12000
    target = 'Mine Badge'
    final_checkpoint = 'mine-badge'
    checkpoints = FifthGymController.checkpoints + ['fen-badge', 'great-marsh', 'route213', 'secretpotion',
                                                    'psyduck', 'celestic', 'surf', 'canalave']

    def __init__(self, build, start_at=None):
        super().__init__(build, start_at)
        self.flags = {k: v for k, v in self.vars.items() if k.startswith('FLAG_')}

    def flag(self, name):
        index = self.flags[name]
        bits = self.s.get('flags', '')
        return bool(int(bits[index // 8 * 2:index // 8 * 2 + 2] or '0', 16) >> (index % 8) & 1)

    def chapters(self):
        return super().chapters() + [('great-marsh', self.great_marsh_bomb),
                                     ('route213', self.chase_grunt_route213),
                                     ('secretpotion', self.valor_lakefront_grunt),
                                     ('psyduck', self.route210_psyduck),
                                     ('celestic', self.reach_celestic),
                                     ('surf', self.celestic_ruins),
                                     ('canalave', self.reach_canalave),
                                     ('mine-badge', self.sixth_gym)]

    # Fly: Pokémon menu > Tropius > Fly, then the town map cursor.

    def fly(self, destination):
        slot = next(i for i, mon in enumerate(self.s['mons']) if mon[0] == TROPIUS)
        target = FLY_BLOCKS[destination]
        yield from self.open_pause_menu('POK MON', f'open party to fly to {destination}')
        yield from self.wait(lambda: self.s.get('app_name') == 'PartyMenu_Main', 'open party for Fly')
        self.menu_target = 'FLY'

        def controls():
            ui = self.s.get('ui') or {}
            if self.s.get('menu'):
                return self.auto()
            if ui.get('name') == 'party' and self.s.get('app_name') == 'PartyMenu_Main':
                cursor = ui['cursor']
                if cursor == slot:
                    return self.pulse(), None
                row, column, goal_row, goal_column = cursor // 2, cursor % 2, slot // 2, slot % 2
                key = (DOWN if row < goal_row else UP) if row != goal_row else (RIGHT if column < goal_column else LEFT)
                return self.pulse(key), None
            if ui.get('name') == 'town_map':
                x, z = ui['cursor'] & 0xff, ui['cursor'] >> 8
                if ui['detail'] or self.s['frame'] % 4:
                    return 0, None  # The cursor glides one block per movement.
                if (x, z) == target:
                    return A, None
                return (RIGHT if x < target[0] else LEFT) if x != target[0] else (DOWN if z < target[1] else UP), None
            return 0, None
        yield from self.wait(lambda: self.s.get('field', {}).get('map') == self.map_id(destination) and self.idle(),
                             f'fly to {destination}', limit=3000, controls=controls)
        self.menu_target = None

    # Pastoria to Valor Lakefront: the Great Marsh bomb and the chase.

    def great_marsh_bomb(self):
        # Leaving the gym, the rival and Wake wait outside; at the Great Marsh
        # gate a grunt sets off a bomb and runs east.
        if self.s['field']['map'] == self.map_id('PASTORIA_CITY_GYM'):
            # The way back to the door crosses the water levels again.
            yield from self.clear_pastoria_gym(goals={(13, 41)})
        yield from self.warp('PASTORIA_CITY')
        yield from self.wait(lambda: self.idle() and self.var('VAR_PASTORIA_CITY_STATE') >= 4,
                             'meet Wake outside his gym', progress=True)
        yield from self.travel(610, 810, 'follow rival to the Great Marsh',
                               until=lambda: self.var('VAR_PASTORIA_CITY_STATE') >= 5)
        yield from self.wait(lambda: self.idle() and self.var('VAR_PASTORIA_CITY_STATE') >= 5,
                             'watch Great Marsh explosion', progress=True)
        yield from self.talk(9, 'chase Galactic grunt in Pastoria')
        if not self.flag('FLAG_TALKED_TO_PASTORIA_CITY_GRUNT_M'):
            raise StoryFailure('Pastoria grunt did not run to Route 213')
        yield from self.save('great-marsh')

    def chase_grunt_route213(self):
        yield from self.warp('ROUTE_213_GATE_TO_PASTORIA_CITY')
        yield from self.warp('ROUTE_213')
        # The grunt runs twice; the second time Looker turns up.
        yield from self.talk(2, 'chase Galactic grunt on Route 213')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_TALKED_TO_ROUTE_213_GRUNT_M'),
                             'grunt runs along the beach')
        yield from self.talk(2, 'corner Galactic grunt on the beach')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_ROUTE_213_GRUNT_M_LEFT'),
                             'meet Looker on Route 213', progress=True)
        yield from self.save('route213')

    def valor_lakefront_grunt(self):
        # Back through the hotel lobby: its beach door, then its north door.
        yield from self.warp('GRAND_LAKE_ROUTE_213_LOBBY', index=0)
        yield from self.warp('ROUTE_213', index=0)
        yield from self.travel(718, 795, 'find grunt at Valor Lakefront', arrival_map='VALOR_LAKEFRONT')
        yield from self.talk(3, 'confront grunt at Valor Lakefront')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_TALKED_TO_VALOR_LAKEFRONT_GRUNT_M'),
                             'grunt flees toward Lake Valor')
        yield from self.talk(3, 'defeat grunt at Valor Lakefront')
        yield from self.wait(lambda: self.idle() and self.var('VAR_PASTORIA_CITY_STATE') >= 6,
                             'receive SecretPotion from Cynthia', progress=True)
        yield from self.save('secretpotion')

    # Route 210 and Celestic Town.

    def route210_psyduck(self):
        yield from self.fly('SOLACEON_TOWN')
        yield from self.north_from_solaceon()
        yield from self.travel(561, 590, 'reach Psyduck on Route 210')
        yield from self.talk(1, 'give SecretPotion to Psyduck')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_USED_SECRETPOTION'),
                             'receive Old Charm from Cynthia', progress=True)
        yield from self.save('psyduck')

    def reach_celestic(self):
        yield from self.travel(560, 540, 'take Route 210 north', arrival_map='ROUTE_210_NORTH')
        yield from self.travel(470, 530, 'reach Celestic Town', arrival_map='CELESTIC_TOWN')
        yield from self.wait(self.idle, 'finish Celestic arrival', progress=True)
        yield from self.save('celestic')

    def examine(self, x, z, direction, label):
        """Stand on a tile and press A facing a background event."""
        yield from self.walk(x, z, label)
        index, key = next((i, d[2]) for i, d in enumerate(DIRECTIONS) if d[2] == direction)

        def controls():
            f = self.s['field']
            if f['moving']:
                return 0, None
            return (self.pulse(key) if f['dir'] != index else self.pulse()), None
        yield from self.wait(lambda: self.s.get('field', {}).get('busy'), label, limit=600, controls=controls)

    def celestic_ruins(self):
        # The ruins' plaza is sunken; its stairs start where the elder stops the player.
        yield from self.travel(464, 538, 'meet the elder at the Celestic plaza',
                               until=lambda: self.var('VAR_CELESTIC_TOWN_ELDER_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_CELESTIC_TOWN_ELDER_STATE') >= 1,
                             'hear the elder about the grunt', progress=True)
        yield from self.talk(4, 'battle Galactic grunt at Celestic ruins', at=(463, 522))
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_DELIVERED_OLD_CHARM'),
                             'deliver Old Charm to Cynthia\'s grandmother', progress=True)
        yield from self.warp('CELESTIC_TOWN_CAVE')
        yield from self.examine(10, 3, UP, 'examine Celestic ruins mural')
        yield from self.wait(lambda: self.idle() and self.var('VAR_CELESTIC_TOWN_STATE') >= 1,
                             'defeat Cyrus and receive Surf', progress=True)
        yield from self.warp('CELESTIC_TOWN')
        yield from self.wait(lambda: self.idle() and self.var('VAR_CELESTIC_TOWN_STATE') >= 2,
                             'talk with Cynthia outside the ruins', progress=True)
        yield from self.save('surf')

    # Route 218 and Canalave City.

    def reach_canalave(self):
        yield from self.fly('JUBILIFE_CITY')
        yield from self.warp('ROUTE_218_GATE_TO_JUBILIFE_CITY')
        yield from self.warp('ROUTE_218')
        self.surf = True
        try:
            yield from self.warp('ROUTE_218_GATE_TO_CANALAVE_CITY')
        finally:
            self.surf = False
        # Rowan's assistant upgrades the Pokédex as the player walks through.
        yield from self.warp('CANALAVE_CITY')
        if self.var('VAR_ROUTE_218_GATE_TO_CANALAVE_CITY_STATE') < 1:
            raise StoryFailure('Pokedex upgrade scene did not run in the Route 218 gate')
        yield from self.heal('CANALAVE_CITY')
        yield from self.save('canalave')

    def observe(self, state):
        super().observe(state)
        f = state.get('field') or {}
        if 'canalave_platforms' in f and not hasattr(self, 'canalave_gym'):
            self.canalave_gym = CanalaveGym()

    def floor(self):
        return round(self.s['field']['height'] / TILE / CanalaveGym.FLOOR_HEIGHT)

    def ride_step(self, tile, land, label):
        """One step, maybe onto a lift: 'done', 'interrupted' or 'blocked'."""
        key = next(k for dx, dz, k in DIRECTIONS
                   if (self.s['field']['x'] + dx, self.s['field']['z'] + dz) == tile)
        origin, battles, start = (self.s['field']['x'], self.s['field']['z']), self.s.get('battles'), self.s['frame']
        self.objective = label
        while self.s.get('field') and (self.s['field']['x'], self.s['field']['z']) == origin:
            f = self.s['field']
            if f['busy'] or self.s.get('battle') or self.s.get('menu'):
                break  # A trainer saw the player.
            if self.s['frame'] - start > 240:
                return 'blocked'
            yield from self.tick(B if f['moving'] else key | B)
        # A lift starts a frame after arrival. A trainer may also interrupt
        # the step for an entire battle, so give each event a stall budget.
        settled = 0

        def landed():
            nonlocal settled
            if self.idle() and not self.s['field']['moving'] and not self.s.get('menu') and not self.s.get('battle'):
                settled += 1
            else:
                settled = 0
            return settled >= 4

        yield from self.wait(landed, label, progress=True, controls=lambda: (0, None) if settled else self.auto())
        f = self.s['field']
        if self.s.get('battles') != battles or (f['x'], f['z'], self.floor()) != land:
            return 'interrupted'
        return 'done'

    def clear_canalave_gym(self, goals=None):
        """Ride to Byron, or to one of the given (x, z, floor) tiles."""
        if goals is None:
            byron = next(o for o in self.s['field']['objects'] if o[3] == CANALAVE_BYRON)
            floor = round(byron[4] / 2 / CanalaveGym.FLOOR_HEIGHT)
            goals = {(byron[1] + dx, byron[2] + dz, floor) for dx, dz, _ in DIRECTIONS}
        blocked = interrupted = 0
        while True:
            yield from self.wait(lambda: self.idle() and not self.s['field']['moving']
                                 and 'canalave_platforms' in self.s['field'], 'observe Canalave gym')
            f = self.s['field']
            start = f['x'], f['z'], self.floor()
            if start in goals:
                return
            people = {(o[1], o[2], round(o[4] / 2 / CanalaveGym.FLOOR_HEIGHT)) for o in f['objects']
                      if o[0] < POKEMON_ACTOR_LOCAL_ID and (o[1], o[2]) != start[:2]}
            plan = self.canalave_gym.plan(start, f['canalave_platforms'], people, goals)
            if plan is None:
                raise StoryFailure(f'no Canalave gym route from {start}')
            for tile, land, states in plan:
                result = yield from self.ride_step(tile, land, f'Canalave gym: step to {tile[0]},{tile[1]} '
                                                   f'(lands {land[0]},{land[1]} floor {land[2]})')
                if result != 'done':
                    blocked += result == 'blocked'
                    interrupted += result == 'interrupted'
                    break
            if blocked > 30 or interrupted > 60:
                raise StoryFailure('Canalave gym route kept failing')

    def sixth_gym(self):
        # The rival stops the player on the bridge to the gym.
        yield from self.travel(47, 724, 'meet rival on Canalave bridge',
                               until=lambda: self.var('VAR_CANALAVE_CITY_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_CANALAVE_CITY_STATE') >= 1,
                             'defeat rival in Canalave', progress=True)
        yield from self.heal('CANALAVE_CITY')
        yield from self.warp('CANALAVE_CITY_GYM')
        yield from self.clear_canalave_gym()
        yield from self.talk(CANALAVE_BYRON, 'defeat Byron')
        if not self.s.get('badges', 0) & (1 << MINE_BADGE):
            raise StoryFailure('Byron battle ended without Mine Badge')
        yield from self.tick(shot=1)
        yield from self.save('mine-badge')

    def verify_completion(self):
        super().verify_completion()
        if not self.s.get('badges', 0) & (1 << MINE_BADGE):
            raise StoryFailure('reloaded save lost Mine Badge')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
