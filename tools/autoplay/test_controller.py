#!/usr/bin/env python3
"""Focused checks for battle choices, navigation, and save isolation."""
import re
import tempfile
import subprocess
import sys
from pathlib import Path
import unittest

from first_gym import A, BOULDER, Controller, DIRECTIONS, DOWN, LEFT, RIGHT, UP, ROOT, StoryFailure, load_type_chart, prepare_runtime


def battle():
    return dict(attacker=[50, 150, 100, 100, 14, 14],
                defender=[1, 200, 100, 100, 17, 17], invalid=0,
                moves=[[94, 10, 90, 14, 1, 100, 0],
                       [396, 20, 90, 1, 1, 0, 0],
                       [85, 15, 95, 13, 1, 100, 0],
                       [53, 15, 95, 10, 1, 100, 0]])


class ControllerTests(unittest.TestCase):
    def setUp(self):
        self.bot = Controller.__new__(Controller)
        self.bot.type_chart = load_type_chart()
        self.bot.blocked = set()
        self.bot.tiles = {}
        self.bot.dynamic_layouts = {}
        self.bot.heights = {}

    def test_bridge_height_change_discards_failed_edges_from_other_level(self):
        self.bot.observe(dict(field=dict(map=1, matrix=0, height=0, moving=0, busy=0)))
        self.bot.blocked = {(0, (1, 1), (2, 1)), (5, (1, 1), (2, 1))}
        self.bot.observe(dict(field=dict(map=1, matrix=0, height=64*4096, moving=0, busy=0)))
        self.assertEqual(self.bot.blocked, {(5, (1, 1), (2, 1))})

    def test_small_bridge_surface_offset_preserves_failed_railing_edges(self):
        self.bot.observe(dict(field=dict(map=1, matrix=0, height=262144, moving=0, busy=0)))
        edge = (0, (615, 590), (616, 590))
        self.bot.blocked.add(edge)
        self.bot.observe(dict(field=dict(map=1, matrix=0, height=263808, moving=0, busy=0)))
        self.assertIn(edge, self.bot.blocked)

    def test_dark_immunity_and_super_effective_coverage(self):
        self.assertEqual(self.bot.best_move(battle()), 1)

    def test_ground_immunity_and_dual_type_effectiveness(self):
        state = battle()
        state['defender'][4:] = [4, 5]  # Ground/Rock: Fighting 2x; Electric 0x.
        self.assertEqual(self.bot.best_move(state), 1)

    def test_exhausted_and_disabled_moves_are_excluded(self):
        state = battle()
        state['moves'][1][1] = 0
        state['invalid'] = 1 << 2
        self.assertEqual(self.bot.best_move(state), 3)

    def test_engine_reported_immunity_is_respected(self):
        state = battle()
        state['moves'][1][6] = 1
        self.assertNotEqual(self.bot.best_move(state), 1)

    def test_reliable_knockout_and_pp_conservation(self):
        state = battle()
        state['defender'] = [1, 1, 100, 100, 0, 0]
        self.assertEqual(self.bot.best_move(state), 1)
        state['moves'][1][5] = 50
        self.assertNotEqual(self.bot.best_move(state), 1)

    def test_no_legal_move_fails_instead_of_selecting_invalid_slot(self):
        state = battle()
        state['invalid'] = 15
        with self.assertRaises(StoryFailure):
            self.bot.best_move(state)

    def test_route_detours_around_collision_and_npcs(self):
        for x in range(5):
            for z in range(3):
                self.bot.tiles[1, x, z] = 0
        self.bot.tiles[1, 1, 0] = 0x8000
        field = dict(map=1, x=0, z=0, objects=[[255, 0, 0, 0], [0, 0, 1, 1]])
        # Both immediate exits are blocked until the NPC moves.
        with self.assertRaises(StoryFailure):
            self.bot.path_step(field, (4, 0))
        field['objects'] = [[255, 0, 0, 0]]
        self.assertEqual(self.bot.path_step(field, (4, 0)), DOWN)

    def test_all_solaceon_departures_pass_behind_the_trainers(self):
        from interactions import Controller as Interactions
        from seventh_gym import Controller as Story

        for cls, route in ((Story, 'reach_route215'), (Story, 'route210_psyduck'), (Interactions, 'reach_route215')):
            with self.subTest(controller=cls.__module__, route=route):
                bot = cls.__new__(cls)
                bot.fly = bot.save = bot.wait = bot.talk = lambda *args, **kwargs: ()
                bot.travel = lambda x, z, *args, **kwargs: [(x, z)]
                waypoints = list(getattr(bot, route)())
                # Skipping intermediate tiles lets the pathfinder cut west into trainer sight.
                self.assertEqual(waypoints[1:5], [(564, 617), (564, 616), (564, 615), (564, 614)])

    def test_heal_before_the_snow_routes(self):
        from seventh_gym import Controller as Story

        bot = Story.__new__(Story)
        bot.fly = lambda town: [('fly', town)]
        bot.heal = lambda town: [('heal', town)]
        bot.travel = lambda *args, **kwargs: [('travel', kwargs['arrival_map'])]
        route = bot.mt_coronet_north()
        self.assertEqual([next(route) for _ in range(3)], [
            ('fly', 'CELESTIC_TOWN'), ('heal', 'CELESTIC_TOWN'), ('travel', 'ROUTE_211_EAST')])

    def test_water_needs_a_surf_chapter(self):
        # A sea tile (0x15) separates the player from the goal; waterfalls stay closed.
        for x in range(3):
            self.bot.tiles[1, x, 0] = 0x15 if x == 1 else 0
            self.bot.tiles[1, x, 1] = 0x8000
        field = dict(map=1, x=0, z=0, objects=[])
        self.bot.surf = False
        with self.assertRaises(StoryFailure):
            self.bot.path_step(field, (2, 0))
        self.bot.surf = True
        self.assertEqual(self.bot.path_step(field, (2, 0)), RIGHT)
        self.bot.tiles[1, 1, 0] = 0x13
        with self.assertRaises(StoryFailure):
            self.bot.path_step(field, (2, 0))

    def test_field_move_obstacles_need_the_obstacle_chapter(self):
        for x in range(4):
            self.bot.tiles[1, x, 0] = 0
            self.bot.tiles[1, x, 1] = 0x8000
        field = dict(map=1, x=0, z=0, objects=[[1, 1, 0, 10001]])
        self.bot.clear_obstacles = False
        with self.assertRaises(StoryFailure):
            self.bot.path_step(field, (3, 0))
        self.bot.clear_obstacles = True
        self.assertEqual(self.bot.path_step(field, (3, 0)), RIGHT)
        # A boulder only counts as passable if the tile behind it is free.
        field['objects'] = [[1, 1, 0, 10002], [2, 2, 0, 1]]
        with self.assertRaises(StoryFailure):
            self.bot.path_step(field, (3, 0))
        field['objects'] = [[1, 1, 0, 10002]]
        self.assertEqual(self.bot.path_step(field, (3, 0)), RIGHT)

    def test_pokemon_actor_does_not_close_one_tile_corridor(self):
        for z in range(4):
            self.bot.tiles[1, 0, z] = 0
            for x in (-1, 1):
                self.bot.tiles[1, x, z] = 0x8000
        follower = [0xFF00, 0, 1, 0]
        field = dict(map=1, x=0, z=0, objects=[[255, 0, 0, 0], follower])
        self.assertEqual(self.bot.path_step(field, (0, 3)), DOWN)

    def test_route_prefers_short_detour_around_pokemon_actor(self):
        for x in range(3):
            for z in range(2):
                self.bot.tiles[1, x, z] = 0
        field = dict(map=1, x=0, z=0, objects=[[255, 0, 0, 0], [0xFF01, 1, 0, 0]])
        self.assertEqual(self.bot.path_step(field, (2, 0)), DOWN)

    def test_discovered_directional_collision_is_not_retried(self):
        for x in range(3):
            for z in range(3):
                self.bot.tiles[1, x, z] = 0
        field = dict(map=1, x=0, z=0, objects=[])
        self.assertEqual(self.bot.path_step(field, (2, 0)), RIGHT)
        self.bot.blocked.add((1, (0, 0), (1, 0)))
        self.assertEqual(self.bot.path_step(field, (2, 0)), DOWN)

    def test_bike_slope_is_avoided_unless_cycling(self):
        for x in range(3):
            for z in range(2):
                self.bot.tiles[1, x, z] = 0
        self.bot.tiles[1, 1, 0] = 0xDA  # Muddy bike slope
        field = dict(map=1, x=0, z=0, objects=[])
        self.bot.s = dict(avatar_state=0)
        self.assertEqual(self.bot.path_step(field, (2, 0)), DOWN)
        self.bot.s = dict(avatar_state=1)
        self.assertEqual(self.bot.path_step(field, (2, 0)), RIGHT)

    def test_clear_ground_is_preferred_to_short_grass_cut(self):
        for x in range(3):
            for z in range(2):
                self.bot.tiles[1, x, z] = 0
        self.bot.tiles[1, 1, 0] = 2  # Tall grass, still normally passable.
        self.assertEqual(self.bot.path_step(dict(map=1, x=0, z=0, objects=[]), (2, 0)), DOWN)

    def test_unexplored_frontier_is_preferred_to_known_dead_end(self):
        for x in range(1, 6):
            for z in range(1, 6):
                self.bot.tiles[1, x, z] = 0x8000 if x == 5 or z in (1, 5) else 0
        # The goal is beyond the east wall. Explore west to find a way around,
        # rather than oscillating between the closest known floor tiles.
        self.assertEqual(self.bot.path_step(dict(map=1, x=4, z=3, objects=[]), (10, 3)), LEFT)

    def test_adjacent_outdoor_headers_share_their_matrix_cache(self):
        for x in range(3):
            self.bot.tiles[0, x, 0] = 0
        self.assertEqual(self.bot.path_step(dict(map=342, matrix=0, x=0, z=0, objects=[]), (2, 0)), RIGHT)

    def test_door_approach_replans_after_crossing_an_outdoor_header(self):
        self.bot.maps = {'MAP_HEADER_ROUTE_215_GATE_TO_VEILSTONE_CITY': 999}
        self.bot.names = {1: 'ROUTE_215'}
        self.bot.s = dict(frame=1, field=dict(map=1, matrix=0, x=576, z=603, busy=0))
        calls = []
        def walk(x, z, label):
            calls.append((x, z))
            self.bot.s['frame'] += 1
            self.bot.s['field'].update(map=2 if len(calls) == 1 else 999, x=575, z=598)
            yield from ()
        self.bot.walk = walk
        with self.assertRaises(StopIteration):
            next(self.bot.warp('ROUTE_215_GATE_TO_VEILSTONE_CITY'))
        self.assertEqual(calls, [(671, 598), (671, 598)])

    def test_unloaded_tiles_do_not_erase_observed_collision(self):
        self.bot.tiles[0, 1, 0] = 0x8000
        self.bot.observe(dict(field=dict(map=342, matrix=0, x=0, z=0, grid='ffff' * 289)))
        self.assertEqual(self.bot.tiles[0, 1, 0], 0x8000)

    def test_direction_is_not_replanned_during_a_step(self):
        self.bot.start_at = 'parcel'
        self.bot.s = dict(frame=1, field=dict(map=1, x=0, z=0, busy=0, moving=1, objects=[]))
        from first_gym import B
        self.assertEqual(next(self.bot.walk(2, 0)), (B, -1, -1, 0, 0))

    def test_approach_tracks_the_current_position_of_a_wandering_npc(self):
        self.bot.start_at = 'parcel'
        self.bot.s = dict(frame=1, field=dict(map=1, x=0, z=0, busy=0, moving=0,
                                            objects=[[20, 1, 0, 14]]))
        # Its old position was five tiles east; it is now beside the player.
        action = next(self.bot.walk(5, 0, adjacent=True, follow=(20, 14)))
        self.assertEqual(action, (0, -1, -1, 0, 0))

    def test_steering_is_held_through_turn_then_released_during_step(self):
        from first_gym import B
        self.bot.start_at = 'bicycle'
        for x in range(3):
            self.bot.tiles[1, x, 0] = 0
        state = dict(frame=1, field=dict(map=1, x=0, z=0, busy=0, moving=0, objects=[]))
        self.bot.s = state
        walk = self.bot.walk(2, 0)
        self.assertEqual(next(walk), (RIGHT | B, -1, -1, 0, 0))
        state['field']['moving'] = 2
        self.assertEqual(walk.send(state), (RIGHT | B, -1, -1, 0, 0))
        state['field']['moving'] = 1
        self.assertEqual(walk.send(state), (B, -1, -1, 0, 0))

    def test_walk_gives_up_a_goal_an_npc_keeps_standing_on(self):
        # A jogger whose loop needs the player's tile never leaves the waypoint.
        self.bot.start_at = 'parcel'
        for x in range(2):
            self.bot.tiles[1, x, 0] = 0
        state = lambda frame: dict(frame=frame, field=dict(map=1, x=0, z=0, busy=0, moving=0,
                                                           objects=[[26, 1, 0, 6]]))
        self.bot.s = state(1)
        walk = self.bot.walk(1, 0)
        self.assertEqual(next(walk), (0, -1, -1, 0, 0))
        for frame in range(2, 122):
            self.assertEqual(walk.send(state(frame)), (0, -1, -1, 0, 0))
        with self.assertRaises(StopIteration):
            walk.send(state(123))

    def test_fainted_replacement_skips_slots_the_game_refuses(self):
        def ui(frame, screen, slot):
            self.bot.s = dict(frame=frame, app_name='ApplicationMain_Battle', battle_order=[0, 1, 2],
                              ui=dict(name='battle_party', state=2, cursor=screen, detail=slot))
            return self.bot.auto()
        # Displayed slot 1 first, then Shift.
        self.assertEqual(ui(0, 0, 0), (0, (192, 32)))
        self.assertEqual(ui(8, 1, 1), (0, (100, 72)))
        # The game keeps showing the same member: it can't battle. Back out.
        self.assertEqual(ui(136, 1, 1), (0, (236, 172)))
        self.assertEqual(ui(144, 0, 1), (0, (64, 72)))
        self.assertEqual(ui(152, 1, 2), (0, (100, 72)))

    def test_refused_replacement_is_skipped_after_a_switch_reordered_the_party(self):
        # Display slot 1 holds party slot 2, already out in a double battle.
        def ui(frame, screen, slot):
            self.bot.s = dict(frame=frame, app_name='ApplicationMain_Battle', battle_order=[0, 2, 1, 3],
                              ui=dict(name='battle_party', state=2, cursor=screen, detail=slot))
            return self.bot.auto()
        self.assertEqual(ui(0, 0, 0), (0, (192, 32)))
        self.assertEqual(ui(8, 1, 1), (0, (100, 72)))
        self.assertEqual(ui(136, 1, 1), (0, (236, 172)))
        self.assertEqual(ui(144, 0, 1), (0, (64, 72)))

    def test_story_completion_stops_navigation_after_scripted_repositioning(self):
        self.bot.s = dict(frame=1, field=dict(map=1, x=114, z=854, busy=1, moving=0))
        walk = self.bot.walk(112, 857, until=lambda: True)
        with self.assertRaises(StopIteration):
            next(walk)

    def test_surf_can_resume_after_an_intervening_trainer_battle(self):
        self.bot.start_at = 'victory-road-b1f'
        self.bot.s = dict(frame=0, field=dict(busy=0, moving=0, dir=0))
        self.bot.objective = 'cross lake'
        surf = self.bot.start_surf(UP)
        next(surf)
        surf.send(dict(frame=1, text_id=1))
        surf.send(dict(frame=1500, text_id=2))
        surf.send(dict(frame=5000, text_id=3, field=dict(busy=1)))
        with self.assertRaises(StopIteration):
            surf.send(dict(frame=5100, avatar_state=2, field=dict(busy=0, moving=0)))

    def test_strength_retries_activation_after_wild_encounter(self):
        self.bot.start_at = 'victory-road-2f'
        self.bot.objective = 'push boulder'
        rock = [16, 5, 33, BOULDER]
        field = dict(busy=0, moving=0, dir=0, objects=[rock])
        self.bot.s = dict(frame=0, battles=0, field=field)
        push = self.bot.clear_obstacle(rock, UP)
        next(push)
        push.send(dict(frame=1, battles=0, field=dict(field, busy=1)))
        push.send(dict(frame=1500, battles=0, text_id=1))
        retry = push.send(dict(frame=4000, battles=1, field=field))
        self.assertEqual(retry[0], A)
        push.send(dict(frame=4001, battles=1, field=dict(field, busy=1)))
        step = push.send(dict(frame=4100, battles=1, field=field))
        self.assertEqual(step[0], UP)
        with self.assertRaises(StopIteration):
            push.send(dict(frame=4120, battles=1, field=dict(field, objects=[[16, 5, 32, BOULDER]])))

    def test_dialogue_deadline_tracks_story_progress(self):
        self.bot.start_at = 'oreburgh'
        self.bot.s = dict(frame=0, text_id=0)
        wait = self.bot.wait(lambda: self.bot.s['frame'] >= 30,
                             'battle and badge', limit=10, progress=True)
        next(wait)
        for frame in range(1, 31):
            state = dict(frame=frame, text_id=frame // 8)
            if frame == 30:
                with self.assertRaises(StopIteration):
                    wait.send(state)
            else:
                wait.send(state)

    def test_dialogue_stall_and_progress_loop_remain_bounded(self):
        self.bot.start_at = 'oreburgh'
        for advancing, deadline in ((False, 10), (True, 50)):
            self.bot.s = dict(frame=0, text_id=0)
            wait = self.bot.wait(lambda: False, 'stuck dialogue', limit=10, progress=True)
            next(wait)
            for frame in range(1, deadline):
                wait.send(dict(frame=frame, text_id=frame if advancing else 0))
            with self.assertRaises(StoryFailure):
                wait.send(dict(frame=deadline, text_id=deadline if advancing else 0))

    def test_double_battle_targets_the_observed_opponent(self):
        from first_gym import A, UP
        self.bot.s = dict(frame=8, battle=dict(menu=12, target_slot=3, cursor=[1, 0, 1]))
        self.assertEqual(self.bot.auto(), (LEFT, None))
        self.bot.s['battle']['target_slot'] = 1
        self.bot.s['battle']['cursor'] = [1, 1, 1]
        self.assertEqual(self.bot.auto(), (UP, None))
        self.bot.s['battle']['cursor'] = [1, 0, 1]
        self.assertEqual(self.bot.auto(), (A, None))

    def test_second_gym_requires_both_badges_after_reload(self):
        from second_gym import Controller as SecondGymController
        bot = SecondGymController.__new__(SecondGymController)
        bot.s = dict(badge=1, forest_badge=0, roark_returned=1,
                     mons=[[151, 100], [400, 20], [357, 20]])
        with self.assertRaises(StoryFailure):
            bot.verify_completion()
        bot.s['forest_badge'] = 1
        bot.s['mons'][1][1] = 23  # Normal double-battle EXP is preserved.
        bot.verify_completion()

    def test_second_scenario_preserves_first_gym_route_prefix(self):
        from second_gym import Controller as SecondGymController
        first = Controller.__new__(Controller).chapters()
        second = SecondGymController.__new__(SecondGymController).chapters()
        self.assertEqual([name for name, _ in second[:len(first)]],
                         [name for name, _ in first])
        self.assertEqual(second[-1][0], 'forest-badge')

    def test_fixture_preserves_story_gifts(self):
        self.bot.s = dict(mons=[[151, 100], [400, 23], [357, 20], [175, 1]])
        self.assertTrue(self.bot.has_fixture())
        self.bot.s['mons'][0][0] = 175
        self.assertFalse(self.bot.has_fixture())

    def test_checkpoint_waits_for_arrival_step_before_opening_menu(self):
        from first_gym import X
        self.bot.start_at = 'ravaged'
        self.bot.s = dict(frame=1, field=dict(busy=0, moving=1))
        save = self.bot.save('floaroma')
        self.assertEqual(next(save), (0, -1, -1, 0, 0))
        self.assertEqual(save.send(dict(frame=2, field=dict(busy=0, moving=0))),
                         (X, -1, -1, 0, 0))

    def test_save_does_not_confirm_before_pause_menu_is_observed(self):
        from first_gym import X
        self.bot.start_at = 'mars'
        self.bot.s = dict(frame=1, text_id=7, field=dict(busy=0, moving=0))
        save = self.bot.save('mars')
        self.assertEqual(next(save), (X, -1, -1, 0, 0))
        self.assertEqual(save.send(dict(frame=2, text_id=7, field=dict(busy=1, moving=0))),
                         (0, -1, -1, 0, 0))

    def test_save_finishes_deferred_scene_and_retries_menu(self):
        from first_gym import A, X
        self.bot.start_at = 'windworks'
        self.bot.s = dict(frame=1, field=dict(busy=0, moving=0))
        save = self.bot.save('windworks')
        self.assertEqual(next(save), (X, -1, -1, 0, 0))
        # The scene takes priority over X; keep advancing it.
        self.assertEqual(save.send(dict(frame=2, text_id=1, field=dict(busy=1, moving=0))),
                         (A, -1, -1, 0, 0))
        # Ordinary control returned, but no menu opened: retry X.
        self.assertEqual(save.send(dict(frame=8, text_id=2, field=dict(busy=0, moving=0))),
                         (X, -1, -1, 0, 0))

    def test_navigation_holds_run_without_adding_cancel_to_dialogue(self):
        from first_gym import A, B
        self.bot.start_at = 'forest-badge'
        for x in range(3):
            self.bot.tiles[1, x, 0] = 0
        self.bot.s = dict(frame=8, field=dict(map=1, x=0, z=0, busy=0, moving=0, objects=[]))
        self.assertEqual(next(self.bot.walk(2, 0)), (RIGHT | B, -1, -1, 0, 0))
        self.assertEqual(self.bot.auto(), (A, None))

    def test_third_gym_extends_second_route_and_checks_relic_badge(self):
        from second_gym import Controller as SecondGymController
        from third_gym import Controller as ThirdGymController
        bot = ThirdGymController.__new__(ThirdGymController)
        prefix = SecondGymController.__new__(SecondGymController).chapters()
        self.assertEqual([n for n, _ in bot.chapters()[:len(prefix)]], [n for n, _ in prefix])
        bot.s = dict(badge=1, forest_badge=1, relic_badge=0, bicycle=1, roark_returned=1,
                     mons=[[151, 100], [400, 20], [357, 20]])
        with self.assertRaises(StoryFailure):
            bot.verify_completion()
        bot.s['relic_badge'] = 1
        bot.verify_completion()

    def test_hearthome_clues_select_every_randomized_door(self):
        from third_gym import Controller as ThirdGymController
        for room, base, count in ((1, 0, 3), (2, 3, 5)):
            for index in range(count):
                self.assertEqual(ThirdGymController.clue_door_index([5, 6, base + index], room), index)
            with self.assertRaises(StoryFailure):
                ThirdGymController.clue_door_index([5, 6, 8], room)

    def test_bag_opening_waits_for_choices_before_confirming(self):
        from first_gym import X
        self.bot.start_at = 'bicycle'
        self.bot.s = dict(frame=1, text_id=3, field=dict(busy=0, moving=0))
        menu = self.bot.open_pause_menu('BAG')
        self.assertEqual(next(menu), (X, -1, -1, 0, 0))
        self.assertEqual(menu.send(dict(frame=2, text_id=3, field=dict(busy=1, moving=0))),
                         (0, -1, -1, 0, 0))
        with self.assertRaises(StopIteration):
            menu.send(dict(frame=3, text_id=3, field=dict(busy=1, moving=0),
                           menu=dict(cursor=0, choices=['POKEDEX', 'BAG', 'SAVE'])))
        self.assertEqual(self.bot.menu_target, 'BAG')

    def test_clock_rotation_discards_remote_stale_tiles_and_failed_edges(self):
        self.bot.dynamic_layouts[113] = 3
        self.bot.tiles[113, 11, 19] = 0x8000  # Beyond the new local window.
        self.bot.tiles[0, 300, 530] = 0
        self.bot.blocked.add((113, (11, 18), (11, 19)))
        self.bot.observe(dict(eterna_clock=4, field=dict(map=1, matrix=113,
                              x=11, z=4, grid='0000' * 289)))
        self.assertNotIn((113, 11, 19), self.bot.tiles)
        self.assertEqual(self.bot.tiles[113, 11, 5], 0)
        self.assertEqual(self.bot.tiles[0, 300, 530], 0)
        self.assertFalse(self.bot.blocked)
        self.bot.tiles[113, 11, 19] = 0
        self.bot.observe(dict(eterna_clock=4, field=dict(map=1, matrix=113, x=11, z=5)))
        self.assertIn((113, 11, 19), self.bot.tiles)

    def test_bicycle_pocket_scan_waits_for_switch_animation(self):
        from third_gym import Controller as ThirdGymController
        bot = ThirdGymController.__new__(ThirdGymController)
        bot.s = dict(frame=8, app_state=2, menu=dict(choices=['Honey']))
        self.assertEqual(bot.bicycle_pocket_controls(), (0, None))
        bot.s['app_state'] = 1
        self.assertEqual(bot.bicycle_pocket_controls(), (LEFT, None))
        bot.s['menu'] = None
        self.assertEqual(bot.bicycle_pocket_controls(), (0, None))

    def test_runtime_copies_assets_and_excludes_all_player_saves(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build, output = root / 'build', root / 'output'
            source = build / 'pokeplatinum'
            source.mkdir(parents=True)
            output.mkdir()
            for name in ('save.bin', 'save1.bin', 'Startsave2.bin', 'asave2.bin',
                         'save1.bak', 'save1.1.bak', 'sim_config.ini', 'header.bin'):
                (source / name).write_text('original')
            (source / 'autosave').mkdir()
            (source / 'autosave/save1.bin.2026-01-01.bak').write_text('backup')
            (build / 'main').write_text('test binary')
            (source / 'assets').mkdir()
            (source / 'assets/save.bin').write_text('legitimate asset')
            runtime = prepare_runtime(build, output)
            self.assertEqual((runtime / 'assets/save.bin').read_text(), 'legitimate asset')
            self.assertEqual((runtime / 'header.bin').read_text(), 'original')
            self.assertFalse(list(runtime.glob('*save*.bin')))
            self.assertFalse(list(runtime.glob('*.bak')))
            self.assertFalse((runtime / 'autosave').exists())
            self.assertEqual((source / 'save1.bin').read_text(), 'original')
            (runtime / 'header.bin').write_text('changed')
            self.assertEqual((source / 'header.bin').read_text(), 'original')

    def test_without_bw2_only_excludes_optional_runtime_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory)
            source = build / 'pokeplatinum'
            (source / 'bw2').mkdir(parents=True)
            (source / 'bw2/a').write_text('optional')
            (source / 'data/bw2').mkdir(parents=True)
            (build / 'main').write_text('test binary')
            runtime = prepare_runtime(build, build / 'fallback', without_bw2=True)
            self.assertFalse((runtime / 'bw2').exists())
            self.assertTrue((runtime / 'data/bw2').is_dir())
            runtime = prepare_runtime(build, build / 'normal')
            self.assertEqual((runtime / 'bw2/a').read_text(), 'optional')

    def test_custom_configs_are_copied_without_changing_sources(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build, output = root / 'build', root / 'output'
            source = build / 'pokeplatinum'
            source.mkdir(parents=True)
            (build / 'main').write_text('test binary')
            configs = {
                'sim_config.ini': b'[General]\r\nInternalResolutionScale=2\r\n',
                'sim_config_prj.ini': b'[General]\nBW2BattleVisuals=true\nBattlePacing=Turbo\n',
                'save1.bin.run.ini': b'[Gameplay]\ninfiniteTMs=true\n',
            }
            for name in configs:
                (source / name).write_text('player settings')
            runtime = prepare_runtime(build, output, configs)
            for name, contents in configs.items():
                self.assertEqual((runtime / name).read_bytes(), contents)
                (runtime / name).write_text('changed during run')
                self.assertEqual((source / name).read_text(), 'player settings')

    def test_partial_config_override_keeps_other_runner_defaults(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root / 'build'
            (build / 'pokeplatinum').mkdir(parents=True)
            (build / 'main').write_text('test binary')
            default = prepare_runtime(build, root / 'default')
            custom = prepare_runtime(build, root / 'custom',
                                     {'sim_config_prj.ini': b'[General]\nBW2BattleVisuals=true\n'})
            self.assertEqual((custom / 'sim_config.ini').read_bytes(),
                             (default / 'sim_config.ini').read_bytes())
            self.assertIn('BattlePacing=Smooth', (default / 'sim_config_prj.ini').read_text())
            self.assertFalse((custom / 'save1.bin.run.ini').exists())
            self.assertFalse((default / 'save1.bin.run.ini').exists())

    def test_unreadable_custom_config_fails_before_creating_output(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for option in ('--sim-config', '--project-config'):
                for path in (root / 'missing.ini', root):
                    with self.subTest(option=option, path=path):
                        output = root / 'output'
                        result = subprocess.run(
                            [sys.executable, str(Path(__file__).with_name('first_gym.py')),
                             '--output', str(output), option, str(path)],
                            capture_output=True, text=True)
                        self.assertEqual(result.returncode, 2)
                        self.assertIn(f'{option}:', result.stderr)
                        self.assertFalse(output.exists())

    def test_run_file_needs_a_checkpoint(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            output, rules = root / 'output', root / 'rules.ini'
            rules.write_text('[Gameplay]\ninfiniteTMs=true\n')
            command = [sys.executable, str(Path(__file__).with_name('first_gym.py')), '--output', str(output)]
            for argv, message in (
                    (['--run-file', str(rules)], '--run-file needs --checkpoint'),
                    (['--run-file', str(root / 'missing.ini'), '--checkpoint', str(root / 'save.bin'),
                      '--start-after', 'starter'], '--run-file:')):
                with self.subTest(argv=argv):
                    result = subprocess.run(command + argv, capture_output=True, text=True)
                    self.assertEqual(result.returncode, 2)
                    self.assertIn(message, result.stderr)
                    self.assertFalse(output.exists())


class VeilstoneGymPunchingBags(unittest.TestCase):
    """Bag rules from overlay008/gym_features.c, and the kick planner."""

    def setUp(self):
        import re
        from fourth_gym import PunchingBagRules
        self.rules = PunchingBagRules()
        source = (ROOT / 'src/overlay008/gym_features.c').read_text()
        def positions(name):
            body = source[source.index(name):]
            body = body[body.index('{') + 1:body.index('};')]
            # Objects are created two tiles north of their table entries.
            return [(int(x), int(z) - 2) for x, z in re.findall(r'\.x = (\d+), \.z = (\d+)', body)]
        self.bags = positions('sPunchingBagPositions[')
        self.stacks = frozenset(positions('sTireStackPositions['))

    def test_kicks_slide_to_the_track_end_and_topple_stacks(self):
        # A known solution, checked against the game.
        kicks = [((15, 26), RIGHT, (19, 26)), ((3, 10), DOWN, (3, 14)), ((3, 14), RIGHT, (7, 14)),
                 ((8, 20), UP, (8, 17)), ((8, 17), LEFT, (3, 17)), ((3, 17), DOWN, (3, 20)),
                 ((4, 22), UP, (4, 12)), ((4, 12), RIGHT, (7, 12)), ((20, 17), UP, (20, 12)),
                 ((16, 10), LEFT, (13, 10)), ((13, 10), LEFT, (9, 10)), ((8, 7), RIGHT, (11, 7))]
        stacks = self.stacks
        for bag, key, stop in kicks:
            dx, dz, _ = next(d for d in DIRECTIONS if d[2] == key)
            self.assertEqual(self.rules.kick(bag, dx, dz, stacks)[0], stop)
            stacks = self.rules.kick(bag, dx, dz, stacks)[1]
        self.assertEqual(stacks, {(19, 10), (22, 7), (23, 28)})
        # Its track ends here, so the bag can't move.
        self.assertIsNone(self.rules.kick((3, 10), 0, -1, self.stacks))

    def test_planner_kicks_a_bag_to_open_a_corridor(self):
        # The stack at (8, 14) closes a corridor; the bag at (3, 14) topples it
        # and stops at (7, 14), which a short detour passes.
        open_tiles = {(x, 14) for x in range(1, 12)} | {(2, 13), (6, 15), (7, 15), (8, 15)}
        walls = {(x, z) for x in range(32) for z in range(32)} - open_tiles
        plan = self.rules.plan((2, 13), {(3, 14)}, {(8, 14)}, walls, {(11, 14)})
        self.assertEqual(plan, [((2, 14), 3, (3, 14), (7, 14))])
        self.assertEqual(self.rules.plan((2, 13), set(), set(), walls, {(11, 14)}), [])

    def test_planner_reports_unsolvable_layouts(self):
        walls = {(x, z) for x in range(32) for z in range(32)} - {(1, 1), (2, 1)}
        self.assertIsNone(self.rules.plan((1, 1), set(), set(), walls, {(5, 5)}))


class PastoriaGymWater(unittest.TestCase):
    """Route planning over the gym's three water levels."""

    def gym(self, rows):
        # rows[level][z][x]: '.' open at that level, '#' blocked.
        from fifth_gym import PastoriaGym
        width, height = len(rows[0][0]), len(rows[0])
        moves = []
        for grid in rows:
            open_tiles = {(x, z) for z, row in enumerate(grid) for x, c in enumerate(row) if c == '.'}
            digits = ''
            for z in range(height):
                for x in range(width):
                    bits = sum(1 << d for d, (dx, dz, _) in enumerate(DIRECTIONS)
                               if (x, z) not in open_tiles or (x + dx, z + dz) not in open_tiles)
                    digits += f'{bits:x}'
            moves.append(digits)
        gym = PastoriaGym((width, height), moves)
        gym.buttons = {}
        return gym

    def test_presses_a_button_to_cross_at_another_level(self):
        # The east half only opens at level 2; the button at (1, 1) sets it.
        low = ['#####', '#..##', '#####']
        high = ['#####', '#....', '#####']
        gym = self.gym([low, low, high])
        gym.buttons = {(1, 1): 2}
        self.assertEqual(gym.plan((2, 1), 0, set(), {(4, 1)}),
                         [((1, 1), 2), ((2, 1), 2), ((3, 1), 2), ((4, 1), 2)])
        self.assertIsNone(gym.plan((2, 1), 0, {(1, 1)}, {(4, 1)}))

    def test_button_of_the_current_colour_keeps_the_level(self):
        row = ['#....#']
        gym = self.gym([row, row, row])
        gym.buttons = {(2, 0): 1}
        self.assertEqual(gym.plan((1, 0), 1, set(), {(3, 0)}), [((2, 0), 1), ((3, 0), 1)])
        self.assertEqual(gym.plan((1, 0), 0, set(), {(3, 0)}), [((2, 0), 1), ((3, 0), 1)])

    def test_unloaded_tiles_are_open_until_a_report_covers_them(self):
        row = ['#...#']
        gym = self.gym([row, row, row])
        unloaded = ['x' * 5] * 3
        gym.moves = [m[:2] + 'x' + m[3:] for m in gym.moves]
        self.assertFalse(gym.blocked(0, 2, 0, 2))
        later = gym.merged((5, 1), ['ffcff'] * 3)
        self.assertTrue(later.blocked(0, 2, 0, 2))
        # A report with the tile unloaded again keeps what was learned.
        self.assertEqual(later.merged((5, 1), unloaded).moves, later.moves)

    def test_button_table_comes_from_the_gym_events(self):
        from fifth_gym import PastoriaGym
        buttons = PastoriaGym((32, 64), ['0' * 32 * 64] * 3).buttons
        self.assertEqual(sorted(set(buttons.values())), [0, 1, 2])
        self.assertEqual(len(buttons), 10)


class CanalaveGymLifts(unittest.TestCase):
    """Route planning over the gym's floors and lifts."""

    def trainer_step(self):
        from sixth_gym import Controller as SixthGym
        bot = SixthGym.__new__(SixthGym)
        bot.start_at = 'canalave'
        bot.s = dict(frame=0, battles=0, field=dict(x=24, z=5, busy=0, moving=0))
        step = bot.ride_step((24, 4), (24, 4, 2), 'approach David')
        next(step)
        step.send(dict(frame=1, battles=0, field=dict(x=24, z=4, busy=1, moving=0)))
        return step

    def test_long_trainer_battle_resumes_after_four_idle_frames(self):
        step = self.trainer_step()
        for frame in (2, 5000, 10000, 15000):
            step.send(dict(frame=frame, battles=0, text_id=frame))
        for frame in range(15001, 15004):
            pad = step.send(dict(frame=frame, battles=1, field=dict(x=24, z=4, busy=0, moving=0)))
            self.assertEqual(pad[0], 0)
        with self.assertRaises(StopIteration) as done:
            step.send(dict(frame=15004, battles=1, field=dict(x=24, z=4, busy=0, moving=0)))
        self.assertEqual(done.exception.value, 'interrupted')

    def test_stalled_trainer_battle_still_times_out(self):
        step = self.trainer_step()
        step.send(dict(frame=2, battles=0, text_id=1))
        with self.assertRaisesRegex(StoryFailure, 'timeout: approach David'):
            step.send(dict(frame=12002, battles=0, text_id=1))

    def gym(self, floors, platforms):
        from sixth_gym import CanalaveGym
        gym = CanalaveGym.__new__(CanalaveGym)
        gym.collision = [[0 if (x, z) in open_tiles else 1 for z in range(32) for x in range(32)]
                         for open_tiles in floors]
        gym.platforms = platforms
        return gym

    def test_rides_a_lift_to_another_floor(self):
        ground = {(x, 0) for x in range(3)}
        upper = {(2, 0), (3, 0), (4, 0)}
        gym = self.gym([ground, upper], [((2, 0, 0), (2, 10, 0))])
        plan = gym.plan((0, 0, 0), 0, set(), {(4, 0, 1)})
        self.assertEqual([land for _, land, _ in plan], [(1, 0, 0), (2, 0, 1), (3, 0, 1), (4, 0, 1)])
        self.assertEqual(plan[1][2], 1)
        # A lift waiting at its other stop is only a ledge here.
        self.assertIsNone(gym.plan((0, 0, 0), 1, set(), {(4, 0, 1)}))

    def test_people_block_only_their_own_floor(self):
        ground = {(x, 0) for x in range(3)}
        upper = {(2, 0), (3, 0), (4, 0)}
        gym = self.gym([ground, upper], [((2, 0, 0), (2, 10, 0))])
        self.assertIsNotNone(gym.plan((0, 0, 0), 0, {(3, 0, 0)}, {(4, 0, 1)}))
        self.assertIsNone(gym.plan((0, 0, 0), 0, {(3, 0, 1)}, {(4, 0, 1)}))

    def test_gym_data_reaches_byron_from_the_entrance(self):
        from sixth_gym import CanalaveGym
        gym = CanalaveGym()
        self.assertEqual(len(gym.platforms), 24)
        # The state a first visit starts in (PersistedMapFeatures_InitForPastoriaGym, misnamed)
        source = (ROOT / 'src/persisted_map_features_init.c').read_text().split('sCanalaveGymPlatformsStartInPositionB[', 1)[1]
        starts = [flag == 'TRUE' for flag in re.findall(r'TRUE|FALSE', source.split('};', 1)[0])]
        self.assertEqual(len(starts), 24)
        states = sum(1 << i for i, start in enumerate(starts) if start)
        goals = {(16 + dx, 3 + dz, 3) for dx, dz, _ in DIRECTIONS}
        self.assertIsNotNone(gym.plan((16, 26, 0), states, set(), goals))


class SnowpointSlides(unittest.TestCase):
    """Planning over slides learned in the game."""

    def test_explores_then_reuses_learned_slides(self):
        from seventh_gym import SlideModel
        model = SlideModel()
        self.assertEqual(model.plan((0, 0), set(), {(5, 0)}), ([0], False))
        for direction in (0, 1, 2):
            model.record((0, 0), direction, (0, 0), {(0, 0)}, frozenset(), frozenset())
        model.record((0, 0), 3, (5, 0), {(x, 0) for x in range(7)}, frozenset(), frozenset())
        self.assertEqual(model.plan((0, 0), set(), {(5, 0)}), ([3], True))

    def test_slide_is_relearned_when_an_object_on_its_path_changed(self):
        from seventh_gym import SlideModel
        model = SlideModel()
        # Sliding right broke the snowball at (3, 0) and stopped at (2, 0).
        model.record((0, 0), 3, (2, 0), {(0, 0), (1, 0), (2, 0), (3, 0)},
                     frozenset({(3, 0)}), frozenset())
        self.assertEqual(model.known((0, 0), 3, frozenset({(3, 0)})), ((2, 0), frozenset()))
        self.assertIsNone(model.known((0, 0), 3, frozenset()))
        # Objects off the path don't matter.
        self.assertIsNotNone(model.known((0, 0), 3, frozenset({(3, 0), (9, 9)})))


class GridBagScan(unittest.TestCase):
    def test_visits_every_cell_then_opens_next_pocket(self):
        from third_gym import Controller as ThirdGymController
        bot = ThirdGymController.__new__(ThirdGymController)
        bot.grid_scan = [None, 0]
        for columns, count, start in ((1, 5, 0), (3, 7, 4), (4, 8, 7), (2, 0, 0)):
            # Each case is its own pocket, so the scan starts over.
            selected, visited, pocket = start, {start}, columns
            for frame in range(0, 8 * 40, 8):
                bot.s = dict(frame=frame)
                key = bot.grid_bag_scan(dict(state=pocket, cursor=selected, detail=columns << 16 | count << 20))
                if key == RIGHT and (count == 0 or selected == count - 1):
                    break
                target = {RIGHT: selected + 1, LEFT: selected - 1, DOWN: selected + columns, UP: selected - columns}[key]
                selected = min(target, count - 1)
                visited.add(selected)
            else:
                self.fail(f'scan of {count} items in {columns} columns did not finish')
            self.assertEqual(visited, set(range(count)) or {0})


if __name__ == '__main__':
    unittest.main()
