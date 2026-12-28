# DarkCore для KD87A White

[English](README.md) · [Скачать RC4 для Windows x64](https://github.com/nodzen/DarkCore-KD87A/releases/download/v1.0.0-rc.4/DarkCore-KD87A-1.0.0-rc.4-EE3DF523-Win64.zip) · [Файлы и контрольные суммы](https://github.com/nodzen/DarkCore-KD87A/releases/tag/v1.0.0-rc.4)

![Проверено и работает на Dark Project KD87A White — Оптическая • плата GK8110P RGB REV1.1 • чип M252SD2AE](docs/wiki/board-ru.svg)

Неофициальная прошивка. Другие ревизии и механические модели не проверялись.

## Что даёт DarkCore

- **SOCD (Snap Tap)** — пока для A/D, W/S и Q/E.
- **Сканирование матрицы** — 1000 или 2000 Гц. На заводской DP V1.04.01 — [около 293 Гц по расчёту](docs/wiki/Architecture.md).
- **Синхронизация с USB по SOF** в обоих режимах. Опрос USB — 1000 Гц.
- Фильтры нажатия и отпускания по отдельности — 0, 1, 2, 4 или 6 мс. Быстрые WASD.
- NKRO, мультимедийные клавиши Fn, блокировка Win через Fn+Win.
- Статическая RGB-подсветка, регулировка яркости и сохранение профиля в клавиатуре.
- В Control — фактическая частота сканирования и диагностика пропусков.

## Установка с заводской DP V1.04.01

**RC4 — первая публичная тестовая версия.** Переход с DP V1.04.01 и возврат на неё проверены только на модели. Настройки сбросятся. При обрыве записи может понадобиться программатор SWD.

[Инструкция по установке](docs/wiki/Upgrade.md) · [Настройки Control](docs/wiki/Control.md)

## Известные проблемы

- [Control не показывает задержку.](https://github.com/nodzen/DarkCore-KD87A/issues/1)
- [На 2000 Гц при яркости ниже 100% искажается цвет подсветки.](https://github.com/nodzen/DarkCore-KD87A/issues/2)

[Wiki](docs/wiki/Home.md) · [Сборка и тесты](docs/Build.md) · [GPL-3.0-only](LICENSE)
