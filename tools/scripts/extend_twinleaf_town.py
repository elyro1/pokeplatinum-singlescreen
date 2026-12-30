#!/usr/bin/env python3
"""Continue Twinleaf Town's eastern decorative forest for port cameras.

Supports only the hash-guarded original static Twinleaf mesh. Copy complete
four-layer trees rather than stretching the foliage texture atlas.
"""

import argparse
import hashlib
from pathlib import Path
import struct

from map_scenery import PARAM_COUNTS, read_land, repack_land, u32

SOURCE_SHA256 = "66effc99d4468641049282f3679caa3e2a14beb637b0960c942d998a81f4a18b"


def vertex_offsets(dl):
    # The guarded tree shapes use independent quads, including the copies.
    offset = 0
    while offset < len(dl):
        commands = dl[offset:offset + 4]
        offset += 4
        for op in commands:
            if 0x23 <= op <= 0x28:
                yield op, offset
            offset += PARAM_COUNTS[op] * 4


def separate_foliage(land):
    # Keep the compressed display lists so the model still loads in two reads.
    result = bytearray(land)
    model_start = 16 + u32(land, 0) + u32(land, 4)
    _, _, _, scale, shapes = read_land(land)
    for _, _, start, dl, quads in shapes[:2]:
        offsets = vertex_offsets(dl)
        for quad in quads:
            # The 33- and 40-unit leaf quads overlap on a 32-unit grid.
            # Alternate heights by column across both materials and the copies.
            west, east = quad[0][0][0], quad[1][0][0]
            column = (west + east) // 64
            lift = 0.125 if column % 2 else -0.125
            for (x, y, z), *_ in quad:
                op, offset = next(offsets)
                if east - west <= 32:
                    continue  # Treetop or shadow.
                # VTX_16 and VTX_XY store Y second, VTX_YZ first.
                y_offset = {0x23: 2, 0x25: 2, 0x27: 0}[op]
                struct.pack_into("<h", result, model_start + start + offset + y_offset,
                                 round((y + lift) * 4096 / scale))
    return bytes(result)


def extend(source):
    if hashlib.sha256(source).hexdigest() != SOURCE_SHA256:
        raise ValueError("Expected the original Platinum Twinleaf Town BIN")
    _, _, _, _, shapes = read_land(source)
    additions = [[] for _ in shapes]

    def copy_column(shape, center, columns):
        for polygon in shapes[shape][4]:
            west = min(v[0][0] for v in polygon)
            east = max(v[0][0] for v in polygon)
            if (west + east) / 2 != center:
                continue
            for column in columns:
                additions[shape].append([
                    ((p[0] + column * 32, p[1], p[2]), uv, color, normal)
                    for p, uv, color, normal in polygon
                ])

    # The eastern column has 16 trees split between two material shapes.
    # Retain its 32-unit spacing and every UV/color/normal/winding value.
    for shape in (0, 1):
        copy_column(shape, 240, range(1, 8))
    copy_column(11, 240, range(1, 8))  # grass underneath the same footprint

    # Twinleaf already carries two extra rows south into the adjoining chunk.
    # Continue those too; otherwise the camera sees a notch at the south seam.
    copy_column(0, 272, range(1, 7))
    copy_column(11, 272, range(1, 7))

    # Bounds include the original west/north overhangs and copied crown tips.
    # Route 204 already provides 0x20000-byte port model buffers; ARM uses the
    # original BIN and its original 0xF000-byte buffer.
    land, count = repack_land(source, additions,
                              (-260, -16, -272, 744, 74.3125, 592),
                              model_limit=0x20000)
    return separate_foliage(land), count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result, count = extend(args.input.read_bytes())
    args.output.write_bytes(result)
    print(f"Twinleaf Town: added {count} scenery quads; model {u32(result, 8)} bytes")


if __name__ == "__main__":
    main()
