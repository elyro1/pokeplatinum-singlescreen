#!/usr/bin/env python3
"""Send broken packets to a running game, as another player could, and check that it neither crashes nor hangs.

Needs a build with the test bridge; `make linux-asan` with -Dautoplay_tests=true finds the bugs that don't crash.
Each scenario goes to a screen that talks to other players, then starts src/port/debug/link_fuzz.c. --play goes through
the same screen without broken packets instead, to check that the checks let normal play through.
"""

import argparse
from collections import Counter
from contextlib import ExitStack
import json
import math
import os
from pathlib import Path
import re
import select
import shutil
import socket
import subprocess
import sys
import tempfile
import time

import scene
import test_multiplayer


FUZZ_ON, FUZZ_OFF, SUPPLIES = 8, 9, 10
UP = 0


# Reads of the DS code past the end of a file or just after a free, which any run shows
KNOWN = ('NNS_G2dGetUnpackedPaletteData', 'Ascii_CopyToTerminator', 'poketch')


class Stuck(Exception):
    pass


class Restarted(Exception):
    """The game showed its communication error and started again."""


class Game:
    """One game under the test bridge. step() sends one frame of input and reads the next snapshot."""

    def __init__(self, run, env, names, out, label='game'):
        self.run, self.names, self.out, self.label = run, names, out, label
        parent, child = socket.socketpair()
        self.pad = parent
        parent.settimeout(90)
        self.log_path = out / f'{label}.log'
        with child, self.log_path.open('w') as log:
            self.proc = subprocess.Popen(['./main'], cwd=run, pass_fds=(child.fileno(),), stdout=log,
                                         stderr=subprocess.STDOUT, env=dict(env, PLATINUM_STORY_TEST_FD=str(child.fileno())))
        self.stream = parent.makefile('rb')
        self.fixture = 0
        self.want_shot = None
        self.pending_shot = None
        self.apps = []
        self.frame = 0
        self.read()

    def read(self):
        try:
            line = self.stream.readline()
        except TimeoutError:
            raise Stuck(f'{self.label}: no answer for 90 s in {self.apps[-1:]}') from None
        if not line:
            raise Stuck(f'{self.label}: exited with {self.proc.wait()} in {self.apps[-1:]}')
        self.state = json.loads(line[line.rindex(b'{"protocol"'):])
        self.frame, before = self.state['frame'], self.frame
        if self.frame < before:
            raise Restarted
        self.app = self.names.get(self.state['app'], '')
        self.field = self.state.get('field') or {}
        self.menu = self.state.get('menu')
        self.text = self.state.get('text') or ''
        self.link = self.state['link']
        if not self.apps or self.apps[-1] != self.app:
            self.apps.append(self.app)
        ppm = self.run / 'story-test.ppm'
        if self.pending_shot and ppm.exists():
            scene.ppm_to_png(ppm, self.out / f'{self.label}-{self.pending_shot}.png')
            ppm.unlink()
            self.pending_shot = None

    def write(self, key='', touch=(-1, -1)):
        bits = 0
        for name in key.split('+') if key else ():
            bits |= scene.PAD[name]
        shot = 0
        if self.want_shot and not self.pending_shot:
            self.pending_shot, self.want_shot, shot = self.want_shot, None, 1
        os.write(self.pad.fileno(), f'{bits} {touch[0]} {touch[1]} {self.fixture} {shot}\n'.encode())
        self.fixture = 0

    def step(self, key='', touch=(-1, -1)):
        self.write(key, touch)
        self.read()

    def shot(self, name):
        self.want_shot = name

    def close(self):
        self.proc.kill()  # The game ignores SIGTERM
        self.proc.wait()
        self.stream.close()
        self.pad.close()


class Scenario:
    """Where to start, and what to press there. press() is called every frame once the player stands on `start`."""

    start = None  # header, x, z
    facing = 'up'
    choices = ()  # Menu entries to pick, by the words in them; the first entry otherwise
    limit = 60  # --play: seconds. The dance follows its music in real time, so frames don't measure it
    sets = ()
    env = {}
    solo = False  # Only for --play

    def press(self, g):
        if g.menu:
            if g.frame % 10:
                return ''
            entries = [entry.upper() for entry in g.menu['choices']]
            for choice in self.choices:
                if choice in entries:
                    return 'a' if g.menu['cursor'] == entries.index(choice) else 'down'
            return 'a'
        return 'a' if g.frame % 12 == 0 else ''

    def ready(self, g):
        """Broken packets start here."""
        return g.link['commands'] > 0

    def inside(self, g):
        return g.link['commands'] > 0

    def done(self, g, entered):
        """--play: back in the field after the screen."""
        return entered and scene.field_ready(g.state)


class Poffin(Scenario):
    """Solo Poffin cooking. It calls the handlers without a session, so it takes no broken packets."""
    solo = True
    start = 116, 5, 11
    choices = ('NO', 'ALONE')

    def inside(self, g):
        return 'Poffin' in g.app

    def press(self, g):
        if 'PoffinCooking' in g.app or 'ov' in g.app.lower():
            # Stir along the pot's edge
            angle = g.frame / 10
            if g.frame % 40 < 34:
                return int(128 + 45 * math.cos(angle)), int(100 + 45 * math.sin(angle))
        return super().press(g)


class Contest(Scenario):
    """Official contest, normal rank: the player's game is the host of the computer contestants, without a session."""
    solo = True
    start = 117, 16, 5
    limit = 400

    def press(self, g):
        if 'Acting' in g.app and g.frame % 72 == 36:
            return ('right', 'down', 'left', 'up')[g.frame // 72 % 4]  # Moves can't be used twice in a row
        return super().press(g)

    def inside(self, g):
        return 'Competition' in g.app  # The solo contest calls the handlers without a session

    def done(self, g, entered):
        return entered and g.field.get('map') == 117 and scene.field_ready(g.state)


class Underground(Scenario):
    start = 3, 174, 752
    env = {'PLATINUM_DEBUG_TRAP': '19'}  # Goes down through the Explorer Kit

    def press(self, g):
        if g.field.get('map') == 2 and not g.menu:
            # Wander, use the radar and dig
            turn = g.frame // 40
            if turn % 6 == 5:
                return 'a' if g.frame % 12 == 0 else ''
            return ('down', 'left', 'up', 'right', 'down')[turn * 7 % 5]
        return super().press(g)

    def ready(self, g):
        return g.field.get('map') == 2

    def done(self, g, entered):
        return False


# Union Room activities, by their menu entry
LINKED = {'greet': 'GREET', 'draw': 'DRAW', 'battle': 'BATTLE', 'trade': 'TRADE', 'records': 'RECORDS', 'spin': 'SPIN'}
SANITIZER_ENV = {'PLATINUM_ASAN_HEAP': '1', 'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=0:handle_abort=1',
                 'UBSAN_OPTIONS': 'print_stacktrace=0'}
SCENARIOS = {'poffin': Poffin, 'contest': Contest, 'underground': Underground}


class Linked(test_multiplayer.Game):
    """One of two games that meet in the Union Room and start `choice` there."""

    def __init__(self, stack, run, env, names, slot, choice):
        self.choice = choice
        super().__init__(stack, run, env, names, slot)
        self.began = None  # Frame on which the activity's screen opened
        self.quiet = None  # Frame since which the player is free again
        self.drawing = None  # Frame on which the drawing screen opened
        self.last = None
        self.picked = set()
        self.shot = 0
        self.shots = []

    def action(self, reload):
        in_room = self.phase == 'room' and self.frame >= self.countdown
        walking = self.app == 'FieldMap_Main' or not self.app
        text = self.state.get('text') or ''
        if in_room and self.began is None and self.choice != 'TRADE' and (not walking or 'started' in text or 'Starting the' in text):
            self.began = self.frame
        elif in_room and self.began is None and self.choice == 'TRADE' and self.app == 'TradeRoom_Main':
            self.began = self.frame
        if self.began is None or self.choice == 'TRADE':
            return super().action(reload)
        if self.field.get('map') == test_multiplayer.ROOM and scene.field_ready(self.state):
            self.quiet = self.quiet or self.frame
            return ''
        self.quiet = None
        menu = self.state.get('menu')
        if menu and 'CANCEL' in menu['choices'] and 'GREET' in menu['choices']:
            return '' if self.frame % 12 else 'a' if menu['cursor'] == len(menu['choices']) - 1 else 'down'
        return self.press()

    def pick_party(self, menu):
        """Two Pokémon for a battle, the Egg for a Spin Trade."""
        if self.frame % 12:
            return ''
        cursor = self.ui['cursor']
        if menu:
            pick = next((i for i, choice in enumerate(menu['choices']) if choice.upper() in ('ENTER', 'CONFIRM')), None)
            if pick is None:
                return 'b'
            if menu['cursor'] != pick:
                return 'down'
            self.picked.add(cursor)
            return 'a'
        wanted = {'BATTLE': (0, 1), 'SPIN': (2,)}.get(self.choice, ())
        goal = next((slot for slot in wanted if slot not in self.picked), 6)  # 6 is the confirm button
        if cursor == goal:
            return 'a'
        return 'right' if goal == 1 and cursor == 0 else 'down'

    def press(self):
        """Play the activity: draw, attack, spin and so on."""
        menu, turn = self.state.get('menu'), self.frame // 60
        if self.app == 'PartyMenu_Main' and self.ui.get('name') == 'party':
            return self.pick_party(menu)
        if self.app == 'TrainerCaseApp_Main':
            return 'b' if self.frame % 24 == 0 else ''
        if self.app == 'ApplicationMain_Battle' and 'no energy left' in (self.state.get('text') or ''):
            return {0: 'b', 24: 'right', 48: 'a', 72: 'a'}.get(self.frame % 96, '')  # Send out the second one
        if menu:
            return 'a' if self.frame % 12 == 0 else ''
        if turn % 9 == 8 and self.choice != 'BATTLE':
            return ('up', 'down', 'left', 'right')[turn // 9 % 4] if self.frame % 20 == 0 else ''
        return 'a' if self.frame % 12 == 0 else ''

    def advance(self, reload):
        key = self.action(reload)
        touch = -1, -1
        if self.choice == 'DRAW' and self.began:
            # Both must be there before one leaves, and the dialogs until then need A.
            if self.app == 'ov58_021D0F08':
                self.drawing = self.drawing or self.frame
            since = self.frame - self.drawing if self.drawing else -1
            if 0 <= since < 900 and self.frame % 60 < 50:
                angle = self.frame / 15 + self.slot
                touch, key = (int(128 + 60 * math.cos(angle)), int(76 + 40 * math.sin(angle))), ''
            elif since >= 900 and since % 240 < 4:
                touch = 224, 170  # The button to leave
            elif since >= 900 and 120 <= since % 240 < 124:
                touch = 224, 62  # Yes
        os.write(self.pad.fileno(), f'{scene.PAD.get(key, 0)} {touch[0]} {touch[1]} {self.fixture} {self.shot}\n'.encode())
        self.fixture = self.shot = 0


def linked(choice, seed, args, names, runtime, out, label):
    """Two games in one Union Room. One of them gets broken packets once `choice` is running, unless --play."""
    setup = scene.build_parser().parse_args(['--map', '7:7:6', '--clock', '14:00'] + [part for s in (
        'sim.LAN.Mode=1', 'sim.Diagnostics.StallWatchdogSeconds=0', 'sim.General.InternalResolutionScale=1',
        'sim.General.MacAddr=98E255000001', 'sim.General.WindowWidth=512', 'sim.General.WindowHeight=384',
        'prj.General.EnableAsserts=false', *args.set) for part in ('--set', s)])
    env = dict(scene.game_env(setup), PLATINUM_TRADE_TRIAL='egg' if choice == 'SPIN' else '1', PLATINUM_LINK_FUZZ=f'{seed}:{args.rate}', **SANITIZER_ENV)
    target = seed % 2  # The host is the one that opened the room first
    result, failed = None, False
    with tempfile.TemporaryDirectory(prefix='platinum-link-') as tmp, ExitStack() as stack:
        run = Path(tmp)
        inis = scene.build_ini(setup, runtime)
        # Uncapped, one player can be done drawing before the invitation's last packets reach the other.
        inis['sim_config.ini']['General']['CapFrameRate'] = str(args.real_speed or choice == 'DRAW' and args.play).lower()
        saves = [scene.resolve_save(spec, runtime) for spec in ('1', '2')]
        scene.prepare_run_dir(run, runtime, args.build / 'main', saves[0], inis)
        shutil.copy2(saves[1], run / 'save2.bin')
        games = [Linked(stack, run, env, names, i, choice) for i in (1, 2)]
        pads = {game.pad: game for game in games}
        began = time.monotonic()
        fuzzing = None
        try:
            while result is None:
                if time.monotonic() - began > args.limit:
                    raise Stuck('timed out: ' + '; '.join(f'{g.slot} {g.phase} {g.app} {g.state["text"][:60]!r}' for g in games))
                ready, _, _ = select.select(list(pads), [], [], 40)
                if not ready:
                    raise Stuck('no answer for 40 s')
                for pad in ready:
                    game = pads[pad]
                    before = getattr(game, 'frame', 0)
                    game.read()
                    if game.frame < before:
                        raise Restarted
                    games[1].first_loaded = games[0].phase != 'boot'
                    now = game.app, game.field.get('map'), str(game.state.get('menu')), game.state.get('text')
                    if args.verbose and now != game.last:
                        print(f'  {game.slot}: {game.frame} {" | ".join(map(str, now))[:200]}', flush=True)
                    if now != game.last or game.frame % 400 == 0:
                        game.last = now
                    if game.began and (game.frame - game.began) % args.shot_every == 10 and game is games[target]:
                        game.shot = 1
                        game.shots.append(game.frame)
                    game.advance(False)
                    ppm = run / 'story-test.ppm'
                    if ppm.exists() and games[target].shots:
                        try:
                            scene.ppm_to_png(ppm, out / f'{label}-{games[target].shots[-1]:06d}.png')
                            ppm.unlink()
                        except (ValueError, OSError):
                            pass  # Still being written
                victim = games[target]
                if args.play:
                    if all(g.quiet and g.frame - g.quiet > 200 for g in games) or (choice == 'TRADE' and all(g.phase == 'ready' for g in games)):
                        result = f'finished after {victim.frame - victim.began} frames'
                elif fuzzing is None:
                    if victim.began and victim.frame - victim.began >= args.delay:
                        victim.fixture, fuzzing = FUZZ_ON, victim.frame
                elif victim.frame - fuzzing > args.frames:
                    link = victim.state['link']
                    result = f'{link["sent"]} packets in {args.frames} frames, {link["rejected"]} rejected'
        except Restarted:
            result, failed = f'game {game.slot} restarted', args.play
        except (Stuck, RuntimeError, AssertionError) as e:
            result, failed = f'FAILED: {e} (victim is {target + 1})', True
        finally:
            for game in games:
                game.proc.kill()
                game.proc.wait()
            for log in run.glob('player*.log'):
                shutil.copy2(log, out / f'{label}-{log.name}')
    return result, failed, [out / f'{label}-player{i}.log' for i in (1, 2)]


def boot(g, scenario):
    header, x, z = scenario.start
    while not (g.field.get('map') == header and (g.field['x'], g.field['z']) == (x, z) and scene.field_ready(g.state)):
        if g.frame > 6000:
            raise Stuck(f'{g.label}: no start on {scenario.start}: {g.app} {g.field.get("map")} {g.field.get("x")},{g.field.get("z")} {g.text[:80]!r}')
        g.step(('b' if 'Journal' in g.app else 'a') if g.frame % 10 == 0 and not g.field else '')
    g.fixture = SUPPLIES
    for _ in range(12):
        g.step(scenario.facing)
    for _ in range(10):
        g.step()


def play(g, scenario, args):
    """--play: until the screen is finished, with a shot every few seconds."""
    start, entered, last = g.frame, False, None
    began = time.monotonic()
    while time.monotonic() - began < scenario.limit:
        now = (g.app, g.field.get('map'), g.text)
        if now != last and args.verbose:
            print(f'  {g.frame} {g.app} map {g.field.get("map")} link {g.link} {g.text[:90]!r}', flush=True)
            last = now
        entered = entered or scenario.inside(g)
        if (g.frame - start) % args.shot_every == 0:
            g.shot(f'{g.frame:06d}')
        if scenario.done(g, entered):
            return f'finished after {g.frame - start} frames'
        key = scenario.press(g)
        g.step(*(('', key) if isinstance(key, tuple) else (key,)))
    if type(scenario).done is Scenario.done:
        raise Stuck(f'{g.label}: not back in the field after {scenario.limit} s: {g.app} {g.text[:80]!r}')
    return f'ran {g.frame - start} frames'


def fuzz(g, scenario, args):
    start = g.frame
    while not scenario.ready(g):
        if g.frame - start > 2500:
            raise Stuck(f'{g.label}: never got to the screen: {g.app} {g.text[:80]!r}')
        g.step(scenario.press(g) if not isinstance(scenario.press(g), tuple) else '')
    for _ in range(args.delay):
        key = scenario.press(g)
        g.step(*(('', key) if isinstance(key, tuple) else (key,)))
    g.fixture = FUZZ_ON
    start, first = g.frame, g.link['sent']
    while g.frame - start < args.frames:
        if (g.frame - start) % args.shot_every == 0:
            g.shot(f'{g.frame:06d}')
        key = scenario.press(g)
        g.step(*(('', key) if isinstance(key, tuple) else (key,)))
        if g.link['commands'] == 0 and scene.field_ready(g.state):
            break  # The session is over
    return f'{g.link["sent"] - first} packets in {g.frame - start} frames, {g.link["rejected"]} rejected'


def session_errors(log):
    """Who wanted to end the session, outside of the packets themselves, and how often."""
    found = Counter()
    for part in log.split('[link-fuzz] error screen: ')[1:]:
        frames = re.findall(r'#\d+ 0x\w+ in (\w+) \S*?([\w.]+:\d+)', part[:4000])
        names = [f'{name} {line}' for name, line in frames if name not in ('LinkFuzz_ErrorScreen', 'sub_020363BC', 'CommSys_RejectPacket')]
        found[part.split('\n')[0] + ': ' + ' < '.join(names[:4])] += 1
    return found


def findings(log):
    """Sanitizer errors as (kind, first game frames, the packet before it)."""
    found, packet = {}, ''
    lines = log.read_text(errors='replace').splitlines()
    for i, line in enumerate(lines):
        if line.startswith('[link-fuzz] #'):
            packet = line
        m = re.search(r'ERROR: AddressSanitizer:? (\S+)', line) or re.search(r'(runtime error: .*)', line)
        if not m:
            continue
        if 'runtime error' in line:
            where = line.split(': runtime')[0]
            kind = re.sub(r'-?\d+|0x[0-9a-f]+', 'N', m.group(1))
        else:
            frames = [re.sub(r'^\s*#\d+ 0x\w+ in ', '', l) for l in lines[i + 1:i + 14] if re.match(r'\s*#\d+ 0x', l)]
            where = ' < '.join(f.rsplit('/', 1)[0].split(' ')[0] + ' ' + f.rsplit('/', 1)[-1] for f in frames[:4])
            kind = m.group(1)
        found.setdefault((kind, where), packet)
    return found


def report(log, args):
    """Print the sanitizer errors after the first broken packet; TRUE if there are any."""
    failed = False
    for reason, count in session_errors(log.read_text(errors='replace')).items():
        print(f'  {count}x {reason}')
    # What shows up before the first broken packet isn't about packets: bugs of the DS game, mostly.
    for (kind, where), packet in findings(log).items():
        if not args.all and (not packet or any(word in where for word in KNOWN)):
            continue
        asan = 'runtime error' not in kind
        failed |= asan
        if asan or args.all:
            print(f'  {"ASan" if asan else "UBSan"} {kind}\n    {where}\n    {packet[:200]}')
    return failed


def alone(name, seed, args, names, runtime, out, label):
    """One game, on a screen that a single player can open."""
    failed = False
    scenario = SCENARIOS[name]()
    sets = ['prj.General.EnableAsserts=false', 'sim.General.InternalResolutionScale=1', 'sim.Diagnostics.StallWatchdogSeconds=0',
            *scenario.sets, *args.set]
    setup = scene.build_parser().parse_args(['--map', ':'.join(map(str, scenario.start)), '--clock', '14:00']
                                            + [part for s in sets for part in ('--set', s)])
    env = dict(scene.game_env(setup), **scenario.env, PLATINUM_LINK_FUZZ=f'{seed}:{args.rate}', **SANITIZER_ENV)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='platinum-link-') as tmp:
        run = Path(tmp)
        inis = scene.build_ini(setup, runtime)
        inis['sim_config.ini']['General']['CapFrameRate'] = 'false'
        scene.prepare_run_dir(run, runtime, args.build / 'main', scene.resolve_save(args.save, runtime), inis)
        g = Game(run, env, names, out, label)
        try:
            boot(g, scenario)
            result = (play if args.play else fuzz)(g, scenario, args)
        except Restarted:
            log = g.log_path.read_text(errors='replace')
            result = f'restarted after {log.count("[link-fuzz] #")} packets'
            failed = args.play
        except Stuck as e:
            result, failed = f'FAILED: {e}', True
        finally:
            g.close()
        if (run / 'log.txt').exists():
            shutil.copy2(run / 'log.txt', out / f'{label}-log.txt')
    return result, failed, [g.log_path]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('scenario', nargs='+', choices=[*SCENARIOS, *LINKED])
    p.add_argument('--build', type=Path, default=scene.ROOT / 'build_linux_asan', help='executable to run (default: build_linux_asan)')
    p.add_argument('--assets', type=Path, default=scene.ROOT / 'build_linux', help='build with the extracted assets and the save')
    p.add_argument('--save', default='1')
    p.add_argument('--play', action='store_true', help='play through without broken packets')
    p.add_argument('--seeds', type=int, nargs='+', default=[1])
    p.add_argument('--rate', type=int, default=2, help='packets per frame')
    p.add_argument('--frames', type=int, default=2000, help='frames with broken packets')
    p.add_argument('--delay', type=int, default=300, help='normal frames before that, to learn real packets')
    p.add_argument('--shot-every', type=int, default=1000)
    p.add_argument('--limit', type=int, default=75, help='seconds for a run of two linked games (default: 75)')
    p.add_argument('--real-speed', action='store_true', help='two linked games at normal speed; needs a higher --limit')
    p.add_argument('--set', action='append', default=[], help='like scene.py')
    p.add_argument('--out', type=Path, help='logs and screenshots (default: a temporary directory)')
    p.add_argument('--all', action='store_true', help='also list UBSan reports and errors before the first packet')
    p.add_argument('--verbose', action='store_true')
    args = p.parse_args()

    solo = [name for name in args.scenario if name in SCENARIOS and SCENARIOS[name].solo]
    if solo and not args.play:
        p.error(f'{", ".join(solo)}: no link to send packets to, use --play')
    names = scene.app_names(args.build / 'main')
    if not names:
        p.error(f'{args.build} needs -Dautoplay_tests=true')
    runtime = args.assets.resolve() / 'pokeplatinum'
    out = args.out or Path(tempfile.mkdtemp(prefix='link-packets-'))
    out.mkdir(parents=True, exist_ok=True)
    failed = False

    for name in args.scenario:
        for seed in args.seeds if not args.play else [0]:
            label = f'{name}-play' if args.play else f'{name}-{seed}'
            began = time.monotonic()
            if name in LINKED:
                result, bad, logs = linked(LINKED[name], seed, args, names, runtime, out, label)
            else:
                result, bad, logs = alone(name, seed, args, names, runtime, out, label)
            failed |= bad
            print(f'{label}: {result} ({time.monotonic() - began:.0f} s)')
            for log in logs:
                failed |= report(log, args)
    print(f'logs: {out}')
    return failed


if __name__ == '__main__':
    sys.exit(main())
