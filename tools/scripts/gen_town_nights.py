#!/usr/bin/env python3
"""Generate the list of townspeople who go home at night (the Towns sleep at night setting).

Someone is on it only if nothing can depend on them: no flag hides them, they do nothing but talk, and no other script of the town
refers to them. Writes src/port/gameplay/town_nights_data.h; --check only compares, --list explains who stays outside.
"""

import argparse
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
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


def generate():
    lines = ["// Generated by tools/scripts/gen_town_nights.py; do not edit.", "", "static const TownPerson sTownPeople[] = {"]
    for town in TOWNS:
        for index, event, role, leader in townspeople(town)[0]:
            lines.append(f"    {{ MAP_HEADER_{town}, {index}, {leader}, {role} }}, // {event['id'][len('LOCALID_'):]}")
    return "\n".join(lines + ["};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="fail if the committed table is out of date")
    parser.add_argument("--list", action="store_true", help="print who stays outside and why")
    args = parser.parse_args()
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
