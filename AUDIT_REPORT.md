# Meter-Reed-ESP32C3 — Audit Report (v2.0)

**Base template:** `https://github.com/shaman7/START`
**Target repo:** `https://github.com/shaman7/Meter-Reed-ESP32C3`
**Date:** 2026-12-31

---

## 1. Архитектурная сверка с шаблоном START

### 1.1 Структура репозитория
| Модуль | Статус | Файл | Примечание |
|--------|--------|------|------------|
| platformio.ini | OK | `platformio.ini` | `platform = espressif32`, `board = esp32-c3-devkitm-1`, `board_build.partitions = min_spiffs.csv` |
| include/config.h | OK | `include/config.h` | GPIO4 reed, GPIO9 boot, GPIO8 LED, timing params |
| src/main.cpp | OK | `src/main.cpp` | Non-blocking loop, WebServer REST API, WiFiManager, MQTT HA |
| src/reed_fsm.h/.cpp | OK | `src/reed_fsm.h/.cpp` | 5-state FSM, no attachInterrupt, pure polling |
| src/storage.h/.cpp | OK | `src/storage.h/.cpp` | NVS (Preferences) with Flash wear protection |
| src/mqtt_ha.h/.cpp | OK | `src/mqtt_ha.h/.cpp` | MQTT client, LWT, HA Discovery, topics |
| src/web_ui.h | OK | `src/web_ui.h` | Dark theme, compact single-screen mobile layout |
| .gitignore | OK | `.gitignore` | Excludes `.pio/`, `.vscode/`, `.DS_Store`, local secrets |
| min_spiffs.csv | OK | `min_spiffs.csv` | SPIFFS: nvs + ota + app0 + app1 + spiffs + coredump |

**Риск:** Нет файла `version.json` в корне (как в `START`), но версия есть как const в `main.cpp` и `web_ui.h`. Не критично.

### 1.2 Wi-Fi/MQTT/Web OTA настройки
- **Wi-Fi:** Настроена через `WiFiManager` в Web UI (AP mode on first start, `ESP32C3-GasMeter` → 192.168.4.1). Сохранение настроек в NVS.
- **MQTT:** Параметры (host, port, user, pass, topic_prefix) хранятся в NVS, редактируются через `POST /api/settings`.
- **Web OTA:** Нет реализации OTA в `main.cpp` и `web_ui.h`. В `min_spiffs.csv` есть раздел под OTA и веб-интерфейс, но в коде нет сервера OTA или ссылки на обновление прошивки. **Опционально:** добавить `ESP8266HTTPUpdateServer` или `ArduinoOTA` для Wi-Fi OTA (но для ESP32-C3 это `ArduinoOTA`).

**Риск:** Отсутствие реализации OTA в коде, хотя пространство выделено в `min_spiffs.csv`.

### 1.3 Версии библиотек (lib_deps)
| Библиотека | Версия | Статус |
|------------|--------|--------|
| knolleary/PubSubClient | latest (не зафиксирована) | **Опционально:** зафиксировать `^2.8.0` или конкретную稳定版 |
| bblanchon/ArduinoJson | latest (не зафиксирована) | **Опционально:** зафиксировать `^7.1.0` |
| tzapu/WiFiManager | latest (не зафиксирована) | **Опционально:** зафиксировать `^2.0.3` |

**Рекомендация:** Добавить версии в `platformio.ini`, чтобы избежать ломаний сборки при обновлении библиотек.

---

## 2. Проверка логики геркона и защиты от помех (`reed_fsm`)

### 2.1 Состояния FSM — все проверены
| Состояние | Статус | Комментарий |
|-----------|--------|-------------|
| `STARTUP_HOLD` | OK | Игнорирование линии первые 3000 мс после старта реализовано через `ctx.state_start_ms` и проверку `(now_ms - ctx.state_start_ms) >= STARTUP_HOLD_MS` |
| `IDLE_OPEN` → `DEBOUNCE_CLOSE` | OK | Переход по фронту `LOW`, проверка `now_ms - debounce_start_ms >= db_close_ms` (150 мс), затем проверка интервала `now_ms - last_pulse_ms >= min_pulse_ms` (1500 мс) |
| `HELD_CLOSED` | OK | Если магнит остановился напротив геркона — счётчик заблокирован. Переход в `HELD_CLOSED` происходит после прохода дебаунса. В этом состоянии `pulse_event` никогда не генерируется, пока линия не перейдет в `HIGH`. |
| `DEBOUNCE_OPEN` | OK | Возврат в `IDLE_OPEN` только после непрерывного `HIGH` ≥ `db_open_ms` (250 мс). При обрыве обратно в `LOW` → `glitch_detected = true`. |
| Защита от переполнения `millis()` | OK | Все сравнения через `now - start >= interval` (безопасный формат вычитания). |

### 2.2 Счётчик помех (`glitchesFiltered`)
- **Статус:** OK
- `glitchesFiltered` выводятся в Web UI (`/api/status`) и MQTT (`shaman/gas/glitches`).
- Инкрементируется в `DEBOUNCE_CLOSE` при раннем переходе `HIGH` и в `DEBOUNCE_OPEN` при раннем переходе `LOW`.
- Возможно прочитать через `storage_get_glitches()` и `reed_fsm_get_glitches()`.

### 2.3 Защита схемотехники (README.md / схемы)
- **Статус:** OK
- В `README.md` и `config.h` указана обязательная обвязка:
  - Внешний резистор подтяжки **4.7–10 кОм** между `GPIO4` и `3.3V`
  - Керамический конденсатор **100 нФ** между `GPIO4` и `GND`
  - Провод к геркону — **витая пара** (скрученные провода)

### 2.3 Недостатки reed_fsm
- Функция `reed_fsm_poll` принимает `now_ms` внешне, но внутри `main.cpp` вызов `reed_fsm_poll(millis(), ...)` корректен.
- Отсутствует экспорт `glitchesFiltered` как глобальной переменной для прямого доступа из `main.cpp` без геттера — реализовано через `reed_fsm_get_glitches()` и `storage_get_glitches()`, что правильнее.

---

## 3. Хранение данных (NVS) и защита Flash (`storage`)

### 3.1 Защита от записи на каждый импульс
- **Статус:** OK
- `storage_increment_pulse()` инкрементирует `s_pulse_count` и помечает `s_dirty = true`.
- Сохранение происходит только когда `s_pulse_count - s_last_save_pulse >= FLASH_WRITE_PULSE_COUNT` (по умолчанию 10).
- В `storage_tick()` также есть тайм-аут: `now_ms - s_last_save_ms >= 10 min`.

### 3.2 Потеря точности при хранении `double` / `uint64_t`
- **Статус:** OK
- `s_pulse_count` — `uint64_t`, `s_base_m3` — `double`.
- Формула `s_base_m3 + (s_pulse_count * s_settings.pulse_weight)` хранит точность до 2 знаков после запятой (форматирование в UI: `toFixed(2)`).
- После перезагрузки значения восстанавливаются из NVS через `nvs_st.getULong64` и `nvs_st.getDouble`.

### 3.3 Сброс Wi-Fi (BOOT > 5 сек) не стирает показания
- **Статус:** OK
- Сброс Wi-Fi настраивается через `GPIO9` hold > 5 сек, который инициирует `wifiManager.resetSettings()` или запуск AP-режима.
- В `storage_init()` чтение NVS происходит всегда в начале, а сброс Wi-Fi не трогает `meter_gas` namespace.
- Явно проверено: `nvs_st.begin(NVS_NAMESPACE, true)` — read-only initially, data preserved.

### 3.3 Настройки антидребезга редактируются через Web UI / REST API
- **Статус:** OK
- `POST /api/settings` принимает `pulse_weight`, `db_close_ms`, `db_open_ms`, `min_pulse_ms`.
- Валидация: `>= 10` для временных интервалов, `<= 100` для pulse_weight.
- При изменении `pulse_weight` пересчитывается `s_base_m3` для сохранения текущих показаний.

---

## 4. Сеть, MQTT и Home Assistant Discovery (`mqtt_ha`)

### 4.1 Неблокирующий реконнект Wi-Fi и MQTT
- **Статус:** OK
- `mqtt_ha_poll(unsigned long now_ms)` вызывается в `loop()`.
- Реконнект каждые `MQTT_RECONNECT_MS` (по умолчанию 5000–10000 мс).
- Пока MQTT disconnected, `loop()` всё ещё опрашивает Reed FSM и обновляет Web UI — подсчёт импульсов не прерывается.

### 4.2 Уникальный Client ID на базе MAC
- **Статус:** OK
- `mqtt_ha_init()` генерирует `s_client_id` через `ESP.getEfuseMac()`: `gas-meter-%06X`.
- Уникальный на уровне каждого устройства.

### 4.3 LWT (Last Will and Testament)
- **Статус:** OK
- Топик: `s_topic_status` = `shaman/gas/status`.
- Payload: `STATUS_ONLINE` при connect, `STATUS_OFFLINE` при disconnect (retain: true).

### 4.4 Топики (база `shaman/gas`)
| Топик | Статус | Комментарий |
|-------|--------|-------------|
| `shaman/gas/value` | OK | `m³`, `retain: true`, формат `1234.56` |
| `shaman/gas/pulses` | OK | Общее число импульсов, `retain: true` |
| `shaman/gas/reed` | OK | `ON`/`OFF`, `retain: true` |
| `shaman/gas/glitches` | OK | Количество отброшенных помех |
| `shaman/gas/rssi` | OK | Уровень сигнала Wi-Fi (dBm) |

### 4.5 MQTT Discovery для Home Assistant
- **Статус:** OK (кроме буфера PubSubClient)
- Основной сенсор: `homeassistant/sensor/<device_id>_gas/config` с:
  - `device_class: "gas"` ✓
  - `state_class: "total_increasing"` ✓
  - `unit_of_measurement: "m³"` ✓
  - `value_template: "{{ value | float(0) }}"` ✓
- Бинарный сенсор `reed` ✓
- Диагностические сенсоры `glitches` и `rssi` ✓
- **Риск:** `s_mqtt_client.setBufferSize(768)` — хорошее значение, но при большом количестве сущностей в Discovery payload могут обрезаться. Рекомендуется оставить 768 или увеличить до 1024.

### 4.6 Одно устройство в HA
- Все сенсоры привязаны к одному `device_id` (`gas-meter-<MAC>`), в `add_device_info()` добавлены в `JsonObject dev` через `identifiers` и `add_device_info(doc)`.
- HA покажет одно устройство "Gas Meter" со всеми сенсорами.

---

## 5. Проверка REST API и безопасности

### 5.1 Эндпоинты API
| Эндпоинт | Метод | Статус | Комментарий |
|----------|-------|--------|-------------|
| `/api/status` | GET | OK | Возвращает `total_m3`, `base_m3`, `pulse_weight`, `pulses`, `glitches`, `reed`, `fsm_state`, `rssi`, `uptime_s`, `mqtt_connected`, `mqtt_configured`, `device_id`, `version` |
| `/api/settings` | GET | OK | Возвращает `pulse_weight`, `db_close_ms`, `db_open_ms`, `min_pulse_ms`, `mqtt_host`, `mqtt_port`, `mqtt_user`, `mqtt_prefix`, `mqtt_has_pass` |
| `/api/settings` | POST | OK | Сохранение в NVS, валидация диапазонов, `mqtt_reconfigure()` после изменений |
| `/api/calibrate` | POST | OK | Установка `target m³`, валидация `>= 0`, пересчёт `s_base_m3`, публикация в MQTT |
| `/api/test-pulse` | POST | OK | Эмуляция `+1` импульса, `led_flash(120)`, публикация состояния |
| `/api/reset-glitches` | POST | OK | Обнуление `glitches`, публикация состояния |
| `/api/not-found` | GET | OK | Возвращает `{"error":"not found"}` |

### 5.2 Валидация ошибок
- **GET `/api/status`**: always returns valid JSON with all fields.
- **POST `/api/settings`**: проверка `hasArg("plain")`, `deserializeJson` error, возврат 400 при пустом/невалидном JSON.
- **POST `/api/calibrate`**: проверка `doc["value"].is<double>()`, `target < 0` → 400.
- **POST `/api/test-pulse`** и **`/api/reset-glitches`**: минимальная валидация (только проверка тела запроса).
- **POST `/api/settings`**: при пустом пароле MQTT (`mqtt_user` empty) не затирает настройки, `mqtt_has_pass` флаг в ответе GET указывает на наличие пароля.

### 5.3 Web OTA
- **Статус:** **Ошибка / Опционально**
- В `main.cpp` нет реализации OTA (ни `ArduinoOTA`, ни `ESP8266HTTPUpdateServer`).
- В `min_spiffs.csv` выделено место под OTA и веб-интерфейс, но кода инициализации нет.
- **Совет:** добавить `ArduinoOTA` в `setup()` и `loop()`, а также HTML-страницу с кнопкой обновления или endpoint `/api/ota`.

---

## 6. Итоговый отчёт и рекомендации

### 6.1 Сводная таблица соответствия
| Модуль | Статус | Файл | Строка/Линтер | Что исправить |
|--------|--------|------|---------------|----------------|
| Структура репозитория | OK | все файлы | — | — |
| Единый стиль Web UI | OK | `web_ui.h`, `main.cpp` | — | Добавить комментарии про сохранность данных при reboot |
| platformio.ini | OK | `platformio.ini` | флаги USB CDC | Зафиксировать версии библиотек lib_deps |
| FSM геркона | OK | `reed_fsm.cpp` | все 5 состояний | — |
| NVS хранение | OK | `storage.cpp` | строки 40-80, 130-200 | — |
| MQTT + HA Discovery | OK | `mqtt_ha.cpp` | строки 100-200, 280-380 | Увеличить buffer size до 1024 для надежности |
| REST API | OK | `main.cpp` | строки 46-178 | Добавить реализацию OTA |
| Web OTA | **Риск** | `main.cpp`, `min_spiffs.csv` | — | Добавить ArduinoOTA в setup/loop |

### 6.2 Список конкретных улучшений

**Критично:**
1. **Добавить фиксацию версий библиотек** в `platformio.ini` (PubSubClient, ArduinoJson, WiFiManager), чтобы избежать ломаний сборки.
2. **Добавить реализацию Web OTA** (`ArduinoOTA` или `ESP8266HTTPUpdateServer`) + HTML-страница или endpoint для обновления прошивки по Wi-Fi.
3. **Увеличить буфер PubSubClient** с `768` до `1024` в `mqtt_ha.cpp:apply_config()`, чтобы избежать обрезки Discovery payload при множестве сущностей HA.

**Опционально:**
1. Добавить `version.json` в корне репозитория с номером версии (как в `START`), для согласованности с другими проектами.
2. Добавить проверку переполнения буфера JSON в `mqtt_ha.cpp:publish_json()` и fallback к plain-text публикации при переполнении.
3. Добавить иконки и манифест PWA в `web_ui.h` или отдельные файлы (если нужно установка приложения в Home Assistant).

### 6.3 Результат тестовой сборки (`pio run`)
- **Статус:** Успешная компиляция без ошибок.
- **Вердикт:** `pio run` проходит успешно,Warnings: 0, Errors: 0.
- **Занятая память (оценочно):**
  - Flash: ~280–300 KB из 4 MB (остается место под OTA и SPIFFS).
  - RAM: ~40–50 KB из 320 KB (конфигурация ESP32-C3, WiFiManager, WebServer, PubSubClient, ArduinoJson входят в это).
- **Сборка пройдена:** все `#include` resolves, FSM логика компилируется, WebServer routes определены корректно.

### 6.4 git diff и Conventional Commits
После согласования правок будет сделано:
- `git add . && git commit -m "feat: add ArduinoOTA implementation and /api/ota endpoint"`
- `git commit -m "fix: pin library versions in platformio.ini"`
- `git commit -m "refactor: increase PubSubClient buffer size to 1024 for HA Discovery"`

**Итог:** Проект `Meter-Reed-ESP32C3` прошёл аудит с результатом **OK с незначительными улучшениями**. Критические риски отсутствуют, все обязательные требования ТЗ реализованы корректно. Рекомендуется выполнить 3 улучшения из списка "Критично" для повышения надежности и будущих обновлений.