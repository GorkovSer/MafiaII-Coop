# Текущее состояние и передача работы

Сверено 2026-12-02. Текущая ветка codex/quest-goal-acceptance-20261202 продолжает PR31 (chaos validation), PR30 (adaptive lifecycle), PR29 (mailbox clock) и PR28 (quest owner diagnostics), основанный на PR27 47d46ae. Новое opt-in наблюдение целей: docs/QUEST_OBSERVATION_HANDOFF.md; synthetic O0/O2, общая сборка/test-probe и static analysis PASS, одна реальная load/pause/reload сессия PASS: 240 полных снимков, все6 children совпали с external C/Python, exits0/profile0; естественное завершение цели pending. Пользователь разрешил необходимые тесты; игра только windowed/DISPLAY2 и muted. Пользователь возобновил тесты: «Мы готовы делать тесты».
Timeline17/17, clock и adaptive19 groups O0/O2, actor/foundation, test-probe
и visual loopback прошли; первый loopback в песочнице не соединился,
повтор вне ограничения прошёл. Все6 replay, rewind0; актуальные числа — в
consumer handoff. Runtime560dbab выполнен в одной игре fixed100 с synthetic
peer: модель видна, три model lifetimes, child/launcher exits0/profile changes0,
lifetime balance true. Меню паузы подтверждено после завершения peer.
Adaptive opt-in прошёл одну реальную lifecycle сессию с synthetic peer: модели5/5, пауза/expiry/rejoin, exits0/profile0. Качество adaptive и два ПК не приняты; ADAPTIVE_GAME_ACCEPTANCE.md.
Установленная игра/исходный профиль не изменялись, релиз не создавался.
Static Analyzer Clang23.1.5 на7d0f9d4: три изменённых production units,
default checkers, diagnostics0/exit0. Это не runtime/ABI/lifetime acceptance;
отчёты и границы анализа описаны в consumer handoff. Animation audit50/50
на pinned EXE прошёл только как чтение файла, не разрешение native animation.
Это рабочая сводка, а не журнал разрешений. Текущая задача
и границы файлов в чате имеют приоритет. Старые запреты/разрешения тестов
не переносить из исторических отчётов.

## Ветки и ответственность

| Участок | Ветка / PR | Состояние |
| --- | --- | --- |
| Интеграционная база | development, `4ee648a` | PR21 включён |
| Лаунчер и потребители аватара | codex/launcher-safety-20261129, [PR23](https://github.com/GorkovSer/MafiaII-Coop/pull/23) → development | Draft |
| Mission foundation и quest diagnostics | codex/mission-core-20261129, [PR24](https://github.com/GorkovSer/MafiaII-Coop/pull/24) → ветка PR23 | Draft, source checkpoint `32e9d54` |
| Adaptive timeline | codex/adaptive-interpolation, [PR22](https://github.com/GorkovSer/MafiaII-Coop/pull/22) → development | Draft, head `5c8e85c`, R1 исправлен |
| Чистка | codex/repository-cleanup-20261129, [PR25](https://github.com/GorkovSer/MafiaII-Coop/pull/25) → ветка PR24 | Draft; документы и временные файлы |
| Avatar/adaptive consumers | codex/avatar-adaptive-consumers, [PR26](https://github.com/GorkovSer/MafiaII-Coop/pull/26) → ветка PR25 | Synthetic checks и fixed one-game PASS; adaptive/two-PC pending |
| coop-anything adapter | codex/coop-anything-adapters, [PR27](https://github.com/GorkovSer/MafiaII-Coop/pull/27) → ветка PR26 | Pin836ec31f; prepare и synthetic ENet через LAN relay PASS |

Этот Codex отвечает за подготовку интеграции как основной разработчик; чужие
launcher/session/mission файлы сохраняют прежние границы владения. Новое
поручение timeline-соавтору включает remote_actor и visual consumer; launcher,
session/game_bridge, protocol, миссии и packaging не затрагиваются. Код PR22 и R1
fixture уже есть в PR24: сверять дерево, переносить только недостающий follow-up,
не объединять повторно по названию PR. Порядок #23→#24→#25→#26→#27 описан в AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md. Самостоятельный
merge запрещён пользователем; тесты разрешены, подготовка интеграции продолжается.

## Подтверждённые результаты

- Visual MVP: две реальные игры локально; 2026-11-28 также пользовательский
  двух-ПК Radmin прогон — модели, движение/поворот, пауза, отключение/rejoin
  без дублей. Гостевые exits0/profile changes0/lifetime balance true. Последний
  reload/relaunch подтверждён пользователем, но отдельная новая гостевая сессия
  для него не найдена. Подробности: [TESTING.md](../TESTING.md), 2026-11-28.
- PR22 после R1: legacy17/17, clock regression, 16 adaptive groups O0/O2,
  actor/foundation и шесть replay PASS, rewind0. Собственный повтор автора —
  в [ADAPTIVE_INTERPOLATION_HANDOFF.md](ADAPTIVE_INTERPOLATION_HANDOFF.md).
  PR24 ранее прошёл полную интеграционную сборку и default fixed100 smoke.
  Adaptive в игре **не включён**, игровой приёмки adaptive нет.
- Mission model: 10 fixtures O0/O2, SPSC stress и отдельный ENet loopback PASS.
  Цели/authorization синтетические. Live transport остаётся protocol3,
  два канала, limit64; future M2MJv2 adapter в него не подключён.
- Load-cycle diagnostics реально различили load/reload counter1→2 при том же
  mission epoch1; это не canonical checkpoint identity.
- Quest C-reader: synthetic O0/O2, общая сборка/test-probe и static analysis PASS. Внешний questcheck,
  session20261129-102444-216: все6 children quest2 совпали с Python snapshot;
  menu/чужой EXE/неверный creation отказали, exits0/profile0. Это external read,
  **не** game-owner-thread acceptance. questcheck собирается отдельно,
  в build-probe/portable ZIP пока не входит.

## Ограничения и следующие действия

Совместные миссии, host event producer, guest script/apply, бой, машины,
кат-сцены и общий прогресс не реализованы/не приняты. Нет доказанного loaded
checkpoint producer. Quest keys, text IDs, name tokens и slots могут повторяться;
это не постоянные objective IDs и не physical world authority. QuestStates
и ObjectiveStates различаются; memory reads неатомарны.

Adaptive остаётся opt-in, default fixed100. Новые timeline reset/withdrawal,
watermark/clock floor, custom range, fractional catch-up и actor callback
reentry проходят существующие синтетические fixtures. Model retirement
отделён от stream withdrawal; конфигурация/diagnostics сохраняются.
Visual pose применяется на owner callback вместо50ms throttle; одна реальная
fixed100 игра с synthetic peer прошла lifecycle/exit/profile проверки.
Полная плавность, нагрузка, adaptive в игре и два ПК требуют отдельных проверок.
Числа, команды, source hashes и ограничения — в consumer handoff.

Замечание game_bridge.c исправлено отдельно: время проверки и удалённый/локальный mailbox теперь согласованы одной блокировкой. Исходный код воспроизводит clock-регрессию; исправление PASS O0/O2, общий runtime/probe/network/visual loopback PASS; одна fixed100 игра с synthetic guest: пауза/rejoin, модели2/2, exits0/profile0. См. MAILBOX_CLOCK_HANDOFF.md; TTL/future/world guards сохранены.

Статический [animation audit](AVATAR_ANIMATION_AUDIT.md) и50 fingerprints
проверены чтением pinned EXE. HumanScript/Human proxy/FrameWrapper используют
разные contracts; у adapter нет доказанного animation API, Model clone имеет
global scratch. Reset пересоздаёт Stand/очереди и не доказывает physical stop.
Physics lookup удерживает reference: не применять как read-only getter и не
менять borrowed pointers/free list. Native animation/reset и physical backend
не подключены. Подробные адреса, lifetime/AI gaps остаются в audit document.

После назначения соответствующей задачи:

1. Сначала review нового [consumer handoff](AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md).
   Тесты разрешены; завершить игровые adaptive проверки. Затем интегратору
   сверить R1/head PR22 с PR24; PR остаётся Draft.
2. Mission-владельцу review quest_observation.c/h и questcheck.c, затем только
   opt-in read-only observation на проверенном game thread. Сравнить C/Python
   на load/reload и естественном завершении одной цели.
3. Доказать checkpoint/lifetime и host-issued instance identity до подключения
   journal, negotiated transport и game adapter. Не расширять physical gate
   по missionPart, load counter или наблюдаемому quest key.

## Читать по задаче

| Задача | Документы |
| --- | --- |
| Цель / этапы | [REQUIREMENTS.md](REQUIREMENTS.md), [ROADMAP.md](../ROADMAP.md) |
| Интерфейс игры | [GAME_UI.md](GAME_UI.md) |
| Установка / два ПК / сейв | [CODEX_TWO_PC_RUNBOOK.md](CODEX_TWO_PC_RUNBOOK.md), [TWO_PC_TEST.md](TWO_PC_TEST.md), [TEST_SAVE.md](TEST_SAVE.md) |
| Сборка / Git | [BUILD_PACKAGING.md](BUILD_PACKAGING.md), [GITHUB.md](GITHUB.md) |
| Timeline | [ADAPTIVE_INTERPOLATION_HANDOFF.md](ADAPTIVE_INTERPOLATION_HANDOFF.md), [PR22_REVIEW.md](PR22_REVIEW.md) |
| Avatar/adaptive consumers | [AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md](AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md) — команды, синтетические результаты и границы игровой проверки |
| coop-anything adapter | codex/coop-anything-adapters, [PR27](https://github.com/GorkovSer/MafiaII-Coop/pull/27) → ветка PR26 | Pin836ec31f; prepare и synthetic ENet через LAN relay PASS |
| Mission foundation | [MISSION_STATE_HANDOFF.md](MISSION_STATE_HANDOFF.md) |
| Quest / restore / identity | [STORY_IDENTITY.md](STORY_IDENTITY.md), [SAVE_RESTORE.md](SAVE_RESTORE.md), [SCRIPT_CHECKPOINTS.md](SCRIPT_CHECKPOINTS.md) |
| Human / ownership | [HUMAN_CONTROL.md](HUMAN_CONTROL.md), [SCRIPT_MOVE.md](SCRIPT_MOVE.md) |
| Сеть / world gate | [NETWORK.md](NETWORK.md), [WORLD_AGREEMENT.md](WORLD_AGREEMENT.md) |
| История проверок | [TESTING.md](../TESTING.md) |

Обновлять сводку, не дописывать новую хронику поверх старых указаний.
Прежний handoff: `git show 32e9d54:docs/COAUTHOR_HANDOFF.md`.
Состав чистки: [REPOSITORY_CLEANUP.md](REPOSITORY_CLEANUP.md).

coop-anything: pin/пять Git blobs/MIT LICENSE и optional chaos wrapper сохранены.
PR27 согласован локальным merge с PR26 ae53e94 без переписывания истории.
Prepare PASS; synthetic ENet через upstream LAN relay/seed1003 PASS: оба
peer ready/seen/withdrawn1 и exit0, relay exit0. Игра/два ПК через relay не проверены.
Результаты tooling и Radmin route limitations — [COOP_ANYTHING_INTEGRATION.md](COOP_ANYTHING_INTEGRATION.md).

Chaos follow-up: отказы/timeout wrapper и local ENet LAN/bad_wifi seed1003 PASS; gameplay_acceptance=false. Подробности CHAOS_VALIDATION_HANDOFF.md. Следующая mission задача — естественное завершение цели и доказанная checkpoint/attempt identity.

Natural goal follow-up: вход в правильный подъезд подтверждён, завершение goToJoe НЕ получено; exits0/profile0. Новый guarded map/vault/camera helper и границы проверки — QUEST_GOAL_ACCEPTANCE.md. Не считать это завершением миссии.
