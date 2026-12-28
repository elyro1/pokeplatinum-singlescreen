#!/usr/bin/env python3
"""Check the real NitroFS open, seek and read paths against disposable mod folders."""
import argparse
import json
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    build = parser.parse_args().build.resolve()
    commands = json.loads((build / 'compile_commands.json').read_text())

    def flags(suffix):
        entry = next(x for x in commands if x['file'].endswith(suffix))
        args = shlex.split(entry['command'])
        return args[:args.index('-MD')] + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections']

    with tempfile.TemporaryDirectory(prefix='layered-fs-') as directory:
        temp = Path(directory)
        libs = ROOT / 'subprojects/libntr/libraries'
        cpp = flags('/sim_layered_fs.cpp')
        objects = []
        for source, args in [
            (libs / 'fs/src/fs_file.c', flags('/fs/src/fs_file.c')),
            (libs / 'sim/src/config/config_check.c', flags('/config/config_check.c')),
            (libs / 'sim/src/sim_layered_fs.cpp', cpp),
            (ROOT / 'tools/scripts/layered_fs_test.cpp', cpp),
        ]:
            obj = temp / (source.name + '.o')
            subprocess.run(args + ['-c', str(source), '-o', str(obj)], cwd=build, check=True)
            objects.append(str(obj))
        test = temp / 'test'
        subprocess.run([cpp[0], *objects, '-Wl,--gc-sections', '-lSDL2', '-o', str(test)], check=True)
        subprocess.run([str(test)], cwd=temp, check=True, timeout=15)


if __name__ == '__main__':
    main()
