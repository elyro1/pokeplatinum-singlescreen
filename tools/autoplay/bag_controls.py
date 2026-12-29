"""Normal-input Bag and shop controls shared by story and interaction routes."""
from first_gym import A, B, DOWN, LEFT, RIGHT, ROOT, UP, StoryFailure


class BagControls:
    def __init__(self, build, start_at=None):
        super().__init__(build, start_at)
        self.items = {name: i for i, name in enumerate((ROOT / 'generated/items.txt').read_text().splitlines())}

    def ui(self, name):
        ui = self.s.get('ui')
        return ui if ui and ui['name'] == name else {}

    def count(self, item):
        return dict(self.s.get('inventory', [])).get(self.items[item], 0)

    def cancel_controls(self):
        return self.pulse(B), None

    def field_ready(self):
        return self.s.get('app_name') == 'FieldMap_Main' and self.idle() and not self.s.get('menu')

    def return_to_field(self, label):
        self.menu_target = None
        yield from self.wait(self.field_ready, label, controls=self.cancel_controls, progress=True)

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

    def bag_ui(self):
        return self.ui('bag_grid') or self.ui('bag_list')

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

    def bag_action(self, item, pocket, action):
        yield from self.open_feature('BAG', 'BagApplication_Main')
        yield from self.select_item(item, pocket)
        yield from self.choose(action)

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

    def purchase(self, label, item, quantity):
        before, money = self.count(item), self.s['money']
        self.menu_target = label.upper()
        yield from self.wait(lambda: self.count(item) >= before + quantity,
                             f'buy {quantity} {label}', controls=self.shop_controls(quantity), progress=True)
        if self.s['money'] >= money:
            raise StoryFailure('purchase did not deduct money')
        return before, money

    def touch_button(self, x, y):
        return 0, (x, y) if self.s['frame'] % 8 == 0 else None

    def auto(self):
        # A reaches the command menu one frame before the bridge can report it.
        # Wait for the menu so a remembered Bag or Fight choice cannot win the race.
        if (self.s.get('app_name') == 'ApplicationMain_Battle' and not self.s.get('battle')
                and not self.s.get('ui') and not self.s.get('menu') and self.s.get('text', '').startswith('What will ')):
            return 0, None
        action = getattr(self, 'battle_action', None)
        if self.s.get('battle') and self.s['battle']['type'] & 1 and (not action or action[0] not in ('medicine', 'restore')):
            return super().auto()
        if action:
            mode, slot = action
            bag = self.ui('battle_bag')
            if bag:
                if bag['state'] == 1:
                    if mode == 'restore':
                        # Full Restore is the story party's only status medicine.
                        return self.touch_button(64, 112)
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
