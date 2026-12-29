#!/usr/bin/env python3
"""Record a person playing through the Distortion World, for the eighth-gym bot.

The game runs in a window on a copy of a checkpoint; the test bridge passes
the keyboard through and reports state every frame. Each Distortion World
frame where the player's place, the puzzle state, movement or the pad changes
becomes one line of the trace. Use it to inspect a transition or check
waypoints in distortion_world.py. Autoplay does not load the recording.

    python3 tools/autoplay/record_route.py \\
        --checkpoint build_linux/autoplay-runs/eighth-gym-05/checkpoint-spear-pillar.bin \\
        --output build_linux/autoplay-runs/dw-recording-01

Close the window to finish. OUTPUT contains route.jsonl and the last save.
"""

import argparse
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from first_gym import Controller, PLAYER_SURFING, ROOT, prepare_runtime  # noqa: E402
from distortion_world import position  # noqa: E402

PASS_THROUGH = 0x1000  # bridge pad value: the player's own keys and touch


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--checkpoint', type=Path, required=True, help='save to start from')
    parser.add_argument('--run-file', type=Path, help="the save's run file (default: the one next to the checkpoint)")
    parser.add_argument('--sim-config', type=Path, help='display settings (default: your own from BUILD/pokeplatinum)')
    parser.add_argument('--project-config', type=Path, help='project settings (default: your own from BUILD/pokeplatinum)')
    parser.add_argument('--output', type=Path, required=True, help='new directory for the run and the route')
    args = parser.parse_args()

    build = args.build.resolve()
    own = build / 'pokeplatinum'
    run_file = args.run_file or args.checkpoint.with_name(args.checkpoint.name + '.run.ini')
    configs = {}
    for name, path in (('sim_config.ini', args.sim_config or own / 'sim_config.ini'),
                       ('sim_config_prj.ini', args.project_config or own / 'sim_config_prj.ini'),
                       ('save1.bin.run.ini', run_file)):
        if path.is_file():
            configs[name] = path.read_bytes()
    output = args.output.resolve()
    if output.is_relative_to(own.resolve()):
        parser.error('choose an output directory outside the installed runtime')
    output.mkdir(parents=True, exist_ok=False)
    runtime = prepare_runtime(build, output, configs)
    if 'sim_config.ini' not in configs:
        # The runner's defaults are uncapped and tiny: make them playable.
        (runtime / 'sim_config.ini').write_text('[General]\nWindowWidth=1024\nWindowHeight=768\n')
    shutil.copy2(args.checkpoint.resolve(), runtime / 'save1.bin')

    controller = Controller(build)
    env = {k: v for k, v in os.environ.items() if not k.startswith('PLATINUM_') and k != 'LD_PRELOAD'}
    parent, child = socket.socketpair()
    proc = subprocess.Popen(['./main'], cwd=runtime, env=dict(env, PLATINUM_STORY_TEST_FD=str(child.fileno())),
                            pass_fds=(child.fileno(),), stdout=(output / 'game.log').open('w'),
                            stderr=subprocess.STDOUT)
    child.close()
    stream = parent.makefile('rb')
    lines = steps = 0
    loaded = False
    last_key, last_place, pressed = None, None, 0
    print('Loading the save (keys are yours once the field shows); close the window when done. Recording Distortion World moves...', flush=True)
    try:
        with (output / 'route.jsonl').open('w') as route:
            while True:
                line = stream.readline()
                if not line:
                    break
                state = json.loads(line)
                f = state.get('field') or {}
                # Press A through the title screen and Continue until the save is loaded.
                loaded = loaded or (bool(f) and not f.get('busy', True))
                pad = PASS_THROUGH if loaded else (1 if state['frame'] % 20 < 2 else 0)
                os.write(parent.fileno(), f'{pad} -1 -1 0 0\n'.encode())
                if 'dist_world' not in f or not any(o[0] == 255 for o in f.get('objects', ())):
                    continue
                controller.s = state
                dw = f['dist_world']
                place = (f['map'], *position(f), dw['state'], state.get('avatar_state') == PLAYER_SURFING)
                puzzle = (dw['moving'], dw['ghost'], dw['boulders'], controller.var('VAR_DISTORTION_WORLD_PROGRESS'),
                          controller.var('VAR_DISTORTION_WORLD_CYRUS_APPEARANCE'))
                pad = state.get('pad', 0)
                pressed |= pad
                record = dict(place=place, puzzle=puzzle, moving=f['moving'], busy=f['busy'], dir=f.get('dir'),
                              menu=bool(state.get('menu')), battle=bool(state.get('battle')), pad=pad)
                key = tuple((k, tuple(v) if isinstance(v, list) else v) for k, v in record.items())
                if key == last_key:
                    continue
                last_key = key
                # Every key pressed since the previous line, so short taps survive.
                record.update(frame=state['frame'], pressed=pressed)
                pressed = 0
                route.write(json.dumps(record, separators=(',', ':')) + '\n')
                lines += 1
                if place != last_place:
                    steps += 1
                    if last_place is None or place[0] != last_place[0]:
                        print(f'{controller.names.get(place[0], place[0])} at {place[1:4]}', flush=True)
                    last_place = place
    except KeyboardInterrupt:
        pass
    finally:
        proc.kill()
        proc.wait()
        stream.close()
        parent.close()
        if (runtime / 'save1.bin').exists():
            shutil.copy2(runtime / 'save1.bin', output / 'save1.bin')
            if (runtime / 'save1.bin.run.ini').exists():
                shutil.copy2(runtime / 'save1.bin.run.ini', output / 'save1.bin.run.ini')
        for name in ('log.txt',):
            if (runtime / name).exists():
                shutil.copy2(runtime / name, output / name)
        shutil.rmtree(runtime, ignore_errors=True)
    print(f'{lines} lines, {steps} place changes: {output / "route.jsonl"}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
