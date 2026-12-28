#!/usr/bin/env python3
"""Exercise pack discovery, live editing, compilation, fallback and screen rendering on real OpenGL."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def live_test(build, temp):
    scene = [sys.executable, str(ROOT / 'tools/scripts/scene.py'), '--build', str(build), '--strict-config']
    # Compact menu, Graphics, Create example pack. The scratch copy owns all writes.
    keys = ['12:tab', '18:Down', '25:Up', '34:Space', '42:Down', '49:Return', '60:Down', '67:Return',
            '74:Down', '81:Down', '88:Down', '95:Down', '104:Space']
    subprocess.run([*scene, '--out', str(temp / 'settings'), '--frames', '--no-boot', '--save', 'none',
                    '--set', 'sim.General.WindowWidth=600', '--keep', '--until', '112',
                    *(arg for key in keys for arg in ('--key', key))],
                   env=dict(os.environ, TMPDIR=str(temp)), check=True)
    run, = temp.glob('platinum-scene-*')
    assert 'Pack=Sunprint' in (run / 'sim_config.ini').read_text()
    assert 'Loaded Sunprint (material=on, post=world)' in (temp / 'settings/output.txt').read_text()
    pack = run / 'shaderpacks/Sunprint'
    assert (pack / 'material.glsl').is_file()
    # A flat world should leave the player and menu intact on top.
    (pack / 'post.glsl').write_text('vec3 packPost(vec3 rgb, vec2 uv, vec2 texel) { return vec3(1,0,1); }')
    out = temp / 'field'
    subprocess.run([*scene, '--out', str(out), '--shader-pack', str(pack), '--map', '3:174:752', '--clock', '14:00',
                    '--set', 'sim.General.WindowWidth=960', '--set', 'sim.General.WindowHeight=540',
                    '--wait', 'field+16', '--expect', 'tile=174,752', '--key', 'field:x', '--shot', 'menu=menu+22',
                    '--keep-ppm'], check=True)
    assert json.loads((out / 'menu.json').read_text())['state']['menu']['choices']
    ppm = (out / 'menu.ppm').read_bytes()
    header = b'P6\n960 540\n255\n'
    assert ppm.startswith(header)
    data = ppm[len(header):]
    magenta = b'\xff\x00\xff'
    assert data.count(magenta) > 960 * 540 // 2
    for left, top, width, height in [(465, 225, 28, 40), (580, 35, 205, 430)]:
        rect = b''.join(data[3 * (y * 960 + left):3 * (y * 960 + left + width)] for y in range(top, top + height))
        assert rect.count(magenta) < width * height // 10
        assert len(set(zip(rect[::3], rect[1::3], rect[2::3]))) > 5


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--live', action='store_true', help='also check the Graphics menu and a field scene with save 1')
    args = parser.parse_args()
    build = args.build.resolve()
    commands = json.loads((build / 'compile_commands.json').read_text())
    sim = build / 'subprojects/libntr/libraries/sim'
    with tempfile.TemporaryDirectory(prefix='shader-packs-') as directory:
        temp = Path(directory)
        objects = []
        for suffix, test in [('/config/sim_config.c', False), ('/sim_shader_packs.cpp', True)]:
            entry = next(x for x in commands if x['file'].endswith(suffix))
            flags = shlex.split(entry['command'])
            source = ROOT / 'tools/scripts/shader_packs_test.cpp' if test else build / entry['file']
            obj = temp / (source.name + '.o')
            subprocess.run(flags[:flags.index('-MD')] + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections',
                           '-c', str(source), '-o', str(obj)], cwd=build, check=True)
            objects.append(str(obj))
        sdl = shlex.split(subprocess.check_output(['pkg-config', '--libs', 'sdl2'], text=True))
        subprocess.run([flags[0], *objects, str(sim / 'libsim.a.p/src_sim_shader_packs.cpp.o'),
                        str(sim / 'libsim.a.p/src_sim_shaders.cpp.o'), str(sim / 'libsim_vendor.a.p/src_glad.c.o'),
                        '-Wl,--gc-sections', *sdl, '-ldl', '-o', 'test'], cwd=temp, check=True)
        env = dict(os.environ, SDL_VIDEODRIVER=os.environ.get('SDL_VIDEODRIVER', 'offscreen'))
        subprocess.run(['./test'], cwd=temp, env=env, check=True, timeout=90)
        if args.live:
            live_test(build, temp)


if __name__ == '__main__':
    main()
