"""Route mechanics that can be checked without extracted map data or a game."""
import unittest

from distortion_world import (CEILING, EAST_WALL, GROUND, PLATFORM, UXIE, WEST_WALL,
                              DistortionWorld, direction, plane)
from eighth_gym import Controller, SunyshoreGym
from first_gym import BOULDER, DOWN, LEFT, RIGHT, UP, StoryFailure


class SpearPillarTests(unittest.TestCase):
    def setUp(self):
        self.bot = Controller.__new__(Controller)
        self.bot.start_at = 'mt-coronet-summit'
        self.bot.active_chapter = 'spear-pillar'
        self.bot.items = {'ITEM_FULL_RESTORE': 23}
        self.bot.s = dict(frame=8, battles=0, mons=[[151, 100, 341, 341]], inventory=[[23, 2]])

    def test_full_hp_poison_requires_status_cure_and_item_consumption(self):
        self.bot.s['lead_status'] = 8
        self.bot.bag_action = lambda *args: ()
        self.bot.expect_ui = lambda *args, **kwargs: ()
        self.bot.return_to_field = lambda label: ()
        heal = self.bot.restore_lead()
        next(heal)
        with self.assertRaises(StopIteration):
            heal.send(dict(self.bot.s, frame=9, inventory=[[23, 1]], lead_status=0))

    def test_summit_saves_only_backtrack_when_needed_and_heal_between_fights(self):
        self.bot.warp = lambda room: (room,)
        self.bot.climb_to_summit = lambda: ('collect',)
        self.bot.travel = lambda x, z, *args, **kwargs: ((x, z),)
        self.bot.wait = lambda *args, **kwargs: ()
        self.bot.restore_lead = lambda: ('heal',)
        self.bot.save = lambda name: (name,)
        route = ['SPEAR_PILLAR', (31, 47), 'heal', (31, 31), 'spear-pillar']
        self.assertEqual(list(self.bot.spear_pillar()), route)
        self.bot.s['inventory'] = []
        self.assertEqual(list(self.bot.spear_pillar()), [
            'MT_CORONET_5F', 'MT_CORONET_4F_ROOM_3', 'MT_CORONET_OUTSIDE_NORTH', 'collect', *route])

    def test_save_medicine_for_commanders_and_respect_battle_rules(self):
        self.bot.s.update(battle_items_prohibited=0, battle=dict(
            type=75, menu=3, attacker=[100, 300], active_species=151, confused=1, full_restores=1))
        self.bot.var = lambda name: 0
        self.assertEqual(self.bot.auto(), (0, (160, 160)))
        self.bot.var = lambda name: 1
        self.assertEqual(self.bot.auto(), (0, (208, 160)))
        self.bot.s['battle_items_prohibited'] = 1
        self.assertEqual(self.bot.auto(), (0, (160, 160)))
        self.bot.s['battle_items_prohibited'] = 0
        self.bot.s['battle']['full_restores'] = 0
        self.assertEqual(self.bot.auto(), (0, (160, 160)))

    def test_pickup_requires_flag_and_inventory_gain(self):
        self.bot.walk = lambda *args: ()
        self.bot.examine = lambda *args: ()
        for flag, quantity in [(False, 3), (True, 2)]:
            with self.subTest(flag=flag, quantity=quantity):
                self.bot.s.update(field=dict(busy=1), inventory=[[23, 2]], collected=False)
                self.bot.flag = lambda name: self.bot.s['collected']
                pickup = self.bot.hidden_restore('5F', 27, 15, DOWN)
                next(pickup)
                with self.assertRaisesRegex(StoryFailure, 'missing hidden Full Restore'):
                    pickup.send(dict(self.bot.s, frame=9, field=dict(busy=0), inventory=[[23, quantity]], collected=flag))

    def test_approach_keeps_follower_behind_and_retries_after_encounter(self):
        self.bot.s.update(collected=False, inventory=[])
        self.bot.flag = lambda name: self.bot.s['collected']
        self.bot.walk = lambda x, z, label: ((x, z),)
        self.bot.examine = lambda x, z, direction, label: ((x, z, direction),)
        self.bot.wait = lambda *args, **kwargs: ()
        pickup = self.bot.hidden_restore('OUTSIDE_NORTH', 18, 12, RIGHT)
        self.assertEqual(next(pickup), (17, 12))
        self.assertEqual(next(pickup), (18, 12, RIGHT))
        self.bot.s['battles'] += 1
        self.assertEqual(next(pickup), (18, 12, RIGHT))
        self.bot.s.update(collected=True, inventory=[[23, 1]])
        with self.assertRaises(StopIteration):
            next(pickup)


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
