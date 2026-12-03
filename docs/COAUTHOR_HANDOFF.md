# Текущее состояние и передача работы

Сверено 2026-12-03. Продолжаем одну ветку codex/quest-goal-acceptance-20261202
/ PR32 поверх development5f9077e (PR33 уже merged). Новых веток не создавать.
Текущие тесты разрешены: изолированный профиль, DISPLAY2/windowed, mute watcher
готов ДО запуска, два Escape для интро, штатный выход с проверкой профиля.

- Две actual ошибки quick rejoin исправлены: busy reason3 отделён от permanent
  refusal1; pre-ready channel1 STATE может обогнать WELCOME и теперь только
  отбрасывается без identity/deadline/authority. Native4d9e594 full build,
  test-probe/network/static analysis PASS. Третий двух-game bad_wifi прогон:
  два busy/backoff -> ready, свежие poses с обеих сторон,6/6 моделей, все
  exits0/profile0. Оба предшествующих провала: BUSY_REJOIN_HANDOFF.md.
- Named quest lookup и opt-in owner transition diagnostics native143f705:
  full runtime/test-probe PASS, full Python78 PASS, focused O0/O2 PASS.
  Последний game smoke20261203-010527-829:50 групп/29OBSERVED,
  27RESET/2BASELINE/21UNCHANGED/0terminal, pause/resume, exits0/profile0.
  Первый integration smoke не сравнивал снимки из-за routine5/7 callbacks;
  исправлено, regression воспроизведён. QUEST_TRANSITION_EVIDENCE.md.
- Новый capture budget: optional QuestObservationSamples1..1200, default240,
  strict INI/preamble/audit bounds. Focused C O0/O2 /18 Python audit groups /
  launch options PS7/PS5.1 PASS. Native85364df full build/test-probe, Python80
  PASS; actual1200 complete groups/1182OBSERVED and exact stop, exits0/profile0;
  предназначено для natural goal capture, не расширяет authority.
- Deferred capture/owner natural goal ACCEPTED: nativebd046a9,
  session20261203-014353-058. Zero quest rows before operator marker; sample34
  kind3/raw0->1 after500ms, event3/same owner, six children before/after.
  Full1200 OBSERVED groups, exactly one terminal candidate, normal exit1781ms,
  child/launcher0/profile0. QUEST_GOAL_ACCEPTANCE.md / QUEST_TRANSITION_EVIDENCE.md.
- Long mixed log25.5MiB exceeded old CLI cap. Streaming checker scans whole
  source up to64MiB,4096-byte line cap, retains max8MiB quest rows and hashes all
  bytes.23 audit groups/full85 Python PASS; actual1200 groups validate completely.
- Names/slots/local series still are NOT canonical instance/checkpoint identity.
  Static load-chain audit now follows 0xb40570 -> 0xb3fcb0 and its two
  continuation callbacks. Owner ignores update AL; zero SAVE-reader result
  can enqueue another operation and return AL=1. Pinned EXE exact-byte PASS;
  no new game/API calls. SAVE_RESTORE.md records branches and next target.
  Added bounded private current/pending classifier to inspect_runtime/story
  trace: six audited vtables, reread rejection, no IDs/pointers/readiness.
  10 synthetic groups + prior story fixture/full95 Python PASS. Actual observer
  session20261203-101258-684:1451 samples/30s, request/no_operation observed,
  scene confirmed; followup/service/cleanup not captured. Exit1672ms,
  child/launcher0/profile0. STORY_IDENTITY.md; no checkpoint proof from this.
  Further pinned path reaches menu singleton1cbac28/ActivateScreen8d9760,
  corroborated by pinned upstream CMenu.hpp. Followup UI callbacks are not
  physical load completion. Next source target is story DATA/INIT identity,
  not promotion of the menu operation state. SAVE_RESTORE.md has addresses.
  SAVE reader recovery can also promote zero layer result to final AL=1 via
  mutable context flags before LOAD_FAILED dispatch. Pinned bytes PASS;
  writers/reachability not yet established. Do not use final AL as proof.
  Next: canonical checkpoint/attempt and host-issued objective mapping, then
  host event producer/journal and guest game apply. No live mission publishing
  or campaign support is enabled by this accepted read-only observation.
- Два ПК/Radmin quality и сравнение качества fixed/adaptive остаются pending;
  локальные два процесса не подменяют эти проверки. Raw logs/сейвы/сборки private.
- Native5bbe5f6 adds scope-local delivery counters at existing500ms cadence.
  Full runtime/provenance build and test-probe PASS. Two actual clients in
  fixed and adaptive through separate pinned bad_wifi relays passed binding,
  motion/pause/resume/exit;534 paired counter rows,10/10 models, all exits0 /
  profile0. Fixed100..100ms/adaptive100..150ms observed; no quality/FPS/latency
  improvement claim (different arrival schedules/run lengths). Default remains
  fixed. Sessions/results/next comparison limits: ADAPTIVE_GAME_ACCEPTANCE.md.
- SAVE input follow-up: offline signed-byte DJB2 envelope checker validates
  three approved sav files; private file/payload SHA256, no format/world proof.
  Passive stream reader proves +0x10 is capacity, observes cursor separately.
  One-game20261203-104504-867:966 samples, one changed-header refusal; one-shot
  575920-byte consumed-prefix SHA256 exactly matches sav1 payload, not capacity.
  Exit1609ms/child0/launcher0/profile0. 7 envelope +11 stream groups/full113 Python
  and pinned source audit PASS. Next load/repeat/abort/stale-buffer correlation:
  SAVE_INPUT_EVIDENCE.md. No canonical scope/mission publishing enabled.
- Batch session20261203-105212-223: same input digest survives native replay
  (load_starts1->2/epoch1), main menu with game_open=false, then Continue
  (starts3/epoch2). Real stale-buffer counterexample; digest/cursor/game_open
  alone cannot authorize an attempt/world. Traces1447/1459/966samples;
  quest240groups/214observed/0terminal (budget ended before third load).
  Normal exit/child0/launcher0/profile0. Next: causal native file-read evidence,
  failed/aborted loads and overwritten save. SAVE_INPUT_EVIDENCE.md.
- New opt-in native SaveLoadObservation records actual virtual file-read
  returns via one owned atomic vtable cell; default untouched, original call/
  arguments/result/last-error preserved, isolated profile capture only, bounded
  records and owned restoration. O0/O2 ABI/refusal/thread/budget fixture and
  clang static analysis/pinned bytes PASS. Full runtime/game pending; see
  NATIVE_SAVE_LOAD_EVIDENCE.md, including initial test-caller fault/correction.
  b66c150 full build/test-probe PASS; additional review reproduced Stop-before-
  claim race (RED exit3). Atomic claim/conditional rearm + active-call guard
  fixes it; O0/O2 regression PASS. Native00631be full build/test-probe PASS;
  actual session20261203-112523-571:3 read returns0/thread match and three
  scene-confirmed loads, normal quit1609ms/child0/launcher0/profile0.
  Shutdown39 did not arrive: no actual restoration claim. New empty private
  .stop marker polls owner/cadence only; O0/O2/static analysis PASS. Fresh
  marker-source full build and actual restore/replay acceptance pending.
  Longer .stop path budget checked before copies, boundary regression included.

Состояние предыдущей передачи 2026-12-02. По прямому поручению пользователя «загрузи все изменения
в основной репозиторий» интеграционный [PR33](https://github.com/GorkovSer/MafiaII-Coop/pull/33)
переносит накопленные PR23–32 и исправления `30a07cc` в `development`
поверх базы `4ee648a`, обычным merge без переписывания истории.
Все десять веток PR23–32 подтверждены как предки кандидата; повторно
переносить их код не нужно. После интеграции новую работу начинать от свежего
`origin/development`. Это интеграция исходников, не выпуск готовой кампании.

Текущая задача и границы файлов в чате имеют приоритет. Эта сводка не даёт
разрешения запускать игру по старому поручению. Для необходимых игровых
проверок: окно на DISPLAY2, Mafia-only mute до запуска, отдельный профиль;
не закрывать пользовательскую игру. См. [GAME_UI.md](GAME_UI.md).

## Ветки и интеграция

| Участок | PR / база | Состояние кандидата |
| --- | --- | --- |
| Интеграционная база | development, `4ee648a` | PR21 включён |
| Лаунчер | [PR23](https://github.com/GorkovSer/MafiaII-Coop/pull/23) → development | В предках PR32 |
| Mission foundation | [PR24](https://github.com/GorkovSer/MafiaII-Coop/pull/24) → PR23 | Синтетическая модель, без game apply |
| Adaptive timeline | [PR22](https://github.com/GorkovSer/MafiaII-Coop/pull/22) | Код и R1 уже включены в PR24, затем улучшены в PR26 |
| Чистка | [PR25](https://github.com/GorkovSer/MafiaII-Coop/pull/25) → PR24 | В предках PR32 |
| Avatar/adaptive consumers | [PR26](https://github.com/GorkovSer/MafiaII-Coop/pull/26) → PR25 | Timeline/actor/visual guards и синтетические проверки |
| coop-anything adapter | [PR27](https://github.com/GorkovSer/MafiaII-Coop/pull/27) → PR26 | Закреплённые исходники и optional UDP relay |
| Quest observation | [PR28](https://github.com/GorkovSer/MafiaII-Coop/pull/28) → PR27 | Прочитано на game callback, без authority |
| Mailbox clock | [PR29](https://github.com/GorkovSer/MafiaII-Coop/pull/29) → PR28 | Согласованные snapshot/local/time под одной блокировкой |
| Adaptive opt-in | [PR30](https://github.com/GorkovSer/MafiaII-Coop/pull/30) → PR29 | Одна игра + synthetic peer: lifecycle принят |
| Chaos validation | [PR31](https://github.com/GorkovSer/MafiaII-Coop/pull/31) → PR30 | Wrapper и local ENet LAN/bad_wifi проверены |
| Mission recovery / goal diagnostics | [PR32](https://github.com/GorkovSer/MafiaII-Coop/pull/32) → PR31 | Общая база текущей работы; natural goal ещё не завершён |
| Интеграция и исправления review | [PR33](https://github.com/GorkovSer/MafiaII-Coop/pull/33) → development | Весь кандидат PR32 + чистый запуск tests, строгая оценка relay и актуальные инструкции |

Этот Codex выполняет текущую интеграцию как основной разработчик по поручению
пользователя. Таблица сохраняет исходные зависимости включаемых PR, а не
список для повторного объединения. Launcher/session/game_bridge, протокол,
game hooks и mission runtime сохраняют границы владения соавтора для новых
изменений. Перед интеграцией сверены heads, ancestry, состав diff и результаты
проверок; Git mergeability сам по себе не доказывает поведение. Новые задачи
вести отдельными ветками согласно [GITHUB.md](GITHUB.md).

## Подтверждённое состояние

- Visual MVP: пользовательский двух-ПК Radmin прогон 2026-11-28 подтвердил
  модели, движение/поворот, паузу, выход/rejoin без дублей. Guest exits0,
  profile changes0, lifetime balance true. Последний reload/relaunch подтверждён
  пользователем, отдельная новая сессия для него не найдена. Это старый MVP,
  а не приёмка текущего adaptive-кандидата. См. [TESTING.md](../TESTING.md).
- Timeline: legacy17, clock и adaptive19 groups O0/O2; actor/reentry/partial-move,
  шесть replay без rewind. Повторный review PR32 подтвердил сборку runtime,
  test-probe, test-network, mission fixtures O0/O2 и codec100k на каждый режим.
  Подробности и результаты текущего исправления:
  [VALIDATION_FIXES_HANDOFF.md](VALIDATION_FIXES_HANDOFF.md).
- Fixed100 и adaptive прошли отдельные реальные однопроцессные игровые
  lifecycle сессии с synthetic peer. Adaptive: 5 созданий/удалений, pause,
  expiry, rejoin, child/launcher0 и profile changes0. Default остаётся fixed100.
  Плавность, задержка и нагрузка adaptive при помехах на двух реальных ПК
  ещё не приняты. См. [ADAPTIVE_GAME_ACCEPTANCE.md](ADAPTIVE_GAME_ACCEPTANCE.md).
- Quest observation: 240 полных групп на game callback, load/reload, совпадение
  всех6 children с external C/Python после reload. Это read-only observation;
  не atomic snapshot, canonical identity или физическая authority.
  `coop_questcheck.exe` входит в build-probe, но не portable ZIP.
  [QUEST_OBSERVATION_HANDOFF.md](QUEST_OBSERVATION_HANDOFF.md).
- Natural goToJoe: правильный подъезд найден, завершение цели не получено;
  бюджет наблюдений закончился до поздней навигации. Следующий прогон должен
  получить именно переход состояния цели. Маршрут и ограничения:
  [QUEST_GOAL_ACCEPTANCE.md](QUEST_GOAL_ACCEPTANCE.md).
- Mission model/codec/queues: синтетическая модель, actual ENet recovery через
  pinned LAN/bad_wifi, reconnect, отказы старому scope и сохранение host journal.
  Live protocol3 остаётся прежним: будущий M2MJv2 adapter не подключён к игре.
  [MISSION_RECOVERY_VALIDATION.md](MISSION_RECOVERY_VALIDATION.md).
- coop-anything pin `836ec31f`: wrapper tests и реальные локальные UDP relay
  прогоны выполнены. Новый runner требует передачи в обе стороны и наблюдаемых
  потерь для bad_wifi; отсутствие evidence даёт inconclusive и ненулевой exit.
  [COOP_ANYTHING_INTEGRATION.md](COOP_ANYTHING_INTEGRATION.md),
  [CHAOS_VALIDATION_HANDOFF.md](CHAOS_VALIDATION_HANDOFF.md).

## Оставшиеся ограничения и следующий шаг

1. Сравнить fixed/adaptive под измеренными задержками и потерями в игре;
   затем один согласованный пакет на двух реальных клиентах через Radmin.
   Синтетические replay и один synthetic peer этого не заменяют.
2. Mission-владельцу получить естественное завершение цели и доказать
   checkpoint/attempt lifetime и host-issued instance identity. Уже выполненную
   read-only callback-проверку не выдавать за новую работу.
3. После этого подключать host events и guest game apply. Совместные миссии,
   бой, машины, кат-сцены и общий прогресс не реализованы/не приняты.

Не выводить world authority из missionPart, load counter, quest key или scene
key. Keys/text IDs/name tokens/slots могут повторяться; QuestStates и
ObjectiveStates различаются. Сглаживание не меняет raw authority/TTL.

Human physical backend и native animation не подключены. Статический
animation audit50/50 и Clang analysis не доказывают native ABI/lifetime.
До Human/AI изменений читать [HUMAN_CONTROL.md](HUMAN_CONTROL.md),
[SCRIPT_MOVE.md](SCRIPT_MOVE.md), [AVATAR_ANIMATION_AUDIT.md](AVATAR_ANIMATION_AUDIT.md).
Не освобождать borrowed pointers и не менять free lists.

Цель/этапы: [REQUIREMENTS.md](REQUIREMENTS.md), [ROADMAP.md](../ROADMAP.md).
Сборка: [BUILD_PACKAGING.md](BUILD_PACKAGING.md). Два ПК:
[CODEX_TWO_PC_RUNBOOK.md](CODEX_TWO_PC_RUNBOOK.md). Timeline/consumer evidence:
[AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md](AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md).
Обновлять текущую сводку в коммите, а подробные результаты — в профильном
документе. Raw logs, сохранения и сборки остаются вне Git.
