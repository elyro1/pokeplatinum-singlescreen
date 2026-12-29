#!/usr/bin/env python3
"""Play from the Beacon Badge through Victory Road and the Pokémon League."""
from functools import partial

from bag_controls import BagControls
from eighth_gym import Controller as EighthGym, events
from first_gym import BOULDER, DIRECTIONS, DOWN, LEFT, RIGHT, ROCK_SMASH, UP, StoryFailure, main


ELITE_FOUR = ('aaron', 'bertha', 'flint', 'lucian')


class Controller(BagControls, EighthGym):
    max_frames = 3200000
    timeout = 36000
    target = 'Pokémon League championship'
    final_checkpoint = 'cynthia'
    checkpoints = EighthGym.checkpoints + [EighthGym.final_checkpoint, 'waterfall', 'route-223',
                                         'victory-road-2f', 'victory-road-b1f', 'victory-road-falls',
                                         'victory-road-exit', 'league-rival', *ELITE_FOUR]

    def chapters(self):
        return super().chapters() + [(name, self.after_icicle_badge(chapter)) for name, chapter in [
            ('waterfall', self.waterfall),
            ('route-223', self.route_223),
            ('victory-road-2f', self.upper_floor),
            ('victory-road-b1f', self.strength_puzzle),
            ('victory-road-falls', self.underground_lake),
            ('victory-road-exit', self.exit_cave),
            ('league-rival', self.rival),
            *((name, partial(self.elite_member, name)) for name in ELITE_FOUR),
            ('cynthia', self.champion),
        ]]

    def waterfall(self):
        if self.s['badges'] != 255 or self.flag('FLAG_GAME_COMPLETED'):
            raise StoryFailure('expected eight badges before the first League victory')
        for room in (3, 2, 1):
            door = events(f'SUNYSHORE_CITY_GYM_ROOM_{room}')['warp_events'][0]
            yield from self.clear_sunyshore_room({(door['x'], door['z'] - 1)})
            yield from self.take_warp(0)
        yield from self.travel(869, 751, 'cross to the central walkway')
        yield from self.travel(869, 763, 'leave the walkway')
        yield from self.travel(855, 763, 'reach the market')
        yield from self.heal('SUNYSHORE_CITY')
        yield from self.travel(855, 743, 'meet Jasmine and the rival')
        yield from self.wait(lambda: self.idle() and self.flag('FLAG_RECEIVED_SUNYSHORE_CITY_HM07'),
                             'receive Waterfall from Jasmine', progress=True)
        yield from self.save('waterfall')

    def cascade(self, x, z):
        yield from self.travel(x, z, 'approach waterfall')
        yield from self.examine(x, z, UP, 'use Waterfall')
        yield from self.wait(lambda: self.idle() and self.s['field']['z'] < z - 1, 'climb waterfall', progress=True)

    def route_223(self):
        self.surf = True
        yield from self.travel(849, 658, 'surf north along Route 223')
        yield from self.travel(843, 638, 'cross the island')
        yield from self.cascade(847, 605)
        yield from self.warp('POKEMON_LEAGUE_SOUTH_POKECENTER_1F')
        yield from self.examine(8, 6, UP, 'ask the nurse to heal')
        yield from self.wait(self.idle, 'heal before Victory Road')
        yield from self.warp('POKEMON_LEAGUE')
        yield from self.save('route-223')

    def upper_floor(self):
        yield from self.warp('VICTORY_ROAD_1F')
        yield from self.walk(33, 62, 'cross the entrance bridges')
        yield from self.walk(36, 48, 'reach the eastern cliff')
        yield from self.walk(36, 53, 'descend the eastern cliff')
        yield from self.walk(13, 56, 'pass under the bridges')
        yield from self.take_warp(0, 'climb to 2F')
        yield from self.save('victory-road-2f')

    def obstacle(self, x, z, direction, script=BOULDER):
        dx, dz, _ = next(step for step in DIRECTIONS if step[2] == direction)
        yield from self.walk(x - dx, z - dz, f'line up behind obstacle at {x},{z}')
        obj = next((o for o in self.s['field']['objects'] if o[1:4] == [x, z, script]), None)
        if not obj:
            raise StoryFailure(f'missing obstacle at {x},{z}')
        yield from self.clear_obstacle(obj, direction)
        if script == BOULDER and not any(o[:3] == [obj[0], x + dx, z + dz] for o in self.s['field']['objects']):
            raise StoryFailure(f'boulder at {x},{z} did not move as expected')

    def strength_puzzle(self):
        yield from self.obstacle(16, 19, DOWN, ROCK_SMASH)
        yield from self.obstacle(17, 28, DOWN)
        yield from self.obstacle(16, 28, LEFT)
        for z in range(29, 32):
            yield from self.obstacle(16, z, DOWN)
        # Push south to reach the side passage, smash the rock from the west,
        # then push the same boulder back north to open the eastern passage.
        yield from self.obstacle(5, 32, DOWN)
        yield from self.obstacle(5, 34, RIGHT, ROCK_SMASH)
        yield from self.obstacle(5, 33, UP)
        yield from self.obstacle(9, 36, DOWN, ROCK_SMASH)
        yield from self.obstacle(23, 37, RIGHT)
        yield from self.take_warp(1, 'descend to the upper bridge')
        yield from self.take_warp(2, 'cross the bridge and descend to B1F')
        yield from self.save('victory-road-b1f')

    def underground_lake(self):
        self.surf = True
        yield from self.travel(16, 35, 'reach the underground lake')
        yield from self.travel(21, 24, 'surf around the trainers')
        yield from self.cascade(25, 11)
        yield from self.travel(4, 5, 'cross the northern islands')
        yield from self.take_warp(2, 'return to 1F')
        yield from self.save('victory-road-falls')

    def exit_cave(self):
        yield from self.take_warp(8, 'climb to the northern exit')
        yield from self.save('victory-road-exit')

    def league_heal(self):
        yield from self.examine(4, 3, UP, 'speak to the League nurse')
        yield from self.wait(self.idle, 'heal at the Pokémon League')
        if any(mon[2] != mon[3] for mon in self.s['mons'] if not mon[5]):
            raise StoryFailure('League nurse did not heal the party')

    def rival(self):
        self.surf = True
        yield from self.cascade(847, 570)
        yield from self.warp('POKEMON_LEAGUE_NORTH_POKECENTER_1F')
        yield from self.league_heal()
        before = self.s['battles']
        yield from self.walk(11, 4, 'approach the League entrance')
        yield from self.wait(lambda: self.idle() and self.var('VAR_RIVAL_BEAT_SUNYSHORE_GYM') == 1,
                             'defeat the rival at the League', progress=True)
        if self.s['battles'] != before + 1:
            raise StoryFailure('missing League rival battle')
        yield from self.league_heal()
        yield from self.talk(1, 'show all eight badges to the League guard')
        if not self.flag('FLAG_POKEMON_LEAGUE_DOOR_GUARD_MOVED_AWAY'):
            raise StoryFailure('League entrance still guarded')
        yield from self.save('league-rival')

    def lift(self, name):
        elevator = f'POKEMON_LEAGUE_ELEVATOR_TO_{name}_ROOM'
        yield from self.warp(elevator)
        trigger, = events(elevator)['coord_events']
        yield from self.walk(trigger['x'], trigger['z'], f'ride the lift to {name.title()}')
        yield from self.warp(f'POKEMON_LEAGUE_{name}_ROOM')

    def buy_restores(self):
        self.menu_target = 'BUY'
        yield from self.examine(16, 3, UP, 'speak to the League vendor')
        yield from self.purchase('Full Restore', 'ITEM_FULL_RESTORE', 10)
        yield from self.return_to_field('leave the League shop')

    def auto(self):
        if self.active_chapter in (*ELITE_FOUR, 'cynthia') and self.battle_ready():
            battle = self.s['battle']
            lead = self.s['mons'][0]
            hp = battle['attacker'][1]
            # Use live battle HP. The field party is updated only after the fight.
            injured = hp * 2 <= lead[3] or battle.get('active_status')
            self.battle_action = None
            if (battle['active_species'] == lead[0] and hp > 0 and injured
                    and not self.s['battle_items_prohibited'] and self.count('ITEM_FULL_RESTORE')):
                self.battle_action = ('restore', 0)
        return super().auto()

    def restore_lead(self):
        hp, maximum = self.s['mons'][0][2:4]
        if hp == maximum:
            return
        before = self.count('ITEM_FULL_RESTORE')
        yield from self.bag_action('ITEM_FULL_RESTORE', 1, 'USE')
        yield from self.expect_ui('party', 'select the lead for a Full Restore', cursor=0)
        yield from self.wait(lambda: self.s['mons'][0][2] == maximum, 'heal between League battles', limit=1200)
        yield from self.return_to_field('close the medicine pocket')
        if self.count('ITEM_FULL_RESTORE') != before - 1:
            raise StoryFailure('expected to consume one Full Restore')

    def elite_member(self, name):
        flag = 'FLAG_DEFEATED_' + name.upper()
        if self.flag(flag):
            raise StoryFailure(f'{name} already defeated before challenge')
        if name == ELITE_FOUR[0]:
            yield from self.buy_restores()
        before = self.s['battles']
        yield from self.lift(name.upper())
        yield from self.talk(1, f'defeat {name.title()}')
        if not self.flag(flag) or self.s['battles'] != before + 1:
            raise StoryFailure(f'no confirmed victory against {name.title()}')
        yield from self.restore_lead()
        yield from self.save(name)

    def champion(self):
        if not all(self.flag('FLAG_DEFEATED_' + name.upper()) for name in ELITE_FOUR):
            raise StoryFailure('missing Elite Four victory')
        before = self.s['battles']
        yield from self.lift('CHAMPION')
        yield from self.wait(lambda: self.flag('FLAG_DEFEATED_CYNTHIA'), 'defeat Cynthia', progress=True)
        if self.s['battles'] != before + 1:
            raise StoryFailure('missing Champion battle')
        yield from self.tick(shot=1)
        yield from self.wait(lambda: self.s['app_name'] == 'HallOfFameManager_Main',
                             'enter the Hall of Fame with Cynthia and Rowan', progress=True)
        # ClearGame saves the party and Hall of Fame entry before launching the credits.
        yield from self.wait(lambda: self.s['app_name'] == 'EndCreditsApp_Main',
                             'wait for the Hall of Fame save', progress=True)
        self.checkpoint = self.final_checkpoint
        yield from self.tick()

    def saved_state(self):
        state = super().saved_state()
        state['elite_four'] = [self.flag('FLAG_DEFEATED_' + name.upper()) for name in ELITE_FOUR]
        return state

    def verify_completion(self):
        super().verify_completion()
        if not self.flag('FLAG_DEFEATED_CYNTHIA') or not self.flag('FLAG_GAME_COMPLETED') or not self.s.get('league_victories'):
            raise StoryFailure('missing Champion victory or Hall of Fame record after reload')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
