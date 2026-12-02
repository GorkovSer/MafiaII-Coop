# coop-anything: подключение и локальная проверка

По обновлённой цели используем
[coop-anything](https://github.com/cranebeaker/coop-anything/tree/836ec31f0926ee64f52b4699ae7aa5c613d1a1f7),
commit `836ec31f0926ee64f52b4699ae7aa5c613d1a1f7`. Локальный клон получен;
прочитаны AGENTS, skill coop-sync-testing и выбранные исходники/форматы.
Пользователь возобновил тесты. Install/MCP server/full upstream QA не запускались.
Prepare и локальный ENet через LAN relay проверены; результаты ниже.

## Реализованный адаптер

`scripts/coop_anything_chaos.py` использует upstream tools/chaos:

- Проверяет HEAD локального полного клона и пять canonical Git blobs по SHA256
  из dependencies/coop-anything.json: три Python файла, profiles и LICENSE.
  Изменённые файлы checkout не используются для исполнения.
- Создаёт отдельный work/coop-anything-chaos/relay-* с проверенными sources,
  полной лицензией и private plan.json. Никакой зависимости в runtime DLL/ZIP.
- Default — только подготовить файлы. Upstream Python не импортируется,
  relay/игра не стартуют, сокеты не открываются. Git/Python3.10+ должны уже быть
  доступны; установки/скачивания сама обёртка не выполняет.
- Только --run запускает relay через argv без shell, Python -I/-B из нового
  staging. COOPCHAOS_MUTANT удаляется из environment. UDP bind — выбранный
  literal IPv4, default127.0.0.1; RPC upstream остаётся loopback/port0.
- Lifetime1..300s, default60. Самозацикленный endpoint отклоняется. После
  возврата сохраняется result.json; relay exit0 не означает Mafia/sync PASS.
  Все артефакты private; packet logs с datagrams не публиковать.

Проверенные источники API:
[chaos.py](https://github.com/cranebeaker/coop-anything/blob/836ec31f0926ee64f52b4699ae7aa5c613d1a1f7/tools/chaos/chaos.py),
[relay.py](https://github.com/cranebeaker/coop-anything/blob/836ec31f0926ee64f52b4699ae7aa5c613d1a1f7/tools/chaos/relay.py),
[profiles.json](https://github.com/cranebeaker/coop-anything/blob/836ec31f0926ee64f52b4699ae7aa5c613d1a1f7/tools/chaos/profiles.json).
Relay сохраняет отдельный upstream socket на downstream client. ENet/Radmin
сохраняются. Delay profile добавляется в каждом направлении поверх настоящей
сети; это не измерение реального RTT.

## Будущий двух-ПК маршрут

Разместить relay на **ПК хоста**:

```text
Guest Mafia → host Radmin IPv4:28961 [chaos]
            → host Radmin IPv4:28960 [real ENet host]
```

Текущий coop-launcher отклоняет loopback/собственный адрес у гостя: нельзя
просто указать127.0.0.1 в обычном гостевом интерфейсе. Host-side relay сохраняет
удалённый Radmin адрес гостю и использует два разных порта. Host bind должен
принимать real-host endpoint; при занятых портах выбрать согласованную пару.
Не менять scene key/world authorization ради relay.

При разрешённом запуске проверить локальный Radmin bind и firewall rules для
Python/UDP relay port. Обёртка их не меняет. Оба игрока используют согласованный
ZIP; команда «Старт» остаётся по CODEX_TWO_PC_RUNBOOK.

## Команды для согласованной проверки

Нужен полный локальный клон на pin. Локальная проверка выполнена с loopback;
команды ниже с Radmin адресами и настоящими играми ещё не выполнялись.
`<HOST_RADMIN_IPV4>` — реальный адрес хоста; личные IP в Git не хранить.

Для другого разработчика: обычный локальный clone без blob filters, затем
checkout указанного commit. Если HEAD upstream уже изменился, получить pin
через `git fetch origin 836ec31f0926ee64f52b4699ae7aa5c613d1a1f7` и
`git checkout --detach 836ec31f0926ee64f52b4699ae7aa5c613d1a1f7` внутри клона.
Не запускать его installer/MCP/test_all в качестве шага подготовки.

```powershell
# Подготовка без запуска relay/игры:
& '<Python3.10+>' scripts/coop_anything_chaos.py --upstream '<pinned-clone>' --bind '<HOST_RADMIN_IPV4>' --target '<HOST_RADMIN_IPV4>:28960' --listen 28961 --profile bad_wifi --seed 1003

# Только после возобновления тестов, relay на60s:
& '<Python3.10+>' scripts/coop_anything_chaos.py --upstream '<pinned-clone>' --bind '<HOST_RADMIN_IPV4>' --target '<HOST_RADMIN_IPV4>:28960' --listen 28961 --profile bad_wifi --seed 1003 --run
```

Сравнивать direct ENet → relay lan → bad_wifi с одинаковым seed/сценарием,
сначала fixed100, отдельно adaptive. Измерять actual age/cadence, нагрузку,
lifetime balance, stale/reorder refusal, pause/disconnect/rejoin. Seed повторяет
impairment только для той же последовательности пакетов; реальное scheduling
игры/сети этим не фиксируется. Ни один из этих прогонов не выполнен.

Новая матрица отказов/cleanup и actual local ENet LAN/bad_wifi выполнены 2026-12-02; см. [CHAOS_VALIDATION_HANDOFF.md](CHAOS_VALIDATION_HANDOFF.md). Pin/hash/error checks отдельно synthetic, timeout проверен собственным Python fixture child; dirty checkout и два bounded relay прогона проверены на настоящих pinned sources. Это не игра и не два ПК.

## Результаты, 2026-11-30

PR27 согласован обычным merge с PR26 `ae53e94`; runtime source соответствует
этой базе. Конфликт COAUTHOR_HANDOFF разрешён сохранением новых результатов
аватара и сведений об optional adapter. Development не менялся.

Закреплённый локальный Python, пять Git blobs и полный LICENSE:
prepare завершился exit0, status=prepared/network_started=false. Затем
`--run --profile lan --seed 1003 --seconds 12`: upstream relay слушал отдельный
loopback UDP port и направлял данные в existing visual_bridge_host fixture.
Host и guest fixture работали по5s, guest подключался через relay. Оба:
ready1/seen1/withdrawn1/physical_refused1/stable_receipt1/stopped_zero1, exit0.
Relay/wrapper завершились штатно exit0, gameplay_acceptance=false.

Приватный harness и summary:
`work/validate_relay.py`,
`work/relay-validation-9931954510e243939e4b2e788d23f9d8/summary.json`.
Повтор: prepare как выше, затем wrapper с loopback bind, разными target/listen
ports и bounded duration; запустить существующие visual_bridge_host host/guest
с одинаковым scene key, направив guest на relay port. Private packets/configs
не публиковать. Этот harness не является новым обязательным runner проекта.

Это синтетический loopback с настоящими ENet UDP пакетами. Bad_wifi/потери/
перестановка через relay, реальные игры, Radmin bind/firewall, два ПК и игровой
эффект adaptive этим не проверены. Настройки firewall/launcher не менялись,
Mafia не запускалась для этой проверки, code mutation environment не включался.

## Применение к первой совместной миссии

[Effect capture](https://github.com/cranebeaker/coop-anything/blob/836ec31f0926ee64f52b4699ae7aa5c613d1a1f7/playbook/effect-capture-story-sync.md)
задаёт разделение host decision и guest apply. Для Mafia II нужны доказанные
checkpoint/attempt identity, host-issued event ID, primitive effects одной
миссии (цель/дверь/NPC/награда), идемпотентность и host save. Delivery ACK,
game application и persisted save — разные подтверждения; один quest number
и одинаковый HUD не доказывают одинаковых последствий.

Не переносить общий совет отключить guest scripts напрямую: Mafia scripts
также ведут локальную загрузку/представление. Сначала карта primitives одной
миссии и verified game-thread adapter. Владелец mission части прежний;
mission journal сейчас game effects не вызывает.

Flight/animcheck — следующий этап, без ложной полноты: наши500ms samples
не содержат bones/anim/weapon/aim и cross-PC alignment. Flight sessionId32
нельзя получить обрезанием нашего session_id64. C++17 recorder ещё не проверен
как x86 dependency. Нужны отдельные adapters и проверки.

Первая совместная миссия с провалом/recovery/host save и вся кампания ещё
не приняты. Chaos — инструмент проверки, не замена игрового функционала.
Игровые тесты после разрешения: окно/DISPLAY2, mute только Mafia, отдельный
профиль; не закрывать пользовательскую игру.
