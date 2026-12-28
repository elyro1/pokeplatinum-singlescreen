#!/usr/bin/env python3
"""Test real simulator input and config using an SDL virtual controller (no ROM needed)."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    args = parser.parse_args()
    build = args.build.resolve()
    commands = json.loads((build / 'compile_commands.json').read_text())

    def flags_for(suffix):
        entry = next(x for x in commands if x['file'].endswith(suffix))
        flags = shlex.split(entry['command'])
        return flags[:flags.index('-MD')]

    with tempfile.TemporaryDirectory(prefix='gamepad-input-') as directory:
        temp = Path(directory)
        config = temp / 'config.o'
        subprocess.run(flags_for('/config/sim_config.c') + ['-ffunction-sections', '-fdata-sections',
                       '-c', str(ROOT / 'subprojects/libntr/libraries/sim/src/config/sim_config.c'),
                       '-o', str(config)], cwd=build, check=True)
        test = temp / 'test.o'
        cpp = flags_for('/sim_main.cpp')
        subprocess.run(cpp + ['-UNDEBUG', '-c', str(ROOT / 'tools/scripts/gamepad_input_test.cpp'),
                       '-o', str(test)], cwd=build, check=True)
        sdl = shlex.split(subprocess.check_output(['pkg-config', '--libs', 'sdl2'], text=True))
        executable = temp / 'gamepad-test'
        subprocess.run([cpp[0], str(test), str(config),
                       str(build / 'subprojects/libntr/libraries/sim/libsim_vendor.a.p/src_config_ini.c.o'),
                       str(build / 'subprojects/libntr/libraries/sim/libsim.a.p/src_config_config_check.c.o'),
                       '-Wl,--gc-sections', *sdl, '-o', str(executable)], check=True)
        subprocess.run([str(executable)], cwd=temp, check=True)
        touch_cursor(build, temp, flags_for, sdl)


def touch_cursor(build, temp, flags_for, sdl):
    sections = ['-UNDEBUG', '-ffunction-sections', '-fdata-sections']
    test = temp / 'touch.o'
    # The simulator's flags find its private headers, the game's find gSystem.
    cpp = flags_for('/sim_main.cpp')
    game = [flag for flag in flags_for('/visuals/screen_pointer.cpp') if flag.startswith(('-I', '-isystem'))]
    subprocess.run(cpp + game + sections + ['-Dmain=SimulatorMain',
                   '-c', str(ROOT / 'tools/scripts/touch_cursor_test.cpp'), '-o', str(test)], cwd=build, check=True)
    sim = build / 'subprojects/libntr/libraries/sim'
    executable = temp / 'touch-test'
    subprocess.run([cpp[0], str(test),
                    *(str(sim / f'libsim_vendor.a.p/src_imgui_{name}.cpp.o') for name in
                      ('imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets')),
                    '-Wl,--gc-sections', *sdl, '-o', str(executable)], check=True)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy')
    subprocess.run([str(executable)], cwd=temp, env=env, check=True, timeout=30)


if __name__ == '__main__':
    main()
