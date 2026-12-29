#!/usr/bin/env python3
"""Extend the normal story route through Maylene's Cobble Badge in Platinum."""
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import re

from first_gym import DIRECTIONS, ROOT, UP, StoryFailure, main
from third_gym import Controller as ThirdGymController

COBBLE_BADGE = 2
VEILSTONE_GYM_OBJECT = 0xFD  # Punching bags and tire stacks (overlay008/gym_features.c)
MAYLENE = (12, 4)


class PunchingBagRules:
    """The gym's bag movement, read from overlay008/gym_features.c.

    A kicked bag slides along its track until a tile flags it: the end of the
    track, a blocked direction, a stop point or a tire stack ahead, which it
    topples. Bags ignore each other and the player.
    """

    def __init__(self):
        source = (ROOT / 'src/overlay008/gym_features.c').read_text()
        body = source[source.index('sVeilstoneTileBehaviors['):]
        self.behavior = [int(v) for v in re.findall(r'\d+', body[body.index('{') + 1:body.index('};')])]

    def flags(self, x, z, dx, dz, stacks):
        behavior = self.behavior[x + z * 32]
        flags = 4 if behavior == 4 else 0
        if (behavior == 3 and dx) or (behavior == 5 and dx < 0):
            flags |= 1
        if self.behavior[x + dx + (z + dz) * 32] == 1:
            flags |= 1
        if (x + dx, z + dz) in stacks:
            flags |= 2
        return flags

    def kick(self, bag, dx, dz, stacks):
        """Where the bag stops and the stacks left, or None if it can't move."""
        if self.flags(*bag, dx, dz, stacks) not in (0, 4):
            return None
        x, z = bag
        while True:
            x, z = x + dx, z + dz
            flags = self.flags(x, z, dx, dz, stacks)
            if flags:
                return (x, z), stacks - {(x + dx, z + dz)} if flags & 2 else stacks

    def plan(self, start, bags, stacks, blocked, goals):
        """Fewest kicks until a goal tile is reachable: [(stand, direction, bag, stop)].

        blocked holds walls and people; bags and stacks block the player too.
        """
        def region(origin, bags, stacks):
            seen, queue = {origin}, deque([origin])
            while queue:
                x, z = queue.popleft()
                for dx, dz, _ in DIRECTIONS:
                    tile = x + dx, z + dz
                    if (tile not in seen and 0 <= tile[0] < 32 and 0 <= tile[1] < 32 and tile not in blocked
                            and tile not in bags and tile not in stacks):
                        seen.add(tile)
                        queue.append(tile)
            return seen

        bags, stacks = tuple(sorted(bags)), frozenset(stacks)
        reach = region(start, bags, stacks)
        first = bags, stacks, min(reach)
        previous = {first: None}
        queue = deque([(bags, stacks, reach)])
        while queue:
            bags, stacks, reach = queue.popleft()
            if reach & goals:
                key, steps = (bags, stacks, min(reach)), []
                while previous[key]:
                    key, step = previous[key]
                    steps.append(step)
                return steps[::-1]
            for bag in bags:
                for direction, (dx, dz, _) in enumerate(DIRECTIONS):
                    stand = bag[0] - dx, bag[1] - dz
                    result = self.kick(bag, dx, dz, stacks) if stand in reach else None
                    if not result:
                        continue
                    stop, left = result
                    moved = tuple(sorted(stop if b == bag else b for b in bags))
                    after = region(stand, moved, left)
                    key = moved, left, min(after)
                    if key not in previous:
                        previous[key] = (bags, stacks, min(reach)), (stand, direction, bag, stop)
                        queue.append((moved, left, after))
        return None


class Controller(ThirdGymController):
    max_frames = 650000
    timeout = 7200
    target = 'Cobble Badge'
    final_checkpoint = 'cobble-badge'
    checkpoints = ThirdGymController.checkpoints + ['relic-badge', 'solaceon', 'route215', 'route215-west',
                                                    'route215-central', 'veilstone']

    def chapters(self):
        return super().chapters() + [('solaceon', self.reach_solaceon),
                                     ('route215', self.reach_route215),
                                     ('route215-west', self.cross_western_bridge),
                                     ('route215-central', self.cross_central_bridge),
                                     ('veilstone', self.reach_veilstone),
                                     ('cobble-badge', self.fourth_gym)]

    def leave_hearthome_gym(self):
        for destination in ('HEARTHOME_CITY_GYM_ENTRANCE_ROOM', 'HEARTHOME_CITY'):
            yield from self.warp(destination)

    def reach_solaceon(self):
        if self.s['field']['map'] == self.map_id('HEARTHOME_CITY_GYM_LEADER_ROOM'):
            yield from self.leave_hearthome_gym()
        yield from self.warp('ROUTE_209_GATE_TO_HEARTHOME_CITY')
        yield from self.warp('ROUTE_209')
        yield from self.travel(560, 662, 'travel north to Solaceon', arrival_map='SOLACEON_TOWN')
        yield from self.save('solaceon')

    def north_from_solaceon(self):
        yield from self.travel(570, 602, 'take Route 210 north', arrival_map='ROUTE_210_SOUTH')
        # Stay behind Ava and Matt. The pathfinder prefers the grass-free lane in their sight.
        for z in (617, 616, 615, 614):
            yield from self.travel(564, z, 'pass east of Ava and Matt')

    def reach_route215(self):
        yield from self.north_from_solaceon()
        yield from self.travel(608, 600, 'take Route 215 east', arrival_map='ROUTE_215')
        yield from self.save('route215')

    def cross_western_bridge(self):
        # Leave the raised western path by its stairs, then cross beneath the
        # north/south bridge. The flat grid alone cannot distinguish its levels.
        for x, z in ((587, 590), (600, 590)):
            yield from self.travel(x, z, 'cross beneath Route 215 western bridge')
        yield from self.save('route215-west')

    def cross_central_bridge(self):
        # The central route first goes over the north/south bridge, back west
        # over the upper bridge, down its stairs, then east underneath both.
        for x, z in ((611, 599), (614, 583), (601, 583),
                     (604, 578), (608, 584), (619, 590)):
            yield from self.travel(x, z, f'cross Route 215 central bridges via {x},{z}')
        yield from self.save('route215-central')

    def reach_veilstone(self):
        yield from self.warp('ROUTE_215_GATE_TO_VEILSTONE_CITY')
        yield from self.warp('VEILSTONE_CITY')
        yield from self.save('veilstone')

    def heal(self, city):
        yield from self.warp(f'{city}_POKECENTER_1F')
        yield from self.walk(8, 6, f'heal in {city}')
        for _ in range(8):
            yield from self.tick(UP)
        yield from self.wait(lambda: self.s.get('field', {}).get('busy', False), f'ask {city} nurse to heal', limit=240)
        yield from self.wait(self.idle, f'finish {city} healing')
        yield from self.warp(city)

    def observe(self, state):
        super().observe(state)
        walls = (state.get('field') or {}).get('gym_walls')
        if walls:
            self.gym_walls = {(i % 32, i // 32) for i, wall in enumerate(walls) if wall == '1'}

    def gym_objects(self):
        f = self.s['field']
        bags = {tuple(bag) for bag in f['punching_bags']}
        stacks = {(o[1], o[2]) for o in f['objects'] if o[0] == VEILSTONE_GYM_OBJECT} - bags
        people = {(o[1], o[2]) for o in f['objects'] if o[0] < VEILSTONE_GYM_OBJECT and (o[1], o[2]) != (f['x'], f['z'])}
        return bags, stacks, people

    def kick_bag(self, stand, direction, bag, stop):
        label = f'kick punching bag at {bag[0]},{bag[1]}'
        key = DIRECTIONS[direction][2]
        # Walking into a bag kicks it; the first press may only turn the player.
        def controls():
            f = self.s['field']
            if f['busy'] or f['moving'] or bag not in self.gym_objects()[0]:
                return 0, None
            return self.pulse(key), None
        yield from self.wait(lambda: self.idle() and stop in self.gym_objects()[0] and bag not in self.gym_objects()[0],
                             label, limit=1200, controls=controls)

    def plan_in_background(self, *args):
        # A search can take seconds; the bridge needs an input every frame.
        with ThreadPoolExecutor(1) as pool:
            future = pool.submit(PunchingBagRules.plan, *args)
            while not future.done():
                yield from self.tick()
            return future.result()

    def clear_veilstone_gym(self):
        # Trainers who spot the player walk up and stay where the battle was,
        # which can close a corridor. The plan is made again from the live
        # state whenever people moved or a bag didn't end where expected.
        rules = PunchingBagRules()
        maylene = {(MAYLENE[0] + dx, MAYLENE[1] + dz) for dx, dz, _ in DIRECTIONS}
        plan, planned = [], None
        for _ in range(40):
            yield from self.wait(lambda: self.idle() and getattr(self, 'gym_walls', None), 'observe Veilstone gym')
            f = self.s['field']
            state = self.gym_objects()
            if state != planned:
                self.objective = 'plan Veilstone gym kicks'
                plan = yield from self.plan_in_background(rules, (f['x'], f['z']), state[0], state[1],
                                                          self.gym_walls | state[2], maylene)
                if plan is None:
                    raise StoryFailure(f'no punching bag plan from {f["x"]},{f["z"]}')
                planned = state
            if not plan:
                return
            stand, direction, bag, stop = plan.pop(0)
            people = state[2]
            yield from self.walk(*stand, f'kick punching bag at {bag[0]},{bag[1]}: approach',
                                 until=lambda: self.idle() and self.gym_objects()[2] != people)
            if self.gym_objects()[2] != people:
                planned = None
                continue
            yield from self.kick_bag(stand, direction, bag, stop)
            dx, dz, _ = DIRECTIONS[direction]
            bags, stacks, _ = planned
            planned = bags - {bag} | {stop}, rules.kick(bag, dx, dz, frozenset(stacks))[1], people
        raise StoryFailure('Veilstone gym needed too many kicks')

    def fourth_gym(self):
        yield from self.heal('VEILSTONE_CITY')
        yield from self.warp('VEILSTONE_CITY_GYM')
        yield from self.clear_veilstone_gym()
        yield from self.talk(2, 'defeat Maylene')
        if not self.s.get('badges', 0) & (1 << COBBLE_BADGE):
            raise StoryFailure('Maylene battle ended without Cobble Badge')
        yield from self.tick(shot=1)
        yield from self.save('cobble-badge')

    def verify_completion(self):
        super().verify_completion()
        if not self.s.get('badges', 0) & (1 << COBBLE_BADGE):
            raise StoryFailure('reloaded save lost Cobble Badge')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
