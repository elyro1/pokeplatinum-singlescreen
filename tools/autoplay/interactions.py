#!/usr/bin/env python3
"""Normal-input system interaction checks, independently resumable after Fantina."""
from first_gym import A, B, START, X, DOWN, LEFT, RIGHT, UP, ROOT, DIRECTIONS, StoryFailure, main
from third_gym import Controller as ThirdGymController
from fourth_gym import Controller as FourthGymController


R_BUTTON, Y_BUTTON = 256, 2048
DOUBLE_BATTLE, ENTER_MARSH, SAFARI_BATTLE = 3, 4, 5
TRAINER_DOUBLES, SAFARI = 3, 32
# Both enemy escape and Teleport set BATTLE_RESULT_PLAYER_FLED.
WIN, CAPTURED, FLED = 1, 4, 5
MAX_WILD_ATTEMPTS = 5
DEX_STAGES = ['dex_fade', 'dex_open', 'dex_ready', 'dex_close']


class Controller(ThirdGymController):
    target = 'interaction checks'
    success_reason = 'interaction checks passed and save reloaded'
    final_checkpoint = 'interactions'
    max_frames = 700000
    timeout = 7200
    checkpoints = ThirdGymController.checkpoints + ['relic-badge', 'menus', 'supplies', 'wild', 'pc', 'solaceon', 'route215', 'route215-west', 'route215-central', 'veilstone']

    def __init__(self, build, start_at=None):
        super().__init__(build, start_at)
        self.checks = {}
        self.items = {name: i for i, name in enumerate((ROOT / 'generated/items.txt').read_text().splitlines())}
        self.battle_action = None

    def chapters(self):
        return super().chapters() + [('menus', self.start_menu_checks),
                                     ('supplies', self.buy_supplies),
                                     ('wild', self.wild_checks),
                                     ('pc', self.pc_checks),
                                     ('solaceon', self.reach_solaceon),
                                     ('route215', self.reach_route215),
                                     ('route215-west', self.cross_western_bridge),
                                     ('route215-central', self.cross_central_bridge),
                                     ('veilstone', self.reach_veilstone),
                                     ('interactions', self.mall_checks)]

    def ui(self, name):
        ui = self.s.get('ui')
        return ui if ui and ui['name'] == name else {}

    def count(self, item):
        return dict(self.s.get('inventory', [])).get(self.items[item], 0)

    def checked(self, name, **evidence):
        self.checks[name] = dict(frame=self.s['frame'], **evidence)

    def touch_button(self, x, y):
        return 0, (x, y) if self.s['frame'] % 8 == 0 else None

    def auto(self):
        # A reaches the command menu one frame before the bridge can report it.
        # Wait for the menu so a remembered Bag or Fight choice cannot win the race.
        if (self.s.get('app_name') == 'ApplicationMain_Battle' and not self.s.get('battle')
                and not self.s.get('ui') and not self.s.get('menu') and self.s.get('text', '').startswith('What will ')):
            return 0, None
        action = getattr(self, 'battle_action', None)
        if self.s.get('battle') and self.s['battle']['type'] & 1 and (not action or action[0] != 'medicine'):
            return super().auto()
        if action:
            mode, slot = action
            bag = self.ui('battle_bag')
            if bag:
                if bag['state'] == 1:
                    return self.touch_button(192 if mode == 'catch' else 64, 40)
                if bag['state'] == 2:
                    return self.touch_button(64, 32)
                if bag['state'] == 3:
                    return self.touch_button(100, 170)
                return self.pulse(), None
            party = self.ui('battle_party')
            if party:
                if party['cursor'] == 0:
                    order = self.s.get('battle_order')
                    if not order or slot not in order:
                        return 0, None
                    displayed = order.index(slot)
                    return self.touch_button(64 + (displayed % 2) * 128, 24 + (displayed // 2) * 48 + (displayed % 2) * 8)
                if party['cursor'] == 1:
                    return self.touch_button(100, 72)
                return self.pulse(), None
            battle = self.s.get('battle')
            if battle and battle['menu'] in (1, 2, 3, 4):
                if mode == 'wait':
                    return 0, None
                return self.touch_button(160, 176) if mode == 'switch' else self.touch_button(208, 160)
        return super().auto()

    def battle_ready(self):
        return bool(self.s.get('battle')) and self.s['battle']['menu'] in (1, 2, 3, 4) and not self.ui('battle_party') and not self.ui('battle_bag')

    def cancel_controls(self):
        return self.pulse(B), None

    def menu_only_controls(self):
        # Advance PC dialogue with separated edges. Menu construction is
        # observed before input, so named choices take priority as they appear.
        if self.s.get('menu'):
            return self.auto()
        return A if self.s['frame'] % 32 == 0 else 0, None

    def field_ready(self):
        return self.s.get('app_name') == 'FieldMap_Main' and self.idle() and not self.s.get('menu')

    def return_to_field(self, label):
        self.menu_target = None
        yield from self.wait(self.field_ready, label, controls=self.cancel_controls, progress=True)

    def leave_gym(self):
        if self.s['field']['map'] == self.map_id('HEARTHOME_CITY_GYM_LEADER_ROOM'):
            yield from self.warp('HEARTHOME_CITY_GYM_ENTRANCE_ROOM')
        if self.s['field']['map'] == self.map_id('HEARTHOME_CITY_GYM_ENTRANCE_ROOM'):
            yield from self.warp('HEARTHOME_CITY')

    def expect_ui(self, name, label, **fields):
        def matches():
            ui = self.ui(name)
            return ui and all(ui[k] == v for k, v in fields.items())
        yield from self.wait(matches, label, auto=False, limit=600)
        return self.ui(name)

    def press(self, key=0, touch=None):
        # Release the previous button, including A held by the story controller.
        yield from self.tick()
        yield from self.tick(key, touch)

    def choose(self, label):
        yield from self.wait(lambda: self.s.get('menu') and label in self.s['menu']['choices'],
                             f'find {label}', auto=False, limit=300)
        choices = self.s['menu']['choices']
        target = choices.index(label)
        yield from self.wait(lambda: self.s.get('menu') and self.s['menu']['cursor'] == target,
                             f'highlight {label}', controls=lambda: (self.pulse(DOWN), None), limit=300)
        if self.s['menu']['choices'] != choices:
            raise StoryFailure(f'menu changed before selecting {label}')
        yield from self.press(A)
        return choices

    def open_feature(self, target, app):
        yield from self.open_pause_menu(target)
        yield from self.wait(lambda: self.s.get('app_name') == app, f'open {target}',
                             controls=lambda: self.auto() if self.s.get('menu') else (0, None), limit=600)
        self.menu_target = None

    def cycle_pages(self, name, field, visit=None):
        pages = []
        while True:
            page = self.ui(name)[field]
            if page in pages:
                if page != pages[0] or len(pages) < 2:
                    raise StoryFailure(f'{name} page cycle incomplete: {pages} -> {page}')
                return pages
            pages.append(page)
            if visit:
                yield from visit(page)
            yield from self.press(RIGHT)
            yield from self.wait(lambda: self.ui(name) and self.ui(name)[field] != page,
                                 f'advance {name} from page {page}', auto=False, limit=300)

    def dex_checks(self):
        yield from self.expect_ui('dex_list', 'display Pokédex list')
        yield from self.press(X)
        search = yield from self.expect_ui('dex_search', 'open Pokédex search')
        yield from self.press(DOWN)
        yield from self.wait(lambda: self.ui('dex_search') and self.ui('dex_search')['cursor'] != search['cursor'],
                             'move Pokédex search cursor', auto=False, limit=300)
        yield from self.press(B)
        yield from self.expect_ui('dex_list', 'cancel Pokédex search')
        self.checked('dex:search')
        yield from self.wait(lambda: self.ui('dex_list').get('detail') == 1, 'select seen species',
                             controls=lambda: (self.pulse(DOWN), None), limit=2000)
        yield from self.press(A)
        entry = yield from self.expect_ui('dex_entry', 'open Pokédex entry')
        tabs = yield from self.cycle_pages('dex_entry', 'state')
        if not {0, 1}.issubset(tabs):
            raise StoryFailure(f'missing info or area tab: {tabs}')
        self.checked('dex:entry', species=entry['cursor'], tabs=tabs)

    def summary_page(self, page):
        if page == 2:  # Skills
            for view in (1, 2, 0):
                yield from self.press(A)
                yield from self.expect_ui('summary', f'show stats view {view}', state=2, cursor=page, detail=view << 8)
            self.checked('summary:stats', views=['stats', 'EVs', 'IVs'])
        elif page in (3, 5):  # Battle and contest move details
            yield from self.press(A)
            yield from self.expect_ui('summary', 'inspect moves', state=7, cursor=page)
            yield from self.press(B)
            yield from self.expect_ui('summary', 'close move details', state=2, cursor=page)
            self.checked(f'summary:moves:{page}')

    def party_action(self, action):
        yield from self.expect_ui('party', 'select lead Pokémon', state=1, cursor=0)
        yield from self.press(A)
        return (yield from self.choose(action))

    def party_checks(self):
        actions = yield from self.party_action('SUMMARY')
        yield from self.expect_ui('summary', 'open summary', state=2)
        pages = yield from self.cycle_pages('summary', 'cursor', self.summary_page)
        if not {0, 1, 2, 3, 7}.issubset(pages):
            raise StoryFailure(f'missing summary pages: {pages}')
        # Memo allows scrolling through eggs as well as hatched Pokémon.
        yield from self.press(RIGHT)
        yield from self.expect_ui('summary', 'open trainer memo', cursor=1)
        for key, slots in ((DOWN, range(1, self.s['party'])), (UP, range(self.s['party'] - 2, -1, -1))):
            for slot in slots:
                yield from self.press(key)
                yield from self.expect_ui('summary', f'view party member {slot}', state=2, cursor=1, detail=slot)
        yield from self.press(B)
        yield from self.expect_ui('party', 'return from summary', state=1, cursor=0)
        self.checked('party:summary', actions=actions, pages=pages, members=self.s['party'])

        for action in ('SWITCH', 'ITEM', 'HMs', 'POK DEX'):
            if action not in actions:
                continue
            yield from self.party_action(action)
            if action == 'SWITCH':
                yield from self.expect_ui('party', 'select switch destination', state=28)
            elif action == 'POK DEX':
                yield from self.expect_ui('dex_entry', 'view lead Pokédex entry', cursor=self.s['mons'][0][0])
            else:
                yield from self.wait(lambda: self.s.get('menu') and self.s['menu']['choices'] != actions,
                                     f'open {action} submenu', auto=False, limit=300)
                if action == 'ITEM' and not {'GIVE', 'TAKE'}.issubset(self.s['menu']['choices']):
                    raise StoryFailure('missing held item actions')
            yield from self.press(B)
            yield from self.expect_ui('party', f'cancel {action}', state=1, cursor=0)
            self.checked('party:' + action)

    def bag_ui(self):
        return self.ui('bag_grid') or self.ui('bag_list')

    def bag_checks(self):
        pockets = []
        for i in range(9):
            yield from self.wait(lambda: self.bag_ui() and (not pockets or self.bag_ui()['state'] != pockets[-1]),
                                 f'visit Bag pocket {i}', limit=600,
                                 controls=lambda: (self.pulse(LEFT) if self.bag_ui() else 0, None))
            pockets.append(self.bag_ui()['state'])
        if set(pockets[:-1]) != set(range(8)) or pockets[-1] != pockets[0]:
            raise StoryFailure(f'incomplete Bag traversal: {pockets}')
        self.checked('bag:pockets', pockets=pockets[:-1])

    def key_item_controls(self, pocket=7):
        ui = self.bag_ui()
        if not ui:
            return 0, None
        if ui['state'] != pocket:
            return self.pulse(LEFT if pocket == 7 else RIGHT), None
        if ui['name'] == 'bag_grid':
            return self.grid_bag_scan(ui), None
        if ui['cursor'] == 1:
            self.list_from_top = True
        return self.pulse(DOWN if self.list_from_top else UP), None

    def select_item(self, item, pocket):
        if not self.count(item):
            raise StoryFailure(f'missing item: {item}')
        self.grid_scan = [None, 0]
        self.list_from_top = False
        yield from self.wait(lambda: self.bag_ui() and self.bag_ui()['detail'] & 0xffff == self.items[item],
                             f'find {item}', controls=lambda: self.key_item_controls(pocket), limit=2000)
        yield from self.press(A)

    def use_key_item(self, item):
        yield from self.open_feature('BAG', 'BagApplication_Main')
        yield from self.select_item(item, 7)
        yield from self.wait(lambda: self.s.get('menu') and self.s['menu']['kind'] == 1,
                             f'open {item} actions', auto=False, limit=300)
        menu = self.s['menu']
        if menu['cursor'] != 0 or not menu['choices'] or menu['choices'][0] not in ('USE', 'WALK'):
            raise StoryFailure(f'unexpected {item} action selection: {menu}')
        yield from self.press(A)

    def key_item_checks(self):
        yield from self.use_key_item('ITEM_TOWN_MAP')
        start = yield from self.expect_ui('town_map', 'open Town Map')
        yield from self.press(RIGHT)
        yield from self.wait(lambda: self.ui('town_map') and self.ui('town_map')['cursor'] != start['cursor']
                             and not self.ui('town_map')['detail'], 'move Town Map cursor', auto=False, limit=300)
        yield from self.press(LEFT)
        yield from self.expect_ui('town_map', 'restore Town Map cursor', cursor=start['cursor'], detail=0)
        yield from self.return_to_field('close Town Map')
        self.checked('key:town-map', cursor=start['cursor'])
        yield from self.use_key_item('ITEM_JOURNAL')
        yield from self.wait(lambda: self.s.get('app_name') == 'JournalController_Main',
                             'open Journal', auto=False, limit=600)
        yield from self.return_to_field('close Journal')
        self.checked('key:journal')
        initial = self.s['avatar_state']
        for target in (1 - initial, initial):
            yield from self.use_key_item('ITEM_BICYCLE')
            yield from self.wait(lambda: self.field_ready() and self.s.get('avatar_state') == target,
                                 f'change bicycle state to {target}', auto=False, limit=600)
            self.checked('key:bicycle' if target else 'key:walk', avatar_state=target)

    def expect_watch(self, name, **fields):
        def matches():
            view = self.s.get('watch') or {}
            return view.get('name') == name and all(view[k] == v for k, v in fields.items())
        yield from self.wait(matches, f'Pokétch {name} {fields}', auto=False, limit=240)
        return self.s['watch']

    def watch_controls(self, app):
        if app == 0:
            yield from self.expect_watch('clock', state=0)
            yield from self.press(A)
            yield from self.expect_watch('clock', state=1)
            yield from self.tick()
            yield from self.expect_watch('clock', state=0)
            self.checked('poketch:backlight')
        elif app == 1:
            # 7 + 4 = 11. Wait for the calculator's graphics tasks between operands.
            yield from self.expect_watch('calculator', state=1, cursor=0)
            yield from self.press(A)
            yield from self.expect_watch('calculator', state=1, detail=7)
            for key, cell in [(DOWN, 5), (RIGHT, 6), (RIGHT, 7), (RIGHT, 8)]:
                yield from self.press(key)
                yield from self.expect_watch('calculator', cursor=cell)
            yield from self.press(A)
            yield from self.expect_watch('calculator', state=2)
            for cell in (7, 6, 5):
                yield from self.press(LEFT)
                yield from self.expect_watch('calculator', cursor=cell)
            yield from self.press(A)
            yield from self.expect_watch('calculator', state=3)
            for key, cell in [(RIGHT, 6), (RIGHT, 7), (RIGHT, 8), (DOWN, 13), (DOWN, 18)]:
                yield from self.press(key)
                yield from self.expect_watch('calculator', cursor=cell)
            yield from self.press(A)
            yield from self.expect_watch('calculator', state=4, detail=11)
            self.checked('poketch:calculator', result=11)
        elif app == 3:
            view = yield from self.expect_watch('pedometer', state=0)
            yield from self.press(A)
            yield from self.expect_watch('pedometer', state=1)
            yield from self.tick()
            yield from self.expect_watch('pedometer', state=0, detail=0)
            self.checked('poketch:pedometer', before=view['detail'], after=0)
        elif app in (4, 6):
            name = 'party' if app == 4 else 'dowsing'
            view = yield from self.expect_watch(name)
            if app == 4 and view['detail'] != self.s['party']:
                raise StoryFailure('Pokétch party count differs from party')
            yield from self.press(RIGHT)
            yield from self.expect_watch(name, cursor=view['cursor'] + (1 if app == 4 else 8))
            yield from self.press(LEFT)
            yield from self.expect_watch(name, cursor=view['cursor'])
            self.checked('poketch:' + name, cursor=view['cursor'])
        elif app == 25:
            # Hearthome has no wild encounter table.
            yield from self.expect_watch('encounters', detail=0)
            self.checked('poketch:encounters', methods=0)

    def poketch_checks(self):
        def ready():
            ui = self.ui('poketch')
            return ui.get('state') == 19 and ui['detail'] > 0
        yield from self.wait(ready, 'display Pokétch', limit=600,
                             controls=lambda: self.auto() if self.s.get('menu') else (0, None))
        count = self.ui('poketch')['detail']
        apps = [self.ui('poketch')['cursor']]
        if count > 1:
            yield from self.press(START)
            yield from self.expect_ui('poketch', 'open app picker', detail=-1)
            yield from self.wait(ready, 'cancel app picker', limit=600,
                                 controls=lambda: self.cancel_controls() if self.ui('poketch').get('detail') == -1 else (0, None))
            for _ in range(count):
                if self.s.get('fixture') == 2:
                    yield from self.watch_controls(apps[-1])
                yield from self.press(R_BUTTON)
                yield from self.wait(lambda: ready() and self.ui('poketch')['cursor'] != apps[-1],
                                     f'switch Pokétch app from {apps[-1]}', auto=False, limit=600)
                apps.append(self.ui('poketch')['cursor'])
            if apps.pop() != apps[0] or len(set(apps)) != count:
                raise StoryFailure(f'incomplete Pokétch app cycle: {apps}')
        self.checked('poketch:trial-apps' if self.s.get('fixture') == 2 else 'poketch:apps', apps=apps)

    def trainer_checks(self):
        yield from self.expect_ui('trainer_card', 'display trainer card', cursor=0)
        for side in (1, 0):
            yield from self.press(A)
            yield from self.expect_ui('trainer_card', 'flip trainer card', cursor=side)
        yield from self.press(X)
        yield from self.expect_ui('trainer_card', 'open badge case', detail=1)
        yield from self.press(RIGHT)
        yield from self.expect_watch('badge', cursor=1)
        yield from self.press(A)
        yield from self.press(B)
        yield from self.expect_ui('trainer_card', 'close badge case', detail=0)
        self.checked('trainer:card', sides=2, badge_case=True)

    def options_checks(self):
        original = []
        for row in range(6):
            ui = yield from self.expect_ui('options', f'visit option {row}', cursor=row)
            original.append(ui['detail'])
            yield from self.press(RIGHT)
            yield from self.wait(lambda: self.ui('options') and self.ui('options')['detail'] != original[-1],
                                 f'change option {row}', auto=False, limit=300)
            yield from self.press(LEFT)
            yield from self.expect_ui('options', f'restore option {row}', cursor=row, detail=original[-1])
            yield from self.press(DOWN)
        yield from self.expect_ui('options', 'reach Close', cursor=6)
        self.checked('options:restore', values=original)

    def start_menu_checks(self):
        yield from self.leave_gym()
        baseline = self.saved_state()
        yield from self.open_pause_menu('BAG')
        choices = self.s['menu']['choices']
        yield from self.return_to_field('close start menu inventory')
        features = {'POK DEX': ('PokedexMain_Main', self.dex_checks),
                    'POK MON': ('PartyMenu_Main', self.party_checks),
                    'BAG': ('BagApplication_Main', self.bag_checks),
                    'OPTIONS': ('OptionsMenu_Main', self.options_checks)}
        for choice in choices:
            target = choice.upper()
            if target in ('SAVE', 'QUIT'):
                yield from self.open_pause_menu(target)
                yield from self.wait(lambda: self.s.get('menu') and self.s['menu']['choices'] == ['YES', 'NO'],
                                     f'open {choice} confirmation', limit=600)
                app = 'FieldMap_Main'
            elif target == 'POK TCH':
                yield from self.open_pause_menu(target)
                yield from self.poketch_checks()
                app = 'Poketch'
            else:
                app, check = features.get(target, ('TrainerCaseApp_Main', self.trainer_checks))
                yield from self.open_feature(target, app)
                yield from check()
            yield from self.return_to_field(f'close {choice}')
            self.checked('menu:cancel-save' if target == 'SAVE' else 'menu:' + choice, application=app)
        yield from self.key_item_checks()
        after = self.saved_state()
        changed = [key for key in baseline if baseline[key] != after[key]]
        if changed:
            raise StoryFailure(f'menu traversal changed {", ".join(changed)}')
        self.checked('menu:unchanged')
        yield from self.save('menus')
        self.checked('menu:SAVE')
        yield from self.trial_checks('POK TCH' in choices)

    def reload_trial(self, mode):
        self.objective = f'load {mode} save'
        self.observe((yield ('reload', mode)))
        yield from self.wait(self.field_ready, self.objective)
        if self.s['field']['map'] != self.map_id('HEARTHOME_CITY'):
            raise StoryFailure(f'{mode} did not reload in Hearthome')

    def trial_checks(self, has_watch):
        baseline = self.saved_state()
        yield from self.option_checks()
        changed = self.s['option_frame']
        # Save only in the working copy. Keep the clean menus checkpoint for rollback.
        yield from self.save(None)
        yield from self.reload_trial('trial')
        if self.s['option_frame'] != changed:
            raise StoryFailure('message frame did not persist across reload')
        self.checked('options:reload', value=changed)

        yield from self.tick(fixture=2)
        if self.s['fixture'] != 2 or self.s['mons'][0][:2] != [63, 15]:
            raise StoryFailure('interaction fixture not installed')
        yield from self.heap_checks()
        if has_watch:
            yield from self.app_checks()
        yield from self.registration_checks()
        yield from self.reorder_checks()
        yield from self.held_checks()
        yield from self.tm_checks()
        yield from self.evolution_checks()
        yield from self.shop_trial()
        yield from self.battle_checks()
        yield from self.reload_trial('restore-menus')
        if self.saved_state() != baseline:
            raise StoryFailure('trial rollback did not restore menus checkpoint')
        self.checked('trial:restored')

    def bag_action(self, item, pocket, action):
        yield from self.open_feature('BAG', 'BagApplication_Main')
        yield from self.select_item(item, pocket)
        yield from self.choose(action)

    def registration_checks(self):
        for action, expected in [('REGISTER', self.items['ITEM_TOWN_MAP']), ('DESELECT', 0)]:
            yield from self.bag_action('ITEM_TOWN_MAP', 7, action)
            yield from self.wait(lambda: self.s['registered'] == expected, action, auto=False, limit=300)
            yield from self.return_to_field('close registration menu')
            if expected:
                yield from self.press(Y_BUTTON)
                yield from self.expect_ui('town_map', 'launch registered Town Map with Y')
                yield from self.return_to_field('close registered Town Map')
        self.checked('key:shortcut', item='Town Map')

    def reorder_checks(self):
        yield from self.open_feature('POK MON', 'PartyMenu_Main')
        original = self.s['mons']
        swapped = [original[1], original[0], *original[2:]]
        for order in (swapped, original):
            yield from self.party_action('SWITCH')
            yield from self.expect_ui('party', 'select switch destination', state=28)
            yield from self.press(RIGHT)
            yield from self.expect_ui('party', 'target second slot', state=28, cursor=1)
            yield from self.press(A)
            yield from self.wait(lambda: self.s['mons'] == order and self.ui('party').get('state') == 1,
                                 'verify party order', auto=False, limit=400)
            if self.ui('party')['cursor'] == 1:
                yield from self.press(LEFT)
        yield from self.return_to_field('close reordered party')
        self.checked('party:reorder', restored=True)

    def held_checks(self):
        first, second = 'ITEM_POTION', 'ITEM_ANTIDOTE'
        for item in (first, second):
            yield from self.bag_action(item, 1, 'GIVE')
            yield from self.expect_ui('party', 'select held item recipient', cursor=0)
            yield from self.wait(lambda: self.s['mons'][0][6] == self.items[item], f'give {item}',
                                 controls=self.menu_only_controls, limit=800)
            yield from self.return_to_field('close held item message')
            if (self.count(first), self.count(second)) != ((0, 1) if item == first else (1, 0)):
                raise StoryFailure('incorrect Bag contents after giving item')
            self.checked('held:give' if item == first else 'held:swap', item=item)
        yield from self.open_feature('POK MON', 'PartyMenu_Main')
        yield from self.party_action('ITEM')
        yield from self.choose('TAKE')
        yield from self.wait(lambda: not self.s['mons'][0][6], 'take held item', auto=False, limit=300)
        yield from self.return_to_field('close Take message')
        if self.count(first) != 1 or self.count(second) != 1:
            raise StoryFailure('Take did not return both items to Bag')
        self.checked('held:take')

    def tm_checks(self):
        before = self.s['lead_moves']
        yield from self.bag_action('ITEM_TM17', 3, 'USE')
        yield from self.wait(lambda: self.ui('summary').get('state') == 9, 'choose move to forget',
                             controls=self.menu_only_controls, limit=1300)
        yield from self.press(A)
        yield from self.wait(lambda: self.s['lead_moves'] != before, 'replace first move with Protect',
                             controls=self.menu_only_controls, limit=1000)
        yield from self.return_to_field('finish TM lesson')
        protect = (ROOT / 'generated/moves.txt').read_text().splitlines().index('MOVE_PROTECT')
        if self.s['lead_moves'] != [protect, *before[1:]]:
            raise StoryFailure('TM changed the wrong move')
        self.checked('tm:replace', before=before, after=self.s['lead_moves'], remaining=self.count('ITEM_TM17'))

    def evolution_checks(self):
        personality = self.s['mons'][0][4]
        for cancel in (True, False):
            yield from self.bag_action('ITEM_RARE_CANDY', 1, 'USE')
            # Milestones in src/evolution.c. The cancelled path must restore the original sprite.
            stages = [(6, 'fade'), (7, 'clamp'), (8, 'alternate')]
            if cancel:
                stages += [(41, 'cancel'), (42, 'restore'), (44, 'fade_out'), (45, 'end')]
            else:
                stages += [(9, 'unclamp'), (10, 'cry'), (11, 'evolve'), (12, 'log'), (39, 'fade_out'), (40, 'end')]
            frames = {}
            for state, name in stages:
                # The congratulations printer waits on real-time audio even when uncapped.
                limit = 12000 if state == 39 else 2000
                yield from self.wait(lambda: self.ui('evolution').get('state') == state,
                                     f'evolution {name}', controls=self.menu_only_controls, limit=limit)
                frames[name] = self.s['frame']
                if cancel and name == 'alternate':
                    yield from self.press(B)
            yield from self.wait(lambda: not self.ui('evolution'), 'finish evolution', controls=self.menu_only_controls, limit=300)
            yield from self.return_to_field('return after evolution')
            mon = self.s['mons'][0]
            expected = [63, 16] if cancel else [64, 17]  # Abra, then Kadabra
            if mon[:2] != expected or mon[4] != personality or self.count('ITEM_RARE_CANDY') != int(cancel):
                raise StoryFailure(f'unexpected evolution result: {mon}')
            self.checked('evolution:cancel' if cancel else 'evolution:complete', pokemon=mon, stages=frames)

    def battle_checks(self):
        before = self.s['battles']
        yield from self.tick(fixture=DOUBLE_BATTLE)
        requested, assets = bool(self.s['bw2_requested']), bool(self.s['bw2_assets'])
        bw2 = requested and assets
        commands = set()
        prohibited = self.s['battle_items_prohibited']
        if not prohibited:
            reserve = self.s['mons'][2]
            potions = self.count('ITEM_POTION')
            if reserve[3] - reserve[2] != 20 or potions != 1:
                raise StoryFailure('expected an injured reserve and one Potion')
            self.battle_action = ('medicine', 2)
            yield from self.wait(lambda: self.battle_ready() and self.s['battle']['battler'] == 2,
                                 'use Potion on reserve before partner command', progress=True)
            self.battle_action = None

        def double_controls():
            battle = self.s.get('battle')
            if battle and battle['menu'] == 11:
                if battle['type'] & TRAINER_DOUBLES != TRAINER_DOUBLES or battle['battlers'] != 4:
                    raise StoryFailure('expected a four-battler trainer double')
                if bool(battle['bw2']) != bw2:
                    raise StoryFailure('unexpected double battle renderer')
                commands.add(battle['battler'])
            return self.auto()

        yield from self.wait(lambda: self.s['battles'] > before and self.field_ready(),
                             'defeat Twins Liv and Liz', controls=double_controls, progress=True)
        if self.s['last_result'] != WIN or commands != {0, 2}:
            raise StoryFailure(f'double battle incomplete, move selection for {sorted(commands)}')
        renderer = 'BW2' if bw2 else 'Platinum fallback' if requested else 'Platinum'
        self.checked('battle:double', battlers=sorted(commands), renderer=renderer, requested=requested, assets=assets)
        if prohibited:
            self.checked('battle:medicine', status='skipped', reason='prohibited by game configuration')
        else:
            after = self.s['mons'][2]
            if (after[0] != reserve[0] or after[4] != reserve[4] or after[2] != reserve[2] + 20
                    or self.count('ITEM_POTION') != potions - 1):
                raise StoryFailure('Potion did not restore 20 HP and consume one item')
            self.checked('battle:medicine', species=reserve[0], hp_before=reserve[2], hp_after=after[2], used=1)

        yield from self.tick(fixture=ENTER_MARSH)
        yield from self.wait(lambda: self.field_ready() and self.s['field']['map'] == self.map_id('GREAT_MARSH_5'),
                             'enter Great Marsh Area 5', limit=1500, auto=False)
        if self.s['safari_balls'] != 30:
            raise StoryFailure('Safari game did not start with 30 balls')
        for repeat in (False, True):
            yield from self.safari_capture(repeat, bw2)

    def owned_count(self, species):
        return (sum(mon[0] == species for mon in self.s['mons'])
                + sum(mon[2] == species for mon in self.s['boxed']))

    def safari_capture(self, repeat, bw2):
        balls = 0
        attempt = 0
        while self.s['safari_balls'] > 0:
            attempt += 1
            remaining = self.s['safari_balls']
            yield from self.tick(fixture=SAFARI_BATTLE)
            species = self.s['marsh_species']
            count = self.owned_count(species)
            yield from self.wait(lambda: (self.s.get('battle') or {}).get('menu') in (7, 8),
                                 'reach Safari commands', limit=3000)
            battle = self.s['battle']
            if (self.s.get('run') or {}).get('balls_blocked'):
                raise StoryFailure('Nuzlocke rules block this Safari catch')
            if (not battle['type'] & SAFARI or battle['defender'][0] != species
                    or bool(battle['caught']) != repeat or bool(battle['bw2']) != bw2):
                raise StoryFailure(f'unexpected Safari encounter: {battle}')
            stages = yield from self.capture_transitions('ITEM_SAFARI_BALL')
            used = stages.count('ball_throw')
            balls += used
            registered = repeat or self.s['last_result'] == CAPTURED
            if self.s['field']['map'] != self.map_id('GREAT_MARSH_5'):
                raise StoryFailure('Safari encounter did not return to Great Marsh Area 5')
            if self.s['safari_balls'] != remaining - used or bool(self.s['marsh_caught']) != registered:
                raise StoryFailure('incorrect Safari Ball balance or Pokédex status')
            if self.s['last_result'] == FLED and self.owned_count(species) == count:
                continue
            if self.s['last_result'] != CAPTURED or self.owned_count(species) != count + 1:
                raise StoryFailure('Safari capture did not add the target to party or PC')
            self.checked('safari:repeat' if repeat else 'safari:registration', species=species,
                         attempts=attempt, balls_used=balls, remaining=self.s['safari_balls'], stages=stages, bw2=bw2)
            return
        raise StoryFailure('ran out of Safari Balls before both catches')

    def capture_transitions(self, item):
        battle = self.s['battle']
        species, bw2 = battle['defender'][0], bool(battle['bw2'])
        before = self.s['battles']
        stages = []
        self.menu_target = 'NO'

        def controls():
            if (self.s.get('battle') or {}).get('menu') == 13:
                return self.pulse(B), None
            if self.s.get('app_name') == 'NamingScreen_Main':
                # NicknameMode=Always skips the question. Start moves to OK.
                return {0: START, 8: A}.get(self.s['frame'] % 16, 0), None
            ui = self.s.get('ui') or {}
            name = ui.get('name')
            if name in DEX_STAGES or name in ('ball_throw', 'break_free', 'caught', 'capture_end'):
                if ui['cursor'] != species or ui['detail'] != self.items[item]:
                    raise StoryFailure(f'wrong target or ball during {name}: {ui}')
                if bool(ui['state']) != (bw2 and name in ('ball_throw', 'dex_fade')):
                    raise StoryFailure(f'wrong renderer during {name}')
                if not stages or stages[-1] != name:
                    stages.append(name)
            return self.auto()

        yield from self.wait(lambda: self.s['battles'] > before and self.field_ready(),
                             f'capture species {species} with {item}', controls=controls, progress=True)
        self.menu_target = None
        fled = self.s['last_result'] == FLED
        self.check_capture_stages(stages, battle['caught'], fled)
        return stages

    @staticmethod
    def check_capture_stages(stages, registered, fled):
        throws = stages.count('ball_throw')
        expected = ['ball_throw', 'break_free'] * (throws if fled else throws - 1)
        if not fled:
            expected += ['ball_throw', 'caught'] + ([] if registered else DEX_STAGES) + ['capture_end']
        if not throws or stages != expected:
            raise StoryFailure(f'unexpected capture sequence {stages}, expected {expected}')

    def shop_trial(self):
        yield from self.warp('HEARTHOME_CITY_MART')
        self.menu_target = 'BUY'
        yield from self.approach(1, 'ask to buy without money', counter=True)
        self.menu_target = 'POTION'
        serial = self.s['text_id']
        yield from self.wait(lambda: self.s['text_id'] != serial and 'enough money' in self.s['text'].lower(),
                             'reject unaffordable Potion', controls=self.shop_controls(1), limit=1000)
        # Shop telemetry is published before the input that prints the message.
        yield from self.expect_ui('shop', 'verify rejected item', state=10, detail=self.items['ITEM_POTION'])
        if self.s['money'] or self.count('ITEM_POTION') != 1:
            raise StoryFailure('declined purchase changed money or inventory')
        self.checked('shop:insufficient-funds')
        yield from self.return_to_field('leave buy menu')
        self.menu_target = 'SELL'
        yield from self.approach(1, 'ask to sell Potion', counter=True)
        yield from self.wait(lambda: self.s['app_name'] == 'BagApplication_Main',
                             'open Sell Bag', controls=self.menu_only_controls, limit=600)
        self.menu_target = None
        yield from self.select_item('ITEM_POTION', 1)
        yield from self.wait(lambda: self.s['money'] > 0, 'confirm Potion sale',
                             controls=self.menu_only_controls, limit=600)
        yield from self.return_to_field('finish sale')
        if self.count('ITEM_POTION') or self.s['money'] != 150:
            raise StoryFailure('incorrect Potion sale amount')
        self.checked('shop:sell', proceeds=self.s['money'])
        yield from self.warp('HEARTHOME_CITY')

    @staticmethod
    def heap_growth(samples):
        # Compare like phases after warm-up. Ignore one-off caches and fluctuating heaps.
        growth = {}
        if len(samples) < 3 or not all(samples):
            raise StoryFailure('insufficient heap observations')
        for heap in set.intersection(*(set(sample) for sample in samples)):
            usage = [sample[heap] for sample in samples]
            if all(a < b for a, b in zip(usage, usage[1:])):
                growth[heap] = usage
        return growth

    def heap_checks(self):
        samples = []
        for _ in range(5):
            yield from self.open_feature('OPTIONS', 'OptionsMenu_Main')
            yield from self.expect_ui('options', 'open Options for heap check', cursor=0)
            yield from self.return_to_field('close Options for heap check')
            samples.append({heap: size - free for heap, size, free in self.s['heaps']})
        growth = self.heap_growth(samples[1:])
        if growth:
            raise StoryFailure(f'repeated heap growth after Options: {growth}')
        self.checked('heap:options', used_bytes=[sum(s.values()) for s in samples])

    def option_checks(self):
        before = self.s['option_frame']
        yield from self.open_feature('OPTIONS', 'OptionsMenu_Main')
        yield from self.expect_ui('options', 'open Options', cursor=0)
        yield from self.press(UP)
        yield from self.press(UP)
        yield from self.expect_ui('options', 'select message frame', cursor=5, detail=before)
        yield from self.press(RIGHT)
        yield from self.wait(lambda: self.ui('options') and self.ui('options')['detail'] != before,
                             'change message frame', auto=False, limit=120)
        changed = self.ui('options')['detail']
        yield from self.press(B)
        yield from self.choose('YES')
        yield from self.return_to_field('apply message frame')
        if self.s['option_frame'] != changed:
            raise StoryFailure('Options did not apply message frame')
        self.checked('options:apply', before=before, changed=changed)

    def app_checks(self):
        yield from self.open_pause_menu('POK TCH')
        yield from self.poketch_checks()
        yield from self.return_to_field('close Pokétch')

    def approach(self, script, label, counter=False):
        f = self.s['field']
        obj = min((o for o in f['objects'] if o[3] == script and o[0] != 255),
                  key=lambda o: abs(o[1]-f['x']) + abs(o[2]-f['z']))
        if counter:
            yield from self.walk(obj[1], obj[2] + 2, label)
        else:
            yield from self.walk(obj[1], obj[2], label, adjacent=True, follow=(obj[0], obj[3]))
        yield from self.wait(lambda: bool(self.s.get('menu')) or self.s['field']['busy'], label + ': interact',
                             controls=self.auto_interact(obj[0], obj[3]))

    def auto_interact(self, local_id, script):
        def controls():
            f = self.s['field']
            obj = next(o for o in f['objects'] if (o[0], o[3]) == (local_id, script))
            dx, dz = obj[1]-f['x'], obj[2]-f['z']
            dx, dz = (0 if dx == 0 else (1 if dx > 0 else -1)), (0 if dz == 0 else (1 if dz > 0 else -1))
            direction, key = next((i, k) for i, (sx, sz, k) in enumerate(DIRECTIONS) if (sx, sz) == (dx, dz))
            return (key if f['dir'] != direction else self.pulse()), None
        return controls

    def shop_controls(self, quantity):
        def controls():
            ui = self.ui('shop')
            if ui.get('state') == 6:
                cursor = ui['cursor']
                return self.pulse(UP if cursor < quantity else DOWN) if cursor != quantity else self.pulse(), None
            if ui.get('state') in (3, 5, 7):
                return 0, None
            return self.auto()
        return controls

    def buy(self, label, item, quantity):
        before, money = self.count(item), self.s['money']
        self.menu_target = label.upper()
        yield from self.wait(lambda: self.count(item) >= before + quantity,
                             f'buy {quantity} {label}', controls=self.shop_controls(quantity), progress=True)
        if self.s['money'] >= money:
            raise StoryFailure('purchase did not deduct money')
        self.checked('purchase:' + label, before=before, after=self.count(item), money_before=money, money_after=self.s['money'])

    def buy_supplies(self):
        yield from self.warp('HEARTHOME_CITY_MART')
        self.menu_target = 'BUY'
        yield from self.approach(1, 'speak to Hearthome common vendor', counter=True)
        yield from self.buy('Pok Ball', 'ITEM_POKE_BALL', 30)
        yield from self.buy('Potion', 'ITEM_POTION', 3)
        yield from self.return_to_field('leave Hearthome shop menus')
        yield from self.warp('HEARTHOME_CITY')
        yield from self.save('supplies')

    def wild_checks(self):
        yield from self.warp('ROUTE_208_GATE_TO_HEARTHOME_CITY')
        yield from self.warp('ROUTE_208')
        self.battle_action = ('wait', 0)
        # Aim inside the patch. The cliff west of the grass is impassable even if no encounter fires.
        yield from self.walk(431, 726, 'approach Route 208 grass', until=lambda: bool(self.s.get('battle')))
        yield from self.switch_and_win()
        yield from self.catch_wild()
        yield from self.warp('ROUTE_208_GATE_TO_HEARTHOME_CITY')
        yield from self.warp('HEARTHOME_CITY')
        yield from self.save('wild')

    def switch_and_win(self):
        for attempt in range(1, MAX_WILD_ATTEMPTS + 1):
            yield from self.seek_wild()
            if not (yield from self.switch_in_battle(1)):
                continue
            self.checked('battle:switch-out', species=400)
            if not (yield from self.switch_in_battle(0)):
                continue
            self.checked('battle:switch-back', species=151)
            self.battle_action = None
            battles = self.s['battles']
            yield from self.wait(lambda: self.s['battles'] > battles and self.field_ready(),
                                 'defeat wild Pokémon', progress=True)
            if self.s['last_result'] == FLED:
                continue
            if self.s['last_result'] != WIN:
                raise StoryFailure('wild battle did not end in victory')
            self.checked('battle:wild-victory', attempts=attempt)
            return
        raise StoryFailure('wild Pokémon repeatedly fled during switch test')

    def catch_wild(self):
        for attempt in range(1, MAX_WILD_ATTEMPTS + 1):
            yield from self.seek_wild()
            count, balls = self.s['party'], self.count('ITEM_POKE_BALL')
            self.battle_action = ('catch', 0)
            stages = yield from self.capture_transitions('ITEM_POKE_BALL')
            self.battle_action = None
            used = balls - self.count('ITEM_POKE_BALL')
            if used != stages.count('ball_throw'):
                raise StoryFailure('incorrect Poké Ball consumption')
            if self.s['last_result'] == FLED and self.s['party'] == count:
                continue
            if self.s['last_result'] != CAPTURED or self.s['party'] != count + 1:
                raise StoryFailure('capture did not add a party member')
            self.checked('battle:catch', pokemon=self.s['mons'][-1], balls_used=used, stages=stages, attempts=attempt)
            return
        raise StoryFailure('wild Pokémon repeatedly fled during capture test')

    def wild_goal(self, f):
        matrix = f.get('matrix', f['map'])
        here = f['x'], f['z']
        grass = {(x, z) for (m, x, z), attr in self.tiles.items()
                 if m == matrix and attr & 0xff in (2, 3) and not attr & 0x8000 and (x, z) != here}
        if not grass:
            raise StoryFailure('no observed grass for wild encounter')

        def distance(p):
            return abs(p[0] - here[0]) + abs(p[1] - here[1])

        # Prefer direct contact, avoiding Ralts (Teleport) and fleeing sprites when possible.
        visible = [w for w in f.get('wild', []) if (w[2], w[3]) in grass]
        if visible:
            target = min(visible, key=lambda w: (w[0] == 280, w[4] == 3, distance(w[2:4])))
            return target[2], target[3]
        return min(grass, key=lambda p: (distance(p), p))

    def seek_wild(self):
        self.battle_action = ('wait', 0)
        self.objective = 'seek ordinary wild encounter'
        start = self.s['frame']
        while True:
            if self.s.get('battle'):
                if self.s['battle']['type'] & 1:
                    yield from self.wait(self.field_ready, 'finish incidental trainer battle', progress=True)
                    start = self.s['frame']
                    continue
                break
            goal = self.wild_goal(self.s['field'])
            yield from self.walk(*goal, 'seek ordinary wild encounter', until=lambda: bool(self.s.get('battle')))
            if self.s['frame'] - start > 12000:
                raise StoryFailure('no wild encounter within search budget')
        yield from self.wait(self.battle_ready, 'wait for wild battle actions', progress=True)
        if self.s['battle']['type'] & 1:
            raise StoryFailure('encounter is a trainer battle, not a wild Pokémon')

    def switch_in_battle(self, slot):
        self.battle_action = ('switch', slot)
        battles = self.s['battles']
        species = self.s['mons'][slot][0]
        yield from self.wait(lambda: (self.battle_ready() and self.s['battle'].get('active_species') == species)
                             or (self.s['battles'] > battles and self.field_ready()),
                             f'switch to party slot {slot}', progress=True)
        self.battle_action = ('wait', 0)
        if self.s['battles'] > battles:
            if self.s['last_result'] == FLED:
                return False
            raise StoryFailure('unexpected battle end while switching')
        return True

    def pc_checks(self):
        yield from self.warp('HEARTHOME_CITY_POKECENTER_1F')
        f = self.s['field']
        computers = [(x, z) for (matrix, x, z), attr in self.tiles.items()
                     if matrix == f.get('matrix', f['map']) and attr & 0xff == 0x83]
        if not computers:
            # Walk toward the upper wall to observe tiles beyond the entrance.
            yield from self.walk(13, 6, 'approach Pokémon Center PC')
            f = self.s['field']
            computers = [(x, z) for (matrix, x, z), attr in self.tiles.items()
                         if matrix == f.get('matrix', f['map']) and attr & 0xff == 0x83]
        if not computers:
            raise StoryFailure('Pokémon Center PC tile not observed')
        x, z = min(computers, key=lambda p: abs(p[0]-f['x']) + abs(p[1]-f['z']))
        yield from self.walk(x, z+1, 'stand at Pokémon Center PC')
        for _ in range(8):
            yield from self.tick(UP)
        self.menu_target = None
        yield from self.wait(lambda: self.s['field']['busy'], 'boot Pokémon Center PC',
                             controls=lambda: (self.pulse(), None), limit=240)
        yield from self.wait(lambda: self.s.get('menu') and any('DEPOSIT' in v for v in self.s['menu']['choices']),
                             'access Pokémon storage PC', controls=self.menu_only_controls)
        count = self.s['party']
        original = self.s['mons'][-1][:]
        if count < 4 or original[5]:
            raise StoryFailure('PC round trip requires a caught Pokémon at end of party')
        baseline = list(self.s['boxed'])
        self.menu_target = 'DEPOSIT POK MON'
        yield from self.wait(lambda: bool(self.ui('storage')), 'open Deposit Pokémon', controls=self.menu_only_controls)
        self.menu_target = None
        yield from self.wait(lambda: self.s['party'] == count-1 and len(self.s['boxed']) == len(baseline)+1,
                             'deposit caught Pokémon', controls=self.storage_select(count-1), progress=True)
        deposited = next(mon for mon in self.s['boxed'] if mon not in baseline)
        if deposited[2:] != [original[0], original[4]]:
            raise StoryFailure('PC deposited the wrong Pokémon')
        self.checked('pc:deposit', pokemon=deposited)
        yield from self.leave_storage()
        deposited = yield from self.move_in_box(deposited, baseline)
        self.menu_target = None
        yield from self.wait(lambda: self.s.get('menu') and any('WITHDRAW' in v for v in self.s['menu']['choices']),
                             'return to Pokémon storage choices', controls=self.menu_only_controls)
        if 'COMPARE POK MON' in self.s['menu']['choices']:
            self.menu_target = 'COMPARE POK MON'
            yield from self.expect_storage_menu()
            yield from self.check_comparison()
            yield from self.leave_storage()
            yield from self.wait(lambda: self.s.get('menu') and 'WITHDRAW POK MON' in self.s['menu']['choices'],
                                 'return to PC after comparison', controls=self.menu_only_controls)
        self.menu_target = 'WITHDRAW POK MON'
        yield from self.wait(lambda: bool(self.ui('storage')), 'open Withdraw Pokémon', controls=self.menu_only_controls)
        self.menu_target = None
        yield from self.wait(lambda: self.s['party'] == count and len(self.s['boxed']) == len(baseline),
                             'withdraw deposited Pokémon', controls=self.storage_select(deposited[1], 'withdraw'), progress=True)
        withdrawn = self.s['mons'][-1]
        if self.s['boxed'] != baseline or withdrawn[0] != original[0] or withdrawn[4:] != original[4:]:
            raise StoryFailure('withdrawal changed Pokémon identity, held item or other PC slots')
        self.checked('pc:withdraw', pokemon=self.s['mons'][-1])
        yield from self.leave_storage()
        yield from self.return_to_field('log off PC')
        yield from self.warp('HEARTHOME_CITY')
        yield from self.save('pc')

    def expect_storage_menu(self):
        yield from self.wait(lambda: bool(self.ui('storage')), f'open {self.menu_target}', controls=self.menu_only_controls)
        self.menu_target = None
        yield from self.expect_ui('storage', 'wait for box controls', state=0)

    def check_comparison(self):
        yield from self.press(X)
        yield from self.expect_ui('compare', 'display stats', state=0)
        for page in (1, 2, 0):
            yield from self.press(R_BUTTON)
            yield from self.expect_ui('compare', f'display comparison page {page}', state=page)
        yield from self.press(B)
        yield from self.expect_ui('storage', 'return from comparison', state=0)
        self.checked('pc:compare', pages=3)

    def check_markings(self):
        yield from self.press(X)
        yield from self.expect_ui('markings', 'open filter bar', state=0, cursor=0, detail=0)
        for cursor, mask in ((1, 1), (2, 3)):
            yield from self.press(RIGHT)
            yield from self.expect_ui('markings', 'select filter', state=0, cursor=cursor)
            yield from self.press(A)
            yield from self.expect_ui('markings', 'combine filters', state=0, detail=mask)
        yield from self.press(B)
        yield from self.expect_ui('storage', 'close filter bar', state=0)
        yield from self.press(X)
        yield from self.expect_ui('markings', 'retain combined filters', cursor=2, detail=3)
        for cursor in (1, 0):
            yield from self.press(LEFT)
            yield from self.expect_ui('markings', 'select Clear', cursor=cursor)
        yield from self.press(A)
        yield from self.expect_ui('markings', 'clear filters', state=0, detail=0)
        yield from self.press(B)
        yield from self.expect_ui('storage', 'return to Move Pokémon', state=0)
        self.checked('pc:markings', cleared=True)

    def move_in_box(self, deposited, baseline):
        box, source, species, personality = deposited
        occupied = {mon[1] for mon in self.s['boxed'] if mon[0] == box}
        target = next((slot for slot in range(30) if slot not in occupied), None)
        if target is None:
            raise StoryFailure('no empty slot for PC move')
        moved = [box, target, species, personality]
        self.menu_target = None
        yield from self.wait(lambda: self.s.get('menu') and 'MOVE POK MON' in self.s['menu']['choices'],
                             'return to PC for Move Pokémon', controls=self.menu_only_controls)
        self.menu_target = 'MOVE POK MON'
        yield from self.expect_storage_menu()
        yield from self.check_markings()
        yield from self.wait(lambda: self.s['boxed'] == baseline, 'pick up deposited Pokémon',
                             controls=self.storage_select(source, 'move'), limit=900)
        yield from self.wait(lambda: self.s['boxed'] == sorted([*baseline, moved]), 'place in empty slot',
                             controls=self.storage_select(target, 'place'), limit=900)
        yield from self.leave_storage()
        self.checked('pc:move', source=deposited, destination=moved)
        return moved

    def storage_select(self, target, action='deposit'):
        # enum BoxMenuItem. Never confirm Release or Shift on an unexpected menu.
        expected = {'move': 34, 'place': 35, 'withdraw': 38, 'deposit': 39}[action]
        boxed = action != 'deposit'

        def controls():
            selector = self.ui('storage_box')
            if selector:
                return self.pulse() if selector['state'] == 3 else 0, None
            menu = self.ui('storage_menu')
            if menu:
                if menu['detail'] == expected:
                    return self.pulse(), None
                return self.pulse(UP), None
            ui = self.ui('storage')
            if not ui or ui['state'] != 0:
                return 0, None
            if ui['detail'] != (0 if boxed else 1):
                raise StoryFailure('unexpected storage cursor location')
            cursor = ui['cursor']
            if cursor == target:
                return self.pulse(), None
            columns = 6 if boxed else 2
            key = (DOWN if cursor // columns < target // columns else UP) if cursor // columns != target // columns else (RIGHT if cursor < target else LEFT)
            return self.pulse(key), None
        return controls

    def leave_storage(self):
        def controls():
            menu = self.ui('storage_menu')
            if menu:
                # Deposit mode asks "Continue operations?": choose No.
                return self.pulse() if menu['detail'] == 55 else self.pulse(DOWN), None
            return self.pulse(B), None
        yield from self.wait(lambda: self.s.get('app_name') == 'FieldMap_Main',
                             'close storage application', controls=controls, progress=True)

    # The story route from Hearthome to Veilstone is shared with the fourth gym.
    reach_solaceon = FourthGymController.reach_solaceon
    north_from_solaceon = FourthGymController.north_from_solaceon
    reach_route215 = FourthGymController.reach_route215
    cross_western_bridge = FourthGymController.cross_western_bridge
    cross_central_bridge = FourthGymController.cross_central_bridge
    reach_veilstone = FourthGymController.reach_veilstone

    def mall_checks(self):
        yield from self.warp('VEILSTONE_STORE_1F')
        self.menu_target = 'BUY'
        yield from self.approach(4, 'speak to department store vendor', counter=True)
        yield from self.buy('Potion', 'ITEM_POTION', 2)
        yield from self.return_to_field('close department store purchase')
        self.checked('mall:purchase')
        yield from self.warp('VEILSTONE_CITY')
        self.expected_final = self.saved_state()
        yield from self.tick(shot=1)
        yield from self.save('interactions')

    def verify_completion(self):
        super().verify_completion()
        if self.count('ITEM_POTION') < 2:
            raise StoryFailure('reloaded save lost department store purchase')
        if self.saved_state() != self.expected_final:
            raise StoryFailure('reloaded save changed party, badges, boxes, items, or money')
        self.checked('save:reload')


if __name__ == '__main__':
    raise SystemExit(main(Controller))
