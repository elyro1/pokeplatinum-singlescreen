#!/usr/bin/env python3
"""Compare field rendering at a fixed window size and fast-forward speed using scene.py."""
import argparse
import csv
import datetime
import math
from pathlib import Path
import statistics
import subprocess
import sys

import scene

WARMUP = 90
DRAIN = 10


def summarize(trace, location, count, speed):
    with trace.open(newline='') as stream:
        rows = list(csv.DictReader(stream))
    # Autopilot starts at frame 1, the trace at 0. Use the same sample at 1x
    # and during fast-forward, even if the driver returns GPU results late.
    first = scene.MILESTONES['field'] - 1 + WARMUP
    sample = rows[first:first + count]
    if len(sample) != count:
        raise ValueError(f'incomplete trace in {trace}')
    for i, row in enumerate(sample):
        if not math.isclose(float(row['speed']), speed, abs_tol=.00051):
            raise ValueError(f'expected {speed:g}x in {trace}. Check the fast-forward binding and libntr build')
        if (tuple(int(row[k]) for k in ('header', 'x', 'z')) != location or int(row['vsync']) != 0
                or int(row['field_ns']) == 0 or int(row['frame']) != first + i):
            raise ValueError(f"frame {row['frame']} was outside the requested steady field run in {trace}")
    # Fast-forward only draws the frames a 60 Hz display can show.
    drawn = {int(r['frame']) for r in sample if r['drawn'] == '1'}
    # GPU queries return several frames later. Match their original frame numbers.
    gpu = [int(r['gpu_ns']) / 1e6 for r in rows if r.get('gpu_result_frame')
           and int(r['gpu_result_frame']) in drawn and int(r['gpu_ns']) > 0]
    full = [int(row['full_ns']) / 1e6 for row in sample]
    work = [int(row['work_ns']) / 1e6 for row in sample]
    swap = [int(row['swap_ns']) / 1e6 for row in sample]
    elapsed = statistics.mean(full)
    gpu_text = f'{statistics.median(gpu):.2f}' if gpu else 'n/a'
    return (f'{1000 / elapsed:.1f} fps ({16.6 / elapsed:.2f}x, {1000 * len(drawn) / sum(full):.0f} drawn)  '
            f'frame median {statistics.median(full):.2f} ms  p95 {sorted(full)[math.ceil(.95 * count) - 1]:.2f} ms  '
            f'work {statistics.median(work):.2f} ms  swap {statistics.median(swap):.2f} ms  '
            f'GPU {gpu_text} ms ({len(gpu)} samples)')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=scene.ROOT / 'build_linux')
    parser.add_argument('--save', default='1')
    parser.add_argument('--scales', type=int, nargs='+', default=[2, 10])
    parser.add_argument('--speed', type=float, default=5, help='target speed multiplier (1 to 10)')
    parser.add_argument('--frames', type=int, default=300, help='measured frames per scale')
    parser.add_argument('--map', default='3:174:752', help='map header and standing tile H:X:Z')
    parser.add_argument('--clock', default='14:00')
    parser.add_argument('--width', type=int, default=2160)
    parser.add_argument('--height', type=int, default=1000)
    parser.add_argument('--set', action='append', default=[], help='scene.py ini override, repeatable')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    if not 1 <= args.speed <= 10 or args.frames < 1 or any(not 1 <= s <= 20 for s in args.scales):
        parser.error('speed must be in 1..10, frames positive and scales in 1..20')
    if min(args.width, args.height) < 1:
        parser.error('window dimensions must be positive')
    if len(args.map.split(':')) != 3 or not all(n.isdecimal() for n in args.map.split(':')):
        parser.error('--map requires three numbers H:X:Z')
    location = tuple(map(int, args.map.split(':')))
    out = (args.out or args.build / 'scene-shots' / datetime.datetime.now().strftime('render-%Y%m%d-%H%M%S')).resolve()
    print(f'{args.width}x{args.height}, map {args.map}, {args.clock}, {args.frames} frames, '
          f'{args.speed:g}x target ({16.6 / args.speed:.2f} ms). Traces in {out}', flush=True)
    for scale in args.scales:
        directory = out / f'{scale}x'
        trace = directory / 'frames.csv'
        # Use the normal input and pacing path without a bridge round trip per frame.
        hold = args.frames + WARMUP
        cmd = [sys.executable, scene.__file__, '--build', str(args.build), '--frames',
               '--save', args.save, '--map', args.map, '--clock', args.clock, '--out', str(directory),
               '--strict-config', '--until', f'field+{hold + DRAIN}',
               '--env', f'PLATINUM_FRAME_TRACE={trace}', '--env', 'PLATINUM_GPU_TRACE=1']
        if args.speed > 1:
            cmd.extend(['--key', f'field:Left_Shift:{hold}'])
        for setting in [*args.set, f'sim.General.InternalResolutionScale={scale}',
                        f'sim.General.WindowWidth={args.width}', f'sim.General.WindowHeight={args.height}',
                        f'sim.General.FastForwardMultiplier={args.speed}', 'sim.General.VsyncInterval=0',
                        'sim.Diagnostics.WriteLogFile=true']:
            cmd.extend(['--set', setting])
        subprocess.run(cmd, check=True)
        for line in (directory / 'log.txt').read_text(errors='replace').splitlines():
            if line.startswith('[log] renderer:'):
                print(line)
                break
        print(f'{scale}x resolution  {summarize(trace, location, args.frames, args.speed)}', flush=True)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f'benchmark_render: {error}')
