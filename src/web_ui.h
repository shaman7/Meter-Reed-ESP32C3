/*
 * web_ui.h - Built-in standalone HTML/CSS/JS (PROGMEM)
 * Dark theme, compact single-screen mobile-friendly layout
 */

#ifndef WEB_UI_H
#define WEB_UI_H

#include <pgmspace.h>

static const char WEB_UI_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Счётчик газа</title>
    <style>
        :root {
            --bg: #0d1117;
            --bg-subtle: #161b22;
            --fg: #f0f6fc;
            --muted: #8b949e;
            --accent: #3fb950;
            --warning: #f85149;
            --amber: #fcd34d;
            --border: #30363d;
            --card: #21262d;
        }
        * { box-sizing: border-box; }
        body {
            margin: 0;
            padding: 16px;
            font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
            background: var(--bg);
            color: var(--fg);
            min-height: 100vh;
            display: flex;
            align-items: center;
            justify-content: center;
        }
        .container { width: 100%; max-width: 420px; }
        .header { text-align: center; margin-bottom: 16px; }
        .header h1 { font-size: 22px; font-weight: 600; margin: 0 0 4px; }
        .header p { color: var(--muted); font-size: 12px; margin: 0; }
        .card {
            background: var(--card);
            border: 1px solid var(--border);
            border-radius: 12px;
            padding: 20px;
        }
        .reading {
            text-align: center;
            font-size: 42px;
            font-weight: 700;
            font-variant-numeric: tabular-nums;
            color: var(--accent);
            margin: 4px 0 18px;
        }
        .reading .unit {
            font-size: 20px;
            font-weight: 500;
            color: var(--muted);
            margin-left: 6px;
        }
        .grid-3 {
            display: grid;
            grid-template-columns: repeat(3, 1fr);
            gap: 10px;
            text-align: center;
        }
        .stat .label {
            color: var(--muted);
            font-size: 11px;
            text-transform: uppercase;
            letter-spacing: 0.5px;
            margin-bottom: 4px;
        }
        .stat .value { font-size: 15px; font-weight: 600; }
        .ok { color: var(--accent); }
        .off { color: var(--muted); }
        .warn { color: var(--warning); }
        .amber { color: var(--amber); }
        .meta {
            display: flex;
            justify-content: space-between;
            margin-top: 16px;
            padding-top: 12px;
            border-top: 1px solid var(--border);
            font-size: 12px;
            color: var(--muted);
        }
        .buttons {
            margin-top: 16px;
            display: grid;
            grid-template-columns: 1fr 1fr 1fr;
            gap: 10px;
        }
        .btn {
            background: var(--bg-subtle);
            border: 1px solid var(--border);
            color: var(--fg);
            padding: 10px 8px;
            font-size: 13px;
            font-weight: 500;
            border-radius: 8px;
            cursor: pointer;
            transition: background 0.15s, border-color 0.15s;
        }
        .btn:hover { border-color: var(--accent); color: var(--accent); }
        .btn:active { transform: scale(0.98); }
        .btn-primary { background: var(--accent); color: #0d1117; border-color: var(--accent); font-weight: 600; }
        .btn-primary:hover { filter: brightness(1.08); color: #0d1117; }
        .toast {
            text-align: center;
            font-size: 12px;
            min-height: 18px;
            margin-top: 10px;
            color: var(--accent);
        }
        .modal {
            display: none;
            position: fixed;
            inset: 0;
            background: rgba(0, 0, 0, 0.72);
            justify-content: center;
            align-items: center;
            padding: 16px;
            z-index: 1000;
        }
        .modal.open { display: flex; }
        .modal-content {
            background: var(--card);
            border: 1px solid var(--border);
            border-radius: 12px;
            padding: 18px;
            width: 100%;
            max-width: 360px;
            max-height: 92vh;
            overflow-y: auto;
        }
        .modal h3 { margin: 0 0 12px; font-size: 17px; }
        .section-title {
            font-size: 11px;
            text-transform: uppercase;
            color: var(--muted);
            letter-spacing: 0.5px;
            margin: 12px 0 6px;
        }
        .field { margin-bottom: 8px; }
        .field label { display: block; font-size: 12px; color: var(--muted); margin-bottom: 3px; }
        .field input {
            width: 100%;
            padding: 7px 9px;
            background: var(--bg);
            border: 1px solid var(--border);
            color: var(--fg);
            border-radius: 6px;
            font-size: 13px;
        }
        .row-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
        .modal-buttons { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin-top: 12px; }
    </style>
</head>
<body>
    <div class="container">
        <div class="header">
            <h1>Счётчик газа</h1>
            <p id="device-info">Meter Reed · v2.2.0</p>
        </div>

        <div class="card">
            <div class="reading"><span id="value">0.000</span><span class="unit">m³</span></div>

            <div class="grid-3">
                <div class="stat">
                    <div class="label">Геркон</div>
                    <div class="value off" id="reed-state">РАЗОМКНУТ</div>
                </div>
                <div class="stat">
                    <div class="label">MQTT</div>
                    <div class="value off" id="mqtt-state">ВЫКЛЮЧЕНО</div>
                </div>
                <div class="stat">
                    <div class="label">RSSI</div>
                    <div class="value amber" id="rssi-value">—</div>
                </div>
            </div>

            <div class="meta">
                <span>Импульсы: <strong id="pulses-count">0</strong></span>
                <span>Помехи: <strong id="glitches-count" class="warn">0</strong></span>
                <span>Работа: <strong id="uptime">—</strong></span>
            </div>
        </div>

        <div class="buttons">
            <button class="btn" onclick="simulatePulse()">+1 импульс</button>
            <button class="btn" onclick="resetGlitches()">Сброс помех</button>
            <button class="btn" onclick="openSettings()">Настройки</button>
        </div>

        <div class="toast" id="toast"></div>
    </div>

    <div class="modal" id="settings-modal">
        <div class="modal-content">
            <h3>Настройки</h3>

            <div class="section-title">Калибровка</div>
            <div class="row-2">
                <div class="field">
                    <label for="calib-value">Текущее показание (м³)</label>
                    <input type="number" step="0.001" id="calib-value" placeholder="1234.567">
                </div>
                <div class="field" style="display:flex;align-items:flex-end;">
                    <button class="btn btn-primary" style="width:100%;" onclick="applyCalibrate()">Установить</button>
                </div>
            </div>

            <div class="section-title">Импульс и фильтрация</div>
            <div class="row-2">
                <div class="field">
                    <label for="s-weight">Объём (м³/импульс)</label>
                    <input type="number" step="0.001" id="s-weight">
                </div>
                <div class="field">
                    <label for="s-min-int">Мин. интервал (мс)</label>
                    <input type="number" id="s-min-int">
                </div>
                <div class="field">
                    <label for="s-db-close">Фильтрация замыкания (мс)</label>
                    <input type="number" id="s-db-close">
                </div>
                <div class="field">
                    <label for="s-db-open">Фильтрация размыкания (мс)</label>
                    <input type="number" id="s-db-open">
                </div>
            </div>

            <div class="section-title">MQTT</div>
            <div class="row-2">
                <div class="field">
                    <label for="s-mqtt-host">Адрес брокера</label>
                    <input type="text" id="s-mqtt-host" placeholder="192.168.1.10">
                </div>
                <div class="field">
                    <label for="s-mqtt-port">Порт</label>
                    <input type="number" id="s-mqtt-port" placeholder="1883">
                </div>
                <div class="field">
                    <label for="s-mqtt-user">Пользователь</label>
                    <input type="text" id="s-mqtt-user">
                </div>
                <div class="field">
                    <label for="s-mqtt-pass">Пароль</label>
                    <input type="password" id="s-mqtt-pass">
                </div>
            </div>
            <div class="field">
                <label for="s-mqtt-prefix">Префикс топиков</label>
                <input type="text" id="s-mqtt-prefix" placeholder="shaman/gas">
            </div>

            <div class="modal-buttons">
                <button class="btn btn-primary" onclick="saveSettings()">Сохранить</button>
                <button class="btn" onclick="closeSettings()">Закрыть</button>
            </div>
        </div>
    </div>

    <script>
        function toast(msg, isErr) {
            const el = document.getElementById('toast');
            el.style.color = isErr ? 'var(--warning)' : 'var(--accent)';
            el.textContent = msg;
            clearTimeout(window._tt);
            window._tt = setTimeout(() => { el.textContent = ''; }, 2500);
        }

        function formatUptime(sec) {
            const d = Math.floor(sec / 86400);
            const h = Math.floor((sec % 86400) / 3600);
            const m = Math.floor((sec % 3600) / 60);
            const s = sec % 60;
            if (d > 0) return `${d} д ${h} ч`;
            if (h > 0) return `${h} ч ${m} мин`;
            if (m > 0) return `${m} мин ${s} с`;
            return `${s} с`;
        }

        async function fetchStatus() {
            try {
                const res = await fetch('/api/status');
                const data = await res.json();
                document.getElementById('value').textContent = Number(data.total_m3).toFixed(3);
                document.getElementById('pulses-count').textContent = data.pulses;
                document.getElementById('glitches-count').textContent = data.glitches;
                document.getElementById('rssi-value').textContent = `${data.rssi} dBm`;
                document.getElementById('uptime').textContent = formatUptime(data.uptime_s);

                const reedEl = document.getElementById('reed-state');
                reedEl.textContent = data.reed === 'ON' ? 'ЗАМКНУТ' : 'РАЗОМКНУТ';
                reedEl.className = 'value ' + (data.reed === 'ON' ? 'ok' : 'off');

                const mqttEl = document.getElementById('mqtt-state');
                mqttEl.textContent = data.mqtt_connected ? 'ПОДКЛЮЧЕНО' : (data.mqtt_configured ? 'ОШИБКА' : 'ВЫКЛЮЧЕНО');
                mqttEl.className = 'value ' + (data.mqtt_connected ? 'ok' : (data.mqtt_configured ? 'warn' : 'off'));

                if (data.device_id && data.version) {
                    document.getElementById('device-info').textContent = `${data.device_id} · v${data.version}`;
                }
            } catch (e) {
                console.error('Ошибка получения состояния:', e);
            }
        }

        async function simulatePulse() {
            await fetch('/api/test-pulse', { method: 'POST' });
            toast('Добавлен тестовый импульс');
            fetchStatus();
        }

        async function resetGlitches() {
            await fetch('/api/reset-glitches', { method: 'POST' });
            toast('Счётчик помех сброшен');
            fetchStatus();
        }

        async function openSettings() {
            try {
                const res = await fetch('/api/settings');
                const s = await res.json();
                document.getElementById('s-weight').value = s.pulse_weight;
                document.getElementById('s-db-close').value = s.db_close_ms;
                document.getElementById('s-db-open').value = s.db_open_ms;
                document.getElementById('s-min-int').value = s.min_pulse_ms;
                document.getElementById('s-mqtt-host').value = s.mqtt_host || '';
                document.getElementById('s-mqtt-port').value = s.mqtt_port || 1883;
                document.getElementById('s-mqtt-user').value = s.mqtt_user || '';
                document.getElementById('s-mqtt-pass').value = '';
                document.getElementById('s-mqtt-prefix').value = s.mqtt_prefix || 'shaman/gas';
            } catch (e) {
                toast('Не удалось загрузить настройки', true);
            }
            document.getElementById('settings-modal').classList.add('open');
        }

        function closeSettings() {
            document.getElementById('settings-modal').classList.remove('open');
        }

        async function applyCalibrate() {
            const raw = document.getElementById('calib-value').value;
            if (raw === '') return;
            const value = parseFloat(raw);
            if (isNaN(value) || value < 0) {
                toast('Некорректное значение', true);
                return;
            }
            const res = await fetch('/api/calibrate', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({ value })
            });
            if (res.ok) {
                toast('Показание откалибровано');
                document.getElementById('calib-value').value = '';
                fetchStatus();
            } else {
                toast('Ошибка калибровки', true);
            }
        }

        async function saveSettings() {
            const body = {
                pulse_weight: parseFloat(document.getElementById('s-weight').value),
                db_close_ms: parseInt(document.getElementById('s-db-close').value, 10),
                db_open_ms: parseInt(document.getElementById('s-db-open').value, 10),
                min_pulse_ms: parseInt(document.getElementById('s-min-int').value, 10),
                mqtt_host: document.getElementById('s-mqtt-host').value.trim(),
                mqtt_port: parseInt(document.getElementById('s-mqtt-port').value, 10) || 1883,
                mqtt_user: document.getElementById('s-mqtt-user').value.trim(),
                mqtt_prefix: document.getElementById('s-mqtt-prefix').value.trim()
            };
            const pass = document.getElementById('s-mqtt-pass').value;
            if (pass.length > 0) body.mqtt_pass = pass;

            const res = await fetch('/api/settings', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify(body)
            });
            if (res.ok) {
                toast('Настройки сохранены');
                closeSettings();
                fetchStatus();
            } else {
                toast('Не удалось сохранить настройки', true);
            }
        }

        document.addEventListener('DOMContentLoaded', () => {
            fetchStatus();
            setInterval(fetchStatus, 2000);
        });
    </script>
</body>
</html>
)rawliteral";

#endif // WEB_UI_H
