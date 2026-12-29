"""Steer through the Distortion World using the live gravity, puzzle flags and story events."""
from first_gym import B, BOULDER, DIRECTIONS, DOWN, LEFT, RIGHT, UP, StoryFailure

GROUND, PLATFORM, WEST_WALL, EAST_WALL, CEILING = range(1, 6)
MESPRIT, AZELF, UXIE = range(3)


def position(field):
    player = next(o for o in field['objects'] if o[0] == 255)
    return field['x'], player[4] // 2, field['z']


def plane(field):
    # Wall waypoints use (z, y). Other waypoints use (x, z).
    x, y, z = position(field)
    return (z, y) if field['dist_world']['state'] in (WEST_WALL, EAST_WALL) else (x, z)


def direction(gravity, start, end):
    """Convert a straight segment to a pad direction, as in player_move.c."""
    dx, dy = end[0] - start[0], end[1] - start[1]
    if bool(dx) == bool(dy):
        raise StoryFailure(f'expected a straight segment from {start} to {end}')
    if gravity == WEST_WALL:
        dx = -dx
    if gravity in (WEST_WALL, EAST_WALL, CEILING):
        dy = -dy
    if dx:
        return LEFT if dx < 0 else RIGHT
    return UP if dy < 0 else DOWN


class DistortionWorld:
    dw_strength = False

    def dw_progress(self):
        return self.var('VAR_DISTORTION_WORLD_PROGRESS')

    def dw_ready(self):
        f = self.s.get('field')
        return (f and 'dist_world' in f and not f['moving'] and not f['busy']
                and not self.s.get('battle') and not self.s.get('menu'))

    def dw_settle(self, label):
        # A marker can start a script a few frames after reaching its tile.
        quiet = 0

        def settled():
            nonlocal quiet
            quiet = quiet + 1 if self.dw_ready() else 0
            return quiet >= 8

        def controls():
            f = self.s.get('field')
            if not f or f['busy'] or self.s.get('menu') or self.s.get('battle'):
                return self.auto()
            return 0, None

        yield from self.wait(settled, label, controls=controls, limit=12000, progress=True)

    def dw_walk(self, label, *corners):
        """Stop steering on the marker itself. A jump or elevator can land far beyond it."""
        for goal in corners:
            f = self.s['field']
            start = plane(f)
            if start == goal:
                continue
            gravity = f['dist_world']['state']
            key = direction(gravity, start, goal)
            step = f'{label} to {goal}'
            self.objective = step
            for _ in range(1200):
                f = self.s.get('field')
                if not f or 'dist_world' not in f:
                    raise StoryFailure(f'{step}: left the Distortion World')
                if plane(f) == goal:
                    break
                if f['busy'] or self.s.get('menu'):
                    yield from self.dw_settle(step)
                    continue
                if f['dist_world']['state'] != gravity or direction(gravity, plane(f), goal) != key:
                    raise StoryFailure(f'{step}: unexpected landing at {position(f)}')
                yield from self.tick(key | B)
            else:
                raise StoryFailure(f'{step}: blocked at {position(f)}')
            yield from self.dw_settle(step)

    def dw_transition(self, key, gravity, label):
        yield from self.wait(lambda: self.s['field']['dist_world']['state'] == gravity,
                             label, limit=120, controls=lambda: (key, None))
        yield from self.dw_settle(label)

    def dw_arrive(self, floor, progress=None):
        expected = self.map_id('DISTORTION_WORLD_' + floor)
        f = self.s['field']
        if f['map'] != expected or (progress is not None and self.dw_progress() != progress):
            raise StoryFailure(f'expected {floor} progress {progress}, got {self.names[f["map"]]} '
                               f'at {position(f)}, progress {self.dw_progress()}')

    def dw_interact(self, key, label):
        # Briefly face the NPC or water. On a wall facing and pad directions differ.
        for _ in range(3):
            yield from self.tick(key)
        yield from self.wait(lambda: self.s['field']['busy'], label, limit=120)
        yield from self.dw_settle(label)

    def dw_b1f(self):
        self.dw_arrive('1F', 1)
        yield from self.dw_walk('join Cynthia', (54, 42), (52, 42), (52, 44), (51, 44), (51, 45),
                                (50, 45), (50, 46), (40, 46), (40, 52), (40, 54))
        self.dw_arrive('B1F', 3)
        yield from self.save('dw-b1f')

    def dw_b2f_cynthia(self):
        self.dw_arrive('B1F', 3)
        yield from self.dw_walk('follow Mesprit', (32, 54), (32, 57), (17, 57), (17, 59), (16, 59),
                                (16, 58), (15, 58), (12, 58))
        yield from self.dw_transition(LEFT, WEST_WALL, 'cross west wall')
        yield from self.dw_walk('cross west wall', (57, 260), (55, 260), (55, 258), (48, 258))
        yield from self.dw_transition(DOWN, GROUND, 'descend to B2F')
        yield from self.dw_walk('descend to B2F', (15, 49), (15, 47), (33, 47), (33, 45))
        self.dw_arrive('B2F', 4)
        yield from self.dw_walk('jump north to wall', (33, 23), (31, 23))
        yield from self.dw_transition(LEFT, WEST_WALL, 'approach Cynthia')
        yield from self.dw_walk('approach Cynthia', (22, 233), (21, 233))
        yield from self.dw_interact(RIGHT, 'talk to Cynthia on the wall')
        self.dw_arrive('B2F', 5)
        yield from self.save('dw-b2f-cynthia')

    def dw_b3f_cyrus(self):
        self.dw_arrive('B2F', 5)
        yield from self.dw_walk('leave west wall', (15, 233))
        yield from self.dw_transition(DOWN, PLATFORM, 'cross upper platforms')
        yield from self.dw_walk('cross upper platforms', (49, 15), (49, 13), (51, 13), (51, 15),
                                (65, 15), (65, 46), (63, 46), (63, 45), (50, 45), (50, 44), (49, 44), (49, 36))
        yield from self.dw_transition(UP, GROUND, 'take lift to B3F')
        yield from self.dw_walk('take lift to B3F', (49, 31), (65, 31))
        self.dw_arrive('B3F')
        yield from self.dw_walk('meet Cyrus', (65, 41))
        self.dw_arrive('B3F', 6)
        yield from self.save('dw-b3f-cyrus')

    def dw_push(self, guardian, key, *, target=None, drop=False, pit=False):
        """Each push must move the intended boulder or set its landing flag."""
        name = ('Mesprit', 'Azelf', 'Uxie')[guardian]
        label = f'push {name} boulder'
        dx, dz, _ = next(d for d in DIRECTIONS if d[2] == key)

        def rock():
            f = self.s['field']
            y = position(f)[1]
            return next((tuple(o[1:3]) for o in f['objects'] if o[0] == 128 + guardian
                         and o[3] == BOULDER and o[4] // 2 == y), None)

        # On B6F a boulder can start one tile further back after a reload.
        count = 1
        if target is not None:
            start = rock()
            if not start or direction(GROUND, start, target) != key:
                raise StoryFailure(f'{label}: cannot push from {start} to {target}')
            count = abs(start[0] - target[0]) + abs(start[1] - target[1])
            behind = start[0] - dx, start[1] - dz
            x, z = plane(self.s['field'])
            yield from self.dw_walk(label, (behind[0], z) if dx else (x, behind[1]))

        for i in range(count):
            origin = rock()
            if not origin:
                raise StoryFailure(f'{label}: missing on current floor')
            behind = origin[0] - dx, origin[1] - dz
            yield from self.dw_walk(label, behind)
            if not self.dw_strength:
                # A offers Strength on the first push after a map change or reload.
                for _ in range(3):
                    yield from self.tick(key)
                for _ in range(24):
                    if self.s['field']['busy'] or rock() != origin:
                        break
                    yield from self.tick(self.pulse())
                yield from self.dw_settle(label)
            yield from self.wait(lambda: rock() != origin, label, limit=180, controls=lambda: (key, None))
            yield from self.dw_settle(label)
            self.dw_strength = True
            if i + 1 < count or not (drop or pit):
                if rock() != (origin[0] + dx, origin[1] + dz):
                    raise StoryFailure(f'{label}: unexpected landing from {origin}')
        if drop or pit:
            bit = guardian + (3 if drop else 6)
            flags = self.s['field']['dist_world']['boulders']
            if not flags & (1 << bit):
                raise StoryFailure(f'{label}: missing landing flag {bit} in {flags:#x}')

    def dw_uxie(self):
        self.dw_arrive('B3F', 6)
        yield from self.dw_walk('follow hidden platforms to double lift', (65, 49), (72, 49), (72, 33),
                                (82, 33), (82, 42), (87, 42), (87, 44), (93, 44), (93, 46), (96, 46), (96, 43))
        self.dw_arrive('B5F')
        yield from self.dw_walk('reach Uxie', (96, 46), (93, 46), (93, 41), (84, 41), (84, 50),
                                (87, 50), (87, 53), (86, 53))
        yield from self.dw_push(UXIE, DOWN, drop=True)
        yield from self.save('dw-uxie-boulder')

    def dw_mesprit(self):
        self.dw_arrive('B5F')
        yield from self.dw_walk('pass central lift', (86, 56), (89, 56), (89, 61), (87, 61), (87, 65),
                                (84, 65), (84, 68), (80, 68))
        yield from self.dw_walk('circle behind Mesprit', (80, 65), (75, 65), (75, 67), (74, 67))
        yield from self.dw_push(MESPRIT, RIGHT, drop=True)
        yield from self.save('dw-mesprit-boulder')

    def dw_azelf(self):
        self.dw_arrive('B5F')
        yield from self.dw_walk('western lift', (72, 68), (72, 67), (70, 67), (70, 70), (69, 70),
                                (69, 75), (71, 75), (71, 78), (75, 78), (75, 80), (78, 80), (78, 77))
        self.dw_arrive('B4F')
        yield from self.dw_walk('climb through ghost platforms', (78, 80), (75, 80), (75, 78), (66, 78),
                                (66, 75), (67, 75), (67, 73), (69, 73), (69, 70), (70, 70), (70, 69),
                                (71, 69), (71, 66), (69, 66), (69, 64), (66, 64), (66, 61), (65, 61), (65, 44))
        yield from self.dw_walk('reach B3F lift', (74, 44), (74, 42), (84, 42), (84, 48), (81, 48),
                                (81, 53), (82, 53), (82, 57), (79, 57), (79, 61), (81, 61), (81, 64), (79, 64), (79, 62))
        self.dw_arrive('B3F')
        yield from self.dw_walk('eastern lift', (79, 64), (77, 64), (77, 62), (71, 62), (71, 72),
                                (85, 72), (85, 68), (95, 68), (95, 70))
        self.dw_arrive('B4F')
        yield from self.dw_walk('reach pool', (95, 68), (88, 68), (88, 63), (90, 63), (90, 60), (92, 60))
        yield from self.dw_interact(UP, 'Surf across pool')
        yield from self.dw_walk('reach east wall', (92, 56), (105, 56))
        yield from self.dw_transition(RIGHT, EAST_WALL, 'climb east wall')
        yield from self.dw_walk('climb east wall', (58, 161), (58, 164), (62, 164), (62, 168), (63, 168), (63, 169))
        yield from self.dw_transition(UP, CEILING, 'cross ceiling')
        yield from self.dw_walk('cross ceiling', (106, 65), (102, 65), (102, 70))
        yield from self.dw_interact(UP, 'Surf on ceiling')
        yield from self.dw_walk('reach inverted waterfall', (104, 71), (104, 76))
        yield from self.wait(lambda: self.s['field']['busy'], 'enter waterfall', limit=120,
                             controls=lambda: (RIGHT, None))
        yield from self.dw_settle('ride inverted waterfall')
        self.dw_arrive('B5F')
        yield from self.dw_walk('reach Azelf', (102, 76), (102, 68), (99, 68))
        self.dw_strength = False
        yield from self.dw_push(AZELF, LEFT, drop=True)
        yield from self.save('dw-azelf-boulder')

    def dw_b6f_boulders(self):
        self.dw_arrive('B5F')
        yield from self.dw_walk('central lift', (98, 67), (98, 65), (93, 65), (93, 67), (89, 67),
                                (89, 69), (87, 69), (87, 67))
        self.dw_arrive('B6F')
        yield from self.dw_walk('east pit', (87, 73), (92, 73), (92, 68), (93, 68), (93, 66), (98, 66))
        self.dw_strength = False
        yield from self.dw_push(AZELF, LEFT, target=(96, 67))
        yield from self.dw_walk('above east pit', (self.s['field']['x'], 66))
        yield from self.dw_push(AZELF, DOWN, pit=True)
        yield from self.dw_walk('north pit', (89, 66), (89, 62), (87, 62), (87, 56))
        yield from self.dw_push(UXIE, DOWN, target=(86, 60))
        yield from self.dw_walk('beside north pit', (87, 58))
        yield from self.dw_push(UXIE, LEFT, pit=True)
        yield from self.dw_walk('west pit', (87, 62), (81, 62), (81, 69), (76, 69))
        yield from self.dw_push(MESPRIT, LEFT, target=(68, 68))
        yield from self.dw_walk('below west pit', (70, 69))
        yield from self.dw_push(MESPRIT, UP, pit=True)
        yield from self.dw_walk('reach Cynthia', (81, 69), (81, 73), (85, 73), (85, 79))
        yield from self.dw_interact(DOWN, 'tell Cynthia the lake Pokémon are free')
        self.dw_arrive('B6F', 7)
        yield from self.save('dw-boulders')

    def dw_b7f(self):
        self.dw_arrive('B6F', 7)
        yield from self.dw_walk('descend with Cynthia', (85, 86))
        self.dw_arrive('B7F', 8)
        yield from self.save('dw-b7f')

    def giratina(self):
        self.dw_arrive('B7F', 8)
        yield from self.dw_walk('hear Cynthia and Cyrus', (85, 76))
        self.dw_arrive('B7F', 9)
        yield from self.dw_walk('approach Cyrus', (85, 75))
        yield from self.dw_interact(UP, 'defeat Cyrus in the Distortion World')
        self.dw_arrive('B7F', 10)
        yield from self.dw_walk('enter Giratina room', (89, 57))
        self.dw_arrive('GIRATINA_ROOM')
        yield from self.dw_walk('approach Giratina', (15, 14))
        self.dw_arrive('GIRATINA_ROOM', 13)
        yield from self.dw_interact(UP, 'battle Giratina')
        self.dw_arrive('GIRATINA_ROOM', 14)
        yield from self.wait(lambda: self.s['field']['busy'], 'face portal', limit=120,
                             controls=lambda: (UP if self.s['field']['dir'] != 0 else self.pulse(), None))
        yield from self.wait(lambda: self.idle() and self.var('VAR_EXITED_DISTORTION_WORLD_STATE') >= 2,
                             'return to Sendoff Spring with Cynthia', progress=True)
        yield from self.save('giratina')
