# Анимация аватара: статические ABI findings, 2026-11-29

Обновление 2026-11-30: после снятия тестовой паузы audit helper выполнен на
pinned EXE, exit0, все50 fingerprints совпали. Указания «helper не запускался»
ниже описывают этап добавления fingerprints. Native animation/reset вызовы
не выполнялись; ABI ownership/AI/physical-stop acceptance по-прежнему нет.

Применён coop-anything skill coop-reverse-engineer: сначала source, затем exact
build/signatures. Прочитан m2o-reborn `4af7edfec2e450112943f69926f4a394d5868ea6`,
vendor/m2sdk/include/classes/CHumanScript.hpp, chuman2.hpp и client/mod/pedestrian.h.
Игра не запускалась, память процесса не читалась, тесты/сборка не выполнялись.

Файл Mafia II Classic подтверждён SHA256:
`16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f`.
LLVM objdump прочитал native диапазоны PE32 файла. Это статическое наблюдение,
не проверка вызовов. Nearest-export label PHYSFSEXT в выводе не является именем
этих функций; адреса ниже — VA для данного EXE, не универсальные RVA.

## Entry и различие this

| SDK label | Evidence в этом EXE | Вывод |
| --- | --- | --- |
| ScriptAnimPlay,0x994630 | [this]→Human, owner virtual checks, Human+0xa8 controller; ret0x20 | Candidate HumanScript API с8 stack words; не FrameWrapper API |
| ScriptAnimStop,0xd6d040 | Proxy vtable+0x14 check; [this+8]→Human, [Human+0xa4]→HumanScript; jump0x9947b0 | SDK address ожидает proxy layout, не наш HumanScript pointer |
| AnimationReset,0xd6f380 | Такой же proxy owner/script путь; jump0x99d830 | Тоже не вызывать с HumanScript this из ScrMoveV adapter |

В нашем script_move.c Human+0xa4 читается как pointer на HumanScript, затем
проверяется первый word==Human. Stop/reset proxy вместо этого начинает с
vtable call и получает owner из this+8. Это разные контракты объектов;
reinterpret_cast SDK wrapper не создаёт нужный proxy.

Ret8 на0xd6d08a принадлежит **следующей** функции0xd6d060, не stop proxy.
Собственные пути0xd6d040 заканчиваются ret0 либо tail jump. Не выводить ABI
по инструкции за границей функции.

## Scheduler и command families

Play на0x9946f9 выделяет0xc8 bytes и вызывает ctor0x950790, который ставит
vtable0x1966004. Далее видны Sync link0xf5d130 и controller calls0xf9f880/
0xf3c770. Неизвестные параметры и безопасные animation names не установлены.
Stack slot5 проверяется unsigned<=999999; его смысл не назван duration/ID.

COMMAND_ANIMPLAY=7/size0x94 в chuman2.hpp относится к другому command interface.
Это не основание выделять0x94 для найденного0xc8 AI scheduler payload.
Нужны разные factory/ownership contracts, как в прежнем MoveDir аудите.

Native stop target0x9947b0 выделяет0x18 command, вызывает0xf3ef70 с аргументом8,
ставит vtable0x18f1188 и передаёт через Human+0xa8→agent+0xc в0xfa9da0.
Allocation-failure путь передаёт NULL дальше; безопасное поведение неизвестно.
Это не доказательство physical stop, удаления или завершения animation.

Native reset target0x99d830 проверяет controller/owner virtual state, затем
переходит в0x99d340 с controller+0x44. Последующий разбор ниже установил
широкие command-queue effects; не использовать reset как AI-disable или
remote stop shortcut.

Текущий сетевой visual avatar — FrameWrapper type0x37. Нет доказательства,
что он имеет Human script/controller. Ни один найденный вызов не подключён
к visual model, remote_actor или observer.

## Артефакт и следующий шаг

Новый scripts/audit_avatar_animation.py содержит50 точечных fingerprints,
полный EXE hash, PE32/base/executable-section bounds и вывод static evidence
с runtime_calls_allowed=false. **Новый скрипт не запускался**: fingerprints
записаны по прочитанному objdump, не выдаются за его успешный прогон.
Тестов инструмента нет; common build/suites не менялись.

Будущая read-only команда после согласования:
`python scripts/audit_avatar_animation.py <owned-mafia2.exe>`.
Полный EXE/дизассемблированный dump не публикуются.

До анимированного аватара нужны catalogue animation names, Sync lifecycle/
cancellation, AI arbitration, registry/owner-thread guards и правильный Human
backend; visual-only модель требует отдельного model animation interface.
После снятия запрета — isolated creation/play/stop/reload/normal-exit проверки,
затем два реальных клиента. coop-anything animcheck применим только к реально
наблюдаемым полям; bones/playing sequences пока неизвестны, полной animation
acceptance нет. Вся основная кампания остаётся незавершённой целью.

## FrameWrapper: отдельный адаптер, не Human proxy

Дополнительное чтение того же EXE установило: `0xac7a00` записывает
vtable `0x196d6e0`; slot `+0x5c` этой таблицы указывает на getter `0xac79f0`
поля `this+0x80`, а slot `+0x60` — на lazy factory `0xac7a20`.
Factory выделяет **8 bytes**, записывает owner в `adapter+4`, vtable
`0x196d6b0` в первый word и сохраняет результат в `FrameWrapper+0x80`.
Это наблюдение инструкций файла, не вызов factory или наблюдение live object.

Human stop/reset proxy из предыдущего раздела читает owner из `this+8`.
Чтение по этому смещению выходит за выделенные 8 bytes FrameWrapper adapter.
Ни указатель FrameWrapper, ни его отдельный adapter нельзя передавать в эти
Human entry points. Наличие factory не доказывает animation API: имена методов,
полный vtable contract и ownership этого adapter пока не установлены.

Также прочитаны отдельные методы таблицы: slot `+0x08` (`0x11920e0`) сохраняет
аргумент в `+0x30` и вызывает manager; slot `+0x10` (`0x1197810`) обходит
диапазон указателей `+0x6c..+0x70`, вызывает их virtual methods и меняет flags.
По этим инструкциям нельзя объявлять их animation tick/start/stop. Slot `+0x54`
(`0xac7a10`) передаёт аргумент в `0x119e050` и возвращает AL=0; slot `+0x58`
(`0x11a8050`) передаёт аргумент и два нуля в `0x11a7900`. Прочитанные начала
этих targets работают с контейнерами, но их полное назначение не доказано.

Следующее направление — установить методы adapter vtable и связи с model
controller по native callers/RTTI/script bindings, затем выбирать backend.
Не подключать Human API лишь по похожему имени SDK. Четыре дополнительные
fingerprints внесены в исходник audit helper; сам helper по-прежнему не запускался.

## Adapter vtable: путь к анимации не найден

В этом EXE прочитаны все 12 entries между `0x196d6b0` и следующей известной
таблицей `0x196d6e0`; targets разобраны отдельно:

| Slot | Target | Наблюдаемые инструкции |
| --- | --- | --- |
| +0x00 | 0xac7990 | Вернуть owner из this+4 |
| +0x04..+0x14 | 0x4426a0..0x4426e0, шаг0x10 | Только ret4; результат EAX не установлен |
| +0x18 | 0x4426f0 | Вернуть константу0x1ac5420; тип/назначение не установлены |
| +0x1c..+0x24 | 0x442700..0x442720, шаг0x10 | Только ret4; результат EAX не установлен |
| +0x28 | 0xad0490 | this=owner из+4, tail jump в0xac7a60 |
| +0x2c | 0xad04a0 | Замена vtable на0x18f2404, условный free по bit0 аргумента; ret4 |

Путь `0xac7a60` вызывает adapter slot+0x2c с аргументом1, затем обнуляет
`owner+0x80`. Это engine-owned teardown, не разрешение вызывать его вручную
для заимствованного указателя. Нельзя вызывать slot+0x28, затем ещё раз
освобождать тот же adapter: первый путь уже может его освободить.

В этой таблице нет наблюдаемого запуска/остановки анимации. Поэтому именно
этот adapter исключён как прямой animation backend; это не доказательство,
что FrameWrapper/model вообще нельзя анимировать другим интерфейсом.
Проверка SDK CFrame/CModel/CSingleMesh также не дала play/update API: там
есть clone/notifications и skinned-visual field, но не контракт анимации.
Следующий поиск должен идти по владельцу skinned model/controller и реальным
play callers; возврат константы или пустой callback не заменяет такой контракт.
Добавлены пять fingerprints, helper не выполнялся; live lifetime не проверен.

## Model clone и несовместимые старые animation wrappers

В текущем visual consumer вызывается `0x14ec8f0`. Статически установлено:
после проверки source и вызова `0x14e97f0` функция копирует поля `+0x80/+0x84`,
затем вызывает `0x14ec280(destination, source, destination+0x68)`.
Worker пишет третий аргумент в global `0x1ac2708`, сбрасывает global
`0x1ac2604` и вызывает `0x14ec120`. Само clone API не является доказательством
создания независимого animation controller или копирования текущей анимации.
Смысл двух скопированных полей также не установлен: не считать их controller.
Из global scratch следует требование не вводить произвольные параллельные
clone calls; reentrancy всего engine path пока не установлена.

Дополнительно прочитан локальный Mafia2-Online `Client/CM2Entity.cpp`,
SHA256 `058842659f2e012b600ca665a0b167bc495cc093ba7fd72e45a7ca743455b031`.
Это hash конкретного source snapshot, не подтверждённый upstream commit.
Его wrappers принимают `char`, преобразуют его в int и вызывают hardcoded VA:

| Старый wrapper | VA | Результат сравнения с нашим EXE |
| --- | --- | --- |
| PlayAnimation | 0xd7fc50 | Хвост другой функции: cleanup temporaries, pop EDI/ESI, add ESP,ret; нет соответствующего entry prologue |
| IsAnimFinished | 0xd6fd40 | Третий byte инструкции `mov ecx,[esi+8]` на0xd6fd3e; это не entry |
| StopAnimation | 0xd6fd70 | Proxy с owner+8, jump0x48b770; не доказан контракт StopAnimation(char) |

Для `0xd6fd40` граница инструкции подтверждена дизассемблированием от
entry `0xd6fd30`; разбор, начинающийся прямо с ошибочного VA, скрывает проблему.
Для `0xd7fc50` прочитан предшествующий поток с push0/push0 и последующим
восстановлением стека; такой адрес нельзя вызывать как обычную thiscall функцию.
Имена wrappers не исправляют несовпадение сборок. Эти адреса запрещены как
animation backend данного EXE; runtime code не менялся. Пять дополнительных
fingerprints и rejected-entry metadata добавлены в helper, но не выполнялись.

## Reset затрагивает команды движения, не только анимацию

Прочитан полный диапазон `0x99d340..0x99d495`. Его this — embedded component
`S=controller+0x44`, а `S+0xa0` совпадает с ранее проверенным Human back-pointer
`controller+0xe4` (см. human_ai.c). Нельзя передавать сюда Human/controller base.

| Наблюдаемый участок | Эффект |
| --- | --- |
| S+0x88/+0x8c/+0x90/+0x98 | Native assignment нулевых временных ссылок и release; конкретные command types не установлены |
| S+0x6c | Очистка двухсловной ссылки через0x943320: отдельный refcount/control block, не intrusive word |
| 0x99d423..0x99d42d | Human из S+0xa0; ClearCommands0x94d6b0 с двумя аргументами1 |
| 0x99d433..0x99d449 | Copy-retain сохранённой intrusive ссылки S+0x84 через0x429ff0; AddCommand0x94d400 с аргументом0 и ссылкой по значению |
| 0x99d454..0x99d478 | Получение двух float через0x919e70 и запись в сохранённую команду+0x10/+0x14 |
| 0x99d47a..0x99d489 | Сброс S+0xe8, вызовы0x93f900 и0x922b70; полный контракт этих targets пока не установлен |

Поведение assignment0x429a30 подтверждено отдельно: замена указателя,
retaining нового и decrement старого intrusive count+4 с virtual deletion при0.
Парная ссылка0x943320 использует другой refcount: её нельзя освобождать
intrusive helper или обнулять вручную. ClearCommands ранее разобран в
[HUMAN_CONTROL.md](HUMAN_CONTROL.md): затрагивает очереди, удержанную ссылку
Human+0x1a0 и дополнительные physics callbacks. Это не AI-only операция.

По этому разбору Reset нельзя считать локальным сбросом animation tracks.
На этом шаге тип сохранённой S+0x84 команды ещё не был доказан; последующий
разбор activation/initializer ниже установил Stand по allocation/vtable/assignment.
Возврат из Reset не является bool-подтверждением stop для RemoteActorOps.stop.
Также не доказано, что AI scheduler не отправит новое движение сразу после него.

Для дальнейшего разбора/будущей разрешённой диагностики теперь известны
точные границы: S+0x84=controller+0xc8 и Human+0x1a0 — разные удержанные ссылки;
наблюдать их identity/type, очереди и task/child lifetime отдельно от позиции.
Не снимать refs ради наблюдения, не повторять reset в каждом callback и не
применять этот путь к локальному игроку или FrameWrapper. Новый native вызов
не добавлен. Пять fingerprints записаны по disassembly, helper не запускался.

## Сохранённая команда идентифицирована как Stand

Цепочка подтверждена чтением инструкций того же EXE:

1. Controller activation `0x9960b0` на `0x9961ba` получает `controller+0x44`
   и вызывает initializer `0x95f8b0`.
2. Initializer создаёт MoveDir: allocation0x58, vtable0x18f14b0 на0x95f8d2,
   temporary intrusive ref и assignment в S+0x80 (`controller+0xc4`).
3. На0x95f905 выделяет0x20 bytes, ставит vtable0x18f11d4 на0x95f91d,
   создаёт temporary ref через0x429b90 и assignment0x429bb0 в S+0x84
   (`controller+0xc8`). Assignment retain/release подтверждён отдельно;
   временная ссылка освобождается0x422e30 после assignment.
4. Независимое сравнение с factory0x95b0f0: ветка type0 на0x95b133 выделяет
   те же0x20 bytes и ставит тот же vtable0x18f11d4 на0x95b14b. Это известная
   Stand команда из HUMAN_CONTROL.md; type1 создаёт MoveDir0x58/0x18f14b0.
5. Reset0x99d340 использует именно S+0x84 через copy-retain0x429ff0 и
   AddCommand0x94d400, сохраняя controller-owned ссылку отдельно от очереди.

Таким образом Reset повторно добавляет **Stand**, а не произвольный animation
track. S+0x80 MoveDir, S+0x84 Stand, Human+0x1a0 retained movement reference и
AI task/child handles — разные объекты/слоты с разным lifetime. Совпадение
указателя в одном из них не отменяет остальные источники движения.

При allocation failure initializer сохраняет null через тот же ref path.
Reset далее разыменовывает сохранённую Stand после AddCommand, поэтому нельзя
считать его безопасным при отсутствующем S+0x84 или неоконченной activation.
Новый runtime вызов не добавлен: нужны registry/context/owner-thread guards,
проверка native init, AI arbitration и независимая физическая stop acceptance.
В будущем read-only capture следует различать сохранённые MoveDir/Stand,
очередь и удержанную movement reference, вместе с task/child и позицией;
reference capture не должен сам retain/release заимствованные объекты.
Добавлены пять fingerprints, helper и игровые проверки не запускались.

## Stand имеет собственный физический lifecycle

Initializer `0x936f80` задаёт command type0 и descriptor `0x1cbdf90`.
В PE descriptor находится в zero-initialized storage: читать его file bytes как
готовые function pointers неправильно. Static initializer `0xef5aa0` записывает
enter `0x916f50` в descriptor+0, update `0x916fa0` в+8, zero adjustments в+4/+0xc
и нули в callback+0x10/adjustment+0x14. Это callback contract, не прямой
animation method; native signature отличается от ScriptAnimPlay и Reset.

Enter получает physics из Human+0x190, вызывает virtual+0x1c с `(0,1)`,
сохраняет возвращённое значение в Stand+0x18, затем использует physics
virtual+0x3c/+0x40 и выставляет command flag0x200. Значение Stand+0x18 —
отдельная physics record identity/handle в этом пути, не command pointer.

Update через physics+0x3c получает запись по Stand+0x18, копирует command
floats+0x10/+0x14 в record+8/+0xc, пишет0 в record+0x10, переносит byte+0x1c
в record+0x15 и очищает command byte+0x1c. Тип и единицы первых двух float не
доказаны: их нельзя объявлять XY speed и принудительно обнулять ради stop.
При установленном bit30 record+4 он вызывает physics+0x40, затем+0x24 с
handle, выставляет command flag0x100, заменяет handle на-1 и возвращает false.
Другой путь обновляет command+0x1d из record+0x17, вызывает physics+0x40 и
возвращает true, оставляя команду в очереди.

Следствие для backend: Stand submission, queue membership, retained command
reference, physics handle completion и отсутствие движения — разные проверки.
Даже успешный enter/update не доказывает stop и отсутствие AI producer.
После Reset не следует сразу подтверждать RemoteActorOps.stop по имени Stand
или считать неизменный handle признаком зависания: update true допустим.
Этот разбор уточняет будущие наблюдения; physics methods не вызываются новым
кодом. Пять fingerprints добавлены по disassembly, helper не запускался.

## Physics record lookup удерживает ссылку

Поиск pointer word0x18ae690 в PE дал один table occurrence0x1a72aac.
С учётом известного slot+0x54 это кандидат vtable `0x1a72a58`; записи VA
этой таблицы в executable code дополнительно найдены на0x18d6389/0x18d9038.
Первая подтверждена disassembly от0x18d6380. Это таблица данного файла,
не наблюдение vtable у live Human. Прочитанные slots:

| Slot | Target | Статически установленное действие |
| --- | --- | --- |
| +0x1c | 0x18d75b0 | Создание typed physics record через allocator0x18d7530; полный failure contract ещё не установлен |
| +0x24 | 0x18b7ea0 | Decrement low16 count записи по handle; при0 возврат в free list |
| +0x3c | 0x18b8050 | table[handle] с stride0x5c; increment word record+4; вернуть pointer |
| +0x40 | 0x18d05c0 | Pointer→index через stride0x5c; decrement того же word; при0 возврат в free list |
| +0x54 | 0x18ae690 | Вернуть physics+0x1d8 — источник уже используемой позиции |
| +0x5c | 0x18ae6e0 | Вернуть physics+0x214 — источник двух float для Reset |

Table pointer находится в physics+0x2d0, free head — в+0x2dc. При освобождении
record+4 low16 переиспользуется как следующий free index. Поэтому его нельзя
называть refcount для всех записей без проверки active/lifetime. Флаг bit30,
который проверяет Stand update, лежит в старшей части того же DWORD+4;
изменение всего DWORD испортит и flags, и count/free linkage.

Существенный вывод: slot+0x3c **не read-only getter**. Stand парно вызывает
+0x3c/+0x40; после завершения дополнительно снимает handle ref через+0x24.
Вызов lookup ради диагностики без правильного release меняет native lifetime.
Не добавлять его в read-only capture и не отпускать заимствованный handle.
Для будущего raw observation ещё нужны установленная capacity, bounds,
активность, идентичность physics/owner и проверенный owner thread; их нельзя
заменить stride или одним читаемым pointer. Не реализовано live чтение таблицы.

0x919e70 копирует из physics+0x214 два float; смысл/единицы этой пары пока не
доказаны. Это не основание именовать её velocity или обнулять ради stop.
Шесть fingerprints и metadata добавлены в audit helper; он не запускался.
