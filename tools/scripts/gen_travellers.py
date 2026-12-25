#!/usr/bin/env python3
"""Generate the roads that travellers take between towns (the Travellers setting).

A road is a list of walks in the open, each from one door, gate or cave to the next. Writes src/port/gameplay/travellers_data.h;
--check only compares, --list prints every road's length and zones.
"""

import argparse
import sys
import zlib

from sinnoh_terrain import BRIDGES, PUDDLES, ROOT, SLOW, SOUTH, STEPS, TALL_GRASS, VERY_TALL_GRASS, WATER, Terrain, find_path

OUTPUT = ROOT / "src/port/gameplay/travellers_data.h"

# (zone, where its door leads) for both ends of each walk. Between two walks people are indoors or underground, out of sight.
ROADS = [
    [("TWINLEAF_TOWN", "TWINLEAF_TOWN_NORTHEAST_HOUSE"), ("SANDGEM_TOWN", "SANDGEM_TOWN_POKECENTER_1F")],
    [("SANDGEM_TOWN", "SANDGEM_TOWN_POKECENTER_1F"), ("JUBILIFE_CITY", "JUBILIFE_CITY_POKECENTER_1F")],
    [("JUBILIFE_CITY", "JUBILIFE_CITY_POKECENTER_1F"), ("ROUTE_203", "OREBURGH_GATE_1F"),
        ("OREBURGH_CITY", "OREBURGH_GATE_1F"), ("OREBURGH_CITY", "OREBURGH_CITY_POKECENTER_1F")],
    [("JUBILIFE_CITY", "JUBILIFE_CITY_POKECENTER_1F"), ("ROUTE_204_SOUTH", "RAVAGED_PATH"),
        ("ROUTE_204_NORTH", "RAVAGED_PATH"), ("FLOAROMA_TOWN", "FLOAROMA_TOWN_POKECENTER_1F")],
    [("FLOAROMA_TOWN", "FLOAROMA_TOWN_POKECENTER_1F"), ("ROUTE_205_SOUTH", "ETERNA_FOREST"),
        ("ROUTE_205_NORTH", "ETERNA_FOREST"), ("ETERNA_CITY", "ETERNA_CITY_POKECENTER_1F")],
    [("ETERNA_CITY", "ETERNA_CITY_POKECENTER_1F"), ("ROUTE_211_WEST", "MT_CORONET_1F_NORTH_ROOM_1"),
        ("ROUTE_211_EAST", "MT_CORONET_1F_NORTH_ROOM_1"), ("CELESTIC_TOWN", "CELESTIC_TOWN_POKECENTER_1F")],
    [("HEARTHOME_CITY", "HEARTHOME_CITY_POKECENTER_1F"), ("HEARTHOME_CITY", "ROUTE_208_GATE_TO_HEARTHOME_CITY"),
        ("ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY"), ("ROUTE_208", "MT_CORONET_1F_SOUTH")],
    [("HEARTHOME_CITY", "HEARTHOME_CITY_POKECENTER_1F"), ("HEARTHOME_CITY", "ROUTE_209_GATE_TO_HEARTHOME_CITY"),
        ("ROUTE_209", "ROUTE_209_GATE_TO_HEARTHOME_CITY"), ("SOLACEON_TOWN", "SOLACEON_TOWN_POKECENTER_1F")],
    [("SOLACEON_TOWN", "SOLACEON_TOWN_POKECENTER_1F"), ("ROUTE_215", "ROUTE_215_GATE_TO_VEILSTONE_CITY"),
        ("VEILSTONE_CITY", "ROUTE_215_GATE_TO_VEILSTONE_CITY"), ("VEILSTONE_CITY", "VEILSTONE_CITY_POKECENTER_1F")],
    [("VEILSTONE_CITY", "VEILSTONE_CITY_POKECENTER_1F"), ("VEILSTONE_CITY", "ROUTE_214_GATE_TO_VEILSTONE_CITY"),
        ("ROUTE_214", "ROUTE_214_GATE_TO_VEILSTONE_CITY"), ("ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"),
        ("ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"), ("ROUTE_213", "ROUTE_213_GATE_TO_PASTORIA_CITY"),
        ("PASTORIA_CITY", "ROUTE_213_GATE_TO_PASTORIA_CITY"), ("PASTORIA_CITY", "PASTORIA_CITY_POKECENTER_1F")],
    [("VEILSTONE_CITY", "VEILSTONE_CITY_POKECENTER_1F"), ("VEILSTONE_CITY", "ROUTE_214_GATE_TO_VEILSTONE_CITY"),
        ("ROUTE_214", "ROUTE_214_GATE_TO_VEILSTONE_CITY"), ("ROUTE_222", "ROUTE_222_GATE_TO_SUNYSHORE_CITY"),
        ("SUNYSHORE_CITY", "ROUTE_222_GATE_TO_SUNYSHORE_CITY"), ("SUNYSHORE_CITY", "SUNYSHORE_CITY_POKECENTER_1F")],
    [("SNOWPOINT_CITY", "SNOWPOINT_CITY_POKECENTER_1F"), ("ROUTE_216", "MT_CORONET_1F_NORTH_ROOM_2")],
    [("ROUTE_225", "ROUTE_225_GATE_TO_FIGHT_AREA"), ("SURVIVAL_AREA", "SURVIVAL_AREA_POKECENTER_1F")],
]
# What people call an end that isn't in a town
ENDS = {("ROUTE_208", "MT_CORONET_1F_SOUTH"): "MT_CORONET_1F_SOUTH", ("ROUTE_216", "MT_CORONET_1F_NORTH_ROOM_2"): "MT_CORONET_1F_NORTH_ROOM_2",
    ("ROUTE_225", "ROUTE_225_GATE_TO_FIGHT_AREA"): "FIGHT_AREA"}
MAX_RESTS = 5


def make_cost(terrain):
    standing = set(terrain.people)
    # Whoever walks about or looks for battles gets some room.
    near = {(x + dx, z + dz) for x, z in standing for dx, dz in STEPS}

    def cost(x, z):
        if (x, z) in standing:
            return None
        behavior = terrain.behavior(x, z)
        price = 1 + 0.25 * sum(1 for dx, dz in STEPS if terrain.tile(x + dx, z + dz) & 0x8000) + 1.5 * ((x, z) in near)
        if behavior == TALL_GRASS:
            price += 4
        elif behavior == VERY_TALL_GRASS:
            price += 20
        elif behavior in SLOW:
            price += 6
        elif behavior in PUDDLES:
            price += 2
        elif behavior in BRIDGES:
            price += 0.5
        return price

    return cost


def walks(terrain, road):
    """[(first tile, direction out of the door, path, direction into the last one)]"""
    cost, result = make_cost(terrain), []
    for (zone_a, to_a), (zone_b, to_b) in zip(road[::2], road[1::2]):
        best = None
        for a in terrain.find_warps(zone_a, to_a):
            for b in terrain.find_warps(zone_b, to_b):
                (start, enter_a), (goal, enter_b) = terrain.entrance(*a), terrain.entrance(*b)
                if start is None or goal is None:
                    continue
                path = find_path(terrain, start, goal, cost)
                if path and (best is None or len(path) < len(best[1])):
                    best = (a, path, b)
        if best is None:
            raise SystemExit(f"No way from {zone_a}'s {to_a} to {zone_b}'s {to_b}")
        result.append([best[0], *best[1], best[2]])
    return result


def runs(path):
    """The path as (direction, tiles) pairs."""
    result = []
    for (x, z), (next_x, next_z) in zip(path, path[1:]):
        direction = STEPS.index((next_x - x, next_z - z))
        if result and result[-1][0] == direction and result[-1][1] < 63:
            result[-1][1] += 1
        else:
            result.append([direction, 1])
    return result


def rests(terrain, path):
    """[(tile of the path, where to look)]: open places where nobody is in the way, by the water if there is any."""
    kept = {(x + dx, z + dz) for x, z in [*terrain.people, *terrain.warps] for dx in range(-3, 4) for dz in range(-3, 4)} | terrain.triggers

    def view(x, z):
        for distance in (1, 2, 3):
            for direction, (dx, dz) in enumerate(STEPS):
                if terrain.behavior(x + dx * distance, z + dz * distance) in WATER:
                    return distance, direction
        return 9, SOUTH

    places = []
    for step, (x, z) in enumerate(path):
        around = [(x + dx, z + dz) for dx in range(-1, 2) for dz in range(-1, 2)]
        if 8 <= step < len(path) - 8 and (x, z) not in kept and all(terrain.is_open(*place) for place in around) \
                and terrain.behavior(x, z) not in {TALL_GRASS, VERY_TALL_GRASS} | SLOW | PUDDLES | BRIDGES:
            distance, direction = view(x, z)
            places.append((distance + zlib.crc32(f"{x},{z}".encode()) % 6, step, direction))
    chosen = []
    for _, step, direction in sorted(places):
        if len(chosen) < MAX_RESTS and all(abs(step - other) >= 12 for other, _ in chosen):
            chosen.append((step, direction))
    return sorted(chosen)


def end_name(end):
    return "MAP_HEADER_" + ENDS.get(end, end[0])


def generate(terrain):
    legs, roads, moves, stops = [], [], [], []
    for road in ROADS:
        paths = walks(terrain, road)
        roads.append((len(legs), len(paths), end_name(road[0]), end_name(road[-1])))
        for path in paths:
            xs, zs = [x for x, _ in path], [z for _, z in path]
            steps, places = runs(path), rests(terrain, path)
            box = (min(xs), min(zs), max(xs), max(zs))
            legs.append((*path[0], len(path) - 1, len(moves), len(steps), len(stops), len(places), "{ " + ", ".join(map(str, box)) + " }"))
            moves += [direction << 6 | count for direction, count in steps]
            stops += places
    names = ("DIR_NORTH", "DIR_SOUTH", "DIR_WEST", "DIR_EAST")
    lines = ["// Generated by tools/scripts/gen_travellers.py; do not edit.", "", "// Direction (DIR_*) << 6 | tiles", "static const u8 sMoves[] = {"]
    lines += ["    " + ", ".join(f"0x{move:02X}" for move in moves[i:i + 24]) + "," for i in range(0, len(moves), 24)]
    lines += ["};", "", "// Where people may stop: tiles from the start of the leg, and the way they look", "static const TravelRest sRests[] = {"]
    lines += [f"    {{ {step}, {names[direction]} }}," for step, direction in stops]
    lines += ["};", "", "// From door to door: x, z, steps, first move, moves, first rest, rests, box", "static const TravelLeg sLegs[] = {"]
    lines += ["    { " + ", ".join(map(str, leg)) + " }," for leg in legs]
    lines += ["};", "", "// First leg, legs, and what its ends are called", "static const TravelRoad sRoads[] = {"]
    lines += [f"    {{ {first}, {count}, {a}, {b} }}," for first, count, a, b in roads]
    return "\n".join(lines + ["};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="fail if the committed table is out of date")
    parser.add_argument("--list", action="store_true", help="print each road's walks")
    args = parser.parse_args()
    terrain = Terrain()
    if args.list:
        for road in ROADS:
            for path in walks(terrain, road):
                zones = list(dict.fromkeys(terrain.zone(*place)[11:] for place in path))
                grass = sum(terrain.behavior(*place) in (TALL_GRASS, VERY_TALL_GRASS) for place in path)
                print(f"{path[0]} to {path[-1]}: {len(path) - 1} steps, {len(runs(path))} moves, {grass} in grass, {' '.join(zones)}")
            print()
        return 0
    text = generate(terrain)
    if args.check:
        return 0 if OUTPUT.exists() and OUTPUT.read_text() == text else 1
    OUTPUT.write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
