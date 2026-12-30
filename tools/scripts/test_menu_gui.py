#!/usr/bin/env python3
"""Exercise the real SDL/ImGui menu offscreen without a ROM."""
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
    parser.add_argument('--capture-dir', type=Path, help='Optional directory for menu screenshots (PPM).')
    args = parser.parse_args()
    build = args.build.resolve()
    commands = json.loads((build / 'compile_commands.json').read_text())

    def flags_for(suffix):
        entry = next(x for x in commands if x['file'].endswith(suffix))
        flags = shlex.split(entry['command'])
        return flags[:flags.index('-MD')]

    with tempfile.TemporaryDirectory(prefix='menu-gui-') as directory:
        temp = Path(directory)
        config = temp / 'config.o'
        subprocess.run(flags_for('/config/sim_config.c') + [
            '-ffunction-sections', '-fdata-sections', '-c',
            str(ROOT / 'subprojects/libntr/libraries/sim/src/config/sim_config.c'),
            '-o', str(config)], cwd=build, check=True)
        cpp = flags_for('/sim_gui.cpp')
        graphics = temp / 'graphics.o'
        subprocess.run(flags_for('/port/gui/gui_configPrj.cpp') + [
            '-ffunction-sections', '-fdata-sections', '-c',
            str(ROOT / 'src/port/gui/gui_configPrj.cpp'), '-o', str(graphics)], cwd=build, check=True)
        test = temp / 'test.o'
        subprocess.run(cpp + [f'-I{ROOT / "include"}', f'-I{build}', '-UNDEBUG', '-c', str(ROOT / 'tools/scripts/menu_gui_test.cpp'),
                             '-o', str(test)], cwd=build, check=True)
        sdl = shlex.split(subprocess.check_output(['pkg-config', '--libs', 'sdl2'], text=True))
        executable = temp / 'menu-test'
        subprocess.run([cpp[0], str(test), str(config), str(graphics),
                        str(build / 'libport.a.p/src_port_config_sim_config_prj.c.o'),
                        str(build / 'libport.a.p/src_port_gameplay_gameplay_config.c.o'),
                        str(build / 'libport.a.p/src_port_gameplay_run_config.c.o'),
                        str(build / 'libport.a.p/src_port_gameplay_world_seed.c.o'),
                        str(build / 'libport.a.p/src_port_assets_file_commit.c.o'),
                        str(build / 'libport.a.p/src_port_gui_gui_gameplay.cpp.o'),
                        str(build / 'libport.a.p/src_port_gui_gui_help.cpp.o'),
                        str(build / 'libport.a.p/src_port_visuals_rare_events.c.o'),
                        str(build / 'libport.a.p/src_port_gui_gui_gameclock.cpp.o'),
                        str(build / 'main.p/src_rtc.c.o'),
                        str(build / 'subprojects/libntr/libraries/rtc/librtc.a.p/src_convert.c.o'),
                        str(build / 'subprojects/libntr/libraries/sim/libsim.a'),
                        '-Wl,--gc-sections', *sdl, '-ldl', '-o', str(executable)], check=True)
        env = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy')
        if args.capture_dir:
            args.capture_dir.mkdir(parents=True, exist_ok=True)
            env['MENU_GUI_CAPTURE_DIR'] = str(args.capture_dir.resolve())
        subprocess.run([str(executable)], cwd=temp, env=env, check=True, timeout=60)


if __name__ == '__main__':
    main()
