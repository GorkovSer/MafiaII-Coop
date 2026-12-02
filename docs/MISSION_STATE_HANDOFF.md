# Основа общих миссий — проверенная модель, без игровой интеграции

Дополнение 2026-12-02: полный32-goal/596-byte journal, overflow/resync и scope guards проверены через actual pinned LAN/bad_wifi relay O0/O2. См. [MISSION_RECOVERY_VALIDATION.md](MISSION_RECOVERY_VALIDATION.md). Это synthetic authority и реальные UDP, без engine apply/кампании.


## 2026-11-29 — первые выполненные проверки и ENet adapter

tests/test-mission-state.ps1: все10 fixtures прошли
при O0 и O2, pinned clang23.1.5, warnings-as-errors. SPSC stress20k: O0
received20000/overflow0, O2 received19992/overflow1; drops намеренные по политике
overflow, это не gameplay throughput. Последующий общий native fixture прогон
также прошёл (stress received19968/overflow4). Новый код теперь собран/проверен
синтетически. Разделы ниже описывают архитектуру, не новые разрешения тестов.

mission_enet.c/h — отдельный adapter для БУДУЩЕГО negotiated channel2(3rd channel).
Перед каждым send/receive reader должен подтвердить approved peer, M2MJv2,
physical checkpoint, свежий local ticket и отсутствие visual mode. Default reader
NULL закрывает путь. Полученные packets копируются в SPSC queue; ENet event
и received packet остаются во владении dispatcher. Outgoing ENet packet копирует
данные, reliable enqueue return0 корректно превращается в callback result1.
Live Session остаётся protocol3, two channels, packet limit64; adapter туда НЕ
подключён. Negotiation/physical proof reader не реализованы для игры.

tests/test-mission-enet.ps1 O0/O2 PASS: реальные ENet hosts на127.0.0.1/динамическом
порту, max payload596, 32 цели, revision43, принудительный inbound overflow1 и
полный resync. Проверены default/physical/visual/version/ticket/role/channel gates,
retained send при отзыве physical approval и возврат после его восстановления.
Авторизация в fixture синтетическая. Это реальный loopback UDP с model state,
не Mafia/два ПК/подтверждённая campaign integration. Профили/игра не запускались
этими fixtures. Новый adapter включён в будущие common build/network checks.

## Дополнение: network fault -> game-thread gate

mission_fence.c/h связывает optional send policy и игровой pump через atomic32
retired-ticket watermark. Один network publisher записывает только возрастающий
floor с release, game consumer читает acquire и никогда его не сбрасывает.
Точное reason можно логировать в network decision; для закрытия gate хватает
номера, поэтому нет несогласованной пары ticket/reason и нет CAS retry loop.
Одна fence относится к одному локальному пространству authorization tickets.

SendPolicyTickFenced публикует STALLED/CLOCK/HALTED, не читая mission state.
PumpTickFenced применяет retirement до и после обычного Tick. Новый fault во
время copy sink закрывает guest Ready до возврата; старый fault не закрывает
новый ticket. PumpRetire сохраняет host journal и идемпотентен, поэтому повторное
чтение той же fence не выдаёт бесконечно новые baseline IDs.

CoopMissionTicketsNext — game-owner allocator: следующий nonzero ticket выше
last и опубликованного floor, без wrap. Он НЕ подтверждает физический checkpoint
и НЕ заменяет canonical host connection_id. После исчерпания нужна новая
quiescent lifetime всех связанных gate/queue, а не локальный reset при живом peer.
Обычные Raw Tick APIs сами не читают fence; интегратор должен выбрать fenced
wrappers или явно применить retirement на owner thread. Live integration отсутствует.

Написан test_mission_fence: monotonic floor, allocator exhaustion, сохранность
host goals, guest closure, late fault/current recovery, повторное чтение без
nonce churn, fault во время copy callback и передача policy timeout. Это
последовательные source fixtures с имитацией точки пересечения, не новый
two-thread/game PASS. Fixture включён в пройденный O0/O2 suite выше.

## Дополнение: optional send pacing

mission_send_policy.c/h — опциональная обёртка над network-owner Sender.
Требует явный config(retry_ms>0, max_blocked_ms>retry_ms); default gameplay
значений нет. При BLOCKED следующая попытка откладывается без sleep/thread.
Превышение срока одного retained packet или rollback локальных uint64 часов
закрывает send gate. До нового verified ticket выше retired floor отправка
не возобновляется; clock floor при rollback не снижается.

Открытие scope/transport и overflow имеют приоритет над обычной retry паузой.
Overflow удаляет прежний pending packet, заканчивая его blocked timer: policy
не заменяет общий liveness/mission freshness gate. Caller обязан уведомить
game-thread authorization owner о STALLED/CLOCK; сеть не пишет mission state.
Config, clock и sink не приходят из peer payload. Политика пока нигде не включена.

Pump sink и reliable sender теперь принимают ТОЛЬКО result1 как enqueue success.
Ноль, отрицательные ошибки и другие коды сохраняют packet для retry; это важно
для будущего ENet adapter, где raw return0/-1 нельзя напрямую трактовать как bool.
Правильный adapter отдельно проверяет результат API и возвращает1/0 по контракту.

Написан test_mission_send_policy: deferred retry, retained-packet deadline,
negative callback, clock rollback/floor, fresh-ticket recovery, overflow priority,
timestamp arithmetic overflow и reentry. Числа10/50ms в fixture — только границы
сценария, не рекомендации для игры. Добавлен negative sink в pump fixture.
Fixture включён в пройденный O0/O2 suite выше.

## Дополнение: причинная связь resync и baseline

Введён baseline_id: nonzero64-bit serial, который гость выделяет для конкретного
запроса полного состояния. Host replica возвращает его в snapshot. При закрытом
Ready принимается только reply с текущим expected_baseline; proactive snapshot0
или ответ на прежний запрос не открывает gate, даже если revision не меньше.
Повторная отправка RequestSnapshot сохраняет ID; новый loss/RequireSnapshot
выдаёт новый ID. После принятия полного ответа serial не становится частью
objective identity, а normal host snapshots0 снова допустимы.

Serial переживает Withdraw/Bind; exhaustion оставляет гостя закрытым и запрещает
wrap. Для нового lifetime после exhaustion нужны quiescent re-init и новая
каноническая идентичность сессии/соединения, не повторное использование старой.
Game-thread pump сохраняет echoed ID при refresh/coalescing ответа хоста.

Черновой формат теперь M2MJ/version2, max596bytes: snapshot84+16*count,
delta96, ACK/resync80. Control ACK имеет baseline_id0, resync — nonzero.
Version1 не поддерживается. Это не изменение live protocol3 или модуля0.0.6;
старый работающий visual transport по-прежнему не принимает эти сообщения.

Fixtures адаптированы под initial request/reply barrier; добавлен
test_mission_baseline: retry ID stability, reply для старого запроса, snapshot0
во время ожидания, persistent serial/exhaustion и сохранение ID при изменении
целей до отправки host reply. Fixture прошёл в O0/O2 suite выше.
Механизм доказывает лишь причинность model reply относительно запроса;
он не доказывает подлинность engine checkpoint или application freshness
после длительного сетевого молчания. Это остаётся обязанностью будущего gate.

## Дополнение: game-thread pump и обратная очередь

mission_pump.c/h связывает Inbox и mission_replica на одном игровом owner thread.
Tick обрабатывает максимум8 шагов, удерживает один не принятый sink ответ и не
забирает следующий inbound packet, пока этот ответ не скопирован в обратную
очередь. Текущие ACK/resync обновляются по состоянию owner; overflow проверяется
до попытки послать старый ACK и ещё раз перед возвратом. Guest Ready закрывается
при потере данных, pending ACK заменяется запросом baseline.

PumpSet — будущий вход подтверждённого локального host event. Первое изменение
может стать delta; несколько неотправленных изменений объединяются в полный
snapshot. Любой отказ outbound sink также переводит pending host packet в
snapshot: после переполнения очереди нельзя отослать только хвост delta chain.
Факт enqueue не меняет acknowledged_revision; его меняет только обработанный ACK.

mission_outbox.c/h использует то же SPSC кольцо в обратном направлении: game-thread
producer -> network-thread consumer. OutboxSink копирует packet/ticket. Sender
удерживает один packet при отказе reliable callback, не забирая следующий;
за Tick допускается максимум один send callback и8 stale skips. Границы world/
ticket и overflow заново проверяются перед retry. Callback должен скопировать
bytes перед return1; ему нельзя передать stack bytes с NO_ALLOCATE владением.
Это адаптер к БУДУЩЕМУ negotiated reliable transport, не live ENet integration.

Pump привязан к первому CoopMissionState, Sender — к первому Outbox до Init.
Объекты нельзя перемещать во время работы. Reentrant Tick/Set/Withdraw дают
отказ; callbacks copy-only и не меняют coordinator. Owner checks не делают
game-thread state потокобезопасным: network thread не читает/не пишет этот state.

Pump/Sender сохраняют ticket_floor даже после закрытия gate/Withdraw. Ticket0,
смена physical scope или потеря authorization снимают pending sends; прежний
ticket не может снова открыть gate. Нужен больший ticket; wrap запрещён.
Это дополнительная защита от повторного использования локального authorization,
а не генератор или доказательство game-world identity.

HostRebind сохраняет цели/revision при новом peer connection в том же
подтверждённом physical checkpoint: session, host_epoch и key неизменны,
connection_id строго больше. Только delivery ACK и last_delta сбрасываются.
Обычный Bind по-прежнему открывает новый ledger. Ticket0 Tick при одной лишь
потере транспорта сохраняет host ledger, чтобы будущий late join получил
текущее состояние. Physical unload — отдельный PumpWithdraw. Нельзя сохранять
старый ledger, выдавая повторную загрузку за тот же host_epoch.

Написаны test_mission_pump и test_mission_outbox: backpressure, coalescing,
overflow->snapshot repair, reentry/owner, closed-ticket reuse refusal, late-join
ledger и двусторонний обмен через реальные codec/queues с fixture callbacks.
Оба fixture прошли в suite выше; игровой приёмки нет.
Блокирующие условия реальной интеграции прежние: verified checkpoint producer,
connection/ticket allocator, protocol negotiation и проверенный game-event adapter.

## Дополнение: передача из сетевого потока

mission_inbox.c/h — bounded C11 SPSC queue на8 decoded packets. Сетевой producer
декодирует сообщение, проверяет противоположную роль/type, копирует packet и
публикует head с release. Game-thread consumer читает head с acquire, копирует
slot и освобождает его через tail. Единственный producer и consumer обязательны;
инициализация/reset при работающих потоках запрещены.

На каждой Pop интегратор заново передаёт текущий local authorization ticket
и проверенный physical scope. Ticket0/старый ticket/иной checkpoint дают STALE
с нулевым output. Ticket не приходит из пакета и не переиспользуется: по
исчерпании нужен новый владелец/жизненный цикл, а не wrap. Счётчики самого кольца
используют unsigned wrap; их допустимое расстояние ограничено8.

FULL на producer оставляет sticky overflow. Следующая consumer Pop возвращает
OVERFLOW и сбрасывает наблюдённый queued prefix, не меняя producer head. Гость
должен вызвать CoopMissionRequireSnapshot, затем RequestSnapshot; последний
согласованный state остаётся для диагностики, Ready закрывается до baseline.
Хост повторяет доставку; потерянное подтверждение не заменяется выдуманным ACK.
Повторные overflow могут консервативно отбрасывать новые queued prefixes:
интегратор обязан ограничить retry и не объявлять это успешной доставкой.

PACKET передаётся чистому dispatcher только после повторной проверки полномочий.
Сам Inbox не вызывает dispatcher или game API. Реального подключения потоков
DLL ещё нет. Transport обязан задать freshness/timeout и reliable baseline
delivery; согласованный префикс событий не доказывает актуальность у хоста.

Написаны test_mission_inbox (copy, FIFO, wrap, roles, malformed input, stale scope/
ticket, overflow и Ready gate) и Windows test_mission_inbox_threads (две нити,
20k сообщений, проверка порядка/целостности при deliberate overflow и wrap).
Стартовый handshake требует хотя бы одну реальную передачу между потоками,
чтобы all-dropped flood не проходил пустую проверку. Fixture bounded по времени,
без игры/UI/сети. Оба прошли в standalone/common runners выше.

Новые `src/coop/mission_state`, `mission_wire` и `mission_replica` реализуют
независимую от движка модель общих целей. Сборка и синтетические проверки пройдены.
Совместное прохождение кампании ещё не работает.

## Реализованное поведение по исходникам

- Хост меняет цели через Set; гость не может создавать host progress.
- Каждая цель имеет стабильный ID, статус, счётчик и предел. Предел не меняется
  в пределах одного ID, прогресс не откатывается, terminal status не открывается
  заново. Для новой попытки нужен новый ID или подтверждённый новый scope.
- Есть максимум32 цели на scope. Исчерпание capacity/revision даёт отказ,
  без обрезания состояния и без переполнения счётчика.
- Гость сначала получает полный snapshot, затем принимает только последовательные
  delta. Повтор последней delta не меняет состояние; другая delta с той же
  revision конфликтует. Gap/conflict закрывает Ready до полного согласованного
  snapshot; более старый snapshot не откатывает прогресс.
- Snapshot проверяется полностью до применения: count, unique IDs, значения,
  revision и отсутствие удаления/регресса уже известных целей.
- ACK ведёт cumulative delivery bookkeeping, но не меняет сами цели.
- Dispatcher допускает snapshot/delta только guest<-host и ACK/resync только
  host<-guest. Ответы возвращаются вызывающему коду для будущей отправки.
- Standalone codec M2MJ/version2: big endian, точные длины, max596bytes,
  зарезервированные bytes должны быть0. Никаких сырых C structs на wire.
  При отказе decode обнуляет результат; encode не трогает output buffer.

Ограничение terminal/count — первая модель, не подтверждённая семантика всех
игровых миссий. Если скрипт требует отмену/повтор цели внутри checkpoint, сначала
согласовать его идентичность попытки; не ослаблять защиту незаметно.

## Что намеренно не подключено

Модуль не вызывается observer/DLL и не меняет wire protocol3, version6 или
64-byte packet limit существующего visual MVP. Добавлены только исходники
fixtures и их сборка/вызов в общих scripts; результаты приведены выше.

Scope требует одинаковые canonical session_id, connection_id, world_generation,
host_epoch и checkpoint_key у обоих участников. connection_id должен быть новым
на каждое подключение, даже когда host session и загруженная сцена не менялись.
Это будущая договорённость, а не уже существующее поле ENet/session. Не подставлять
receiver-local connection_generation, missionNumber/missionPart, имя карты,
сейв-запрос или ключ visual-scene вместо физического checkpoint.

Bind принимает уже проверенный scope от интегратора; оно само не доказывает
фактическую загрузку игры. Withdraw сразу закрывает доступ к состоянию.
При повторном Bind после withdrawal интегратор обязан исключить повторную
выдачу старого connection/load identity. Ready означает только согласованность
этой модели, не разрешение вызвать непроверенный игровой API.

sender_role берётся из установленного соединения, не из сетевого payload.
Snapshot большего размера нельзя передавать через текущий CoopWireEncode или
пытаться внедрить в COOP_STATE. Нужна отдельная согласованная версия/capability
и reliable channel с проверкой peer/session/scope и размера до decode.

Нет скриптовых hooks, записи game datastore, запуска/завершения миссий, загрузки
сейва хоста, синхронизации NPC, боя, транспорта или катсцен. Проверенный источник
loaded checkpoint по-прежнему отсутствует; см. STORY_IDENTITY.md.

## Продолжение

1. При изменении модели повторить tests/test-mission-state.ps1 с pinned
   Toolchain и соответствующие общие проверки. Прежний PASS не подтверждает
   изменённый код или игровой адаптер.
2. Подтвердить read-only источник loaded checkpoint с lifecycle, отличающий
   load request от завершённой загрузки. Зафиксировать одну реальную миссию
   и её проверенные ID целей/событий как первый вертикальный срез.
3. Отдельно согласовать host-issued connection_id и transport capability/version;
   подключить dispatcher только за physical-world gate. Обработку держать на
   одном owner thread либо передавать через существующую ограниченную очередь.
4. Написать проверенный game-thread adapter для одной цели: host event -> Set,
   guest receive -> verified local presentation/apply. Не позволять гостю
   параллельно продвигать локальный сюжетный скрипт до проверки этой политики.
5. Затем проверить на двух реальных ПК общий checkpoint, цель, late join,
   gap/resync, паузу, смерть/повтор и переход. Сохранения и scene approval
   visual MVP не изменять в обход отдельных проверок.

Fixtures написаны для host-only mutation, baseline, gaps, replay/conflict,
scope/reconnect, capacity/exhaustion, codec endian/truncation/bounds и полного
обмена snapshot->ACK / пропуск delta->resync->snapshot через реальный codec.
Это выполненные синтетические проверки, не два клиента Mafia и не игровые события.
