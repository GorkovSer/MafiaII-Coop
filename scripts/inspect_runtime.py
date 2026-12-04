"""Read-only inspection of sourced SDK candidate pointers in an audited game.

No injection, game calls, hooks, writes or binary dumps. Output stays local.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import hashlib
import json
from pathlib import Path
import struct
import math
import time
from audit_game import PE
from factory_audit import inspect_factory
from story_audit import inspect_story
from save_stream_audit import inspect_save_stream
from save_layer_audit import inspect_postload_registrations, inspect_layer_registrations
from entity_audit import inspect_entity
from story_trace import collect_story_trace, validate_trace_options
from datastore_audit import inspect_datastore
from quest_audit import inspect_selected_quest, inspect_quest_tree
from save_selection_audit import inspect_continue_selection


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pid', type=int)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--sample-seconds', type=float, default=0)
    parser.add_argument('--story-sample-seconds', type=float, default=0)
    parser.add_argument('--story-interval-ms', type=int, default=100)
    parser.add_argument('--save-layer-callbacks', type=int, choices=range(11), action='append', default=[],
                        help='One-shot private layer0..10 registration catalogue; repeat up to11 distinct layers')
    parser.add_argument('--save-postload-callbacks', action='store_true',
                        help='One-shot private POSTLOAD registration catalogue; not execution/world proof')
    parser.add_argument('--save-data-owners', action='store_true',
                        help='Add bounded private constructor bindings; requires --save-layer-callbacks 5')
    parser.add_argument('--save-data-state', action='store_true',
                        help='Add private DATA23 word and at most64 child reader candidates; requires --save-data-owners')
    parser.add_argument('--save-data-records', action='store_true',
                        help='Add at most64 private DATA26 record candidates; requires --save-data-owners')
    parser.add_argument('--save-consumed-prefix', action='store_true',
                        help='One-shot private consumed-prefix hash, max2MiB; not loaded-checkpoint proof')
    parser.add_argument('--story-variables', action='store_true',
                        help='Include bounded named-variable candidates in the private story report')
    parser.add_argument('--story-quest', action='store_true',
                        help='Include bounded quest object candidates in the private story report')
    parser.add_argument('--story-objectives', action='store_true',
                        help='Include bounded nested objectives; implies --story-quest')
    parser.add_argument('--entity-guid', type=lambda value: int(value, 0), action='append', default=[])
    args = parser.parse_args()
    if args.story_objectives:
        args.story_quest = True
    try:
        validate_trace_options(args.story_sample_seconds, args.story_interval_ms)
        if not math.isfinite(args.sample_seconds) or not 0 <= args.sample_seconds <= 60:
            raise ValueError('Sample duration must be between 0 and 60 seconds')
        if args.sample_seconds and args.story_sample_seconds:
            raise ValueError('Choose position sampling or story sampling for one observation window')
        if len(args.save_layer_callbacks) > 11 or len(set(args.save_layer_callbacks)) != len(args.save_layer_callbacks):
            raise ValueError('Choose at most11 distinct SAVE layers')
        if args.save_postload_callbacks and 8 in args.save_layer_callbacks:
            raise ValueError('POSTLOAD already selects SAVE layer8')
        if args.save_data_owners and 5 not in args.save_layer_callbacks:
            raise ValueError('DATA owners require --save-layer-callbacks 5')
        if args.save_data_state and not args.save_data_owners:
            raise ValueError('DATA state requires --save-data-owners')
        if args.save_data_records and not args.save_data_owners:
            raise ValueError('DATA records require --save-data-owners')
        if args.save_layer_callbacks and (args.sample_seconds or args.story_sample_seconds):
            raise ValueError('SAVE layer catalogues require one-shot inspection without sampling')
        if args.save_postload_callbacks and (args.sample_seconds or args.story_sample_seconds):
            raise ValueError('POSTLOAD catalogue requires a one-shot inspection without sampling')
        if args.save_consumed_prefix and (args.sample_seconds or args.story_sample_seconds):
            raise ValueError('Consumed-prefix hashing requires a one-shot inspection without sampling')
    except ValueError as error:
        parser.error(str(error))
    k = c.WinDLL('kernel32', use_last_error=True)
    k.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
    k.OpenProcess.restype = w.HANDLE
    k.CloseHandle.argtypes = [w.HANDLE]
    k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, c.POINTER(w.DWORD)]
    k.ReadProcessMemory.argtypes = [w.HANDLE, c.c_void_p, c.c_void_p, c.c_size_t, c.POINTER(c.c_size_t)]
    k.GetExitCodeProcess.argtypes = [w.HANDLE, c.POINTER(w.DWORD)]
    handle = k.OpenProcess(0x1000 | 0x10, False, args.pid)  # QUERY_LIMITED_INFORMATION | VM_READ
    if not handle:
        raise c.WinError(c.get_last_error())
    try:
        path = c.create_unicode_buffer(32768)
        size = w.DWORD(len(path))
        if not k.QueryFullProcessImageNameW(handle, 0, path, c.byref(size)):
            raise c.WinError(c.get_last_error())
        data = Path(path.value).read_bytes()
        expected = '16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f'
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError('Refusing inspection of unknown EXE')
        pe = PE(data)

        def read(address, length):
            buf = c.create_string_buffer(length)
            count = c.c_size_t()
            if not k.ReadProcessMemory(handle, address, buf, length, c.byref(count)) or count.value != length:
                return None
            return buf.raw

        def u32(address):
            raw = read(address, 4)
            return None if raw is None else struct.unpack('<I', raw)[0]

        # Current audit assumes the preferred base; refuse if image isn't there.
        if read(pe.base, 2) != b'MZ':
            raise ValueError('Preferred image base unavailable; resolve relocation before inspecting')
        result = dict(schema=1, sha256=expected, pid=args.pid, memory_writes=0,
                      game_api_calls=0, interpretation='Candidate observations, not SDK validation',
                      candidates={})
        # The pinned on-disk CreateEntity dispatch reads this linked registry.
        # This records candidate constructors only; never call them here.
        factory = inspect_factory(u32(0x1abe8cc), u32,
            lambda target: bool(target and (pe.section_at_va(target) or {}).get('executable')))
        result['entity_factory_candidate'] = factory
        removal_manager = u32(0x1abe8dc)
        removal_vtable = u32(removal_manager) if removal_manager else None
        result['release_context_candidate'] = dict(
            pointer=removal_manager, vtable=removal_vtable,
            targets={f'{offset:02x}': u32(removal_vtable + offset) if removal_vtable else None
                     for offset in (0, 0x2c, 0x4c)}, ownership_verified=False)
        entity_manager = u32(0x1abe8d8)
        entity_vtable = u32(entity_manager) if entity_manager else None
        result['entity_manager_candidate'] = dict(pointer=entity_manager, vtable=entity_vtable,
            lookup_guid=u32(entity_vtable + 0x1c) if entity_vtable else None)
        result['entity_lookups'] = [inspect_entity(entity_manager, guid, read) for guid in args.entity_guid]
        for name, address in {'reborn_game': 0x1abfe14, 'rc4_game': 0x1aacd64,
                              'reborn_ticked_manager': 0x1abe8bc}.items():
            ptr = u32(address)
            vtable = u32(ptr) if ptr else None
            first = u32(vtable) if vtable else None
            section = pe.section_at_va(first) if first else None
            result['candidates'][name] = dict(
                global_readable=ptr is not None, pointer_nonzero=bool(ptr),
                pointee_readable=vtable is not None, vtable_first_readable=first is not None,
                first_target_executable=bool(section and section['executable']))
        # CGame.hpp's ICGame places local ped at +0x118. A candidate pointer
        # alone is not a validated object. Keep addresses in private output
        # for matching the actual vtable implementation to on-disk code.
        game = u32(0x1abfe14)
        player = u32(game + 0x118) if game else None
        vtable = u32(player) if player else None
        position = u32(vtable + 0x8c) if vtable else None
        result['local_player_candidate'] = dict(
            player_pointer=player, vtable=vtable, get_position_target=position,
            target_executable=bool(position and (pe.section_at_va(position) or {}).get('executable')),
            entity_guid=u32(player + 0x1c) if player else None)
        physics = u32(player + 0x190) if player else None
        physics_vtable = u32(physics) if physics else None
        result['local_player_candidate']['physics_position_target'] = (
            u32(physics_vtable + 0x54) if physics_vtable else None)
        result['save_manager_candidate'] = inspect_continue_selection(read)
        result['story_context_candidates'] = inspect_story(
            game, u32, read, result['save_manager_candidate']['ids'])
        if args.save_layer_callbacks:
            result['story_context_candidates']['layer_registrations'] = {
                str(index): inspect_layer_registrations(read,
                    lambda target: bool((pe.section_at_va(target) or {}).get('executable')), index,
                    data_owners=args.save_data_owners and index == 5,
                    data_state=args.save_data_state and index == 5,
                    data_records=args.save_data_records and index == 5)
                for index in args.save_layer_callbacks}
        if args.save_postload_callbacks:
            result['story_context_candidates']['postload_registrations'] = inspect_postload_registrations(
                read, lambda target: bool((pe.section_at_va(target) or {}).get('executable')))
        if args.save_consumed_prefix:
            result['story_context_candidates']['save_stream'] = inspect_save_stream(u32, read, True)
        if args.story_variables:
            result['story_context_candidates']['datastore'] = inspect_datastore(u32, read)
        if args.story_quest:
            result['story_context_candidates']['quest'] = inspect_selected_quest(read)
            result['story_context_candidates']['quest_tree'] = inspect_quest_tree(read, args.story_objectives)
        if args.story_sample_seconds:
            def alive():
                exit_code = w.DWORD()
                if not k.GetExitCodeProcess(handle, c.byref(exit_code)):
                    raise c.WinError(c.get_last_error())
                return exit_code.value == 259  # STILL_ACTIVE, retained handle.

            def sample_story():
                observation = inspect_story(u32(0x1abfe14), u32, read,
                                            result['save_manager_candidate']['ids'])
                if args.story_variables:
                    observation['datastore'] = inspect_datastore(u32, read)
                if args.story_quest:
                    observation['quest'] = inspect_selected_quest(read)
                    observation['quest_tree'] = inspect_quest_tree(read, args.story_objectives)
                return observation

            trace_started_utc_ms = time.time_ns() // 1000000
            result['story_trace'] = collect_story_trace(
                sample_story,
                alive, args.story_sample_seconds, args.story_interval_ms)
            result['story_trace']['started_utc_ms'] = trace_started_utc_ms
            result['story_trace']['catalogue_sampled_at_start'] = True
        model = u32(player + 0x60) if player else None
        if model:
            values = [read(model + offset, 4) for offset in (0x44, 0x54, 0x64)]
            if all(values):
                result['local_player_candidate']['model_position'] = [struct.unpack('<f', v)[0] for v in values]
        if args.sample_seconds:
            samples = []
            until = time.monotonic() + args.sample_seconds
            while time.monotonic() < until:
                game = u32(0x1abfe14)
                player = u32(game + 0x118) if game else None
                vtable = u32(player) if player else None
                target = u32(vtable + 0x8c) if vtable else None
                physics = u32(player + 0x190) if player else None
                physics_vtable = u32(physics) if physics else None
                getter = u32(physics_vtable + 0x54) if physics_vtable else None
                if target == 0x938250 and getter == 0x18ae690:
                    raw = read(physics + 0x1d8, 12)
                    xyz = struct.unpack('<fff', raw) if raw else None
                    if xyz and all(math.isfinite(v) and abs(v) < 1000000 for v in xyz):
                        samples.append(dict(t=time.monotonic(), guid=u32(player + 0x1c), xyz=xyz))
                time.sleep(0.2)
            result['position_samples'] = samples
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
        public = {k: v for k, v in result.items() if k not in (
            'local_player_candidate', 'position_samples', 'entity_factory_candidate',
            'story_context_candidates', 'story_trace', 'release_context_candidate', 'entity_manager_candidate', 'entity_lookups', 'save_manager_candidate')}
        selection = result['save_manager_candidate']
        public['save_manager_candidate'] = {key: selection[key] for key in (
            'status', 'entries', 'loaded_world_verified', 'checkpoint_verified', 'attempt_verified')}
        if 'story_trace' in result:
            trace = result['story_trace']
            public['story_trace'] = {key: trace[key] for key in (
                'schema', 'identity_verified', 'checkpoint_mapping_verified',
                'samples', 'stop_reason', 'elapsed_ms')}
            public['story_trace']['retained_observations'] = len(trace['transitions'])
        public['entity_lookups'] = [dict(status=item['status']) for item in result['entity_lookups']]
        public['entity_manager_candidate'] = dict(present=bool(entity_manager))
        public['release_context_candidate'] = dict(
            present=bool(removal_manager), ownership_verified=False,
            executable_slots={slot: bool(target and (pe.section_at_va(target) or {}).get('executable'))
                              for slot, target in result['release_context_candidate']['targets'].items()})
        story = result['story_context_candidates']
        public['story_context_candidates'] = {key: story[key] for key in (
            'identity_verified', 'candidate_matches_catalogue',
            'candidate_may_precede_completion', 'game_open', 'map_header_status')}
        public['story_context_candidates']['load_request'] = {
            key: story['load_request'][key]
            for key in ('status', 'loaded_world_verified')}
        cache = story['application_progress_cache']
        public['story_context_candidates']['application_progress_cache'] = {
            key: cache[key] for key in ('status', 'loaded_world_verified',
                'checkpoint_verified', 'attempt_verified', 'restore_execution_verified')}
        public['story_context_candidates']['load_chain'] = {
            key: story['load_chain'][key]
            for key in ('status', 'loaded_world_verified')}
        public['story_context_candidates']['save_stream'] = {
            key: story['save_stream'][key]
            for key in ('status', 'payload_extent_verified', 'loaded_world_verified')}
        if args.save_layer_callbacks:
            public['story_context_candidates']['layer_registrations'] = {
                index: dict(status=value['status'], callback_count=len(value['callbacks']),
                            execution_order_verified=False, loaded_world_verified=False)
                for index, value in story['layer_registrations'].items()}
        if args.save_postload_callbacks:
            postload = story['postload_registrations']
            public['story_context_candidates']['postload_registrations'] = {
                key: postload[key] for key in ('status', 'execution_order_verified', 'loaded_world_verified')}
            public['story_context_candidates']['postload_registrations']['callback_count'] = len(postload['callbacks'])
        public['story_context_candidates']['script_progress'] = {
            key: story['script_progress'][key]
            for key in ('status', 'identity_verified', 'checkpoint_mapping_verified')}
        public['entity_factory_candidate'] = {k: v for k, v in factory.items() if k != 'candidates'}
        public['entity_factory_candidate']['types'] = {
            name: dict(target_executable=item['target_executable'])
            for name, item in factory['candidates'].items()}
        print(json.dumps(public, indent=2))
        print('local_player_candidate_present=' + str(bool(player)))
        if args.sample_seconds:
            print('position_samples=' + str(len(samples)))
            print('position_changed=' + str(bool(samples and any(s['xyz'] != samples[0]['xyz'] for s in samples))))
    finally:
        k.CloseHandle(handle)


if __name__ == '__main__':
    main()
