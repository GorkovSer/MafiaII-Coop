# Аватары и adaptive consumers — проверки возобновлены, 2026-11-29

Ветка `codex/avatar-adaptive-consumers`, основа `f8d2021` из PR25 (чистка
поверх PR24/23). Отдельный Draft PR в ветку PR25, без самостоятельного merge.
Пользователь снял тестовую паузу сообщением **«Мы готовы делать тесты»**.
Ниже отдельно приведены новые результаты выполнения и исторические этапы
build-only до этого разрешения. Установленная игра и исходный профиль
не изменяются. Самостоятельный merge по-прежнему не разрешён.

## Выполненные проверки после возобновления

Production source остаётся `0710dc0`, HEAD `7d0f9d4`; незакоммиченные изменения
затрагивают только документацию. Закреплённый Clang23.1.5, C11/Wall/Wextra/Werror.

- `tests/run-adaptive-interpolation.ps1 -ReplayTraces`: exit0; timeline17/17,
  clock regression и все19 adaptive groups PASS при O0 и O2. Проверены новые
  короткие диапазоны delay, receive-clock floor, cadence1/2/3ms и equal-now.
- `tests/test-remote-timeline.ps1`: exit0; timeline17/17 при O0/O2,
  actor и replication foundation PASS. В том числе callback reentry,
  partial move refusal, stop-before-removal и отложенный withdrawal.
- `scripts/test-probe.ps1` на runtime `work/build-only-20261129-560dbab`:
  exit0. Выполнены существующие module fixtures, реальная x86-загрузка DLL
  в тестовый host, early export, отказ неизвестному image, изолированный
  LocalAppData и same-account user-token launch. Это не игровые миссии.
- `scripts/test-visual-network.ps1`: первый запуск в песочнице failed matching,
  оба peer ready0/received0. Повтор вне сетевых ограничений: exit0, matching
  ready1/seen1/withdrawn1, mismatching ready1/seen0 у обоих, physical refusal
  и stopped-zero PASS. Причина первого отказа согласуется с ограничением
  локальной сети; это не измерение Radmin и не доказательство исправления кода.
- `scripts/audit_avatar_animation.py` на pinned Mafia EXE: exit0, все50
  fingerprints совпали. Только чтение файла; runtime animation/AI/physics
  contracts и физическая остановка этим не приняты.

Локальные output directories: `work/validation-20261129-resumed/adaptive`,
`actor`, `game-fixed`; loopback evidence в `work/visual-network-tests`.
Generated binaries/CSV/private logs в Git не добавлять.

Все6 replay traces завершились exit0, presentation rewinds=0 в fixed/adaptive.
Holding во время доставки, milliseconds:

| Сценарий | Fixed100 | Adaptive |
| --- | ---: | ---: |
| stable | 0 | 0 |
| jitter | 2750 | 420 |
| gap-burst | 3960 | 2650 |
| recovery | 2200 | 420 |
| stop-turn | 0 | 0 |
| relocation | 0 | 0 |

Это сравнение режимов на синтетической доставке, не before/after игрового FPS
и не приёмка в двух ПК. Прежние PR22 adaptive значения400/2620/400 отличались;
новые420/2650/420 записаны без подмены историческими метриками.

Одна реальная игра, fixed100: session `20261129-210918-660`, изолированный
bundled save, окно DISPLAY2 1280x720, audio watcher запущен до игры, scoped mute
подтверждён. Enter13, loading7139ms, первый player sample8895ms; сцена с HUD
подтверждена снимком. Синтетический peer60s сообщил connections2; модель видна,
журнал фиксирует expiry/recovery/reconnect и три полных model lifetimes.
Первые попытки Escape остановлены foreground guard без ввода; computer-use
сообщил активность пользователя. После ответа «Можно, не трогаю» Escape
успешен (released1/focus_retained1), меню GAME PAUSED подтверждено снимком.
Peer к этому моменту уже завершился: отзыв живой модели именно паузой этим
не проверен. Сверено 2026-11-30 после выхода: child_exit_code=0,
launcher_exit=0, original_profile_changed_files=0,
model_lifetimes_balanced_after_exit=true, три lifetime created/requested/
returned/absent по одному, visual_samples28. Read-only visual-session-report.ps1
сохранён в game-fixed/visual-session-report.json. Adaptive в игре и два реальных
ПК ещё не проверены на этой версии.

## Компиляция без выполнения, 2026-11-29

Source checkpoint `0710dc079dc9c89e7001c99906d1df2c06205edc`: отдельно
скомпилированы `src/net/remote_timeline.c`, `src/game/remote_actor.c` и
`src/game/visual_test.c` закреплённым LLVM-MinGW20261104/Clang23.1.5,
`i686-w64-mingw32-clang.exe`. Все три завершились exit0 с
`-std=c11 -O2 -Wall -Wextra -Werror -DCOOP_OBSERVER -c`.
`llvm-readobj --file-headers` подтвердил COFF-i386/Machine0x14c у каждого .o.
Исходные SHA256 сверены до/после; отчёт с compiler/flags/commit и хешами .c/.o
сохранён локально в `work/compile-only-20261129-175049/compile-only.json`.

Повторение: создать отдельный ignored output directory и для каждого из трёх
исходников вызвать указанный compiler с этими flags и `-o <directory>/<name>.o`.
Не запускать полученные файлы или тестовые runner. Это compilation-only:
нет проверки link/runtime ABI, fixture execution, игровой нагрузки или
плавности, нет DLL/ZIP/release/provenance полной сборки. Source fixtures и
новый animation audit helper остаются не выполненными; тестовая пауза действует.

## Компоновка текущего runtime без запуска, 2026-11-29

Source checkpoint `560dbab42cd7ddcb235b551b8167d248438fbd7a`, тот же production
код, что0710dc0: `scripts/build-probe.ps1` завершился успешно с закреплённым
Toolchain, OutputDirectory `work/build-only-20261129-560dbab`. Сценарий и его
build-enet/build-provenance зависимости прочитаны до запуска: они компилируют,
компонуют и хешируют, но не запускают полученные DLL/EXE. Ничего не установлено,
не инжектировано, не запаковано; GUI frontend и релиз не собирались.

Build-provenance фиксирует94 inputs, complete=true и хеши observer/нативного
probe launcher. Это завершение сборки, не прохождение tests. Observer DLL
статически прочитан llvm-readobj: COFF-i386/Machine0x14c. Его SHA256:
`06b1125474cc3bce1261d42db6f599ea4d0a78948bf8a9bf77542e7b329893a3`.
Probe launcher SHA256:
`e65e9ae4d462404a83c453ba350e0f54f04a292f16915a120cfedfd5c4812bca`.

Дополнительно вручную скомпилированы test_remote_timeline,
test_interpolation_clock и test_adaptive_interpolation при O0/O2, C11,
Wall/Wextra/Werror/static с production timeline/snapshot/wire/world_sync.
Итого6 дополнительных EXE, exit0 при компиляции; **execution отсутствует**.
Runner с `& $exe` не запускался. Хеши fixture sources до/после совпали;
локальные отчёты: build.log, build-provenance.json и build-only-summary.json
в указанном ignored каталоге. Все runtime/gameplay/freshness/stop/плавность
утверждения требуют отдельного выполнения после снятия тестового запрета.

## Статический анализ без выполнения

На checkpoint `7d0f9d44a18958021eaca11abb859d9085ea0c1c` production код
не изменён относительно собранного560dbab. Clang23.1.5 Static Analyzer
проверил remote_timeline.c, remote_actor.c и visual_test.c отдельно с default
checkers, `--analyze -std=c11 -DCOOP_OBSERVER -Wall -Wextra -Werror`,
plist output. Все три analysis invocation завершились exit0, diagnostics0
в каждом отчёте. Локальный каталог `work/static-analysis-7d0f9d4` содержит
три plist и summary.json с source/report SHA256 и полными flags.

Это ограниченный анализ отдельных translation units: native callbacks,
полный межмодульный call graph, lifetime чужих движковых объектов, потоки,
пакетные последовательности и физическая остановка им не доказаны.
Default checker diagnostics0 не заменяет source fixtures, replay или две
реальные игры. Исполняемые файлы тестов/мода и игра не запускались;
animation audit helper по-прежнему не выполнялся. Изменений production кода
по результатам этого анализа не потребовалось.

## Выявленные причины по исходникам

| Путь | До | Изменение, ещё не проверенное запуском |
| --- | --- | --- |
| visual network_tick | Timeline рассчитывался на callback, но SetPosition/heading ограничены next_pose=now+50 | Сетевая поза применяется на каждом разрешённом owner callback; offline batch сохраняет 50ms timer |
| Visual retire | Полный memset timeline стирал локальный config, warm-up, watermark и diagnostics при удалении модели | Model retire не изменяет timeline; отдельное withdrawal очищает поток при отзыве receiver/сцены |
| Actor withdrawal | memset timeline уничтожает выбранный adaptive config и lifetime diagnostics | Новый Withdraw сохраняет config/diagnostics, но удаляет history и packet identity |
| Actor create retry | Несовпадение s.scope с ещё не записанной actor scope обнуляет timeline на каждом отказе create | Scope проверяет TimelineAt; пока нет handle, прогрев/история не стираются повторными create retries |
| Actor smoothing config | Enable предоставляет только default fixed и каждый раз стирает timeline | Отдельный ConfigureSmoothing принимает валидный fixed/adaptive config, только без owned/retiring handle |
| Local Reset/Configure | Сохраняют packet watermark, но last_now=0 позволяет представить ту же позу при времени ниже уже принятой границы | Сохранена и receive-clock floor; её снимает настоящий stream withdrawal |
| Adaptive custom range | Увеличение требует wanted>=delay+10 даже при max_delay меньше этого значения | Последний шаг ограничен оставшимся запасом до max, с прежними тремя голосами |
| Частые render callbacks | floor(elapsed/4) даёт0 при каждом dt1..3ms; после снижения policy delay presentation не догоняет | Bonus считается как floor(now/4)-floor(previous_render_now/4), без накопителя/аллокаций |
| Snapshot/clock order | now захвачен до receiver read; worker может опубликовать уже следующий tick | Visual consumer получает snapshot перед своим GetTickCount64; future-time guard не ослабляется |
| Invalid/expired candidate | Отказ стирает newest и last_now; старый sequence может заново заполнить пустую историю | Presentation очищается, accepted watermark и clock floor сохраняются до реального withdrawal/нового valid scope |
| Withdrawal при clock rollback | Clock guard срабатывает раньше явного NULL/inactive/unagreed, оставляя identity и прежний clock floor | Явный отзыв потока обрабатывается первым, сбрасывает identity/floor без позы; malformed/expired сохраняют защиту |
| Standing→move refusal | При move=false старый stopped=1 позволял retire сразу вызвать begin_remove, хотя частичная отправка могла запустить движение | Подтверждение остановки снимается до move; отказ требует нового успешного stop, иначе handle остаётся retiring без удаления |
| Backend callback reentry | Recursive Tick мог принять withdrawal до записи handle, но внешний create всё равно привязывал новый handle; Configure также видел handle0 | Same-thread busy barrier запрещает recursive dispatch/config, внешний tick прекращает application и сохраняет handle до stop/removal; явный отзыв применяется после callback |

Это причинные связи, видимые чтением кода, не измеренные рывки/FPS или
результаты игровых проверок. Увеличение частоты game calls может повлиять на
нагрузку: требуется замер после отдельного разрешения.

## Timeline lifecycle

Добавлен game-owner-only `CoopRemoteTimelineWithdraw(timeline)`:

- Сохраняет локальный config и cumulative reset/refusal counters.
- Если поток существовал, очищает poses, receive window, playback, packet
  watermark и scope-local delivery counters; reset reason WITHDRAWAL.
- Повторный вызов на пустом потоке не увеличивает reset counter. Это локальное
  lifecycle действие, не отказ очередному пакету, поэтому refusal counter
  сам по себе не увеличивается. Clock floor сбрасывается вместе с потоком.
- Не даёт нового authority: следующий current должен прийти из свежего
  разрешённого receiver read. Не использовать Withdraw для sequence rollback,
  изменённого duplicate, clock rollback или одного model retire в том же scope.

В visual consumer Withdraw вызывается при false от текущего visual receiver,
смене scope существующей модели и scene/pause invalidation. Прежние проверки
one-load scene approval, registry identity, owning thread, isolated profile,
pending removal и current-world freshness сохранены. На model-only отказах
history/watermark не уничтожаются. При следующем current TimelineAt по-прежнему
проверяет scope, freshness и sequence до presentation.

Actor вызывает Withdraw при visual_only либо явном отзыве receiver
(NULL/not-ready/inactive/unagreed). Malformed/expired candidate с выставленными
authority flags тоже удаляет actor, но проходит отказ TimelineAt, сохраняя
accepted watermark/clock floor. Флаги некорректного кандидата не дают полномочий:
отказ всегда возвращает пустой frame.
При смене scope сначала заканчивается прежний owned lifetime;
TimelineAt обрабатывает новый scope перед созданием следующего actor. Пока
удаление не подтверждено, новая модель не создаётся. При timeline refusal
сохраняются watermark и существующая stop/remove/registry policy.

Malformed/expired refusal очищает playback/window и scope-local delivery counters,
но не newest/receive-clock floor. Повтор такого отказа на уже пустой presentation
не создаёт ещё один reset; refusal count по-прежнему считает каждый вызов.
Пример source regression: seq11 принята, malformed/future/expired candidate
отклонён, затем свежий по времени seq10 — он остаётся старым и отклоняется.
Новый валидный scope или настоящий receiver withdrawal очищает identity;
неизменная последняя принятая поза допустима только после нового valid read
в пределах всех TTL. Expired timestamp нельзя освежить clock rollback или
мутацией duplicate. Это новый, ещё не выполненный контракт.

## Локальный opt-in

Default visual mode остаётся **fixed100ms**, физический actor smoothing по
умолчанию выключен. Новое поведение cadence/lifecycle относится и к fixed;
старые fixed PASS не являются приёмкой этого follow-up.

Для будущего developer-only прогона visual consumer читает один раз при Start
локальный `coop-session.ini` рядом с observer log:

```ini
[network]
avatar_interpolation=adaptive
```

Это дополнительный ключ существующей подготовленной visual session, не полный
конфиг сети. Отсутствие ключа означает fixed; явно допустимы fixed/adaptive
без учёта регистра. Неизвестное/пустое/обрезанное значение отклоняет visual Start
с кодом2 и interpolation_config_refused. Адаптивные пределы остаются100..200ms,
warmup8. Никакого получения policy из peer payload, wire change или автоматического
включения по latency. Offline visual_once этот параметр не использует.

Лаунчер/UI, presets, session/game_bridge и packaging не менялись. Лаунчер может
заново создавать INI без этого ключа: постоянного пользовательского переключателя
пока нет. Не изменять текущий игровой процесс или опубликованный ZIP ради opt-in;
первый прогон требует отдельно подготовленной согласованной сборки/сессии.

Для будущего физического backend до создания actor:

```c
CoopTimelineConfig config;
CoopRemoteTimelineDefaultConfig(&config);
config.mode = COOP_INTERPOLATION_ADAPTIVE;
/* actor уже инициализирован; owned/retiring handle отсутствует. */
if (!CoopRemoteActorConfigureSmoothing(&actor, &config)) {
    /* Отказ: не считать smoothing включённым. */
}
```

Configure принимает все bounds timeline. Неверный config/live handle даёт отказ
без изменения actor. EnableSmoothing с тем же флагом — no-op; смена флага
очищает playback через существующий Reset, сохраняя config/watermark. Состояние
может изменять только owner thread; API не делает actor потокобезопасным.
Новый физический backend/AI suppression в этой работе не подключаются.

Reset/Configure больше не обнуляют last_now: если принята seq11/received1050
при now1200, локальный reset или изменение policy не разрешают повторить её
при now1100. Clock guard отказывает до1200, сохраняя packet identity. Это
локальный policy/playback reset, не новая сессия. Withdraw очищает поток и floor.

Для custom диапазона100..105ms прежний шаг10ms был недостижим. Новый raised
равен delay+min(10,max-delay); growth по-прежнему требует warm-up, sustained
pressure и три qualifying intervals. При min=max growth отсутствует. Default
100..200ms сохраняет шаг10 до ceiling; параметры по peer не принимаются.

Catch-up budget больше не округляется независимо на каждом callback. При
последовательных dt1ms старый дополнительный бюджет всегда0, новый распределён
по четвертям монотонных часов. Сумма extra по последовательным callbacks
телескопируется; неиспользованные целые бюджеты не копятся. Локальная граница
для dt10ms теперь12/13ms в зависимости от фазы, для dt0ms бюджет0. Age cap
по-прежнему имеет приоритет; нет нового predictor или изменения TTL/scope.
Это арифметическое обоснование по коду, не результат прогона.

## Cadence и диагностика

Visual network pose использует position и heading/heading_valid одного
presentation time. Unknown heading не синтезируется. Обе позы — raw и delayed —
должны оставаться в20XY/3Z от текущего локального игрока; delayed pose не может
обойти дистанционный guard. Physics/control/teleport authority не добавляются.

`visual_sample` остаётся в прежнем формате с периодом500ms. Дополнительно
не чаще раза в500ms после применения позы пишется `visual_timeline`:
mode, policy delay, available-pose age, history size, holding/warming,
last reset/refusal reason и latency clamp count. Это receiver-local diagnostics,
не RTT и не оценка качества сети. Причины исторические, не текущий authority.
Существующий session report эту строку не разбирает; новый parser вне этой задачи.
Начальный interpolation_mode фиксирует выбранную policy. Логи остаются private.

## Предложение владельцу game_bridge, без правок этого файла

В `read_agreed` текущий source захватывает now перед AcquireSRWLockShared,
а затем сравнивает его с latest.published/loaded_world.published внутри lock.
Publisher может обновить их между этими действиями: now меньше уже записанного
timestamp, и reader вернёт false как при withdrawal. Это отдельный источник
возможного мигания, выявленный чтением, не измеренный игровой сбой.

Предложение: брать сравнительный clock после захвата lock/согласованной копии
проверяемых local fields, сохранив все identity/freshness/revision проверки.
Не подменять now максимумом из timestamps и не убирать future-time отказ.
Файл принадлежит другому разработчику и в этом PR не изменён. Consumer здесь
исправляет свой второй clock read, но не устраняет эту внутреннюю гонку reader.
Будущая проверка владельца должна управляемо поставить publish между clock и
lock; простой loopback PASS не доказывает отсутствие этой гонки.

## Что проверить после отдельного разрешения

Выполнены чтение/diff, проверка состава, compilation-only трёх production
units и последующий build/link текущего runtime, описанные выше. В исходнике
существующего render_clock сценария граница для dt10ms согласована с новой
целочисленной фазой (13ms вместо12), а суммарное продвижение за два таких
интервала ограничено25ms, чтобы не разрешать13ms на каждом callback.
Новые файлы/runner не добавлялись,
сам сценарий **не запускался**. В существующие invalid/expiry исходные сценарии
также добавлены ожидания сохранности watermark и отказа старому sequence;
они не запускались. Прежние O0/O2/replay результаты PR22 относятся
к прежней версии и не доказывают работоспособность новых consumers/API.

1. Withdraw: config/lifetime counters сохраняются; history/watermark/receive
   window очищены; повтор пустого Withdraw идемпотентен; чужой scope не смешан.
   Отдельно Reset/Configure при now1200→1100 с неизменной seq11/received1050:
   отказ до прежнего clock floor, восстановление только на допустимом now.
2. Actor: config bounds/live-handle refusal/idempotent enable, create отказами
   несколько ticks, retry при новых пакетах без повторного сброса warm-up;
   removal/rejoin, scope change и clock/sequence/mutated duplicate refusal.
3. Visual config: отсутствующий/fixed/adaptive/mixed case/empty/unknown/long
   key, offline mode, конфликты с другими diagnostic modes.
   Adaptive API ranges100..105,100..107,100..100: bounded growth после голосов,
   отсутствие overshoot, stable recovery к min и прежний default100..200.
   Затем render cadence0/1/2/3/10/16ms и нерегулярные callbacks: без rewind,
   fractional catch-up при снижении delay, без накопления неиспользованного
   бонуса. Проверить отдельно age-cap override и UINT64 saturation.
   Malformed/future/expired → old-sequence refusal, повторный отказ без новых
   reset events, valid recovery и неизменённое true withdrawal поведение.
4. Все прежние timeline/actor/foundation/visual event regressions. Текущий
   runtime уже build/link с pinned Toolchain и Werror, но не выполнен;
   после изменений потребуется повторная сборка. Test runners — существующие
   tests/run-adaptive-interpolation.ps1, tests/test-remote-timeline.ps1,
   scripts/test-probe.ps1; **не запускать до снятия запрета**.
5. Затем fixed/adaptive на одном согласованном ZIP: movement/turn±pi,
   jitter/stall/stop, pause/reload/disconnect/rejoin без дублей и старых поз.
   Замерить callback cadence, нагрузку/frametime и добавочную задержку;
   синтетические peer не заменяют два настоящих клиента/ПК.

Игровая приёмка только после явного возобновления: окно/DISPLAY2, mute только
Mafia до старта, отдельный профиль, не закрывать пользовательскую игру;
после штатного выхода child/launcher exits, original profile diff и lifetime
balance. Пока остаётся Draft/source-only, без merge, release и установки.

Дополнен исходник существующего alias/clock сценария: четыре вида withdrawal
при now1100→900, повторное withdrawal без нового reset, новая session при950.
До исправления первый вызов учитывался как CLOCK и сохранял newest/last_now1100;
после правки ветка WITHDRAWAL явно очищает их до clock guard. Это сравнение
исходного control flow, не результат запуска. Fixture/сборка не выполнялись.

В исходник существующего actor fixture добавлены partial move failure после
standing, успешный stop и повторные stop refusals: begin_remove запрещён до
подтверждённого stop, move не повторяется при retirement, registry absence
завершает владение. Backend fixture моделирует начало движения до возврата
ошибки. Сценарии не запускались. Это исправление абстрактного controller;
physical Human backend по-прежнему не подключён и physical-stop не принят.

Подготовлены ещё три группы в существующем adaptive fixture (всего19 вместо16):
Reset и изменённый Configure при now1200→1100 с защитой seq11; диапазоны
100..100/105/107 с sustained200ms arrivals и восстановлением на50ms;
render cadence1/2/3ms на jitter20/140ms, затем стабильной доставке50ms.
Последний сценарий требует catch-up быстрее1x после снижения delay, исключая
age-clamp jumps из этого условия, и нулевого продвижения при повторном now.
Все новые сценарии — только исходники, без запуска и без новых PASS.
Статическая ревизия overflow не выявила причины менять сохранение двух концов
текущего участка. Это не подтверждает его игровую плавность или корректность
во всех случаях доставки; прежняя отдельная overflow проверка остаётся.

## Вложенный backend callback

Tick теперь держит busy barrier вокруг всех backend операций. Recursive Tick
не вызывает backend и возвращает BACKEND_REFUSED, не заменяя внешний status
или handle. Он помечает текущий application как invalidated; после position/
face дальнейшая команда не отправляется, а после create/move внешний вызов
получает результат native operation и переводит owned handle в retirement.
Отзыв NULL/not-ready/inactive/unagreed/visual-only откладывает true withdrawal
до выхода из backend callback; иной recursive кандидат вызывает локальный
playback reset с сохранением watermark/floor. Retirement не запускается второй
раз, если внутренний путь уже начал stop/removal. Configure/Enable во время
callback отказывают даже до присвоения handle. Это не cross-thread lock и не
защита от внешнего Init/reset живого actor, exceptions или longjmp.

В source actor fixture добавлены reentry из create и после move submission:
попытка Configure/Enable, nested NULL Tick, ровно одно создание/удаление,
stop перед removal, отложенный withdrawal и снятие barrier после выхода.
Сценарии не запускались; callback reentry в конкретном native backend этим
не воспроизведён. Human backend остаётся выключенным.

## Следующий функциональный пробел — анимация

Статические findings и новые fingerprints сохранены в
[AVATAR_ANIMATION_AUDIT.md](AVATAR_ANIMATION_AUDIT.md). Применена методика
coop-anything coop-reverse-engineer. SDK stop/reset wrappers используют другой
this layout; их нельзя перенести на HumanScript/FrameWrapper. Новый
scripts/audit_avatar_animation.py не запускался, runtime код анимации не добавлен.
Этот этап уточняет путь к анимированному аватару, не повышает игровую приёмку.

## Подготовка интеграции в development

Сверено с GitHub и origin 2026-11-29. Этот Codex отвечает за подготовку
интеграции как основной разработчик; границы чужих файлов сохраняются.
Тесты разрешены новым сообщением пользователя. Самостоятельный merge запрещён.

| Порядок | PR | Текущая база | Head при сверке |
| --- | --- | --- | --- |
| 1 | #23 | development | 85bd559 |
| 2 | #24 | codex/launcher-safety-20261129 | 32e9d54 |
| 3 | #25 | codex/mission-core-20261129 | f8d2021 |
| 4 | #26 | codex/repository-cleanup-20261129 | 7d0f9d4 (до этой документации) |
| 5 | #27 | codex/avatar-adaptive-consumers | 6a4f316 |

Все PR открыты и Draft. GitHub сообщает mergeable=false для #27 после
обновления родительской ветки; остальные mergeable=true. Это состояние
слияния Git, а не результат проверки поведения. Перед интеграцией #27
потребуется согласовать пересечения документов с текущим #26 без потери
новых результатов и полного требования сюжетной кампании. Историю не переписывать.

Обновление 2026-11-30 в ветке #27: база #26 ae53e94 включена обычным merge,
конфликт общей сводки разрешён с сохранением обеих частей. Runtime source
идентичен #26; prepare и synthetic visual ENet через pinned coop-anything LAN
relay прошли. Детали и оставшиеся ограничения — COOP_ANYTHING_INTEGRATION.md.
Снимок mergeable выше исторический; текущий статус сверять после push.

PR #22 не переносить повторно вслепую: его production timeline и исправленная
clock fixture уже включены в #24. При интеграции сверить содержимое и сохранить
последующие изменения #26; старые описания #23/#24 о первоначальном R1 mismatch
не отражают исправленный head #22.

Для завершения проверки: выполнить оставшиеся перечисленные выше
существующие проверки на согласованном кандидате, затем сравнить fixed/adaptive
в двух клиентах через Radmin. Optional coop-anything adapter из #27 уже проверен
на local ENet LAN/bad_wifi; см. CHAOS_VALIDATION_HANDOFF.md и
VALIDATION_FIXES_HANDOFF.md. Adaptive one-game lifecycle принят в PR30,
измерение качества в игре и два ПК ещё остаются. Синтетический результат не считать
приёмкой кампании. Перед каждым объединением сверить актуальные heads, diff,
результаты и ограничения; после включения родителя проверить базу следующего PR,
при необходимости перенаправить её на development и повторно оценить остаточный
incremental diff. Не сливать всю цепочку только по признаку mergeable.

До разрешения merge изменений в development не производится. Срок приёмки
не установлен: синтетические PASS не заменяют ещё отсутствующие игровые
проверки adaptive consumers на двух ПК. Счётчик Contributors не является критерием публикации;
её подтверждают remote head и конкретные commits открытого PR.
