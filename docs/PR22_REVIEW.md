# Review PR22 — текущее состояние, 2026-11-29

[Draft PR22](https://github.com/GorkovSer/MafiaII-Coop/pull/22), remote head
`5c8e85c18546f1d6af792708e99a6b94632cadd9`. Не объединён.

## R1 исправлен

На прежнем head663f5f8 legacy alias/clock fixture требовал success при
now1001→1000, а новый guard намеренно закрывал presentation. Основной
разработчик воспроизвёл16/17; runner остановился до новых групп.

Исправлен тест, не production guard: нулевой frame/history при rollback,
сохранение watermark/clock floor, отказ старому sequence, восстановление
новым пакетом при now>=floor. Правка уже есть в PR24; автор перенёс её в
PR22 и выполнил собственный повтор.

Оба прогона после исправления: legacy17/17, clock regression, все16 adaptive
groups O0/O2, actor/foundation PASS; все6 replay выполнены. Числа и команды —
в [ADAPTIVE_INTERPOLATION_HANDOFF.md](ADAPTIVE_INTERPOLATION_HANDOFF.md).

## Условия интеграции

- Adaptive opt-in в игре не включён, default fixed100ms сохранён. Synthetic
  traces видят каждый пакет; реальный mailbox может coalesce events. Это не
  Radmin/RTT или игровая оценка. Не выбирать default по holding-таблице.
- Consumer memset уничтожает config/diagnostics при полном withdrawal.
  Владелец потребителей должен согласовать lifecycle/Reset/Configure,
  сохранив raw authority, watermark и freshness guards.
- Расширенные C structs требуют полной пересборки всех потребителей;
  старые DLL/объекты не являются новой версией.
- PR24 integration default fixed100 build и probe/network PASS. Smoke:
  реальный host worker + synthetic guest, 4/4 model lifetimes, exits0/profile0,
  DISPLAY2/windowed/muted. Это не две Mafia и не игровая приёмка adaptive.
- До merge сверить уже перенесённый timeline/R1 с PR24. Решение о merge,
  включении adaptive и выпуске пакета остаётся за интегратором.

Первоначальный review и failed run: `git show 32e9d54:docs/PR22_REVIEW.md`.
