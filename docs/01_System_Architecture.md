# System Architecture: Smart Desk Clock & Workspace Companion


---

## 1. Project Overview & Problem Statement

Students and office workers spend **6–10 hours daily** at their desks, where suboptimal workspace conditions directly reduce focus and harm health:
- **Insufficient desk lighting** (`< 150 lux`) causes eye strain.
- **Elevated room temperature** (`> 33 °C`) increases fatigue.
- **Prolonged sedentary sitting** (`> 60 minutes` continuous presence without breaks) harms posture and concentration.
- **Lack of structured focus intervals** reduces study/work productivity.

### Our Hybrid IoT Solution
We built a **2-Node ESP32-S3 + PC Local Gateway + CoreIOT Cloud** system (**Smart Desk Clock & Multi-Node Workspace Environment Monitoring System**) combining:
1. **Node 2 — Wireless Environment & Presence Satellite** (`firmware/node2_env_sensor/`): Battery/USB-powered sensor node measuring temperature, humidity, illuminance, and human presence, transmitting via **ESP-NOW (`T06`)** and **BLE GATT (`T03`)**.
2. **Node 1 — Smart Desk Clock Main Station** (`firmware/node1_smart_clock/`): Desk unit running NTP Clock, 25-minute Pomodoro timer, 16×2 I2C LCD, NeoPixel RGB Desk Lamp, Active Buzzer, **On-Device Web Server (`T07`)**, and **CoreIOT HTTP OTA (`T14`)**.
3. **PC Local IoT Gateway & Event Dashboard** (`gateway/`): Python **Serial ↔ MQTT Gateway (`T08`)**, **SQLite Stateful Event Logger (`N06`)**, and **Streamlit Local UI (`T10`)**.
4. **CoreIOT Cloud Platform** (`coreiot/`): Remote **Dashboard & RPC (`T11`)**, **Root Rule Chain Smart Auto-Lamp (`T12`)**, and **Workspace Alert + Hysteresis + Discord Webhook (`T13`)**.

---

## 2. Hybrid IoT System Architecture Diagram

```mermaid
flowchart TB
    subgraph LocalLayer["Layer 1 & 2: Local Workspace (ESP32-S3 YoloUNO)"]
        N2["Node 2: Sensor Satellite<br/>- DHT20 Temp/Humi (I2C 0x38)<br/>- MS-CDS05 Light Sensor (Analog GPIO 1)<br/>- AM312 PIR Presence (GPIO 18)<br/>- BLE GATT Server (T03)<br/>- ESP-NOW Sender (T06)"]
        N1["Node 1: Smart Desk Clock<br/>- 16x2 LCD (I2C 0x27)<br/>- NeoPixel RGB Lamp (GPIO 45)<br/>- Active Buzzer (GPIO 10) &amp; BOOT (GPIO 0)<br/>- On-Device Web Server (T07, Port 80)<br/>- Direct Wi-Fi NTP &amp; OTA Client (T14)"]
        PhoneBLE["Smartphone (nRF Connect)<br/>BLE Live Sensor Client"]
        LocalBrowser["Phone / PC Browser<br/>Offline Control (No Internet)"]

        N2 -- "ESP-NOW 21B Struct<br/>Every 5s (T06)" --> N1
        N2 -. "BLE GATT Notify<br/>JSON Payload (T03)" .-> PhoneBLE
        LocalBrowser <-->|"Wi-Fi AP: SmartDesk_Clock_AP<br/>HTTP 192.168.4.1 (T07)"| N1
    end

    subgraph GatewayLayer["Layer 3: PC Local IoT Gateway (Python + SQLite)"]
        GW["PC Gateway Bridge (T08)<br/>gateway_main.py<br/>- pyserial (115200 baud) / SIM<br/>- paho-mqtt Client (QoS 1)"]
        DB["SQLite Storage (N06)<br/>smart_desk.db<br/>- telemetry, events, commands"]
        UI["Streamlit Local UI (T10 / N06)<br/>dashboard_app.py<br/>- http://localhost:8501 (5s refresh)"]

        N1 <-->|"USB Serial Only<br/>115200 baud JSON / RPC + ACK"| GW
        GW <-->|"Read/Write + 0.5s Cmd Queue"| DB
        DB <-->|"Metrics, Charts, Events, CSV"| UI
    end

    subgraph CloudLayer["Layer 4: CoreIOT Cloud (app.coreiot.io)"]
        Core["CoreIOT Platform<br/>- SmartDesk Dashboard &amp; RPC (T11)<br/>- Root Rule Chain Auto-Lamp (T12)<br/>- Hysteresis Alert Engine (T13)<br/>- OTA Firmware Repository (T14)"]
        Discord["Discord Channel<br/>Webhook Notification (T13)"]

        GW <-->|"MQTT Port 1883<br/>Telemetry, Attributes &amp; RPC"| Core
        N1 <-->|"Direct Wi-Fi STA (HTTP REST)<br/>NTP (pool.ntp.org) &amp; OTA .bin (T14)"| Core
        Core -- "HTTPS POST (On Alarm Created)<br/>TbRestApiCallNode (T13)" --> Discord
    end
```

> [!NOTE]
> **Implementation Reality Check vs. Early Design**:
> - **PC Gateway Transport**: `gateway/` communicates with Node 1 strictly over **USB Serial** (`pyserial` at `115200` baud) or the built-in `SimulatedNode` (`--port SIM`). There is no `bleak` BLE client inside `gateway/`; BLE (`T03`) is served by Node 2 directly to smartphones (`nRF Connect`) or external BLE scanners.
> - **T13 Alert Channel**: Production CoreIOT RuleChain sends notifications to a **Discord Webhook** (`t13_transform_discord.js`), rather than Telegram or Email.

---

## 3. Detailed Layer & Protocol Breakdown

### 3.1. Layer 1 — Node 2: Wireless Environment & Presence (`firmware/node2_env_sensor/`)

- **Board & Runtime**: YoloUNO (`esp32-s3-devkitc-1`, `240 MHz`, 16 MB QIO Flash, 8 MB Octal PSRAM), `NODE2_FW_VERSION = "1.0.0"`, `TELEMETRY_INTERVAL_MS = 5000`.
- **FreeRTOS Tasks (Core 1)**:
  - `TelemetryTask` (`taskTelemetrySender`, stack `8192 B`, priority `2`): Polls every `50 ms`, samples sensors every `5000 ms`, transmits ESP-NOW packet, updates BLE GATT characteristic, and blinks `GPIO 48` for `50 ms` (paused while `test100` benchmark runs).
  - `SerialCliTask` (`taskSerialCli`, stack `4096 B`, priority `1`): Polls Serial CLI every `50 ms` (`help`, `status`, `scan`, `sync`, `test100`, `mac XX:XX:XX:XX:XX:XX [ch]`).

#### ESP-NOW Wireless Link (`T06` — `espnow_sender.cpp`)
- **21-Byte Packed Payload** (`SensorPacket` with `__attribute__((packed))`):
  ```cpp
  struct __attribute__((packed)) SensorPacket {
      float temperature;     // 4 B (°C)
      float humidity;        // 4 B (%)
      float light_lux;       // 4 B (lux)
      bool presence;         // 1 B (true/false)
      uint32_t seq;          // 4 B (sequence number)
      uint32_t timestamp_ms; // 4 B (sender uptime ms)
  };
  ```
- **Auto-Channel Sync**: On boot (or via `sync` CLI), `syncChannelWithNode1AP()` scans Wi-Fi networks (`150 ms` active scan) for `"SmartDesk_Clock_AP"` and locks Node 2's radio (`esp_wifi_set_channel`) onto Node 1's active Wi-Fi channel (`1..13`), defaulting to channel `1` if not found.
- **MAC-Layer Latency & Benchmark (`test100`)**: Records `s_sendStartUs = micros()` before `esp_now_send()` and computes round-trip MAC ACK latency in `onEspNowDataSent`. `test100` transmits `100` packets (`seq = 1..100`) at `35 ms` intervals and prints delivered count, packet loss `%`, and avg/min/max latency.

#### BLE GATT Server (`T03` — `ble_server.cpp`)
- **Advertised Name**: `"SmartDesk_Node2_BLE"` (automatically restarts advertising on client disconnect).
- **GATT Identifiers**:
  - Service UUID: `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
  - Characteristic UUID: `beb5483e-36e1-4688-b7f5-ea07361b26a8` (`PROPERTY_READ | PROPERTY_NOTIFY`, with CCCD `0x2902`).
- **Payload Format** (UTF-8 JSON, up to 96 bytes, updated every `5 s`):
  ```json
  {"temp":28.5,"humi":60.0,"lux":300,"pres":0,"seq":1}
  ```

---

### 3.2. Layer 2 — Node 1: Smart Desk Clock, Local Web (`T07`) & OTA (`T14`) (`firmware/node1_smart_clock/`)

- **Board & Runtime**: YoloUNO (`esp32-s3-devkitc-1`, `240 MHz`, 16 MB QIO Flash, 8 MB Octal PSRAM), `FIRMWARE_TITLE = "SmartDeskClock"`, `FIRMWARE_VERSION = "1.0.0"` (updated to `"1.1.0"` via OTA).
- **FreeRTOS Tasks (All Pinned to Core 1)**:
  | Task Name | Function | Stack | Priority | Behavior |
  | :--- | :--- | :---: | :---: | :--- |
  | `ClockPomodoro` | `taskClockPomodoro` | `4096 B` | `2` | `50 ms` tick; polls `BOOT` button (`GPIO 0`), manages non-blocking buzzer timer, updates `1 s` NTP/offline clock (`08:30:00` fallback), Pomodoro state machine, `sit_minutes`, Alarm check at `ss == 0`, and 16×2 LCD refresh. |
  | `WebServerT07` | `taskWebServer` | `8192 B` | `1` | `20 ms` tick; services HTTP clients on Port `80`, monitors STA Wi-Fi connection (`18 s` timeout), syncs NTP (`pool.ntp.org`, `GMT+7`), and reports `fw_state = "UPDATED"` to CoreIOT. |
  | `GatewayBridge` | `taskGatewaySerialBridge` | `8192 B` | `1` | `50 ms` tick; processes incoming USB Serial JSON RPC or interactive CLI commands, emits JSON telemetry every `5000 ms`, toggles Status LED (`GPIO 48`). |

- **Pomodoro, Lamp & Alarm State Machine (`clock_pomodoro.cpp`)**:
  - **Focus (`25:00`)**: NeoPixel Warm White `(255, 220, 180)`.
  - **Break (`05:00`)**: Auto-transitions when Focus hits `00:00` with `600 ms` beep and NeoPixel Green `(0, 255, 100)`.
  - **Alarm**: Triggers at `ss == 0` when enabled, sets NeoPixel Red `(255, 40, 40)` + `800 ms` beep.
  - **Sitting Tracker**: Increments `sit_seconds` / `sit_minutes` while `presence == true`; resets to `0` when `presence == false`.
  - **16×2 LCD Layout** (guarded by `g_hasLocalLCD`): Row 0 `"HH:MM:SS PMM:SS"`, Row 1 `"TT.TC HH% LLLlx "`.

#### On-Device Web Server (`T07` — `mainserver.cpp`, `web_ui.h`)
- **Wi-Fi Mode**: `WIFI_AP_STA` simultaneously — Access Point `"SmartDesk_Clock_AP"` (default password `"12345678"`, IP `http://192.168.4.1/`) stays active alongside optional STA LAN connection.
- **PROGMEM Offline UI**: Self-contained HTML5/CSS3/Inline SVG/Vanilla JS stored in Flash (`web_ui.h`), polling `/sensors` every `2000 ms` with zero external CDN dependencies.
- **HTTP GET Endpoints**:
  - `GET /` — Main SmartDeskClock Dashboard (clock, Pomodoro ring, 30-sample SVG sparklines, RGB color picker + presets, alarm, diagnostics)
  - `GET /sensors` — Full live JSON state (`fw`, `fw_title`, `clock`, `pomo`, `pomo_sec`, `pomo_total`, `pomo_state`, `temp`, `hum`, `lux`, `presence`, `sit_minutes`, `lamp`, `lamp_r/g/b`, `buzzer_muted`, `alarm`, `alarm_enabled`, `alarm_ringing`, `sensor_src`, `mac`, `ap_ip`, `sta_ip`, `sta_connected`, `sta_ssid`, `wifi_ch`, `ota_status`)
  - `GET /toggle?target=lamp|pomo` — Toggle Desk Lamp or Pomodoro Focus/Idle
  - `GET /reset-pomo` — Reset & start `25:00` Focus session *(on `feat/node1`)*
  - `GET /lamp-color?r=<0-255>&g=<0-255>&b=<0-255>` — Set RGB color and turn lamp ON
  - `GET /mute` or `GET /mute?state=<0|1>` — Toggle or explicitly set buzzer mute *(on `feat/node1`)*
  - `GET /set-alarm?hour=<0-23>&min=<0-59>&enabled=<0|1>` (or `&toggle=1`) — Set/toggle alarm
  - `GET /settings` — Wi-Fi STA configuration & CoreIOT OTA console page
  - `GET /connect?ssid=<ssid>&pass=<pass>` — Connect STA Wi-Fi & trigger `configTime(25200, 0, "pool.ntp.org")`
  - `GET /ota` or `GET /ota?url=<url>` — Trigger CoreIOT OTA (`url` empty) or custom `.bin` HTTP/HTTPS OTA

#### USB Serial JSON / RPC Protocol (`115200 baud` — `main.cpp`)
- **Node 1 → PC Gateway (Every `5000 ms`)**:
  ```json
  {"type":"telemetry","fw":"1.0.0","temperature":28.5,"humidity":60.0,"light":300.0,"presence":1,"lamp":true,"buzzer_muted":false,"pomodoro":"focus","pomodoro_left":1480,"sit_minutes":12,"seq":42,"dht20_local":0}
  ```
- **PC Gateway → Node 1 RPC Commands** (accepts `cmd` or `method`, `value` or `params`):
  - `setLamp` (`true`/`false`) → replies `{"type":"ack","cmd":"setLamp","value":true}`
  - `muteBuzzer` (`true`/`false`) → replies `{"type":"ack","cmd":"muteBuzzer","value":true}`
  - `togglePomodoro` → replies `{"type":"ack","cmd":"togglePomodoro","value":true}`
  - `resetPomodoro` → replies `{"type":"ack","cmd":"resetPomodoro","value":true}`
  - `ota` (`{"cmd":"ota","url":"..."}`) → invokes `performOTAUpdate(url)`
- **Interactive CLI**: `help`, `status`, `scan`, `lamp on`, `lamp off`, `pomo`, `ota [url]`.

#### CoreIOT HTTP OTA Flow (`T14` — `ota_updater.cpp`)
1. Verifies Wi-Fi STA is connected and `COREIOT_ACCESS_TOKEN` is configured.
2. **Attribute Check**: `GET http://app.coreiot.io/api/v1/<TOKEN>/attributes?sharedKeys=fw_title,fw_version` (`8 s` timeout). Compares `shared.fw_title` & `shared.fw_version` against `FIRMWARE_TITLE` (`"SmartDeskClock"`) & `FIRMWARE_VERSION`.
3. **Download & Flash**: Turns NeoPixel **Purple `(180, 0, 255)`**, reports `fw_state = "DOWNLOADING"`, and runs `httpUpdate.update()` against `http://app.coreiot.io/api/v1/<TOKEN>/firmware?title=<title>&version=<version>` (`HTTPC_STRICT_FOLLOW_REDIRECTS`, `rebootOnUpdate(false)`).
4. **Telemetry & Reboot**: Posts `current_fw_title`, `current_fw_version`, and `fw_state` (`"DOWNLOADING"` → `"UPDATING"` → `"UPDATED"` on Wi-Fi reconnect, or `"FAILED"` + `fw_error`), plays a `400 ms` beep, and calls `ESP.restart()`.

---

### 3.3. Layer 3 — PC Local IoT Gateway (`T08`) & Local Dashboard (`T10`, `N06`) (`gateway/`)

- **Python Stack** (`requirements.txt`): `paho-mqtt>=2.0`, `pyserial>=3.5`, `python-dotenv>=1.0`, `pandas>=2.0`, `streamlit>=1.48`, `altair>=5.0`.
- **Gateway Bridge (`gateway_main.py`, `node1_link.py`, `protocol.py`)**:
  - **Transport**: `SerialLink(SERIAL_PORT, 115200)` or `SimulatedNode(period=5.0)` (`--port SIM`); supports `--no-mqtt` for offline testing.
  - **MQTT Broker**: `app.coreiot.io:1883`, client ID `"SMART_DESK_GATEWAY"`, username = `COREIOT_ACCESS_TOKEN`, QoS `1`, keepalive `60 s`, reconnect backoff `1–30 s`.
  - **MQTT Topics**:
    - Publish telemetry: `v1/devices/me/telemetry` (normalized sensor/clock JSON + `{"last_event": type, "last_event_msg": msg}` when an event opens).
    - Publish attributes: `v1/devices/me/attributes` (`{"lamp_state": bool}` on lamp state change).
    - RPC subscribe/respond: `v1/devices/me/rpc/request/+` → `v1/devices/me/rpc/response/<req_id>`.
  - **RPC Routing**: Handles `setLamp`, `getLamp`, `muteBuzzer`, `getBuzzerMuted`, `resetPomodoro`, `getPomodoro`, and `getState` from both CoreIOT RPC and the local SQLite command queue (`0.5 s` poll in `_command_queue_loop`).

- **SQLite Storage & Stateful Event Logger (`N06` — `event_logger_db.py`, `smart_desk.db`)**:
  - **Tables**:
    - `telemetry(ts, temperature, humidity, light, presence, lamp, buzzer_muted, pomodoro, pomodoro_left, sit_minutes)`
    - `events(id, ts, event_type, severity, message, value, ended_ts)`
    - `commands(id, ts, cmd, value, source, status)` (`status`: `'pending'` / `'sent'`)
  - **Open/Close Event Rules** (logs 1 row per episode instead of spamming every 5 s):
    - `LOW_LIGHT` (`warning`): `light < 150` AND `presence == 1`
    - `HIGH_TEMP` (`critical`): `temperature > 33.0`
    - `LONG_SITTING` (`warning`): `sit_minutes > 60`
    - `POMODORO_DONE` (`info`): instantaneous transition `pomodoro`: `"focus"` → `"break"`

- **Streamlit Local UI (`T10` + `N06` — `dashboard_app.py`)**:
  - Served at `http://localhost:8501` with `@st.fragment(run_every=5)` auto-refresh (online status `< 15 s` telemetry age).
  - Displays 6 live metric cards, 2 Altair time-series charts (Asia/Saigon UTC+7, selectable `15 min | 1 hour | 6 hours | 24 hours`), latest 5 events, 5 local control buttons (`Lamp ON`, `Lamp OFF`, `Mute buzzer`, `Unmute buzzer`, `Reset Pomodoro`), filterable daily event history with durations & counts, last-50 command audit log, and **CSV downloads** (`events_<date>.csv`, `telemetry_<date>.csv`).

---

### 3.4. Layer 4 — CoreIOT Cloud (`T11`, `T12`, `T13`) (`coreiot/`)

- **Device Profile (`device_profile.json`)**: Uses the `default` profile (`transportType: DEFAULT`), routing incoming `Post telemetry` messages into **Root Rule Chain** (`smart_desk_rulechain.json`).
- **Remote Dashboard (`T11` — `smart_desk_dashboard.json`, `"SmartDesk Dashboard"`)**: 11 widgets total:
  - **7 Value Cards**: `temperature` (°C), `humidity` (%), `light` (lx), `pomodoro`, `last_event`, `presence`, `lamp` (*Desk lamp state*).
  - **1 Time-Series Chart**: `temperature`, `humidity`, `light`.
  - **2 RPC Single Switches** (`5000 ms` timeout): **Desk Lamp** (`getLamp` / `setLamp`) and **Mute buzzer** (`getBuzzerMuted` / `muteBuzzer`). *(Pomodoro reset is handled via Streamlit `T10` / `gateway_main.py` rather than a CoreIOT switch.)*
  - **1 Alarms Table**: Displays active/cleared `Workspace Alert` records.
- **RuleChain Smart Auto-Lamp (`T12` — `t12_filter_auto_lamp.js`, `t12_transform_rpc_lamp_on.js`)**:
  - Filter `"Auto lamp condition"`: `msg.light != null && msg.light < 150 && msg.presence == 1 && msg.lamp == false`
  - Transform `"Build setLamp RPC"`: `{"method": "setLamp", "params": true}` → `TbSendRPCRequestNode` (`60 s` timeout).
- **Threshold Alerts & Discord Webhook (`T13` — `t13_has_sensor_data.js`, `t13_filter_alert.js`, `t13_filter_normal.js`, `t13_transform_discord.js`)**:
  - Guard `"Has sensor data"`: `msg.temperature != null` (prevents gateway `last_event` telemetry from falsely clearing alarms).
  - Trigger `"Alert conditions"`: `(msg.temperature > 33) || (msg.sit_minutes != null && msg.sit_minutes > 60)` → `TbCreateAlarmNode` creates `"Workspace Alert"` (`WARNING`).
  - Notification (on `Created` relation only, preventing alert spam): Transforms payload into Discord markdown JSON (`{"content": "**Smart Desk alert**..."}`) and sends via `TbRestApiCallNode` (`POST https://discord.com/api/webhooks/<WEBHOOK_ID>/<WEBHOOK_TOKEN>`).
  - Hysteresis Clear `"Back to normal"`: `(msg.temperature < 32) && (msg.sit_minutes == null || msg.sit_minutes <= 60)` → `TbClearAlarmNode` clears `"Workspace Alert"` with a `1 °C` deadband (`32–33 °C`).

---

## 4. Technology Mapping & Verified Thresholds

| Code | Technology Element | Implementation Module | Protocol / Interface | Verified Thresholds & Parameters |
| :---: | :--- | :--- | :--- | :--- |
| **`T03`** | Sensor connected via BLE | `node2_env_sensor/src/ble_server.cpp` | BLE 5.0 GATT (`READ \| NOTIFY`) | Name `SmartDesk_Node2_BLE`, updates every `5 s` |
| **`T06`** | Wireless ESP-NOW link | `node2_env_sensor` ↔ `node1_smart_clock` | ESP-NOW (Wi-Fi Ch auto-synced) | `21 B` struct every `5 s`, MAC ACK latency `< 50 ms` |
| **`T07`** | On-device Web Server | `node1_smart_clock/src/mainserver.cpp` | HTTP Port `80` (`WIFI_AP_STA`) | `SmartDesk_Clock_AP` (`192.168.4.1`), `2 s` poll |
| **`T08`** | PC Local IoT Gateway | `gateway/gateway_main.py` | USB Serial (`115200`) ↔ MQTT (`1883`) | `app.coreiot.io`, QoS `1`, `5 s` telemetry |
| **`T10`** | Local Gateway Control UI | `gateway/dashboard_app.py` | Streamlit (`localhost:8501`) + SQLite | `5 s` UI refresh, `0.5 s` SQLite cmd queue |
| **`T11`** | CoreIOT Dashboard & RPC | `coreiot/smart_desk_dashboard.json` | CoreIOT Web + MQTT RPC | 11 widgets, 2 RPC switches (`5000 ms` timeout) |
| **`T12`** | RuleChain Smart Auto-Lamp | `coreiot/smart_desk_rulechain.json` | CoreIOT TBEL + `TbSendRPCRequestNode` | `light < 150 && presence == 1 && lamp == false` |
| **`T13`** | Threshold Alert + Hysteresis | `coreiot/smart_desk_rulechain.json` | `TbCreateAlarmNode` + Discord REST | Trigger: `temp > 33 °C \|\| sit > 60 m`; Clear: `temp < 32 °C && sit <= 60 m` |
| **`T14`** | Remote OTA Firmware Update | `node1_smart_clock/src/ota_updater.cpp` | CoreIOT HTTP REST (`/attributes`, `/firmware`) | `SmartDeskClock` (`v1.0.0 → v1.1.0`), Purple LED |
| **`N06`** | Custom Event Dashboard | `gateway/event_logger_db.py`, `dashboard_app.py` | SQLite (`smart_desk.db`) + CSV export | `LOW_LIGHT (<150 lx)`, `HIGH_TEMP (>33 °C)`, `LONG_SITTING (>60 m)`, `POMODORO_DONE` |
