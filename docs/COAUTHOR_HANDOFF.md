# Текущее состояние и передача работы

Упаковщик сверяет готовый ZIP с явным списком до выдачи файла; лишний
файл в staging не попадает в пакет, подмена копии скрипта останавливает сборку.
Проверен штатный путь упаковки в PowerShell 7.4.22 на Linux на фиктивных
бинарниках; это не приёмка Windows GUI и не игровой прогон.

Парный аудит Джо различает ранний отброшенный pose гостя до WELCOME и
отказ постороннему peer уже подключённого хоста. Синтетические логи на Linux:
сводка не меняется; ложная роль/фаза или подмена handshake отклоняются.
Это изменение анализа лога, не runtime: общий результат цели в игре не проверен.

17 декабря, лаунчер: штатный выход без аватара допустим; непарное освобождение или удаление без подтверждённого создания больше не даёт «чистый выход». Проверен настоящий путь отчёт → сводка лаунчера на синтетических журналах PowerShell 7; игра и Radmin не запускались. Следующая проверка: итог обеих сторон после выхода гостя.

Локальная диагностика запуска: launcher снимает FILETIME создания через уже
принадлежащий ему handle, затем перед неизменённой probe_loaded печатает
отдельную строку PID/creation. Legacy, отсутствующая, дублированная и
несогласованная запись дают null в child_identity; FILETIME хранится текстом.
Тест parser PowerShell 7.4.22 на Linux PASS. Нативная Windows сборка и
игровой прогон этого изменения не проверены; mute/exit не менялись и
запись сама по себе не является допуском к действию.

17 декабря, облачная проверка статуса лаунчера на базе da6ba90. Локальный
`start_failed` больше не показывается как отказ другого игрока с советом
распаковать ZIP. При сбое запуска до переговоров подсказка про Radmin/IP и
порт хоста не теряется в generic disconnect/retry; свежий HELLO очищает её и
не принимает старый bind. Нативный транспорт и область visual-only прежние.
PowerShell 7.4.22 (Linux) RED/GREEN на fixture, без Windows GUI и без игры.

17 декабря, отдельная облачная проверка на базе 1ccbba7. Добавлен portable
регрессионный тест границы world READY → mission receive: same-key повтор
хоста при прежней эпохе гостя не разрешает запись цели без независимого
physical-world допуска. Проверены current/old scope, отсутствие мутации очереди,
новая local epoch и отзыв допуска; положительный допуск только синтетический.
GCC O0/O2 и соседний world-sync PASS; временное удаление physical check даёт RED.
Нет сокетов, Windows ABI, запуска Mafia или producer; runtime не менялся.
Далее по-прежнему нужен физически проверенный checkpoint/instance на обеих
сторонах. Подробности: WORLD_AGREEMENT.md, test_world_mission_boundary.py.

17 декабря, [поздний вход в живой visual](QUEST_GOAL_ACCEPTANCE.md),
локальная сборка 6eef9df (runtime 2e08dc4). Один ПК, один архив, один хост
и два гостя по очереди. Хост шёл до входа гостя и во время его паузы.
После ухода первого второй подключился; при выходе хоста получил host_closed.
Создания/удаления моделей 4/4, 3/3, 1/1, все выходы 0/0, изменений личных
профилей нет. Проверен developer-запуск из архива, не GUI и не два ПК.
Пассивное сравнение: 221 и 158 пар кадров, в обеих играх Джо активен.
Нет события завершения в этой паре, общей попытки, HUD гостя или записи.
Далее: подтвердить контекст загрузки и экземпляра цели по обе стороны,
не смешивая диагностику SAVE с игровой сетью.

17 декабря, #36/#37, codex/checkpoint-attempt-20261217 (база 5304305).
Два отдельных [одиночных прогона](QUEST_GOAL_ACCEPTANCE.md) сборки 0c09f66:
Continue → SAVE → активная цель → «Отправляйтесь к Джо» завершена,
после ролика появилась «Следуйте за Джо в его гараж». В первом прогоне
оба монитора сняты раньше второй цели: полный маршрут отклонён.
Во втором покрытие непрерывное, выходы 0/0, личный профиль не изменён.
Далее 210 наблюдений переданы двум процессам **стенда**: хост → UDP →
журнал гостя, ACK 1/2/3, O0/O2. Допуск и соответствие целей синтетические.
Отдельно проверен повторный вход посреди имитации ролика. Локальная
пауза закрывает терминальное наблюдение и запрещает вывод нового шага,
но не откатывает принятый DONE/FAILED на той же подтверждённой попытке.
На стенде воспроизведён и исправлен сброс ACK2 при паузе; повторный вход
видит DONE, а выгрузка сцены или отзыв допуска снимают привязку.
Дополнительно стенд сверяет обе закрытые сессии с тестовыми GSAV.
При воспроизведении разных наблюдений в двух процессах конфликт и
просроченный локальный результат скрыты, три ревизии подтверждены.
Это не синхронная игра. Передачи живому гостю, его HUD или применения в движке нет. Следующий шаг:
независимая проверка физического контекста и экземпляра цели на обеих
сторонах. Не смешивать RestoreChainObservation с игровой сетью.

17 декабря, подключение. В той же ветке visual HELLO теперь сверяет
SHA-256 от эталонного digest игры и фактических байтов observer DLL.
Это совместимость, не аутентификация. Отдельные статусы: ожидание хоста,
занято, локальная загрузка, гость ушёл, штатный выход хоста (если пакет дошёл).
Прошли x86 test-probe, UDP на 127.0.0.1:28960 (поздний хост, выход, замена,
отказ), visual loopback с разными DLL и шесть проверок лаунчера в PS 5.1/7.
В двух прошлых штатных выходах был game_done без shutdown. Visual-only
теперь останавливает транспорт после отзыва сцены на game_done/mission close.
Обе последовательности воспроизведены на стенде без движка. Проверены
реальные локальные UDP-процессы и возврат гостя к заменённому хосту.
После нового HELLO лаунчер ждёт свежий remote_active перед показом аватара;
player_sample не завершает уже начавшуюся загрузку. Оба ложных статуса
воспроизведены и исправлены, два архивных лога дают по два появления.
Тестовый ZIP 5304305 перепроверен из распаковки с PrepareOnly. Нужна
[парная проверка](TWO_PC_TEST.md); игровая приёмка не заявлена.

17 декабря. Локальная ветка codex/checkpoint-attempt-20261217 от 2d2d517
(Draft #42, issue #36). Добавлено изолированное наблюдение одной цепочки
запрос → SAVE → outer → 32/33 → два кадра игрока и история цели goToJoe.
x86 O0/O2, PS7/5.1, pinned EXE audit и 194 Python-теста прошли.
Полная сборка и test-probe прошли. Один клиент: Continue и повтор на одном
сейве дали две локальные цепочки до фазы 7 и HUD «Отправляйтесь к Джо».
Профиль без изменений, выходы 0. Это не токен сетевой попытки.
Игровая публикация цели и её применение гостем пока выключены.
[Проверка и ограничения](RESTORE_CALL_OBSERVATION.md).

Сверено 2026-12-14. Репозиторий GorkovSer/MafiaII-Coop, база development9dfe1ee
(PR33/34/35 включены). Текущая работа issue36 — одна удалённая ветка
codex/checkpoint-load-contract-20261205 / Draft PR42. Публикация не означает merge.

14 декабря. Два клиента Mafia II на одном ПК, два прогона. Первый выявил
лишнее создание модели при выходе. После задержки 350 мс при снятии паузы
повтор прошёл с двумя созданиями и двумя удалениями на каждой стороне.
Углы и позиции совпали после паузы, выходы 0, исходный профиль без изменений.
Новый поворот задан при создании, первый кадр отдельно не измерялся.
Отдельно -RestoreRequestObservation с -SaveLoadObservation показал на одном
сейве mode 2 при Continue и 1 при повторе. Оба запроса предшествовали чтению,
оба слота восстановлены. Не считать mode идентификатором попытки.
CoopMissionPumpResolve и восстановление при потере входящих данных во время
ACK проверены на стенде. UDP O0/O2, LAN и bad_wifi с 5 потерями прошли.
Далее связать запрос с фактической попыткой хоста и готовностью мира после
загрузки. Передача целей не включена в игре. Новый ZIP и два ПК не проверены.

Проверенные этапы этой ветки:
- Bounded Continue catalogue: native selector закреплён, IDs/rank остаются private.
  Actual menu/Continue/restart сохраняют ID1/rank5 при новой загрузке; это не attempt.
  [CONTINUE_SELECTION_EVIDENCE.md](CONTINUE_SELECTION_EVIDENCE.md).
- Application cache: оба constructor tables/closing reads; cache также меняет save
  writer. Actual menu/Continue/menu/Continue: uninitialized/2,1/uninitialized/2,1,
  script variables совпали. Exits0/profile0/audio errors empty.
  [APPLICATION_PROGRESS_CACHE.md](APPLICATION_PROGRESS_CACHE.md).
- GAME_MAIN_FIRST: отдельный INIT callback может менять missionPart; не query.
  Event32 внутри INIT, event33 внутри POSTLOAD, не all-layers commit. Полные184
  Python PASS(17.355s),32 layer groups/pinned audit PASS. Native не менялся.
  [GAME_MAIN_FIRST_CONTRACT.md](GAME_MAIN_FIRST_CONTRACT.md).

Текущий native этап: default-off outer SAVE-service observer. O0/O2 ABI/LastError/
Stop-race fixtures, full build/provenance/test-probe, Clang analysis, pinned audit
и launch guards PS7/PS5.1 PASS. Actual isolated021634695: checksum error/backend-3
без outer/load32; exact restore -> backend0/outer AL1 за1172ms со32/33 внутри.
Stop восстановил оба слота; replay после Stop принят без новых captures(1/2).
Оба scenes подтверждены; normal exit1641ms, child/launcher0/profile0, audio errors0.
Новый bounded log validator не выдаёт AL1 за readiness. Полные192 Python PASS
(17.399s), включая8 новых групп и проверку actual log summary.
Далее causal input binding до outer call и post-return quest/world readiness.
[RESTORE_CALL_OBSERVATION.md](RESTORE_CALL_OBSERVATION.md).

Один полный локальный preview уже подготовлен от опубликованного177d814;
24 files/hash проверены, host/guest PrepareOnly PASS. Packaged observer smoke:
scene confirmed, normal exit1656ms, child/launcher0/profile0, audio errors empty.
Свежая visual frontend acceptance не установлена: CU не перечислял UI окна.
Текущий native diagnostic НЕ заменяет этот общий пакет до приёмки.
[PREVIEW_CHECKPOINT_20261205.md](PREVIEW_CHECKPOINT_20261205.md).
Исходники новых Python diagnostics не добавляют совместные миссии. Issue36 открыта,
mission publication/guest apply закрыты. Далее нужен causal outer-restore contract.

Пользователь возобновил работу и поручил обновлять основную ветку чаще.
Публиковать небольшие законченные этапы после подходящих проверок, не копить
независимые изменения в большом PR. Для текущей интеграции merge разрешён.
Перед новой работой fetch development, сохранить параллельные изменения;
после push/merge сверить удалённый SHA и дать ссылку. Не повторять неизменённые
проверки без причины. Фоновой публикации после завершения чата нет.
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

Scoped host request-nonce floor закрывает superseded retries
и до, и после отправки нового ответа. RED exit4/exit5 воспроизведены; equal-nonce
retry разрешён, transport-only closure сохраняет floor, новый full scope/physical
withdrawal сбрасывает. Проверены UINT64_MAX, fresh scope/nonce1 и invalid high
nonce без отравления floor. O0/O2 mission suite, full runtime/provenance build+
test-probe/static analysis PASS; текущие runtime input hashes сверены. Pump struct
вырос: пересобирать все consumers вместе. Installed preview не заменён.
Actual UDP O0/O2 и LAN/bad_wifi PASS: correct-scope старый logical request принят
транспортом, но лишний ответ не создан; guest Ready/revision47 сохранены.
Final LAN44/47; bad_wifi47/47 forwarded/4 drops, все exits0/no forced cleanup.
Full161 Python PASS(17.348s). Подробности: MISSION_RESYNC_BACKPRESSURE.md.

Текущий checkpoint: host сначала читает bounded control burst, затем отвечает
одним актуальным snapshot за tick. Восемь queued resync -> один ответ с последним
nonce; при overflow цели хоста сохраняются, guest остаётся неготовым до своего
correlated baseline. RED exit6 воспроизведён до исправления. Mission O0/O2,
full runtime/provenance build+test-probe, static analysis и161 Python PASS(17.338s).
Actual UDP O0/O2 и pinned LAN/bad_wifi PASS с обязательным coalesced_burst=1:
LAN47/49 forwarded, bad_wifi48/48 и5 drops, exits0/no forced cleanup.
Это модель/loopback transport, не игровая приёмка. Игра не запускалась,
installed preview не заменён. Детали: [MISSION_CONTROL_BURST.md](MISSION_CONTROL_BURST.md).

Не повторять неизменённые suites без причины. Следующая сюжетная диагностика —
цепочка выбора/загрузки checkpoint и восстановления quest, causal host attempt;
DATA26 оказался навигацией, не реестром checkpoint. Для текущей сборки нужна
согласованная приёмка двух ПК/Radmin. Это не выполнено.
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
