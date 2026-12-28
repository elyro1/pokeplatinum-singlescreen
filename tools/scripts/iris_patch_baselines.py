"""Reconstruct retail bases for Iris's appended resources without storing archives."""
import functools
import json
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOUND = 'data/sound/pl_sound_data.sdat'
# The end of generated/text_banks.txt: the follower dialogue, the Pokédex's metric units,
# then the route encounters Pokétch app, the Pokétch app picker, the run setup/Nuzlocke text, the
# legendaries' dialogue, the travellers' and the weather forecast's.
APPENDED_TEXT_BANKS = (
    'following_pokemon',
    'species_weight_metric',
    'species_weight_gira_metric',
    'species_height_metric',
    'species_height_gira_metric',
    'poketch_route_encounters',
    'poketch_app_picker',
    'nuzlocke',
    'legendaries',
    'travellers',
    'poketch_weather_forecast',
)
# The end of scripts.order
APPENDED_SCRIPTS = ('scripts_legendaries', 'scripts_travellers')
# Tracked text banks that only append messages, with their retail message counts.
APPENDED_MESSAGE_BANKS = {
    'fight_area': 52,
    'iron_island': 6,
    'unk_0360': 8,
    'scratch_off_cards_app': 13,
    'trainer_class_names': 105,
    'trainer_class_names_with_articles': 105,
}
# Event files that only append object events: (retail objects, added objects).
APPENDED_OBJECT_EVENTS = {
    'events_fight_area': (32, 3),
    'events_iron_island': (2, 1),
    'events_route_220': (10, 1),
    'events_route_209_lost_tower_5f': (2, 1),
    'events_stark_mountain_room_3': (11, 1),
    'events_mt_coronet_b1f': (24, 1),
    'events_spear_pillar': (6, 1),
    'events_victory_road_1f_room_3': (0, 1),
}
# Only adds lines to the source; the retail member is rebuilt from the compiled script.
IRIS_SCRIPT = 'scripts_iron_island'


def build_tool(build, name):
    # Use Meson's actual Windows filename rather than relying on suffix lookup.
    path = build / 'tools' / name / name
    executable = path.with_suffix('.exe')
    return str(executable if executable.is_file() else path)


def remove_script_entry(data, index, count, end=None):
    """Remove an appended entry; offsets are relative to the following word."""
    data = bytearray(data[:end])
    del data[index * 4:index * 4 + 4]
    for i in range(index):
        value = struct.unpack_from('<I', data, i * 4)[0]
        struct.pack_into('<I', data, i * 4, value - 4)
    return bytes(data)


@functools.lru_cache(maxsize=None)
def resources(build, members):
    """Return retail member lists for added/changed NARCs, plus retail SDAT."""
    result = {}
    with tempfile.TemporaryDirectory(prefix='iris-baselines-') as temp:
        work = Path(temp)
        # Re-encode the original portions of changed text banks with their retail keys.
        text = members((build / 'res/text/pl_msg.narc').read_bytes())
        order = [s.removeprefix('TEXT_BANK_').lower() for s in
                 (ROOT / 'generated/text_banks.txt').read_text().splitlines()]
        # New banks are not part of the retail archive. Keep them out of the
        # baseline so the patcher appends them at startup.
        appended = len(APPENDED_TEXT_BANKS)
        if len(text) != len(order) or tuple(order[-appended:]) != APPENDED_TEXT_BANKS:
            raise ValueError('Unexpected appended text bank order')
        text = text[:-appended]
        for name, source, count in [
            *((bank, ROOT / 'res/text' / (bank + '.json'), messages)
              for bank, messages in APPENDED_MESSAGE_BANKS.items()),
            ('npc_trainer_names', build / 'res/trainers/npc_trainer_names.json', 928),
        ]:
            data = json.loads(source.read_text())
            data['messages'] = data['messages'][:count]
            source = work / (name + '.json')
            source.write_text(json.dumps(data))
            output = work / name
            subprocess.run([build_tool(build, 'msgenc'), '-e', '--json', '-c',
                            str(ROOT / 'tools/msgenc/charmap.txt'), str(source), str(output)], check=True)
            text[order.index(name)] = output.read_bytes()
        result['msgdata/pl_msg.narc'] = (build / 'res/text/pl_msg.narc', text)

        archive = build / 'res/field/scripts/scr_seq.narc'
        scripts = members(archive.read_bytes())
        order = (ROOT / 'res/field/scripts/scripts.order').read_text().splitlines()
        appended = len(APPENDED_SCRIPTS)
        if len(scripts) != len(order) or tuple(order[-appended:]) != APPENDED_SCRIPTS:
            raise ValueError('Unexpected appended script order')
        scripts = scripts[:-appended]
        index = order.index(IRIS_SCRIPT)
        data = scripts[index]
        iris_start = 16 + struct.unpack_from('<I', data, 12)[0]
        scripts[index] = remove_script_entry(data, 3, 4, iris_start)
        index = order.index('scripts_battles')
        scripts[index] = remove_script_entry(scripts[index], 928, 930)
        result['fielddata/script/scr_seq.narc'] = (archive, scripts)

        archive = build / 'res/field/events/zone_event.narc'
        events = members(archive.read_bytes())
        order = (ROOT / 'res/field/events/zone_event.order').read_text().splitlines()
        for name, (retail, added) in APPENDED_OBJECT_EVENTS.items():
            index = order.index(name)
            data = bytearray(events[index])
            objects = 4 + struct.unpack_from('<I', data)[0] * 20
            assert struct.unpack_from('<I', data, objects)[0] == retail + added
            struct.pack_into('<I', data, objects, retail)
            del data[objects + 4 + retail * 32:objects + 4 + (retail + added) * 32]
            events[index] = bytes(data)
        result['fielddata/eventdata/zone_event.narc'] = (archive, events)

        for name, path in [('trdata', 'poketool/trainer/trdata.narc'),
                           ('trpoke', 'poketool/trainer/trpoke.narc')]:
            archive = build / ('res/trainers/' + name + '.narc')
            result[path] = (archive, members(archive.read_bytes())[:928])
        archive = build / 'res/trainers/trtblofs.narc'
        result['poketool/trmsg/trtblofs.narc'] = (archive, [members(archive.read_bytes())[0][:928 * 2]])
        for path, relative, count in [
            ('data/mmodel/mmodel.narc', 'res/graphics/field_sprites/field_sprites.narc', None),
            ('poketool/pokegra/pl_otherpoke.narc', 'res/pokemon/pl_otherpoke.narc', 253),
            ('poketool/trgra/trfgra.narc', 'res/trainers/classes/trfgra.narc', 105 * 5),
        ]:
            archive = build / relative
            files = members(archive.read_bytes())
            result[path] = (archive, files[:count] if count is not None else files[:-1])
        # The original SDAT rebuilds exactly from its original registry and unchanged files.
        registry = json.loads((ROOT / 'res/sound/pl_sound_data.json').read_text())
        assert registry['seqInfo'][-1]['name'] == 'SEQ_BA_IRIS'
        registry['seqInfo'].pop()
        source = work / 'sound.json'
        source.write_text(json.dumps(registry))
        output = work / 'sound.sdat'
        subprocess.run([build_tool(build, 'nitrosfx'),
                        str(build / 'res/sound/pl_sound_data.sdat.p'), str(output), str(source), '-symb'], check=True)
        sound = output.read_bytes()
    return result, sound
