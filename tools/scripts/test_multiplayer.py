#!/usr/bin/env python3
"""Trade between disposable copies of two saves in one installation, then reload both slots.

After the trade both players leave it and start another one, which needs the host to notice that the
partner left. Then one game is killed mid-session: the other must return to its main menu.
"""

import argparse
from contextlib import ExitStack
import json
import os
from pathlib import Path
import select
import shutil
import socket
import subprocess
import tempfile

import scene


CENTER, ROOM = 7, 466
QUIT_SLOT = 12
# (species, personality) after trading Kadabra for Starly, including the evolution.
EXPECTED = {1: [(396, 700), (400, 601)], 2: [(65, 600), (400, 701)]}


class Game:
    choice = 'TRADE'  # Activity to pick when talking to the other player

    def __init__(self, stack, run, env, names, slot):
        self.slot = slot
        self.names = names
        self.phase = 'boot'
        self.countdown = 0
        self.fixture = 0
        self.lock_checked = False
        self.first_loaded = False
        parent, child = socket.socketpair()
        self.pad = stack.enter_context(parent)
        parent.settimeout(60)
        self.stream = stack.enter_context(parent.makefile('rb'))
        log = stack.enter_context((run / f'player{slot}.log').open('w'))
        with child:
            proc = subprocess.Popen(['./main'], cwd=run, pass_fds=(child.fileno(),),
                                    env=dict(env, PLATINUM_STORY_TEST_FD=str(child.fileno())),
                                    stdout=log, stderr=subprocess.STDOUT)
        self.proc = proc
        stack.callback(proc.wait)
        stack.callback(proc.kill)

    def read(self):
        line = self.stream.readline()
        if not line:
            raise RuntimeError(f'game {self.slot} exited during {self.phase}')
        # A restarting game can be cut off in the middle of a line.
        self.state = json.loads(line[line.rindex(b'{"protocol"'):])
        self.app = self.names.get(self.state['app'], '')
        self.field = self.state.get('field') or {}
        self.ui = self.state.get('ui') or {}
        self.frame = self.state['frame']

    def check_party(self):
        party = [(mon[0], mon[4]) for mon in self.state['mons']]
        if party != EXPECTED[self.slot]:
            raise AssertionError(f'wrong party in slot {self.slot}: {party}')

    def action(self, reload):
        if self.app == 'TrainerCaseApp_Main':
            raise AssertionError('selected Greet instead of Trade')
        if self.phase in ('done', 'ready'):
            return ''
        if self.phase == 'orphan':
            # The error screen, then the restarted game's main menu.
            if self.app == 'MainMenu_Main' and self.ui.get('name') == 'save_slots':
                self.phase = 'done'
                return ''
            return 'a' if self.frame % 20 == 0 else ''
        if self.phase == 'boot':
            if self.app == 'MainMenu_Main':
                if self.ui.get('name') != 'save_slots' or self.frame % 8:
                    return ''
                if self.slot == 2 and not reload and not self.lock_checked:
                    # Wait for the first game to claim slot 1, then attempt the same slot.
                    if not self.first_loaded or not self.ui['detail'] & 1:
                        return ''
                    self.lock_checked = True
                    return 'a'
                return 'a' if self.ui['cursor'] == self.slot - 1 else 'down'
            if reload and self.field:
                self.check_party()
                self.phase = 'done'
                return ''
            if not (self.field.get('map') == CENTER and self.field['x'] == 7 and self.field['z'] == 6
                    and scene.field_ready(self.state)):
                return ('b' if 'Journal' in self.app else 'a') if self.frame % 8 == 0 else ''
            self.fixture = 5 + self.slot
            self.phase = 'counter'
            self.countdown = self.frame + 4

        if self.phase == 'counter':
            if self.frame < self.countdown:
                return 'up'
            if self.field.get('map') != ROOM:
                return 'a' if self.frame % 12 == 0 else ''
            self.phase = 'room'
            self.countdown = self.frame + 240

        if self.phase in ('room', 'again') and self.frame < self.countdown:
            return ''

        if self.ui.get('name') == 'trade' and self.ui['state']:
            if self.phase == 'again':
                self.phase = 'ready'
                return ''
            if self.phase == 'leave':
                if self.frame % 9:
                    return ''
                return 'a' if self.ui['cursor'] == QUIT_SLOT else 'b'
            if self.ui['detail'] == 1:
                self.check_party()
                self.phase = 'leave'
                return 'b' if self.frame % 9 == 0 else ''
            if self.phase == 'room':
                self.phase = 'offer'
                self.countdown = self.frame + 16
            if self.frame < self.countdown:
                return 'x'

        if self.phase == 'leave' and self.field.get('map') == ROOM:
            self.phase = 'again'
            self.countdown = self.frame + 120
            return ''

        if self.field.get('map') == ROOM and scene.field_ready(self.state):
            if self.slot == 2 or not self.field.get('union_partner'):
                return ''
            # In a two-player room the first visitor wanders near (4,12).
            x, z = self.field['x'], self.field['z']
            _, tx, tz, *_ = next(obj for obj in self.field['objects'] if obj[0] == 1)
            if z == 14:
                return 'up'
            direction = ('left' if x > tx else 'right') if x != tx else ('up' if z > tz else 'down')
            if abs(tx - x) + abs(tz - z) == 1 and self.field['dir'] == ['up', 'down', 'left', 'right'].index(direction):
                return 'a' if self.frame % 8 == 0 else ''
            return direction

        if self.app == 'TradeRoom_Main' and self.ui.get('name') != 'trade':
            # Connecting needs no input. An A landing as the party screen opens would offer the first
            # Pokémon again and trade it back.
            return ''
        if self.frame % 9:
            return ''
        menu = self.state.get('menu')
        if self.slot == 1 and not menu and self.phase in ('room', 'again'):
            # The activity menu accepts A one frame before its first cursor snapshot.
            return ''
        choices = [choice.upper() for choice in menu['choices']] if menu else []
        if self.choice in choices and menu['cursor'] != choices.index(self.choice):
            return 'down'
        return 'a'

    def advance(self, reload):
        key = self.action(reload)
        os.write(self.pad.fileno(), f'{scene.PAD.get(key, 0)} -1 -1 {self.fixture} 0\n'.encode())
        self.fixture = 0


def play(run, env, names, reload=False):
    with ExitStack() as stack:
        games = [Game(stack, run, env, names, i) for i in (1, 2)]
        # Either peer can wait for the other during synchronization and saving.
        # Service each controller independently instead of forcing lockstep.
        pads = {game.pad: game for game in games}
        for _ in range(90000):
            ready, _, _ = select.select(list(pads), [], [], 40)
            if not ready:
                break
            for pad in ready:
                game = pads[pad]
                game.read()
                games[1].first_loaded = games[0].phase != 'boot'
                game.advance(reload)
            if all(game.phase == 'ready' for game in games):
                pads.pop(games[1].pad)
                games[1].proc.kill()
                games[1].proc.wait()
                games[1].phase = 'done'
                games[0].phase = 'orphan'
                # Its last frame was already answered, so the loop goes on with the next one.
            if all(game.phase == 'done' for game in games):
                return
        raise RuntimeError('timed out: ' + str([(g.phase, g.app, g.ui, g.state['text']) for g in games]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=scene.ROOT / 'build_linux')
    parser.add_argument('--saves', nargs=2, default=('1', '2'))
    args = parser.parse_args()
    build = args.build.resolve()
    runtime = build / 'pokeplatinum'
    names = scene.app_names(build / 'main')
    if not names:
        parser.error('requires a build with -Dautoplay_tests=true')
    saves = [scene.resolve_save(spec, runtime) for spec in args.saves]
    setup = scene.build_parser().parse_args(['--map', '7:7:6', '--set', 'sim.LAN.Mode=1',
        '--set', 'sim.Diagnostics.StallWatchdogSeconds=0', '--set', 'sim.General.InternalResolutionScale=1',
        '--set', 'sim.General.MacAddr=98E255000001', '--set', 'sim.General.WindowWidth=512',
        '--set', 'sim.General.WindowHeight=384'])
    with tempfile.TemporaryDirectory(prefix='platinum-trade-') as tmp:
        run = Path(tmp)
        inis = scene.build_ini(setup, runtime)
        inis['sim_config.ini']['General']['CapFrameRate'] = 'false'
        scene.prepare_run_dir(run, runtime, build / 'main', saves[0], inis)
        shutil.copy2(saves[1], run / 'save2.bin')
        play(run, dict(scene.game_env(setup), PLATINUM_TRADE_TRIAL='1'), names)
        setup.map = None
        play(run, scene.game_env(setup), names, reload=True)
    print('Save locking, Union Room trading, leaving, a second session, a lost partner and reload passed')


if __name__ == '__main__':
    main()
