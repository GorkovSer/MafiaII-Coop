# Статический путь восстановления SAVE

## 2026-12-03 — обработчик запроса загрузки и его продолжения

Exact-byte audit теперь закрепляет update операции `0x197343c`:
slot+4 -> `0xb40570`. Ветка byte+4=0 при global `0x1cc397c`=0
сначала вызывает backend `0x1ac0c50` slot+0x14 с operation+8
(`0xb406d1`), затем SAVE service `0x1ac0c48` slot+0x10 с тем же
аргументом (`0xb406ea`). Полный контракт backend slot+0x14 ещё не установлен.

- При нулевом AL SAVE reader ветка `0xb4077d` создаёт операцию
  `0x1973464`, копируя byte+4 и ID+8, и передаёт её в `0xb2c9d0`.
  Затем возвращает **AL=1**. Общая ветка `0xb407ad` с другой операцией
  и отказ выделения памяти `0xb407db` также возвращают AL=1.
- При ненулевом AL и дополнительной классификации ID=1 ветка
  `0xb4074d` создаёт уже известную операцию **SAVE writer `0x1973444`**
  с преобразованным аргументом. Остальные ветки могут очистить pending.
  Успешный возврат reader не означает завершение всей цепочки.
- Владелец `0xb6a7b7..0xb6a7e1` вообще не проверяет AL update:
  сравнивает current/main+0x10 с pending/main+0x14, освобождает старую
  операцию, подставляет новую и может сразу вызвать её update в том же цикле.

Продолжение `0x1973464` slot+4 -> `0xb3fcb0` проверяет результат
виртуального вызова сервиса `0x11a0110` slot+0xa8. В зависимости от нуля
создаёт через `0xb3f540` или `0xb3f6c0` операции `0x1974084` / `0x19740bc`;
на обоих путях возвращает AL=0. Их slot+8 ведут в `0xb2cc70` /
`0xb2cdb0`. Ветка нулевого callback-аргумента у обоих ставит `0x197345c`;
его update `0xb2cc30` очищает pending, вызывает другие методы и возвращает
AL=0. Общий update этих операций `0xb3e850` уточняет смысл аргумента:
при state/main+0x14=0 вызывает slot+8(1) и ставит state1;
при state2 вызывает slot+8(0), обнуляет handle/main+0x10 и ставит state3.
То есть 1/0 различают начало/завершение, **не успешность загрузки**.
При state1 виртуальный predicate slot+0x0c (здесь `0xb3e840`, AL=1)
оставляет ожидание; альтернативный false-путь снимает handle и ставит state3
без вызова slot+8(0). Update возвращает AL=1 на всех этих путях.

Оба callback-subobject main+4 имеют slot+0 -> `0xb3e8e0`:
тот игнорирует первый аргумент, сохраняет второй в main+0x0c и ставит state2.
При исходном запросе в сервис передаётся именно этот subobject.
Контракт сервиса, значение второго аргумента, ошибки и срок жизни callback
ещё не установлены; факт state2 не является game-ready или load success.

Дальнейшая адресная проверка уточнила получателя: constructor `0xb3f540`
получает object+8 через `0x44d720 -> 0x862250 -> [0x1cbac28]`.
Инициализатор `0x901054` публикует туда объект `0x8fd3f0` с vtable
`0x1961664`. Его slot+8 — wrapper `0x845220`, который переходит в slot+4
`0x904120`; последний ставит запись в очередь и может вызвать `0x8fd7a0`.
Внутри неё `0x8fd7f3` вызывает `0x8d9760` с аргументом type2.

В локальном upstream m2o-reborn commit
`4af7edfec2e450112943f69926f4a394d5868ea6`,
[CMenu.hpp](https://github.com/mafia2online/m2o-reborn/blob/4af7edfec2e450112943f69926f4a394d5868ea6/vendor/m2sdk/include/classes/CMenu.hpp)
связывает этот singleton с **C_Menu**, а `0x8d9760` с ActivateScreen/type2 QUESTION.
Имена SDK здесь — corroboration для проверенного native пути, не доказательство
всех ABI/ошибок. Mod не вызывает эти методы. Следовательно, исследуемое
продолжение связано с очередью показа экранов; завершение UI callback не
доказывает восстановленную миссию. Не тратить игровой прогон на попытку
превратить этот UI state в checkpoint identity. Диагностические имена
service_wait_a/b остаются нейтральными классификаторами точных vtable.

Проверка pinned полного EXE и всех добавленных инструкций PASS.
Это статический разбор файла: **0 game API calls / 0 memory writes**,
без нового игрового прогона. Ни AL update, ни исчезновение операции,
ни ID из запроса не разрешают сетевое применение миссии. Следующий узкий
вопрос: источник восстановленной идентичности checkpoint в story DATA/INIT
и его lifetime, независимо от запроса, SAVE writer и очереди меню.

## 2026-11-29 — QUEST_MANAGER, следующее направление общих целей

Getter имён save objects0x11bc990 дляID28 возвращает `QUEST_MANAGER`.
Constructor0xaa1bf0 вызывается startup wrapper0xef96d0 с this=0x1cbfed8:
это статический объект, не pointer global. Callback subobject+4 получает
vtable0x196aecc, его+0x0c связывается с main через store main+0x10 в0xaab50e.
Инициализация0xaab526 регистрирует action27/callback0xa3dea0; последний передаёт
main+4 в save manager для layers2(CLEANUP),3(DATA_DEPENDENT),6(DEPENDENCIES).

Read slot+4 ->0xaa1ef0 -> callback+0x0c ->0xaa1da0. Layer2 вызывает отдельную
очистку. Layer3 читает список объектов через0xa99690, берёт каждого object+0x0c
как32-bit key и вставляет в дерево main+0x14. Затем optional selected key ищется
в том же дереве; node+0x10 публикуется в main+0x20. Layer6 проходит объекты и
вызывает0xa3e050 для зависимостей. Отдельный reader0xa99690 читает object+0x0c
из32bits stream, а также дополнительные поля и вложенные objects через0xa3e2c0.
Их полная семантика/ошибки/reference lifetime ещё не установлены.

Имена, constructor/vtable, owner link, регистрация layers, thunk и ключевые
stores закреплены exact-byte audit и PASS на pinned EXE. Это существенно
более конкретная структура для исследования целей, но название QUEST_MANAGER
само по себе не доказывает связь с активной сюжетной целью/загрузкой мира.
main+0x20 и object+0x0c пока только кандидаты, не network checkpoint/authority.
Никаких engine calls/hooks/writes для этой цепочки не выполнялось.
Следующее: bounded passive observation выбранного объекта и key, корреляция
с HUD/завершением одной реальной цели, полные ветви object reader и lifecycle.

## 2026-11-29 — отдельный DATA reader datastore

Помимо Application INIT найден второй источник восстановления той же таблицы
script variables. Конструктор0x58b1a0 создаёт callback subobject+0x25c0,
ставит vtable0x190aa10 в0x58b1dc и публикует main в global0x1abfe24.
Регистрация0x597fd0 передаёт этот subobject менеджеру0x1ac0c48 для layer5(DATA).
Vtable+4 указывает на0x597d80: thunk берёт main из global и переходит0x58ba30.

При context+4!=5 reader сразу возвращает AL1. Для DATA он читает stream через
vtable+4: пропускает8-bit поле (смысл пока не установлен), читает count и пишет
main+0x4b4 в0x58ba6e, затем records со stride12. Kind пишется uint16 вrecord+8,
дополнительное поле в+0x0a, payload в+4. Для kinds2/5 читается32bits, kind1 —
1bit, остальные ветки используют ограниченный размер из bit-width lookup.
После записей читает pool length вmain+0x24b8 и bytes вmain+0x4b8. Это указывает
на8192-byte расположение pool до поля длины; существующий внешний reader
намеренно сохраняет более строгий4096-byte diagnostic budget.

В0x58bb6e вызывается завершающий метод stream0x18231b0, затем reader возвращает
AL1. Нет отдельной публикации checkpoint ID или game-ready здесь. Значение
AL1 на пути другого layer вообще не читает данные. Поэтому его нельзя принять
за успешную загрузку мира. Повторное восстановление generic variables также
не доказывает уникальность пары missionNumber/missionPart.

Точные инструкции constructor/registration/vtable/thunk/DATA branch/table and
pool stores/return закреплены в audit_story_identity.py и проверены по полному
pinned EXE. Это чтение файла, без запуска функций/записи памяти/новых hooks.
Парный writer через vtable+0 ->0x597d70 ->0x58b880 тоже работает только для
layer5. Перед сериализацией вызывает0x58b410; затем пишет константу1 шириной8bits
(значение подтверждено, название «версия» пока не установлено), count, records
с kind/дополнительным полем/payload и общий pool. Завершающий stream call —
0x1823190; затем AL1, включая путь другого layer без записи. Значения kind2/5
идут32bits, kind1 —1bit. Чтение/запись здесь симметричны на уровне наблюдаемых
ветвей, но конкретный format/error/commit контракт stream ещё не восстановлен.
Следующее исследование: имена сериализованных переменных конкретной миссии,
порядок Application INIT и DATA, финальный статус restore со всеми ошибками.
Старые отметки об отложенных тестах ниже исторические: пользователь разрешил
тесты29ноября; эта конкретная цепочка динамически ещё не проверялась.

Это карта исследования pinned GOG EXE, а не подтверждённый сетевой world ID.
Полный SHA256 и точные инструкции проверяет `scripts/audit_story_identity.py`.
Не вызывать перечисленные функции из DLL до проверки их полных контрактов.

## Объект и методы

Глобальный указатель 0x1ac0c48 получает объект из конструктора 0x11cafd0.
Путь выделения/присваивания виден в 0x11cb730..0x11cb74a; второй путь использует
тот же конструктор в 0x11cccd4. Конструктор ставит vtable 0x190c70c.
Её slot +0x0c ведёт в 0x11c55f0, slot +0x10 — в **0x11c59a0**.
Ранее исследованные операции вызывают оба slot; нельзя переносить семантику
результата одного метода на другой.

В 0x11c59a0 читается заголовок через 0x11bfd70; ветка 0x11c5a2f..0x11c5a41
требует version 24 или 25 и совпадение ID заголовка с аргументом. Затем идут
другие проверки, создание контекста чтения и обход секций. Само совпадение
version/ID не является завершением этого пути или готовностью миссии.

## Слои

Уточнение2026-12-03: нулевой результат layer dispatcher в `0x11c5bcf`
ведёт в `0x11c5c37`. Если mutable context bytes service+0x30=1 и +0x31=0,
ветка принудительно ставит BL=1, вызывает `0x11c48f0`, затем возвращает BL
как AL. При входе reader эти bytes исходно установлены0/1 (`0x11c59b2`);
все их writers/recovery contracts ещё не восстановлены. Сам факт возможной
ветки не доказывает её достижимость в проверенной игровой сцене.

`0x11c48f0` сбрасывает bytes0/1, ищет layer9/LOAD_FAILED и передаёт
нулевой stream в его dispatcher. Поэтому окончательный AL reader нельзя
считать доказательством нормального успешного восстановления каждого слоя.
Ветки/начальные bytes/передача layer9 закреплены exact-byte audit, PASS по
полному pinned EXE; мод их не вызывает и не меняет.

0x11ca2e0 создаёт 11 объектов слоёв с индексами 0..10. Их строковые имена
возвращает 0x11bc8f0. В конструкторе слоя 0x11ca100 имя преобразуется в hash
циклом multiply-then-XOR с basis 0x811c9dc5 и multiplier 0x1000193.
Индексы обозначают стадии обработки, а не сюжетные главы.

| ID | Имя в EXE |
| --- | --- |
| 0 | LAYER_PREINIT |
| 1 | LAYER_INIT |
| 2 | LAYER_CLEANUP |
| 3 | LAYER_DATA_DEPENDENT |
| 4 | LAYER_PREREQUISITIES |
| 5 | LAYER_DATA |
| 6 | LAYER_DEPENDENCIES |
| 7 | LAYER_DONE |
| 8 | LAYER_POSTLOAD |
| 9 | LAYER_LOAD_FAILED |
| 10 | LAYER_CHECK_SAVE_ENABLED |
| 11 | LAYER_LAST — маркер конца, не один из 11 создаваемых слоёв |

Read-метод ищет слой по hash секции через manager+8 и 0x11c3bb0, получает
объект из tree node+0x10 и его индекс из layer+0x1c. Индексы >=9 обходятся
иначе, для индекса 8 есть отдельная ветка. Затем 0x11c5bc4 вызывает
**0x11c4600**, передавая слой как this и контекст/аргументы чтения.
Это не доказательство выполнения всех слоёв: поток и ошибки определяют путь.

В 0x11c4600 ненулевой поток читается до hash маркера `LAST` (0x18f3ee8), lookup
0x11c3b10 выбирает зарегистрированный объект из дерева layer+0x10, затем
0x11c468b..0x11c4698 вызывает его **vtable+4** с контекстом на стеке.
Нулевой поток идёт по отдельному обходу вектора layer+4..+8 и тоже вызывает
vtable+4. Ни одну из этих функций новый код мода сейчас не вызывает.

## Следующая работа

Один обработчик Application уже прослежен ниже. Для остальных нужно найти
регистрацию обработчиков сюжетных данных в этих слоях, подтвердить
их vtable+4 и восстановленные поля mission/checkpoint, а затем срок жизни
полей и сигнал завершения всего перехода. Само имя POSTLOAD, вход в callback
или его AL не гарантирует валидность мира. Обработчик может завершиться ошибкой,
а соседние слои ещё не выполниться. Не добавлять сетевую авторизацию по имени
слоя, локальному индексу или ID сейва из запроса.

Динамические проверки отложены по просьбе пользователя. Карта получена только
чтением EXE; полная совокупность callbacks и сюжетные поля ещё не проверены
в игре, что отражено в `save_layer_callbacks_verified=false` и
`world_identity_verified=false` статического отчёта.

## Application: missionNumber и missionPart

Конструктор 0x4e2390 устанавливает в subobject +0x94 vtable 0x18f4f54.
Регистрация 0x473810 передаёт этот subobject в 0x11ca3a0 для слоёв
10/0/1/8/4/9. Read slot +4 ведёт в thunk 0x507f60, который берёт Application
из 0x1ab2838 и переходит в **0x507b30**. Это конкретный найденный read callback,
а не предположение по расположению соседних функций.

Путь INIT этого callback читает из потока значения и в 0x507c8a/0x507ca2
передаёт их setter 0x5981d0 для имён **missionNumber** и **missionPart** через
global 0x1abfe24. Отдельный writer 0x473910 читает оба имени через 0x598040.
POSTLOAD-ветка 0x507d5a проверяет свой контекст и позднее посылает event 33;
это ещё не проверка всех сюжетных callbacks и не общий сетевой transition ID.

В 0x598040 тип записи должен быть 2; значение читается как float.
Lookup 0x58b4b0 идёт с конца массива, stride=12, name-offset в record+0,
float в +4, type uint16 в +8 относительно manager+4. Count находится в
manager+0x4b4, pool имён начинается в +0x4b8. Добавление 0x597ff0 ограничивает
число записей сотней. Setter 0x5981d0 создаёт имя при отсутствии и ставит type=2.

`scripts/script_progress_audit.py`, вызываемый из внешнего inspect_runtime,
читает только этот bounded layout. Он повторно сверяет pointer/count/records
и прочитанные имена; это обнаруживает видимые изменения, но не даёт атомарность
или защиту от ABA. Диагностические ограничения: name-offset вместе с нужным
именем должен помещаться в первые 4096 байт pool, значения — finite целые
0..65535. Это консервативные ограничения reader, не доказанные диапазоны
сюжетных глав. Новейший дубликат имеет приоритет, как в native lookup; неверный
тип не разрешает откат к старой записи. Missing/invalid не превращаются в ноль.

Значения остаются в частном отчёте. Консоль показывает только status и false
для identity/checkpoint mapping. Синтетические случаи подготовлены, не выполнены
из-за hold; reader не проверялся на живой игре. Переменные могут быть stale в
меню/при загрузке, а missionPart может не различать каждый checkpoint. До
сопоставления загрузки, движения сюжета, провала/повтора, новой главы и меню
не использовать эту пару для разрешения применения сетевого состояния.

## Нативное наблюдение в DLL (пока только сборка)

`src/game/script_progress.c` реализует то же ограниченное чтение без вызовов
движка. Наблюдатель берёт global slot 0x1abfe24 только после своего полного
EXE SHA256 gate и на игровом callback thread. Читается максимум 100 записей и
200 ограниченных фрагментов имён с повторным сравнением. Отдельный callback
чтения использует существующую проверку доступности памяти. Никаких ссылок
движка reader не захватывает; сравнение не атомарно и не исключает ABA/stale.
При любой ошибке выходная структура очищается; значения доступны только со
статусом `COOP_PROGRESS_OBSERVED`.

Телеметрия пишет частные строки `script_progress`: время, исходный event ID,
локальную epoch, initialized/loaded/paused, статус и, только если прочитаны оба
поля, mission_number/mission_part. Точки наблюдения — события 10/11/12/13/14,
19/20/21/27/32/33/39 и максимум два раза в секунду на tick/paused/no-game tick.
Наблюдение в меню и на границах намеренно допускает stale script values: оно
нужно для проверки их срока жизни. Локальная epoch — метка сопоставления журнала,
а не общий world ID. Каждая строка содержит world_verified=0/checkpoint_verified=0.

| status | Значение |
| --- | --- |
| 0 | unreadable |
| 1 | missing |
| 2 | bad layout/bounds |
| 3 | wrong type/nonfinite/nonintegral/out-of-budget value |
| 4 | changed during reread |
| 5 | pair observed; current world/checkpoint не подтверждены |

Кэш для сети не добавлен, wire/ENet и публикация позиции не менялись. Наблюдатель
не разрешает применение удалённого состояния по этой паре. Отдельный C fixture
использует только собственные байты; в telemetry fixture script slot равен нулю,
чтобы не читать игровые адреса. Полная сборка завершилась, fixtures только
скомпилированы. После снятия hold сначала выполнить отложенные проверки reader,
затем проверить журнал на обычном Continue и переходах сюжета.

## Native Lua SaveGame binding (2026-11-19)

Pinned EXE only; addresses require the full hash recorded above. The function
registration pair at 0x1aaa368 maps string SaveGame (0x196e1f0) to 0xad6620.
This bridge parses Lua argument index 2 through numeric-to-integer helper
0x440430, obtains interface 0x1cc395c via 0xb2d230, then calls interface slots
+0x34 and +0x38. Constructor 0xb66690 installs table 0x1974668 at main+4;
these slots resolve to 0xb6e130 and 0xb4efc0, respectively.

The first method is a request path, not a durable-save result:

- 0xb6e136 checks interface+0x1c bit 1 and returns zero on that branch;
  interface+0x44 is another rejection check. These flags' complete semantics
  and runtime timing are not established.
- 0xb6e158 reads and increments global counter 0x1aabaa0. The previous value
  becomes a ticket, distinct from the incoming numeric argument.
- 0xb6e167 retains the caller's argument in the second word of a temporary
  three-word record. 0xb6e193 passes the record to vector insertion 0xb6cf40
  at interface+0x50. The insertion's copy at 0xb6cf84 confirms the layout:
  ticket, numeric argument, reference-managed object. No manual ownership or
  engine-call API is being proposed here.
- Nonzero interface state can take a zero-return branch after insertion;
  state 9 also checks the queue length. The idle path changes state to 9
  and calls main vtable+0x18. Its consumer/completion work is not audited yet.
- 0xb6e20d returns the generated ticket on the remaining path.

Slot +0x38 (0xb4efc0) searches 12-byte records in interface+0x54..+0x58 for
that ticket and a nonnull third word. A hit copies the managed reference;
otherwise it creates an object through 0x11e6bd0 / 0x11e2200 / 0x11e7680.
The Lua bridge then pushes its object result via 0x11818d0 and returns integer
1 as the Lua C function's result count. That final 1 is not save success.
The returned object's completion/failure protocol is still unverified.

Keep the Lua numeric save argument, local request ticket, story event ID,
script progress pair and durable host progress separate. Neither the ticket,
queue membership nor a returned object establishes a finished disk write or a
shared checkpoint. Counter initialization/wrap/lifetime are unaudited; do not
send it as a cross-client identity.

Exact-byte checks for the binding, installed slots, ticket generation, record
copy and lookup matched the pinned file in scripts/audit_story_identity.py.
No game API was called. Next static target: main vtable+0x18's queued-save
consumer, managed object's completion/failure transitions, and the actual
write/commit path. Live confirmation remains deferred by the user's test hold.

## Queue notification and next request (2026-11-19)

The installed main-object table 0x19746b8 maps slot +0x0c to update 0xb6a6d0
and slot +0x18 to 0xb2d070. The latter creates operation table 0x1973444 with
its supplied numeric argument at operation+8 and installs it via 0xb2c9c0.
This connects the previously inspected Lua request to that concrete operation.
All offsets in this section are relative to the main object, not main+4's
save interface.

Update first invokes operation+vtable+4 at 0xb6a7b7. If current main+0x10 still
equals pending main+0x14 afterward, it returns. Otherwise it releases/replaces
the operation and may run its replacement before reaching state dispatch.
Thus one callback return or operation disappearance is not final success.

At 0xb6a7e3, main+0x1c selects a 1..9 jump table; state 9 resolves to 0xb6a8bd.
That branch:

1. Loads the first queue record through main+0x58 and calls 0x11e7680 on its
   third word (record+8).
2. Calls a listener at main+0x0c, vtable+0x1c, passing main+0x18 as a byte.
3. Erases that record through 0xb5ede0 using the container at main+0x54.
4. If another record remains, takes its second word and calls main vtable+0x18
   to start the next operation. Otherwise it clears main+0x1c.

The object factory at 0x11e2200 initializes object+8 to 1 and installs table
0x190cc0c. Notification 0x11e7680 clears bit 0 at object+8 before traversing
its waiter structures. There is no explicit success/error argument at this
notification call. This is evidence of a notification mechanism, not enough
evidence to read that bit as durable host-save success. Full waiter resumption,
listener semantics and backend error propagation remain unaudited.

The save operation also has a UI/timing stage: 0xb40956 calls 0xb2c800 with
mode 2 and interval 1000000; 0xb2c860 compares a time source with stored timing
and may call UI routines. Its boolean return must not be interpreted as disk
success. The earlier SAVE operation then reaches backend global 0x1ac0c50,
vtable+0x10 at 0xb40932; that backend and its commit/error contract are the
next static target.

New exact-byte checks for both installed slots, operation creation, dispatch,
state-9 branch, notification, next-record forwarding and object flag mutation
matched the full pinned EXE. This work did not execute the game, test suites,
fixtures or live memory reads. Runtime and two-PC acceptance remain pending.

## Backend stream writer and error branches (2026-11-19)

Factory 0x11cb760 creates the object stored at global 0x1ac0c50, installs
vtable 0x190c6b4 and initializes its +0x18 field to 1. Slot +0x10 resolves
to 0x11ca700, the concrete method called at 0xb40946. The operation tests its
32-bit result at 0xb40948 and takes the existing fallback branch on nonzero.
This is a stronger result boundary than queue removal or Lua result count.
It is still not an audited durable-storage contract.

Observed writer behavior:

- Uses the path component at global 0x1ac0c54 +0x28 and filesystem object
  returned by 0x695b70. Empty path or failed setup/open/preflight returns -2.
- Builds the save name with 0x11bcca0 and formats `%s/%s.dat` (0x190c68c).
  Opens through filesystem vtable+0x94 with mode argument 1. This is the game's
  filesystem abstraction; concrete OS file/flush behavior is not established.
- The backend's buffer object at +4 provides data/length through slots
  +0x38/+0x3c. Stream slot+4 writes the first block at 0x11ca86c and its
  returned low/high words are compared with the expected count at 0x11ca880.
- Writes another buffer/count at 0x11ca8b2 and compares both result words;
  then writes a four-byte trailer at 0x11ca8d2 and requires EAX=4, EDX=0.
  A mismatch in any of these writes closes/releases the stream through
  filesystem slot+0xb4, frees the temporary buffer and returns -1.
- On the normal path, the same slot+0xb4 is called at 0x11ca91e, the temporary
  buffer is freed and catalogue data is created/updated through 0x11c3650,
  0x11c1890 and 0x11bfb60/0x11c9890. It leaves the filesystem scope through
  slot+0x1c and returns 0 at 0x11ca9b3.

No close-result check is visible at that call site; the concrete close/flush
implementation has not been traced. The normal return therefore proves only
this method's successful control path with checked stream byte counts. It
must not be advertised as power-loss durability, cross-client checkpoint
agreement or completed host-progress acceptance. Trailer contents and the
full catalogue update contract are also unverified.

Pinned exact-byte audit now covers factory/global/vtable, operation result
branch, path format, write-count checks, close call and returns 0/-1/-2.
The static audit matched after correcting one evidence span's start to an
instruction boundary; no production behavior changed. No test suite or game
was run. Next static work: concrete filesystem implementation behind 0x695b70,
stream/close slot+0xb4, fallback error operation and final listener result.

## Quest and objective state are separate (2026-11-29)

Pinned Lua binding tables0x1aa9658 and0x1aa9620 expose different enums:
Quest0..5 = IN_PROGRESS/TIMEOUT/FINISHED/UNCOMPLETED/FAILED/CANCELED;
Objective0..2 = IN_PROGRESS/FINISHED/FAILED. Quest getter0xa46f10 reads+0x14,
setter0xa46f40 reaches0xa3dfa0, which also invokes manager paths for states4/2.
Objective getter0xa46eb0 reads+0xc; setter0xa46ee0 stores that child field.
Directly writing the parent field would skip manager behavior.

Child ctor0xa22840 installs table0x196aed8, parent+8, state+0xc and text-derived
word+0x10. Parent vector has begin/end/capacity+0x38/+0x3c/+0x40. AddObjective
allocates another child even when the text repeats. A loaded snapshot confirmed
two instances with the same text and different states. See SCRIPT_CHECKPOINTS.md
for static M02 coordinates. These fields do not establish lifecycle ownership,
network identity, restore completion or a safe apply API. Passive diagnostics
only; production mission transport remains disconnected from game state.

The child writer0xa3e260 writes prefix1/8bits, text-derived word/32bits,
compact enum state and the two name-token words through0x46a870. Reader
0xa3e2c0 reads the corresponding fields, allocates32bytes, calls ctor0xa22840
with the new parent/text-derived word, then restores state+0xc and token
+0x18/+0x1c through0x46aa10. Parent reader0xa99690 calls it at0xa99789 and
appends the returned pointer. These spans are pinned exact-byte checks.
Object addresses therefore cannot survive restoration as instance identities.
Prefix validation, full stream error propagation and cross-client apply remain
unaudited; a completed child reader does not prove completed world restoration.


## 2026-12-03 — event33 is inside a layer callback

The pinned audit now also covers the continuation after Application POSTLOAD:
0x507e28..0x507e38 dispatches event0x21 (33) through the event manager. The same
callback then checks another subsystem and can call0x11c3940 before returning
AL1 at0x507e4d/0x507e6e. Thus the observer's load_finished occurs **inside** this
callback, before it returns to the SAVE dispatcher, not at a proven transaction
commit barrier.

For a non-null stream, dispatcher0x11c4698 calls a registered reader, checks its
result at0x11c46ac, then reads another key and loops0x11c46c1->0x11c4670 until LAST.
For a null stream,0x11c471f calls each vector reader and ANDs results at0x11c4724,
continuing even after a zero result. These are static control-flow capabilities;
the actual ordering of other registered POSTLOAD callbacks after Application
has not been established in the tested scene. Do not claim a later failure was
observed merely because continuation is possible.

Both service read branches0x11c5b9f/0x11c5bb6 pass service+0x30 as the final
dispatch argument. The dispatcher puts that pointer at callback-context+0x10;
Application POSTLOAD reads/checks it at0x507d81 before event33. This links the
already audited mutable context byte to the callback, but does not establish all
writers or its full failure/cancellation contract. No setter/API/hook was added.
Exact-byte audit on the full pinned EXE PASS; report now explicitly marks
application_postload_event33_inside_callback=true and
event33_is_all_layers_success_barrier=false. Physical-world verification remains
false. Next: registration/order and all writers of the context flags, then
transaction-wide success/withdrawal and DATA/INIT lifetime evidence.


### Opt-in bounded registration catalogue

`inspect_runtime.py <pid> --output <new private.json> --save-postload-callbacks`
adds a one-shot private POSTLOAD catalogue. Sampling combinations are refused
before process access. Default inspection is unchanged. Complete pinned EXE/base
checks remain mandatory. It reads the signed ID lookup path in the service's
11-layer map, validates layer8/hash, vector bounds/ascending signed priority,
unique callback pointers/IDs, executable reader targets and the known Application
vtable/thunk. At most128 callbacks/256 capacity,600 reads/16KiB including closing
rereads; these are diagnostic budgets, not engine capacities. Foreign/mutating/
short/overlapping layouts return no partial callbacks. Roots close last.

All addresses/IDs/priorities/slots remain private; stdout adds status/count and
false execution/world proof flags only. Bracketed rereads do not exclude ABA or
acquire engine references. Catalogue order is the null-stream vector order;
non-null section execution follows serialized keys. Even Application being the
last vector entry would not prove the last executed callback/all-layers success.

Seven synthetic groups PASS (ordered/equal-class/empty vectors; invalid manager,
layer, method, tree, bounds, duplicates, priority, all observed-body mutations,
short reads, overlap, and one-shot CLI guard). Pinned insertion/lookup exact-byte
audit PASS; full Python132 PASS. Actual catalogue acceptance is recorded below.


### Actual catalogue and corrected layer hash offset

Private observer-only session20261203-115308-823, native4876562 (new SAVE call
hook disabled). The first menu inspection refused unknown_layer and returned no
partial callbacks. Review found a source-reader mistake: constructor0x11ca182
stores the layer name hash at+0x20, not word0. Corrected layer read is36bytes;
fixture word0 is now deliberately unrelated, and the exact constructor store is
pinned by audit. This was a real layout refusal, not an accepted catalogue.

Corrected menu and loaded inspections both returned three registrations with
identical catalogue contents: Application priority24 at slot0, followed by
priority31 and33. Ordinary Continue loaded the visually confirmed alley.
Two intro Escapes, DISPLAY2/windowed, audio watcher muted owned PID; no new game
hook/call/model/network test. Normal quit1609ms, child0/launcher0/profile0;
worker/audio errors empty. Raw pointers/IDs and JSON remain private.

The two following registration readers resolve statically to thunks0x471f00
(vtable0x18f4dc0) and0x4ec970 (vtable0x18f53a0). First forwards through0x44cbe0
to0x11352c0; second forwards to0x4ec7a0. Its context-layer8 jump-table entry leads
to0x4ec8d4, which may reset an index at owner+0x10, changes bytes+0x72/+0x73,
then can call0x4e3460 and forwards context to0x4aef40. These paths/thunks and the
constructor hash store pass exact-byte/full-EXE audit. Field semantics and full
handler lifetime are not established; do not name them checkpoint IDs or call
these functions. The priority vector does not establish actual non-null SAVE
section order. Next owning-source targets:0x11352c0 and0x4ec7a0/0x4aef40 plus
serialized callback-key order and final transaction outcome.


### Priority31 target can report success while skipping an object

Pinned target0x11352c0 uses context layer5/8 for its stream loops. Layer8's arm
at0x1135497 calls lookup0x111e8f0 with a serialized32-bit word. A null result
branches0x11354ed->0x1135536, skips that object's follow-up calls, continues the
remaining entries and reaches unconditional AL1 at0x1135548. Getter0x10e87c0
returns the manager from0x1abe67c. Class/word semantics and object lifetime remain
unverified; these are not identified as quest/checkpoint IDs. Exact-byte/full-EXE
audit PASS. No actual missing object or failure was observed in the game test.

This is another reason to avoid deriving physical restore agreement from the
callback's AL alone: a missing serialized target can be skipped without a false
return. Next: map those entries/lookup contract and distinguish optional/skipped
objects from required mission state before proposing a physical-world producer.


### Reuse the catalogue for INIT/DATA and other layers

`--save-layer-callbacks <0..10>` can be repeated for up to11 distinct layers in
one inspection/process handle. For example layer1/5 select INIT/DATA. Existing
`--save-postload-callbacks` remains compatible with layer8; selecting8 twice is
refused. Duplicate/out-of-range choices and all sampling combinations are rejected
before OpenProcess. The same bounded reader/hash/ID/vector/reread checks are
reused for each selected layer. Totals are bounded by11 times the per-layer
budget; observations across layers are not atomic or an execution trace.

Private output `layer_registrations` retains addresses/IDs/priorities; public
output contains only status/count/false execution/world flags. Ten focused test
groups cover all11 selections, compatibility, invalid selectors without memory
reads, and early CLI refusals. Full Python135 PASS; actual selection capture is recorded below.


### Actual all-layer catalogue acceptance

Inspection source f1853ff, native4876562 observer-only session20261203-121055-165.
All11 selections returned observed_registrations in menu and after Continue.
Counts for layers0..10: menu4/11/21/10/9/23/9/10/3/7/1 (108 total), loaded
4/11/21/10/9/25/9/10/3/7/1 (110 total). Only DATA/layer5 changed: two additions,
no removals. Every other catalogue matched. Known Application registrations
were0/1/4/8/9/10, QUEST_MANAGER2/3/6, datastore5, corroborating pinned source.
These are registrations, not a trace of execution or completed restoration.

New DATA targets are vtable0x18f4e84/read0x4d7e20/priority26 and
vtable0x195ae48/read0x882750/priority23. Initial read-only disassembly shows both
check layer5 and delegate through callback+0x0c to0x4d7df0 and0x882630. Their
class/fields/lifetime are not yet established; these initial targets have not
been added to the exact-byte audit. Next developer should pin and inspect them,
then inspect registration/removal lifetime and serialized data before proposing
any checkpoint or physical-world proof. Do not equate registration presence
with a loaded mission instance.

Alley/Vito/HUD visually confirmed. Mute ready before launch, two intro Escapes,
DISPLAY2/windowed. Native normal quit1563ms, child0/launcher0/profile0;
worker/audio errors empty. SAVE-call observation/model/network tests disabled.
Raw menu/loaded JSON stays private. Full Python135 passed before this capture;
no code changes after that test run. User then requested ending tests/publishing.

### Pinned DATA delegates and constructor registration

Follow-up exact-byte audit now covers both DATA vtable read slots, layer5 gates,
delegation and result propagation. Full pinned-EXE audit PASS; full Python135
PASS (17.107s). These are offline checks, with no new native runtime build or
gameplay acceptance. No game process was launched for this checkpoint.

Reader26 at0x4d7e20 takes the owner from callback+0x0c, calls0x4d7df0 and
preserves its AL across stream helper calls. The delegate reads an eight-bit
prefix and rejects values other than1 before calling0x4d7920. This is a checked
prefix, not yet a proven format-version contract. The inner reader consumes a
32-bit entry count, allocates entries and restores typed fields. In one branch,
lookup through the object at0x1abfe20 returns null at0x4d79f9. That branch clears
a local flag;0x4d7da7 then routes the unresolved entry to cleanup0x4d7c6f instead
of insertion. The loop continues at0x4d7c8f and the final path0x4d7cd4 returns
AL1. Therefore accepting the prefix and returning success still does not prove
every serialized entry survived restoration. Actual unresolved entries have not
been observed; their type, key semantics and required/optional status are unknown.

Reader23 at0x882750 delegates through callback+0x0c to0x882630. It stores a
32-bit stream result into owner+0xb4, then iterates the existing pointer vector
owner+0x44..+0x48 and calls each child's vtable+0x20. An empty vector returns
AL1; the first false child result returns AL0 immediately. The store and earlier
child calls precede that failure, with no rollback in this function. The word
at+0xb4 is NOT identified as a checkpoint/attempt ID; neither its uniqueness nor
its cross-load lifetime is established. No calls or writes to these owners are
introduced by the audit.

Constructor0x4e68d0 embeds callback26 at owner+0x24. It supplies priority26 to
the generic callback constructor, installs0x18f4e84, binds callback+0x0c to the
owner at0x4e6a2e and registers it in layer5 via0x11ca3a0. Constructor0x8d62c0
similarly embeds callback23 at owner+0x10, supplies priority23, installs0x195ae48,
binds the owner at0x8d63d8 and registers layer5 at0x8d63e5. Exact bytes for these
constructor segments also PASS. These relationships describe those constructor
paths only; generic callback construction alone does not register membership.

Next: follow unregister/destruction paths (including0x4d7620 for the first
owning class), then trace serialized fields and child contracts. Only after
that design bounded passive lifetime evidence across Continue/replay/menu.
Do not publish host mission events or enable guest apply from either AL,
constructor presence, vector size or owner+0xb4 alone.

### DATA owner binding and teardown checkpoint

Owning teardown0x4d7620 passes embedded callback owner+0x24 and layer5 to
0x11c9790 before calling content cleanup0x4af520; it resets the callback's table
later at0x4d76c6. The other owning teardown0x8916f0 passes owner+0x10/layer5 to
the same unregister routine at0x891711 before deleting vector children through
their virtual destructor. Exact-byte/full-EXE audit PASS for these segments.
Unregister has conditional early exits for an out-of-range layer, absent layer
or absent callback key; removal0x11c96e0 shrinks the priority vector and erases
the callback-key entry. It returns void. A call to unregister is neither a
checked-success result nor proof that every previously fetched callback is
quiescent. No detour, destructor call or game mutation is added.

New opt-in command option `--save-data-owners` requires
`--save-layer-callbacks 5`; the existing one-shot/no-sampling guards apply.
Without the option, catalogue output and memory-read coverage are unchanged.
The bounded reader recognizes only the two pinned DATA read tables, checks the
expected read method, callback+0x0c binding and constructor-specific embedding:
offset0x24 with parent table0x18f82ac, or offset0x10 with parent secondary table
0x195ae40 at+8 and self-binding at+0x0c. It reads only the owner prefix ending
before the embedded callback, not child objects, stream data or a whole owner.
It uses the same600-read/16KiB per-layer budget and closing reread checks.
Short reads, mismatched/null binding, unknown owner shape, changed reader or
visible mutation refuse the entire selected catalogue with no partial rows.

Private callback rows may contain `data_owner_binding` with owner candidate,
embedding offset and explicit false lifetime/checkpoint/world flags. Public
stdout still emits only counts/status and false execution/world flags. Unknown
DATA classes remain generic catalogue entries. Empty/absent known registrations
are not classified as errors or as proof of an unloaded world. Matching pointers
across snapshots do not establish persistent identity: allocator reuse/ABA,
read races and already borrowed references remain unresolved.

Validation:14 focused synthetic groups and full139 Python tests PASS (17.290s);
full pinned static audit PASS after the teardown additions. Cases include both
valid bindings, unchanged default read coverage, null/rebound owners, wrong
parent/table/reader, short reads and closing mutations at every extra address,
invalid API/CLI selection before memory access, budget and proof-flag checks.
No native runtime code changed; no new runtime build or game test was needed
for this offline/diagnostic stage. Actual owner binding captures are pending.

Next game batch, when resuming: obtain menu/Continue/replay/menu snapshots with
the new explicit option in an isolated, muted diagnostic session and compare
private bindings alongside existing load/epoch/quest evidence. Treat all of
that as lifetime candidates. Trace owner+0xb4 writers/serialized meanings and
child contracts before proposing an authority producer; mission apply stays
closed. No new two-PC or campaign acceptance is claimed by these tests.

### Actual owner binding batch and bounded comparison

Inspector49add80 / unchanged accepted native4876562, session20261203-192702-121:
menu -> Continue -> Replay Mission -> end mission/main menu -> Continue again.
All five catalogues returned observed_registrations. DATA counts23/25/25/23/25;
known bound owners0/2/2/0/2. Both owners retained their addresses across replay,
then disappeared from the catalogue at the main menu. After Continue again both
candidate addresses differed from the first Continue. All three load_started/
load_finished pairs were observed; log epochs0/1/2 occurred. Vito/alley/HUD
visually confirmed after each load, and main menu confirmed after ending mission.

This is a concrete counterexample to using the DATA owner pointer as a load
attempt identity: replay performed another load while both candidate addresses
were unchanged. Different addresses after main-menu reload likewise do not
prove canonical checkpoint identity or complete object lifetime. No callback
destructor execution was traced; only bounded registration/binding snapshots.

The game was windowed on DISPLAY2 with the owned audio watcher ready before
launch, two native intro Escapes and observed muted session. Native normal quit
1594ms, child0/launcher0/original_profile_changed_files0, worker/audio errors
empty. All owned game/worker/watcher processes ended. SAVE-call hook, visual
model/network paths disabled (zero SAVE/visual rows); no model lifetime or
network acceptance is claimed by this observer-only batch. Raw snapshots and
comparison report remain private.

Added `compare_data_owner_bindings(before, after)` for bounded offline checking
of these catalogue results. It returns address-free added/removed/same-address/
changed-address counts, with instance/checkpoint/world proof flags always false.
Keys are table plus serialized registration identifier candidates; they are not
canonical object IDs. Missing opt-in data for a known row is unavailable rather
than an absent registration. Partial catalogues, duplicate candidate keys, invalid
owner shapes/addresses or promoted proof flags yield unavailable with no counts.
It performs no memory reads or writes. The actual four adjacent transitions
were checked through this helper; direct first/second Continue comparison gives
two changed addresses. Focused17 groups/full142 Python PASS (17.204s), including
unchanged addresses without continuity claims and absent-vs-unavailable cases.

Next: trace actual serialized meanings/child contracts and possible candidate
state changes within one owner. Do not repeat this same batch merely to confirm
the unchanged-pointer counterexample. A host-issued attempt needs causal
evidence and explicit scope retirement; mission publication/apply remain closed.

### Bounded DATA23 state and child-reader catalogue

New explicit `--save-data-state` requires `--save-data-owners` and selected
layer5. Existing default catalogue and owner-only read coverage remain unchanged.
For the pinned DATA23 constructor binding only, it reads the opaque word+0xb4,
the pointer-vector header+0x44/+0x48/+0x4c, at most64 child pointers, each child's
table pointer and virtual read slot+0x20. Capacity is bounded256; null/unaligned/
reversed vectors, duplicate children, invalid tables, non-executable targets,
short reads, overlaps or visible closing mutation reject the entire catalogue.
All reads use the existing600-read/16KiB per-layer budget and closing rereads.
No child calls, child state dumps, acquired references or writes are introduced.
Private output retains candidates; public stdout still has only status/counts.
Word semantics and checkpoint/world flags stay false. Mutable memory/ABA races
remain possible; these are diagnostic snapshots, not safe persistent handles.

Pinned writer0x8825d0 serializes owner+0xb4 as32 bits and calls existing child
writer slots+0x1c; reader0x882630 stores the32-bit value and calls child slots
+0x20. Constructor initializes vector words and the opaque word to zero. These
exact-byte facts do not identify the word as a counter/seed/checkpoint. Full
pinned-EXE audit PASS.22 focused groups/full147 Python PASS (17.275s), including
default coverage, empty/over-budget vectors, aliases/duplicate/invalid children,
all extra-address short/changed reads, bounds, proof flags and pre-process CLI
refusal. Native runtime/build unchanged.

Actual observer-only session20261203-193523-088, unchanged native4876562:
Continue reached Vito/alley/HUD; new mode returned observed_registrations with
25 DATA callbacks, two constructor bindings and18 children/18 distinct tables.
The child tables resolve to eight distinct read targets. Eleven target0x841170,
whose pinned entire body is `AL=1; ret4` with no state restoration. This may be
intentional for those child types; it is not evidence of a game defect. It does
show why success/count alone cannot certify required story state. All18 read
slots and that stub now pass exact-byte audit. Seven non-stub targets are
0x892c30/0x893590/0x88bbc0/0x88bcf0/0x893600/0x88c140/0x861e60.
The first reads one bit and may call0x8929f0 before updating child+0x74; this
branch is pinned, but field/class/parent semantics remain unassigned.

The opaque word was nonzero. A second snapshot after guarded1500ms W input
matched the first word/child catalogue exactly; no mission-state transition or
word meaning is inferred from that. No pointer-replay batch was repeated.
DISPLAY2/windowed, mute ready before launch/session muted, two intro Escapes.
Normal quit1546ms; child0/launcher0/original profile changes0, worker/audio errors
empty. Raw snapshots stay private; SAVE hook/model/network paths disabled.
No shared mission/gameplay or two-PC acceptance is claimed.

Next: inspect the seven non-stub child read/write contracts and their owners,
then identify the opaque word's writers/meaning. Do not promote these aggregate
bindings, the unchanged word or successful no-op readers to mission authority.

Seven non-stub direct-read contracts and the first supported passive child-field
snapshot are now documented in [DATA_CHILD_CONTRACTS.md](DATA_CHILD_CONTRACTS.md).
149 Python tests/static audit PASS; actual field-group acceptance is recorded
there, without assigning field semantics or mission authority.
