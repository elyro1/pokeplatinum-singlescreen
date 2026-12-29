"""Checkpoint selection, focused validation and failure replay without a game install."""
import contextlib
import io
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

import run
from first_gym import StoryFailure


class RunnerTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.build = Path(temp.name).resolve()
        runtime = self.build / 'pokeplatinum'
        (runtime / 'bw2/a').mkdir(parents=True)
        (runtime / 'header.bin').touch()
        (self.build / 'main').write_text('new executable')
        self.root = self.build / 'autoplay-runs' / 'baseline'
        self.out = self.build / 'attempt'
        self.cases = {}
        for case in run.matrix.CASES:
            self.cases[case] = {}
            self.seed(case, 'seventh_gym', ['relic-badge', 'veilstone', 'snowpoint'])
            self.seed(case, 'interactions', ['menus', 'supplies', 'wild', 'veilstone'])
        self.summary()
        self.commands = []

    def summary(self):
        (self.root / 'summary.json').write_text(json.dumps(dict(cases=self.cases)))

    def seed(self, case, module, names, status='passed', **fields):
        dest = self.root / case / module
        dest.mkdir(parents=True, exist_ok=True)
        config = dest.parent / 'sim_config_prj.ini'
        config.write_text(run.matrix.project_config(case))
        for name in names:
            save, rules = run.pair(dest / f'checkpoint-{name}.bin')
            save.write_bytes(case.encode().ljust(100000))
            rules.write_text(f'{case}-{module}-{name}')
        report = dict(status=status, without_bw2=case == 'missing',
                      custom_configs={config.name: dict(sha256=run.file_hash(config))}, **fields)
        (dest / 'report.json').write_text(json.dumps(report))
        self.cases[case][module] = dict(status=status)

    def invoke(self, *args, status='passed'):
        def launch(command, dest, case, binary, check):
            self.commands.append(command)
            self.assertEqual('--without-bw2' in command, case == 'missing')
            self.assertEqual((dest.parent / 'sim_config_prj.ini').read_text(), run.matrix.project_config(case))
            return dict(status=status, reason='test')

        with patch.object(run.matrix, 'symbols'), patch.object(run.matrix, 'run_suite', side_effect=launch), \
                contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return run.main([*args, '--jobs', '1', '--build', str(self.build), '--output', str(self.out)])

    def test_scenario_names_follow_real_controller_routes(self):
        for controller in run.MODULES.values():
            bot = controller.__new__(controller)
            self.assertEqual([name for name, _ in bot.chapters()], controller.checkpoints + [controller.final_checkpoint])
        self.assertEqual({s.stop for s in run.SCENARIOS.values()}, set(run.STORY + run.TRIAL))
        self.assertEqual(run.SCENARIOS['gym7'].start, 'snowpoint')

    def test_gym8_uses_each_legacy_icicle_save(self):
        for case in run.matrix.CASES:
            self.seed(case, 'seventh_gym', ['icicle-badge'])
        self.assertEqual(self.invoke('to-gym8'), 0)
        self.assertEqual(len(self.commands), 3)
        for case, command in zip(run.matrix.CASES, self.commands):
            self.assertEqual(Path(command[1]).stem, 'eighth_gym')
            self.assertEqual(command[command.index('--stop-after') + 1], 'beacon-badge')
            save = Path(command[command.index('--checkpoint') + 1])
            self.assertEqual(run.pair(save)[1].read_text(), f'{case}-seventh_gym-icicle-badge')

    def test_league_uses_matching_beacon_badge_saves(self):
        for case in run.matrix.CASES:
            self.seed(case, 'eighth_gym', ['beacon-badge'])
        self.summary()
        self.assertEqual(self.invoke('league'), 0)
        self.assertEqual(len(self.commands), 3)
        for case, command in zip(run.matrix.CASES, self.commands):
            self.assertEqual(Path(command[1]).stem, 'league')
            self.assertEqual(command[command.index('--stop-after') + 1], 'cynthia')
            save = Path(command[command.index('--checkpoint') + 1])
            self.assertEqual(run.pair(save)[1].read_text(), f'{case}-eighth_gym-beacon-badge')

    def test_league_sections_and_replay_use_latest_preceding_save(self):
        self.assertEqual(run.SCENARIOS['victory-road'], run.Scenario(run.League, 'route-223', 'victory-road-exit'))
        self.assertEqual(run.SCENARIOS['elite-four'], run.Scenario(run.League, 'league-rival', 'lucian'))
        self.assertEqual(run.SCENARIOS['cynthia'].start, 'lucian')
        self.seed('enabled', 'league', ['aaron', 'bertha'], status='failed',
                  start_after='beacon-badge', active_chapter='flint', stop_after='cynthia')
        self.summary()
        self.assertEqual(self.invoke('replay'), 0)
        command, = self.commands
        self.assertEqual(command[command.index('--start-after') + 1], 'bertha')
        self.assertEqual(command[command.index('--stop-after') + 1], 'flint')

    def test_champion_requires_a_reloaded_hall_of_fame_record(self):
        report = dict(start_after='lucian', active_chapter='cynthia', stop_after='cynthia',
                      fresh_start=False, without_bw2=False, wild_maps=[], renderer_frames={'BW2': 1, 'Platinum': 0},
                      checkpoint_hashes={'cynthia': []}, last_state=dict(badges=255))
        self.assertIn('Hall of Fame', run.validate(report, 'enabled', run.SCENARIOS['cynthia']))
        report['last_state']['league_victories'] = 1
        self.assertIsNone(run.validate(report, 'enabled', run.SCENARIOS['cynthia']))
        report['renderer_frames']['BW2'] = 0
        self.assertIn('BW2', run.validate(report, 'enabled', run.SCENARIOS['cynthia']))

    def test_distortion_world_starts_after_spear_pillar(self):
        self.seed('enabled', 'eighth_gym', ['spear-pillar'])
        self.summary()
        self.assertEqual(self.invoke('distortion-world', '--case', 'enabled'), 0)
        command, = self.commands
        self.assertEqual(command[command.index('--start-after') + 1], 'spear-pillar')
        self.assertEqual(command[command.index('--stop-after') + 1], 'giratina')
        self.assertEqual(run.SCENARIOS['gym8'].start, 'lighthouse')

    def test_failed_boulder_chapter_replays_only_that_puzzle(self):
        self.seed('missing', 'eighth_gym', ['dw-azelf-boulder'], status='failed',
                  start_after='icicle-badge', active_chapter='dw-boulders', stop_after='beacon-badge')
        self.summary()
        self.assertEqual(self.invoke('replay'), 0)
        command, = self.commands
        self.assertEqual(command[command.index('--start-after') + 1], 'dw-azelf-boulder')
        self.assertEqual(command[command.index('--stop-after') + 1], 'dw-boulders')

    def test_each_config_snapshots_its_own_pair_and_stops_at_target(self):
        self.assertEqual(self.invoke('pc'), 0)
        self.assertEqual(len(self.commands), 3)
        for case, command in zip(run.matrix.CASES, self.commands):
            snapshot = Path(command[command.index('--checkpoint') + 1])
            self.assertTrue(snapshot.is_relative_to(self.out / case))
            self.assertEqual(command[command.index('--start-after') + 1], 'wild')
            self.assertEqual(command[command.index('--stop-after') + 1], 'pc')
            original = self.root / case / 'interactions/checkpoint-wild.bin'
            self.assertEqual(run.hashes(original), run.hashes(snapshot))
            self.assertEqual(run.pair(snapshot)[1].read_text(), f'{case}-interactions-wild')

    def test_duplicate_checkpoint_names_stay_on_the_right_branch(self):
        runs = run.history(self.build)
        for key, module in [('gym4', 'seventh_gym'), ('mall', 'interactions'), ('menus', 'seventh_gym')]:
            path = run.find_input(runs, 'disabled', run.SCENARIOS[key])
            self.assertEqual(path.parent, self.root / 'disabled' / module)

    def test_missing_sidecar_does_not_launch_other_cases_or_fall_back_to_new_game(self):
        (self.root / 'enabled/interactions/checkpoint-supplies.bin.run.ini').unlink()
        with self.assertRaises(SystemExit):
            self.invoke('wild')
        self.assertFalse(self.commands)
        self.assertFalse(self.out.exists())

    def test_rejects_modified_pair_or_configuration(self):
        save = self.root / 'missing/interactions/checkpoint-wild.bin'
        self.seed('missing', 'interactions', [], checkpoint_hashes={'wild': run.hashes(save)})
        run.pair(save)[1].write_text('changed')
        with self.assertRaises(SystemExit):
            self.invoke('pc', '--case', 'missing')
        (self.root / 'disabled/sim_config_prj.ini').write_text('different')
        with self.assertRaises(SystemExit):
            self.invoke('pc', '--case', 'disabled')
        self.assertFalse(self.commands)

    def test_replay_uses_snapshot_even_when_source_is_gone(self):
        self.assertEqual(self.invoke('pc', '--case', 'enabled', status='failed'), 1)
        original = self.out
        previous = (original / 'summary.json').read_bytes()
        (self.root / 'enabled/interactions/checkpoint-wild.bin').unlink()
        self.out = self.build / 'retry'
        self.assertEqual(self.invoke('replay', '--failed', str(original)), 0)
        self.assertEqual(len(self.commands), 2)
        self.assertEqual((original / 'summary.json').read_bytes(), previous)
        result = json.loads((self.out / 'summary.json').read_text())['cases']['enabled']['interactions']
        self.assertTrue(Path(result['source']).is_relative_to(original))
        self.assertEqual(result['stop_after'], 'pc')
        self.assertEqual(result['replay_of'], str(original))

    def test_pinned_rerun_can_reuse_a_passed_runs_input(self):
        self.assertEqual(self.invoke('pc', '--case', 'enabled'), 0)
        original = self.out
        report = self.root / 'enabled/interactions/report.json'
        dest = original / 'enabled/interactions'
        dest.mkdir()
        (dest / 'report.json').write_bytes(report.read_bytes())
        self.out = self.build / 'retry'
        self.assertEqual(self.invoke('pc', '--case', 'enabled', '--source', str(original)), 0)
        result = json.loads((self.out / 'summary.json').read_text())['cases']['enabled']['interactions']
        self.assertTrue(Path(result['source']).is_relative_to(original / 'enabled/input'))

    def test_pinned_failure_uses_other_cases_from_history(self):
        self.assertEqual(self.invoke('wild', '--case', 'missing', status='failed'), 1)
        original = self.out
        self.out = self.build / 'retry'
        self.assertEqual(self.invoke('replay', '--failed', str(original), '--all-configs'), 0)
        self.assertEqual(len(self.commands), 4)

    def test_replays_legacy_failure_and_expands_to_other_cases(self):
        self.seed('disabled', 'interactions', [], status='failed')
        (self.root / 'disabled/interactions/checkpoint-wild.bin').unlink()
        (self.root / 'disabled/interactions/checkpoint-veilstone.bin').unlink()
        self.summary()
        self.assertEqual(self.invoke('replay', '--failed', 'latest', '--all-configs'), 0)
        self.assertEqual(len(self.commands), 3)
        for command in self.commands:
            self.assertEqual(command[command.index('--stop-after') + 1], 'wild')
            self.assertEqual(command[command.index('--start-after') + 1], 'supplies')

    def test_failure_after_menu_save_still_reruns_disposable_trial(self):
        self.seed('missing', 'interactions', [], status='failed', active_chapter='menus', start_after='relic-badge')
        self.summary()
        self.assertEqual(self.invoke('replay'), 0)
        self.assertEqual(len(self.commands), 1)
        command, = self.commands
        self.assertEqual(command[command.index('--stop-after') + 1], 'menus')
        self.assertEqual(command[command.index('--start-after') + 1], 'relic-badge')

    def test_select_one_of_two_failures_across_all_configs(self):
        shutil.copytree(self.root, self.root.with_name('earlier'))
        self.seed('missing', 'interactions', [], status='failed', active_chapter='menus')
        self.seed('disabled', 'interactions', [], status='failed', active_chapter='wild')
        self.summary()
        with self.assertRaises(SystemExit):
            self.invoke('replay', '--all-configs')
        # Other configurations can use their most recent passing interaction saves.
        self.assertEqual(self.invoke('replay', '--only', 'wild', '--all-configs'), 0)
        self.assertEqual(len(self.commands), 3)
        for command in self.commands:
            self.assertEqual(command[command.index('--stop-after') + 1], 'wild')

    def test_no_failures_and_invalid_routes_are_errors(self):
        for options in (['replay'], ['unknown'], ['pc', '--until', 'gym1'], ['wild', '--source', str(self.build)]):
            with self.subTest(options=options), self.assertRaises(SystemExit):
                self.invoke(*options)
        self.assertFalse(self.commands)

    def test_dry_run_and_explicit_fresh_story(self):
        self.assertEqual(self.invoke('gym7', '--dry-run'), 0)
        self.assertFalse(self.out.exists())
        self.assertEqual(self.invoke('story', '--until', 'gym3', '--case', 'disabled'), 0)
        command, = self.commands
        self.assertNotIn('--checkpoint', command)
        self.assertIn('relic-badge', command)

    def test_focused_checks_allow_no_battles_but_require_real_coverage(self):
        scenario = run.SCENARIOS['pc']
        report = dict(start_after='wild', active_chapter='pc', stop_after='pc', fresh_start=False,
                      without_bw2=False, wild_maps=[], renderer_frames={'BW2': 0, 'Platinum': 0},
                      checkpoint_hashes={'pc': []}, checks={k: {} for k in (*run.REQUIRED['pc'], 'save:reload')})
        self.assertIsNone(run.validate(report, 'enabled', scenario))
        report['renderer_frames']['Platinum'] = 1
        self.assertIn('BW2', run.validate(report, 'enabled', scenario))
        report['renderer_frames']['Platinum'] = 0
        del report['checks']['pc:deposit']
        self.assertIn('pc:deposit', run.validate(report, 'enabled', scenario))
        report['active_chapter'] = 'wild'
        self.assertIn('chapters', run.validate(report, 'enabled', scenario))

    def test_beacon_badge_requires_all_eight_after_reload(self):
        report = dict(start_after='lighthouse', active_chapter='beacon-badge', stop_after='beacon-badge',
                      fresh_start=False, without_bw2=False, wild_maps=[], renderer_frames={'BW2': 1, 'Platinum': 0},
                      checkpoint_hashes={'beacon-badge': []}, last_state=dict(badges=255))
        self.assertIsNone(run.validate(report, 'enabled', run.SCENARIOS['gym8']))
        report['last_state']['badges'] = 127
        self.assertIn('eight badges', run.validate(report, 'enabled', run.SCENARIOS['gym8']))

    def test_giratina_requires_combat_even_when_starting_at_b7f(self):
        report = dict(start_after='dw-b7f', active_chapter='giratina', stop_after='giratina',
                      fresh_start=False, without_bw2=False, wild_maps=[], renderer_frames={'BW2': 0, 'Platinum': 0},
                      checkpoint_hashes={'giratina': []})
        self.assertIn('BW2', run.validate(report, 'enabled', run.SCENARIOS['giratina']))

    def test_controller_stops_at_requested_save_and_checks_reload(self):
        bot = run.Interactions.__new__(run.Interactions)
        bot.start_at, bot.stop_after = 'supplies', 'wild'
        bot.observe = lambda state: setattr(bot, 's', state)
        bot.has_fixture = lambda: True
        bot.wait = lambda *args: ()
        bot.saved_state = lambda: bot.s['value']
        bot.checks = {}

        def wild():
            bot.checkpoint = 'wild'
            yield from ()

        bot.chapters = lambda: [('supplies', self.fail), ('wild', wild), ('pc', self.fail)]
        task = bot.scenario()
        next(task)
        self.assertEqual(task.send(dict(value=1)), ('reload',))
        with self.assertRaisesRegex(StoryFailure, 'changed saved state'):
            task.send(dict(value=2))


if __name__ == '__main__':
    unittest.main()
