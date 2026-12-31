# Meter-Reed-ESP32C3 — техническое задание Firmware 2.3.0

Статус: согласованное ТЗ; это НЕ подтверждение готовности функций.
Репозиторий: https://github.com/shaman7/Meter-Reed-ESP32C3
Рабочая ветка: `feature/firmware-2.3.0`
PR: https://github.com/shaman7/Meter-Reed-ESP32C3/pull/7
База: рабочая версия 2.2.2 из `feature/cyd-tft-display-2.2.0`.

## 1. Цель и платформы

Развить существующий Meter-Reed в универсальный контроллер импульсного счётчика газа с веб-панелью, MQTT, Home Assistant и расширяемым GPIO Manager.

Две независимые PlatformIO-конфигурации:
- `cyd`: ESP32-2432S028R (CYD), TFT 2.8" и XPT2046 Touch — текущая плата разработки/тестирования.
- `esp32c3`: конечная ESP32-C3 Mini без дисплея.

Общие модули: Reed/pulse processing, расчёты, NVS, Wi-Fi, Web, MQTT, HA, GPIO Manager, диагностика. TFT/Touch компилируются только для CYD. C3 не публикует TFT-сущности HA.

Не считать `esp32-c3-devkitm-1` точной схемой пользовательской C3 Mini. Точная разновидность платы пока не подтверждена; неизвестные GPIO маркировать как неподтверждённые/запрещённые до проверки схемы.

## 2. Сохранение версии 2.2.2

До изменений изучить текущие исходники и сохранить работающие:
- геркон, фильтрацию, импульсы и расчёты;
- сохранение показаний и настроек NVS;
- Wi-Fi, AP и Web;
- MQTT и Home Assistant Discovery;
- существующие MQTT topics и стабильные unique_id.

В `src/storage.cpp` сохранить исправление: пустые необязательные MQTT-поля корректно удаляют ключ NVS, а не трактуются как ошибка `putString()`.

Не переписывать рабочие модули без необходимости. Не менять topics/unique_id без обоснованной необходимости и миграционного плана.

## 3. CYD: TFT и Touch

Главный экран должен показывать крупные показания газа, количество импульсов, состояние геркона, Wi-Fi status/RSSI, MQTT status, IP, uptime, свободную память (КБ), firmware version. Обновление — без постоянной перезагрузки экрана.

Сенсорная коррекция:
- кнопки `+` и `−`, настраиваемый шаг, опциональное ускорение при удержании;
- меняет сохранённое значение счётчика, НЕ генерирует искусственные импульсы;
- защита от случайных повторных нажатий и подтверждение;
- запись в NVS и синхронизация TFT/Web/MQTT/HA;
- отделить ручную коррекцию от реального pulse count.

Меню: Главный экран, Коррекция, Настройки дисплея, Информация.

Перенести XPT2046 Touch из `shaman7/BMS-CYD`, предварительно изучив `src/modules/display/display_module.cpp` и `platformio.ini`: отдельная SPI-шина, RAW calibration, inversion/swap XY, Z threshold, debounce/filter, расширение hit-area, восстановление SPI TFT после чтения Touch. Перепроверить RAW bounds перед переносом. Не изобретать типовую распиновку и не калибровать заново без необходимости. Адаптировать координаты под ориентацию Meter-Reed: rotation=3 (у BMS-CYD ориентация иная).

## 4. Аппаратный профиль CYD — проверенные параметры Meter-Reed

TFT: ILI9341_2, 320x240, TFT_eSPI, `rotation=3`, `invertDisplay(true)`.
- TFT MOSI GPIO13
- TFT SCLK GPIO14
- TFT CS GPIO15
- TFT DC GPIO2
- Backlight GPIO21, PWM 5 kHz, 8-bit, LEDC channel 7, начальная яркость 70% (179)
- Reed GPIO22, active LOW
- BOOT GPIO0
- Touch CS GPIO33
- Touch IRQ GPIO36
- Touch MOSI GPIO32
- Touch MISO GPIO39
- Touch CLK GPIO25

Не заменять профиль настройками из другого проекта. Другие GPIO, в том числе RGB-периферия, сверять с фактической схемой/исходниками до объявления свободными.

## 5. CYD: настройки дисплея

Отдельное хранилище NVS, не смешивать с показаниями, MQTT и фильтрами.
- Яркость 0–100%, плавный slider и +/-; немедленное применение, NVS.
- Поворот на 180° относительно текущей ориентации; TFT и Touch координаты должны изменяться согласованно.
- Темы STANDARD (тёмная/голубая), GREEN, AMBER, MONO.
- Автозатемнение/таймер бездействия, возврат на главный экран, обычный/крупный размер показаний, сброс настроек.
Настройки доступны из TFT и Web. Для HA — brightness и rotation, theme select при безопасной реализации.

## 6. Web UI

Адаптивная тёмная панель на русском языке, мобильный и desktop layout.
Главная: показания, pulses, Reed, Wi-Fi, MQTT, IP, RSSI, uptime, free heap, firmware version.
Разделы: MQTT; калибровка/коррекция; Reed/filter; GPIO Manager; TFT settings только CYD; device info.
Подтверждение reboot; понятные ошибки сохранения/подключения. Изменения согласованы с NVS, MQTT и HA. Не удалять существующие функции интерфейса.

## 7. GPIO Manager

Отдельный расширяемый модуль и Web UI:
- выбор GPIO только из разрешённого списка конкретного hardware profile;
- проверка конфликтов, допустимого направления и input-only ограничений;
- блокировка system/BOOT/strapping/USB/Flash/TFT/Touch/Reed и реально занятых pins;
- конфигурация в NVS; при смене профиля обязательная повторная валидация, не применять старые назначения вслепую;
- безопасное состояние выходов при старте/ошибке; relay OFF по умолчанию.

Первая итерация драйверов: DS18B20 (несколько на одной OneWire-шине), Digital Input, Relay через драйвер. Архитектурно предусмотреть leak, door, PIR, external pulse, ADC, buzzer, LED, automation output. I2C-устройства (например BMP280) оформлять как шину с парой GPIO, не одиночный pin.

Электробезопасность: не подавать 5V на GPIO ESP32; реле/индуктивные нагрузки — через драйвер; ADC — с проверкой диапазона и защитой/делителем; DS18B20 — с корректным pull-up.

## 8. Home Assistant / MQTT Discovery

Проверить `src/mqtt_ha.cpp`, расширять без ненужного изменения существующих discovery topics/unique_id.
Сущности:
- Gas Total, Pulse Count;
- Reed Binary Sensor;
- Glitches;
- Wi-Fi RSSI, IP, Uptime, Free Heap, Firmware Version;
- Wi-Fi/MQTT reconnect counters, last MQTT error, last pulse timestamp.

MQTT status предпочтительно выражать через availability/online state, не создавать рекурсивную сущность на собственном MQTT канале.
Только CYD: TFT brightness Number, rotation Select/Number, theme Select с state/command topics.
C3: TFT entities отсутствуют.
Daily statistics добавлять только при достоверной синхронизации времени (NTP/RTC) и корректном timezone; не имитировать локальную дату. Не создавать дубли Discovery сущностей.

## 9. Документация

README на русском и `docs/GPIO_PROFILES.md` должны документировать обе платы отдельно:
- занятые, запрещённые, условно доступные GPIO;
- допустимые назначения и причины ограничений;
- периферию CYD и ограничения C3 Mini;
- схемы DS18B20 и реле;
- MQTT topics/payloads, API/HA Discovery, важные ограничения.

Для C3 Mini не утверждать точную pin map до идентификации платы/схемы. Документация отражает только реально реализованное; планируемое маркировать как план. Обновить CHANGELOG 2.3.0.

## 10. Последовательность работ

1. Аудит: `platformio.ini`, `src/main.cpp`, display, storage, web, MQTT/HA, BMS-CYD Touch, аппаратные профили. Исправить недостоверные GPIO утверждения.
2. CYD Touch/TFT, меню, коррекция, настройки дисплея.
3. Web UI и синхронизация настроек.
4. GPIO Manager foundation + DS18B20 + Digital Input + Relay.
5. HA Discovery и диагностика.
6. README/GPIO_PROFILES/CHANGELOG, сборки и тесты.

## 11. Git workflow и запреты

Работать в `feature/firmware-2.3.0`, PR #7, основанном на `feature/cyd-tft-display-2.2.0`. Не пушить в `main`, не менять базу PR и не merge без явного разрешения пользователя. Делать логические коммиты. Перед правкой читать актуальные исходники, не угадывать API и pinout.

## 12. Критерии приёмки

- Сохранена функциональность 2.2.2.
- PlatformIO builds `cyd` и `esp32c3`.
- TFT/Touch работают на CYD; C3 не содержит TFT dependencies/entities.
- Коррекция не создаёт искусственные pulses, корректно сохраняется/синхронизируется.
- Яркость, rotation, themes и прочие настройки сохраняются.
- Web UI работает на мобильном и desktop.
- GPIO Manager блокирует опасные/конфликтующие назначения; первые три драйвера реализованы.
- MQTT/HA без дублирования сущностей и регрессий.
- Документация соответствует коду.

В отчёте отдельно перечислить: реализовано, собралось, software-tested, CYD hardware-tested, C3 hardware-tested, не проверено. Не заявлять BUILD SUCCESS без реальной сборки и HARDWARE VERIFIED без физической проверки.
