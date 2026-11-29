# Текущее состояние и передача работы

Сверено 2026-11-29. Пользователь возобновил тесты: «Мы готовы делать тесты».
Timeline17/17, clock и adaptive19 groups O0/O2, actor/foundation, test-probe
и visual loopback прошли; первый loopback в песочнице не соединился,
повтор вне ограничения прошёл. Все6 replay, rewind0; актуальные числа — в
consumer handoff. Runtime560dbab выполнен в одной игре fixed100 с synthetic
peer: модель видна, три model lifetimes; итог exit/profile пока отсутствует,
пауза не проверена из-за потери фокуса. Adaptive/two-PC gameplay не приняты.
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
| Avatar/adaptive consumers | codex/avatar-adaptive-consumers, [PR26](https://github.com/GorkovSer/MafiaII-Coop/pull/26) → ветка PR25 | Runtime build/link завершён; выполнение тестов/игры отсутствует |

Этот Codex отвечает за подготовку интеграции как основной разработчик; чужие
launcher/session/mission файлы сохраняют прежние границы владения. Новое
поручение timeline-соавтору включает remote_actor и visual consumer; launcher,
session/game_bridge, protocol, миссии и packaging не затрагиваются. Код PR22 и R1
fixture уже есть в PR24: сверять дерево, переносить только недостающий follow-up,
не объединять повторно по названию PR. Порядок #23→#24→#25→#26→#27 и текущий
конфликт #27 описаны в AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md. Самостоятельный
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
- Quest C-reader: synthetic O0/O2 и общая сборка PASS. Внешний questcheck,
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

Adaptive не включать по replay-таблице: реальный mailbox coalesces events;
нужно игровое сравнение. В новом, ещё не запущенном follow-up model retire
отделён от stream withdrawal, config/diagnostics сохраняются; добавлен только
локальный opt-in, default fixed100. Сетевая поза применяется на каждом callback
вместо 50ms throttle. Эти изменения пока не проверены запуском.
Дополнительный source review: Reset/Configure сохраняют receive-clock floor;
adaptive достигает ceiling custom диапазона короче10ms без overshoot.
Catch-up использует crossed quarter-clock boundaries, чтобы не терять весь
дробный бюджет при render cadence1..3ms; в исходнике существующего сценария
заданы границы13ms за10ms и25ms за20ms. Ни follow-up, ни сценарий не запускались.
Visual clock читается после snapshot copy; malformed/expired отказ сохраняет
packet identity при пустом presentation. Для владельца game_bridge в consumer
handoff описана ещё одна clock-before-lock гонка в read_agreed; сам bridge не
менялся. Новые invalid/expiry ожидания в исходниках сценариев не запускались.
Physical-stop/AI arbitration остаются отдельной незавершённой задачей.
Дополнительная правка timeline: true withdrawal обрабатывается до clock rollback,
иначе NULL/inactive/unagreed сохраняли уже отозванный watermark/clock floor.
Invalid/expired всё ещё сохраняют защиту; исходник clock fixture дополнен
четырьмя вариантами withdrawal/rejoin, скомпилирован, но не запускался.
Actor: stopped acknowledgement теперь снимается перед move. При частично
отправленной команде с отказом retire требует новый успешный stop до удаления;
при stop refusal владение сохраняется. Partial-failure actor fixture дополнен
в исходнике, не запускался. Физический backend по-прежнему не подключён.
Actor получил same-thread reentry barrier: recursive Tick не вызывает backend,
Configure/Enable запрещены в callback, внешний application отменяется, handle
проходит stop/removal, явный withdrawal применяется после callback. Источники
reentry-сценариев create/move подготовлены без запуска; это не thread safety.
Adaptive fixture расширен с16 до19 исходных групп: clock floor после policy
reset, короткие custom ranges с recovery и render cadence1/2/3ms без catch-up
за счёт age-clamp. Ни эти группы, ни прежние проверки сейчас не запускались.

Статический [animation audit](AVATAR_ANIMATION_AUDIT.md): HumanScript play,
Human proxy stop/reset и 8-byte FrameWrapper adapter имеют разные contracts.
Все12 slots последнего разобраны: прямого animation API нет. Model clone
использует global scratch; legacy animation VA несовместимы с pinned EXE.
Reset0x99d340 очищает ссылки/очереди Human и повторно добавляет Stand0x20,
vtable0x18f11d4 из controller+0xc8. Её initializer0x95f8b0 вызывается activation;
рядом controller+0xc4 хранит MoveDir. Это не animation-only reset, AI exclusion
или подтверждение physical stop. При null Stand reset небезопасен. Следующий
шаг — различить queue/retained/task/child lifetime и источник post-abort motion.
Stand descriptor0x1cbdf90 задаётся static initializer; enter/update работают
с отдельным physics handle Stand+0x18. Queue membership не доказывает stop.
Physics record table имеет stride0x5c; slot+0x3c lookup удерживает word ref,
+0x40 отпускает pointer ref, +0x24 — handle ref. Не использовать lookup как
read-only getter; capacity/active/lifetime ещё нужны до live observation.
Подробный путь сохранён в audit document. Helper содержит50 fingerprints,
не запускался.
Native animation/reset вызовы и физический backend не подключены.

После назначения соответствующей задачи:

1. Сначала review нового [consumer handoff](AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md).
   Не запускать его проверки до снятия текущего запрета. Затем интегратору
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
| Avatar/adaptive consumers | [AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md](AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md) — build/link без runtime/test/game acceptance |
| Mission foundation | [MISSION_STATE_HANDOFF.md](MISSION_STATE_HANDOFF.md) |
| Quest / restore / identity | [STORY_IDENTITY.md](STORY_IDENTITY.md), [SAVE_RESTORE.md](SAVE_RESTORE.md), [SCRIPT_CHECKPOINTS.md](SCRIPT_CHECKPOINTS.md) |
| Human / ownership | [HUMAN_CONTROL.md](HUMAN_CONTROL.md), [SCRIPT_MOVE.md](SCRIPT_MOVE.md) |
| Сеть / world gate | [NETWORK.md](NETWORK.md), [WORLD_AGREEMENT.md](WORLD_AGREEMENT.md) |
| История проверок | [TESTING.md](../TESTING.md) |

Обновлять сводку, не дописывать новую хронику поверх старых указаний.
Прежний handoff: `git show 32e9d54:docs/COAUTHOR_HANDOFF.md`.
Состав чистки: [REPOSITORY_CLEANUP.md](REPOSITORY_CLEANUP.md).
