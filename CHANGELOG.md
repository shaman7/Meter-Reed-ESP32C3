# Changelog

## 2.2.1 — Исправление профиля CYD

- Настройки ориентации дисплея приведены к профилю BMS-CYD: `setRotation(3)`.
- Включена инверсия цветов для панели, на которой выполняется проверка.
- Подсветка GPIO21 переведена на PWM 5 кГц / 8 бит с яркостью 70%, как в BMS-CYD.
- Инициализация TFT перенесена после запуска Wi-Fi/AP, как в рабочем порядке модулей BMS-CYD.
- Убрана очистка всей области экрана каждую секунду: обновление текста выполняется через локальную область перерисовки.

> Сборка и повторная проверка на физической CYD ещё не подтверждены.

## 2.2.0 — Поддержка ESP32-2432S028R (CYD)

- Добавлено отдельное PlatformIO-окружение `cyd` для классического ESP32 на плате CYD.
- Добавлен TFT-экран показаний, импульсов, состояния геркона, Wi-Fi и MQTT.
- Перенесён профиль TFT_eSPI / ILI9341_2 из проверенных BMS-CYD и START: 320×240, rotation 1, SPI 27 МГц, инверсия выключена.
- Для CYD назначена отдельная карта GPIO: геркон на свободном GPIO22; GPIO4/16/17 остаются за встроенным RGB-светодиодом.
- Окружение `esp32c3` и его аппаратная конфигурация сохранены.
- Сенсор XPT2046 пока не задействован; текущий TFT-интерфейс только для отображения.

> Сборка и проверка на физической CYD должны быть подтверждены отдельно.

## 2.1.0 — Исправления прошивки и интерфейса

- README использует фотографию устройства `4.jpeg` из репозитория.
- Исправлено описание каталога изображений.
- Веб-панель полностью переведена на русский язык.
- Показания в UI и MQTT отображаются с точностью до 0,001 м³.
- Исправлено сохранение счётчика отфильтрованных помех.
- Добавлена проверка диапазонов настроек в REST API и слое хранения.
- Проверяются результаты записи Preferences; при ошибке данные остаются помеченными как несохранённые.
- Home Assistant использует `state_class: total`, совместимый с ручной калибровкой в обе стороны.

> Сборка и проверка на физическом ESP32-C3 должны быть подтверждены отдельно.

## 2.0.0 — Documentation review

- Clarified the hardware wiring and board-dependent GPIO caveats.
- Documented the actual NVS save policy and its power-loss window.
- Clarified that the web UI is embedded in firmware and does not currently use SPIFFS.
- Added REST API, MQTT, security limitations and hardware-validation checklist.
- Replaced absolute noise-immunity wording with a realistic description of the software filter.

> Documentation update only. Firmware behavior was not changed or hardware-tested as part of this review.
