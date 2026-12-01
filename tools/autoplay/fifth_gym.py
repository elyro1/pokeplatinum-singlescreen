#!/usr/bin/env python3
"""Extend the normal story route through Crasher Wake's Fen Badge in Platinum."""
from collections import deque
import json

from first_gym import B, DIRECTIONS, POKEMON_ACTOR_LOCAL_ID, ROOT, StoryFailure, main
from fourth_gym import Controller as FourthGymController

FEN_BADGE = 3
VEILSTONE_COUNTERPART = 16  # VeilstoneCity_Counterpart
PASTORIA_WAKE = 5           # PastoriaGym_Wake
# Button scripts (PastoriaGym_*Button) -> water level, in the bridge's
# PastoriaGymPressedButton order: orange (low), green (middle), blue (high).
PASTORIA_BUTTON_LEVELS = {2: 2, 3: 1, 4: 0}


class PastoriaGym:
    """Wake's gym: three buttons set the water level, which decides the steps
    between the raised floors. The bridge reports, for each level, the blocked
    directions of every tile (simulated with the game's own collision)."""

    def __init__(self, size, moves):
        self.width, self.height = size
        self.moves = moves
        events = json.loads((ROOT / 'res/field/events/events_pastoria_city_gym.json').read_text())
        self.buttons = {(c['x'], c['z']): PASTORIA_BUTTON_LEVELS[c['script']] for c in events['coord_events']}

    def blocked(self, level, x, z, direction):
        # 'x': the tile's block wasn't loaded yet. Assume it is open; the
        # bridge reports it once the player comes closer.
        digit = self.moves[level][x + z * self.width]
        return digit != 'x' and int(digit, 16) >> direction & 1

    def merged(self, size, moves):
        """This gym's knowledge updated with a newer report."""
        if tuple(size) != (self.width, self.height):
            return PastoriaGym(size, moves)
        return PastoriaGym(size, [''.join(o if n == 'x' else n for n, o in zip(new, old))
                                  for new, old in zip(moves, self.moves)])

    def plan(self, start, level, people, goals):
        """Shortest walk to a goal tile as [(tile, level after the step)].

        Stepping onto a button of another colour presses it.
        """
        first = (start, level)
        previous = {first: None}
        queue = deque([first])
        while queue:
            state = queue.popleft()
            (x, z), level = state
            if (x, z) in goals:
                steps = []
                while previous[state]:
                    steps.append(state)
                    state = previous[state]
                return steps[::-1]
            for direction, (dx, dz, _) in enumerate(DIRECTIONS):
                tile = x + dx, z + dz
                if self.blocked(level, x, z, direction) or tile in people:
                    continue
                after = tile, self.buttons.get(tile, level)
                if after not in previous:
                    previous[after] = state
                    queue.append(after)
        return None


class Controller(FourthGymController):
    max_frames = 800000
    timeout = 9000
    target = 'Fen Badge'
    final_checkpoint = 'fen-badge'
    checkpoints = FourthGymController.checkpoints + ['cobble-badge', 'warehouse', 'valor-lakefront', 'pastoria']

    def chapters(self):
        return super().chapters() + [('warehouse', self.galactic_warehouse),
                                     ('valor-lakefront', self.reach_valor_lakefront),
                                     ('pastoria', self.reach_pastoria),
                                     ('fen-badge', self.fifth_gym)]

    def galactic_warehouse(self):
        # Leaving Maylene's gym, the counterpart asks for help at the Galactic
        # warehouse: a tag battle, then Looker leads the way inside.
        yield from self.warp('VEILSTONE_CITY')
        yield from self.wait(lambda: self.idle() and self.var('VAR_VEILSTONE_CITY_COUNTERPART_NEEDS_HELP_STATE') >= 2,
                             'counterpart asks for help', progress=True)
        yield from self.talk(VEILSTONE_COUNTERPART, 'team up with counterpart at the warehouse')
        yield from self.wait(lambda: self.idle() and self.var('VAR_PASTORIA_CITY_STATE') >= 1,
                             'search Galactic warehouse with Looker', progress=True)
        yield from self.save('warehouse')

    def reach_valor_lakefront(self):
        yield from self.warp('VEILSTONE_CITY')
        yield from self.warp('ROUTE_214_GATE_TO_VEILSTONE_CITY')
        yield from self.warp('ROUTE_214')
        yield from self.travel(718, 762, 'take Route 214 south', arrival_map='VALOR_LAKEFRONT')
        yield from self.save('valor-lakefront')

    def reach_pastoria(self):
        # The hotel grounds are walled off from the beach; the lobby has doors
        # on both sides.
        yield from self.travel(706, 812, 'reach Hotel Grand Lake')
        yield from self.warp('GRAND_LAKE_ROUTE_213_LOBBY', index=1)
        yield from self.warp('ROUTE_213', index=1)
        yield from self.travel(647, 812, 'follow Route 213 west')
        yield from self.warp('ROUTE_213_GATE_TO_PASTORIA_CITY')
        yield from self.warp('PASTORIA_CITY')
        yield from self.heal('PASTORIA_CITY')
        # The rival waits for the player in front of the gym.
        yield from self.travel(589, 828, 'meet rival at Pastoria gym',
                               until=lambda: self.var('VAR_PASTORIA_CITY_STATE') >= 2)
        yield from self.wait(lambda: self.idle() and self.var('VAR_PASTORIA_CITY_STATE') >= 2,
                             'defeat rival in Pastoria', progress=True)
        yield from self.save('pastoria')

    def step_to(self, tile, level, label):
        """One step: 'done', 'interrupted' (a trainer saw the player) or 'blocked'."""
        key = next(k for dx, dz, k in DIRECTIONS
                   if (self.s['field']['x'] + dx, self.s['field']['z'] + dz) == tile)
        start = self.s['frame']
        self.objective = label
        while True:
            f = self.s['field']
            if (f['x'], f['z']) == tile:
                # A button's coord event starts a frame or two after the step.
                yield from self.wait(lambda: self.idle() and self.s['field'].get('pastoria_water') == level,
                                     label, limit=600)
                return 'done'
            if f['busy'] or self.s.get('battle') or self.s.get('menu'):
                yield from self.wait(self.idle, label + ': interruption', progress=True)
                return 'interrupted'
            if self.s['frame'] - start > 240:
                return 'blocked'
            yield from self.tick(B if f['moving'] else key | B)

    def clear_pastoria_gym(self, goals=None):
        """Walk next to Wake, or to one of the given tiles."""
        if goals is None:
            wake = next(o for o in self.s['field']['objects'] if o[3] == PASTORIA_WAKE)
            goals = {(wake[1] + dx, wake[2] + dz) for dx, dz, _ in DIRECTIONS}
        blocked = interrupted = 0
        while True:
            yield from self.wait(lambda: self.idle() and 'pastoria_water' in self.s['field']
                                 and getattr(self, 'pastoria_gym', None), 'observe Pastoria gym')
            f = self.s['field']
            start, level = (f['x'], f['z']), f['pastoria_water']
            if start in goals:
                return
            # Trainers who battled the player stay where they stopped: plan again
            # from the live positions after every interruption.
            people = {(o[1], o[2]) for o in f['objects']
                      if o[0] < POKEMON_ACTOR_LOCAL_ID and (o[1], o[2]) != start}
            plan = self.pastoria_gym.plan(start, level, people, goals)
            if plan is None:
                raise StoryFailure(f'no Pastoria gym route from {start} at water level {level}')
            known = self.pastoria_gym
            for tile, after in plan:
                result = yield from self.step_to(tile, after, f'Pastoria gym: step to {tile[0]},{tile[1]} (water {after})')
                if result != 'done':
                    blocked += result == 'blocked'
                    interrupted += result == 'interrupted'
                    break
                if self.pastoria_gym is not known:
                    break  # More of the gym was loaded: plan with it.
            if blocked > 30 or interrupted > 60:
                raise StoryFailure('Pastoria gym route kept failing')

    def observe(self, state):
        super().observe(state)
        f = state.get('field') or {}
        if 'gym_moves' in f:
            old = getattr(self, 'pastoria_gym', None)
            self.pastoria_gym = (old.merged(f['gym_size'], f['gym_moves']) if old
                                 else PastoriaGym(f['gym_size'], f['gym_moves']))

    def fifth_gym(self):
        yield from self.warp('PASTORIA_CITY_GYM')
        yield from self.clear_pastoria_gym()
        yield from self.talk(PASTORIA_WAKE, 'defeat Crasher Wake')
        if not self.s.get('badges', 0) & (1 << FEN_BADGE):
            raise StoryFailure('Wake battle ended without Fen Badge')
        yield from self.tick(shot=1)
        yield from self.save('fen-badge')

    def verify_completion(self):
        super().verify_completion()
        if not self.s.get('badges', 0) & (1 << FEN_BADGE):
            raise StoryFailure('reloaded save lost Fen Badge')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
