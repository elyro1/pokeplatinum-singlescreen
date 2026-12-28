#!/usr/bin/env python3
"""Exercise the PC cartridge API against temporary, synthetic ROM and flash files."""
import argparse
import binascii
import json
import os
import re
from pathlib import Path
import shlex
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build_linux')
    parser.add_argument('--live', type=Path, metavar='SAVE', help='also transfer six into a copy of an eligible Platinum save')
    args = parser.parse_args()
    build = args.build.resolve()
    commands = json.loads((build / 'compile_commands.json').read_text())
    with tempfile.TemporaryDirectory(prefix='platinum-slot2-') as directory:
        temp = Path(directory)
        objects = []
        for name in ('ctrdg.c', 'ctrdg_flash_common.c', 'sim_ctrdg.cpp', 'gba_slot_test.cpp'):
            test = name == 'gba_slot_test.cpp'
            suffix = '/sim_ctrdg.cpp' if test else '/' + name
            entry = next(x for x in commands if x['file'].endswith(suffix))
            flags = shlex.split(entry['command'])
            source = ROOT / 'tools/scripts' / name if test else build / entry['file']
            obj = temp / (name + '.o')
            subprocess.run(flags[:flags.index('-MD')] + ['-UNDEBUG', '-ffunction-sections', '-fdata-sections',
                           '-c', str(source), '-o', str(obj)], cwd=build, check=True)
            objects.append(str(obj))
        subprocess.run([flags[0], *objects, '-Wl,--gc-sections', '-o', 'test'], cwd=temp, check=True)
        subprocess.run(['./test'], cwd=temp, check=True, timeout=30)
        if args.live:
            migrate(build, temp, args.live.resolve())


def checksum(data):
    total = sum(struct.unpack('<992I', data[:3968])) & 0xffffffff
    return (total + (total >> 16)) & 0xffff


def emerald(temp):
    # Reuse the game's existing cartridge check bytes. No retail image needed.
    source = (ROOT / 'src/main_menu/ov97_02235D18.c').read_text()
    logo = source.split('static u8 Unk_ov97_0223EC04[] = {')[1].split('};')[0]
    rom = bytearray(512)
    rom[4:160] = bytes(int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', logo))
    rom[172:179] = b'BPEE01\x96'
    rom[189] = (-sum(rom[160:189]) - 25) & 255
    struct.pack_into('<II', rom, 0x188, 0xf2c, 0x3d88)
    (temp / 'test.gba').write_bytes(rom)

    # Seven occupied slots. Multiples of 24 keep the substructures in order.
    boxes = bytearray(0x83d0)
    boxes[33604:33613] = bytes.fromhex('bc c9 d2 a2 ff ff ff ff ff')
    trainer = bytes.fromhex('cc bf be ff ff ff ff')
    for i in range(7):
        mon = bytearray(80)
        pid = 24 * (i + 1)
        struct.pack_into('<II', mon, 0, pid, 12345)
        mon[8:18] = bytes.fromhex('ca c3 c5 bb') + b'\xff' * 6
        mon[18:20] = bytes([2, 2])
        mon[20:27] = trainer[:7]
        struct.pack_into('<HHI', mon, 32, 25 + i, 0, 8000)
        struct.pack_into('<H', mon, 44, 33)
        struct.pack_into('<H', mon, 70, 0x2194)
        struct.pack_into('<H', mon, 28, sum(struct.unpack('<24H', mon[32:])) & 65535)
        for j in range(32, 80, 4):
            struct.pack_into('<I', mon, j, struct.unpack_from('<I', mon, j)[0] ^ pid ^ 12345)
        boxes[4 + i * 80:84 + i * 80] = mon

    data = bytearray([255]) * 131072
    for i in range(14):
        section = bytearray(4096)
        if i == 0:
            section[:8] = trainer + b'\xff'
            struct.pack_into('<I', section, 10, 12345)
        if i >= 5:
            chunk = boxes[(i - 5) * 3968:(i - 4) * 3968]
            section[:len(chunk)] = chunk
        struct.pack_into('<HHII', section, 4084, i, checksum(section), 0x8012025, 2)
        data[i * 4096:(i + 1) * 4096] = section
    (temp / 'test.sav').write_bytes(data)
    return data


def migrate(build, temp, save):
    original = emerald(temp)
    keys = ['300:a', '360:a', 'ui.name=save_slots+8:x', 'ui.state=3+14:a',
            'ui.state=4+110:a', 'ui.state=5+5:a', 'ui.state=7+5:a', 'ui.state=13+10:a']
    for count in range(1, 6):
        keys.extend([f'ui.detail={count}+5:right', f'ui.detail={count}+10:a'])
    keys.extend(['ui.state=17+15:a', 'ui.state=19:a'])
    subprocess.run([sys.executable, str(ROOT / 'tools/scripts/scene.py'), '--build', str(build),
                    '--save', str(save), '--gba', str(temp / 'test.gba'), '--no-boot', '--keep',
                    '--out', str(temp / 'shots'), '--strict-config', '--wait-limit', '600',
                    *(arg for key in keys for arg in ('--key', key)),
                    '--wait', 'ui.state=22+10', '--expect', 'text~safely migrated'],
                   env=dict(os.environ, TMPDIR=str(temp)), check=True)
    run, = temp.glob('platinum-scene-*')
    assert (run / 'ctrdg/test.sav.slot2-1.bak').read_bytes() == original
    assert (run / 'save1.bin.slot2-1.bak').read_bytes() == save.read_bytes()
    data = (run / 'ctrdg/test.sav').read_bytes()
    assert len(data) == 131072 and data[:14 * 4096] == original[:14 * 4096]
    assert data[28 * 4096:] == original[28 * 4096:]
    for i in range(14):
        offset = 4096 * (14 + (i + 1) % 14)
        section = data[offset:offset + 4096]
        assert struct.unpack_from('<HHII', section, 4084) == (i, checksum(section), 0x8012025, 3)
        before = original[i * 4096:i * 4096 + 3968]
        if i == 5:
            for j in range(6):
                pos = 4 + 80 * j
                assert not section[pos + 19] & 2
                assert struct.unpack_from('<H', section, pos + 32)[0] ^ (24 * (j + 1)) ^ 12345 == 0
            assert section[484:3968] == before[484:]  # Seventh untouched
        else:
            assert section[:3968] == before

    # Check the on-disk DS normal block and all six transferred personalities.
    ds = (run / 'save1.bin').read_bytes()
    for base in (0, 0x40000):
        transfer = base + 0xc7f0
        if [struct.unpack_from('<I', ds, transfer + 236 * i)[0] for i in range(6)] == list(range(24, 145, 24)):
            footer = base + 0xcf18
            assert binascii.crc_hqx(ds[base:footer], 65535) == struct.unpack_from('<H', ds, footer + 18)[0]
            return
    raise AssertionError('missing transferred Pokémon')


if __name__ == '__main__':
    main()
