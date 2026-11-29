"""Read-only animation ABI evidence; never loads/calls the target EXE.

New, unexecuted source during the user's test hold. Static matches cannot
authorize an animation backend or establish game-thread/lifetime safety.
"""
import argparse
import hashlib
import json
from pathlib import Path

from audit_game import PE, PEError

EXPECTED = "16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f"
FINGERPRINTS = (
    ("play_owner_dispatch", 0x994647, "8b0e8b118b4220ffd0"),
    ("play_controller_guard", 0x99468e, "8b0e83b9a800000000"),
    ("play_allocation_c8", 0x9946f9, "68c8000000e8fdbba7ff"),
    ("play_ctor_call", 0x994734, "e857c0fbff"),
    ("play_command_vtable", 0x95079e, "c70604609601"),
    ("play_return_8_words", 0x9947a7, "c22000"),
    ("stop_proxy_owner_script", 0xd6d04e, "8b46088b88a4000000"),
    ("stop_proxy_jump", 0xd6d058, "e95377c2ff"),
    ("stop_allocation_18", 0x9947c3, "6a18e836bba7ff"),
    ("stop_command_vtable", 0x9947db, "c70688118f01"),
    ("reset_proxy_owner_script", 0xd6f38e, "8b46088b88a4000000"),
    ("reset_proxy_jump", 0xd6f398, "e993e4c2ff"),
    ("reset_native_controller", 0x99d833, "8b0e83b9a800000000"),
    ("reset_controller_subobject", 0x99d84b, "8b88a800000083c144"),
    ("reset_tail_jump", 0x99d855, "e9e6faffff"),
    ("framewrapper_vtable_install", 0xac7a00, "c701e0d69601"),
    ("framewrapper_adapter_allocation", 0xac7a2c, "6a08e8fd9d93ff"),
    ("framewrapper_adapter_owner", 0xac7a3a, "897004c700b0d69601"),
    ("framewrapper_adapter_store", 0xac7a43, "898680000000"),
    ("framewrapper_adapter_owner_getter", 0xac7990, "8b4104c3"),
    ("framewrapper_adapter_stub", 0x4426a0, "c20400"),
    ("framewrapper_adapter_constant", 0x4426f0, "b82054ac01c3"),
    ("framewrapper_adapter_retire_forward", 0xad0490, "8b4904e9c875ffff"),
    ("framewrapper_adapter_clear", 0xac7a76, "c7868000000000000000"),
    ("model_clone_field80", 0x14ec90b, "8b8780000000898680000000"),
    ("model_clone_worker_call", 0x14ec929, "e852f9ffff"),
    ("model_clone_global_scratch", 0x14ec28f, "a30827ac01c7050426ac0100000000"),
    ("legacy_play_function_tail", 0xd7fc62, "5fb8010000005e83c418c3"),
    ("legacy_finished_overlapping_instruction", 0xd6fd3e, "8b4e085ee909ba71ff"),
    ("reset_embedded_release_slot", 0x99d392, "8d8e88000000e893c6a8ff"),
    ("reset_embedded_clear_pair_call", 0x99d3fe, "e81d5ffaff"),
    ("reset_embedded_clear_commands", 0x99d423, "8b8ea00000006a016a01e87e02fbff"),
    ("reset_embedded_saved_command", 0x99d433, "8dbe840000008bcc57e8afcba8ff"),
    ("reset_embedded_add_command", 0x99d441, "8b8ea00000006a00e8b2fffaff"),
    ("controller_activates_command_initialization", 0x9961ba, "8d4e44e8ee96fcff"),
    ("saved_move_command_vtable", 0x95f8d2, "c700b0148f01"),
    ("saved_stand_allocation", 0x95f905, "6a20e8241faaff"),
    ("saved_stand_command_vtable", 0x95f91d, "c700d4118f01"),
    ("saved_stand_assignment", 0x95f932, "8d8e84000000e873a2acff"),
    ("stand_initializer_descriptor", 0x936f94, "c7410890dfcb01"),
    ("stand_descriptor_enter", 0xef5aa7, "b8506f910033c9a390dfcb01"),
    ("stand_descriptor_update", 0xef5ab3, "b8a06f9100"),
    ("stand_enter_physics", 0x916f53, "8b8e900100008b018b501c"),
    ("stand_finish_physics", 0x917013, "8b8f900100008b118b46188b522450ffd2"),
    ("physics_position_getter", 0x18ae690, "8d81d8010000c3"),
    ("physics_pair_getter", 0x18ae6e0, "8d8114020000c3"),
    ("physics_record_acquire", 0x18b8050, "8b4424046bc05c0381d002000066ff4004c20400"),
    ("physics_record_release_count", 0x18d05e3, "6bc05c66ff4c3804"),
    ("physics_handle_release_count", 0x18b7ea6, "6bc05c0381d002000066ff4804"),
    ("reset_pair_source", 0x919e70, "8b89900100008b018b505c"),
)


def audit(path):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != EXPECTED:
        raise ValueError("Unknown EXE; no animation interpretation permitted")
    pe = PE(data)
    if pe.machine != 0x14c or pe.base != 0x400000:
        raise PEError("Unexpected animation image layout")
    matched = []
    for label, address, signature in FINGERPRINTS:
        expected = bytes.fromhex(signature)
        section = pe.section_at_va(address)
        if not section or not section["executable"]:
            raise PEError("Animation evidence is not in executable file data")
        offset = address - pe.base - section["rva"]
        if offset < 0 or len(expected) > section["raw_size"] - offset:
            raise PEError("Animation evidence exceeds section raw data")
        if pe.take(section["raw_offset"] + offset, len(expected)) != expected:
            raise ValueError(f"Animation evidence mismatch: {label}")
        matched.append({"label": label, "va": f"0x{address:08x}", "bytes": signature})
    return {
        "schema": 1, "exe_sha256": EXPECTED, "evidence": "static_file_only",
        "fingerprints": matched, "runtime_calls_allowed": False, "game_verified": False,
        "play": {"entry": "0x00994630", "this": "HumanScript; first word Human",
                 "stack_bytes": 32, "command_allocation_bytes": 200},
        "stop": {"sdk_address": "0x00d6d040", "is_humanscript_entry": False,
                 "proxy_human_offset": 8, "human_script_pointer_offset": 164,
                 "native_target_candidate": "0x009947b0"},
        "reset": {"sdk_address": "0x00d6f380", "is_humanscript_entry": False,
                  "native_target_candidate": "0x0099d830",
                  "embedded_target": "0x0099d340", "controller_subobject_offset": 68,
                  "clears_human_command_queues": True, "readds_saved_command": True,
                  "saved_command": {"type": "Stand", "vtable": "0x018f11d4",
                                    "allocation_bytes": 32, "controller_field_offset": 200,
                                    "descriptor": "0x01cbdf90", "enter": "0x00916f50",
                                    "update": "0x00916fa0", "physics_handle_offset": 24},
                  "physical_stop_verified": False},
        "framewrapper": {"vtable": "0x0196d6e0", "adapter_getter": "0x00ac7a20",
                         "adapter_allocation_bytes": 8, "adapter_vtable": "0x0196d6b0",
                         "adapter_owner_offset": 4, "adapter_field_offset": 128,
                         "adapter_behavior": "owner getter, no-op slots, constant and teardown",
                         "animation_interface_verified": False},
        "model_clone": {"entry": "0x014ec8f0", "worker": "0x014ec280",
                        "global_scratch": ["0x01ac2708", "0x01ac2604"],
                        "independent_animation_controller_verified": False},
        "physics_records": {"candidate_vtable": "0x01a72a58", "stride": 92,
                            "table_pointer_offset": 720, "free_head_offset": 732,
                            "acquire": "0x018b8050", "release_pointer": "0x018d05c0",
                            "release_handle": "0x018b7ea0", "count_word_offset": 4,
                            "acquire_is_read_only": False, "live_layout_verified": False},
        "rejected_legacy_entries": {
            "0x00d7fc50": "Function tail with unmatched stack/register restoration",
            "0x00d6fd40": "Inside mov ecx,[esi+8] at 0x00d6fd3e",
            "0x00d6fd70": "Proxy layout/target do not establish StopAnimation(char)",
        },
        "limitations": ["No animation-name catalogue", "No animation Sync lifetime acceptance",
                        "No AI arbitration/physical-stop proof", "No FrameWrapper animation API"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    print(json.dumps(audit(args.exe), indent=2))


if __name__ == "__main__":
    main()
