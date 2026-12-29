#!/usr/bin/env python3
"""Run fresh Gym 7 stories and branch each interaction suite from its own Relic Badge save."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
import json
from pathlib import Path
import shlex
import subprocess
import sys

from first_gym import ROOT, StoryFailure, file_hash, symbols

CASES = ('missing', 'disabled', 'enabled')
HERE = Path(__file__).resolve().parent


def project_config(case):
    # Request every BW2 feature even when the optional directory is omitted.
    on = 'false' if case == 'disabled' else 'true'
    return f"""[General]
60Fps=true
BattlePacing=Smooth
BW2BattleVisuals={on}
BWMonSprites={on}
OverworldEncounters={on}
LivingWorld={on}
WildPokemonChase={on}
PokemonFollower={on}
PokemonMounts={on}
FastWildBattleIntro={on}
TownNights=false
TownRoutines=false
Travellers=false
MovingWeather=false
EnableAsserts=true
BreakDebuggerOnAssert=false

[Graphics]
HDBattleArenas={on}
ArenaReflections={on}
BattleSpriteLighting={on}

[Developer]
Autosave=false
"""


def validate(report, case, story, *, badges=127, champion=False, focused=False, combat=False, required=()):
    if report['without_bw2'] != (case == 'missing'):
        return 'unexpected asset mode'
    frames = report['renderer_frames']
    expected = 'BW2' if case == 'enabled' else 'Platinum'
    if frames[expected] != sum(frames.values()) or ((not focused or combat) and not frames[expected]):
        return f'expected only {expected} in combat menus, got {frames}'
    if (case != 'enabled' or not focused) and bool(report['wild_maps']) != (case == 'enabled'):
        return 'unexpected visible wild encounter mode'
    if story:
        if champion and (report['last_state']['badges'] != 255 or not report['last_state'].get('league_victories')):
            return 'expected all eight badges and a Hall of Fame entry after reload'
        if not focused and (not report['fresh_start'] or report['last_state']['badges'] != badges):
            return f'expected all {badges.bit_count()} badges after a fresh start and reload'
    else:
        checks = report['checks']
        if not focused:
            required = ('battle:double', 'battle:medicine', 'safari:registration', 'safari:repeat',
                        'trial:restored', 'battle:switch-out', 'battle:switch-back', 'battle:wild-victory',
                        'battle:catch')
        for key in (*required, 'save:reload'):
            if key not in checks or checks[key].get('status') == 'skipped':
                return f'missing interaction coverage for {key}'
        if 'battle:double' in checks:
            double = checks['battle:double']
            if double['assets'] != (case != 'missing') or double['requested'] != (case != 'disabled'):
                return 'unexpected BW2 availability or setting in double battle'
    return None


def run_suite(command, dest, case, binary, check=None):
    log = dest.with_suffix('.log')
    print(f'{case} {dest.name} started, see {log}', flush=True)
    with log.open('w') as stream:
        rc = subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT).returncode
    path = dest / 'report.json'
    if not path.is_file():
        return dict(status='failed', reason=f'no report (exit {rc}), see {log}')
    report = json.loads(path.read_text())
    if report['status'] != 'passed':
        reason = report['reason']
    elif rc:
        reason = f'runner exited with status {rc}'
    elif report['binary_sha256'] != binary:
        reason = 'executable changed during the matrix'
    elif '[config]' in (dest / 'game.log').read_text(errors='replace'):
        reason = 'configuration warning in game.log'
    else:
        reason = check(report) if check else validate(
            report, case, dest.name != 'interactions', badges=255 if dest.name in ('eighth_gym', 'league') else 127,
            champion=dest.name == 'league')
    return dict(status='failed' if reason else 'passed', reason=reason or report['reason'],
                report=str(path.relative_to(dest.parent.parent)), battles=report['battles'],
                renderer_frames=report['renderer_frames'], checks=len(report.get('checks', {})))


def run_case(build, output, case, binary, *, story='seventh_gym'):
    folder = output / case
    folder.mkdir()
    config = folder / 'sim_config_prj.ini'
    config.write_text(project_config(case))
    args = ['--build', str(build), '--project-config', str(config)]
    if case == 'missing':
        args.append('--without-bw2')
    results = {}
    checkpoint = folder / story / 'checkpoint-relic-badge.bin'
    for suite in (story, 'interactions'):
        dest = folder / suite
        command = [sys.executable, str(HERE / f'{suite}.py'), *args, '--output', str(dest)]
        if suite == 'interactions':
            if not checkpoint.is_file() or not checkpoint.with_suffix('.bin.run.ini').is_file():
                results[suite] = dict(status='blocked', reason='missing Relic Badge save or run file')
                break
            command.extend(['--checkpoint', str(checkpoint), '--start-after', 'relic-badge'])
        try:
            results[suite] = run_suite(command, dest, case, binary)
        except (OSError, ValueError, KeyError, TypeError) as error:
            results[suite] = dict(status='failed', reason=f'runner or report error: {error}')
        print(f"{case} {suite} {results[suite]['status']} — {results[suite]['reason']}", flush=True)
    return results


def add_options(parser):
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--output', type=Path, help='new directory (default: timestamped under <build>/autoplay-runs)')
    cases = parser.add_mutually_exclusive_group()
    cases.add_argument('--case', choices=CASES, help='run only this configuration')
    cases.add_argument('--all-configs', action='store_true', help='run all three configurations')
    parser.add_argument('--jobs', type=int, choices=(1, 2, 3), default=3, help='concurrent configurations (default: 3)')


def execute(parser, args, cases, worker, prefix):
    build = args.build.resolve()
    runtime = build / 'pokeplatinum'
    output = (args.output or build / 'autoplay-runs' / datetime.now().strftime(prefix + '-%Y%m%d-%H%M%S-%f')).resolve()
    if output.is_relative_to(runtime.resolve()):
        parser.error('choose an output directory outside the installed runtime')
    if not (runtime / 'header.bin').is_file():
        parser.error(f'extract Platinum assets in {runtime} first')
    if cases != ('missing',) and not (runtime / 'bw2' / 'a').is_dir():
        parser.error('extract BW2 assets first, or use --case missing')
    try:
        symbols(build / 'main')
        binary = file_hash(build / 'main')
        output.mkdir(parents=True)
    except (OSError, StoryFailure, subprocess.CalledProcessError) as error:
        parser.error(str(error))
    print(f'Evidence directory: {output}', flush=True)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = {case: pool.submit(worker, build, output, case, binary) for case in cases}
        results = {case: job.result() for case, job in jobs.items()}
    passed = all(run['status'] == 'passed' for case in results.values() for run in case.values())
    summary = dict(status='passed' if passed else 'failed', binary_sha256=binary, cases=results)
    path = output / 'summary.json'
    path.write_text(json.dumps(summary, indent=2) + '\n')
    print(f"Matrix {summary['status']} — {path}")
    if not passed:
        print(f"Replay with python3 tools/autoplay/run.py replay --failed {shlex.quote(str(output))} "
              f"--build {shlex.quote(str(build))}")
    return 0 if passed else 1


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    add_options(parser)
    args = parser.parse_args(argv)
    return execute(parser, args, (args.case,) if args.case else CASES, run_case, 'gym7')


if __name__ == '__main__':
    raise SystemExit(main())
