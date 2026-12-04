# Текущее состояние и передача работы

Сверено 2026-12-05. Основной репозиторий GorkovSer/MafiaII-Coop,
интеграционная ветка — `development`. В обновление включены 25 коммитов
соавтора после PR33 (5f9077e), до bfc45fc включительно. Интеграция проверена
в `codex/integrate-update-20261204`; исходная ветка соавтора сохранена.
Результаты: [INTEGRATION_20261204.md](INTEGRATION_20261204.md).

PR34 объединён: `development`bf90850. Следующий небольшой этап в
`codex/data26-objective-links-20261204`: pinned EXE подтвердил связь DATA26 с
навигацией, type6 — маркер сюжетной цели. Его local ID/counter не checkpoint.
Добавлены воспроизводимые static checks; native runtime не менялся, игра не
запускалась. [DATA26_NAVIGATION_EVIDENCE.md](DATA26_NAVIGATION_EVIDENCE.md).

Текущая работа по issue36 — `codex/checkpoint-load-contract-20261205` от
development9dfe1ee. Закреплён native Continue selector; bounded passive reader
заменяет старый ID-only цикл каталога и скрывает IDs/rank из public stdout.
10 новых групп и полные171 Python PASS; pinned EXE audit PASS. Actual isolated
observer013920325: menu/Continue/restart сохраняют ID1/rank5 при load_starts1->2.
Новая попытка этим не доказана. Штатный выход1672ms, child/launcher0/profile0,
audio/worker errors empty. Native4876562 прежний; model/network не проверялись.
Issue36 не закрыта; mission gate остаётся закрыт.
[CONTINUE_SELECTION_EVIDENCE.md](CONTINUE_SELECTION_EVIDENCE.md).

Следующий этап: pinned INIT/save-writer stores в Application+0xb8/+0xbc;
bounded reader проверяет обе constructor tables и повторно читает40bytes/8calls.
Полные179 Python PASS(17.418s), pinned EXE audit и standalone story fixture PASS.
Actual observer014546001: menu/Continue/menu/Continue дают uninitialized/2,1/
uninitialized/2,1, совпадая с script variables. Оба loaded scenes подтверждены.
Штатный выход1546ms, child/launcher0/profile0, audio/worker errors empty.
Cache также меняется save writer, поэтому не доказывает restore/attempt.
Далее CGame INIT predicate и quest restore boundary. Native прежний.
[APPLICATION_PROGRESS_CACHE.md](APPLICATION_PROGRESS_CACHE.md).

Продолжение: отдельный GAME_MAIN_FIRST(Application+0xac/priority0) закреплён
как INIT1 reader473a10, с распознаванием в bounded layer catalogue. Его progress
compatibility path может вызвать missionPart setter; не использовать как query.
Event32 находится внутри этого INIT callback, event33 — внутри Application24
POSTLOAD; оба не являются all-layers commit barrier. Полные184 Python PASS
(17.355s),32 layer groups/pinned EXE audit PASS. Новый игровой прогон не нужен
для классификации; далее outer SAVE-service transaction/failure contract.
[GAME_MAIN_FIRST_CONTRACT.md](GAME_MAIN_FIRST_CONTRACT.md).

Пользователь просит понятную общую сборку вместо набора разрозненных файлов.
Один полный preview ZIP должен включать согласованные launcher/runtime/scripts/
control save с source commit/provenance/manifest, одинаковый для обоих ПК.
Исправлены устаревшие утверждения упаковщика/LAUNCHER об отсутствии всех тестов
и указание автоматически брать старый Releases ZIP. Название архива теперь
visual-preview; manifest schema/protocol/guards прежние. Само обновление текста
не объявляет новый архив принятым в игре/на двух ПК и не включает общие миссии.
Полный локальный ZIP от опубликованного177d814 подготовлен;24 files/hash проверены,
host/guest PrepareOnly PASS. Actual packaged-runtime observer015522999 загрузил
сцену: normal exit1656ms, child/launcher0/profile0, audio/worker errors empty.
GUI window fresh visual acceptance не установлена: CU не перечислял окна UI.
Парная сеть/модели здесь не проверялись. [PREVIEW_CHECKPOINT_20261205.md](PREVIEW_CHECKPOINT_20261205.md).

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
