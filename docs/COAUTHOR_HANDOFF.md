# Следующие действия для Codex — 2026-11-28

## Передача работы — 2026-11-29, разработка остановлена по просьбе пользователя

Закончены load-cycle diagnostics, отчёт и bounded C quest reader. Совместное
прохождение миссий ещё не реализовано. Подробные результаты сохранены ниже.

- Load/reload реально проверены: counter1->2 при том же mission epoch1.
- C-reader дополнительно проверен внешней утилитой `src/tools/questcheck.c`:
  session20261129-102444-216, все6 children quest2 (slot/text/state/name words)
  точно совпали с независимым Python snapshot. В меню candidate отсутствовал;
  чужой EXE и неверный process creation отвергнуты. Child/launcher exit0,
  original profile changes0. Это external read, не game-owner-thread acceptance.
- questcheck компилировался вручную Werror/O2; пока не включён в build-probe
  или portable ZIP. Общая сборка/suite предыдущего C-reader этапа PASS.
- Natural goToJoe completion, physical checkpoint proof, host event producer,
  guest script/apply и совместные миссии ещё не проверены/не подключены.

Дальше соавтору:
1. Review quest_observation.c/h и questcheck.c; при необходимости добавить
   отдельную сборочную цель утилиты. Не смешивать QuestStates и ObjectiveStates.
2. Подключить только opt-in read-only observation на проверенном game thread;
   сравнить с external C/Python при load/reload и естественном завершении цели.
3. Различать экземпляры/попытки: text ID, name token и slot могут повторяться.
4. Сначала доказать loaded checkpoint/lifecycle, затем host-issued goal IDs и
   game adapter. Mission journal/ENet foundation не связывать напрямую с raw fields.
5. Игровые тесты: окно на DISPLAY2, mute watchdog ДО запуска, два Escape для
   интро, отдельный профиль; после выхода проверить exit codes/profile diff.

Ручная сборка утилиты (LLVM-MinGW i686, из корня checkout):
`<toolchain>/bin/i686-w64-mingw32-clang.exe -std=c11 -Wall -Wextra -Werror -O2 -static -municode src/tools/questcheck.c src/game/quest_observation.c -o <output>/coop_questcheck.exe -ladvapi32`
Запуск: `coop_questcheck PID CREATION_FILETIME CANDIDATE_KEY`. stdout содержит
game candidate values: сохранять private, не публиковать raw session reports.
Exit0=observed,2=arguments,3=process/image refusal,4=no candidate/read refusal.
Никаких game calls/writes; status не даёт authority. Новую разработку не начинать
до возобновления работы пользователем.

## 2026-11-29: C-reader одной candidate quest, ещё без game consumer

`src/game/quest_observation.c/h` переносит подтверждённый layout в отдельный
read-only C API CoopObserveQuest с injectable reader. Проверяет manager/owner,
bounded unsigned descending lookup path128, parent/key/table, vector32,
children/parent/duplicate pointers и byte rereads до финального root metadata.
Сохраняет duplicate text/name tokens, raw parent/child states; не выдаёт
постоянные IDs. На любом отказе весь output0, в том числе после partial reads.
NOT_FOUND также reread-checked; это observation, не удаление/withdrawal proof.

Synthetic fixture O0/O2 Werror PASS: empty/zero/high unsigned key, duplicate
text/token, unknown state, root/vector/parent/path/bounds, cycle/budgets,
child/array/vector/root reread changes, missing key и null/truncation refusal.
Добавлен в build-probe/test-probe. Полная Werror/provenance сборка и общая
test-probe suite PASS; clang static analyzer не сообщил замечаний. Новый
C-reader не вызывается DLL; поздняя external acceptance описана выше.
Caller обязан проверять EXE hash/reader lifetime. Полное дерево не валидируется:
это один lookup path, в отличие от Python complete-tree diagnostic.
Report parser дополнительно отвергает пустые/пустые повторные cycle fields;
regression suite повторно PASS в PS7/native PS5.1. Native inputs не менялись.

Следующее: review C API и opt-in observation на проверенном game owner thread,
сопоставить с Python diagnostics в одной сцене/при reload. Затем естественное
завершение цели и host-issued instance lifecycle, прежде чем подключать Set/
apply. Не подменять checkpoint key этим lookup key или text/name/slot.

## 2026-11-29: локальная диагностика повторных load callbacks

Добавлен load_cycle.c/h, подключён только к существующему telemetry logger.
В строках script_progress теперь load_starts/load_phase, без wire/world changes.
Счётчик растёт на каждый observed load_started32, включая reload без нового
mission_open10. Initial32->9->10->13->33 сохраняет pending observation;
open без pending start, close/done/shutdown снимают прежнюю фазу. Overflow
не заворачивается: EXHAUSTED sticky до нового owner lifetime. O0/O2 Werror
fixture PASS, полная runtime сборка и финальная общая test-probe suite PASS.
Private package source d7fdfea реально проверен, session20261129-101144-247:
start/finish counter1, reload start/finish counter2 при прежнем mission epoch1.
Exit1578ms, child/launcher0, profile changes0, audio errors0, DISPLAY2/windowed/
muted, без peer/avatar. Worker/watchdog после выхода завершились.
Отчёт visual-session-report теперь включает load_cycle_diagnostics: missing/
malformed/duplicate fields не превращаются в0 или уверенный положительный
вердикт. Tests в PS7 и native PS5.1 PASS. Реальный отчёт:176 valid rows,
missing/invalid0, counter0->2, final phase3, nondecreasing=true, authority=false.
Подробности STORY_IDENTITY.md.
Ни один consumer не использует этот счётчик как checkpoint или разрешение.

## 2026-11-29: restore history и позднее создание активной задачи

Новый read-only native audit закрепляет child save0xa3e260/restore0xa3e2c0:
restore выделяет новый32-byte child, восстанавливает state и opaque name token
+0x18/+0x1c, parent reader добавляет его в vector. FindObjectiveByName0xa53f00
через0xa4de50/0xa3e000 ищет с конца vector и сравнивает оба слова токена.
`--story-objectives` теперь включает эти opaque words; они тоже не уникальны.
20 synthetic groups PASS; pinned native audit PASS.

Session20261129-095136-458: initial45s/50ms trace883 observations/7 retained:
empty tree ->3 quests/13 FINISHED children ->3/14 (13 FINISHED+1 IN_PROGRESS).
Load request исчез раньше добавления активного child. Reload60s/50ms trace:
1176 observations/7 retained,14 ->0 ->13 ->14, снова активный child позже
no_operation. Name token текущего goToJoe повторяет старый finished child.
Вход в подъезд выполнен обычным E; завершение goToJoe ещё НЕ подтверждено.
Diagnostic input utility получил только E с теми же PID/creation/hash/focus
guards, Werror build PASS и реальное door interaction PASS; DLL не менялась.
Normal exit1656ms, child/launcher0, original profile changes0, audio errors0,
DISPLAY2/windowed/muted, без peer/avatar; watchdog/worker после выхода завершены.

Дополнительная статическая M02 находка: RemoveObjective prototype0/2
(offset5987, lines324–331) снимает script registrations и очищает objectiveID
(PC16). В его теле нет прямого erase native child; side effects всех callees
ещё не доказаны. Нельзя считать отсутствие Lua-ссылки удалением истории.
Следующее: локальный счётчик load_started для различения повторных загрузок
(диагностика, НЕ canonical world identity), затем естественное завершение цели
и проверенный game-thread event producer. Не расширять физические permissions.

## 2026-11-29: вложенные цели и разные enum проверены

Новый opt-in `inspect_runtime.py --story-objectives` включает private quest tree
и ограниченные child vectors: 32 capacity на parent/128 children всего,
table/parent/duplicate-pointer checks, byte rereads, затем owner metadata.
Это диагностические бюджеты, не capacity движка. 18 synthetic groups PASS.
Pinned native audit PASS: QuestStates 0 IN_PROGRESS/1 TIMEOUT/2 FINISHED/
3 UNCOMPLETED/4 FAILED/5 CANCELED; ObjectiveStates 0 IN_PROGRESS/1 FINISHED/
2 FAILED. Не смешивать enum. Quest setter имеет manager callbacks.

Реальный session20261129-093744-547 прочитал 3 quests и 14 children. У quest2
одновременно две разные child instances с text ID251010003: старая FINISHED,
текущая IN_PROGRESS. Это НЕ уникальный objective ID. Native AddObjective
создаёт новый child и добавляет pointer, а не ищет по тексту. Slot только
координата snapshot, после remove/reload не постоянная identity.
Статический M02 chunk связывает этот текст с goToJoe; подробные hashes/PCs
в SCRIPT_CHECKPOINTS.md. Достижение Joe и смена цели НЕ подтверждены:
60s/100ms trace595 observations/2 retained без изменения quest state.
Штатный exit1578ms; child/launcher0, profile changes0, audio errors0,
DISPLAY2/windowed/muted; без peer/avatar. Runtime DLL прежний d6631a9.

Дальше: проследить child serialization/removal/recreation и естественный
переход одной цели, определить host-issued instance identity/lifecycle.
Не подавать text ID/slot/quest key в mission journal или physical world gate.
Чтения неатомарны, ABA не исключён. Game API calls/writes0.

## 2026-11-29: passive quest tree проверен, семантика ещё не разрешена

quest_audit.py + optional --story-quest: selected membership и полное bounded
дерево128 с parent/nil/cycle/count/unsigned descending order/object key+table
checks, byte rereads и финальной owner проверкой.13 synthetic groups PASS.
Реальный selected trace60s1187samples/5 retained всё время no_selected; полный
loaded tree snapshot при этом PASS3objects keys1/2/0, kind12, raw states2/0/0.
Не объявлять эти IDs checkpoint или state2=Active: HUD mapping/lifecycle ещё
не проверены. Production mission journal/physical gates не подключены.
Game session20261129-092422-802, fixed runtime прежнийd6631a9: normal exit0,
profile changes0, audio errors0, DISPLAY2/windowed/muted, avatars не создавались.
Следующее: native setters/getters и script/HUD связь этих objects, проверка одной
цели; не переходить сразу к записи state или запуску миссий по предположению.

## 2026-11-29: найден конкретный QUEST_MANAGER restore

Статический main0x1cbfed8, callback+4/vtable0x196aecc, read thunk0xaa1ef0 ->
0xaa1da0. Регистрация0xa3dea0 через action27 охватывает layers2/3/6.
DATA_DEPENDENT читает objects0xa99690, key object+0x0c, optional selected key
связывает object с main+0x20; DEPENDENCIES проходит объекты0xa3e050.
Exact-byte pinned audit PASS. Не считать это loaded checkpoint/готовой целью:
HUD mapping/lifecycle/error/ref contracts ещё не подтверждены, game calls0.
Следующий вертикальный срез: passive selected-object/key observation и связь
с одной настоящей целью, прежде чем вызывать mission journal/apply adapter.
Подробная цепочка и ограничения в SAVE_RESTORE.md. DLL этим не изменяется.

## 2026-11-29: имена datastore проверены в реальном load/reload

Добавлен optional --story-variables в inspect_runtime, bounded datastore_audit.py
с root/callback/bounds и reread без game calls/writes.10 synthetic groups PASS.
Реальная45s/50ms трасса889 observations/11 retained: count0 menu ->2 request
->12 DATA ->13 script, reload13->12->13 при той же pair2/1. В этой таблице
уникальный checkpoint не найден; не подставлять generic variables как world ID.
Worker session20261129-021804-857 normal exit0/profile0, DISPLAY2/windowed/muted,
audio errors0; peer/avatar не запускался. Полные имена/values только private JSON.
После reread массивов проверяются owner/metadata: synthetic mutation во время
финального чтения показала необходимость этого порядка; атомарность не обещается.
Следующее направление — QUEST_MANAGER save callback, не расширение доверия DATA.

## 2026-11-29: новая статическая цепочка datastore SAVE/DATA

Найдены и закреплены exact-byte проверками constructor0x58b1a0/subobject+0x25c0,
vtable0x190aa10, layer5 registration0x597fd0, writer thunk0x597d70 ->0x58b880,
reader thunk0x597d80 ->0x58ba30. Generic table восстанавливает count+0x4b4,
records stride12, pool+0x4b8/length+0x24b8; kind2/5 payload32bits, kind1 1bit.
Это ещё один writer script state помимо Application INIT, не checkpoint proof.
Оба callback возвращают AL1 и на чужом layer без чтения/записи, поэтому AL1
не разрешает world gate. Полный pinned audit PASS; game/memory writes0.
Подробности SAVE_RESTORE.md. Следующее: состав переменных конкретной миссии,
их порядок восстановления и общий final restore/error contract. Текущий
production DLL/сохранения/пакет этим статическим исследованием не меняются.

## 2026-11-29: PR22 включён в локальную интеграцию с исправлением R1

Remote head663f5f8 слит локально, source conflict отсутствует. Исправлен legacy
alias/clock fixture без ослабления production rollback guard. В объединённых
исходниках run-adaptive-interpolation -ReplayTraces PASS: legacy17/17 + clock
+16 adaptive groups O0/O2, все6 traces; expanded actor/foundation PASS.
Полная runtime сборка Werror/provenance в build/integrated-20261129 PASS.
Общий test-probe PASS. test-network выполнил все assertions/PASS, но внешний
caller увидел старый LASTEXITCODE=3 от намеренно неверного IPv4. Это bookkeeping
исправлено: только после всех assertions suite выставляет0; throws сохранены.
Повторный полный test-network завершён с LASTEXITCODE0, все assertions PASS.
Adaptive OFF: consumers продолжают fixed100ms, memset lifecycle не меняли.
PR22 на GitHub всё ещё old head/R1, не нажимать merge отдельно без переноса
fixture fix. Публикация нашей ветки содержит и код соавтора, и этот follow-up.
Метрики replay/ограничения — docs/PR22_REVIEW.md. Новый ZIP ещё не release.
После пересборки выполнен реальный host worker с fixed100ms, session
20261129-020710-462: synthetic guest35s с expiry/reconnect, pause5s/resume,
4 создания/4 подтверждённых удаления; child/launcher0, profile changes0,
audio/worker errors0, DISPLAY2/windowed1280x720, audio sessions1. Выход1563ms.
Это проверка default режима после интеграции, не adaptive gameplay acceptance.

## 2026-11-29: оба реальных worker запуска и passive story trace

Код mission core опубликован в Draft PR24, stacked на PR23; remote tree
79663c9eb5f49c5b882b2df130f1e6cf984a6e5d совпадает с tested local4b2f387.
Не merge/release как готовые совместные миссии. Обе роли отдельно прошли
реальный launcher-session worker через portable пакет: DISPLAY2/windowed1280x720,
audio watchdog sessions1 без ошибок, native same-account child, Continue,
synthetic peer, pause, штатный reload и выход. Host6/6 моделей, guest2/2;
оба child/launcher0, profile changed0, worker results finished, active-run
reattach во время работы PASS, после host exit ссылка не открывает мёртвый worker.
Это по одной Mafia за раз, не два физических клиента и не campaign acceptance.
Private host session20261129-015311-512, guest20261129-015836-118.

Reload намеренно отозвал visual scene approval; сам по себе load_finished не
разрешает вновь показать аватар. Не заявлять восстановление аватара после reload.
Следующий шаг кампании: доказанный loaded checkpoint и lifecycle, не ослабление
этого gate. Read-only story_trace добавлен в inspect_runtime: bounded60s,
20..1000ms, no catch-up, retained handle, история private, stdout sanitized.
10 synthetic cases + существующие story/progress audits PASS. Реальная45s
трасса891 observations/5 retained поймала request до game_open, затем open с
живым request и последующее no_operation. Подробнее STORY_IDENTITY.md.
Новый module не попадает в game DLL и не требует её пересборки.

## 2026-11-29: тесты вновь разрешены, накопленный mission core проверен

tests/test-mission-state.ps1 PASS все10 groups при O0/O2 с Werror. Полная
runtime/frontend сборка исходного c7f989b прошла; test-probe выполнил mission
fixtures, прежние production fixtures и x86 loader/profile/user-token проверки.
Timeline PR21 17/17 O0/O2 + actor/foundation PASS. Launcher files/status/game/
guard/reattach/worker/provenance PASS в PS5.1; files/status/provenance/reattach
также PS7. Это закрывает code-only hold; игра по-прежнему только DISPLAY2,
windowed и без звука, original profile сохранять.

Добавлен mission_enet adapter с отдельным M2MJv2 reliable channel2: NULL/default
gate закрыт, нужны physical proof/approved peer/format/local ticket и3 channels.
Текущий live Session protocol3/two channels/max64 не изменялся и adapter не
вызывает. Нет production negotiation или verified checkpoint reader.
Standalone ENet fixture PASS O0/O2 через настоящий loopback UDP: payload596,
32objectives, revision43, inbound_full1 и восстановление snapshot. Gate в fixture
синтетический, это не кампания/два ПК. Дополнены common build/network checks;
после добавления adapter runtime пересобран с новым provenance/Werror.
Общий test-network PASS: mission UDP, обычный handshake, world withdrawal,
receiver expiry, compatibility refusal, reconnect и worker producer stalls.
PR22 всё ещё head663f5f8 с прежним R1, не объединён. PR23 остаётся draft.

Коротко соавтору: забрать ветку codex/mission-core-20261129 после публикации,
читать текущий раздел MISSION_STATE_HANDOFF.md. Не включать physical gate по
missionPart. Исправить R1 PR22 отдельно и повторить его runner. Следующий
campaign шаг — подтверждённый loaded checkpoint и одна настоящая цель, затем
интеграция negotiated channel, не маскировка синтетической модели под gameplay.

## Текущий кодовый этап: retirement fence и local ticket allocator

mission_fence.c/h передаёт network policy fault на game owner через monotonic
atomic32 floor без записи сети в mission state. Fenced network wrapper публикует
STALLED/CLOCK/HALTED. Fenced game wrapper применяет retirement до/после pump;
guest Ready закрывается, host ledger сохраняется. Повторный floor идемпотентен,
старый fault не закрывает более новый gate. Сами reason остаются на network side.
CoopMissionPumpRetire — отдельный game-owner API. Ticket allocator выдаёт число
выше observed floor/last, не wrap; это local authorization, не world identity.

Добавлен source test_mission_fence и future runners. Ни compilation, ни tests,
ни игра/UI не запускались. Новый код не включён в observer/live transport.
Нужны прежние verified physical producer, negotiated mission protocol и
проверенный engine adapter; gate/token allocator не подменяет эти доказательства.
Контракты и очередность будущей проверки: MISSION_STATE_HANDOFF.md.

## Текущий кодовый этап: optional retry policy

mission_send_policy.c/h: явная конфигурация retry/max-blocked времени, без
runtime defaults и без включения в live transport. Deferred retry без sleep,
deadline для текущего retained packet и uint64 clock rollback закрывают send
gate; новый verified ticket выше retired floor нужен для recovery. Policy
не меняет game-thread state и не заменяет общий peer freshness gate; caller
обязан передать fault game-thread owner. Overflow имеет приоритет над backoff.

Pump/гарантированная очередь отправки принимают только callback result1;
negative/error/прочие коды не считаются enqueue success. Написаны policy
scenarios и negative pump sink, будущие runners дополнены. Никаких прогонов,
компиляции, игры или Computer Use. Всё локально, code-only до разрешения тестов.
Новые mission файлы всё ещё не вызываются observer/game_bridge; physical
checkpoint producer, protocol negotiation и engine event/apply adapters не готовы.

## Следующий кодовый этап: baseline correlation (M2MJ v2)

Guest выделяет nonzero64-bit baseline_id на Bind/RequireSnapshot; retry
RequestSnapshot повторяет текущий ID. Host resync reply обязан его echo.
Пока Ready закрыт, старый reply или snapshot0 не открывает его независимо от
revision. При принятии reply nonce не сохраняется как objective-state identity.
Serial не сбрасывается Withdraw/Bind, exhaustion закрывает gate без wrap.
Pump host refresh/coalescing сохраняет nonce исходного запроса.

Draft mission codec теперь version2/max596, snapshot84+16count, delta96,
control80; ACKnonce0/resyncNonceNonzero. Старый draft v1 больше не принимается.
Live protocol3/version6/observer по-прежнему не подключены. Исторические записи
ниже про M2MJv1/max588 описывают прежний локальный draft, не текущий формат.
Добавлен baseline fixture, исходники остальных сценариев адаптированы под
request/reply barrier. НИ ОДНА проверка/сборка/игра не запускалась; режим только код.

## Текущий кодовый этап: двусторонний mission pipeline

mission_pump.c/h соединяет game-thread Inbox->replica с одним удерживаемым
ответом ACK/resync/snapshot. До принятия ответа outgoing sink не забирает
следующий packet; Tick ограничен8 шагами. Inbound overflow закрывает guest
Ready до resync и заменяет старый ACK. PumpSet объединяет накопленные host
изменения, а при любом backpressure сохраняет полный snapshot вместо delta tail.
mission_outbox.c/h — обратная SPSC очередь и network-owner sender: повтор busy
send без потери собственного pending, один callback за Tick, scope/ticket/overflow
recheck. Enqueue не считается peer ACK. Callback обязан копировать bytes.

Pump/Sender привязаны к своим owner objects и закрыты для reentry. Ticket_floor
сохраняется при закрытии gate: прежний/меньший ticket не открывает её заново.
HostRebind сохраняет host goals/revision для нового подключения в том же
verified physical checkpoint, сбрасывая только delivery bookkeeping. Ticket0
не стирает host ledger; physical unload требует отдельного PumpWithdraw.

Написаны pump/outbox fixtures для полного model-only обмена в обе стороны,
busy/retry, coalescing, overflow, ACK accounting, смены подключения и owner gate.
Будущие build/test runners обновлены, длинные build invocations сведены в цикл.
НИЧЕГО не запускалось: нет compilation/fixtures/game/UI. Live protocol3/version6
и observer DLL пока эти модули не используют. Подробный контракт в
MISSION_STATE_HANDOFF.md. Дальше: bounded retry/freshness rules и baseline
correlation, затем проверенный physical checkpoint/game-event adapter.

## Продолжение только кодом: inbound mission queue

Добавлен mission_inbox.c/h: фиксированная8-slot SPSC очередь между одним network
producer и одним game-thread consumer, C11 release/acquire. Полный decode и
role/type validation до enqueue, copy ownership, отдельный local authorization
ticket и physical scope check при Pop. Смена checkpoint не сбрасывает индексы;
старые queued сообщения отсеиваются по ticket/scope. FULL оставляет overflow
signal; consumer получает OVERFLOW вместо молчаливой потери и должен запросить
baseline, закрыв guest Ready через новый CoopMissionRequireSnapshot.

Добавлены исходники sequential и Win32 two-thread fixtures, включая FIFO/wrap,
20k consistency stress, no-vacuous-pass handshake, stale scope и overflow.
Standalone/common runners дополнены, НИЧЕГО не запускалось/не компилировалось.
Модуль пока не подключён к game_bridge/observer и не вызывает game API; runtime
protocol3/version6 прежние. Полный контракт: MISSION_STATE_HANDOFF.md.
Следом требуется game-thread ingress adapter с удержанием outbound ACK/resync
при backpressure и отдельное подтверждение physical checkpoint producer.

## Новая задача пользователя: код для совместных миссий

Добавлен isolated draft src/coop/mission_state.c/h: host-authoritative цели,
snapshot baseline, последовательные delta, отказ replay/mutation/регрессу,
ограниченные32 цели, revision exhaustion, cumulative ACK и withdrawal.
mission_wire.c/h задаёт отдельный M2MJ/version1 codec(max588bytes), не меняя
live protocol3/version6. mission_replica.c/h обрабатывает authenticated roles,
snapshot/ACK и gap->resync; guest Ready закрыт до полного согласованного baseline.

НИ ОДИН новый файл не собирался/не тестировался. Написаны state/wire/replica
fixtures и standalone runner tests/test-mission-state.ps1, будущая сборка/запуск
добавлены в build-probe/test-probe. DLL/observer/session их ещё не вызывают.
Старые build provenance теперь не соответствуют исходникам; не упаковывать.
Ключевая интеграционная преграда остаётся: проверенного loaded-checkpoint
producer и game-thread adapter для mission event нет. Не выдумывать world ID
по missionPart и не отправлять >64bytes через существующий visual wire.
Полный контракт и следующие задачи: docs/MISSION_STATE_HANDOFF.md.
Пользователь по-прежнему разрешает только код, компьютер/аудио не трогать.

Для последнего log catch-up draft добавлены исходники регрессий в
test-launcher-status.ps1: backlog >64KiB с поздним disconnect, line4096/4097,
незавершённый oversized carry и повторный отказ без продвижения cursor.
Новые сценарии написаны, НЕ запускались в режиме «только кодом».

## Локальный draft после перехода к работе только кодом: log catch-up

Live reader отмечает catching_up, если после порции64KiB остались непрочитанные
bytes. До дочитывания UI показывает reading_log, а не старое avatar_visible из
начала журнала. Проверка длины4096 теперь применяется и к завершённым строкам;
offset/carry обновляются только после проверки всей порции, чтобы ошибочная
строка не исчезала из последующих попыток чтения. No tests/compile/UI execution
после этой правки по текущему режиму пользователя. Будущие сценарии: длинный
журнал с ранним network_bound и поздним disconnect; line4096/4097, разрезанный
на границе порций line, сохранение offset/carry/network при malformed batch.

## Последняя команда: работа только кодом, компьютер свободен пользователю

После проверки session20261129-003232-995 игра и audio watcher завершились
штатно. Пользователь играет в другие игры и разрешил продолжать только кодом:
не запускать Mafia, не трогать окна/ввод/аудио, не возобновлять Computer Use.
PR23 дополнен результатами и test-launcher-worker, remote head85bd559;
tree71a6657c5866fe44ff95e209d76add2c101b18ad совпал с локальным acb309c.

Новый локальный draft: UI читает preferences через bounded JSON reader,
request записывается атомарно. Невозможность сохранить preferences больше
не должна прерывать корректный запуск: ошибка сохраняется в crashlogs,
worker получает обязательный request независимо от optional settings write.
Сам обязательный request при ошибке по-прежнему блокирует запуск.
После последней команды новые tests/сборка/игра не запускались. Будущая
проверка: locked/readonly settings, повреждённые/oversized preferences,
недоступный request directory и восстановление исходного файла при отказе.

## 2026-11-29: повтор аудиоконтроля и production visual consumer

Исходники e7ea02a опубликованы Draft PR23, branch codex/launcher-safety-20261129,
первоначальный remote head b3e2f6c, дерево полностью совпало с локальным e7ea02a.
PR22 не включён, development не изменён, release не обновлялся.

Session20261129-003232-995 из локального ZIP e7ea02a: DISPLAY2, 1280x720,
window_contained1. Исправленный watcher был ready до запуска, audio-muted.txt
подтвердил PID25040/sessions1, watcher оставался жив в игре, error file0bytes,
после выхода завершился сам (last_sessions1). Это подтверждает работу mute API;
запись аудио не велась, абсолютное отсутствие короткого стартового звука не измерено.
Два Escape, stock Continue, контрольная сцена визуально подтверждена.
Synthetic visual_peer: первый60s, connections2 (включая штатный restart), затем
отдельный8s, connections1. Проверены expiry, reconnect, короткая pause/resume,
пауза5.5s; модели отзывались по registry и создавались заново. Итог5created/
5removed, balanced=true, visual_samples119. Положение/поворот применялись по
журналу consumer; визуальная плавность с реальным вторым клиентом не принята.
Normal exit1609ms, child/launcher0, original_profile_changed_files0.
Это одна Mafia + синтетический отправитель, НЕ два клиента/два ПК.

test-launcher-worker.ps1 PS5.1 PASS шесть случаев: clean, invalid_request,
unsupported_game, report_failed, session_busy, clean_after_failures. Исполняется
production worker в disposable root; только launch/report заменены fixture stubs.
Подтверждены result/progress/error files, fixed port и release guard после ошибок.
Настоящие GUI reattach и полный real worker+game lifecycle ещё требуют приёмки.

## 2026-11-29: статусы отказа, reattach и consumer regressions

Исправлен UI reader: retry_refused -> disconnected больше не теряет запрет
переподключения. Блокировка снимается только новым ready; stopped приоритетнее
старой паузы, retry/потеря identity/scope/timeline refusal снимают avatar flag.
Регрессия отказа сначала упала, после исправления test-launcher-status прошёл
PS5.1/PS7. Только интерпретация журнала; протокол/session transport не менялись.
Новый test-launcher-reattach прошёл PS5.1/PS7 на отдельном короткоживущем
PowerShell fixture: точный process identity, stale start ticks, traversal,
invalid request, сохранение ExitCode17 после выхода, отказ завершённому PID.
Это проверка helper, не визуальная приёмка повторного открытия реального GUI.

test_remote_actor расширен: delayed heading0->0.5 при raw heading1,
unknown heading без face, raw position22 запрещает движение при near delayed
target, repeated rejected sequence не создаёт новую модель после retirement.
Runner timeline O0/O2 + расширенный actor/foundation прошёл. Первоначальная
ошибка нового fixture (heading_valid0 с ненулевым heading) исправлена в fixture
до повторного успешного прогона; validation production не ослаблялась.

Новый test-build-provenance обнаружил, что runtime inputs ошибочно исключали
весь src/launcher, включая probe_launcher.c/window.c/user_process.c. Runtime
теперь исключает только frontend.c/manifest. Тест отказа изменённому launcher
сначала падал, после исправления suite прошёл PS5.1/PS7. Также проверены missing/
incomplete/kind mismatch, artifact/source/script mutation, added input и
изменение source между Start и Complete. Старые provenance требуют пересборки;
runtime/frontend outputs повторно собраны с Werror и новым полным provenance.

## 2026-11-29: игровая проверка и отдельный отказ PR22

Из commit ad108fd собран локальный draft ZIP (24 files), SHA256
8af7856928e9dfe3857edacb50d97c5a8544f583388d41fc25abec5639a30ecc.
Извлечён в короткую C:/MafiaCoop/integration-20261129-001935.
Session 20261129-001955-516: DISPLAY2, client1280x720, window_contained=1.
Stock Continue загрузил контрольный переулок, сцена визуально подтверждена;
движение, paused/resume->waiting_guest и штатный выход проверены.
child_exit=0, launcher_exit=0, original_profile_changed_files=0.
Второго клиента не было, моделей не создавалось; lifetime boolean=false
в этом пустом отчёте не является доказательством утечки или парной приёмки.
Это прямой start-visual-session -SecondScreen, не полная UI/worker reattach приёмка.

Аудиотребование сначала НАРУШЕНО: watcher прошёл Add-Type, но после запуска
упал на Get-FileHash из-за унаследованного PS7 PSModulePath. Пользователь слышал
игру. Отдельный mute-owned-game заглушил одну сессию Mafia; прочий звук не менялся.
Watcher теперь явно импортирует inbox Utility/Management из своего PSHOME и
проверяет команды до ready. Новый -PreflightOnly прошёл PS5.1 с намеренно
неработающим PSModulePath, без запуска игры/изменения звука. Полный повтор
watcher + startup после исправления пока отсутствует; беззвучный старт не принят.
test-launcher-guard.ps1 прошёл PS5.1: другой процесс отклонён session_busy,
после release следующий процесс получил mutex. Никакая Mafia не запускалась.

PR22 head663f5f8 проверен в изолированной source copy его runner: legacy O0
16/17, отказ alias/clock rollback line242, подтверждающий R1. Runner остановился;
clock/adaptive/O2/replay ещё не запускались. См. PR22_REVIEW.md. Не merge.

## 2026-11-29: пользователь разрешил тесты, только второй экран и без звука

Полная runtime сборка build/integration-20261129 и frontend
build/launcher-integration-20261129 завершились с Werror и provenance.
test-probe.ps1 прошёл production fixtures, x86 loader/early load, negative image,
profile redirect и user-token checks. test-remote-timeline.ps1 прошёл 17/17
при O0 и O2 плюс actor/foundation. Это текущий PR21 с consumer follow-up;
PR22 не объединён и этим прогоном не проверен.
test-launcher-status/game прошли в Windows PowerShell5.1. Новый
test-launcher-files.ps1 прошёл в PS5.1 и PS7: UTF-8/BOM, invalid JSON/UTF-8,
объектный root, exact/overflow limit, atomic replacement при reader и отказе.
Именно новый тест обнаружил, что File.Replace(...,$null) в PS5.1 получает
пустой backup path и падает. Исправлено явным [NullString]::Value; повтор прошёл.
Игровая проверка новой сборки ещё не выполнена. Разрешена только windowed
на втором дисплее, с подготовленным audio watcher и двумя Escape для интро.

## Черновик 2026-11-29: ограниченное чтение metadata

Read-CoopRunJson теперь ограничивает фактически прочитанные bytes, а не только
исходную Length файла: максимум limit+1, с отказом при превышении. Принимает
UTF-8 с BOM или без него; пустые, повреждённые UTF-8/JSON и корневые значения,
отличные от объекта, отклоняются. ConvertFrom-Json явно terminating, независимо
от настроек вызывающего кода. Live status использует тот же reader (1024 bytes
для session link); producer записывает link через общий atomic writer с уникальным
temp вместо фиксированного .tmp. Session ID в обоих readers ограничен \A…\z.
Это кодовый draft, без компиляции, тестов, replay, игры или новой упаковки.
После разрешения проверить BOM/no BOM, пустой/обрезанный/невалидный JSON/UTF-8,
корневые null/array/scalar, лимит и limit+1, замену файла при открытом reader,
появление link во время polling, сохранение старого destination при ошибке записи.
PR22 остаётся отдельно; область timeline соавтора не изменена.

## Draft PR22 рассмотрен чтением, не объединён

Head 663f5f89da7c8484cf737e8577ff3070fe25a3be получен в origin/pr22-review,
но его timeline не включён в текущую интеграционную ветку. См. PR22_REVIEW.md.
Выявлено несовместимое ожидание старого alias_and_clock_rollback: после now1001
он требует success при now1000, новый code намеренно отказывает. Новый runner
запускает этот старый тест. Нужна правка сценария соавтором, не ослабление guard.
Это вывод по исходникам, без фактического запуска. Код/fixtures/replay PR22
по-прежнему не собраны и не протестированы. Adaptive не включать, Draft не
считать готовым к merge/упаковке. Будущая интеграция отдельно должна учитывать
сохранность config при полном отзыве visual/actor timeline.

## Review PR21 и подключение render heading — без запуска тестов

Проверены diff/source и handoff PR21, точный head
4705d4df3138fb43d20794c3185be5a7123bf84a. Область соответствует договорённости:
timeline.c/h, отдельные fixtures/runner и свой документ. Блокирующих замечаний
статический review не выявил: authority не подменяется; freshness/withdrawal
проверяются до интерполяции; watermark удерживается при отказе старому/изменённому
sequence; угол интерполируется по короткой дуге в том же времени, что позиция.
Результаты 17/17 O0/O2 и full Werror — сведения соавтора, не новый локальный прогон.

PR подключён к локальной интеграционной ветке. Отдельно изменены потребители:
visual_test.c применяет frame.heading/heading_valid вместе с frame.position;
remote_actor.c использует frame angle только при включённом smoothing, иначе raw.
Raw s остаётся источником scope/authority/distance guards, без присваивания туда
задержанного pose. Файлы timeline соавтора дополнительно не правились.
PR21 также вручную объединён на GitHub: development commit 4ee648a; дерево
объединения сверено с рассмотренным head, различий нет.

Выявлена интеграционная особенность visual consumer: его retire() безусловно
обнулял timeline после отказа, стирая rejection watermark модуля. Разделены
retire_model() и полный retire(): при timeline refusal удаляется модель с
сохранением состояния, которым владеет timeline. На withdrawal/scope change/
pause полный сброс сохранён. Сам timeline уже обнуляет себя на невалидном/
просроченном current; эта семантика не обходится. Actor consumer сохраняет
watermark при отказе, его retire не обнуляет timeline. Новый follow-up требует
проверки повторного stale/mutated mailbox через настоящий visual consumer.

Пользователь по-прежнему запретил тесты/сборку/игру до отдельной команды.
Потребительский follow-up НЕ проверен компиляцией, fixtures или в игре.
Перед новой упаковкой нужна полная пересборка всех потребителей расширенных
CoopRemoteFrame/Timeline и согласованный одинаковый ZIP для двух ПК.
В будущем отдельно проверить raw mode, smoothing mode, unknown heading,
переход через ±π, смену scope, большие скачки и отзыв на паузе/разрыве.

## Продолжение без тестов: этапы worker и восстановление чтения статуса

Дополнительно UI записывает work/active-launcher-run.json после запуска worker.
Повторное открытие ТОЙ ЖЕ preview папки восстанавливает только наблюдение:
run_id проверяется, PID сопоставляется с точными StartTime ticks и системным
PowerShell path. Handle удерживается через EnableRaisingEvents для ExitCode.
Ни новая игра, ни замена worker, ни завершение какого-либо процесса не выполняются.
Мёртвый/reused PID игнорируется. Ошибка сохранения ссылки не прерывает сессию.
Нужно отдельно проверить reopen при живом worker, старый PID, повреждённую ссылку,
закрытие двух наблюдающих окон и завершение worker во время подключения UI.

В той же черновой ветке launcher-safety добавлен launcher-files.ps1: ограниченное
чтение run JSON с FileShare.Delete и атомарная запись через File.Replace/Move.
session-state.json отдельно сообщает подготовку профиля, реальный probe_loaded,
проверку профиля и итоговый отчёт. Ошибка progress-файла не прерывает игру.
Worker заранее создаёт неуспешный результат, сохраняет исходную причину даже при
ошибке дополнительного логирования и возвращает машинные failure codes.
UI показывает русские сообщения для типовых ошибок, повторяет чтение статуса
после временного сбоя и не называет игру закрытой при смерти worker без отчёта.
Новый helper включён в упаковку. Исходный exception подготовки профиля сохранён
как InnerException. Ни тесты, ни синтаксический запуск/сборка/игра НЕ выполнялись.
При будущей приёмке проверить metadata replace во время чтения, временный IO
сбой с восстановлением UI, смерть worker при живой игре, ошибки записи логов/
результата и полный цикл подготовки/игры/проверки сейвов. Эти изменения пока
не включены в опубликованный рабочий ZIP и не должны иметь статус «проверено».

## Новый код без тестового запуска: защита одновременных launcher workers

Также добавлена привязка native build к исходникам: build-provenance.ps1,
интеграция build-probe/build-launcher/package-visual-mvp. Build сначала пишет
complete=false, затем отмечает complete=true только после успеха и проверки,
что набор/байты входных файлов не менялись за время компиляции. Упаковщик
сверяет текущие исходники и хеши DLL/EXE, проверяет скопированные бинарники,
кладёт оба provenance JSON в manifest и повторно проверяет чистоту/commit.
Старые build директории без metadata теперь требуют новой сборки; нельзя
создавать metadata вручную, выдавая старые бинарники за актуальные.
Эта часть тоже НЕ запускалась, не собиралась и не тестировалась. Сначала после
разрешения проверить изменённый исходник, подменённый бинарник, незавершённый
build и изменение исходников во время сборки/упаковки. Подробнее BUILD_PACKAGING.md.

Пользователь запретил текущие тесты. Добавлен launcher-guard.ps1: per-user Local
named mutex общий для разных распакованных preview. Worker захватывает его до
подготовки профиля и держит до завершения игры, отчёта и записи результата.
Занятая блокировка или уже существующая Mafia дают код session_busy; UI выводит
понятную подсказку, без остановки чужой игры. Abandoned mutex допускает новый
worker только после повторной проверки отсутствия Mafia. Никакой правки штатного
игрового mutex или диагностического второго клиента здесь нет.
Guard освобождается в finally даже при ошибке записи result; helper включён
в упаковщик. Изменения НЕ проверялись запуском/fixtures/игрой/сборкой.
После разрешения тестов проверить два worker из разных папок, занятый game,
abandoned worker и ошибку записи результата; не выдавать этот код за принятую сборку.

## Разделение работы и поиск игры

Соавтору передана отдельная ветка codex/avatar-smoothing: remote_timeline.c/h,
собственные тесты и docs/AVATAR_SMOOTHING_HANDOFF.md; без изменения launcher,
session/game_bridge/protocol и без самостоятельного merge. Этот блок меняет
только launcher/game discovery/упаковку/документацию, timeline не трогается.

Добавлен launcher-game.ps1: нормализация root/pc/EXE/кавычек и кнопка «Найти»
для ограниченного поиска Games/Steam libraries. UI проверяет закреплённый hash
до worker; гость не может ввести свой адрес или loopback. Поиск не подменяет EXE,
не сканирует диски рекурсивно. Проверки test-launcher-game.ps1 пройдены в PS7 и
Windows PowerShell5.1, реальная установка на этом ПК найдена. Новый helper включён
в упаковку. Пользователь прислал скриншот предыдущего окна со status-кодом:
элементы помещаются; новая кнопка поиска ещё отдельно визуально не проверена.

## Текущий блок: состояние подключения и автоматический итог сессии

Новый одиночный smoke завершён: окно1280×720 и контрольная сцена подтверждены
визуально, reader на реальном журнале показал waiting_guest/paused/waiting_guest.
Автоматические result/session-report сохранены, child/launcher0/profile0,
avatar_created=false, штатный quit1609мс. Подготовленный CoreAudio watcher
приглушил 1 сессию Mafia и завершился вместе с ней. См. TESTING.md.
UI текст отдельно на экране не проверен, новый пакет на двух ПК не принят.

Пользователь повторно потребовал тесты только в окне и без звука. Visual entry
теперь задаёт Windowed=true независимо от SecondScreen, меняя только video config
изолированного профиля до запуска. Для агентских тестов добавлен отдельный
tests/watch-owned-game-audio.ps1: CoreAudio инициализируется до старта, затем
приглушаются только аудиосессии свежего закреплённого PID, прочитанного из явного
журнала запуска. Наблюдатель тестовый, в пользовательский ZIP не включён.
Первый новый worker smoke в меню завершён exit0/profile0 и правильно сообщил
avatar_created=false. Он выявил fullscreen из контрольного video config; поэтому
оконная настройка теперь отделена от переноса на второй монитор.

Добавлен scripts/launcher-status.ps1: ограниченное последовательное чтение
единственного журнала по явной session-info.json ссылке worker. UI теперь
различает запуск/ожидание/связь до загрузки/созданный аватар/паузу/reconnect/
отказ/конец согласованной сцены. Гостю запрещён собственный IP в UI.
Сам reconnect в моде уже реализован; повторной независимой петли в launcher нет.
Worker сохраняет session-report.json после штатного завершения и отказывает в
успешном итоге при неизвестном exit, изменённом профиле или дисбалансе созданных
моделей. Новые вспомогательные файлы включены в package-visual-mvp.ps1.
Проверки: scripts/test-launcher-status.ps1 под PS7/Windows PowerShell5.1,
scripts/test-visual-report.ps1, production test_session_retry.exe.
Новая часть UI требует отдельного игрового прогона, не наследует приёмку старого
EXE только из успешного теста прежнего ZIP. Ранее выпущенный ZIP не заменять
вручную отдельными скриптами; для обоих ПК готовить одинаковый полный пакет.

## Сверка с хостом и следующий диагностический шаг

Четыре итоговых поля хоста теперь проверены по локальному JSON: child_exit_code=0,
launcher_exit=0, original_profile_changed_files=0,
model_lifetimes_balanced_after_exit=true, 12/12 моделей. Это совпадает с гостевой
сводкой `7005fc1` (10/10 и 5/5). Старый host журнал не показывает новых созданий
после scene_approval_ended=32; новый preview после replay не принят по журналам.
Сами гостевые журналы/JSON на GitHub не опубликованы, только сводка.

Добавлены временные отметки network событий и bounded timeline отчёта; см.
верхний раздел TESTING.md. Сессии/протокол не менялись. Тесты отчёта:
scripts/test-visual-report.ps1; интеграция: scripts/test-visual-network.ps1.
Новый build: build/network-timing-20261128 (локальный, не portable release).
Не смешивать его с готовым ZIP на одном ПК посреди парного теста.

Дальше: получить приватно старый гостевой probe.log/JSON для проверки доступных
свидетельств; для точного сопоставления disconnect/timeout провести отдельный
согласованный парный прогон одной новой сборки с синхронизированными часами.
Не исправлять reconnect вслепую по числу timeout. Не менять sandbox firewall:
обвинённое ранее offline правило фильтрует другую учётную запись, не Mafia.
Текущие игры завершены штатно. Ниже сохранена прежняя гостевая сводка.

## Гостевая приёмка двух ПК — новые результаты

Пользователь разрешил запуск командой «Старт» и сообщил об успешных визуальных
проверках на обоих ПК через Radmin: движение/поворот, пауза без дублей, выход и
повторный вход гостя, исчезновение модели при выходе хоста и перезапуск задания
с последующим новым запуском preview. Это сообщения пользователя, не независимая
запись обоих экранов. Агент проверил гостевые журналы и сохранил локальные JSON
отчёты `visual-session-report.ps1` после обычного выхода.

Для двух завершённых гостевых игровых сессий: `child_exit_code=0`,
`launcher_exit=0`, `original_profile_changed_files=0`,
`model_lifetimes_balanced_after_exit=true`. Циклы создания/удаления: 10/10 и 5/5.
Полные журналы, адреса и пути пользователя в Git не включены. См. новый раздел
2026-11-28 в TESTING.md. Версия — неизменённый launcher preview 20261127.

Следующий шаг соавтора: сопоставить эти четыре поля с отчётом ХОСТА и проверить
его локальные наблюдения/запись. Повторный свежий запуск после перезапуска задания
подтверждён пользователем, но отдельная новая гостевая сессия для него не найдена;
не представлять его как независимую журнальную приёмку. В последней гостевой
сессии также были disconnect/retry/timeout; причина и длительность относительно
действий игроков не установлены, непрерывная безошибочная связь не заявляется.
Без новых свидетельств не считать весь парный прогон независимо проверенным,
не повышать сборку до принятого релиза и не объявлять сюжетный кооператив готовым.
Никакой новой игры/фонового теста для оформления отчёта не запускали.

Далее сохранён исторический план 2026-11-27: его запрет запуска и отсутствие
результатов больше не описывают этот завершённый гостевой прогон. Проверка
свойств нового EXE-лаунчера целиком по docs/LAUNCHER.md всё ещё не завершена.

**Для установки/парного теста на другом ПК:** docs/CODEX_TWO_PC_RUNBOOK.md.
Пользователь поручает другому Codex поставить готовый ZIP с проверкой хешей,
подготовить роль гостя и ждать общей команды «Старт». Хост готовится аналогично.
Сейчас это публикация инструкции, а не запуск игр в текущем чате. Версию нельзя
незаметно менять на одном из ПК посреди приёмки; результаты собираются с обоих.

**Текущее поручение:** сначала опубликован этот план (`9f2742c`), затем локально
подготовлен отдельный GUI-лаунчер (scripts/coop-launcher.ps1 и launcher-session.ps1).
Вместо CMD добавлен нативный MafiaII-Coop.exe (GUI subsystem, asInvoker, своя иконка,
CREATE_NO_WINDOW для PowerShell), сборка scripts/build-launcher.ps1. Оформление:
белая serif-типографика, тёмная геометрия и красные акценты. Выбор порта удалён;
worker всегда передаёт 28960, старые сохранённые port/second_screen игнорируются.
Пользователь поручил опубликовать исходники и собранный архив, затем сам проведёт
проверку двух ПК. Публиковать как предварительную сборку, не как принятый релиз.
Инструкция пользователю/второму Codex: docs/TWO_PC_TEST.md. Агенту новый EXE/игру
пока не запускать; результаты пользовательской приёмки ещё не получены.
На главной README добавлены ссылка на Releases/Assets и инструкция запуска EXE;
исходники не выдаются за готовый архив, новый лаунчер остаётся непроверенным preview.
Старое окно GUI видно на скриншоте пользователя рядом с CMD. Новый EXE ещё не
запускался; сохраняется запрет открывать игру и выполнять функциональные тесты.
Галка второго монитора удалена вместе
с передачей параметра, добавлены кнопка «Крашлоги» и приватные JSON-отчёты ошибок в
work/crashlogs (это не нативные minidump). Правка выполняется только статически,
без запуска GUI/игры/функциональных тестов. Архив остаётся launcher-draft, а не
проверенным релизом. Runtime не изменён. Следующий шаг — разрешение на пакетную проверку
по docs/LAUNCHER.md; не возвращать внутриигровое меню и не заявлять соединение по
одному факту запуска скрипта. Публикация непроверенного лаунчера теперь прямо
разрешена пользователем для его самостоятельного тестирования.

База: `development`, проверенный runtime из `2e9a4a3` / PR #15–16. Цель сейчас —
приёмка визуального MVP на двух разных ПК; меню/лобби не возвращать. На одном ПК
два настоящих клиента уже прошли движение/поворот, паузу, выход/повторный вход,
перезапуск задания и чистое завершение. Это не готовый сюжетный кооператив.

1. На обоих ПК: одна и та же переносимая сборка с manifest/checksum, совместимая
   Mafia II Classic и одна сеть Radmin. Распаковать в короткий путь `C:\MafiaCoop`.
   Исходники GitHub сами по себе не заменяют собранный preview. Не менять EXE,
   исходные сейвы, защиту Windows и правила сети без необходимости.
2. Сначала хост запускает команду ниже со своим Radmin IPv4, потом гость — со
   **тем же IP хоста**. Путь игры заменить, если отличается. Порт у обоих 28960/UDP.
   На двух ПК НЕ нужны `ConcurrentHostSession` и `BackgroundVisualTest`.

   ```powershell
   .\scripts\start-visual-session.ps1 -Role host -Address 26.X.X.X -GameDirectory 'C:\Games\Mafia II Classic'
   .\scripts\start-visual-session.ps1 -Role guest -Address 26.X.X.X -GameDirectory 'C:\Games\Mafia II Classic'
   ```

3. Каждый запускает только свою строку, пропускает интро двумя Escape и выбирает
   штатное «Продолжить». Скрипт создаёт отдельный профиль из общего контрольного
   сейва. Сейчас сейв хоста НЕ передаётся: оба независимо загружают одинаковую
   сцену. Соединение автоматическое, кнопки в игре нет. Один игрок отходит от
   общей точки появления. Поздний гость допустим в той же исходной сцене.
4. За один сеанс: движение и поворот по очереди; несколько минут совместного
   наблюдения; пауза/продолжение каждого; обычный выход и повторный запуск гостя;
   выход хоста; в конце перезапуск задания. После смены сцены модели должны
   исчезнуть до нового запуска preview. Проверять дубли, зависшие модели и FPS.
5. Codex на каждом ПК наблюдает свою игру локально; доступа ко второму ПК у Евы
   автоматически нет. Согласовать «иду/поворачиваюсь/пауза», записать короткие
   видео обоих экранов с общей точкой отсчёта. Handshake/remote_active без видимой
   модели не считать успехом; пинг VPN не выдавать за задержку отображения.
6. После штатного выхода на каждом ПК выполнить `scripts/visual-session-report.ps1`
   с `-SessionDirectory <папка его сессии>`. Сопоставить видео и оба журнала:
   число созданий/удалений, отсутствие старой позы/дублей, exit 0 и profile changes 0.
   Приватные сырые логи/сейвы в публичный GitHub не добавлять. В TESTING.md записать
   краткий обезличенный результат; обновить этот handoff в том же коммите.
7. Исправлять только воспроизводимые дефекты этой приёмки. Затем удобный запуск
   и понятные ошибки соединения; анимация/никнеймы — следующий согласуемый этап.
   Общие миссии, бой, машины и передача сохранения требуют отдельной реализации.

---

> Latest checkpoint — 2026-11-27. The rejected menu/lobby experiment is absent
> from development; preserved only on local unpushed codex/native-menu-20261126.
> Two real clients now run on this one PC using explicit isolated diagnostics:
> a caller-scoped launcher mutex name and pinned focus-message handler bypass.
> Neither is enabled by normal portable launches. Default one-game guard remains.
> Native host 20261127-150020-095, guest 20261127-150051-428 and replacement guest
> 20261127-150320-411 reached visible career gameplay. Both remote models appeared;
> independent movement/facing, each player's manual pause/resume, guest exit/rejoin
> and host exit were checked. Nine creation/removal cycles balanced; all exits 0
> and original profile changes 0. See TESTING.md and VISUAL_MVP.md.
> Reduced visual MVP estimate ~85%, not a campaign co-op estimate. Still pending:
> real two-PC/Radmin routing and sustained visual quality/FPS. A follow-up pair
> (151254-545 host / 151323-601 guest, date 20261127) replayed the mission on each
> client: event 32 ended scene approval, no model respawn after reload, 1/1 owned
> lifetime each, both child/launcher 0 and profile changes 0. No game remains.
> Do not restore the menu or use backend Continue to enter gameplay.
> Next: finish those acceptance checks when a second PC is available; retain the
> fixed-scene limitation and default-off physical actor authority.
>
> Previous checkpoint — 2026-11-26 (resumed at the user's request; supersedes the
> historical pause note below). Visual guests now retry transport loss/timeout
> with a two-second delay. The local session policy is default-off outside visual
> guest mode; protocol/module remain 3/6. Observed protocol refusal blocks retries.
> Old pose, peer identity and scene agreement are cleared before reconnecting.
> One-load visual approval and physical-authority refusal remain unchanged.
>
> Pinned Werror build, new real-loopback retry fixture, full network suite and
> visual-isolation suite passed. Native session 20261126-230119-981: one actual
> guest game, three sequential synthetic hosts, late-host/replacement recovery,
> visible model shown to the user, pause/resume, nine complete ownership cycles,
> clean exit 1735 ms, child/launcher 0, original profile changes 0. No test process
> remains. Details and limitations: VISUAL_MVP.md. Simultaneous real-client and
> remote Radmin acceptance remain pending. Reduced visual MVP estimate ~75%; no
> campaign/combat co-op completion claim. No background automation was created.
> Latest checkpoint — 2026-11-24. The user requested publication after ten more
> minutes, then stopping work until later. No continuing/background work is
> scheduled. Resume only when the user asks.
>
> Published baseline: `9e1919d26934bb2faec555237d628d51e352f19c` (PR #12).
> Additional checkpoint: launcher window/cleanup diagnostics and the same-PC pair
> attempt. The second game naturally exited 0 before its own window; handshake
> alone is not two-client acceptance. Production one-game guard and original game
> files remain unchanged. Pinned Werror build, loader/profile/user-token fixtures,
> normal native host loading/exit and unchanged original profiles passed. See
> VISUAL_MVP.md for exact sessions and results. Only one PC is available; the
> next gameplay acceptance still needs a second real client. MVP estimate stays
> around 70% for the reduced visual-only scope, not a full campaign mod.
# Указания соавторам и текущее состояние

## Current portable checkpoint (2026-11-24)

Published network core: f75c1d3 / PR #10. Portable scripts now prepared/tested:
start-visual-session.ps1 (role/address, fresh isolated profile, checksums/path
limit/host bind address, PrepareOnly), package-visual-mvp.ps1 (11 files + manifest,
no original game assets/EXE, existing authorized save + ENet license).

Candidate extracted to C:\Temp\Mafia Coop 7fc562b6\MafiaII-Coop-visual-preview.
Real packaged GUEST / PID 2568 / session 20261124-044747-289 exited normally.
Visible network model accepted against synthetic HOST. Native mission replay
ended scene approval at event 32; second load finished, no new model. Exit 1641ms,
child/launcher 0, original profile changes 0. Both native roles are now separately
accepted against synthetic counterparts. NOT simultaneous two-game/two-PC proof.
Console package checks: path with spaces, host/guest/casing, Windows PowerShell5,
six bad endpoints, missing game, path-length refusal and changed-DLL refusal
before profile writes. Old overlong extraction is NOT used for native launch.

Private packaging reports: work/visual-package-candidate.json,
work/visual-package-smoke.json, work/portable-native-case.json. Dist ZIP is a
local preview artifact; final package should be regenerated at the published
source commit so its manifest points to that exact source. Synthetic helper
supports bounded 10-minute tests; only guest fixtures deliberately reconnect.

Remaining real acceptance: two actual clients on two PCs/Radmin and longer play.
User availability question about second PC remains unanswered. Assume only this
PC until answered; do not fake two-PC acceptance. Do not expand back to story,
combat, physics/AI or cars. Scope is the approved model-only first MVP.
Latest user workflow: finish code chunks, combine native checks in one session,
GitHub ~every20min with "обновила" + link; Computer Use only for concrete UI work,
continue console/code if interrupted. Do not repeatedly reread this document.

## Current accepted network-visual stage (2026-11-24)

Last published checkpoint b85afc9 / PR #9 is the offline visual lifecycle.
Local VisualNetwork code now passed one combined native batch after fixes:
session 20261124-042020-189 / PID 24020 EXITED, 88 model samples, six creations /
single releases / registry absences, zero timeline refusals. Stall/expiry/recovery,
peer reconnect, pause/resume rebind, independent local input and exit begun with
live model passed. Child/launcher exit 0, original profile changes 0. One game +
synthetic peer only; no two-PC claim. Wrong-scene refusal passed in previous batch.

Build visual-network-20261124. Baseline network suite and production fixtures
passed; visual scope fixtures passed match/mismatch, five bad configs, stable
receipt, physical authority isolation and stopped-zero. Latest pure visual event
fixture passed late paused-frame ordering and one-load scene consent. Two native
findings fixed: per-poll mixed-clock receipt timestamps and id4 relatching after
id35. New scene/reload approval now fails closed until process restart; that added
state rule has pure-event fixture acceptance, not a new level-switch game run.

Current target remains minimal visible model without animation/collision.
Next: simple portable launch package and longer combined checks; ask/await second
PC availability for genuine two-player/Radmin acceptance. An availability question
is pending; meanwhile assume only this PC. No new campaign/AI infrastructure.
GitHub every ~20 minutes, final-packet report in chat; only tested code. Computer
Use only for specific game tests/publication, never for idle code work.
See VISUAL_MVP.md for evidence and limitations.

## Current local checkpoint: native visual batch accepted (2026-11-24)

Published previous packet: 60e61bf (PR #8). New visual_test.c/.h and
-TestVisualAvatar now passed one real isolated career batch: visible model,
XY motion, in-place turn, stationary hold, registry-confirmed retirement and
unaffected local input; 30 samples, native exit 0, original profile changes 0.
Session 20261124-034633-203 / PID 18560 has exited. Build visual-mvp-20261124;
full build/loader checks and four invalid launch combinations passed. The new
visual heading reader was accepted in that same run. See VISUAL_MVP.md.
Next code chunk is network-driven visual application in one explicitly agreed
fixed scene, followed by one combined native batch, not many tiny game launches.
Current instruction: update GitHub about every 20 minutes, report each final
packet; use Computer Use only for specific game checks and publication. An
interrupted UI session does not stop console/code work. Do not reread handoffs
repeatedly. Physical Human stop remains unresolved and is outside this MVP.

## Срочная передача: упрощённый визуальный аватар согласован

Пользователь подтвердил: сначала видимая модель, двигающаяся/поворачивающаяся
по сети, БЕЗ анимации ходьбы и столкновений. Не продолжать дорогую борьбу с AI
ради первого MVP. Найден кандидат FrameWrapper type 0x37, allocation 0x88,
factory 0xac9cd0, vtable 0x196d6e0. Static byte audit прошёл; он не Human/Player.
Native visual SetPosition slot 0x7c -> 0x1164d40, SetDirection slot 0x80 ->
0x1175120. Generic setup/activate/removal требуют отдельной приёмки. НИ ОДИН
FrameWrapper native call пока не исполнялся. Следующий шаг: один изолированный
опциональный visual-avatar lifecycle test на клоне модели, затем сетевое
применение pose в фиксированной сцене. Не вызывать на нём Human Setup/AI API.
Реальное чтение нового heading также ещё ждёт игрового теста. Всё остальное
pose replication уже прошло перечисленные ниже сборку/консольные проверки.
Обновление сейчас затребовано пользователем до исчерпания лимита.

## Local MVP pose stage after published 50a6172

Protocol 3 / module 0.0.5 adds optional explicit visual heading to STATE, session,
mailbox and actor face callback. Pinned build/audit, five changed production
fixtures and network cases passed (mailbox expected-angle fixture corrected and
rerun alone, both sides 61 snapshots). Current source is under build/mvp-pose-20261123.
Visual heading reader and native face backend have not had in-game acceptance.
Do not claim a controlled guest or publish that as a playable mod. Work next on
the smallest owned visual avatar, avoiding new campaign/network infrastructure.
Computer Use only for a specific game test or one publication packet; continue
console/code work if UI is interrupted. Existing separate-player ownership and
scene authorization boundaries remain unresolved, not silently bypassed.

## Последнее решение пользователя: сократить объём до MVP

2026-11-23: сначала только два персонажа в одной фиксированной сцене,
подключение, появление, движение/поворот и штатное отключение. Бой, NPC, машины,
сюжетная синхронизация, катсцены, сейвы и reconnect отложены. Не продолжать
широкую инфраструктуру кампании. Ближайшее препятствие — управляемый отдельный
аватар; использовать готовую основу, если она действительно совместима и
сокращает работу. Приёмка MVP — два реальных ПК и видимое движение с обеих сторон.
Полный план сохранён как отложенный в ROADMAP.md; MVP не считать полной кампанией.

# Current local stage: Player control observer (2026-11-23)

After published 5bc93c3, added a read-only concrete Player control reader and
pinned class/factory/query audit. Full build, audit and loader/profile suite
passed; expanded production telemetry fixture passed. Isolated game session
20261123-231437-105 / PID 29900 was loaded manually by the user. All 100 control
samples were accepted, including modes 10, 0, 1 and 5. A one-second native Up
input moved Vito; input released and focus retained. Native quit took 2 seconds,
child/launcher exit 0, original profile changed files 0. No Player control method
or spawn was called. Native CUA window access was restored; stale internal browser
handles failed, a fresh IAB tab succeeded. Do not treat old node tool cancellation
as blocking all code work. Details: [PLAYER_CONTROL.md](PLAYER_CONTROL.md).
Full campaign readiness remains approximately 10%, subjective.

Последнее указание пользователя, 23 ноября 22:50 МСК: тесты и публикации снова
разрешены, GitHub обновлять примерно раз в 15 минут с отчётом в чат. Повторное
перечитывание инструкций и лишний расход пользователь запретил. Остановка
Computer Use не отменяет разработку/консольные проверки; не обходить остановку
UI альтернативным вводом. Публиковать только проверенный этап.

Foundation stage прошёл pinned full build, 6 Python scripts, 10 production
fixtures, 9 loader/profile checks, network suite и 4 presets/7 refusals.
Реальный LoopbackHost передал 111 движущихся player snapshots пассивному peer;
native exit 0, исходный профиль неизменен. Это не two-PC Radmin и не remote avatar.

Также подготовлен entity_map.c/.h: ограниченная таблица host network ID ->
локальный GUID для player/NPC/vehicle, без указателей/нативных вызовов. При
смене/отзыве мира старые записи уходят в retirement; новый мир не принимается
до подтверждённого отсутствия всех старых GUID. Отсутствие подтверждает внешний
registry callback, reentry на время callback закрыт. Это bookkeeping, не готовая
синхронизация NPC/машин и не разрешение на spawn. Теперь собран и проверен fixture.
Host-only allocator выдаёт session-scoped uint64 IDs без повторного использования
и отказывает при исчерпании. Входящие NPC/vehicle bindings разрешены только от
player 1 (хоста); локальные runtime GUID никогда не становятся сетевыми ID.

Текущая локальная работа: bounded receiver-local interpolation (8 snapshots,
100 ms delay, no extrapolation, immediate authority withdrawal), optional/off
actor integration, Loopback/Radmin diagnostic presets. Дополнительно сохранены
наблюдения refcounts/MoveDir после отмены и исправление resize-race размещения
окна. Основа интеграции — 167f01c. Ранее прерванный loader suite не считать
пройденным; новый полный прогон завершился успешно. Следующий участок —
проверяемая AI ownership/physical stop, затем настоящий backend и world producer.

Сводка обновлена: 23 ноября 2026 года. Основа текущего этапа:
`607c6786dbcd6812ce0756faf75a5356af56a0a0` в `development`.
Пользователь возобновил тесты и разрешил нужные проверки на втором мониторе.
World agreement прошёл fixtures, но не игровое согласование двух миров.
Этот хеш обозначает основу этапа, а не будущий HEAD документа.

Текущий участок: `codex/local-script-test-20261123`, offline scripted movement и приёмка
registry-guarded Human. Полная сборка, Python/C/loader проверки и сетевой suite
выполнены; исправлен только учёт полученных пакетов в bridge fixture после
обнуления снимка при отключении. В реальной игре подтверждены создание Human,
valid queue/AI observations и registry-confirmed удаление в двух отдельных
процессах; оба выхода 0, исходный профиль неизменен. Пассивный peer получил
104 active snapshots во время движения Вито. Offline TestScriptMove впервые вызвал
Start/End/Release: команда принялась и перешла 0 -> 2, но Human продолжил движение.
Физическая остановка НЕ принята. Далее: отличить оставшуюся дочернюю задачу от
возобновившегося автономного ИИ и добиться проверяемой отмены/остановки
scripted movement; не открывать remote/world gates по результату локального теста.

Новое статическое основание: command type 4 -> SetMoveToBBRec -> task vtable
0x197ce28; update читает command+0x0d через 0xf3c9b0 и ставит task result 3.
RequestEnd теперь вызывает штатный setter 0xf3c9a0, сохраняя command state/Sync;
прежняя запись command state 3 отменой не подтверждена и заменена. Конкретные
пути scheduler cleanup найдены, но физическая остановка/баланс ссылок в игре
ещё не проверены. См. SCRIPT_MOVE.md; backend по-прежнему не подключать.
Pinned full build/audit, девять production fixtures и девять loader/profile
checks прошли; новый guard-reentry тест не вызывает игровые функции. Новый
локальный диагностический caller работает только без сети/coop-session.ini,
на изолированном профиле и собственном registry-confirmed Human. Он не создаёт
world agreement. Native Sync release/registry removal и штатный выход 0 прошли;
исходный профиль неизменен. Следующий шаг — child/task и AI lifetime при отмене.

## Обязательно перед работой и каждым коммитом

1. Прочитать `AGENTS.md`, этот файл и [полное задание](REQUIREMENTS.md).
2. Получить актуальные удалённые ветки и проверить свою рабочую копию. При
   параллельной работе использовать отдельную ветку/worktree; для новых веток
   по умолчанию применять префикс `codex/`. Не сбрасывать чужие изменения.
3. Перед каждым коммитом сверить эти указания с фактическим результатом.
   Если меняются задача, исполнитель/участок, поведение, проверки, ограничения
   или следующий шаг, обновить соответствующие пункты **в этом же коммите**.
   Если состояние не изменилось, не придумывать обновление ради изменения файла.
4. Подробные проверенные результаты писать в [TESTING.md](../TESTING.md).
   Здесь оставлять краткое текущее состояние и следующий проверяемый результат.
5. Проверять staged diff, не добавлять игры, сохранения, логи, личные пути/IP,
   дампы, ключи, сборки и материалы без права распространения.
6. Сохранять содержательные этапы коммитами. Перед интеграцией снова сделать
   fetch, сохранить авторство/историю обоих участников, не использовать force.
   Порядок публикации и проверки удалённого хеша: [GITHUB.md](GITHUB.md).

## Цель и приёмка

Полная цель — вся основная сюжетная кампания Mafia II Classic вдвоём через
Radmin VPN: игроки, бой, транспорт, NPC, сюжетные события, контрольные точки и
прогресс у хоста. Первый контрольный результат — два разных ПК полностью
проходят одну настоящую сюжетную миссию, включая провал, восстановление и
сохранение результата. Free roam, fixture, загруженная DLL и passive peer
этот результат не заменяют. Играбельный кооператив пока не получен.

## Что уже объединено

- Коммиты `kowmap` до `a73f70c` и вся цепочка PR #1 до `2b74f22` входят в
  проверенную основу `4b17c55`. Не переносить их повторно через cherry-pick.
- Есть SHA256-gated observer, изолированный профиль, чтение координат игрока,
  ENet worker и пассивный приёмник. Нет применения удалённого состояния к миру.
- Исправления DPI/размещения окна и read-only обход фабрики сущностей включены.
  На реальной игре найдены кандидаты Human/Player; создание и безопасное
  удаление удалённого аватара ещё не проверены.
- Телеметрия на паузе немедленно становится inactive и остаётся такой до
  game_unpaused. Анализатор отклоняет снимки на паузе и новую активность после
  shutdown; строгая проверка требует закрытия миссий и меню до shutdown.
- Нативный fixture использует управляемое время и собственную память.
  Подстановка отсутствует в игровой DLL. Сборка, Python/PE, девять проверок
  загрузчика/профиля и network suite прошли; fixture прошёл 100 запусков подряд.
  Новое поведение на настоящей игре ещё требует проверки.
- Проверен отдельный [контроль ввода](INPUT_DIAGNOSTIC.md): в этой сессии
  sky.press_key передаёт Down/Return как сообщения Windows с scan=0, но готовый
  буфер DirectInput не получает соответствующих событий. Это конкретное
  ограничение проверенного пути автоматизации; не повторять те же попытки и
  не считать их входом в сюжет. Теперь разрешён и проверен native scan-code путь, см. актуальный раздел ниже.

## Ближайшая работа

| Направление | Следующий проверяемый результат | Ограничения |
| --- | --- | --- |
| Игровая проверка и ввод | Штатно загрузить тестовое сохранение через меню, получить видимую управляемую сцену, движение и реальные активные сетевые снимки | Пока не подтверждены автономное движение и текущая полная игровая приёмка |
| Удалённый персонаж | Проверить создание обычного Human, модель, размещение и единичное корректное удаление при выходе/смене миссии | Пока только исследование; не вызывать непроверенные функции и не копировать bulk SDK patches |
| Идентификатор сюжетного мира | Проследить и затем сопоставить script variables missionNumber/missionPart с главой, checkpoint и провалом; см. SAVE_RESTORE.md | Save candidate пишется до результата операции; script progress ещё не проверен в игре. World ID не установлен |

Перед одновременным изменением одних файлов указать здесь взятое направление,
ветку и фактический статус. Текущий основной участок — статический разбор
сюжетного восстановления при отложенных тестах; соавтор может независимо
продолжать исследование жизненного цикла удалённого
Human. После устранения ограничения ввода основной агент завершил
read-only аудит сюжетного контекста в `codex/story-context-audit`: изменения
scripts/inspect_runtime.py, scripts/story_audit.py и tests/test_story_audit.py.
Согласовывать пересекающиеся изменения через этот файл и Git-историю.

## Последние указания пользователя для игровых тестов

- Управление и тесты делегированы агенту; не возвращать обычные действия в меню
  пользователю по умолчанию.
- Изначально требовалось окно на втором экране. Затем пользователь явно разрешил
  полный экран для проверки несовпадения игрового и системного курсоров.
- Для текущей проверки сохранение нужно загрузить **стрелками и Enter через
  штатное меню**. Внутренний opt-in Continue не заменяет это испытание.
- Менять видеонастройки только в изолированной копии профиля. Не закрывать
  существующую пользовательскую игру ради своего запуска.
- Подтверждать действия результатом на экране и журналом. Перемещение системного
  курсора не доказывает положение игрового курсора; вызов клавиши не доказывает
  переключение пункта меню.

## Важные границы

- Адреса относятся только к EXE с SHA256
  `16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f`.
- Не копировать цепочку Deactivate/Release/destructor/Free из старого SDK:
  Release может уже удалять объект. Требуется проверенный контракт владения.
- Не отключать сюжетные системы, сохранения или ambient NPC ради простого демо.
- Не объявлять fixture/loopback вторым игровым клиентом или Radmin-прохождением.
- Не выпускать Release до фактического выполнения критериев этапа.

## 2026-11-18 — authorized native menu input

Historical stage notes follow. Current UI workflow and save installation are in
the final section; old open-session/pending statements describe their stage only.

User explicitly authorized a separate native scan-code helper for arrows and Enter in our diagnostic Mafia II. coop_input validates full EXE SHA256, explicit PID, process creation time, live process and foreground owner. It holds one key for 100 ms by default (optional 50..2000 ms), polls foreground every 5 ms and always releases it. SendInput is system input: foreground checking is not atomic with focus changes; stop and reobserve after any focus/error. No parallel senders, arbitrary text, hooks or OS changes.

Actual game verification: The Story opened; Down selected Load Chapter, Up returned to Continue Story; Enter on Continue Story loaded the isolated save to a visible snowy street with Vito. Internal Continue was not enabled. The observer produced active player samples. A passive ENet loopback receiver received 190 active samples in 10 seconds, all axis ranges zero. Autonomous arrow-driven movement is now verified below; a remote avatar, two game clients and Radmin gameplay remain unverified. The game remains open; native exit and final original-profile comparison are pending.

Usage: coop_input inspect PID, then coop_input key PID CREATION up|down|left|right|enter. Use only our launcher's PID and inspect's creation value. Pinned clang warnings-as-errors build passed; wrong creation, invalid key and zero PID refused input.

User requested faster entry. Next runs should omit the completed diagnostic Down/Up detour and rebuilds when code is unchanged. Use lifecycle logs to wait for loading, screenshots at Continue selection and ready scene, and never retry Enter when its outcome is unknown. A fresh end-to-end timing measurement remains pending.
## 2026-11-18 — autonomous movement and concrete Human lifetime

The primary agent remains on codex/story-context-audit. Native Up held for one second moved Vito in the real loaded story scene. A passive loopback receiver recorded 571 active samples over 30 seconds, axis ranges 0.25519 / 4.07849 / 0.00497. This is autonomous game movement carried over the existing network path, not a second game client. sky Escape did not open pause; do not claim pause/unpause acceptance from this session. The game is still open; final original-profile/exit checks remain pending.

coop_input now accepts optional hold_ms 50..2000, default 100. During hold it polls process/focus every 5 ms and releases early on loss; this reduces the exposure window but does not make system input atomic. Invalid durations 0, 49, 2001, negative and overflowing values were rejected. Native helper compiled with warnings-as-errors.

Concrete Human ownership audit now verifies the actual Human slot-zero destructor 0x999160 -> body 0x990770 -> conditional deallocation 0x4019f0. Release's immediate path calls this slot with argument 1. The alternate path has now been traced to a CGame flag and entity sweep (see latest section). See docs/REMOTE_AVATAR.md and scripts/audit_avatar.py. Never append destructor/Free after Release. Next work: validate model clone/setup ownership and sweep ordering before real avatar calls. Read-only runtime inspection after normal Continue found 48 factory entries and valid map resource roots; the save/load candidate value was 0 and did not match the catalogue, so it remains unusable as a world ID.
## 2026-11-18 — Release sweep and model status traced

Read-only inspection of our still-live story game resolved global 0x1abe8dc to vtable 0x190af18, slots +0x2c=0x5b5b50 and +0x4c=0x5b5b90. Correction to earlier interpretation: +0x4c does not enqueue/store the passed pointer. It only sets CGame flag +4 |= 0x10. Sweep 0x5c2530 consumes that flag, enumerates entities through global 0x1abfe20, collects entities marked +0x20 & 0x400 and invokes deleting destructors. CGame registers this sweep for events 3 and 4 with priority 10000. Actual timing relative to our callbacks and mission teardown remains unverified.

Human SetModel 0x1164d00 is a raw +0x60 exchange returning the old pointer, with no reference increment or prior release. CloneHierarchy 0x14ec8f0 returns signed status: null source gives 0xfffffc1e, otherwise it forwards cloning status. The upstream void declaration must not hide clone failure in our adapter. The pinned exact-byte audit now verifies these paths and always leaves safe_spawn_or_removal_verified=false.

Added read-only release_context_candidate resolution to inspect_runtime.py; raw targets remain in private JSON while console reports only presence/executable slots. Exact-byte audit passed on the installed pinned EXE and refused an unknown image. Factory/story audit regressions and inspector syntax passed. No creation/removal/model call, game-memory write or new game DLL was introduced. Next work is clone ownership/failure cleanup, Setup/Activate validation and runtime sweep ordering; actual avatar creation remains pending.
## 2026-11-18 — real opt-in model clone/release verified

Implemented src/game/model_test.c and -TestModelClone. Disabled by default; enabled only by an explicit isolated-profile launch. The parent observer's whole-EXE gate and model entry signatures apply. It waits for init/load completion and an unpaused tick, checks profile redirection and the concrete source model class, allocates one model, clones the local player's appearance and releases exactly its own single reference. No entity is spawned or player's model replaced. Unexpected allocation contracts remain incomplete rather than triggering speculative cleanup.

Read-only audit verified the stdcall model factory 0x14ec940 (one allocator argument, callee pops 4), base constructor's initial reference of 1 and release-to-zero deallocation. In a real normal-menu Continue run, the game-thread log reported allocated=1, clone_status=0, release_remaining=0, source_reference_intact=1 and completed=1. Subsequent Up movement was visible; a passive receiver got 57 active samples over three seconds with axis ranges 0.29520 / 1.07001 / 0.00174. This validates one success-path resource lifecycle, not error cleanup, avatar placement, two clients or Radmin acceptance.

The preceding movement session closed normally with child_exit=0 and zero original-profile changes. Its actual Alt+F4 dialog generated pause; a passive receiver got six inactive snapshots and zero active samples over three seconds. Enter resumed the event stream then exited normally. The model-test session also closed normally with child_exit=0 and zero original-profile changes. No Mafia II test remains intentionally running.

Pinned full build with warnings-as-errors passed; production-adapter fixture and all nine loader/profile checks passed; complete wire/session/network-worker regression suite passed. The coauthor's history remains preserved. Next work is a separately gated Human creation test with model ownership transfer, Setup/Activate, positioning and single engine removal; do not claim an avatar until observed in game. Failure cleanup and mission/reload coverage remain required.
## 2026-11-18 — visible local Human and registry-confirmed removal

Implemented the explicitly gated -TestHuman / src/game/human_test.c path, disabled by default and mutually exclusive with the model-only launch switch. It creates one ordinary Human with a separately owned clone, transfers the one model reference using the audited 0x800 ownership flag, runs Setup/SetPosition/Activate and requests one Release after 60 seconds or an earlier unload/done/shutdown. The handle is cleared before Release; no subsequent entity read or explicit destructor/Free follows. This is a local development test, not a remote network player.

Three real normal-menu Continue launches were performed. The first two reached Setup/active and returned from Release, but did not establish a visible actor. Position evidence showed an early temporary checkpoint/model transform; clearing bit 0x40 alone did not establish visibility. The final code waits three seconds after loaded ticks and uses the audited physics position. That run visibly produced a Human beside Vito, with matching model/physics coordinates at creation and at five seconds; Setup retained the transferred model. The actor then moved under game simulation, so AI ownership/control remains an open requirement. The independent role of bit 0x40 has not been proved.

Added bounded read-only GUID lookup (scripts/entity_audit.py; inspect_runtime.py --entity-guid), traced from the actual entity manager slot +0x1c=0x5a0c70 through 0x59b130/0x58ebe0. After Release, the local player's GUID was present and the Human's GUID absent. Collision-chain, absence, mismatch, cycle, bounds, overflow-vector and unreadable-memory checks passed. Raw pointers/IDs remain in private JSON; normal console output exposes lookup status only.

Pinned exact-byte audit passed for Human factory, Setup, SetPosition slot +0x7c, ownership destructor and Activate. Full builds passed with warnings-as-errors; the native telemetry fixture and all nine loader/profile checks passed. A passive peer received 380 active local-player snapshots over 20 seconds during this session; this does not prove remote control. All three game sessions exited normally with native child_exit=0 and original_profile_changed_files=0. No test game remains running.

Next primary work: promote the local lifecycle into a controlled adapter with registry-validated handles, establish AI ownership and repeat creation/removal across mission reloads, then apply real remote snapshots and test with a second game client. See docs/HUMAN_TEST.md. No two-PC Radmin mission acceptance or full campaign completion is claimed.

## 2026-11-18 — быстрый интерфейс и обязательный контрольный сейв

Перед игровым тестом прочитать [GAME_UI.md](GAME_UI.md). Пользователь прямо
потребовал повторять Enter со старта до загрузки, а для выхода — **Enter сразу
после Alt+F4**, без промежуточного снимка. Основные команды теперь
scripts/enter-story.ps1 и scripts/exit-game.ps1; последняя вызывает native
coop_input quit, где Alt+F4 и Enter идут в одном процессе. Сохраняются SHA256,
PID/creation/foreground проверки; вход прекращает ввод при load_started, выход
прекращает при завершении процесса/потере фокуса. Не возвращаться к покадровым
ожиданиям меню без причины. Непредвиденный результат сначала наблюдать.

**Соавтору: скачать и установить пользовательский контрольный сейв** по
[TEST_SAVE.md](TEST_SAVE.md), затем использовать выданный TestProfileFrom.
Пользователь явно разрешил публикацию именно этого комплекта:
testdata/story-save.zip + manifest. Это исключение из прежнего запрета на сейвы;
другие профили/логи/бэкапы не публиковать, доступы репозитория не менять.
Установщик создаёт новый изолированный профиль без перезаписи личного прогресса.
Комплект включает необходимые метаданные профиля и видеоконфигурацию.

Проверено в реальной игре: серия Enter дошла до загрузки за 1,404–3,818 с,
первые player_sample появились через 3,100–5,355 с от начала серии (не от запуска
EXE). Сцены с нужным сейвом визуально подтверждены. Нативный немедленный выход
из сюжета занял 2,765 и 3,141 с, native exit 0. В последнем тесте сейв сначала
установлен из подготовленного архива, затем реально загружен; оригинальный
профиль не изменился. Неверный creation и чужой PID отказали без ввода, повтор
enter-story в загруженной сессии отказал без ввода. В native quit исправлена
гонка: исчезновение окна может опередить сигнал process handle, после него до
секунды ждём завершения без новых клавиш. Сборка helper warnings-as-errors прошла.

Новая цель соавтора по UI — пользоваться этими скриптами, не тратить время на
повторную диагностику уже проверенных клавиш. Следующая основная разработка
остаётся прежней: registry-validated Human handles, владение AI/управлением,
реальные remote snapshots, reload lifecycle и затем два игровых клиента.
Удалённый управляемый аватар, две машины/Radmin и прохождение миссии не проверены.

## 2026-11-18 — registry guard built; tests on user hold

The user explicitly asked to defer tests while playing Cyberpunk. Do not launch
Mafia II, send UI/game input or start more suites until the user authorizes tests
again. No game was launched in this stage. Code/docs/Git work can continue.

Added src/game/entity_registry.c/h, a bounded read-only native implementation of
the previously audited GUID lookup. Human validation now resolves the full GUID
from the actual manager, requires the same address, then checks the concrete
vtable before touching the saved pointer. Creation requires registry presence.
Release still clears ownership first; subsequent callbacks poll only registry
state, logging confirmed absence or a ten-second incomplete timeout. Invalid
memory, cycles and generation mismatch are never treated as confirmed absence.
An unexpected allocation contract releases the still-owned model clone but does
not speculate about unknown entity cleanup. This does not implement AI control,
remote snapshots or repeated mission creation.

Pinned full build passed. Production registry fixture passed hash/collision,
absence, generation reuse, missing-memory, cycle, fixed-index, overflow ordering,
misalignment and range cases. Production telemetry fixture passed. Network suite
finished all existing loopback checks. The loader/profile suite was interrupted
on the user's request after load/export/PID/native-exit/log-refusal/missing-DLL
checks; do not call it a complete pass. Registry-guarded Human runtime checks
remain pending; earlier visible-Human results apply to the prior version only.

Next after explicit test resumption: finish required loader checks, run the new
-TestHuman build, establish creation_registry_confirmed and independent removal
confirmation on the game thread. Then continue AI ownership/real remote-state
application and mission reload coverage. Keep the full two-PC Radmin campaign
goal unchanged; no two-game-client mission acceptance is claimed.

## 2026-11-18 — movement command ABI and incompatible upstream class

Tests remain on the user's Cyberpunk hold. This stage only read source/the pinned
EXE file and added static-analysis code/documentation. No game/DLL/fixture was
launched and no UI input was sent. Read docs/HUMAN_CONTROL.md before movement work.

Static evidence found a concrete mismatch in the upstream pedestrian example:
its 0x58 MoveDir allocation is paired with vtable 0x19661bc, whose destructor
0x953b80 touches +0x78; the game's matching allocation path uses 0x98 bytes.
Do not copy that class/size or its manual delete. The real pinned MoveDir class
is vtable 0x18f14b0, size 0x58, deleting destructor 0x42d3e0, independently visible
in local-player initialization and command creation.

Candidate 0x95b0f0 creates/enqueues simple commands (0 Stand / 1 MoveDir) and
returns an additional owned reference through an out smart-pointer argument.
AddCommand 0x94d400 consumes its by-value argument reference; insertion retains
the queue reference, and final argument destruction decrements the reference.
The normal creator path statically balances one queue and one output reference.
Allocation-failure recovery, runtime count behavior and AI ownership remain
unverified. Do not call the new candidate from observer yet.

Human+0x18c is the free-list head, not a current-command selector. Eight pointer/
link slots start at +0x138/+0x13c with stride 8, and five queue heads at +0x178.
Do not set free_head=1 or write an arbitrary command slot as the upstream does.
Future enqueue must validate free-list/queue bounds, cycles, disjoint membership
and available capacity on a registry-validated Human game-thread callback.

Added scripts/audit_human_commands.py. A read-only analysis of the installed
full-hash-matching EXE confirmed its bounded exact-byte evidence; its output
always sets runtime_control_verified/ai_ownership_verified/allocation failure
recovery false. This is static evidence, not an executed movement or test suite.
Next static work: trace AI/script arbitration and interruption, then prepare the
controlled command adapter. In-game verification remains deferred until explicit
test resumption; the two-PC Radmin campaign acceptance is still outstanding.

## 2026-11-18 — bounded native command-queue observation (tests still held)

Added src/game/command_queue.c/h. This read-only production helper validates
all eight slot links, five queue heads and free head, requires a disjoint full
partition of the slots, catches cycles/cross-list aliasing/orphans, and checks
free null references versus readable occupied headers with positive signed
refcounts and engine flag 0x400. It rereads the raw layout to detect changes and
leaves the output zero on any failure. Aligned nonzero vtables are only shape
checks, not verified command classes. Valid/full is distinct from enqueue capacity.

The opt-in Human test now records queue status and counts after activation and
at five seconds, only after a fresh registry/owned-address/class check. No new
command API, allocation, queue mutation or AI override is called. This is
observation for the future controlled adapter, not network avatar control.

Pinned full build completed with warnings-as-errors in build/command-queue.
Fixture tests/test_command_queue.c was authored and compiled only; do not report
it as passed. No test suite, game/DLL/fixture executable or UI input was run in
this stage. The user's Cyberpunk hold remains active. Actual registry-guarded
Human and queue-layout behavior, AI arbitration, movement and cleanup are still
pending real-game acceptance.

After explicit test resumption, rebuild before running the updated test-probe
suite (it now expects test_command_queue.exe), finish required loader/profile
checks, and inspect real -TestHuman queue/registry results. Reject inconsistent
layouts rather than repairing raw lists. Continue static AI/script arbitration
work without starting tests until authorized. Full two-PC Radmin mission/failure/
save acceptance remains unachieved.

## 2026-11-18 — dispatch/lifetime and retained movement reference

Tests remain held for Cyberpunk. This stage used only static EXE reads and
compilation; no game, fixture executable, test suite or UI input was run.

Pinned static evidence now traces Human vtable+0xc8 -> 0x9818a0 -> dispatcher
0x94d9a0. The dispatcher performs descriptor-based begin/update passes, pops
completed heads, releases queue references and recycles slots. A surviving queue-0
head is separately retained at Human+0x1a0. Getter 0x94d540 returns queue head,
not that retained reference. ClearMove 0x94d8d0 drains queue 0 and calls physics
slot +0x14 but does not clear +0x1a0; the general clear has an argument-dependent
retained-reference reset. Do not equate empty queue with destroyed command,
physical stop or AI ownership. Never manually zero/release the borrowed field.
The dispatch skip bit 0x200000 also bypasses neighboring physics work and is not
an audited AI-only disable switch. AI NewCommand(void*) dereferences its second
payload word as a counter address, unlike the raw MoveDir numeric refcount;
these contracts must not be mixed. Exact AI payload ownership is still unknown.

CoopReadCommandQueue now observes the separate retained header and membership,
allows a live retained-but-dequeued command without flag 0x400, and rereads the
retained pointer to detect changes. It does not acquire references or authorize
late pointer use. Opt-in Human logs add retained presence/membership and the
observed dispatch skip flag. No queue mutation or new engine call was introduced.

Full pinned build passed with warnings-as-errors in build/command-lifetime.
New fixture cases for retained queued/dequeued refs, invalid counts and changed
retained pointers were compiled only, not executed. Read-only command audit
confirmed bounded exact-byte sites and still reports runtime/AI control false.
After test resumption, run all required deferred fixtures/loader checks before
real Human observations. Next static work is the producer/ownership/interrupt
contract for AI/script tasks; disconnect stop and unload need separate runtime
proof. No remote-avatar/two-PC Radmin mission acceptance is claimed.

## 2026-11-18 — receiver-side state expiry (compile only)

Tests remain on the explicit Cyberpunk hold. No game, UI input, sockets/test
executables or test suites were started in this stage. Full pinned compilation
finished successfully in build/receiver-expiry; the initial fixture include-order
conflict was fixed by removing the unnecessary Windows dependency from the
mailbox header and including Windows explicitly in its implementation.

Found and fixed a data-validity gap: outgoing producer state expired at two
seconds, but accepted incoming active state could survive until the ten-second
connection timeout. CoopSession now timestamps only accepted new STATE packets;
duplicates/stale sequence/old epoch do not refresh it. At two seconds it clears
remote activity/positions and logs remote_expired without forcing disconnect.
New accepted state may restore activity with the existing sequence checks.

The remote mailbox now includes accepted sequence, session ID, receiver-local
connection generation and monotonic timestamps. CoopNetworkReadRemote applies
a pure validity filter on every read: a stale worker/stop/no worker clears the
whole output and returns false; stale/missing/inactive/invalid state within a
live handshake clears active and coordinates. This covers frozen workers too.
Never retain raw mailbox output across later frames without validity checks.
Wire encoding/protocol did not change. These timestamps/counters are not story
identity, source capture time or a shared world generation. Physical stop in a
remote Human is not implemented by this data-only expiry.

Prepared/compiled, NOT executed: pure receiver clock/expiry/inactive/recovery/
rollover cases; two-process mode where a peer services ENet but ceases STATE;
and output-zero assertion after network Stop. The updated test-network suite
expects the rebuilt test_remote_snapshot.exe. Older green transport results do
not verify this version. After user authorizes tests, run the complete required
suites and real game acceptance. AI ownership/controlled movement, authoritative
world identity, mission transitions and two-PC Radmin mission/failure/save proof
remain outstanding.

## 2026-11-18 — story identity static exclusions

Current work remains on codex/story-context-audit; tests are held for Cyberpunk.
Added read-only scripts/audit_story_identity.py, executed only on the pinned EXE
file. Exact branches prove PLAYING_CHAPTER is mode constant zero, not a chapter
number (the same enum includes menu/pause/playing modes). Do not use this enum
as world identity. Save/load candidate interface+0x68 equals main+0x6c; the
neighboring operation-clear writes main+0x68 and proves no candidate reset.
See STORY_IDENTITY.md for exact sites and limitations. Setter-shaped 0xb2c220
still lacks a verified caller/argument contract. No new game call was added.

Next identity work must trace the actual loaded mission/checkpoint producer,
then correlate it with normal Continue, checkpoint, failure/reload, chapter
change and menu only after the user resumes tests. Matching static bytes or a
save catalogue entry is insufficient. Current candidate meaning/lifetime and
world identity remain unverified; the audit explicitly reports them false.
No game/test executable/suite or UI input was run in this stage.

## 2026-11-18 — asynchronous load request observation (not loaded identity)

Static follow-up traced the actual Continue load slot: derived interface vtable
0x1974668 +0x30 -> 0xb2d020, creating operation vtable 0x197343c with requested
save ID at +8. The nearby main+0x68 field is load mode on this path, written by
0xb2c740; it is not current chapter. Exact-byte audit now covers this chain.
story_audit adds bounded/repeated external reads of this known operation;
inspect_runtime exposes its ID/mode only privately and status publicly.
loaded_world_verified remains false in every case. A stable request or absent
operation must never be promoted to confirmed loaded mission/checkpoint.

Synthetic reader cases were authored but not run. Only static EXE auditing and
source compilation were performed, with no game/live-memory inspection or
test/suite/input. The Cyberpunk hold remains active. After tests resume, include
the expanded test_story_audit.py in deferred checks before live correlation.
Next static identity work: trace the load operation's completion/restore
consumer and actual mission/checkpoint producer; do not use request data for
remote-avatar authorization or world handshake yet.

## 2026-11-18 — save candidate is written before SAVE result

Static work found an actual candidate writer independent of setter 0xb2c220:
0xb407f0, operation vtable 0x1973444, writes its nonzero input+8 to 0x1cc39c4
at 0xb40835 before checking the subsequent SAVE data result. A matching candidate
therefore cannot confirm a loaded mission/checkpoint. Added this rule to AGENTS
and a public diagnostic qualifier candidate_may_precede_completion=true; IDs
remain private. Exact-byte audit now checks the writer/result branch and a
continuation chain through 0xb3f770 -> vtable 0x19740d8 -> 0xb2ce40 that can
reinstall operation 0x1973444 with its saved input and reset local state.

Only pinned EXE file reads and source compilation were performed; no game,
live-memory inspection, test fixture/suite, input or networking. The test hold
remains active. Next: trace the SAVE data consumer through actual restore and
loaded mission/checkpoint publication. Do not infer success from candidate,
operation AL, local state counters or operation absence. Existing deferred
reader/network/Human checks still need execution after authorization.

## 2026-11-18 — CGame's Game Restore notification is an empty handler

Static audit now covers event 19 registration at 0x5c9e8b, priority 500,
CGame singleton and callback 0x5977a0. That thunk forwards vtable+0x30;
installed CGame table 0x190af18 maps it to empty ret-4 handler 0x58a740.
Do not invoke it to recover a mission ID or infer a payload layout from its
name. This result is specific to CGame: other module handlers and the event
producer/context remain unaudited. Observer behavior and game calls unchanged.

Read-only exact-byte file audit matched the pinned EXE; source compilation
only otherwise. No game/test/suite/live-memory/input/network execution; hold
remains active. Continue at the actual SAVE data consumer behind interface
0x1ac0c48 and restoration callbacks. A world ID is still not established,
and the two-PC Radmin mission/failure/save acceptance remains outstanding.

## 2026-11-18 — SAVE read-layer dispatcher identified

Static work resolved SAVE service global 0x1ac0c48 -> constructor 0x11cafd0 ->
vtable 0x190c70c. Read slot+0x10 -> 0x11c59a0 validates version 24/25 and ID,
then looks up stream layers and invokes 0x11c4600. The latter invokes each
registered callback object's vtable+4. The new SAVE_RESTORE.md maps layer IDs
0..10, POSTLOAD=8 and LAST=11 end marker, and records exact next research sites.
Do not interpret these indices, a header match or callback AL as current world
identity. Concrete story callbacks, restored fields and their lifetime are
still unverified. Static audit reports save_layer_callbacks_verified=false.

Exact-byte file audit matched; source compilation only otherwise. No game,
live-memory read, engine calls, test/suite/input/network execution. Hold remains
active. Next work: identify registered story-data callbacks in those layers
and trace their read methods to mission/checkpoint storage plus overall load
completion. Existing deferred checks still need execution after user resumes
tests; no two-PC Radmin mission/failure/progress acceptance is claimed.

## 2026-11-18 — script progress candidate from Application restore

Traced concrete Application registration: subobject+0x94 vtable 0x18f4f54,
read slot+4 -> 0x507f60 -> 0x507b30, including INIT and POSTLOAD layers.
INIT restores missionNumber/missionPart through global 0x1abfe24 and setter
0x5981d0; writer 0x473910 reads the same names via 0x598040. See SAVE_RESTORE.md
for exact lookup layout and restrictions. These are stronger story candidates
than the save request ID, but current chapter/checkpoint mapping and freshness
are not proven. Never turn them into world authorization on name evidence alone.

Added bounded external script_progress_audit reader and private report values;
public console includes only status and unverified flags. It caps count at 100,
name reads within a conservative 4096-byte pool budget and finite integral values
0..65535, matches native newest-name priority, and rereads observable state.
No game calls/writes, observer changes or network identity encoding were added.

Pinned static audit matched; source compilation only otherwise. Synthetic cases
for good/missing/invalid/duplicate/changed data were authored but NOT executed.
No live game/memory/input/network or suite/fixture execution; hold still active.
Next: audit additional story callbacks and lifecycle/reset behavior; after user
resumes tests, run deferred reader checks and correlate this pair through real
Continue/checkpoint/failure/reload/chapter/menu. Two-PC Radmin acceptance remains
outstanding.

## 2026-11-18 — native script progress logs (compile only)

Added src/game/script_progress.c/.h, a pure bounded reader with cleared failure
output, 100-slot cap, finite type-2 integer pair, native reverse lookup priority
and singleton/count/record/name rereads. Telemetry invokes it only under the
observer's pinned-image/game-thread context, at lifecycle/save/load boundaries
and at most 2 Hz on active/paused/menu ticks. Private script_progress logs carry
event/local epoch/init/load/pause/status plus the pair only when observed;
world_verified=0 and checkpoint_verified=0 always. Do not use these logs or
values as world handshake authority; menu/load values may be stale.

Full pinned warnings-as-errors build succeeded in build/script-progress. New
C fixture compiled only, including full 100-slot and changed-read cases;
test-probe wiring added for future runs. Telemetry fixture uses a zero script
slot, never a real game address. Rechecked pinned static audit. No game,
fixture/suite/DLL execution, live memory, network or input; Cyberpunk hold remains.
No wire/position publication behavior changed. After test authorization, run
deferred C/Python/loader/network checks before ordinary Continue/checkpoint/
failure/reload/chapter/menu correlation. The pair's lifecycle and checkpoint
coverage, remote Human control and two-PC Radmin mission acceptance are pending.

## 2026-11-19 — chapter script checkpoint separation

Added bounded static Lua 5.1 chunk reader and SCRIPT_CHECKPOINTS.md. In inspected
M03 bytecode, missionPart selects six parts, while the saves table describes
11 story events and progress branches call SaveGame(1). Treat part, story event
and save slot separately; uniqueness of missionNumber/missionPart as checkpoint
is unproven. Static references do not establish runtime reachability or a
campaign-wide mapping. Original archives/chunks/extractor remain ignored.

Read six original chunks as data; final key reports retain executed=false and
reachability_verified=false. Python source compilation completed. No game, Lua
VM, fixture/suite, live memory, input or network execution; Cyberpunk test hold
continues. Next static work: native SaveGame binding and save-event story ID
producer. After explicit test resumption, correlate real checkpoint/failure/
reload with script pair and host transition generation. Two-PC mission
acceptance and remote Human control remain outstanding.

## 2026-11-19 — Lua save request ticket is separate from save argument

Static pinned EXE trace maps SaveGame -> 0xad6620 -> interface slots +0x34 /
+0x38 -> 0xb6e130 / 0xb4efc0. The request creates a counter ticket independently
of the numeric Lua argument and inserts a 12-byte ticket/argument/reference
record. The second method resolves an object by ticket. The Lua bridge's final
1 is its result count, not disk-save success. Queue insertion can precede a
zero-return branch. SAVE_RESTORE.md documents addresses and limits; the public
static audit now pins the relevant bytes and keeps durable completion false.

Read-only EXE audit matched. No tests, game, live process reads, input or sockets
were run; Cyberpunk hold remains. Next: queued-save consumer at main vtable+0x18
and returned object's completion/failure protocol, then actual file commit.
Do not use tickets as shared world/checkpoint IDs or saved-progress proof.

## 2026-11-19 — queued save notification and next-request dispatch

Mapped installed main update 0xb6a6d0 and state-9 branch 0xb6a8bd. After
operation processing, that branch notifies the first record's managed object,
calls a listener, erases the record and forwards the next record's numeric
argument to main slot+0x18 -> 0xb2d070 -> operation 0x1973444. Notification
0x11e7680 clears object+8 bit 0 and traverses waiters without an explicit
success/error argument. Do not interpret this bit, queue removal or the
operation's UI timing return as durable saved host progress.

Pinned read-only exact-byte audit matched; no game/test/fixture/live memory/
input/network execution. Cyberpunk hold continues. SAVE_RESTORE.md records
main-versus-interface offsets and remaining limits. Next: backend global
0x1ac0c50 slot+0x10 reached at 0xb40932, commit/error propagation, plus listener
and waiter semantics. No runtime or two-PC acceptance is claimed.

## 2026-11-19 — backend write result boundary

Resolved global 0x1ac0c50 factory/table -> writer 0x11ca700. It writes a .dat
stream, checks three returned byte counts, returns -2 on setup/open/preflight
failure, -1 on count mismatch and 0 on the normal path after close/release and
catalogue update. The save operation branches on nonzero at 0xb40948. This
is a useful local result boundary; concrete close/flush and full error delivery
remain unaudited, so durable host progress and shared checkpoint remain false.

Static exact-byte audit matched the pinned EXE. An initial evidence-span start
was corrected to the instruction boundary before the successful final audit.
Source compilation only otherwise; no game, tests/fixtures, live memory, input
or network execution. Cyberpunk hold remains active. Next: concrete filesystem
behind 0x695b70 and close slot+0xb4, fallback operation and final listener result.
Keep raw assets local. Runtime/two-PC mission/failure/save acceptance is pending.

## 2026-11-21 — user-requested coop-anything review

Read upstream docs and selected ownership/flight C++ sources through the web.
See COOP_ANYTHING_REVIEW.md for source links and evidence limits. Useful leads:
host-owned story effects, actor authority epochs, cross-machine traces, UDP
impairment and later hot reload. No tools/dependencies installed or imported;
no upstream tests, MCP, game, live memory, input or sockets were run. The clone
was unavailable (approval timeout, sandbox DNS failure), so no upstream SHA is
pinned; obtain/review exact files before reuse.

Important new related lead: JustAddMP/MafiaDE and its shared core. It targets
Mafia: Definitive Edition x64, not our Mafia II Classic x86. Its authors report
limited two-copy/one-PC checks, not two-PC acceptance. Study story/failure/save
policies; don't copy bindings or assume the umbrella MIT license covers it.
For our first story slice keep NPC authority on the host; map slot 0 upstream
to our 1/2 IDs only through an explicit adapter if later adopting ownership.
Prioritize remote-player control and shared-world transitions, then mission
primitive capture/apply and correlated traces. Keep all testing deferred under
the user's continuing hold; none of this research establishes campaign co-op.

## 2026-11-21 — implemented shared-world network agreement (compile only)

Added production world_sync.c/.h and integrated OFFER/ACK/COMMIT into session,
wire and worker mailboxes. Protocol is now 2, module 0.0.4; old builds cannot
connect. STATE carries host world generation. Nonzero-generation states require
matching agreement and acknowledged sender epoch. Reliable controls validate
role/session/channel, old generations cannot restore authority, local-load races
ignore obsolete COMMIT, generation exhaustion closes the gate. World mailbox
revision preserves withdrawal across worker polls; current local activity and
local/remote/worker freshness are rechecked by CoopNetworkReadRemoteWorld.

IMPORTANT: CoopNetworkReadRemote remains telemetry-only. Future actor consumers
must use CoopNetworkReadRemoteWorld. No verified Mafia loaded-world producer
exists yet and no production code publishes a nonzero world key. Do not hash
missionNumber/missionPart or save request IDs to bypass this missing producer.
The gate therefore remains closed in the actual observer. No avatar movement,
AI suppression, guest loading, story effects or host-save completion is claimed.

Full pinned x86 warnings-as-errors build completed in build/world-agreement.
Authored/compiled pure agreement, wire, snapshot and two-process synthetic world
mismatch/recovery fixtures; NONE executed. Build script compiles only. No game,
fixture/suite, live memory, network session or input ran; user hold continues.
Next: verified game-world identity/load producer, guest transition and actual
Human movement/stop/AI control behind this gate. Read WORLD_AGREEMENT.md and
HUMAN_CONTROL.md before integrating; two-PC mission/failure/save remains pending.

## 2026-11-21 — remote actor controller, engine backend still pending

Added remote_actor.c/.h, compiled into the observer without attaching it to game
callbacks. It consumes only fresh agreed-world snapshots, owns one backend
handle, retires it on session/connection/world/epoch/player change or stale data,
stops before removal, begins removal once and waits for registry-confirmed
absence before replacement. Bounded XY velocity requests, arrival hysteresis,
far/vertical stop and creation retry interval are implemented. There is NO
native backend, movement call, AI suppression or running network avatar yet.

The backend contract requires pinned image/game thread/registry guards and
proven AI exclusion; handle/reference ownership remains in that backend.
Read HUMAN_CONTROL.md's new section before wiring it. No direct queue/free-list
writes, raw command delete, unsafe CreateSimpleCommand call or AI payload reuse.
Static analysis additionally traced descriptor initialization 0xef5ad0 and
MoveDir start/tick field transfers. Extended exact-byte audit matched pinned EXE.

Pinned full x86 warnings-as-errors build completed in build/remote-actor.
Authored and compiled callback-only lifecycle/motion fixture; NOT executed.
No game/test/suite/live memory/input/network session ran. User test hold remains.
Next: native backend's safe allocation/reference handling, AI ownership and
confirmed stop/removal, plus verified loaded-world producer. Two-PC story
mission/failure/host-save acceptance remains outstanding.

## 2026-11-21 — native MoveDir owner candidate (not attached/executed)

Added move_command.c/.h with pinned x86 allocator/ref/init/enqueue/input/cancel/
release bindings. Guard is required for every action; EDIT needs verified world
and exclusive AI movement ownership, cleanup/release must remain possible after
network invalidation. No observer callback calls this module. It is not yet the
remote actor backend and no network avatar moves in the actual observer.

Candidate creation checks free capacity/empty movement queue/no retained ref,
null-checks allocation separately, owns one ref and passes an extra consumed
argument ref to AddCommand. It preserves queue/free-list ownership, high control
bits and caller-owned refs on INCOMPLETE. Cancel is a request, not proof of stop;
release drops only the caller ref. Never use cancellation as the actor backend's
confirmed stop without retained/physics/AI checks. Zero initialization of
reserved storage and duplicate pre-enqueue initialization need live acceptance.

Full pinned warnings-as-errors build passed in build/native-move. Extended
read-only EXE audit matched allocator dispatch/ref constructor/clear signatures.
Generated PE inspection confirmed ECX=Human and two stack words for AddCommand;
no native/game/test/fixture/live memory/input/network execution. User hold stays.
Next: validate allocation/ref/AI/stop behavior when tests resume, provide the
actual Human backend and verified loaded-world producer. Full story/two-PC
Radmin mission/failure/host-save acceptance remains outstanding.

## 2026-11-21 — AI controller lifetime traced; no disable API accepted

Pinned full-SHA static audit now checks Human+0xa8 population by base constructor
0x998cb0 through controller ctor 0x995f20, vtable 0x1967228, Human owner+8,
preparation 0x99f0a0, embedded+0x44 update 0x999b80 and unconditional virtual
teardown dereference at 0x9858b7. Earlier zero initialization is temporary:
do not null/replace/free +0xa8 to exclude AI. Vtable+0x14 -> 0x99d860 invokes
several subsystems; it is not an accepted pause/disable function.

See HUMAN_CONTROL.md. Next trace: registration/update eligibility and reversible
ownership while preserving physics/dispatch/teardown. MoveDir EDIT and agreed
world gates remain closed; no native backend is attached. Read-only byte audit
succeeded; no game/tests/fixtures/live memory/input/network ran. User hold still
applies. No two-PC mission/failure/save acceptance or AI suppression claimed.

## 2026-11-21 — MoveDir owner recursive-entry protection

Native candidate now holds a per-owner busy barrier across guards and native
calls for Create/Input/Cancel/Release. Same-owner recursive calls return REFUSED
without callbacks/state mutation; creation's pre-ref allocator interval and
release's post-transfer destructor interval cannot start another operation.
All normal returns unlock. Use on the verified game thread only; do not treat
this as thread safety or engine exception recovery, or reset a live owner.

Added production-linked tests/test_move_reentry.c with refusing recursive guards;
compiled in full pinned warnings-as-errors build/move-reentry, NOT executed.
No game/tests/live memory/input/network ran; user hold remains. AI message names
were found statically but do not yet prove a reversible AI ownership API.
Next: controller eligibility/ownership and confirmed stop, actual Human backend
and verified loaded-world producer. Neither runtime avatar nor two-PC story/
failure/restart/host-save acceptance is established.

## 2026-11-21 — AI lifecycle pairing and observation module

New human_ai.c/.h reader checks pinned Human/controller type, full GUID, both
Human back-pointers, bounds and repeated relevant fields. It does not retain
refs, mutate AI or establish ownership. Only -TestHuman logs it after Setup,
after Activate and before release. No new event has in-game acceptance yet.
agent presence and raw +0x170 mode flags are NOT AI suppression/stop evidence.

Extended full-SHA audit matched activation -> controller slot+0x10 (0x9960b0)
and deactivation -> slot+0x14 (0x99d860); whole-Human deactivation also disables
physics. SDK ScriptSetControlStyleStr resolves to stub 0x91aac0 for Human.
Neither is an AI-only ownership policy. Read HUMAN_CONTROL.md/HUMAN_TEST.md.
Full pinned warnings-as-errors compilation passed in build/human-ai; byte audit
passed, no game/tests/fixtures/live memory/input/network/native calls executed.
Hold continues. Next: actual per-actor AI ownership mechanism preserving physics
and lifecycle, then native movement/confirmed stop and loaded-world producer.
No two-PC mission/failure/restart/save or full campaign acceptance is claimed.

## 2026-11-21 — new scripted movement route, not enabled

Read SCRIPT_MOVE.md. Mafia2-Online's inspected network path creates Human and
moves via ScrMoveV; Player creation/keyboard filtering is separate. Pinned EXE
0x9910b0 constructs a proper AI command and submits its two-word handle to
NewCommand, returning an owned intrusive Sync ref. This offers a route through
the AI scheduler rather than direct MoveDir competing underneath it.

Added script_move.c/.h guarded/reentry-protected Start and caller-ref Release,
compiled into observer with NO callbacks/callers. HANDLE_CREATED proves only
Sync header, not accepted command/motion. INCOMPLETE can preserve a ref; never
reset it. Release drops our ref only, NOT cancellation or physical stop. Guard
must verify image/base/thread, and START needs current mod-owned registry Human
plus fresh agreed world. This does not open direct MoveDir AI-ownership gates.

Full pinned warnings-as-errors build/script-move and exact-byte audit passed;
emitted PE checked for thiscall/five arguments/ret-20 cleanup. No game/tests/
fixtures/native calls/live memory/input/network ran; user hold remains. Next:
trace native script-command cancellation/supersession and verify stop/ref balance
when tests resume, then choose/wire actual backend and loaded-world producer.
No two-PC mission/failure/restart/save or full campaign acceptance is claimed.

## 2026-11-21 — scripted command state reader; cancellation still pending

Added script_move_state.c/.h pure reader and CoopScriptMoveObserve. It follows
our owned Sync through typed userdata to AI move command, checking pointer/
class/count/link/state and repeated snapshots. Refusal clears output. Observe
needs pinned image/thread/owned Sync, not a live Human/world. No caller attached.
Raw state/Sync flags/link absence are NOT success, cancellation or stop proof.

Important new pinned fact: this AI command's separate refcounter is one FOUR-
byte allocation (0x9570a0), not the two-counter handle family. Sync flags are
byte+8; adjacent uninitialized bytes must not be interpreted as flags. Native
state setter 0xf5d210 notifies Sync then releases/clears command+4 Sync wrapper.
0xf95100 removes matching tasks/queued commands, but its concrete owning object
and physical cleanup remain unverified. Do not guess this or use raw +0x0d
writes; that byte is serialized. Next: concrete removal owner/caller/task cleanup.

Full pinned warnings-as-errors build/script-state and exact-byte audit passed.
Synthetic state-reader fixture compiled, NOT executed; no game/native calls/
tests/live memory/input/network ran. Hold remains. Actual backend, verified
loaded-world producer and two-PC story/failure/restart/save remain outstanding.

## 2026-11-21 — guarded native end request, no stop acceptance

Added CoopScriptMoveRequestEnd: END guard authorizes pinned image/thread/owned
Sync-command cleanup even after world withdrawal. Exact native signature and
typed ownership chain are checked. Only linked raw-state-0 commands request
state 3 via 0xf5d290; 1..3 are preserved as TERMINAL_OBSERVED. Owned Sync stays
retained. Busy covers guards/native callbacks. No callback calls this module.

END_REQUESTED/TERMINAL_OBSERVED do NOT mean stopped or removed. Native state-0
branch writes 3 without Sync Done/ref cleanup; engine processing/physical stop
must be verified separately. Never map either result directly to backend stop.
Alternate target-removal 0xf95100 remains unbound: its inspected slot+0x4c is a
secondary interface (dtor this adjustment -0x40), not Human/controller/brain.

See SCRIPT_MOVE.md. Full pinned warnings-as-errors build/script-end, full-SHA
audit and emitted-PE thiscall/argument review passed. No game/tests/fixtures/
native calls/live memory/input/network executed; user hold stays. Next: concrete
movement task cleanup/physical-stop condition and end/ref acceptance after hold,
then actual remote backend plus verified loaded-world producer. Two-PC mission/
failure/restart/host-save and full campaign acceptance remain outstanding.

## 2026-11-23 — current runtime acceptance and next work

User testing hold is lifted by the current request and explicit second-display authorization. The pinned full build, six Python scripts, eight C fixtures, nine loader/profile checks and complete network suite have run. A fixture-summary failure after expected peer disconnect was fixed without changing production networking: keep observed receive evidence independently of the currently zeroed mailbox. The stopped-output-zero check remains mandatory.

The current registry-guarded -TestHuman build ran in a normal-menu loaded, visually confirmed story scene on DISPLAY2. Creation identity and one Release/registry-absence cycle passed; AI snapshots were valid at all three phases and the command queue/retained reference reader produced valid observations. This does not authorize AI exclusion, native movement/end calls or remote motion. Screenshots did not independently identify the generated Human in the crowd. The original profile stayed unchanged and native child exit was 0. One epoch is not complete reload/lifecycle acceptance.

Keep movement and world gates closed. Next verify repeated actor lifetime/mission transitions and the scripted-command cancellation/physical-stop/reference contract, then a concrete backend and loaded-world producer. Normal Continue produced script progress observations, not a unique checkpoint identity. The first two 23 November passive windows were near-stationary; a subsequent bounded six-second peer run overlapped native Up input and received 104 active samples, ranges 1.33240 / 4.84363 / 0.00959. This proves local-player telemetry transfer, not a remote avatar. A second isolated game process repeated the guarded Human lifecycle with confirmed registry removal, normal exit and zero original-profile changes; same-process reload remains untested. Current AGENTS/HUMAN_TEST/SCRIPT_MOVE status now explicitly supersedes the historical hold. Full two-PC story/failure/save acceptance is still missing. Approximate full-campaign readiness: 10% (subjective).
