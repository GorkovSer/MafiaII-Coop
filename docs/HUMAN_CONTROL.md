# Управление Human: команды движения и владение

Статический разбор установленного GOG EXE с SHA256, указанным в AGENTS.md.
Игра не запускалась, функций движка этот разбор не вызывает. Пользовательская
пауза тестов ради Cyberpunk сохраняется. Ни AI ownership, ни сетевое управление
движением этими результатами не подтверждены.

## Несовместимый пример из m2o-reborn

В upstream pedestrian.h для MoveDir выделяется 0x58 байт и вручную записывается
vtable **0x19661bc**. На нашем EXE это другая команда:

- slot 0 указывает на 0x953b80; этот deleting destructor вызывает обработку
  поля **this+0x78**, уже за пределами выделенных 0x58 байт;
- конструктор 0x953b30 тоже инициализирует поле +0x78;
- штатный путь 0x95ed6a выделяет для этого vtable **0x98** байт.

Не копировать эту комбинацию размера/vtable и последующий ручной delete.
Это подтверждённое несоответствие типов для нашего EXE, а не доказанный краш
upstream на всех поддерживаемых им изданиях.

Штатная MoveDir здесь имеет размер **0x58**, vtable **0x18f14b0**, deleting
destructor **0x42d3e0**. Это видно в двух независимых путях: создании команд
0x95b0f0 и инициализации игрока около 0x42fa7b. Не путать адрес 0x42d3e0
с функциями очереди в диапазоне 0x94d3xx.

## Найденный штатный путь создания

Кандидат 0x95b0f0 принимает Human в ECX и два аргумента стека:
`out_ref` (адрес четырёхбайтового intrusive smart pointer), затем тип команды.
Возвращает адрес `out_ref`, очищает восемь байт аргументов. Это не функция,
которая возвращает сырой Command в EAX.

Тип 1 выделяет MoveDir 0x58, задаёт правильный vtable, нулевой refcount +4
и часть исходных полей, создаёт временную ссылку, вызывает AddCommand,
затем конструирует дополнительную ссылку в out_ref. Тип 0 создаёт Stand 0x20.
Другие типы в этом пути не создаются.

**Не включено в observer:** фактический вызов и ошибка выделения ещё не проверены.
В видимом пути null allocation всё равно доходит до AddCommand с null-командой,
а type-1 initializer её разыменовывает. Этот путь нельзя объявлять безопасным
при отказе памяти. Также до вызова нужно проверить свободный слот очереди.

## Ссылки и ABI AddCommand

0x94d400 — thiscall, два аргумента и ret 8. Для type 1 jump table ведёт
в 0x94d428, далее initializer 0x936fb0 и insertion 0x94d320.
Последний через 0x429a30 сохраняет **удерживаемую ссылку**, а в конце AddCommand
0x422db0 уничтожает ссылку аргумента. Представление аргумента в стеке выглядит
как указатель, но его передача имеет семантику smart pointer по значению.

0x4237b0 увеличивает Command+4; 0x422db0 уменьшает его, при нуле вызывает
`vtable[0](1)`. Assignment 0x429a30 сначала удерживает новый объект, затем
отпускает старый, включая deleting destructor при нуле.

Ожидаемый баланс штатного успешного CreateSimpleCommand: новый refcount 0,
временный аргумент +1, очередь +1, уничтожение аргумента -1, out_ref +1:
**одна ссылка очереди и одна ссылка вызывающего**. Это статически выведенный
баланс; наблюдение счётчиков и проверка очистки в игре ещё впереди.
Не освобождать raw Command через delete/Free после engine cleanup.
Живой refcount также не доказывает, что команда всё ещё стоит в очереди.

## Очередь — не массив приоритетов для ручной записи

Из инициализации 0x916e30, insertion 0x94d320 и удаления 0x94d390 следует:

| Поле Human | Назначение в разобранном коде |
| --- | --- |
| +0x138 + slot*8 | Удерживаемый указатель команды, 8 слотов |
| +0x13c + slot*8 | Индекс следующего слота в связном списке |
| +0x178 + queue*4 | Головы пяти очередей |
| +0x18c | Голова списка свободных слотов |

В начале ссылки свободных слотов идут 0→1→…→7→-1, free_head=0,
головы очередей равны -1. Insertion снимает свободный слот, дописывает его
в хвост нужной очереди и ставит бит 0x400 в Command+0x0c.
Removal очищает ссылку и возвращает слот в свободный список.

Имя SDK `m_iNextCommand` для +0x18c вводит в заблуждение. Прямая запись 1
в +0x18c и `m_aCommandsArray[1].m_pCommand` из upstream обходит и повреждает
владение/связи. Не использовать её для выбора текущей команды.
Перед будущим enqueue проверять диапазоны -1/0..7, отсутствие циклов/пересечений,
правильный free_head и наличие свободного слота. Проверять registry identity
Human и выполнять движковые изменения только на его игровом callback.

Initializer MoveDir задаёт type 1 в младшем байте +0x0c, descriptor +8,
несколько defaults и маски старших битов +0x50. +0x50 не просто независимый
байт скорости: старшие биты используются отдельно. Сетевой адаптер должен
менять только подтверждённые поля, не обнулять весь DWORD по имени из SDK.

## Воспроизведение статического разбора

```powershell
python scripts/audit_human_commands.py '<game>/pc/mafia2.exe' --output work/human-commands.json
```

Скрипт сначала сверяет полный SHA256, затем ограниченные участки PE с точными
байтами. Он не публикует бинарник/дамп и всегда оставляет
`runtime_control_verified=false`, `ai_ownership_verified=false` и
`allocation_failure_recovery_verified=false`.

## Нативная проверка очереди перед будущим управлением

Добавлены `src/game/command_queue.c/h` и `CoopReadCommandQueue`. Читатель требует
от вызывающего проверенного registry handle, нужную сборку EXE и игровой поток.
Он сам не разрешает движковые вызовы. Его ограниченный снимок +0x138..+0x190
проверяет все индексы, достижимость восьми слотов ровно в одном из шести списков
(пять очередей и free list), отсутствие циклов/пересечений/потерянных слотов.
Свободный слот должен иметь null reference; занятый — читаемый выровненный
Command header с положительным signed refcount и выставленным engine битом 0x400.
Ненулевой выровненный vtable здесь не доказывает класс/исполняемость его методов.

После чтения headers исходные 0x58 байт читаются снова; изменение означает
отдельный неуспех. Это обнаружение изменения, а не атомарный снимок или
разрешение читать/менять команды с network thread. При любом неуспехе выходной
снимок остаётся нулевым, его указатели/счётчики использовать нельзя.

Дополнительно читается отдельная удерживаемая ссылка Human+0x1a0 и её header.
Она может существовать вне очередей с уже очищенным битом 0x400 — это не ошибка
топологии. `retained_is_queued` сообщает только наличие того же указателя среди
занятых слотов, а не факт текущего исполнения. Ссылка +0x1a0 тоже перечитывается
для обнаружения изменения. Прочитанный положительный refcount не даёт читателю
владение этой ссылкой и права позднее использовать сохранённый указатель.

Статусы: 0 unreadable, 1 corrupt topology, 2 bad reference/header,
3 changed snapshot, 4 valid layout. **Valid с free_count=0 означает заполненную
очередь**, а не возможность вставки. Проверка не определяет владение AI,
не отменяет чужие команды и не доказывает, что допустим конкретный enqueue.

В существующий явно включаемый `-TestHuman` добавлены только наблюдения очереди
после активации и спустя пять секунд: `command_queue_status`, а при valid —
число свободных/занятых слотов. Перед ними заново разрешается GUID Human.
Теперь также записываются наличие retained reference, её присутствие в очередях
и наблюдаемый dispatch skip flag; адреса в этих строках не выводятся.
Новых вызовов команд/изменений очереди нет; сетевое управление не включено.

Полная pinned сборка прошла с warnings-as-errors. Fixture `test_command_queue.c`
написан и скомпилирован, но **не исполнен** из-за пользовательской паузы тестов.
Проверки предполагают пустую/полную очередь, циклы, пересечения, orphan slots,
неверные индексы/ссылки, нечитаемую память и изменившийся снимок. Это план
проверок, не утверждение об их прохождении. Игровых результатов этой версии нет.

## Диспетчер, завершение и отдельная ссылка на движение

Human vtable+0xc8 указывает на 0x9818a0. Он вызывает 0x94d9a0 с float-аргументом,
если Human+0x20 не содержит 0x200000. Этот бит пропускает также соседний вызов
работы с физикой; его нельзя объявлять способом «выключить только AI».

0x94d9a0 делает два прохода по пяти очередям. В первом он вызывает функцию из
Command descriptor+0 через Human+descriptor[+4], если нет флага 0x200 в +0x0c;
для очереди 0 передаёт ранее удерживаемую ссылку +0x1a0. Флаг 0x800 прекращает
дальнейший проход текущей цепочки. Это подтверждённые ветвления; полную семантику
флагов и правил AI-приоритета ещё нужно разбирать.

Во втором проходе вызывается descriptor+8 с Human adjustment из descriptor+0xc,
командой и float-аргументом. False приводит к снятию головы, очистке 0x400,
отпусканию ссылки очереди и возврату слота в free list. True для очереди 0
сохраняет дополнительную ссылку в **Human+0x1a0** через intrusive assignment.
Getter 0x94d540 читает голову очереди 0; он не читает эту отдельную ссылку.

Кандидат ClearMove 0x94d8d0 отмечает команды очереди 0 битом 0x100,
вызывает доступный descriptor callback+0x10 через adjustment+0x14, снимает
ссылки/возвращает слоты и вызывает physics vtable+0x14. Он **не очищает +0x1a0**.
Общий ClearCommands 0x94d6b0 очищает эту ссылку при ненулевом первом аргументе;
дополнительные ветви влияют и на физические callback handles.
Эти функции пока не вызываются новым кодом.

Следовательно, нельзя приравнивать «ссылки нет в очереди», «команда уничтожена»,
«физическое движение остановилось» и «AI потерял управление». Для disconnect,
паузы и unload будущего remote adapter нужны отдельные проверки этих состояний.
Отключение AI, вызовы остановки и фактический эффект в игре пока не подтверждены.

SDK `C_AIController::NewCommand(void*)` (0xf9f880) также не является альтернативой
для передачи сырого MoveDir: в разобранной ветви он читает два слова аргумента
и разыменовывает второе как адрес отдельного счётчика. У MoveDir второе слово —
сам числовой intrusive refcount. Передача raw Command под этой void*-сигнатурой
не соответствует машинному контракту. Точный тип AI payload/владение им и способ
отмены AI-задач ещё не установлены.

Следующий шаг без игровых тестов: разобрать источники AI/скриптовых команд,
владение ими и правила прерывания. После разрешения тестов нужны проверки создания,
движения/остановки, отмены AI-команд, удержания/отпускания ссылок и unload.
Обычный SetPosition и существующий локальный Human ещё не дают управляемого
сетевого аватара или совместного прохождения сюжетной миссии.

## Контроллер удалённого актёра (2026-11-21, только сборка)

Добавлены `remote_actor.c/.h`: контроллер жизненного цикла и ограниченных
запросов движения с интерфейсом игрового backend. Он скомпилирован в observer,
но не подключён к callback игры; конкретного движкового backend пока нет.
Это подготовленный контроллер, не работающий второй персонаж.

Вызывающий обязан получать снимок через `CoopNetworkReadRemoteWorld` на игровом
потоке. Контроллер дополнительно проверяет свежесть/active/world_authorized.
Без полного backend не вызывается ничего. Изменение session, connection,
world generation, epoch или player ID сначала прекращает использование старого
актёра. При потере данных происходит остановка, однократное начало удаления
и ожидание подтверждённого отсутствия в registry. До подтверждения новый актёр
не создаётся. Нельзя сбрасывать контроллер с живым handle ради обхода удаления.

Backend хранит ссылки движка самостоятельно и обязан проверять SHA, поток,
registry identity и исключённое AI-управление перед каждым доступом. `create`
возвращает либо ровно один owned handle, либо 0 без оставленных ресурсов.
`stop` должен быть повторяемым; отказ сохраняет handle и блокирует дальнейшее
движение/удаление. `begin_remove` возвращает успех только когда запрос принят;
после этого контроллер не повторяет Release. `removed` подтверждает отсутствие
именно исходного GUID, не просто исполнение Release или исчезновение из камеры.

Управляющий запрос — XY-скорость в единицах координат мира за секунду, не сырые
поля MoveDir. Пока выбраны предел 4 и пропорциональное сближение; это политика,
которую ещё нужно настроить в игре. Зона остановки 0.10, повторного движения
0.20; расстояние больше 20 по XY или 3 по Z останавливает сближение без телепорта.
Значения не объявляются подтверждёнными игровыми скоростями или pathfinding.
Неудачные создания ограничены интервалом 500 мс. Отказ backend не является
успешной остановкой физики, а статус MOVING означает принятие запроса backend.

Дополнительно найден статический initializer descriptor MoveDir 0xef5ad0:
он устанавливает start=0x9807a0 и tick=0x937050, с нулевыми adjustments,
в BSS по 0x1cbebb0. Поэтому этот descriptor нельзя читать из raw PE как
готовую таблицу. Tick получает command из стека, переносит +0x28/+0x2c
в физическую запись +0x14/+0x18, младший байт +0x50 в +0x54 и +0x3c в +0x48.
В ветви без объекта +0x48 вектор +0x30/+0x34 переносится в +0x24/+0x28.
Биты 0x300 в DWORD +0x50 имеют собственные переходы и не являются скоростью.
Эти участки добавлены в pinned exact-byte audit, он совпал с установленным EXE.
Полные условия physics/AI, остановки и успешный native adapter ещё не проверены.

Fixture с собственными callback данными написан и скомпилирован: отказ без
world agreement, предел скорости, гистерезис, отсутствие автоматического warp,
смена мира, задержанное удаление без повторного Release, отказ остановки,
невалидные/просроченные данные и интервал повторного создания. Он не исполнен.
Игра, сетевые сессии и тестовые программы в этом этапе не запускались.

## Кандидат нативного владельца MoveDir (2026-11-21)

`move_command.c/.h` добавляет реальные x86 bindings allocator, intrusive ref,
initializer, AddCommand и ClearMove. Он включён в сборку observer, но ни один
игровой callback его не вызывает. Конкретный backend удалённого актёра пока
не подключён; это не подтверждение работающего сетевого движения.

Перед каждым действием требуется guard вызывающего backend: полный pinned SHA,
правильная база/игровой поток и registry identity исходного Human. Для EDIT
также нужны свежий `CoopNetworkReadRemoteWorld` и подтверждённое исключение AI
из управления движением. Для CLEANUP/RELEASE отзыв сетевого разрешения не должен
блокировать очистку; RELEASE может отпускать свою ссылку после удаления Human,
без разыменования его устаревшего адреса. Отсутствующий guard всё запрещает.
Дополнительно сверяются короткие ABI signatures и runtime descriptor.

Создание выполняет ограниченную проверку топологии, свободного слота, пустой
очереди 0 и отсутствия retained movement reference, затем вызывает allocator
0x401830 отдельно. Null не передаётся в AddCommand. Память размера 0x58
обнуляется и получает правильный vtable 0x18f14b0; constructor ref 0x429a10
создаёт ровно одну ссылку владельца. Native initializer 0x936fb0 выполняется
перед повторной проверкой полномочий/очереди. AddCommand затем повторяет свой
штатный initializer до вставки. Дополнительная временная ссылка передаётся
через стек и расходуется AddCommand; локальная C-переменная после этого лишь
обнуляется без второго release. Занятая очередь/free-list напрямую не меняются.

Нулевая инициализация reserved storage и весь новый путь ещё не приняты в игре.
Allocator перенаправляет запрос через global 0x1ad1abc / vtable+8: полная
семантика его отказа, исключений и OOM не установлена. Null guard не означает
проверенную обработку любого отказа памяти. INCOMPLETE может оставить owned
reference: нельзя терять owner/reset или пытаться уничтожить объект вручную.

Обновление требует, чтобы в очереди движения была только наша команда,
с правильным header/descriptor/refcount, битом очереди и без cancellation.
Оно принимает конечные ограниченные XY-векторы, multiplier 0..1 и byte mode
0..4; это ограничение API кандидата, не игровая приёмка значений SDK. Пишутся
только +0x28/+0x30, +0x3c и младший byte +0x50; высокие control bits сохраняются.
Не передавать сюда velocity контроллера как готовый native mode/vector без
отдельного проверенного преобразования.

Cancel вызывает ClearMove только для своей единственной команды очереди 0
и возвращает CANCEL_REQUESTED. Это не STOPPED: retained +0x1a0, physics и AI
должны быть проверены отдельно. Release снимает ровно caller reference через
0x422db0, не объявляет команду уничтоженной и не очищает borrowed retained ref.
Owner pointer сбрасывается до release для защиты от повторного входа.

Полная pinned сборка с warnings-as-errors прошла в build/native-move.
Read-only exact-byte audit подтвердил allocator dispatch/ref constructor/clear.
Просмотр сгенерированного PE показал thiscall ECX=Human, две stack words
type=1/reference для AddCommand и callee cleanup без добавочного caller pop.
Это проверка скомпилированного ABI, не исполнения native функций. Игра, тесты,
live memory, сеть и ввод не запускались. Следующие обязательные проверки после
возобновления тестов: null allocation/неполная вставка, фактический баланс refs,
AI exclusion, движение, отмена, retained reference, physical stop и unload.
# AI controller lifetime and update path (2026-11-21, static only)

The pinned EXE contradicts interpreting the early null store to Human+0xa8
as an AI-free actor. Base constructor 0x998cb0 allocates a 0x714 component
block; 0x998f0b calls controller constructor 0x995f20 with `(Human, -1, 0)`.
At 0x998f20 the returned pointer replaces Human+0xa8; the component cursor
advances by 0x184. This is a reserved span, not a separately observed allocation
or a portable C++ sizeof. Constructor 0x995f20 calls base 0xfacb50, installs
vtable 0x1967228 and constructs an embedded component at controller+0x44.
Base construction stores the Human owner at controller+8.

Preparation 0x99f390 loads Human+0x80 and calls 0x99f0a0 on Human+0xa8.
The update function at 0x99a890 unconditionally loads Human+0xa8, adds 0x44
and calls 0x999b80 with the frame float. That embedded update calls 0x955ee0
before its later type-0x10 branch; skipping only that branch would not prove
that all AI work stopped. Its Human back-pointer is at embedded+0xa0
(controller+0xe4), separate from the base controller+8 owner.

Teardown 0x985840 loads Human+0xa8 and invokes vtable slot 0 with argument 0
without a null check, then zeroes the pointer. Therefore pointer replacement,
manual freeing and nulling are not viable AI-disable policies. The native
controller has its own lifecycle, unlike intrusive MoveDir references.
Vtable+0x14 points to 0x99d860, which performs multiple subsystem calls and
calls 0x99d150 on controller+0x44. Its meaning and reactivation contract remain
unverified; do not call it as a guessed pause/disable operation.

These sites are exact-byte checked by scripts/audit_human_commands.py against
the full EXE SHA. No AI suppression is implemented or accepted. The next trace
must establish controller registration/update eligibility and a reversible
native ownership policy that preserves physics, command dispatch and teardown.
Human+0x20 bit 0x200000 still cannot serve as an AI-only switch. The current
MoveDir EDIT guard must remain closed until exclusive movement ownership is
proved; the world-identity gate is independently still required.

# Native owner callback reentry (2026-11-21, compile only)

All four MoveDir owner operations now acquire a per-owner `busy` barrier before
any guard or native call and clear it on normal return, including refusal and
INCOMPLETE. A recursive operation on that owner returns REFUSED without calling
its guard or changing identity/reference fields. This covers allocator reentry
before the first ref is assigned, guard callbacks during any operation, and
destructor reentry after release has cleared the caller-owned ref. Previously
the zero-command check alone left those creation/release intervals open.

This is a same-game-thread reentry barrier, not cross-thread synchronization.
Callers must still serialize calls on the verified game thread, preserve live
owners, and never mutate/reset the owner from a callback. Exceptions/nonlocal
unwinding through a native call have no recovery contract yet. The barrier
does not establish AI exclusion, stop, reference balance or game ABI acceptance.

tests/test_move_reentry.c compiles with the production implementation and uses
only refusing guards: it attempts all four recursive operations from each outer
operation's guard and checks unchanged owner fields and subsequent barrier
release. No engine call should be reached by that scenario. It is wired into
test-probe.ps1 for after the hold; it has NOT been executed.

# Controller activation and diagnostic reader (2026-11-21, compile/static only)

Activation 0x1192170 reaches Human vtable+0x18 -> 0x981660. That calls
0x94be10, whose 0x94be45 path calls controller vtable+0x10 -> 0x9960b0.
The paired Human vtable+0x1c -> 0x987220 deactivates physics through its slot+8
and calls 0x985910, which invokes controller vtable+0x14 -> 0x99d860.
This identifies lifecycle context for that controller operation, not a safe
standalone pause/resume contract. Do not deactivate the whole Human to stop AI:
the remote player's physical movement needs to remain active.

Another rejected shortcut: SDK ScriptSetControlStyleStr at 0x91de50 follows
the Human's vtable+0x170. For concrete Human vtable 0x1967058 that slot is
0x91aac0 (`xor al,al; ret 4`). It is a stub, not a controller ownership switch.
Other classes/EXEs may differ; no SDK name overrides this pinned evidence.

src/game/human_ai.c implements a read-only controller snapshot for this exact
Human class. It validates the full requested GUID/type, Human/controller
vtables, both Human back-pointers, address bounds and repeated relevant state.
Output is cleared on refusal. The caller must first establish registry identity,
game thread and full EXE hash; repeated reads do not pin an engine lifetime.
No reference is retained. agent is the raw controller+0xc pointer; mode_flags
is the raw byte at +0x170. Neither a zero agent nor any flag value proves AI
disabled, physical stop, registration absence or exclusive movement ownership.

Only opt-in -TestHuman records this snapshot after Setup, after activation and
before release. No default observer/remote actor path calls it. No AI or command
field is changed by the reader. Full pinned build and extended byte audit passed;
reader statuses and these lifecycle observations still need in-game acceptance
after the user resumes tests. Remote movement/world gates remain closed.
