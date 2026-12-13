# GAME_MAIN_FIRST: separate INIT compatibility path

2026-12-05; pinned static evidence and registration diagnostics for issue36.
No new game launch or native runtime changes for this stage.

## Separate Application callbacks

The constructor creates three distinct SAVE subobjects. Do not transfer the
behavior/stream format of one to another simply because they share an owner.

| Subobject | Priority/name | Reader | Registration |
| --- | --- | --- | --- |
| Application+0xac, table0x18f4f6c | 0/GAME_MAIN_FIRST | 0x48be80 ->0x473a10 | INIT1 |
| Application+0x94, table0x18f4f54 | 24/Application candidate | 0x507f60 ->0x507b30 | 10/0/1/8/4/9 |
| Application+0xa0, table0x18f4f60 | 12/separate callback | 0x507f70 ->0x507e80 | DATA_DEPENDENT3 |

GAME_MAIN_FIRST name comes from the pinned priority0 name resolver0x11bc990,
not a guessed SDK name. Its constructor supplies priority0 and stores the
multiply-before-XOR name hash and priority via0x11bcbb0. Registration0x473814
passes Application+0xac to layer1. Exact-byte checks cover these links, both
thunks and the method table. Registration is not execution/lifetime proof.

## INIT behavior and consequences

CGame table0x190af18 slot+0x1c resolves to0x5b5b30, which reads
((game.flags>>1)&1): the existing game_open bit, not a unique checkpoint.

GAME_MAIN_FIRST's reader consumes stream values before checking that bit.
When the world is open, it compares the saved mission number with the current
script variable and can refuse(AL0). It then compares missionPart. A different
saved part has a fallback comparison against Application+0xbc; if accepted,
0x473b72 calls the missionPart setter. Therefore this callback is NOT a passive
compatibility query and must not be called from the mod to test readiness.
The x87 conditional branches and setter/refusal paths are byte-pinned; complete
floating-point error semantics and every external side effect remain unaudited.

When game_open is false,0x473afa bypasses those progress comparisons. By contrast,
the separate Application24 INIT path bypasses its progress/cache writes when
game_open is true. These complementary branches explain why one callback or a
cached pair cannot alone establish that a particular restore completed. Mapping
each branch to every actual Continue/restart/error case remains pending.

After the accepted/bypassed comparison,0x473b8a dispatches event32(load_started),
then stores an earlier stream value into another manager's+0x28 and finalizes
the stream before returning. This event occurs INSIDE an INIT callback, not at
the original user load request and not after all restored goals. The existing
Application24 POSTLOAD dispatches event33 inside its own callback later; it too
is not an all-layers commit barrier. Neither local event counter is a causal
host attempt ID. No temporal relation on another thread is established here.

## Diagnostic change and checks

The bounded layer catalogue now recognizes GAME_MAIN_FIRST only with the exact
table/reader, priority0, name hash and INIT1. A changed known registration refuses
the entire observation; unknown tables remain generic candidates. Closing
mutation clears callbacks and slot lists. Execution/world proof flags stay false.
No additional pointers are followed and existing read/byte budgets are unchanged.

- New5 synthetic registration groups PASS; all32 layer groups PASS.
- Full pinned EXE/hash audit PASS, including existing checks.
- Full Python discovery184 tests PASS,17.355s.
- No native rebuild, new game/network/two-PC test or package replacement: only
  passive Python diagnostics/static evidence changed. The agreed local preview
  remains the source177d814 package in PREVIEW_CHECKPOINT_20261205.md.

Next inspect the outer SAVE-service call and its complete return/failure path
before designing an opt-in transaction observation. A new host attempt must be
bound to a requested transition and verified local restoration, not allocated
from GAME_MAIN_FIRST/event32/cache values alone. Issue36 stays open.
