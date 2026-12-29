"""Checks for cave moves, League victories and the automatic championship save."""
import unittest

from first_gym import BOULDER, DOWN, StoryFailure
from league import Controller, ELITE_FOUR


class LeagueTests(unittest.TestCase):
    def setUp(self):
        self.bot = Controller.__new__(Controller)
        self.bot.s = dict(battles=0)
        self.flags = set()
        self.bot.flag = self.flags.__contains__

    def test_boulder_must_move_one_tile_in_the_requested_direction(self):
        rock = [16, 17, 28, BOULDER, 2]
        self.bot.s['field'] = dict(objects=[rock])
        self.bot.walk = lambda *args: ()
        self.bot.clear_obstacle = lambda *args: ()
        with self.assertRaisesRegex(StoryFailure, 'did not move'):
            list(self.bot.obstacle(17, 28, DOWN))

    def test_member_requires_both_battle_and_victory_flag(self):
        self.bot.buy_restores = lambda: ()
        self.bot.lift = lambda room: ()
        self.bot.talk = lambda *args: ()
        self.bot.save = lambda name: (name,)
        with self.assertRaisesRegex(StoryFailure, 'no confirmed victory'):
            list(self.bot.elite_member('aaron'))
        self.flags.add('FLAG_DEFEATED_AARON')
        with self.assertRaisesRegex(StoryFailure, 'already defeated'):
            list(self.bot.elite_member('aaron'))

    def test_skip_medicine_at_full_hp(self):
        self.bot.s['mons'] = [[151, 100, 341, 341]]
        self.assertEqual(list(self.bot.restore_lead()), [])

    def test_league_battle_heals_low_hp_or_status_only_when_allowed(self):
        self.bot.active_chapter = 'lucian'
        self.bot.items = {'ITEM_FULL_RESTORE': 23}
        battle = dict(type=1, menu=3, active_species=151, attacker=[100, 140], active_status=0, full_restores=3)
        self.bot.s.update(frame=8, battle=battle, mons=[[151, 100, 341, 341]],
                          inventory=[[23, 3]], battle_items_prohibited=0)
        self.assertEqual(self.bot.auto(), (0, (208, 160)))
        battle['attacker'][1] = 290
        self.assertEqual(self.bot.auto(), (0, (160, 160)))
        battle['active_status'] = 64
        self.assertEqual(self.bot.auto(), (0, (208, 160)))
        self.bot.s['battle_items_prohibited'] = 1
        self.assertEqual(self.bot.auto(), (0, (160, 160)))
        self.bot.s['battle_items_prohibited'] = 0
        battle['full_restores'] = 0
        self.assertEqual(self.bot.auto(), (0, (160, 160)))

    def test_healing_requires_consuming_one_restore(self):
        self.bot.s['mons'] = [[151, 100, 96, 341]]
        self.bot.count = lambda item: 2
        self.bot.bag_action = lambda *args: ()
        self.bot.expect_ui = lambda *args, **kwargs: ()
        self.bot.return_to_field = lambda label: ()
        self.bot.start_at = 'lucian'
        self.bot.s['frame'] = 0
        route = self.bot.restore_lead()
        next(route)
        with self.assertRaisesRegex(StoryFailure, 'consume one Full Restore'):
            route.send(dict(frame=1, mons=[[151, 100, 341, 341]]))

    def test_champion_requires_all_four_victories(self):
        self.flags.update('FLAG_DEFEATED_' + name.upper() for name in ELITE_FOUR[:-1])
        with self.assertRaisesRegex(StoryFailure, 'missing Elite Four'):
            list(self.bot.champion())

    def test_champion_checkpoint_waits_for_credits(self):
        self.flags.update('FLAG_DEFEATED_' + name.upper() for name in ELITE_FOUR)
        self.bot.checkpoint = 'lucian'
        self.bot.start_at = 'lucian'
        self.bot.s.update(frame=0, app_name='FieldMap_Main')
        self.bot.lift = lambda room: ()
        route = self.bot.champion()
        next(route)
        self.flags.add('FLAG_DEFEATED_CYNTHIA')
        for frame, app in enumerate(['FieldMap_Main', 'HallOfFameManager_Main', 'ExecuteFieldProcesses'], 1):
            route.send(dict(frame=frame, battles=1, app_name=app))
            self.assertEqual(self.bot.checkpoint, 'lucian')
        route.send(dict(frame=4, battles=1, app_name='EndCreditsApp_Main'))
        self.assertEqual(self.bot.checkpoint, 'cynthia')


if __name__ == '__main__':
    unittest.main()
