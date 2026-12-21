"""Checks for interaction decisions that previously selected the wrong action."""
import unittest

from first_gym import A, B, DOWN, LEFT, RIGHT, START, UP, StoryFailure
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
        self.bot.s.update(mons=[[151, 100, 200, 200, 42, 0, 0]], badges=19, inventory=[], boxed=[], money=120)
        original = self.bot.saved_state()
        self.bot.s['mons'][0][6] = 100
        self.assertNotEqual(original, self.bot.saved_state())
        self.bot.s['mons'][0][6] = 0
        self.bot.s['badges'] = 3
        self.assertNotEqual(original, self.bot.saved_state())

    def test_switch_back_uses_displayed_party_order(self):
        self.bot.s.update(ui=dict(name='battle_party', state=1, cursor=0, detail=0),
                          battle_order=[1, 0, 2, 3, 4, 5])
        self.assertEqual(self.bot.auto(), (0, (192, 32)))
        self.bot.s['battle_order'] = [0, 1, 2, 3, 4, 5]
        self.assertEqual(self.bot.auto(), (0, (64, 24)))

    def test_party_selection_waits_for_order_observation(self):
        self.bot.s['ui'] = dict(name='battle_party', state=1, cursor=0, detail=0)
        self.assertEqual(self.bot.auto(), (0, None))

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
