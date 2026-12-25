#!/usr/bin/env python3
"""Generate the list of townspeople who keep hours (Towns sleep at night, Townspeople walk about) and where they spend them.

Someone is on it only if nothing can depend on them: no flag hides them, they do nothing but talk, and no other script of the town
refers to them. Writes src/port/gameplay/town_nights_data.h; --check only compares, --list explains who stays outside and
--spots draws where people stand in the mornings and evenings.
"""

import argparse
import json
import re
import sys
import zlib

import gen_travellers
from sinnoh_terrain import DOOR, EAST, NORTH, ROOT, SOUTH, STEPS, TALL_GRASS, VERY_TALL_GRASS, WATER, WEST, Terrain

OUTPUT = ROOT / "src/port/gameplay/town_nights_data.h"

TOWNS = """
TWINLEAF_TOWN SANDGEM_TOWN JUBILIFE_CITY OREBURGH_CITY FLOAROMA_TOWN ETERNA_CITY HEARTHOME_CITY SOLACEON_TOWN VEILSTONE_CITY
PASTORIA_CITY CELESTIC_TOWN CANALAVE_CITY SNOWPOINT_CITY SUNYSHORE_CITY FIGHT_AREA SURVIVAL_AREA RESORT_AREA
""".split()

# Everything else is a sign, a vent, a berry patch or somebody important.
CHILDREN = """
TWIN SCHOOL_KID_M SCHOOL_KID_F YOUNGSTER LASS CAMPER PICNICKER NINJA_BOY BUG_CATCHER KID_WITH_NDS BABY_IN_PRAM TUBER_M TUBER_F
""".split()
ADULTS = """
POKEMON_BREEDER_F POKEMON_BREEDER_M EXPERT_M OLD_MAN OLD_WOMAN COLLECTOR WORKER POKEFAN_F POKEFAN_M BEAUTY LADY ARTIST SCIENTIST_M
RANCHER COWGIRL PARASOL_LADY SNOWPOINT_NPC_F SNOWPOINT_NPC_M MIDDLE_AGED_WOMAN MIDDLE_AGED_MAN IDOL SOCIALITE GENTLEMAN
""".split()
LATE = """
ACE_TRAINER_F ACE_TRAINER_M ACE_TRAINER_SNOW_F ACE_TRAINER_SNOW_M GUITARIST ROUGHNECK SAILOR BATTLE_GIRL BLACK_BELT HIKER FISHERMAN
DRAGON_TAMER BIRD_KEEPER RUIN_MANIAC CYCLIST_M CYCLIST_F
""".split()
POKEMON = "MACHOP PACHIRISU BUNEARY CLEFAIRY PSYDUCK".split()
ROLES = {**{name: "TOWN_CHILD" for name in CHILDREN}, **{name: "TOWN_ADULT" for name in ADULTS}, **{name: "TOWN_LATE" for name in LATE},
    **{name: "TOWN_CHILD" for name in POKEMON}}
ORDER = ["TOWN_CHILD", "TOWN_ADULT", "TOWN_LATE"]

# What they say only makes sense where they stand.
SETTLED = """
OREBURGH_CITY:WORKER_1 OREBURGH_CITY:WORKER_3 OREBURGH_CITY:WORKER_4 OREBURGH_CITY:MACHOP_2 OREBURGH_CITY:MACHOP_3 OREBURGH_CITY:GUITARIST
JUBILIFE_CITY:EXPERT_M_1 ETERNA_CITY:NINJA_BOY SOLACEON_TOWN:BUNEARY_1 SOLACEON_TOWN:BUNEARY_2 SOLACEON_TOWN:PACHIRISU
PASTORIA_CITY:COLLECTOR_1 CELESTIC_TOWN:ACE_TRAINER_F SUNYSHORE_CITY:SAILOR_1
SURVIVAL_AREA:YOUNGSTER
""".split()  # The last is also one of Route 226's people, who are matched by place.

# All that a script may do if its owner is to be missed by nobody: talk, ask, and look things up.
TALK = """
NPCMessage EventMessage PokemonCryAndMessage PlaySE PlayFanfare PlayCry WaitCry LockAll FacePlayer Message WaitButton WaitABXPadPress CloseMessage
ReleaseAll End Return GoTo Call WaitSE BufferPlayerName BufferRivalName BufferCounterpartName GoToIfGe GoToIfLt GoToIfEq GoToIfNe GoToIfSet
GoToIfUnset GoToIfBadgeAcquired ShowYesNoMenu InitGlobalTextListMenu SetMenuXOriginToRight AddListMenuEntry ShowListMenu GetPlayerGender
""".split()


def parse_script(town):
    text = (ROOT / f"res/field/scripts/scripts_{town.lower()}.s").read_text()
    entries = re.findall(r"^\s+ScriptEntry (\w+)", text, re.M)
    blocks, name = {}, None
    for line in text.splitlines():
        label = re.match(r"(\w+):", line)
        if label:
            name = label.group(1)
            blocks[name] = []
        elif name and re.match(r"\s+\w", line):
            blocks[name].append(line.strip())
    return entries, blocks


def reachable(entry, blocks):
    order, seen, todo = list(blocks), set(), [entry]
    while todo:
        name = todo.pop()
        if name in seen or name not in blocks:
            continue
        seen.add(name)
        for command in blocks[name]:
            words = re.findall(r"\w+", command)
            todo += [word for word in words[1:] if word in blocks]
            if words[0] in ("End", "Return", "GoTo"):
                break
        else:
            todo += order[order.index(name) + 1:][:1]
    return seen


def reason_to_stay(event, entries, blocks):
    kind = event["graphics_id"][len("OBJ_EVENT_GFX_"):]
    if kind not in ROLES:
        return "not listed: " + kind
    if event["hidden_flag"] != "0":
        return "story: " + str(event["hidden_flag"])
    if event["trainer_type"] != "TRAINER_TYPE_NONE":
        return "a trainer"
    script, own = event["script"], set()
    if script != 0:
        if not isinstance(script, int) or script > len(entries):
            return f"shared script {script}"
        own = reachable(entries[script - 1], blocks)
    commands = {re.match(r"\S+", command).group() for name in own for command in blocks[name]}
    # A variable may only hold what is shown on the screen.
    if commands - set(TALK) - {"SetVar"}:
        return "does more than talk: " + " ".join(sorted(commands - set(TALK))[:4])
    if any(re.match(r"SetVar (?!VAR_0x80|VAR_RESULT)", command) for name in own for command in blocks[name]):
        return "sets a variable"
    pattern = re.compile(r"\b" + event["id"] + r"\b")
    users = [name for name in blocks if any(pattern.search(command) for command in blocks[name])]
    return "used by " + users[0] if users else None


def moves(event):
    return event["movement_type"].startswith(("MOVEMENT_TYPE_WANDER", "MOVEMENT_TYPE_WALK"))


def townspeople(town):
    """(event index, event, role, leader's index) of who goes home, and why the others don't."""
    entries, blocks = parse_script(town)
    events = json.loads((ROOT / f"res/field/events/events_{town.lower()}.json").read_text())["object_events"]
    reasons = {i: reason_to_stay(event, entries, blocks) for i, event in enumerate(events)}
    leaders = {i: i for i, reason in reasons.items() if reason is None}

    def distance(a, b):
        return max(abs(events[a]["x"] - events[b]["x"]), abs(events[a]["z"] - events[b]["z"]))

    def is_kind(i, kinds):
        return events[i]["graphics_id"][len("OBJ_EVENT_GFX_"):] in kinds

    for i in list(leaders):
        companion = is_kind(i, POKEMON + ["BABY_IN_PRAM"])
        for j in range(len(events)):
            person = is_kind(j, CHILDREN + ADULTS + LATE)
            if j == i or not person or distance(i, j) > (1 if companion else 2) or (not companion and (moves(events[i]) or moves(events[j]))):
                continue
            if companion and j not in leaders:
                reasons[i] = "with " + events[j]["id"][len("LOCALID_"):]
                leaders.pop(i)
                break
            if j in leaders and (companion or j < i):
                leaders[i] = leaders[j]
                break
    people = []
    for i, leader in leaders.items():
        together = [events[j]["graphics_id"][len("OBJ_EVENT_GFX_"):] for j in leaders if leaders[j] == leader]
        role = min((ROLES[kind] for kind in together), key=ORDER.index) if "BABY_IN_PRAM" in together else ROLES[events[leader]["graphics_id"][14:]]
        people.append((i, events[i], role, leader))
    return people, {i: (events[i], reason) for i, reason in reasons.items() if reason is not None}


def home_doors(terrain, town):
    """The town's front doors, or its Pokémon Center's where nobody lives in a house of their own."""
    doors = [(place, to) for place, (zone, to) in terrain.warps.items()
        if zone == "MAP_HEADER_" + town and terrain.behavior(*place) == DOOR and terrain.entrance(*place)[1] == NORTH]
    homes = [place for place, to in doors if re.search("HOUSE|CONDOMINIUMS", to) and not re.search("PLAYER|RIVAL|COUNTERPART|LIGHTHOUSE|WAREHOUSE", to)]
    return sorted(homes) or sorted(place for place, to in doors if "POKECENTER" in to)


def settled(town, event, leader, people):
    together = sum(other == leader for _, _, _, other in people)
    return together > 1 or f"{town}:{event['id'][len('LOCALID_'):]}" in SETTLED


def find_spots(terrain, roads, town, people):
    """Where people meet: pairs [(x, z, direction), (x, z, direction)], then places by the water, then open ground."""
    zone = "MAP_HEADER_" + town
    start = terrain.entrance(*next(place for place, warp in terrain.warps.items() if warp == (zone, zone + "_POKECENTER_1F")
        or (town == "TWINLEAF_TOWN" and warp[0] == zone)))[0]
    reach, todo = {start: 0}, [start]
    for x, z in todo:
        for direction, (dx, dz) in enumerate(STEPS):
            place = (x + dx, z + dz)
            if place not in reach and terrain.zone(*place) == zone and terrain.can_step(x, z, direction) and place not in terrain.people:
                reach[place] = reach[x, z] + 1
                todo.append(place)

    kept = set(terrain.triggers) | roads  # Tiles that must stay free
    for (x, z), event in terrain.people.items():
        wanders = moves(event)
        rx, rz = (max(0, event["movement_range_x"]), max(0, event["movement_range_z"])) if wanders else (0, 0)
        kept |= {(x + dx, z + dz) for dx in range(-rx - 1, rx + 2) for dz in range(-rz - 1, rz + 2)}
    for x, z in terrain.warps:
        kept |= {(x + dx, z + dz) for dx in range(-2, 3) for dz in range(-1, 4)}
    for x, z in terrain.signs:
        kept |= {(x + dx, z + dz) for dx in range(-1, 2) for dz in range(-1, 3)}

    def is_ground(place):
        return place in reach and terrain.behavior(*place) not in (TALL_GRASS, VERY_TALL_GRASS)

    def is_clear(place):
        """Free, and people can pass on every side."""
        return place not in kept and all(is_ground((place[0] + dx, place[1] + dz)) for dx in range(-1, 2) for dz in range(-1, 2))

    busy = [place for place in roads if terrain.zone(*place) == zone] or [start]
    busy += [terrain.entrance(*place)[0] for place, warp in terrain.warps.items() if warp[0] == zone and terrain.entrance(*place)[0]]

    def worth(place):
        """People like to be near where others pass, but not in their way. The rest is chance."""
        x, z = place
        distance = min(abs(x - bx) + abs(z - bz) for bx, bz in busy)
        return abs(distance - 5) + zlib.crc32(f"{town}{x},{z}".encode()) % 100 / 12

    chosen = []

    def choose(places, count, build):
        for place in sorted(places, key=worth):
            if count == 0:
                break
            if all(max(abs(place[0] - x), abs(place[1] - z)) >= 5 for group in chosen for x, z, _ in group):
                chosen.append(build(place))
                count -= 1

    walkers = sum(not settled(town, event, leader, people) for _, event, _, leader in people)
    ground = [place for place in reach if is_ground(place)]
    choose([place for place in ground if is_clear(place) and is_clear((place[0] + 1, place[1]))], walkers // 3 + 1,
        lambda place: [(*place, EAST), (place[0] + 1, place[1], WEST)])
    shores = {}
    for x, z in ground:
        for direction, (dx, dz) in enumerate(STEPS):
            sides = [(x - dx + sx, z - dz + sz) for sx, sz in ((0, 0), (dz, dx), (-dz, -dx))]
            if (x, z) not in kept and terrain.behavior(x + dx, z + dz) in WATER and all(map(is_ground, sides)):
                shores[x, z] = direction
    choose(shores, 2, lambda place: [(*place, shores[place])])
    choose([place for place in ground if is_clear(place)], walkers // 3 + 1, lambda place: [(*place, -1)])
    return chosen


def generate():
    terrain = Terrain()
    roads = {place for road in gen_travellers.ROADS for path in gen_travellers.walks(terrain, road) for place in path}
    lines = ["// Generated by tools/scripts/gen_town_nights.py; do not edit.", "", "static const TownPerson sTownPeople[] = {"]
    spots = []
    for town in TOWNS:
        people, doors = townspeople(town)[0], home_doors(terrain, town)
        for index, event, role, leader in people:
            # The nearest or second nearest door, so that not everybody lives in the same house.
            near = sorted(doors, key=lambda door: abs(door[0] - event["x"]) + abs(door[1] - event["z"]))
            door = near[leader % min(2, len(near))]
            lines.append(f"    {{ MAP_HEADER_{town}, {index}, {leader}, {role}, {str(settled(town, event, leader, people)).upper()}, "
                f"{door[0]}, {door[1]} }}, // {event['id'][len('LOCALID_'):]}")
        for group in find_spots(terrain, roads, town, people):
            for x, z, direction in group:
                name = "SPOT_LOOK_AROUND" if direction < 0 else ("DIR_NORTH", "DIR_SOUTH", "DIR_WEST", "DIR_EAST")[direction]
                spots.append(f"    {{ MAP_HEADER_{town}, {x}, {z}, {name}, {str(len(group) == 2).upper()} }},")
    lines += ["};", "", "// Two that belong together follow each other and face each other.", "static const TownSpot sTownSpots[] = {"]
    return "\n".join(lines + spots + ["};", ""])


def draw(town):
    terrain = Terrain()
    roads = {place for road in gen_travellers.ROADS for path in gen_travellers.walks(terrain, road) for place in path}
    people = townspeople(town)[0]
    spots = {(x, z): "?" if direction < 0 else "^v<>"[direction] for group in find_spots(terrain, roads, town, people) for x, z, direction in group}
    doors = home_doors(terrain, town)
    for row in range(terrain.height // 32):
        for column in range(terrain.width // 32):
            if terrain.zones[row][column] != "MAP_HEADER_" + town:
                continue
            print(f"{town} from {column * 32}, {row * 32}")
            for z in range(row * 32, row * 32 + 32):
                print("".join(spots.get((x, z)) or ("H" if (x, z) in doors else "D" if (x, z) in terrain.warps else "o" if (x, z) in terrain.people
                    else "~" if terrain.behavior(x, z) in WATER else "#" if terrain.tile(x, z) & 0x8000 else "." if (x, z) in roads else " ")
                    for x in range(column * 32, column * 32 + 32)))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="fail if the committed table is out of date")
    parser.add_argument("--list", action="store_true", help="print who stays outside and why")
    parser.add_argument("--spots", metavar="TOWN", help="draw a town's meeting places, such as ETERNA_CITY")
    args = parser.parse_args()
    if args.spots:
        draw(args.spots)
        return 0
    if args.list:
        for town in TOWNS:
            for event, reason in townspeople(town)[1].values():
                if event["graphics_id"][14:] in ROLES:
                    print(f"{town:16} {event['id'][8:]:24} {reason}")
        return 0
    text = generate()
    if args.check:
        return 0 if OUTPUT.read_text() == text else 1
    OUTPUT.write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
