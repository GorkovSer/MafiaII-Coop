# Исследование ID сюжетного мира

Текущий статус: **источник текущей миссии/checkpoint для сети не подтверждён**.
Локальная epoch, последняя запись на диске и совпадение каталога ресурсов не
заменяют согласованный идентификатор сюжетного состояния двух клиентов.

## Отвергнутые интерпретации

- GameBase +0x0c — уже исследованный буфер запроса StartGame. Он может быть
  пуст во время миссии и не должен становиться текущим ID.
- Четыре строковых поля CGame +0x0c/+0x10/+0x14/+0x18 — корни ресурсов карты,
  а не имя главы. На pinned GOG image CGame vtable slot +0x14 указывает на
  0x5cd760. Этот Open форматирует `/games/%s.bin` и загружает буфер в +0x2c.
  Ветка 0x5c90db..0x5c911d парсера 0x5c9090 сохраняет указатели на четыре
  последовательные NUL-строки chunk 0xe001 в эти поля.
- Локально проверенный FirstCity game-map из tables.sds имеет GMP version 6:
  четыре строки задают корни City/Shops/Traffic/Cars. Другой menu game-map
  содержит четыре корня `/`. Это не доказательство текущего номера главы.
- PLAYING_CHAPTER в 0x44cf40 — строковое имя режима, преобразуемое в константу
  **0**, а не номер текущей главы. Остальные ветви того же преобразования:
  MAIN_MENU=1, IDLE_GAME=2, PAUSED_GAME=3, PLAYING=4,
  BROWSING_FAMILY_ALBUM=5, END_LIST=7. Вызов 0x454005 передаёт результат через
  singleton 0x1bdc434 в 0x18718f0. Этот режим не различает две сюжетные главы
  и не может служить сетевым world ID. Назначение внешнего потребителя отдельно
  не установлено; не называть его API конкретной платформы без доказательства.

## Следующий кандидат: save/load-интерфейс

0xb2d230 возвращает **адрес объекта** 0x1cc395c, а не указатель, хранящийся по
этому адресу. Метод 0xb2c690 возвращает DWORD из this+0x68. Прямой вызов в
0xb4058f..0xb40594 использует именно этот interface address. Возвращённое
значение передаётся другому интерфейсу, связанному со штатным save/load-путём.
Точное значение, свежесть после загрузки и принадлежность checkpoint пока не
доказаны. У соседнего основного объекта другой this; не переносить offsets
между ним и interface subobject без проверки adjustor/call site.

В данном случае interface находится в main+4: candidate interface+0x68 — это
main+0x6c, абсолютный адрес 0x1cc39c4. Ветка 0xb2c9dd обнуляет **main+0x68**,
а не candidate. Вызов 0xb2cc30 передаёт в этот метод main this=0x1cc3958.
Следовательно, эта ветка не доказывает сброс candidate при завершении операции.
Функция 0xb2c220 записывает аргумент в this+0x6c, но её вызывающий контекст и
семантика аргумента пока не установлены; один offset не доказывает current ID.

Найден другой, прямой writer candidate: операция с vtable 0x1973444 вызывает
0xb407f0. При локальном state +0x0c=0, byte +4=0 и ненулевом +8 ветка
0xb40828..0xb40835 копирует +8 в абсолютный адрес 0x1cc39c4. **Запись происходит
до проверки результата работы с данными SAVE**, а не по её успешному окончанию.
Далее 0xb40850..0xb40865 вызывает interface 0x1ac0c48 slot +0x0c с ID и
строкой SAVE. При одном результате операция сбрасывается, при другом создаётся
следующая операция через 0xb3f770. Эта запись candidate уже выполнена на обоих
путях; возвращаемый AL этих обработчиков не подтверждает загрузку мира.

Статически прослежен и обратный переход: 0xb3f770 ставит vtable 0x19740d8,
её slot +8 ведёт в 0xb2ce40. При локальном state +0x0c=0x10 последняя создаёт
новую operation 0x1973444, копируя сохранённые ID/byte и обнуляя её local state.
Это state machine работы с сохранением; значения её локального state нельзя
объявлять номером главы/checkpoint. Семантика результата SAVE, дальнейшее
восстановление мира, другие writers и срок сохранения candidate требуют разбора.

Поэтому read-only отчёт явно помечает `candidate_may_precede_completion=true`.
Равенство candidate каталогу или выбранному сейву допускается до завершения
операции и никогда не должно открывать сетевой world handshake.

Воспроизводимый read-only аудит файла:

```powershell
python scripts/audit_story_identity.py '<path-to-mafia2.exe>'
```

Он требует точный полный SHA256 и сверяет ограниченные инструкции/строки
перечисленных ветвей, getter, call site и соседнего clear. Не запускает игру,
не читает живую память и не вызывает game API. В отчёте всегда остаются false
для candidate meaning/lifetime и world_identity_verified: совпадение байтов
не устанавливает текущую главу или checkpoint.

## Запрос штатного Continue — отдельное наблюдение

Цепочка статически прослежена до операции загрузки. Конструктор 0xb66690
ставит interface vtable 0x1974668 в main+4. Её slot +0x30 указывает на
0xb2d020; именно slot +0x30 вызывает 0x450ca3..0x450cac с аргументами
save ID и load mode. Wrapper передаёт mode в 0xb2c740: тот записывает его
в interface+0x64 (main+0x68) и ставит phase=8 в interface+0x18.
Затем wrapper выделяет 12-байтовую operation с vtable 0x197343c и сохраняет
save ID в operation+8. Через 0xb2c9c0 указатель попадает в main+0x10/+0x14.
Таким образом, соседнее поле main+0x68 на этом пути — режим запроса загрузки,
а не подтверждённый номер главы или ID сохранения.

`inspect_story` добавляет отдельный `load_request`. Он проверяет известную
interface vtable, читаемые поля, выравнивание/границы operation, точную operation
vtable, phase=8, mode 0..2 и положительный signed save ID. Повторное чтение
отклоняет видимые изменения объекта/указателя/полей. Оно не делает снимок
атомарным, не удерживает объект и не исключает ABA. Это только внешняя
диагностика без вызовов игры; payload неизвестного типа не интерпретируется.

ID и mode попадают только в частный отчёт inspect_runtime. Публичный вывод
содержит status и **loaded_world_verified=false**. Отсутствие операции,
совпадение ID с каталогом, phase=8 или её byte +4 не подтверждают завершение
загрузки. Никакая из этих величин пока не передаётся в сетевой протокол.
Нужно отдельно найти и проверить подтверждение текущего mission/checkpoint.

Статический разбор 2026-12-03 продолжил цепочку за запросом:
update `0xb40570` и его owner `0xb6a7b7` показывают, что AL update
не проверяется владельцем; нулевой результат SAVE reader может поставить
следующую операцию и вернуть AL=1. Продолжения и их callback, включая
очистку pending, закреплены audit. Карта и границы: [SAVE_RESTORE.md](SAVE_RESTORE.md).
`load_operation_return_is_world_ready` и `load_operation_absence_is_world_ready`
в отчёте остаются false. Это не новый источник world authority.

`story_audit.inspect_load_chain` добавляет в частный `inspect_runtime`/story
trace классификацию **current и pending**, включая их несовпадение во время
замены. Только шесть проверенных vtable: request, followup_select, SAVE writer,
два service_wait и cleanup. Читаются точные object budgets4..32bytes; для двух
service_wait доступен лишь локальный state0..3. Все остальные payload, ID,
handle и process pointers не выдаются. Неизвестный тип не разыменовывается
дальше первых4bytes; unknown/short/changed очищает обе классификации.

Проверяются interface и оба operation pointers до/после, bodies читаются
повторно; общий предел12 read callbacks/160bytes. Один и тот же current/pending
не читается как два разных объекта. Даже no_operation перепроверяет header.
Это не атомарность/ABA-защита/удержание engine reference и не game-ready.
В публичном выводе остаются только status/loaded_world_verified=false.
Full EXE hash/process handle проверяет вызывающий inspect_runtime.

Synthetic10 groups PASS: шесть layouts, различающиеся/совпадающие pointers,
все local states, short reads, unknown payload, header/body/vtable mutations,
переполнение/выравнивание и отказ без частичных результатов. Предыдущий
story fixture и full95 Python tests PASS. Первая ограниченная игровая проверка
описана ниже; native DLL/протокол и сетевые полномочия не менялись.

### 2026-12-03 — первый реальный load-chain trace

Session20261203-101258-684: существующий nativebd046a9 observer и новый Python
reader; отдельный профиль, windowed/DISPLAY2, audio watcher готов до запуска,
mute подтверждён для exact owned PID. Два native Escape пропустили intro,
обычный путь Enter остановлен на load_started (4keys/1453ms), player telemetry
через2878ms; один снимок подтвердил Вито в переулке и цель отправиться к Джо.

Пассивный trace30s/20ms: **1451 samples,7 retained, stop=duration**.
Observed chain load_request/current=pending на20.63ms, снова no_operation
на41.26ms; следующий наблюдавшийся request на1339.21ms, no_operation на2494.79ms.
Не приписывать первый короткий интервал конкретному меню-действию.
Все loaded_world_verified=false. Service-wait/followup/cleanup в выборку
не попали: synthetic coverage шести layouts не стала их игровой приёмкой.
20ms sampling может пропускать короткие операции; это не owner-thread capture.

Штатный выход1672ms; child_exit_code=0, launcher_exit=0,
original_profile_changed_files=0; worker/audio stderr пусты, игр не осталось.
Observer-only run, новых avatar models не создавалось. Полный JSON/private
trace и журналы остались в локальной сессии. Это acceptance чтения request /
отсутствия операции в одной игре, не checkpoint proof и не campaign support.

## Ограничение обработчика Game Restore

Статически проверена регистрация CGame в 0x5c9e8b..0x5c9eb8: accessor
0x1167210 возвращает manager из 0x1abe8bc, AddAction slot +0x1c получает
event=19, priority=500, object из 0x1abfe14 и callback 0x5977a0.
Callback — thunk `jmp [vtable+0x30]`. В устанавливаемой для CGame таблице
0x190af18 этот slot указывает на 0x58a740: единственная инструкция `ret 4`.
Таблица также содержит ранее исследованный Open 0x5cd760 в slot +0x14;
установка её указателя в конструкторе проверена в 0x5c21dd.

Этот конкретный обработчик не читает контекст, не восстанавливает поля и не
публикует mission/checkpoint. Не пытаться получить ID через вызов этого thunk
или объявлять контекст указателем на строку/номер главы. Это не доказывает,
что другие модули не обрабатывают Game Restore, и не определяет producer или
тип payload события. Нынешний observer вправе фиксировать сам факт события;
для world identity нужен другой проверенный источник. Следующий путь разбора —
конкретный SAVE data consumer за interface 0x1ac0c48 и его restore callbacks.

Продолжение разбора этого consumer, таблица слоёв и путь их read callbacks
записаны в [SAVE_RESTORE.md](SAVE_RESTORE.md). Найден dispatcher, но конкретные
обработчики сюжетных данных и current world identity ещё не установлены.

Позднее статически прослежены Application callback 0x507b30 и сохраняемые/
восстанавливаемые script variables `missionNumber`/`missionPart`; см. последний
раздел SAVE_RESTORE.md. Внешняя диагностика теперь читает эту пару отдельно от
ID save request. Связь с реальной главой/checkpoint и свежесть ещё не проверены;
это кандидат, не готовый сетевой идентификатор.

`scripts/inspect_runtime.py` теперь записывает значение этого поля и его
совпадение с уже прочитанными ID каталога сохранений в частный отчёт. Это только
**кандидат**; совпадение не включает сетевую синхронизацию и не устанавливает
identity_verified. В консоль выводятся только флаги и статус проверки, без
самого значения, указателей и строк ресурсов.

Для полей карты проверяются open-bit CGame, GMP magic/version/chunk, размер до
4096 байт, четыре точных указателя внутрь payload, NUL-окончания и ASCII-корни.
Старые/нечитаемые/несовпадающие поля не интерпретируются как готовая карта.
Все чтения выполняются снаружи процесса только после существующей проверки
полного EXE SHA256. Никаких game API calls, инъекции или записей в память.

## Что ещё нужно проверить

Статический разбор главы 3 различает номер части, ID сюжетного события и слот
сохранения; подробности в [SCRIPT_CHECKPOINTS.md](SCRIPT_CHECKPOINTS.md).
Уникальность пары missionNumber/missionPart для checkpoint не установлена.

1. Снять candidate до загрузки, после штатного меню-запуска, после checkpoint,
   после провала/восстановления, в другой главе и после возврата в меню.
2. Сопоставить динамику с реальным mission/checkpoint и native save/load-кодом;
   исключить pending request, stale value и общий для нескольких глав game-map.
3. Только после этого определить сетевой world ID и host transition generation,
   а затем реализовать подтверждение совпадения обоими игровыми клиентами.

Действующий способ ввода и загрузки описан в [GAME_UI.md](GAME_UI.md).
Пользователь вновь разрешил тесты 29 ноября. Игровые проверки проводить только
в окне на DISPLAY2 с работающим watchdog отключения звука и изолированным профилем.
Тест story_audit использует искусственную память только для
проверки границ чтения; он не является вторым клиентом или приёмкой миссии.

## 2026-11-29 — C-reader для будущего owner-thread наблюдения

`CoopObserveQuest` в `src/game/quest_observation.c/h` принимает callback чтения
и candidate lookup key, возвращает parent key/kind/raw state и максимум32
children с slot/text/raw state/opaque name words. Process pointers не выдаются.
Код ещё не вызван observer/DLL/session и не меняет live mission protocol.

Верификация охватывает pinned manager tables/save-kind/owner, один map path
с unsigned descending bounds/parent links/cycles/count budget128, object
table/key, vector begin/end/capacity и child table/parent/duplicate pointers.
Повторяются children, array, vector, parent, path, sentinel и root. Видимый
conflict очищает весь result. Missing key также повторно проверяет path/root.
Это не полная валидация map, не snapshot atomicity, не ABA/reference protection.
Диагностические budgets не являются engine capacities. Caller отвечает за
полный EXE hash и lifetime read callback. Unknown state остаётся raw word;
parent/child enums различны. Duplicate text/name допускаются, slots непостоянны.

Synthetic C fixture прошла O0/O2 Werror: owner/layout/path, unsigned high/zero
keys, empty/missing/cyclic trees, vector/budgets/bounds, foreign/duplicate child,
повторяющийся текст/именной token, unknown enum, mutation rereads и zero-output
на отказе. Полная Werror/provenance сборка и общая test-probe suite PASS;
clang static analyzer не сообщил замечаний. Позднее external acceptance через
`src/tools/questcheck.c`, session20261129-102444-216, дала точное совпадение
всех6 children quest2 с независимым Python snapshot: slot/text/state/name words.
Menu absence, unknown EXE и wrong creation token refusal проверены. Exit codes0,
original profile changes0. Утилита read-only, hash/PID/creation-gated, вручную
собрана Werror/O2; в build-probe/portable ZIP ещё не включена. Это не game-owner
thread acceptance и не world authority. Следующий этап — opt-in passive
сравнение на game owner thread. Никаких SetState/SaveGame/apply вызовов здесь нет.

## 2026-11-29 — счётчик наблюдаемых запусков загрузки

`src/game/load_cycle.c/h` — локальная диагностика на существующем owner thread.
В `script_progress` добавлены `load_starts` и `load_phase`:0 UNOBSERVED,
1 START_OBSERVED,2 FINISH_OBSERVED,3 WITHDRAWN,4 EXHAUSTED. Counter uint32
растёт на каждом callback32; максимальное значение не переиспользуется,
следующий start делает exhaustion sticky. Не сбрасывать live owner вручную.

Реальный старый runtime в session20261129-095136-458 наблюдал initial
32->9->10->13->33, затем reload32->33 без нового mission_open. Этот порядок
покрыт fixture вместе с повторным start, unpaired finish, открытием без pending
start, close/done/shutdown, irrelevant events и overflow. Finish без observed
pending start не меняет фазу. Initial before_open/open сохраняет pending start;
open после завершённой/отозванной фазы отзывает старое наблюдение.

Callback33 не содержит correlation token: delayed finish нельзя доказанно
связать с конкретным start, duplicate start нельзя отличить от новой загрузки.
Поэтому FINISH_OBSERVED не означает completed load/script ready. Это НЕ
canonical host world_generation и не checkpoint identity. Нельзя подключать
его напрямую к mission gate, apply или повторному visual approval. Wire,
published pose epoch и существующие permissions не изменены. O0/O2 fixture,
полная сборка Werror/provenance и финальная общая test-probe suite PASS.
Private package source d7fdfea, session20261129-101144-247: initial start/finish
counter1, reload start/finish counter2, mission epoch остался1. Native normal
exit1578ms, child/launcher0, profile changes0, muted watchdog errors0,
DISPLAY2/windowed, без peer/avatar. Проверена диагностика, не campaign authority.

`visual-session-report.ps1` включает `load_cycle_diagnostics`: количество строк
с полями/без них/с неверными или повторными полями, первые/последние корректные
значения и observed_counter_nondecreasing. Последнее null при недостаточной
или смешанной истории; видимый rewind даёт false. Это только порядок видимых
строк, не полнота журнала. uint32 overflow и unknown phase отвергаются.
world_identity_verified/proves_script_ready всегда false. PS7 и native PS5.1
fixtures PASS: absent/legacy/reload/rewind/mixed/malformed/duplicates/exhaustion.
Реальный отчёт:176 rows, missing/invalid0, counter0->2, final phase WITHDRAWN,
observed counter nondecreasing=true. Original report exit/profile evidence
сохраняется; данные старых logs не дополняются выдуманными counters.

## 2026-11-29 — состояния и вложенные цели

Позднее расширение: opaque name token words child+0x18/+0x1c читаются в том же
32-byte блоке. Native SetName0xa22900 записывает эту пару через0x181d0d0;
FindObjectiveByName сканирует children с конца и сравнивает оба слова.
Алгоритм преобразования текста не воспроизводится и уникальность не обещается.
20 synthetic groups PASS, включая одинаковые unsigned64-bit пары у разных
instances и неизвестный child state без выдуманного label.

В session20261129-095136-458 initial trace45s/50ms883 observations/7 retained
показала13 FINISHED restored children, затем14th IN_PROGRESS. Reload trace
60s/50ms1176 observations/7 retained:14 ->0 ->13 ->14. В обоих случаях
no_operation у load request наступил раньше появления новой активной задачи.
Её name token совпадает со старым finished child. Это аргумент против ранней
готовности по load request и против identity по тексту/токену. Не checkpoint
proof и не atomic lifecycle trace: короткие состояния могли быть пропущены.
Native entry в подъезд проверен; goToJoe completion остаётся непроверенным.
Оба exit codes0, profile changes0, audio errors0; без peer/avatar.

Более поздний pinned native audit установил различие двух enum. Quest state
`0..5` означает IN_PROGRESS, TIMEOUT, FINISHED, UNCOMPLETED, FAILED, CANCELED.
Objective state `0..2` означает IN_PROGRESS, FINISHED, FAILED. Неизвестные
значения остаются без label. Это семантика полей, не checkpoint identity.

`--story-objectives` подразумевает `--story-quest` и включает private nested
vector snapshot. Проверяются begin/end/capacity/alignment, бюджеты32 per parent
и128 children total, table/parent и повтор pointer. Затем повторяются child,
array, vector, tree и manager bytes. Видимый conflict возвращает пустые objects.
Это не atomic snapshot/ABA protection. Public stdout не содержит nested IDs.

В session20261129-093744-547 наблюдались 3 quests/14 children; у quest2 были
две разные child instances с одинаковым text ID251010003, одна FINISHED,
другая IN_PROGRESS. Native/script evidence — SCRIPT_CHECKPOINTS.md.
Text ID не уникален; slot не является стабильной identity между snapshots.
18 synthetic groups PASS, включая duplicate text с разными pointers,
duplicate pointer refusal, owner/vector bounds и child reread mutation.
Реальная trace60s/100ms:595 observations/2 retained, завершение цели не
наблюдалось. Normal exit0/profile changes0/audio errors0, без peer/avatar.
Game writes/calls0; authority flags остаются false.

## 2026-11-29 — ограниченная история кандидатов

Опция `--story-quest` добавляет два независимых private наблюдения: выбранный
объект QUEST_MANAGER и ограниченное полное дерево. Проверяются static main
table/callback table/save-kind28/owner link, максимум128 nodes, alignment,
nil sentinel, parent links, cycles, unsigned descending order, count, object
vtable и совпадение object key с node key. Затем повторяются bytes и owner.
Возвращаются только candidate key/kind byte/state word; никакой интерпретации
state word как Active/Done, world authorization или game API calls.
MAX128 — diagnostic budget, не ограничение движка. Reread не исключает ABA.

13 synthetic groups PASS, включая descending high unsigned keys, отсутствие
selection, неверные связи/count/order, cycles, чужой object, reread changes.
Реальный60s trace дал1187 samples/5 retained; selected pointer оставался пустым.
Отдельный loaded snapshot полного дерева корректно прочитал3 objects с keys
1/2/0, kind byte12 и state words2/0/0. Эти небольшие ключи НЕ объявляются
глобальными mission/checkpoint IDs; HUD mapping ещё нет. Отсутствие selected
pointer не означает отсутствие объектов или целей. Сессия закончилась штатно:
child/launcher0, original profile changes0, audio errors0, DISPLAY2/windowed.

Опция `--story-variables` дополнительно включает ограниченный datastore reader:
точная callback vtable, максимум100 records/8192-byte pool/128-byte ASCII name,
повтор records/pool и затем owner/metadata. Duplicates/order сохраняются.
Только kind2 интерпретируется как конечный float; остальные kinds и auxiliary
не получают выдуманной семантики. Любой видимый conflict даёт пустой список.
Reread не делает чтение атомарным и не исключает ABA. Имена/значения остаются
только в частном JSON, stdout не расширяется ими. Опция не включена по умолчанию.

10 synthetic groups PASS: manager/callback/bounds/truncation/names/encoding,
duplicate order, finite values, opaque kinds, empty table и owner/table changes.
Реальный windowed/muted trace45s/50ms:889 observations/11 retained. В меню count0,
на первом load request2, при ещё живом request12, после начала игрового скрипта13.
При штатном reload count13->12->13, script pair2/1 сохраняется. В рассмотренной
таблице дополнительных уникальных checkpoint IDs не выявлено: встретились
общие story/shop/status/translocator variables. Это ограниченный отрицательный
результат одной сцены, не доказательство отсутствия checkpoint во всей игре.
Worker завершился child/launcher0, profile changes0, watchdog errors0; новых
avatars в этой диагностической сессии не создавалось.

`inspect_runtime.py <pid> --output <private.json> --story-sample-seconds 45
--story-interval-ms 50` наблюдает уже запущенный pinned EXE через один read-only
process handle. Параметры проверяются до OpenProcess. Лимиты: 60 секунд,
интервал20..1000ms, не более3001 чтений; медленный reader не вызывает catch-up
burst. Сохраняются изменения и крайние наблюдения. Exit/rollback clock
останавливают сбор. Это внешние неатомарные чтения: короткий переход между
снимками может быть пропущен. Catalogue фиксируется в начале, не обновляется
при каждом наблюдении. При sampling позиция отдельно не собирается.

Полная история, ID и resource roots остаются в локальном ignored отчёте.
В stdout только counts/status, без истории/значений. `started_utc_ms` в частном
отчёте помогает сопоставить наблюдения с UTC-тегами сетевого журнала; не путать
относительные времена Python trace с абсолютным GetTickCount64 game log.
Никакие результаты не открывают world gate, identity/checkpoint flags=false.

Реальный гостевой запуск: за45s при50ms получено891 наблюдение, сохранено5.
Замечены no_operation/missing_variables в меню, затем observed_load_request
ещё при game_open=false, позже game_open=true с тем же request, затем
no_operation при script pair2/1. Это подтверждает различие запроса и доступной
карты, но не завершённый уникальный checkpoint. Штатный перезапуск задания
повторно дал load_started/load_finished без нового mission_open epoch; прежняя
пара2/1 сохранилась. Visual scene approval отзывается, автоматического
повторного допуска после reload нет. Не обходить это флагом готовности карты.

Синтетические проверки `python tests/test_story_trace.py`: 10 PASS — границы,
неизменность истории при reused mutable result, exit, clock rollback, stationary
clock ceiling, slow reader, missing/changed states и retention. Это проверка
сборщика, не доказательство правильности прочитанных игровых кандидатов.
