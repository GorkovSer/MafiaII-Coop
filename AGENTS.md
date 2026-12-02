# Project instructions

## Start with the current task

- Follow the latest user instructions and file ownership boundaries in the chat.
  Dated permissions, pauses and next actions in reports are historical; they
  do not authorize a new game launch or expand the current task.
- Read `docs/COAUTHOR_HANDOFF.md` at task start and review it before each commit.
  Update ownership, results, limitations and next action in the same commit
  when they change. Keep it concise; evidence belongs in `TESTING.md` or the
  relevant technical document. Read only documents needed for the task.

## Scope and evidence

- Goal: two-player MAIN STORY co-op in Mafia II Classic through Radmin VPN,
  with host progression, combat, vehicles, transitions and saves. Requirements:
  `docs/REQUIREMENTS.md`; stage criteria: `ROADMAP.md`.
- User requires coop-anything: use the pinned tools/playbook described in
  `docs/COOP_ANYTHING_INTEGRATION.md`. Its default QA/Steam/public-contribution
  workflow does not override the current task, test hold or Radmin target.
- Distinguish source inspection, compilation, synthetic/loopback tests, one game,
  two real clients and two-PC Radmin gameplay. A visual avatar is not campaign
  support. Record failures and unverified behavior as well as passes.
- Keep raw authority separate from delayed render poses. Preserve freshness,
  scope, packet identity and withdrawal guards. Never infer physical world
  agreement from missionPart, a load request, counter or visual-scene key.
- Verify addresses against the pinned EXE before use. Do not initialize upstream
  bulk patches, disable story/save systems or copy freeride startup.
- Before Human/AI changes read `docs/HUMAN_CONTROL.md` and `docs/SCRIPT_MOVE.md`:
  ownership, intrusive references and teardown are mandatory. Do not zero
  borrowed pointers or manipulate free lists. END_REQUESTED, terminal state
  and queue absence do not prove physical stop or deletion.

## Builds and game tests

- Dependencies are pinned in `dependencies/`. Build/packaging commands:
  `docs/BUILD_PACKAGING.md`; module-specific checks live in its handoff.
  Run checks appropriate to the change; documentation cleanup needs no game.
- Before authorized UI tests read `docs/GAME_UI.md`. Launch only our isolated
  diagnostic session, windowed on DISPLAY2, with Mafia audio muted before launch.
  Do not mute other applications or close an existing user game.
- Use guarded native input on the known menu path: repeated Enter until loading
  starts; exit with Alt+F4 immediately followed by Enter. Verify session, PID,
  creation time, EXE hash and foreground; stop input on load/focus loss.
- Preserve the original profile. After normal exit inspect child/launcher exit
  codes, profile diff and model lifetime balance. Raw reports remain private.

## Commits and distribution

- Use a separate `codex/` branch and PR unless the user directs integration.
  Fetch first, preserve concurrent work, stage explicit files, inspect staged
  diff and verify the pushed branch hash. No force push, history rewrite,
  remote branch deletion or self-merge. See `docs/GITHUB.md`.
- Never publish credentials, private logs/dumps, game resources, build products,
  temporary clones or saves/backups. `.gitignore` cannot protect tracked files.
  The sole approved save exception is `testdata/story-save.zip` with its manifest
  and `docs/TEST_SAVE.md`; install only into an isolated test profile.
- Do not change repository visibility/access. Releases require the corresponding
  stage criteria; unfinished packages are prereleases with explicit two-PC test
  status. No background publishing is configured.
