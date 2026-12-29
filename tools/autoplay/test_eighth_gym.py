"""Route mechanics that can be checked without extracted map data or a game."""
import unittest

from distortion_world import (CEILING, EAST_WALL, GROUND, PLATFORM, UXIE, WEST_WALL,
                              DistortionWorld, direction, plane)
from eighth_gym import SunyshoreGym
from first_gym import BOULDER, DOWN, LEFT, RIGHT, UP, StoryFailure


class DistortionTests(unittest.TestCase):
    def test_pad_axes_match_live_gravity(self):
        for gravity, horizontal, vertical in [
            (GROUND, RIGHT, DOWN), (PLATFORM, RIGHT, DOWN), (CEILING, RIGHT, UP),
            (WEST_WALL, LEFT, UP), (EAST_WALL, RIGHT, UP),
        ]:
            with self.subTest(gravity=gravity):
                field = dict(x=11, z=57, objects=[[255, 11, 57, 0, 516]], dist_world=dict(state=gravity))
                start = plane(field)
                self.assertEqual(start, (57, 258) if gravity in (WEST_WALL, EAST_WALL) else (11, 57))
                self.assertEqual(direction(gravity, start, (start[0] + 1, start[1])), horizontal)
                self.assertEqual(direction(gravity, start, (start[0], start[1] + 1)), vertical)

    def test_bad_segment_does_not_guess_a_direction(self):
        for goal in [(3, 4), (4, 5)]:
            with self.assertRaises(StoryFailure):
                direction(GROUND, (3, 4), goal)

    def test_uxie_uses_live_boulder_tile_after_reload(self):
        for origin in (56, 57):
            bot = DistortionWorld()
            rock = [130, 86, origin, BOULDER, 230]
            field = dict(x=87, z=56, objects=[[255, 87, 56, 0, 230], rock], dist_world=dict(state=GROUND))
            bot.s = dict(field=field)
            bot.dw_strength = True
            bot.dw_settle = lambda label: ()
            pushes = []

            def walk(label, goal):
                start = plane(field)
                if start != goal:
                    direction(GROUND, start, goal)
                field['x'], field['z'] = goal
                return ()

            def push(predicate, label, limit, controls):
                self.assertEqual(controls(), (DOWN, None))
                self.assertEqual(plane(field), (86, rock[2] - 1))
                self.assertFalse(predicate())
                pushes.append(rock[2])
                rock[2] += 1
                self.assertTrue(predicate())
                return ()

            bot.dw_walk = walk
            bot.wait = push
            list(bot.dw_push(UXIE, DOWN, target=(86, 60)))
            self.assertEqual(pushes, list(range(origin, 60)))


class SunyshoreTests(unittest.TestCase):
    def test_gear_plan_can_revisit_the_same_tile_after_rotating(self):
        gym = SunyshoreGym.__new__(SunyshoreGym)
        gym.tiles = {(x, 0): 0 for x in range(3)}
        gym.buttons = {(0, 0): -1}
        gym.blocked = [{(2, 0)}, set(), set(), set()]
        self.assertEqual(gym.plan((1, 0), 0, set(), {(2, 0)}),
                         [((0, 0), 3), ((1, 0), 3), ((2, 0), 3)])
        self.assertIsNone(gym.plan((1, 0), 0, {(0, 0)}, {(2, 0)}))

    def test_blocked_step_applies_only_at_its_observed_rotation(self):
        gym = SunyshoreGym.__new__(SunyshoreGym)
        gym.tiles = {(x, 0): 0 for x in range(3)}
        gym.buttons = {(0, 0): 1}
        gym.blocked = [set() for _ in range(4)]
        barriers = {(((1, 0), 0), (2, 0))}
        self.assertEqual(gym.plan((1, 0), 0, set(), {(2, 0)}, barriers),
                         [((0, 0), 1), ((1, 0), 1), ((2, 0), 1)])

    def test_all_three_rooms_have_collision_regions_and_switches(self):
        for room, buttons in enumerate([[1, 1], [-1, -1, 1], [1, 1, 2, 2]]):
            gym = SunyshoreGym(room, {})
            self.assertEqual(sorted(gym.buttons.values()), buttons)
            self.assertTrue(all(gym.blocked))


if __name__ == '__main__':
    unittest.main()
