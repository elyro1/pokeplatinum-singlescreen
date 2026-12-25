"""The overworld as the generators of people's paths see it: ground, zones, warps and who stands where."""

import heapq
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
CHUNK = 32
NORTH, SOUTH, WEST, EAST = range(4)  # as DIR_*
STEPS = ((0, -1), (0, 1), (-1, 0), (1, 0))

TALL_GRASS, VERY_TALL_GRASS, SAND, DOOR = 0x02, 0x03, 0x21, 0x69
WATER = {0x10, 0x13, 0x15}
WARPS = set(range(0x5E, 0x70)) - {0x60}
JUMPS = set(range(0x38, 0x3C)) | set(range(0x5A, 0x5E))
SLOW = {0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7}  # Deep snow and mud
PUDDLES = {0x16, 0x17, 0x1D}
BRIDGES = set(range(0x70, 0x7E))
# Never for people on foot: slides, ice, climbing walls, bicycle ramps and slopes, berry patches
CLOSED = {0x20, 0x4B, 0x4C, 0x59, 0xA0, 0xD7, 0xD8, 0xD9, 0xDA} | set(range(0x40, 0x44)) | set(range(0x76, 0x7E))
# Tile behavior -> the directions one can't cross its edge in.
EDGES = {0x30: {EAST}, 0x31: {WEST}, 0x32: {NORTH}, 0x33: {SOUTH}, 0x34: {NORTH, EAST}, 0x35: {NORTH, WEST}, 0x36: {SOUTH, EAST},
    0x37: {SOUTH, WEST}, 0x49: {NORTH, SOUTH}, 0x4A: {EAST, WEST}}
OPPOSITE = {NORTH: SOUTH, SOUTH: NORTH, WEST: EAST, EAST: WEST}


class Terrain:
    def __init__(self):
        matrix = json.loads((ROOT / "res/field/matrices/map_matrix_000.json").read_text())
        self.zones = matrix["headers"]
        self.height, self.width = len(self.zones) * CHUNK, len(self.zones[0]) * CHUNK
        self.chunks = {}
        for row, names in enumerate(matrix["maps"]):
            for column, name in enumerate(names):
                path = ROOT / f"res/field/maps/data/map_data_{name[4:]}.bin"
                if path.exists():
                    data = path.read_bytes()
                    self.chunks[column, row] = struct.unpack_from("<1024H", data, 16)
        self.people, self.warps, self.signs, self.triggers = {}, {}, {}, set()
        for zone in sorted({name for names in self.zones for name in names} - {"MAP_HEADER_EVERYWHERE"}):
            path = ROOT / f"res/field/events/events_{zone[len('MAP_HEADER_'):].lower()}.json"
            if not path.exists():
                continue
            events = json.loads(path.read_text())
            for event in events["object_events"]:
                self.people.setdefault((event["x"], event["z"]), event)
            for event in events["warp_events"]:
                self.warps[event["x"], event["z"]] = (zone, event["dest_header_id"])
            for event in events["bg_events"]:
                self.signs[event["x"], event["z"]] = event
            for event in events["coord_events"]:
                self.triggers |= {(event["x"] + dx, event["z"] + dz) for dx in range(event["width"]) for dz in range(event["length"])}

    def tile(self, x, z):
        chunk = self.chunks.get((x // CHUNK, z // CHUNK))
        return 0x8000 if chunk is None else chunk[z % CHUNK * CHUNK + x % CHUNK]

    def behavior(self, x, z):
        return self.tile(x, z) & 0xFF

    def zone(self, x, z):
        return self.zones[z // CHUNK][x // CHUNK]

    def is_open(self, x, z):
        """Whether somebody on foot could stand here, whoever may be there already."""
        tile = self.tile(x, z)
        return not tile & 0x8000 and tile & 0xFF not in WATER | WARPS | JUMPS | CLOSED and (x, z) not in self.warps

    def can_step(self, x, z, direction):
        """From an open tile to the next."""
        dx, dz = STEPS[direction]
        return self.is_open(x + dx, z + dz) and direction not in EDGES.get(self.behavior(x, z), ()) \
            and OPPOSITE[direction] not in EDGES.get(self.behavior(x + dx, z + dz), ())

    def find_warps(self, zone, destination):
        return [place for place, warp in self.warps.items() if warp == ("MAP_HEADER_" + zone, "MAP_HEADER_" + destination)]

    def entrance(self, x, z):
        """The open tile in front of a door or cave, and the direction that leads in."""
        for direction in (NORTH, WEST, EAST, SOUTH):
            dx, dz = STEPS[direction]
            if self.is_open(x - dx, z - dz) and not (self.behavior(x, z) == DOOR and direction != NORTH):
                return (x - dx, z - dz), direction
        return None, None


def find_path(terrain, start, goal, cost):
    """Dijkstra over (tile, direction) with a small price for turning; cost(x, z) is None for closed tiles. Returns the tiles."""
    queue, best, previous = [(0, start[0], start[1], -1)], {(start, -1): 0}, {}
    while queue:
        price, x, z, facing = heapq.heappop(queue)
        if (x, z) == goal:
            path, state = [], ((x, z), facing)
            while state is not None:
                path.append(state[0])
                state = previous.get(state)
            return path[::-1]
        if price > best[(x, z), facing]:
            continue
        for direction, (dx, dz) in enumerate(STEPS):
            place = (x + dx, z + dz)
            if not terrain.can_step(x, z, direction):
                continue
            step = cost(*place)
            if step is None:
                continue
            total = price + step + (0 if facing in (-1, direction) else 1.5)
            if total < best.get((place, direction), float("inf")):
                best[place, direction] = total
                previous[place, direction] = ((x, z), facing)
                heapq.heappush(queue, (total, *place, direction))
    return None
