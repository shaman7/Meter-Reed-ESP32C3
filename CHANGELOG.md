# Changelog

## 2.1.0 — Исправления прошивки и интерфейса

- README использует фотографию устройства `4.jpeg` из репозитория.
- Исправлено описание каталога изображений.
- Веб-панель полностью переведена на русский язык.
- Показания в UI и MQTT отображаются с точностью до 0,0001 м³.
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
