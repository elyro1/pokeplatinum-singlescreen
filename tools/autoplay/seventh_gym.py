#!/usr/bin/env python3
"""Extend the normal story route through Candice's Icicle Badge in Platinum."""
from collections import deque

from first_gym import DIRECTIONS, POKEMON_ACTOR_LOCAL_ID, StoryFailure, main
from sixth_gym import Controller as SixthGymController

ICICLE_BADGE = 6
CANALAVE_RIVAL_LIBRARY = 25  # CanalaveCity_RivalLibrary
VALOR_CAVERN_SATURN = 4
LAKE_VERITY_MARS = 6
SNOWPOINT_CANDICE = 2


class SlideModel:
    """Learned moves for a sliding puzzle such as Candice's ice gym.

    Ice speed depends on sub-tile terrain heights, and a snowball only breaks
    when the player slides into it fast enough, so moves are not simulated.
    Each one is tried in the game and recorded with the tiles it crossed; it
    is assumed to repeat while no object on those tiles (or the tile it
    stopped at) changed.
    """

    def __init__(self):
        self.moves = {}  # (tile, direction) -> (end, crossed tiles, objects then, objects removed)

    def record(self, tile, direction, end, crossed, before, after):
        self.moves[tile, direction] = end, frozenset(crossed), before, before - after

    def known(self, tile, direction, objects):
        move = self.moves.get((tile, direction))
        if move is None:
            return None
        end, crossed, before, removed = move
        if any((t in before) != (t in objects) for t in crossed):
            return None
        return end, objects - removed

    def plan(self, start, objects, goals):
        """Shortest known moves to a goal, or else to the nearest untried move:
        (directions, True if they reach a goal)."""
        first = start, frozenset(objects)
        previous = {first: None}
        queue = deque([first])
        untried = None
        while queue:
            state = queue.popleft()
            tile, objects = state
            if tile in goals:
                return self.path(previous, state), True
            for direction in range(4):
                result = self.known(tile, direction, objects)
                if result is None:
                    if untried is None:
                        untried = state, direction
                    continue
                after = result[0], frozenset(result[1])
                if after not in previous:
                    previous[after] = state, direction
                    queue.append(after)
        if untried is None:
            return None, False
        return self.path(previous, untried[0]) + [untried[1]], False

    @staticmethod
    def path(previous, state):
        directions = []
        while previous[state]:
            state, direction = previous[state]
            directions.append(direction)
        return directions[::-1]


class Controller(SixthGymController):
    max_frames = 1600000
    timeout = 18000
    target = 'Icicle Badge'
    final_checkpoint = 'icicle-badge'
    checkpoints = SixthGymController.checkpoints + ['mine-badge', 'library', 'lake-valor', 'lake-verity',
                                                    'mt-coronet', 'acuity', 'snowpoint']

    def chapters(self):
        return super().chapters() + [('library', self.canalave_library),
                                     ('lake-valor', self.lake_valor),
                                     ('lake-verity', self.lake_verity),
                                     ('mt-coronet', self.mt_coronet_north),
                                     ('acuity', self.reach_acuity),
                                     ('snowpoint', self.reach_snowpoint),
                                     ('icicle-badge', self.seventh_gym)]

    def canalave_library(self):
        if self.s['field']['map'] == self.map_id('CANALAVE_CITY_GYM'):
            yield from self.clear_canalave_gym(goals={(16, 26, 0)})
        yield from self.warp('CANALAVE_CITY')
        # The rival waits outside and walks to the library.
        yield from self.wait(lambda: self.idle() and self.var('VAR_CANALAVE_CITY_STATE') >= 3,
                             'rival heads to the library', progress=True)
        # He lets the player in once someone in the party knows Strength (Tropius).
        yield from self.talk(CANALAVE_RIVAL_LIBRARY, 'follow rival into the library')
        for floor in ('CANALAVE_LIBRARY_1F', 'CANALAVE_LIBRARY_2F', 'CANALAVE_LIBRARY_3F'):
            yield from self.warp(floor)
        yield from self.wait(lambda: self.idle() and self.var('VAR_CANALAVE_CITY_STATE') >= 4,
                             'hear Rowan about the lake Pokémon', progress=True)
        for floor in ('CANALAVE_LIBRARY_2F', 'CANALAVE_LIBRARY_1F', 'CANALAVE_CITY'):
            yield from self.warp(floor)
        yield from self.wait(lambda: self.idle() and self.var('VAR_CANALAVE_CITY_STATE') >= 5,
                             'feel the Lake Valor explosion', progress=True)
        yield from self.save('library')

    def lake_valor(self):
        yield from self.fly('VEILSTONE_CITY')
        yield from self.warp('ROUTE_214_GATE_TO_VEILSTONE_CITY')
        yield from self.warp('ROUTE_214')
        yield from self.travel(718, 762, 'take Route 214 south', arrival_map='VALOR_LAKEFRONT')
        yield from self.warp('LAKE_VALOR_DRAINED')
        yield from self.warp('VALOR_CAVERN')
        yield from self.talk(VALOR_CAVERN_SATURN, 'defeat Commander Saturn')
        if not self.flag('FLAG_DEFEATED_COMMANDER_SATURN_VALOR_CAVERN'):
            raise StoryFailure('Saturn battle did not finish')
        yield from self.save('lake-valor')

    def lake_verity(self):
        if self.s['field']['map'] == self.map_id('VALOR_CAVERN'):
            yield from self.warp('LAKE_VALOR_DRAINED')  # Fly needs the open sky.
        yield from self.fly('TWINLEAF_TOWN')
        yield from self.travel(112, 857, 'leave Twinleaf for Lake Verity')
        yield from self.travel(80, 843, 'reach Lake Verity', arrival_map='LAKE_VERITY')
        yield from self.wait(lambda: self.idle() and self.var('VAR_LAKE_VERITY_PROF_ROWAN_STATE') >= 1,
                             'meet Rowan at Lake Verity', progress=True)
        yield from self.talk(LAKE_VERITY_MARS, 'defeat Commander Mars')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_TEAM_GALACTIC_LEFT_LAKE_VERITY'),
                             'Team Galactic leaves Lake Verity', progress=True)
        yield from self.save('lake-verity')

    def mt_coronet_north(self):
        yield from self.fly('CELESTIC_TOWN')
        # Random encounters can otherwise exhaust the lead's PP before Route 217.
        yield from self.heal('CELESTIC_TOWN')
        self.clear_obstacles = True
        try:
            yield from self.travel(430, 527, 'take Route 211 west', arrival_map='ROUTE_211_EAST')
            for destination in ('MT_CORONET_1F_NORTH_ROOM_1', 'MT_CORONET_B1F',
                                'MT_CORONET_1F_NORTH_ROOM_2', 'ROUTE_216'):
                yield from self.warp(destination)
        finally:
            self.clear_obstacles = False
        yield from self.save('mt-coronet')

    def reach_acuity(self):
        yield from self.travel(302, 383, 'cross Route 216', arrival_map='ROUTE_217')
        yield from self.travel(302, 376, 'meet Maylene on Route 217',
                               until=lambda: self.var('VAR_ROUTE_217_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_ROUTE_217_STATE') >= 1,
                             'talk with Maylene', progress=True)
        yield from self.travel(305, 250, 'cross Route 217 north', arrival_map='ACUITY_LAKEFRONT')
        yield from self.save('acuity')

    def reach_snowpoint(self):
        yield from self.travel(310, 244, 'meet rival at Lake Acuity',
                               until=lambda: self.var('VAR_ACUITY_LAKEFRONT_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_ACUITY_LAKEFRONT_STATE') >= 1,
                             'rival tells about the Snowpoint gym', progress=True)
        yield from self.travel(360, 235, 'reach Snowpoint City', arrival_map='SNOWPOINT_CITY')
        yield from self.heal('SNOWPOINT_CITY')
        yield from self.save('snowpoint')

    def slide_objects(self):
        f = self.s['field']
        return frozenset((o[1], o[2]) for o in f['objects']
                         if o[0] < POKEMON_ACTOR_LOCAL_ID and (o[1], o[2]) != (f['x'], f['z']))

    def settled(self):
        f = self.s.get('field')
        return bool(f) and not f['busy'] and not f['moving'] and not self.s.get('battle') and not self.s.get('menu')

    def slide(self, direction, label):
        """Press one direction from rest and follow the move to its end.

        Returns (end, crossed tiles), or None if a battle interrupted it."""
        f = self.s['field']
        start, battles = (f['x'], f['z']), self.s.get('battles')
        key = DIRECTIONS[direction][2]
        crossed, frame = {start}, self.s['frame']
        self.objective = label
        # Hold until the player leaves the tile (a first press may only turn).
        while (self.s['field']['x'], self.s['field']['z']) == start and self.s['frame'] - frame < 40:
            if self.s['field']['busy'] or self.s.get('battle'):
                break
            yield from self.tick(key)
        quiet = 0
        while quiet < 6:
            f = self.s.get('field')
            if f:
                crossed.add((f['x'], f['z']))
            quiet = quiet + 1 if self.settled() else 0
            # Trainers who spot the player talk first: advance that like any dialogue.
            busy = not f or self.s.get('battle') or self.s.get('menu') or (f['busy'] and not f['moving'])
            keys, touch = self.auto() if busy else (0, None)
            yield from self.tick(keys, touch)
            if self.s['frame'] - frame > 30000:
                raise StoryFailure(f'timeout: {label}')
        if self.s.get('battles') != battles:
            return None
        f = self.s['field']
        end = f['x'], f['z']
        # The tile that stopped the move matters too: a snowball there may break later.
        dx, dz, _ = DIRECTIONS[direction]
        crossed.add((end[0] + dx, end[1] + dz))
        return end, crossed

    def clear_snowpoint_gym(self, goals=None):
        """Slide next to Candice, or to one of the given tiles."""
        if goals is None:
            candice = next(o for o in self.s['field']['objects'] if o[3] == SNOWPOINT_CANDICE)
            goals = {(candice[1] + dx, candice[2] + dz) for dx, dz, _ in DIRECTIONS}
        model = SlideModel()
        for attempt in range(600):
            yield from self.wait(self.settled, 'observe Snowpoint gym')
            f = self.s['field']
            tile = f['x'], f['z']
            if tile in goals:
                return
            objects = self.slide_objects()
            directions, solved = model.plan(tile, objects, goals)
            if directions is None:
                raise StoryFailure(f'no Snowpoint gym move left to try from {tile}')
            for i, direction in enumerate(directions):
                tile, objects = (self.s['field']['x'], self.s['field']['z']), self.slide_objects()
                expected = model.known(tile, direction, objects)
                result = yield from self.slide(direction, f'Snowpoint gym: slide {"UDLR"[direction]} from {tile[0]},{tile[1]}'
                                               + ('' if solved else ' (exploring)'))
                if result is None:
                    break  # A trainer battle: plan again from the new state.
                end, crossed = result
                model.record(tile, direction, end, crossed, objects, self.slide_objects())
                if expected is None or expected[0] != end:
                    break  # Learned something new: plan again.
        raise StoryFailure('Snowpoint gym took too many moves')

    def seventh_gym(self):
        yield from self.warp('SNOWPOINT_CITY_GYM')
        yield from self.clear_snowpoint_gym()
        yield from self.talk(SNOWPOINT_CANDICE, 'defeat Candice')
        if not self.s.get('badges', 0) & (1 << ICICLE_BADGE):
            raise StoryFailure('Candice battle ended without Icicle Badge')
        yield from self.tick(shot=1)
        yield from self.save('icicle-badge')

    def verify_completion(self):
        super().verify_completion()
        if not self.s.get('badges', 0) & (1 << ICICLE_BADGE):
            raise StoryFailure('reloaded save lost Icicle Badge')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
