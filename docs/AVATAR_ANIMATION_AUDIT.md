# Анимация аватара: статические ABI findings, 2026-11-29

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
переходит в0x99d340 с controller+0x44. Контракт этой подфункции не разобран;
не использовать reset как AI-disable или remote stop shortcut.

Текущий сетевой visual avatar — FrameWrapper type0x37. Нет доказательства,
что он имеет Human script/controller. Ни один найденный вызов не подключён
к visual model, remote_actor или observer.

## Артефакт и следующий шаг

Новый scripts/audit_avatar_animation.py содержит15 точечных fingerprints,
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
