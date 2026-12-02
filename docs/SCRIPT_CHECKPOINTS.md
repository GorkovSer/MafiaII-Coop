# Script part, story event and save slot

Static findings, 2026-11-19. These are observations of chapter 3 bytecode,
not runtime acceptance or a campaign-wide checkpoint model. No Lua VM or game
was executed. Original assets and extracted chunks remain local and ignored.

Archive: `pc/sds/missionscript/m03_main.sds`, SHA256
`c3600efe7cffdaca8771bb787f2132774126f0a3aeb8fc37a40c24e3b35e1e1e1c`.
The Script resource contains four chunks. Prototype paths below start at root
`0`; child indices and instruction PCs are zero-based.

## Part selection

`M03Parts.lua`, chunk SHA256
`b614e4ed5d990b291e0c7c333425d21439d9cf12c72d220717d22ab380a25ece`:

- Prototype `0/1`, byte offset 547, debug lines 16–39: PCs 4–8 read
  `game.datastore:GetNumber("missionPart")`; PCs 10–15 read `missionNumber`.
  Six branches compare the part with 1 through 6 and call the corresponding
  part function.
- Prototypes `0/3` through `0/7`, offsets 2816/3298/3780/4262/4744:
  PCs 16–21 call datastore `SetNumber` for `missionPart`, with values 2–6
  respectively.

Thus missionPart is a part selector in this inspected chapter. This does not
establish its range in other chapters or prove checkpoint uniqueness.

## Save event and save slot

`M03Saves.lua`, chunk SHA256
`7c7554d541d6e2d7d418f30c91b43999fc986a9f09e685dac3db5d282f05cb48`:

- Root `0`, offset 12, PCs 0–35 constructs `listOfSaves`: story ID 300 has
  type `chapter`; IDs 305, 310, 315, 320, 321, 322, 323, 324, 325 and 330
  have type `progress`.
- `0/1`, offset 540, debug lines 26–39 matches its supplied story ID to this
  table. PCs 15–19 call `game.game:SaveGame(supplied_story_id)` for the chapter
  branch. PCs 26–30 call `game.game:SaveGame(1)` for the progress branch.
  This function does not set missionNumber or missionPart.
- `0/2`, offset 816, debug lines 41–49 handles a message and passes its third
  field to the save function. The story event ID is distinct message data.

Part selector, save event ID and save slot therefore need separate treatment.
Multiple progress events target the same SaveGame argument. This is NOT a
runtime demonstration of two distinct checkpoints sharing the same script pair:
external code could change the pair before these calls, and reachability has
not been established. Uniqueness of the pair remains unproven. Do not authorize
remote actors or checkpoint restoration from that pair alone.

## M02 quest objectives: text identity repeats (2026-11-29)

Local Russian override `pc/sds_ru/missionscript/m02_main.sds`, SHA256
`cb96b1821c1c4a6daa7a96e53d0844f18c6024c80f2b5b0693b0b8bb26308ade`.
Third decoded Lua header in the inspected payload (not a claimed SDS resource
index), raw chunk SHA256
`51b79c932fdfcf690021ef0c68b28657b6ea185f8f119a5a5c886ffa957fefb5`:

- Prototype `0/0`, offset5244, debug lines300–310, PCs6–14 constructs
  NewQuest with key2/kind12; PCs16–19 sets name QUEST_MAIN_02 and PCs20–24
  adds it to the quest manager.
- `0/1`, offset5676, lines312–322, PCs3–7 calls AddObjective with nameText;
  PCs8–11 sets its name. A later instance can reuse the same text.
- `0/3`, offset6219, lines333–344, PCs3–8 sets the child to the objective
  FINISHED enum, then handles optional next-objective/removal work.
- `0/21`, offset14424, lines712–714 sets the parent quest FAILED enum.
- Root PC70 assigns nameText0251010003; PC91 stores the table under goToJoe.
  It contains map target82.3615/888.55/-13.3226 and GPS target123.118/884.786.

This is static reference evidence, not control-flow/reachability proof. Local
asset bytes/full disassembly remain private; no extractor or asset is shipped.
The real loaded tree in session20261129-093744-547 had quest2/kind12 and two
different children with numeric text251010003: one FINISHED, one IN_PROGRESS.
The goToJoe completion transition was not reached during this acceptance.

Pinned EXE AddObjective binding0xaa07c0 reaches0xa99660, which calls0xe754c2
with text/base10/null secondary argument, then0xa995c0 with its result and
original string. The latter allocates a fresh32-byte child via0xa22840 and
appends its pointer to parent vector begin/end/capacity+0x38/0x3c/0x40.
There is no text uniqueness lookup before that allocation. Child+8 is parent,
+0xc state, +0x10 text-derived value. Exact-byte audit covers these spans.
Do not promote text, slot or a process pointer to a cross-client objective ID.

Prototype `0/2`, offset5987, lines324–331 is the script RemoveObjective body:
PCs0–15 invoke removal of owner/map/VIP registrations; PC16 clears objectiveID.
There is no direct native child erase call in this function body. Side effects
of all called helpers are not established. Combined with observed retained
finished children, this means a cleared script reference is not deletion proof.

FindObjectiveByName binding0x1aa9980 ->0xa53f00 ->0xa4de50 converts the supplied
name to a two-word token through0x181d0d0, then0xa3e000 walks the vector from
the end, calling0xa22910 to compare child+0x18/+0x1c. The conversion algorithm
is not claimed here. Both old and active goToJoe children had the same token
in the later real snapshot; even a complete token cannot identify the attempt.

## Static reader

`scripts/read_lua51.py` accepts an already extracted raw chunk. For example:

```powershell
python scripts/read_lua51.py <local-chunk.luac> --watch missionNumber missionPart SaveGame
```

It emits a chunk hash and matching references with prototype/PC coordinates;
it does not emit source, constant tables or full disassembly. The supported
header is exactly `1b4c75615100010404040400` (the observed Lua 5.1 PC layout).
Input is capped at 8 MiB, 4096 prototypes, depth 64 and 200000 instructions.
Counts, bounds, string terminators, relevant constant indices and instruction
extension lengths are checked. This is not a full bytecode verifier or control
flow analysis. Output explicitly says `executed=false` and
`reachability_verified=false`.

Independently written using the official format and opcode references:
[Lua undumper](https://www.lua.org/source/5.1/lundump.c.html),
[Lua opcodes](https://www.lua.org/source/5.1/lopcodes.h.html).
An SDS extractor is not included in this stage; original assets must not be
committed. Static reads of six local chunks completed, including four M03
chunks and one each from M01part2 and M02_mission_end. The latter two did not
contain the watched references; this narrow result says nothing campaign-wide.

Next: trace the native SaveGame binding and story event producer, then, only
after the user resumes tests, correlate actual checkpoint/failure/reload events
with script progress, save event data and host transition generation.
