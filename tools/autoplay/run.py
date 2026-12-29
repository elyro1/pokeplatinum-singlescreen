#!/usr/bin/env python3
"""Run autoplay scenarios in all three configurations using existing isolated checkpoints."""
import argparse
from dataclasses import dataclass
from functools import partial
import json
from pathlib import Path
import shutil
import sys

import gym7_matrix as matrix
from first_gym import Controller as FirstGym, file_hash
from second_gym import Controller as SecondGym
from third_gym import Controller as ThirdGym
from fourth_gym import Controller as FourthGym
from fifth_gym import Controller as FifthGym
from sixth_gym import Controller as SixthGym
from interactions import Controller as Interactions
from seventh_gym import Controller as SeventhGym
from eighth_gym import Controller as EighthGym
from league import Controller as League, ELITE_FOUR

GYMS = dict(gym1=FirstGym, gym2=SecondGym, gym3=ThirdGym, gym4=FourthGym,
            gym5=FifthGym, gym6=SixthGym, gym7=SeventhGym, gym8=EighthGym)
ENDPOINTS = dict(GYMS, league=League)
STORY = League.checkpoints + [League.final_checkpoint]
TRIAL = Interactions.checkpoints[Interactions.checkpoints.index('relic-badge'):] + [Interactions.final_checkpoint]
MODULES = {cls.__module__: cls for cls in (*ENDPOINTS.values(), Interactions)}
REQUIRED = {
    'menus': ('menu:unchanged', 'battle:double', 'battle:medicine', 'safari:registration', 'safari:repeat',
              'trial:restored', 'evolution:cancel', 'evolution:complete'),
    'supplies': ('purchase:Pok Ball', 'purchase:Potion'),
    'wild': ('battle:switch-out', 'battle:switch-back', 'battle:wild-victory', 'battle:catch'),
    'pc': ('pc:deposit', 'pc:move', 'pc:withdraw'),
    'interactions': ('mall:purchase',),
}


@dataclass(frozen=True)
class Scenario:
    controller: type
    start: str | None
    stop: str

    @property
    def module(self):
        return self.controller.__module__

    @property
    def needs_interaction_save(self):
        return self.controller is Interactions and self.start != 'relic-badge'


def chapter(stop, interactions=False):
    route = TRIAL if interactions else STORY
    index = route.index(stop)
    controller = Interactions if interactions else next(cls for cls in ENDPOINTS.values()
                                                       if stop in cls.checkpoints or stop == cls.final_checkpoint)
    return Scenario(controller, route[index - 1] if index else None, stop)


SCENARIOS = {name: chapter(name) for name in STORY}
SCENARIOS.update({name: chapter(cls.final_checkpoint) for name, cls in GYMS.items()})
for name in TRIAL[1:]:
    key = 'interaction-' + name if name in STORY else name
    if name == 'interactions':
        key = 'mall'
    SCENARIOS[key] = chapter(name, True)
SCENARIOS['to-gym8'] = Scenario(EighthGym, 'icicle-badge', EighthGym.final_checkpoint)
SCENARIOS['distortion-world'] = Scenario(EighthGym, 'spear-pillar', 'giratina')
SCENARIOS['league'] = Scenario(League, 'beacon-badge', League.final_checkpoint)
SCENARIOS['victory-road'] = Scenario(League, 'route-223', 'victory-road-exit')
SCENARIOS['elite-four'] = Scenario(League, 'league-rival', ELITE_FOUR[-1])
SCENARIOS['interactions'] = Scenario(Interactions, 'relic-badge', 'interactions')


def read_json(path):
    return json.loads(path.read_text())


def history(build, source=None):
    if source:
        root = Path(source).resolve()
        if root.name == 'summary.json':
            root = root.parent
        return [(root, read_json(root / 'summary.json'))]
    paths = (build / 'autoplay-runs').glob('*/summary.json')
    runs = []
    for path in sorted(paths, key=lambda p: p.stat().st_mtime_ns, reverse=True):
        try:
            summary = read_json(path)
        except (OSError, ValueError):
            continue
        if isinstance(summary, dict) and isinstance(summary.get('cases'), dict):
            runs.append((path.parent, summary))
    return runs


def pair(path):
    return (path, path.with_suffix('.bin.run.ini'))


def hashes(path):
    return [file_hash(p) for p in pair(path)]


def check_pair(path, expected=None):
    save, rules = pair(path)
    if not save.is_file() or save.stat().st_size < 100000 or not rules.is_file() or not rules.stat().st_size:
        raise ValueError(f'missing or incomplete checkpoint and run file at {path}')
    if expected is not None and hashes(path) != expected:
        raise ValueError(f'checkpoint or run file changed at {path}')
    return path


def check_config(folder, report, case):
    config = folder / 'sim_config_prj.ini'
    if (report['without_bw2'] != (case == 'missing')
            or report['custom_configs']['sim_config_prj.ini']['sha256'] != file_hash(config)
            or config.read_text() != matrix.project_config(case)):
        raise ValueError(f'configuration mismatch in {folder}')


def checkpoint(dest, report, name):
    # Older matrix reports recorded the configuration hash but no save hashes.
    expected = report['checkpoint_hashes'][name] if 'checkpoint_hashes' in report else None
    return check_pair(dest / f'checkpoint-{name}.bin', expected)


def find_input(runs, case, scenario):
    if not scenario.start:
        return None
    name = f'checkpoint-{scenario.start}.bin'
    snapshot = None
    for root, summary in runs:
        for module, result in summary['cases'].get(case, {}).items():
            if module not in MODULES or result['status'] != 'passed':
                continue
            folder = root / case
            if (not snapshot and module == scenario.module and result.get('start_after') == scenario.start
                    and result.get('input_hashes')):
                snapshot = folder, result['input_hashes']
            if (MODULES[module] is Interactions) != scenario.needs_interaction_save:
                continue
            path = folder / module / name
            if not path.is_file():
                continue
            report = read_json(path.parent / 'report.json')
            check_config(folder, report, case)
            if report['status'] != 'passed':
                raise ValueError(f'inconsistent source report in {path.parent}')
            return checkpoint(path.parent, report, scenario.start)
    if snapshot:
        folder, expected = snapshot
        check_config(folder, read_json(folder / scenario.module / 'report.json'), case)
        return check_pair(folder / 'input' / scenario.module / name, expected)
    producer = 'interactions' if scenario.needs_interaction_save else 'story'
    if scenario.controller is League:
        producer = 'to-gym8' if scenario.start == 'beacon-badge' else 'league'
    elif scenario.controller is EighthGym and scenario.start != 'icicle-badge':
        producer = 'to-gym8'
    raise ValueError(f'{case} needs {name} and its run file. Choose --source DIR or run {producer} first')


def failed_scenario(folder, module, result, case, only):
    """Use the chapter that actually failed, including failures during the disposable menus trial."""
    cls = MODULES[module]
    route = TRIAL if cls is Interactions else STORY
    dest = folder / module
    report_path = dest / 'report.json'
    report = read_json(report_path) if report_path.exists() else {}
    if report:
        check_config(folder, report, case)
    elif 'stop_after' not in result:
        raise ValueError(f'no replay information in {dest}')
    stop = report.get('stop_after', result.get('stop_after', cls.final_checkpoint))
    start = report.get('start_after', result.get('start_after', 'relic-badge' if cls is Interactions else None))
    if stop not in route or (start and start not in route) or (cls is Interactions and not start):
        raise ValueError(f'unknown chapter in {dest}')
    active = report.get('active_chapter')
    if report.get('status') == 'failed' and not active:
        # Legacy matrix reports predate active_chapter. The last saved chapter normally completed.
        saved = [n for n in route[:route.index(stop) + 1] if (dest / f'checkpoint-{n}.bin').is_file()]
        if saved and saved[-1] == 'menus' and 'trial:restored' not in report.get('checks', {}):
            active = 'menus'
        elif saved:
            active = route[min(route.index(saved[-1]) + 1, route.index(stop))]
        else:
            active = route[route.index(start) + 1] if start else route[0]
    if active and report.get('status') == 'failed':
        scenario = chapter(active, cls is Interactions)
    else:
        # Matrix validation failures need the original scope to exercise the same checks.
        scenario = Scenario(cls, start, stop)
    if only and scenario != SCENARIOS[only]:
        return None
    if not scenario.start:
        return scenario, None
    name = f'checkpoint-{scenario.start}.bin'
    if scenario.start == start and result.get('input_hashes'):
        return scenario, check_pair(folder / 'input' / module / name, result['input_hashes'])
    if scenario.start == 'relic-badge' and cls is Interactions:
        dest = next((folder / story.__module__ for story in (League, EighthGym, SeventhGym)
                     if (folder / story.__module__ / name).is_file()), None)
        if dest is None:
            raise ValueError(f'missing story checkpoint {name} in {folder}')
        report = read_json(dest / 'report.json')
        check_config(folder, report, case)
    return scenario, checkpoint(dest, report, scenario.start)


def replay_plan(runs, args):
    for root, summary in runs:
        failed = [(case, module, result) for case in matrix.CASES if not args.case or case == args.case
                  for module, result in summary['cases'].get(case, {}).items()
                  if module in MODULES and result['status'] == 'failed']
        if not failed:
            continue
        plan = {}
        for case, module, result in failed:
            job = failed_scenario(root / case, module, result, case, args.only)
            if job:
                plan.setdefault(case, []).append(job)
        if not plan:
            continue
        if args.all_configs:
            scenarios = {s for jobs in plan.values() for s, _ in jobs}
            if len(scenarios) != 1:
                raise ValueError('multiple different failures, select one with --only NAME or omit --all-configs')
            scenario = scenarios.pop()
            sources = runs
            if args.failed not in (None, 'latest'):
                sources = runs + history(args.build.resolve())
            for case in matrix.CASES:
                if case not in plan:
                    plan[case] = [(scenario, find_input(sources, case, scenario))]
        print(f'Replaying failures from {root}')
        return plan, root
    raise ValueError('no failed autoplay scenarios found for the requested selection')


def validate(report, case, scenario):
    if (report['start_after'], report['stop_after'], report['active_chapter']) != (
            scenario.start, scenario.stop, scenario.stop):
        return 'did not run the requested chapters'
    if report['fresh_start'] != (scenario.start is None):
        return 'unexpected start mode'
    if scenario.stop not in report['checkpoint_hashes']:
        return 'missing final checkpoint or run file'
    full = scenario == SCENARIOS['interactions'] or (
        scenario.controller in (SeventhGym, EighthGym, League) and scenario.start is None
        and scenario.stop == scenario.controller.final_checkpoint)
    if (scenario.stop == EighthGym.final_checkpoint or scenario.controller is League) and report['last_state']['badges'] != 255:
        return 'expected all eight badges after reload'
    combat = scenario.stop.endswith('-badge') or scenario.stop in (
        'menus', 'wild', 'galactic-hq', 'spear-pillar', 'giratina', 'league-rival', *ELITE_FOUR, 'cynthia')
    return matrix.validate(report, case, scenario.controller is not Interactions, focused=not full,
                           badges=255 if scenario.controller in (EighthGym, League) else 127,
                           champion=scenario.stop == League.final_checkpoint, combat=combat,
                           required=REQUIRED.get(scenario.stop, ()))


def run_case(build, output, case, binary, *, plan, replay_of):
    folder = output / case
    folder.mkdir()
    config = folder / 'sim_config_prj.ini'
    config.write_text(matrix.project_config(case))
    results = {}
    for scenario, source in plan[case]:
        module = scenario.module
        dest = folder / module
        command = [sys.executable, str(matrix.HERE / f'{module}.py'), '--build', str(build),
                   '--project-config', str(config), '--output', str(dest), '--stop-after', scenario.stop]
        if case == 'missing':
            command.append('--without-bw2')
        metadata = dict(start_after=scenario.start, stop_after=scenario.stop)
        if replay_of:
            metadata['replay_of'] = str(replay_of)
        try:
            if source:
                snapshot = folder / 'input' / module / source.name
                snapshot.parent.mkdir(parents=True)
                for src, dst in zip(pair(source), pair(snapshot)):
                    shutil.copy2(src, dst)
                metadata.update(source=str(source), input_hashes=hashes(snapshot))
                command.extend(['--checkpoint', str(snapshot), '--start-after', scenario.start])
            result = matrix.run_suite(command, dest, case, binary, partial(validate, case=case, scenario=scenario))
        except (OSError, ValueError, KeyError, TypeError) as error:
            result = dict(status='failed', reason=f'runner or report error: {error}')
        results[module] = dict(result, **metadata)
        print(f"{case} {scenario.stop} {result['status']} — {result['reason']}", flush=True)
    return results


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('scenario', help='list, matrix, story, replay, interactions, gym1..gym8, league or a chapter')
    matrix.add_options(parser)
    parser.add_argument('--until', choices=ENDPOINTS, help='fresh story endpoint (default gym7)')
    parser.add_argument('--source', type=Path, help='take checkpoints from this matrix directory')
    parser.add_argument('--failed', help='replay a failed matrix directory or latest (default)')
    parser.add_argument('--only', help='select a single failed scenario to replay, e.g. wild')
    parser.add_argument('--dry-run', action='store_true', help='check and print inputs without starting the game')
    args = parser.parse_args(argv)
    cases = (args.case,) if args.case else matrix.CASES
    if args.until and args.scenario not in ('story', 'matrix'):
        parser.error('--until is for story or matrix')
    if args.scenario == 'matrix' and args.until not in (None, 'gym7', 'gym8', 'league'):
        parser.error('matrix supports --until gym7, gym8 or league')
    if (args.failed or args.only) and args.scenario != 'replay':
        parser.error('--failed and --only are for replay')
    if args.only and args.only not in SCENARIOS:
        parser.error('unknown --only scenario. Use list to see available scenarios')
    if args.source and args.scenario in ('story', 'matrix', 'replay', 'list', 'starter'):
        parser.error('--source is for checkpoint scenarios. Use replay --failed DIR for failures')
    if args.scenario == 'list':
        print('matrix: fresh Gym 7, Gym 8 or League + interactions\nstory: fresh through --until gymN or league\nreplay: failed chapters')
        print(f"{'Scenario':28} {'After':20} Through")
        for key, scenario in SCENARIOS.items():
            print(f"{key:28} {scenario.start or 'new game':20} {scenario.stop}")
        return 0
    if args.scenario == 'matrix':
        endpoint = args.until or 'gym7'
        if args.dry_run:
            print(f'Fresh {endpoint} + interactions for ' + ', '.join(cases))
            return 0
        worker = partial(matrix.run_case, story=ENDPOINTS[endpoint].__module__)
        return matrix.execute(parser, args, cases, worker, endpoint)
    replay_of = None
    try:
        if args.scenario == 'replay':
            source = None if args.failed in (None, 'latest') else args.failed
            plan, replay_of = replay_plan(history(args.build.resolve(), source), args)
        else:
            if args.scenario == 'story':
                cls = ENDPOINTS[args.until or 'gym7']
                scenario = Scenario(cls, None, cls.final_checkpoint)
            elif args.scenario in SCENARIOS:
                scenario = SCENARIOS[args.scenario]
            else:
                parser.error('unknown scenario. Use list to see available scenarios')
            runs = history(args.build.resolve(), args.source) if scenario.start else []
            plan = {case: [(scenario, find_input(runs, case, scenario))] for case in cases}
    except (OSError, ValueError, KeyError, TypeError, IndexError) as error:
        parser.error(str(error))
    for case, jobs in plan.items():
        for scenario, path in jobs:
            print(f"{case} through {scenario.stop} from {path or 'new game'}")
    if args.dry_run:
        return 0
    worker = partial(run_case, plan=plan, replay_of=replay_of)
    return matrix.execute(parser, args, tuple(plan), worker, args.scenario)


if __name__ == '__main__':
    raise SystemExit(main())
