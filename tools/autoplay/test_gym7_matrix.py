"""Exercise the matrix driver without a runtime or player saves."""
import configparser
import contextlib
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import gym7_matrix as matrix
import run


class MatrixTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.build = Path(temp.name).resolve()
        self.runtime = self.build / 'pokeplatinum'
        (self.runtime / 'bw2/a').mkdir(parents=True)
        (self.runtime / 'header.bin').touch()
        (self.build / 'main').write_text('test')
        self.out = self.build / 'results'
        self.calls = []
        self.story = "seventh_gym"

    def runner(self, command, **kwargs):
        def arg(option):
            return command[command.index(option) + 1]

        dest = Path(arg('--output'))
        case = dest.parent.name
        self.calls.append((case, dest.name))
        dest.mkdir()
        (dest / 'game.log').touch()
        self.assertEqual(Path(arg('--project-config')), dest.parent / 'sim_config_prj.ini')
        self.assertEqual('--without-bw2' in command, case == 'missing')
        report = dict(status='passed', reason='ok', binary_sha256=matrix.file_hash(self.build / 'main'),
                      without_bw2=case == 'missing', battles=1, wild_maps=[1] if case == 'enabled' else [],
                      renderer_frames={'BW2': int(case == 'enabled'), 'Platinum': int(case != 'enabled')})
        if dest.name == self.story:
            self.assertNotIn('--checkpoint', command)
            report.update(fresh_start=True, last_state=dict(badges=127 if self.story == 'seventh_gym' else 255))
            if self.story == 'league':
                report['last_state']['league_victories'] = 1
            (dest / 'checkpoint-relic-badge.bin').touch()
            (dest / 'checkpoint-relic-badge.bin.run.ini').touch()
        else:
            self.assertEqual(arg('--start-after'), 'relic-badge')
            self.assertEqual(Path(arg('--checkpoint')), dest.parent / self.story / 'checkpoint-relic-badge.bin')
            report['checks'] = {name: {} for name in (
                'battle:medicine', 'safari:registration', 'safari:repeat', 'trial:restored', 'battle:switch-out',
                'battle:switch-back', 'battle:wild-victory', 'battle:catch', 'save:reload')}
            report['checks']['battle:double'] = dict(assets=case != 'missing', requested=case != 'disabled')
        (dest / 'report.json').write_text(json.dumps(report))
        return subprocess.CompletedProcess(command, 0)

    def invoke(self, *args, runner=None):
        with patch.object(matrix, 'symbols'), patch.object(subprocess, 'run', side_effect=runner or self.runner), \
                contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return matrix.main(['--build', str(self.build), '--output', str(self.out), '--jobs', '1', *args])

    def test_matrix_runs_each_fresh_story_and_matching_interactions(self):
        self.assertEqual(self.invoke(), 0)
        self.assertEqual(self.calls, [(case, suite) for case in matrix.CASES for suite in ('seventh_gym', 'interactions')])
        self.assertEqual(json.loads((self.out / 'summary.json').read_text())['status'], 'passed')
        for case in matrix.CASES:
            config = configparser.ConfigParser()
            config.read(self.out / case / 'sim_config_prj.ini')
            for key in ('BW2BattleVisuals', 'BWMonSprites', 'PokemonFollower', 'OverworldEncounters', 'PokemonMounts'):
                self.assertEqual(config.getboolean('General', key), case != 'disabled')
            self.assertEqual(config.getboolean('Graphics', 'HDBattleArenas'), case != 'disabled')

    def check_story_branch(self, endpoint, story):
        self.story = story
        with patch.object(matrix, 'symbols'), patch.object(subprocess, 'run', side_effect=self.runner), \
                contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(run.main(['matrix', '--until', endpoint, '--build', str(self.build),
                                       '--output', str(self.out), '--jobs', '1']), 0)
        self.assertEqual(self.calls, [(case, suite) for case in matrix.CASES for suite in (self.story, 'interactions')])

    def test_full_league_matrix_branches_from_the_right_story(self):
        self.check_story_branch('league', 'league')

    def test_full_gym8_matrix_branches_from_the_right_story(self):
        self.check_story_branch('gym8', 'eighth_gym')
        report = json.loads((self.out / 'disabled/eighth_gym/report.json').read_text())
        report['last_state']['badges'] = 127
        self.assertIsNotNone(matrix.validate(report, 'disabled', True, badges=255))

    def test_missing_report_blocks_only_its_own_interactions(self):
        def fail_first(command, **kwargs):
            if 'missing' in Path(command[-1]).parts:
                return subprocess.CompletedProcess(command, 1)
            return self.runner(command, **kwargs)
        self.assertEqual(self.invoke(runner=fail_first), 1)
        cases = json.loads((self.out / 'summary.json').read_text())['cases']
        self.assertEqual(cases['missing']['seventh_gym']['status'], 'failed')
        self.assertEqual(cases['missing']['interactions']['status'], 'blocked')
        self.assertEqual(cases['enabled']['interactions']['status'], 'passed')

    def test_rejects_mixed_renderers_and_skipped_checks(self):
        self.assertEqual(self.invoke('--case', 'disabled'), 0)
        report = json.loads((self.out / 'disabled/interactions/report.json').read_text())
        report['renderer_frames']['BW2'] = 1
        self.assertIn('Platinum', matrix.validate(report, 'disabled', False))
        report['renderer_frames']['BW2'] = 0
        report['checks']['battle:medicine']['status'] = 'skipped'
        self.assertIn('medicine', matrix.validate(report, 'disabled', False))

    def test_runtime_and_preexisting_outputs_are_off_limits(self):
        for path in (self.runtime / 'results', self.build):
            self.out = path
            with self.assertRaises(SystemExit):
                self.invoke()
        self.assertFalse(self.calls)


if __name__ == '__main__':
    unittest.main()
