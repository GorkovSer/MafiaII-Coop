# Текущее состояние и передача работы

Сверено 2026-12-03. Основной репозиторий GorkovSer/MafiaII-Coop, база
`development`5f9077e (PR33 merged). Работа продолжается в одной ветке
`codex/quest-goal-acceptance-20261202` / Draft PR32. Новых веток не создавать.
Публикация ветки не означает merge в development или выпуск готового мода.

Во время активной работы в этом чате пользователь разрешил разработку и тесты
до своего распоряжения остановиться; сохранять результат в GitHub примерно
каждые20 минут и писать «обновила». Это не фоновая задача после окончания чата.
Игровые тесты: изолированный профиль, DISPLAY2/windowed, Mafia-only mute watcher
готов ДО запуска, сразу два native Escape. Не трогать пользовательскую игру.
Штатный выход и проверка child/launcher exits, исходного профиля и моделей.
Подробности: [GAME_UI.md](GAME_UI.md). Не запускать игру ради проверки чисто
модельного кода. Raw logs/сейвы/сборки/дumps остаются private.

## Что работает и чего пока нет

Общая готовность сюжетного кооператива — субъективно около20%. Визуальный
сетевой MVP значительно дальше; это разные критерии. Общие миссии, NPC/бой,
транспорт, кат-сцены, анимация аватара и прогресс/сейв хоста ещё не приняты.
Live protocol3/64-byte dispatcher прежний. Draft M2MJv2 не подключён к игре;
physical-world reader/mission publication/guest apply остаются закрытыми.

- Visual MVP: два actual клиента на одном ПК через bad_wifi приняли движение,
  pause/rejoin,7/7 model lifetimes, все exits0/profile0. Последний принятый
  игровой native4876562/preview не заменён новыми диагностическими сборками.
  [NATIVE_SAVE_LOAD_EVIDENCE.md](NATIVE_SAVE_LOAD_EVIDENCE.md).
- Quick rejoin: busy reason3 отделён от permanent1; pre-ready channel1 STATE
  отбрасывается без identity/sequence/deadline. [BUSY_REJOIN_HANDOFF.md](BUSY_REJOIN_HANDOFF.md).
- Fixed100ms остаётся default. Actual fixed/adaptive lifecycle и счётчики
  доставки есть; controlled quality A/B и приёмки текущей сборки на двух ПК
  нет. [ADAPTIVE_GAME_ACCEPTANCE.md](ADAPTIVE_GAME_ACCEPTANCE.md),
  [AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md](AVATAR_ADAPTIVE_CONSUMERS_HANDOFF.md).
- Natural goToJoe transition уже принят: observer014353058, sample34 kind3/raw0->1,
  exactly one terminal candidate. Это не canonical instance/checkpoint identity;
  не повторять маршрут ради уже полученного read-only результата.
  [QUEST_GOAL_ACCEPTANCE.md](QUEST_GOAL_ACCEPTANCE.md),
  [QUEST_TRANSITION_EVIDENCE.md](QUEST_TRANSITION_EVIDENCE.md).

## Состояние расследования сохранений

Native SAVE-call capture opt-in/default-off; Stop-before-claim race исправлена,
empty private .stop marker восстанавливает owned slot. Actual checksum batch:
четыре result-3 без load_started, Escape cancel, точное восстановление disposable
файла, Continue/result0/scene. Original profile не менялся. Event39 не приходит
на наблюдаемых обычных выходах — не предполагать восстановление слота по нему.
[NATIVE_SAVE_LOAD_EVIDENCE.md](NATIVE_SAVE_LOAD_EVIDENCE.md).

Stream hash переживает replay/menu/Continue; event33 происходит внутри POSTLOAD,
диспетчер может продолжить другие callbacks, missing object может быть пропущен
при AL1. Ни hash, ни счётчик загрузки, ни callback success не доказывают мир.
[SAVE_INPUT_EVIDENCE.md](SAVE_INPUT_EVIDENCE.md), [SAVE_RESTORE.md](SAVE_RESTORE.md).

All11 registration catalogues accepted. Два DATA owner pointers сохраняются
при replay, исчезают при menu, меняются при новом Continue: это не attempt ID.
DATA23 child с четырьмя словами связан с alcohol visual-effect assets/countdown;
не преследовать его как mission identity. [DATA_CHILD_CONTRACTS.md](DATA_CHILD_CONTRACTS.md).

Отдельный opt-in DATA26 graph catalogue принят после исправления ложной
уникальности node+c:24 records(types2/3/5/7/9, no6), normal exit1610ms/all0/profile0.
Поздние scalar/flags44 reads только synthetic/static-tested. Type6 может хранить
objective pointer, но в этой сцене его нет. Новая проверка должна иметь релевантный
естественный переход; не повторять stationary captures.
[DATA_TYPED_RECORDS.md](DATA_TYPED_RECORDS.md).

## Последний кодовый этап

Atomic host objective batches0..32 unique upserts: stage whole ledger/pending,
rollback любого invalid/conflict/full/exhaustion, full snapshot на успех,
pending nonce сохраняется для того же scope. Не заменяют проверку game events.
[MISSION_BATCH_HANDOFF.md](MISSION_BATCH_HANDOFF.md).

Исправлено starvation host ACK/resync при забитой исходящей очереди. RED exit3
воспроизведён; теперь оставшийся receive budget обрабатывает controls при одном
отказе sink, без retry-loop/изменения guest ordering. Scope/overflow guards общие.
O0/O2 mission suite, full runtime/provenance build+test-probe, static analysis PASS.
Full161 Python PASS(17.401s). Actual UDP O0/O2 и pinned LAN/bad_wifi после fix PASS:
второй reconnect, retirement fence/fresh ticket, старый batch отвергнут, новая
baseline+ACK revision47. Final LAN43/46 forwarded; bad_wifi46/45 и4 drops;
все fixture/relay exits0/no forced cleanup. Не Mafia/два ПК/campaign acceptance.
[MISSION_RESYNC_BACKPRESSURE.md](MISSION_RESYNC_BACKPRESSURE.md).

Следующий кодовый шаг: устаревшие logical baseline retries вместе с host batch —
не позволять superseded request заменить более новый pending correlated response.
Отдельная diagnostics-задача: DATA26 kind/type/owner semantics и causal attempt.
Не открывать mission gate по pointers/names/slots/missionPart/local series.

## Границы и маршруты

Raw authority отделять от delayed render pose. До Human/AI изменений читать
[HUMAN_CONTROL.md](HUMAN_CONTROL.md), [SCRIPT_MOVE.md](SCRIPT_MOVE.md),
[AVATAR_ANIMATION_AUDIT.md](AVATAR_ANIMATION_AUDIT.md). Не трогать borrowed refs/free lists.
Готовность native ABI/lifetime не следует из статических адресов/Clang analysis.

Цель: [REQUIREMENTS.md](REQUIREMENTS.md), [ROADMAP.md](../ROADMAP.md).
Сборка: [BUILD_PACKAGING.md](BUILD_PACKAGING.md). Два ПК:
[CODEX_TWO_PC_RUNBOOK.md](CODEX_TWO_PC_RUNBOOK.md). Pinned relay:
[COOP_ANYTHING_INTEGRATION.md](COOP_ANYTHING_INTEGRATION.md).
Детали предыдущей интеграции: [VALIDATION_FIXES_HANDOFF.md](VALIDATION_FIXES_HANDOFF.md),
[MISSION_RECOVERY_VALIDATION.md](MISSION_RECOVERY_VALIDATION.md).
Не self-merge/force/release/delete branches без поручения пользователя.
В handoff держать актуальную сводку; историю и сырые результаты — в профильных
документах/private work. Не дописывать противоречащие старые задачи поверх новых.
