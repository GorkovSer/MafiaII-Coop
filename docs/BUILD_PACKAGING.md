# Сборка согласованного preview

Runtime/frontend provenance и его regressions проверены в интеграционной
ветке 2026-11-29; см. [TESTING.md](../TESTING.md). Конкретный ZIP всё равно
требует проверки manifest/hash и соответствия source commit. Успех прежней
сборки не подтверждает готовность нового пакета.

## Что сохраняется

build-probe.ps1 и build-launcher.ps1 создают build-provenance.json в своих
выходных каталогах. В нём относительные пути и SHA-256 входных файлов, тип
сборки, признак завершения и SHA-256 распространяемых DLL/EXE. Исходники
фиксируются до компиляции и повторно сверяются после неё. Неуспешный запуск
не оставляет новый complete=true. Тесты и успешный игровой запуск этим полем
не подтверждаются: оно описывает только завершение сборки.

## Порядок согласованной сборки

1. Сохранить исходники коммитом. Забрать согласованные изменения соавтора.
2. Собрать native runtime через scripts/build-probe.ps1 с закреплённым Toolchain
   в отдельный OutputDirectory, затем frontend через scripts/build-launcher.ps1.
3. Выполнить необходимые проверки новой части и общей интеграции.
4. Запустить scripts/package-visual-mvp.ps1 с явными BuildDirectory и
   FrontendDirectory. Рабочая копия должна быть чистой.
5. Обоим игрокам передать один и тот же полный ZIP с его SHA-256.

Упаковщик отказывает при отсутствии provenance, complete=false, изменении
исходников или несовпадении хешей бинарников. Он дополнительно сверяет копии
DLL/EXE уже в staging и исходный commit/чистоту перед созданием ZIP. Оба
provenance JSON включаются в общий manifest. Старый build без metadata нужно
пересобрать; задним числом создавать metadata для него нельзя.

## Что проверить при приёмке механизма

- Чистые runtime/frontend builds и упаковка согласованного набора.
- Старый build без metadata и оборванная сборка.
- Изменение runtime исходника, включая remote_timeline соавтора.
- Замена DLL/EXE после сборки и во время копирования в staging.
- Изменение входного файла во время компиляции и смена commit при упаковке.
- Нет записи абсолютных личных путей в распространяемый provenance.

Готовый ZIP собирается по явному списку, без рекурсивного подхвата лишних файлов
из staging. Скопированные скрипты и данные сверяются с исходниками, а бинарники
с provenance. Перед появлением конечного файла упаковщик открывает временный
ZIP заново, сверяет имена, размеры и SHA-256 всех записей, включая сам manifest,
и только затем переименовывает его без перезаписи. Лишняя заметка в staging
не попадёт игрокам; несовпадение байтов не оставит новый готовый архив.

Регрессия: `tests/test-preview-package.ps1`. Запускает настоящий упаковщик
с фиктивными, незапускаемыми бинарными файлами. Проверка такого архива
не заменяет сборку под Windows, запуск лаунчера и игровой тест пары.

Это защита от случайного смешивания версий, не замена подписи релиза или
внутриигровой проверки обоих клиентов.

Regression runner: scripts/test-build-provenance.ps1. Проверяет также runtime
launcher sources из src/launcher: probe_launcher.c, window.c, user_process.c
входят в runtime provenance; только frontend.c/manifest исключены из runtime.
Старая запись, построенная с исключением всей этой папки, больше не принимается.

## Отдельная диагностическая утилита questcheck

`src/tools/questcheck.c` теперь собирается build-probe как coop_questcheck.exe, но не входит в portable ZIP. Отдельный
ручной способ сборки (LLVM-MinGW i686, из корня checkout):

```text
<toolchain>/bin/i686-w64-mingw32-clang.exe -std=c11 -Wall -Wextra -Werror -O2 -static -municode src/tools/questcheck.c src/game/quest_observation.c src/game/quest_name.c -o <output>/coop_questcheck.exe -ladvapi32
coop_questcheck PID CREATION_FILETIME CANDIDATE_KEY [ASCII_OBJECTIVE_NAME]
```

Exit0=observed, 2=arguments, 3=process/image refusal, 4=no candidate/read refusal.
Вывод содержит game candidate values: хранить локально. Утилита не пишет память
и не вызывает game API; observation/status не дают authority. Результат external
проверки — [STORY_IDENTITY.md](STORY_IDENTITY.md). Включение в portable ZIP остаётся отдельной задачей.
