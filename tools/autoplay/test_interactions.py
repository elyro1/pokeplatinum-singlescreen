"""Checks for interaction decisions that previously selected the wrong action."""
import tempfile
import unittest
from pathlib import Path

from first_gym import A, B, DOWN, LEFT, RIGHT, START, UP, StoryFailure, restore_menus
from interactions import Controller, R_BUTTON


class InteractionTests(unittest.TestCase):
    def setUp(self):
        self.bot = Controller.__new__(Controller)
        self.bot.menu_target = None
        self.bot.battle_action = ('switch', 0)
        self.bot.s = dict(frame=8, battle=None, ui=None)

    def run_ui(self, task, frames):
        self.bot.start_at = 'relic-badge'
        self.bot.checks = {}
        command = next(task)
        for key, ui in frames:
            self.assertEqual(command[0], key)
            state = dict(frame=self.bot.s['frame'] + 1, ui=ui)
            try:
                command = task.send(state)
            except StopIteration as done:
                self.assertEqual(state['frame'], 8 + len(frames))
                return done.value
        self.fail(f'unexpected further input: {command}')

    def test_page_cycle_waits_for_transition_and_wrap(self):
        def page(index):
            return dict(name='dex_entry', state=index)
        self.bot.s['ui'] = page(0)
        frames = [(0, page(0)), (RIGHT, None), (0, page(5)),
                  (0, page(5)), (RIGHT, page(5)), (0, page(0))]
        self.assertEqual(self.run_ui(self.bot.cycle_pages('dex_entry', 'state'), frames), [0, 5])

    def test_page_cycle_rejects_loop_missing_initial_page(self):
        def page(index):
            return dict(name='summary', cursor=index)
        self.bot.s['ui'] = page(0)
        # Each press changes page, but the first page never returns.
        with self.assertRaisesRegex(StoryFailure, 'cycle incomplete'):
            self.run_ui(self.bot.cycle_pages('summary', 'cursor'),
                        [step for i, j in ((0, 1), (1, 2), (2, 1))
                         for step in ((0, page(i)), (RIGHT, page(j)))])

    def test_poketch_stops_cancelling_while_app_restarts(self):
        def watch(app, detail=2):
            return dict(name='poketch', state=19, cursor=app, detail=detail)
        self.bot.s['ui'] = watch(3)
        frames = [(0, watch(3)), (START, watch(3, -1))] + [(0, watch(3, -1))] * 6
        frames += [(B, watch(3, 0))] + [(0, watch(3, 0))] * 8 + [(0, watch(3))]
        frames += [(0, watch(3)), (R_BUTTON, watch(4)), (0, watch(4)), (R_BUTTON, watch(3))]
        self.run_ui(self.bot.poketch_checks(), frames)
        self.assertEqual(self.bot.checks['poketch:apps']['apps'], [3, 4])

    def test_key_item_scan_from_saved_list_position(self):
        self.bot.list_from_top = False
        for pocket, cursor, key in [(0, 2, LEFT), (7, 5, UP), (7, 1, DOWN), (7, 2, DOWN)]:
            self.bot.s['ui'] = dict(name='bag_list', state=pocket, cursor=cursor)
            self.assertEqual(self.bot.key_item_controls(), (key, None))
        self.bot.s['ui'] = None
        self.assertEqual(self.bot.key_item_controls(), (0, None))

    def test_key_item_grid_scan_returns_to_first_cell(self):
        self.bot.grid_scan = [None, 0]
        self.bot.s['ui'] = dict(name='bag_grid', state=7, cursor=4, detail=3 << 16 | 5 << 20)
        self.assertEqual(self.bot.key_item_controls(), (UP, None))

    def test_key_item_never_confirms_register_or_cancel(self):
        def already_open(*args):
            yield from ()
        self.bot.open_feature = already_open
        self.bot.items = {'ITEM_TOWN_MAP': 442}
        for choices, cursor in [(['REGISTER', 'CANCEL'], 0), (['USE', 'CANCEL'], 1)]:
            self.bot.s = dict(frame=8, inventory=[[442, 1]], ui=dict(name='bag_list', state=7, detail=442))
            self.bot.start_at = 'relic-badge'
            task = self.bot.use_key_item('ITEM_TOWN_MAP')
            self.assertEqual(next(task)[0], 0)
            self.assertEqual(task.send(dict(frame=9))[0], A)
            with self.assertRaisesRegex(StoryFailure, 'unexpected ITEM_TOWN_MAP action'):
                task.send(dict(frame=10, menu=dict(kind=1, cursor=cursor, choices=choices)))

    def test_menu_snapshot_detects_held_item_and_badge_changes(self):
        self.bot.s.update(mons=[[151, 100, 200, 200, 42, 0, 0]], badges=19, inventory=[], boxed=[], money=120, registered=0, option_frame=0)
        original = self.bot.saved_state()
        self.bot.s['mons'][0][6] = 100
        self.assertNotEqual(original, self.bot.saved_state())
        self.bot.s['mons'][0][6] = 0
        self.bot.s['badges'] = 3
        self.assertNotEqual(original, self.bot.saved_state())

    def test_trial_restores_both_files_and_removes_stale_rules(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            runtime = output / 'game'
            runtime.mkdir()
            save = runtime / 'save1.bin'
            rules = runtime / 'save1.bin.run.ini'
            (output / 'checkpoint-menus.bin').write_bytes(b'original')
            save.write_bytes(b'trial')
            rules.write_bytes(b'trial rules')
            restore_menus(output, runtime)
            self.assertEqual(save.read_bytes(), b'original')
            self.assertFalse(rules.exists())
            (output / 'checkpoint-menus.bin.run.ini').write_bytes(b'original rules')
            restore_menus(output, runtime)
            self.assertEqual(rules.read_bytes(), b'original rules')

    def test_heap_check_distinguishes_growth_from_one_off_and_fluctuating_usage(self):
        samples = [{1: 10, 2: 100, 3: 50}, {1: 11, 2: 150, 3: 49},
                   {1: 12, 2: 150, 3: 51}, {1: 13, 2: 150, 3: 50}]
        self.assertEqual(self.bot.heap_growth(samples), {1: [10, 11, 12, 13]})
        with self.assertRaises(StoryFailure):
            self.bot.heap_growth([{}, {}, {}])

    def test_move_and_place_refuse_shift_and_release(self):
        for action, expected in [('move', 34), ('place', 35), ('withdraw', 38)]:
            controls = self.bot.storage_select(1, action)
            for entry in (34, 35, 36, 38, 39, 42):
                self.bot.s['ui'] = dict(name='storage_menu', detail=entry)
                self.assertEqual(controls(), (A if expected == entry else UP, None))

    def test_move_in_box_rejects_full_box(self):
        self.bot.s['boxed'] = [[0, i, 1, i] for i in range(30)]
        with self.assertRaisesRegex(StoryFailure, 'no empty slot'):
            next(self.bot.move_in_box(self.bot.s['boxed'][0], self.bot.s['boxed'][1:]))

    def test_dowsing_cursor_moves_one_cell_and_returns(self):
        self.bot.start_at = 'relic-badge'
        self.bot.checks = {}
        def state(frame, x):
            return dict(frame=frame, watch=dict(name='dowsing', cursor=x, detail=100))
        self.bot.s = state(1, 112)
        task = self.bot.watch_controls(6)
        self.assertEqual(next(task)[0], 0)
        self.assertEqual(task.send(state(2, 112))[0], RIGHT)
        self.assertEqual(task.send(state(3, 120))[0], 0)
        self.assertEqual(task.send(state(4, 120))[0], LEFT)
        with self.assertRaises(StopIteration):
            task.send(state(5, 112))
        self.assertIn('poketch:dowsing', self.bot.checks)

    def test_poketch_rejects_stale_party_count(self):
        self.bot.s.update(party=4, watch=dict(name='party', cursor=0, detail=3))
        with self.assertRaisesRegex(StoryFailure, 'party count'):
            next(self.bot.watch_controls(4))

    def test_item_scan_reaches_medicine_and_tm_pockets(self):
        for pocket in (1, 3):
            self.bot.s['ui'] = dict(name='bag_grid', state=0, cursor=0, detail=0)
            self.assertEqual(self.bot.key_item_controls(pocket), (RIGHT, None))

    def test_switch_back_uses_displayed_party_order(self):
        self.bot.s.update(ui=dict(name='battle_party', state=1, cursor=0, detail=0),
                          battle_order=[1, 0, 2, 3, 4, 5])
        self.assertEqual(self.bot.auto(), (0, (192, 32)))
        self.bot.s['battle_order'] = [0, 1, 2, 3, 4, 5]
        self.assertEqual(self.bot.auto(), (0, (64, 24)))

    def test_party_selection_waits_for_order_observation(self):
        self.bot.s['ui'] = dict(name='battle_party', state=1, cursor=0, detail=0)
        self.assertEqual(self.bot.auto(), (0, None))

    def test_double_requires_bw2_when_assets_are_ready(self):
        self.bot.s['battles'] = 0
        self.bot.start_at = 'relic-badge'
        run = self.bot.battle_checks()
        self.assertEqual(next(run)[3], 3)
        battle = dict(menu=11, type=3, battlers=4, battler=0, bw2=0)
        with self.assertRaisesRegex(StoryFailure, 'renderer'):
            run.send(dict(frame=9, battles=0, bw2_assets=1, battle=battle))

    def test_double_requires_both_move_menus(self):
        self.bot.s['battles'] = 0
        self.bot.start_at = 'relic-badge'
        self.bot.auto = lambda: (0, None)
        run = self.bot.battle_checks()
        next(run)
        battle = dict(menu=11, type=3, battlers=4, battler=0, bw2=0)
        run.send(dict(frame=9, battles=0, bw2_assets=0, battle=battle))
        with self.assertRaisesRegex(StoryFailure, 'double battle incomplete'):
            run.send(dict(frame=10, battles=1, last_result=1, app_name='FieldMap_Main', field=dict(busy=False)))

    def test_only_first_capture_opens_dex(self):
        first = ['ball_throw', 'caught', 'dex_fade', 'dex_open', 'dex_ready', 'dex_close', 'capture_end']
        repeat = ['ball_throw', 'caught', 'capture_end']
        self.bot.check_capture_stages(['ball_throw', 'break_free'] + first, registered=False, fled=False)
        self.bot.check_capture_stages(repeat, registered=True, fled=False)
        for stages, registered in [(first, True), (repeat, False), (first[:-2] + ['capture_end'], False),
                                   (first[:3] + ['dex_ready', 'dex_open'] + first[5:], False)]:
            with self.assertRaisesRegex(StoryFailure, 'capture sequence'):
                self.bot.check_capture_stages(stages, registered, fled=False)

    def test_safari_escape_requires_failed_throws(self):
        self.bot.check_capture_stages(['ball_throw', 'break_free'], registered=False, fled=True)
        for stages in ([], ['ball_throw'], ['ball_throw', 'caught', 'capture_end']):
            with self.assertRaisesRegex(StoryFailure, 'capture sequence'):
                self.bot.check_capture_stages(stages, registered=True, fled=True)

    def test_capture_rejects_bw2_drawing_over_dex(self):
        self.bot.items = {'ITEM_SAFARI_BALL': 5}
        self.bot.s.update(battles=1, battle=dict(defender=[194], bw2=1, caught=0),
                          ui=dict(name='dex_open', state=1, cursor=194, detail=5))
        with self.assertRaisesRegex(StoryFailure, 'wrong renderer'):
            next(self.bot.capture_transitions('ITEM_SAFARI_BALL'))

    def test_safari_does_not_spend_balls_when_catching_is_blocked(self):
        self.bot.s.update(safari_balls=29)
        self.bot.start_at = 'relic-badge'
        run = self.bot.safari_capture(True, False)
        next(run)
        with self.assertRaisesRegex(StoryFailure, 'Nuzlocke'):
            run.send(dict(frame=9, marsh_species=194, mons=[], boxed=[], battle=dict(menu=7),
                          run=dict(balls_blocked=1)))

    def test_safari_cannot_start_another_encounter_with_zero_balls(self):
        self.bot.s.update(safari_balls=0)
        with self.assertRaisesRegex(StoryFailure, 'ran out of Safari Balls'):
            next(self.bot.safari_capture(True, False))

    def test_safari_counts_party_and_pc_and_retries_with_remaining_balls(self):
        self.bot.start_at = 'relic-badge'
        self.bot.checks = {}
        self.bot.battle_action = None
        self.bot.items = {'ITEM_SAFARI_BALL': 5}
        self.bot.maps = {'MAP_HEADER_GREAT_MARSH_5': 508}
        self.bot.s.update(safari_balls=29, battles=2)
        run = self.bot.safari_capture(True, False)
        self.assertEqual(next(run)[3], 5)
        state = dict(marsh_species=194, marsh_caught=1, mons=[[194]], boxed=[], battles=2,
                     safari_balls=29, last_result=4)
        battle = dict(menu=7, type=32, defender=[194], bw2=0, caught=1)

        def step(frame, event=None, **extra):
            ui = dict(name=event, state=0, cursor=194, detail=5) if event else None
            return run.send(dict(state, frame=frame, ui=ui, **extra))

        step(9, battle=battle)
        step(10, 'ball_throw')
        step(11, 'break_free')
        state.update(battles=3, last_result=5, safari_balls=28)
        field = dict(app_name='FieldMap_Main', field=dict(busy=False, map=508))
        self.assertEqual(step(12, **field)[3], 5)
        step(13, battle=battle)
        step(14, 'ball_throw')
        step(15, 'caught')
        step(16, 'capture_end')
        state.update(battles=4, last_result=4, safari_balls=27, boxed=[[0, 0, 194, 123]])
        with self.assertRaises(StopIteration):
            step(17, **field)
        self.assertEqual(self.bot.checks['safari:repeat']['attempts'], 2)
        self.assertEqual(self.bot.checks['safari:repeat']['balls_used'], 2)

    def test_capture_selects_balls_and_use_confirmation(self):
        self.bot.battle_action = ('catch', 0)
        self.bot.s['ui'] = dict(name='battle_bag', state=1, cursor=0, detail=0)
        self.assertEqual(self.bot.auto(), (0, (192, 40)))
        self.bot.s['ui']['state'] = 3
        self.assertEqual(self.bot.auto(), (0, (100, 170)))

    def test_wait_policy_does_not_attack_at_first_action_menu(self):
        self.bot.battle_action = ('wait', 0)
        self.bot.s['battle'] = dict(menu=1, type=0)
        self.assertEqual(self.bot.auto(), (0, None))

    def test_quantity_selection_waits_until_requested_amount(self):
        self.bot.s['ui'] = dict(name='shop', state=6, cursor=1, detail=4)
        controls = self.bot.shop_controls(15)
        self.assertEqual(controls(), (UP, None))
        self.bot.s['ui']['cursor'] = 15
        self.assertEqual(controls(), (A, None))

    def test_storage_never_confirms_release(self):
        self.bot.s['ui'] = dict(name='storage_menu', state=4, cursor=5, detail=42)
        self.assertEqual(self.bot.storage_select(4)(), (UP, None))
        self.bot.s['ui']['detail'] = 39
        self.assertEqual(self.bot.storage_select(4)(), (A, None))

    def test_shop_does_not_confirm_before_quantity_selection_is_ready(self):
        self.bot.s['ui'] = dict(name='shop', state=5, cursor=1, detail=4)
        self.assertEqual(self.bot.shop_controls(15)(), (0, None))
        self.bot.s['ui']['state'] = 7
        self.assertEqual(self.bot.shop_controls(15)(), (0, None))


if __name__ == '__main__':
    unittest.main()
