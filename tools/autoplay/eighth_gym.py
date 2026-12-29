#!/usr/bin/env python3
"""Extend the normal story route through Volkner's Beacon Badge in Platinum."""
from collections import deque
from functools import cache
import heapq
import json
import re
import struct

from bag_controls import BagControls
from distortion_world import DistortionWorld
from first_gym import (B, BOULDER, CUT_TREE, DIRECTIONS, DOWN, FIELD_MOVE_OBSTACLE_COST, POKEMON_ACTOR_LOCAL_ID,
                       POKEMON_ACTOR_STEP_COST, RIGHT, ROCK_CLIMB_BEHAVIORS, ROCK_SMASH, ROOT, SURF_BEHAVIORS, UP,
                       WATER_BEHAVIORS, StoryFailure, main)
from seventh_gym import Controller as SeventhGymController

BEACON_BADGE = 7
ITEM_GALACTIC_KEY = 440
VEILSTONE_GRUNT_STORAGE_KEY = 13  # VeilstoneCity_GruntMStorageKey
GALACTIC_KEY_ITEM = 7237          # The item ball on Galactic HQ B2F
VISTA_LIGHTHOUSE_VOLKNER = 4
SUNYSHORE_VOLKNER = 4             # SunyshoreGymRoom3_Volkner
HQ_DOOR_1F = 6                    # GalacticHQ1F_Door
HQ_DOOR_4F = 2                    # GalacticHQ4F_Door
CONTROL_ROOM_SATURN = 3


@cache
def events(name):
    return json.loads((ROOT / f'res/field/events/events_{name.lower()}.json').read_text())


def narc_members(data):
    offset, ranges, payload = 16, None, None
    while offset < len(data):
        tag, size = struct.unpack_from('<4sI', data, offset)
        if size < 8 or offset + size > len(data):
            raise StoryFailure('invalid terrain archive block size')
        if tag == b'BTAF':
            ranges = [struct.unpack_from('<II', data, offset + 12 + i * 8)
                      for i in range(struct.unpack_from('<H', data, offset + 8)[0])]
        elif tag == b'GMIF':
            payload = data[offset + 8:offset + size]
        offset += size
    if ranges is None or payload is None:
        raise StoryFailure('missing terrain archive index or data')
    return [payload[a:b] for a, b in ranges]


class LandData:
    """Terrain attributes of map blocks, read from the runtime's own land data,
    so routes are planned over tiles the player hasn't come near yet."""

    def __init__(self, runtime):
        self.land = narc_members((runtime / 'fielddata/land_data/land_data.narc').read_bytes())
        self.matrices = narc_members((runtime / 'fielddata/mapmatrix/map_matrix.narc').read_bytes())
        self.layouts = {}

    def layout(self, matrix):
        """(width, height, land data IDs, map header IDs or None) of a map matrix."""
        if matrix not in self.layouts:
            data = self.matrices[matrix]
            width, height, has_headers, has_altitudes, name_length = data[:5]
            offset, count = 5 + name_length, width * height
            headers = struct.unpack_from(f'<{count}H', data, offset) if has_headers else None
            offset += has_headers * count * 2 + has_altitudes * count
            self.layouts[matrix] = width, height, struct.unpack_from(f'<{count}H', data, offset), headers
        return self.layouts[matrix]

    def map_tiles(self, matrix, header):
        """All tiles of one map header: (x, z) -> attributes."""
        width, height, ids, headers = self.layout(matrix)
        tiles = {}
        for i in range(width * height):
            if headers and headers[i] != header:
                continue
            attrs = self.block(matrix, i % width, i // width)
            for j, attr in enumerate(attrs or ()):
                tiles[i % width * 32 + j % 32, i // width * 32 + j // 32] = attr
        return tiles

    def block(self, matrix, bx, bz):
        """The block's 32x32 attributes, or None outside the matrix."""
        width, height, ids, _ = self.layout(matrix)
        if not (0 <= bx < width and 0 <= bz < height) or ids[bx + bz * width] >= len(self.land):
            return None
        return struct.unpack_from('<1024H', self.land[ids[bx + bz * width]], 16)


class SunyshoreGym:
    """Volkner's gym: in each room, every button turns all the gears together,
    and a gear's arms block different tiles in each of the four rotation
    states. Regions, the blocked regions per state and the buttons come from
    overlay008/gym_features.c and the rooms' scripts and events."""

    BUTTONS = {'SUNYSHORE_GYM_BUTTON_NORMAL': 1, 'SUNYSHORE_GYM_BUTTON_REVERSE': -1, 'SUNYSHORE_GYM_BUTTON_DOUBLE': 2}

    def __init__(self, room, tiles):
        source = (ROOT / 'src/overlay008/gym_features.c').read_text()
        body = source[source.index(f'sSunyshoreRoom{room + 1}CollisionRegions['):]
        body = body[:body.index('};')]
        regions = [tuple(map(int, r)) for r in re.findall(
            r'\.x = (\d+), \.z = (\d+), \.sizeX = (\d+), \.sizeZ = (\d+)', body)]
        lists = source[source.index('sSunyshoreCollisionLists['):]
        count = int(re.findall(r'\.numRegions = (\d+)', lists)[room])
        self.blocked = []
        for state in range(4):
            body = source[source.index(f'sSunyshoreRoom{room + 1}State{state}Collisions[] = {{'):]
            listed = [int(v) for v in re.findall(r'\d+', body[body.index('{'):body.index('}')])][:count]
            self.blocked.append({(x + dx, z + dz) for i in listed for x, z, w, h in [regions[i]]
                                 for dx in range(w) for dz in range(h)})
        name = f'SUNYSHORE_CITY_GYM_ROOM_{room + 1}'
        script = (ROOT / f'res/field/scripts/scripts_{name.lower()}.s').read_text()
        entries = re.findall(r'ScriptEntry (\w+)', script)
        turns = {}
        for i, entry in enumerate(entries):
            body = script[script.index(entry + ':'):]
            body = body[:body.index('End')]
            press = re.search(r'PressSunyshoreGymButton (\w+)', body)
            if press:
                turns[i + 1] = self.BUTTONS[press.group(1)]
        self.buttons = {(c['x'], c['z']): turns[c['script']] for c in events(name)['coord_events']}
        self.tiles = tiles

    def walkable(self, tile, rotation):
        attr = self.tiles.get(tile)
        return attr is not None and not attr & 0x8000 and tile not in self.blocked[rotation]

    def plan(self, start, rotation, people, goals, barriers=()):
        """Shortest walk to a goal tile as [(tile, rotation after the step)]."""
        first = start, rotation
        previous = {first: None}
        queue = deque([first])
        while queue:
            state = queue.popleft()
            (x, z), rotation = state
            if (x, z) in goals:
                steps = []
                while previous[state]:
                    steps.append(state)
                    state = previous[state]
                return steps[::-1]
            for dx, dz, _ in DIRECTIONS:
                tile = x + dx, z + dz
                if not self.walkable(tile, rotation) or tile in people or (state, tile) in barriers:
                    continue
                after = tile, (rotation + self.buttons.get(tile, 0)) % 4
                if after not in previous:
                    previous[after] = state
                    queue.append(after)
        return None


class Controller(BagControls, DistortionWorld, SeventhGymController):
    restore_battles = ('spear-pillar',)
    max_frames = 2600000
    timeout = 30000
    target = 'Beacon Badge'
    final_checkpoint = 'beacon-badge'
    checkpoints = SeventhGymController.checkpoints + ['icicle-badge', 'lake-acuity', 'galactic-key', 'galactic-hq',
                                                     'mt-coronet-summit', 'spear-pillar', 'dw-b1f', 'dw-b2f-cynthia',
                                                     'dw-b3f-cyrus', 'dw-uxie-boulder', 'dw-mesprit-boulder',
                                                     'dw-azelf-boulder', 'dw-boulders', 'dw-b7f', 'giratina', 'sandgem',
                                                     'sunyshore', 'lighthouse']

    preload = False  # Chapters that plan over unseen land data turn this on.

    def __init__(self, build, start_at=None):
        super().__init__(build, start_at)
        self.land_data = LandData(build / 'pokeplatinum')
        self.walk_graphs = {}  # matrix -> {tile: [(height, blocked, landing layers)]}, the bridge's flood fills
        self.preloaded = set()

    def path_step(self, f, goal):
        """Like the walker's search, but over (tile, height layer) where the
        bridge's flood fill knows the layers of a cave."""
        graph = self.walk_graphs.get(f.get('matrix'))
        start = f['x'], f['z']
        if not self.preload or not graph or start not in graph:
            return super().path_step(f, goal)
        matrix = f['matrix']
        height = f['height'] / 4096
        layer = min(range(len(graph[start])), key=lambda i: abs(graph[start][i][0] - height))
        others = [o for o in f['objects'] if (o[1], o[2]) != start]
        actors = {(o[1], o[2]) for o in others if o[0] >= POKEMON_ACTOR_LOCAL_ID}
        obstacles = {(o[1], o[2]) for o in others if o[0] < POKEMON_ACTOR_LOCAL_ID} | self.avoid
        clearable, boulders = set(), set()
        if self.clear_obstacles:
            clearable = {(o[1], o[2]) for o in others if o[3] in (CUT_TREE, ROCK_SMASH)}
            boulders = {(o[1], o[2]) for o in others if o[3] == BOULDER}
            obstacles -= clearable | boulders
        queue = [(0, 0, 0, (start, layer), 0)]
        seen, pushed = set(), 0
        while queue:
            _, cost, _, state, first = heapq.heappop(queue)
            if state in seen:
                continue
            seen.add(state)
            p, layer = state
            if p == goal or (goal in obstacles and abs(p[0] - goal[0]) + abs(p[1] - goal[1]) == 1):
                return first
            entry = graph[p][layer] if layer is not None and layer < len(graph.get(p, ())) else None
            for direction, (dx, dz, key) in enumerate(DIRECTIONS):
                q = p[0] + dx, p[1] + dz
                attr = self.tiles.get((matrix, *q), 0xffff)
                climbable = self.rock_climb and key in ROCK_CLIMB_BEHAVIORS.get(attr & 0xff, ())
                if entry is not None and not climbable:
                    if entry[1] >> direction & 1 and not (q == goal and attr & 0xff == 0x69):
                        continue
                    land = entry[2][direction]
                    after = q, (land if land >= 0 else None)
                else:
                    if attr & 0x8000 and not climbable and not (q == goal and attr & 0xff == 0x69):
                        continue
                    after = q, None
                if after in seen or q in obstacles or (matrix, p, q) in self.blocked:
                    continue
                if attr & 0xff in WATER_BEHAVIORS and not (self.surf and attr & 0xff in SURF_BEHAVIORS):
                    continue
                step_cost = 5 if attr & 0xff in (2, 3) else 1
                step_cost += 4 if climbable else 0
                step_cost += POKEMON_ACTOR_STEP_COST if q in actors else 0
                if q in clearable:
                    step_cost += FIELD_MOVE_OBSTACLE_COST
                elif q in boulders:
                    beyond = self.tiles.get((matrix, q[0] + dx, q[1] + dz))
                    if beyond is None or beyond & 0x8000 or (q[0] + dx, q[1] + dz) in obstacles | boulders:
                        continue
                    step_cost += FIELD_MOVE_OBSTACLE_COST
                heuristic = abs(q[0] - goal[0]) + abs(q[1] - goal[1])
                pushed += 1
                heapq.heappush(queue, (cost + step_cost + heuristic, cost + step_cost, pushed, after, first or key))
        # The flood fill only covers loaded land data: a goal beyond it needs the
        # walker's frontier search.
        return super().path_step(f, goal)

    def observe(self, state):
        super().observe(state)
        f = state.get('field')
        if self.preload and f and 'walk_graph' in f:
            # Tiles this flood fill reached replace what earlier ones found.
            graph = self.walk_graphs.setdefault(f['matrix'], {})
            fresh = {}
            for x, z, height, blocked, *lands in f['walk_graph']:
                fresh.setdefault((x, z), []).append((height, blocked, lands))
            graph.update(fresh)
        if not self.preload or not f or 'matrix' not in f:
            return
        matrix, bx, bz = f['matrix'], f['x'] // 32, f['z'] // 32
        for dz in range(-2, 3):
            for dx in range(-2, 3):
                key = matrix, bx + dx, bz + dz
                if key in self.preloaded:
                    continue
                self.preloaded.add(key)
                attrs = self.land_data.block(*key)
                for i, attr in enumerate(attrs or ()):
                    # Live observations stay authoritative.
                    self.tiles.setdefault((matrix, key[1] * 32 + i % 32, key[2] * 32 + i // 32), attr)

    def chapters(self):
        return super().chapters() + [(name, self.after_icicle_badge(chapter)) for name, chapter in [
            ('lake-acuity', self.lake_acuity),
            ('galactic-key', self.galactic_key),
            ('galactic-hq', self.galactic_hq),
            ('mt-coronet-summit', self.mt_coronet_summit),
            ('spear-pillar', self.spear_pillar),
            ('dw-b1f', self.dw_b1f),
            ('dw-b2f-cynthia', self.dw_b2f_cynthia),
            ('dw-b3f-cyrus', self.dw_b3f_cyrus),
            ('dw-uxie-boulder', self.dw_uxie),
            ('dw-mesprit-boulder', self.dw_mesprit),
            ('dw-azelf-boulder', self.dw_azelf),
            ('dw-boulders', self.dw_b6f_boulders),
            ('dw-b7f', self.dw_b7f),
            ('giratina', self.giratina),
            ('sandgem', self.sandgem_lab),
            ('sunyshore', self.reach_sunyshore),
            ('lighthouse', self.vista_lighthouse),
            ('beacon-badge', self.eighth_gym)]]

    def after_icicle_badge(self, chapter):
        # With the Icicle Badge, rocky walls can be climbed; routes from here
        # on also plan over land data the player hasn't seen yet.
        def run():
            self.rock_climb = self.preload = True
            yield from chapter()
        return run

    def matrix_of(self, name):
        if not hasattr(self, 'matrix_ids'):
            self.matrix_ids = {m: int(i) for m, i in re.findall(
                r'\[MAP_HEADER_(\w+)\] = \{[^}]*?\.mapMatrixID = map_matrix_(\d+)',
                (ROOT / 'include/data/map_headers.h').read_text())}
        return self.matrix_ids[name]

    def standing_objects(self, name):
        """Tiles of a map's objects that don't move and aren't hidden: doors,
        bollards, item balls, people looking one way. Trainers walk up to the
        player, and wanderers move aside, so neither counts."""
        tiles = set()
        for o in events(name)['object_events']:
            flag = o.get('hidden_flag', '0')
            if flag not in ('0', 0) and flag in self.flags and self.flag(flag):
                continue
            if str(o['script']).startswith('TRAINER_') or o.get('trainer_type', 'TRAINER_TYPE_NONE') != 'TRAINER_TYPE_NONE':
                continue
            if 'WANDER' in o.get('movement_type', '') or 'WALK' in o.get('movement_type', ''):
                continue
            tiles.add((o['x'], o['z']))
        return tiles

    def warp_route(self, goal_map, near=None):
        """The warps to take, as [(map name, warp index)], for the shortest walk
        from here to goal_map (next to the tile `near`, if given) over the maps'
        land data. Overworld maps (matrix 0) are only entered as the goal."""
        f = self.s['field']
        start = self.names[f['map']], f['x'], f['z']
        cache = {}

        def map_info(name):
            if name not in cache:
                matrix = self.matrix_of(name)
                cache[name] = (self.land_data.map_tiles(matrix, self.map_id(name)),
                               {(w['x'], w['z']): (i, w) for i, w in enumerate(events(name)['warp_events'])},
                               self.standing_objects(name))
            return cache[name]
        previous = {start: None}
        queue = deque([start])
        while queue:
            node = queue.popleft()
            name, x, z = node
            if name == goal_map and (near is None or abs(x - near[0]) + abs(z - near[1]) <= 1):
                route = []
                while previous[node]:
                    node, warp = previous[node]
                    if warp:
                        route.append(warp)
                return route[::-1]
            tiles, warps, objects = map_info(name)
            for dx, dz, _ in DIRECTIONS:
                tile = x + dx, z + dz
                if tile in warps:
                    index, warp = warps[tile]
                    destination = warp['dest_header_id'].removeprefix('MAP_HEADER_')
                    if destination != goal_map and self.matrix_of(destination) == 0:
                        continue
                    arrival = events(destination)['warp_events'][warp['dest_warp_id']]
                    after = destination, arrival['x'], arrival['z']
                    if after not in previous:
                        previous[after] = node, (name, index)
                        queue.append(after)
                    continue
                attr = tiles.get(tile)
                if attr is None or attr & 0x8000 or tile in objects:
                    continue
                after = name, *tile
                if after not in previous:
                    previous[after] = node, None
                    queue.append(after)
        raise StoryFailure(f'no warp route from {start} to {goal_map}')

    def go_to(self, goal_map, near=None):
        """Take warps (doors, stairs and warp panels) until in goal_map, in the
        part of it that reaches `near`."""
        for name, index in self.warp_route(goal_map, near):
            if self.names[self.s['field']['map']] != name:
                raise StoryFailure(f'route to {goal_map} expected to be in {name}')
            yield from self.take_warp(index, f'go to {goal_map}: warp {index} of {name}')

    def take_warp(self, index, label=None):
        """Walk onto warp `index` of the current map, which may lead to another
        spot of the same map (Galactic HQ warp panels), and arrive."""
        f = self.s['field']
        source = self.names[f['map']]
        warp = events(source)['warp_events'][index]
        destination = warp['dest_header_id'].removeprefix('MAP_HEADER_')
        arrival = events(destination)['warp_events'][warp['dest_warp_id']]
        label = label or f'take warp {index} of {source} to {destination}'

        def arrived():
            # Leaving through a door steps out of it; a panel leaves the player on its partner.
            f = self.s.get('field')
            return (f and not f['busy'] and f['map'] == self.map_id(destination)
                    and (destination != source or (f['x'], f['z']) == (arrival['x'], arrival['z'])))
        # Stepping onto another warp panel on the way would carry the player off.
        self.avoid = frozenset((w['x'], w['z']) for w in events(source)['warp_events']) - {(warp['x'], warp['z'])}
        try:
            while not arrived():
                f = self.s['field']
                if f['map'] != self.map_id(source) or (f['x'], f['z']) == (warp['x'], warp['z']):
                    break
                yield from self.walk(warp['x'], warp['z'], label, until=arrived)
        finally:
            self.avoid = frozenset()
        start = self.s['frame']
        while not arrived():
            if self.s['frame'] - start > 3000:
                raise StoryFailure(f'timeout: {label}')
            f = self.s.get('field')
            if f and not f['busy'] and not f['moving'] and f['map'] == self.map_id(source) \
                    and (f['x'], f['z']) == (warp['x'], warp['z']):
                # Stairs and doors need a step against them; panels fire on their own.
                behavior = self.tiles.get((f.get('matrix', f['map']), warp['x'], warp['z']), 0) & 0xff
                key = {0x5e: 16, 0x5f: 32, 0x62: 16, 0x63: 32, 0x64: 64, 0x65: 128, 0x69: 64,
                       0x6c: 16, 0x6d: 32, 0x6e: 64, 0x6f: 128}.get(behavior, 0)
                yield from self.tick(key | B if key and self.s['frame'] % 16 < 8 else 0)
            else:
                keys, touch = self.auto()
                yield from self.tick(keys, touch)

    # Lake Acuity and the Galactic HQ.

    def lake_acuity(self):
        if self.s['field']['map'] == self.map_id('SNOWPOINT_CITY_GYM'):
            yield from self.leave_snowpoint_gym()
        yield from self.travel(352, 238, 'leave Snowpoint City', arrival_map='ACUITY_LAKEFRONT')
        yield from self.travel(309, 230, 'reach Lake Acuity', arrival_map='LAKE_ACUITY')
        if self.s['field']['map'] != self.map_id('LAKE_ACUITY'):
            yield from self.warp('LAKE_ACUITY')
        # Jupiter has caught Uxie and leaves the rival behind.
        yield from self.wait(lambda: self.idle() and self.var('VAR_LAKE_ACUITY_STATE') >= 2,
                             'watch Jupiter leave Lake Acuity', progress=True)
        yield from self.warp('ACUITY_LAKEFRONT', index=2)  # The first two are walled off.
        yield from self.save('lake-acuity')

    def leave_snowpoint_gym(self):
        door = events('SNOWPOINT_CITY_GYM')['warp_events'][0]
        yield from self.clear_snowpoint_gym(goals={(door['x'], door['z'] - 1)})
        yield from self.warp('SNOWPOINT_CITY')

    def galactic_key(self):
        yield from self.fly('VEILSTONE_CITY')
        yield from self.heal('VEILSTONE_CITY')
        # The grunt outside the Galactic building drops the Storage Key; Looker has it.
        yield from self.talk(VEILSTONE_GRUNT_STORAGE_KEY, 'question the grunt outside the Galactic building')
        yield from self.wait(lambda: self.idle() and self.var('VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE') >= 3,
                             'agree to enter the hideout with Looker', progress=True)
        yield from self.warp('VEILSTONE_CITY_GALACTIC_WAREHOUSE')
        yield from self.travel(8, 8, 'meet Looker at the warehouse doors',
                               until=lambda: self.var('VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE') >= 4)
        yield from self.wait(lambda: self.idle() and self.var('VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE') >= 4,
                             'Looker opens the warehouse doors', progress=True)
        yield from self.warp('GALACTIC_HQ_B2F')
        # The key lies behind a locked door: around through B1F, 1F and 2F.
        yield from self.go_to('GALACTIC_HQ_B2F', near=(20, 5))
        yield from self.talk(GALACTIC_KEY_ITEM, 'pick up the Galactic Key')
        if not any(item == ITEM_GALACTIC_KEY for item, _ in self.s.get('inventory', [])):
            raise StoryFailure('Galactic Key was not picked up')
        yield from self.go_to('VEILSTONE_CITY')
        yield from self.save('galactic-key')

    def galactic_hq(self):
        yield from self.warp('GALACTIC_HQ_1F', index=1)
        yield from self.talk(HQ_DOOR_1F, 'unlock the Galactic HQ door')
        yield from self.go_to('GALACTIC_HQ_HALL')
        yield from self.travel(20, 12, 'listen to Cyrus in the meeting hall',
                               until=lambda: self.var('VAR_GALACTIC_HQ_HALL_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_GALACTIC_HQ_HALL_STATE') >= 1,
                             'Cyrus addresses Team Galactic', progress=True)
        try:
            self.warp_route('GALACTIC_HQ_4F', near=(8, 11))
        except StoryFailure:
            # Cyrus's office is locked: up through 3F to its door.
            yield from self.go_to('GALACTIC_HQ_4F', near=(8, 15))
            yield from self.talk(HQ_DOOR_4F, 'unlock Cyrus\'s office')
        yield from self.go_to('GALACTIC_HQ_4F', near=(8, 11))
        yield from self.travel(8, 11, 'meet Cyrus in his office',
                               until=lambda: self.var('VAR_GALACTIC_HQ_4F_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_GALACTIC_HQ_4F_STATE') >= 1,
                             'defeat Cyrus', progress=True)
        yield from self.warp('GALACTIC_HQ_LABORATORY')
        yield from self.warp('GALACTIC_HQ_CONTROL_ROOM')
        yield from self.talk(CONTROL_ROOM_SATURN, 'defeat Saturn in the control room')
        if not self.flag('FLAG_DEFEATED_GALACTIC_HQ_CONTROL_ROOM_SATURN'):
            raise StoryFailure('Saturn battle did not finish')
        yield from self.examine(8, 6, UP, 'press the button that frees the lake Pokémon')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_FREED_GALACTIC_HQ_POKEMON'),
                             'free the lake Pokémon', progress=True)
        yield from self.go_to('VEILSTONE_CITY')
        yield from self.heal('VEILSTONE_CITY')
        yield from self.save('galactic-hq')

    # Mt. Coronet to Spear Pillar.

    def mt_coronet_summit(self):
        yield from self.fly('HEARTHOME_CITY')
        yield from self.warp('ROUTE_208_GATE_TO_HEARTHOME_CITY')
        yield from self.warp('ROUTE_208')
        yield from self.warp('MT_CORONET_1F_SOUTH')
        self.surf = self.clear_obstacles = True
        try:
            # Surf the north pool and climb to the stairs; Looker waits on 2F.
            yield from self.warp('MT_CORONET_2F')
            yield from self.take_warp(2)
            for room in ('MT_CORONET_3F', 'MT_CORONET_OUTSIDE_SOUTH'):
                yield from self.warp(room)
            yield from self.warp('MT_CORONET_4F_ROOMS_1_AND_2', index=0)
            yield from self.warp('MT_CORONET_OUTSIDE_NORTH')
            yield from self.climb_to_summit()
        finally:
            self.surf = self.clear_obstacles = False
        yield from self.save('mt-coronet-summit')

    def hidden_restore(self, location, x, z, direction):
        flag = f'FLAG_OBTAINED_HIDDEN_MT_CORONET_{location}_FULL_RESTORE'
        if self.flag(flag):
            return
        before = self.count('ITEM_FULL_RESTORE')
        # Approach facing the item so the follower can't stand on it and take A.
        dx, dz, _ = next(step for step in DIRECTIONS if step[2] == direction)
        yield from self.walk(x - dx, z - dz, 'line up for the hidden Full Restore')
        # A wild encounter can interrupt the last step before the pickup.
        while not self.flag(flag):
            battles = self.s['battles']
            yield from self.examine(x, z, direction, f'find hidden Full Restore on {location}')
            yield from self.wait(self.idle, 'pick up hidden Full Restore', progress=True)
            if self.s['battles'] == battles:
                break
        if not self.flag(flag) or self.count('ITEM_FULL_RESTORE') != before + 1:
            raise StoryFailure(f'missing hidden Full Restore on {location}')

    def climb_to_summit(self):
        # Shops only stock Full Restores after the eighth badge.
        yield from self.hidden_restore('OUTSIDE_NORTH', 18, 12, RIGHT)
        yield from self.warp('MT_CORONET_4F_ROOM_3')
        yield from self.warp('MT_CORONET_5F')
        yield from self.hidden_restore('5F', 27, 15, DOWN)
        yield from self.warp('MT_CORONET_6F')

    def needs_battle_restore(self):
        if self.active_chapter not in self.restore_battles or self.s['battle_items_prohibited']:
            return False
        # Keep both summit items until the grunt battle is over.
        if self.active_chapter == 'spear-pillar' and self.var('VAR_SPEAR_PILLAR_STATE') != 1:
            return False
        battle = self.s['battle']
        lead = self.s['mons'][0]
        # The field party still has its pre-battle HP.
        hp = battle['attacker'][1]
        return (battle['active_species'] == lead[0] and hp > 0 and battle['full_restores'] > 0
                and (hp * 2 <= lead[3] or battle.get('active_status') or battle.get('confused')))

    def auto(self):
        if self.battle_ready():
            self.battle_action = ('restore', 0) if self.needs_battle_restore() else None
        return super().auto()

    def restore_lead(self):
        hp, maximum = self.s['mons'][0][2:4]
        if not hp:
            raise StoryFailure('cannot use a Full Restore on a fainted lead')
        if hp == maximum and not self.s.get('lead_status'):
            return
        before = self.count('ITEM_FULL_RESTORE')
        yield from self.bag_action('ITEM_FULL_RESTORE', 1, 'USE')
        yield from self.expect_ui('party', 'select the lead for a Full Restore', cursor=0)
        yield from self.wait(lambda: self.s['mons'][0][2] == maximum and not self.s.get('lead_status'),
                             'restore lead HP and cure status', limit=1200)
        yield from self.return_to_field('close the medicine pocket')
        if self.count('ITEM_FULL_RESTORE') != before - 1:
            raise StoryFailure('expected to consume one Full Restore')

    def spear_pillar(self):
        if self.count('ITEM_FULL_RESTORE') < 2:
            # Summit checkpoints made before the pickups start on the 6F stairs.
            yield from self.warp('MT_CORONET_5F')
            yield from self.warp('MT_CORONET_4F_ROOM_3')
            yield from self.warp('MT_CORONET_OUTSIDE_NORTH')
            yield from self.climb_to_summit()
        yield from self.warp('SPEAR_PILLAR')
        yield from self.travel(31, 47, 'face the grunts at Spear Pillar',
                               until=lambda: self.var('VAR_SPEAR_PILLAR_STATE') >= 1)
        yield from self.wait(lambda: self.idle() and self.var('VAR_SPEAR_PILLAR_STATE') >= 1,
                             'defeat the Spear Pillar grunts', progress=True)
        yield from self.restore_lead()
        yield from self.travel(31, 31, 'face Mars and Jupiter with the rival',
                               until=lambda: self.var('VAR_SPEAR_PILLAR_STATE') >= 2)
        # The multi battle, Cyrus's ritual, Giratina, and Cynthia, who asks
        # whether to follow it into the Distortion World.
        yield from self.wait(lambda: self.idle() and self.s['field']['map'] == self.map_id('DISTORTION_WORLD_1F'),
                             'follow Cynthia into the Distortion World', limit=20000, progress=True)
        yield from self.save('spear-pillar')

    # Sunyshore City.

    def sandgem_lab(self):
        yield from self.fly('SANDGEM_TOWN')
        yield from self.warp('SANDGEM_TOWN_POKEMON_RESEARCH_LAB')
        # Rowan sends the player to Sunyshore; the Valor Lakefront roadblock lifts.
        yield from self.wait(lambda: self.idle() and self.var('VAR_VALOR_LAKEFRONT_BLOCK_SUNYSHORE_STATE') >= 1,
                             'report to Rowan', progress=True)
        yield from self.warp('SANDGEM_TOWN')
        yield from self.save('sandgem')

    def reach_sunyshore(self):
        yield from self.fly('VEILSTONE_CITY')
        yield from self.warp('ROUTE_214_GATE_TO_VEILSTONE_CITY')
        yield from self.warp('ROUTE_214')
        yield from self.travel(718, 762, 'take Route 214 south', arrival_map='VALOR_LAKEFRONT')
        yield from self.travel(780, 790, 'head east from Valor Lakefront', arrival_map='ROUTE_222')
        yield from self.warp('ROUTE_222_GATE_TO_SUNYSHORE_CITY')
        yield from self.warp('SUNYSHORE_CITY')
        # Flint meets the player at the gate.
        yield from self.wait(lambda: self.idle() and self.var('VAR_SUNYSHORE_CITY_STATE') >= 1,
                             'meet Flint in Sunyshore', progress=True)
        yield from self.heal('SUNYSHORE_CITY')
        yield from self.save('sunyshore')

    def vista_lighthouse(self):
        # Enter the solar walkway by its western ramp. The tiles directly
        # south of the Pokémon Center pass underneath it at street level.
        yield from self.travel(844, 779, 'climb the western solar walkway')
        yield from self.travel(851, 776, 'turn south on the walkway')
        yield from self.travel(851, 791, 'cross over the street by the Pokémon Center')
        yield from self.travel(877, 791, 'cross to the lighthouse')
        yield from self.warp('VISTA_LIGHTHOUSE_ELEVATOR')
        yield from self.wait(lambda: self.idle() and self.s['field']['map'] == self.map_id('VISTA_LIGHTHOUSE'),
                             'ride up the Vista Lighthouse', progress=True)
        yield from self.talk(VISTA_LIGHTHOUSE_VOLKNER, 'talk to Volkner at the lighthouse')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_VOLKNER_RETURNED_TO_GYM'),
                             'Volkner returns to his gym', progress=True)
        yield from self.warp('VISTA_LIGHTHOUSE_ELEVATOR')
        yield from self.wait(lambda: self.idle() and self.s['field']['map'] == self.map_id('SUNYSHORE_CITY'),
                             'ride down the Vista Lighthouse', progress=True)
        yield from self.save('lighthouse')

    def sunyshore_step(self, tile, rotation, label):
        """One step, maybe onto a button: 'done', 'interrupted' or 'blocked'."""
        key = next(k for dx, dz, k in DIRECTIONS
                   if (self.s['field']['x'] + dx, self.s['field']['z'] + dz) == tile)
        start = self.s['frame']
        self.objective = label
        while True:
            f = self.s['field']
            if (f['x'], f['z']) == tile:
                # A button's coord event starts a frame or two after the step.
                yield from self.wait(lambda: self.idle() and not self.s['field']['moving']
                                     and self.s['field'].get('sunyshore_gym', [0, -1])[1] == rotation,
                                     label, progress=True)
                return 'done'
            if f['busy'] or self.s.get('battle') or self.s.get('menu'):
                yield from self.wait(self.idle, label + ': interruption', progress=True)
                return 'interrupted'
            if self.s['frame'] - start > 80:
                return 'blocked'
            yield from self.tick(B if f['moving'] else key | B)

    def clear_sunyshore_room(self, goals):
        """Turn the gears and walk to one of the goal tiles of this room."""
        interrupted = 0
        barriers = set()
        rooms = {}
        while True:
            yield from self.wait(lambda: self.idle() and not self.s['field']['moving']
                                 and 'sunyshore_gym' in self.s['field'], 'observe Sunyshore gym')
            f = self.s['field']
            room, rotation = f['sunyshore_gym']
            start = f['x'], f['z']
            if start in goals:
                return
            if room not in rooms:
                name = self.names[f['map']]
                rooms[room] = SunyshoreGym(room, self.land_data.map_tiles(self.matrix_of(name), f['map']))
            people = {(o[1], o[2]) for o in f['objects'] if o[0] < POKEMON_ACTOR_LOCAL_ID and (o[1], o[2]) != start}
            plan = rooms[room].plan(start, rotation, people, goals, barriers)
            if plan is None:
                raise StoryFailure(f'no Sunyshore gym route from {start} at rotation {rotation}')
            for tile, after in plan:
                result = yield from self.sunyshore_step(tile, after, f'Sunyshore gym: step to {tile[0]},{tile[1]} (rotation {after})')
                if result == 'blocked':
                    # Adjacent tiles can be separated by a ledge even with the gear open.
                    barriers.add(((start, rotation), tile))
                    break
                if result == 'interrupted':
                    interrupted += 1
                    break
                start, rotation = tile, after
            if len(barriers) > 60 or interrupted > 60:
                raise StoryFailure('Sunyshore gym route kept failing')

    def eighth_gym(self):
        yield from self.travel(871, 791, 'leave the lighthouse by the solar walkway')
        yield from self.travel(871, 772, 'cross the southern waterway')
        yield from self.travel(875, 751, 'follow the eastern walkway north')
        yield from self.travel(848, 751, 'cross to the gym')
        # Flint stands on the gym's doorstep until Volkner is back and he's
        # spoken to; then he leaves.
        flint = 18  # SunyshoreCity_Flint
        if any(o[3] == flint for o in self.s['field']['objects']):
            yield from self.talk(flint, 'send Flint away from the gym door')
            yield from self.wait(lambda: self.idle() and not any(o[3] == flint for o in self.s['field']['objects']),
                                 'Flint leaves', progress=True)
        yield from self.warp('SUNYSHORE_CITY_GYM_ROOM_1')
        for room in ('SUNYSHORE_CITY_GYM_ROOM_1', 'SUNYSHORE_CITY_GYM_ROOM_2'):
            stairs = events(room)['warp_events'][1]
            yield from self.clear_sunyshore_room({(stairs['x'] + dx, stairs['z'] + dz) for dx, dz, _ in DIRECTIONS})
            yield from self.take_warp(1)
        volkner = next(o for o in self.s['field']['objects'] if o[3] == SUNYSHORE_VOLKNER)
        yield from self.clear_sunyshore_room({(volkner[1] + dx, volkner[2] + dz) for dx, dz, _ in DIRECTIONS})
        yield from self.talk(SUNYSHORE_VOLKNER, 'defeat Volkner')
        if not self.s.get('badges', 0) & (1 << BEACON_BADGE):
            raise StoryFailure('Volkner battle ended without Beacon Badge')
        yield from self.tick(shot=1)
        yield from self.save('beacon-badge')

    def verify_completion(self):
        super().verify_completion()
        if not self.s.get('badges', 0) & (1 << BEACON_BADGE):
            raise StoryFailure('reloaded save lost Beacon Badge')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
