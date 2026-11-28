# Статический review Draft PR22

## 2026-11-29 — R1 исправлен в интеграционной ветке, проверки выполнены

На неизменённом remote head663f5f8 воспроизводился исходный16/17 отказ.
В изолированной копии исправлен только legacy fixture alias/clock: rollback
требует нулевой frame/пустую историю, сохраняет sequence watermark и clock
floor, отвергает старый sequence и восстанавливается при now>=floor с новым
пакетом. Production clock guard НЕ ослаблен. Полный runner после исправления:
legacy17/17, отдельная clock-регрессия, все16 adaptive groups при O0/O2 PASS.
Дополнительный existing actor/foundation runner PASS. Все6 replay выполнены.

Код PR22 и исправленный fixture затем перенесены в нашу интеграционную ветку.
Исходный remote PR22 пока не изменён и не merged; он всё ещё содержит R1.
Adaptive нигде в игровых потребителях не включён, default fixed100ms сохранён.
Ниже прежние этапы review, а не текущий запрет тестов.

Replay метрика — holding_during_delivery_ms, исключает финальное ожидание TTL:

| Trace | Fixed hold, ms | Adaptive hold, ms | Rewinds, оба |
| --- | ---: | ---: | ---: |
| stable | 0 | 0 | 0 |
| jitter | 2750 | 400 | 0 |
| gap-burst | 3960 | 2620 | 0 |
| recovery | 2200 | 400 | 0 |
| stop-turn | 0 | 0 | 0 |
| relocation | 0 | 0 | 0 |

Это детерминированные синтетические delivery traces с наблюдением каждого
пакета, не измерение Radmin/RTT и не субъективная игровая плавность. Текущий
mailbox может coalesce events. Не выбирать adaptive default по этой таблице.
Consumer memset при полном withdrawal всё ещё сбрасывает config/diagnostics;
перед будущим opt-in нужна отдельная lifecycle правка и игровое сравнение.
Объединённый default fixed100 код полностью пересобран, test-probe/network PASS.
Реальный host worker с synthetic guest35s, expiry/reconnect и pause5s/resume:
4/4 models, clean exits0, original profile changes0, windowed DISPLAY2/muted.
Это не игровая проверка adaptive и не две реальные Mafia.

## Дополнение 2026-11-29 — разрешён первый фактический прогон

После явного разрешения пользователя head 663f5f8 повторно получен и извлечён
в отдельный ignored work/pr22-review. Выполнен штатный
tests/run-adaptive-interpolation.ps1 -ReplayTraces с pinned clang23.1.5.
Первый legacy набор O0: 16 passed, 1 failed, tests/test_remote_timeline.c:242
(alias / receiver clock rollback). Это подтверждает R1 ниже. Runner корректно
остановился с ошибкой; clock/adaptive, O2 и replay этим вызовом НЕ выполнены.
Нет успешного общего результата. PR не объединён, adaptive выключен.
Далее соавтор исправляет согласованное ожидание, после чего требуется повтор
полного runner. Ни код timeline, ни тесты PR22 в этой проверке не изменялись.
Ниже сохранён первоначальный review до разрешения тестов.

Рассмотренный head: `663f5f89da7c8484cf737e8577ff3070fe25a3be`.
Основа PR: `4ee648a`. Тесты, компиляция, replay и игра не запускались по
действующему ограничению пользователя. PR не объединён в интеграционную ветку
или development; существующая рабочая сборка не заменена.

## R1 — согласовать clock rollback с прежним сценарием до приёмки

В `tests/test_remote_timeline.c`, функция `alias_and_clock_rollback`, после
принятого вызова при now=1001 создаётся sample(1000,2,1) и требуется:

```c
CHECK(CoopRemoteTimelineAt(&t,&s,1000,&f) && t.count==1);
```

В новом `CoopRemoteTimelineAt` проверка now<last_now выполняется до обработки
снимка и возвращает false при том же переходе 1001 -> 1000. Это намеренная
fail-closed семантика новой clock-регрессии, но старое ожидание осталось прежним.
`tests/run-adaptive-interpolation.ps1` включает `test_remote_timeline` в оба
режима оптимизации, поэтому эти исходники задают несовместимые ожидания.
Это статически выявленное противоречие; утверждения о фактически упавшем
запуске нет, поскольку запуск запрещён.

Исправить старый сценарий: отдельно сохранить проверку alias, затем проверить
нулевой frame при откате, сохранение clock floor/watermark при повторном вызове,
восстановление на допустимом now и последующий отказ старому sequence.
Не ослаблять clock guard ради прежнего ожидания и не исключать старый runner.
Обновить handoff: прежние 17/17 PR21 не относятся к новому коду.

## Условия интеграции, не исправления за пределами PR

- Adaptive остаётся выключен. Параметры и hard age clamp ещё не проверены;
  улучшение плавности и оптимальность значений не заявляются.
- В игровых потребителях есть memset timeline при полном отзыве/смене scope.
  При будущем включении adaptive такой memset уничтожит config/diagnostics.
  Нужно отдельно согласовать сохранение локальной настройки и очистку stream
  identity. В текущем fixed mode это не новая поломка; файлы потребителей
  соавтор самостоятельно не меняет.
- Локальный consumer follow-up основного разработчика использует render heading
  и сохраняет watermark при timeline refusal. При будущем объединении сверить
  его с изменёнными Reset/Configure, не подменяя raw authority.
- Полная пересборка всех потребителей расширенных структур обязательна после
  разрешения сборки. Старые DLL/объектные файлы нельзя считать новой версией.
- Будущая приёмка: legacy/clock/adaptive O0/O2, существующие actor/foundation,
  replay с реальными заполненными результатами, затем один согласованный ZIP
  для парного игрового прогона. Ни один из этих пунктов сейчас не выполнен.

## Что проверено чтением

Область PR соответствует разделению: timeline.c/h, собственные проверки,
runner/replay и отдельный handoff; launcher/session/потребители/упаковка не
изменены. Видны default fixed100, opt-in Configure, ограниченная память,
отдельные authority/render fields и проверки свежести до presentation.
Это подтверждает наличие соответствующего кода, а не его работоспособность.
