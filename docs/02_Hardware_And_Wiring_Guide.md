# Hardware BOM, GPIO Pinout & Wiring Guide (Node 1 & Node 2)

> **Ground-Truth Reference**: Verified against `config.example.h`, `sensors.cpp`, `clock_pomodoro.cpp`, and `platformio.ini` on `origin/develop` (`8f118f6`) and `feat/node1` (`11adb60`), cross-checked with [`03_Smart_Desk_BOM.md`](../../03_Smart_Desk_BOM.md).

---

## 1. Complete Bill of Materials (BOM)

### 1.1. Core Lab Hardware (Cost: 0 VND — Pooled from Course Labs)

| No. | Component | Interface / Spec | Qty | Role in Smart Desk System |
| :---: | :--- | :--- | :---: | :--- |
| **1** | **YoloUNO Development Board** (`ESP32-S3-WROOM-1`) | `240 MHz`, 16 MB QIO Flash, 8 MB Octal PSRAM (`qio_opi`), Wi-Fi 2.4 GHz, BLE 5.0, ESP-NOW | **2** | **Board #1**: Node 1 (Smart Desk Clock Main Station — `T07`, `T14`)<br>**Board #2**: Node 2 (Wireless Sensor Satellite — `T03`, `T06`) |
| **2** | **DHT20 Temperature & Humidity Sensor** | I2C (`0x38`) | **1** | Connected to **Node 2** to measure room temperature (`°C`) and relative humidity (`%`). |
| **3** | **16×2 Character LCD with PCF8574 Backpack** | I2C (`0x27`, scanner also accepts `0x3F` / `0x21`) | **1** | Connected to **Node 1** to display clock (`HH:MM:SS`), Pomodoro countdown (`PMM:SS`), temperature, humidity, and lux. |
| **4** | **Onboard WS2812B NeoPixel RGB LED** | Single-wire Digital (`GPIO 45`, built-in) | **2** *(1 used)* | Used on **Node 1** as the **Smart Desk Lamp** (Warm White study, Green break, Red alarm, Purple OTA). |
| **5** | **Onboard Status LED & BOOT Button** | `GPIO 48` (LED), `GPIO 0` (Button, built-in) | **2** | `GPIO 0` on **Node 1** toggles Pomodoro; `GPIO 48` indicates 5 s telemetry activity on both nodes. |
| **6** | **USB Type-C Data Cables** | USB CDC (`115200 baud`) + 5 V Power | **2** | Connects **Node 1** to PC Gateway (`T08`) and powers **Node 2** (from PC or any 5 V USB adapter/power bank). |
| **7** | **Personal Computer (Laptop / PC)** | USB Serial, Wi-Fi (MQTT/HTTP) | **1** | Runs `gateway_main.py` (`T08`), `smart_desk.db` (`N06`), and Streamlit UI (`T10`). |

### 1.2. Additional Purchased Components (~62,000 – 98,000 VND Total)

| No. | Component | Interface / Spec | Qty | Est. Cost (VND) | Role & Firmware Support |
| :---: | :--- | :--- | :---: | :---: | :--- |
| **1** | **MS-CDS05 Light Sensor Module** | Analog `ADC1_CH0` (`GPIO 1`) | **1** | 12,000 – 18,000 | Measures desk illuminance (`lux`) on **Node 2** for RuleChain Auto-Lamp (`T12`). |
| **2** | **AM312 PIR Presence Sensor** | Digital GPIO (`HIGH` / `LOW`, `3.3 V`) | **1** | 20,000 – 30,000 | Detects user seated at desk (`1`/`0`) on **Node 2** to track continuous `sit_minutes` and gate auto-lamp (`T12`). |
| **3** | **Active Buzzer Module (`3.3 V – 5 V`)** | Digital GPIO (`GPIO 10` / D7) | **1** | 10,000 – 15,000 | Audible alerts on **Node 1** for alarms, Pomodoro transitions, and button/RPC feedback. |
| **4** | **Mini Breadboard + Jumper / Grove Wires** | 4-pin Grove I2C & F-F/M-F Dupont | **1 set** | 20,000 – 35,000 | Clean wiring between YoloUNO headers/Grove ports and external modules. |

---

## 2. Node 1 — Smart Desk Clock Main Station (YoloUNO #1)

### 2.1. Component List
- YoloUNO ESP32-S3 #1 (`pio_node1_16mb` / `yolo_uno`)
- 16×2 I2C LCD Display (`0x27`)
- Active Buzzer Module (`GPIO 10`)
- Built-in WS2812B NeoPixel RGB LED (`GPIO 45`), Status LED (`GPIO 48`), and `BOOT` button (`GPIO 0`)

### 2.2. Verified GPIO Pinout Table (Node 1)

| Peripheral / Module | Module Pin | YoloUNO (ESP32-S3) Pin | Firmware Macro / Address | Technical Notes |
| :--- | :---: | :---: | :--- | :--- |
| **I2C LCD 16×2** | `VCC` | `3.3V` / `5V` | — | Use `5V` if LCD contrast/backlight is dim (`SDA`/`SCL` still 3.3 V safe via PCF8574 pull-ups on Grove) or `3.3V` on red Grove port. |
| | `GND` | `GND` | — | Common ground. |
| | `SDA` | **`GPIO 11`** | `I2C_SDA_PIN = 11` | Red Grove port `I2C1`–`I2C4`. |
| | `SCL` | **`GPIO 12`** | `I2C_SCL_PIN = 12` | Red Grove port `I2C1`–`I2C4`; compiled `LCD_I2C_ADDR = 0x27` (scanner recognizes `0x27`, `0x3F`, `0x21`). |
| **Active Buzzer Module** | `VCC` | `3.3V` | — | `3.3 V` supply. |
| | `GND` | `GND` | — | Common ground. |
| | `I/O` (`SIG`) | **`GPIO 10`** (`D7`) | `BUZZER_PIN = 10` | **Important Polarity Note**: On `feat/node1`, `BUZZER_ACTIVE_LOW = 1` (`LOW = ON`, `HIGH = OFF`, non-blocking timer + `stopBuzzer()`). On `origin/develop`, driven via `tone(10, 2000, ms)` / `noTone(10)`. Set `BUZZER_ACTIVE_LOW` to `0` if using an Active-HIGH buzzer. |
| **Smart Desk Lamp (NeoPixel)** | Built-in | **`GPIO 45`** | `NEOPIXEL_PIN = 45` | `1` WS2812B LED (`NEO_GRB + NEO_KHZ800`, brightness `120`). Colors: Cyan `(0,180,255)` boot, Warm White `(255,220,180)` study, Green `(0,255,100)` break, Red `(255,40,40)` alarm, Purple `(180,0,255)` OTA flashing. |
| **Status LED** | Built-in | **`GPIO 48`** | `STATUS_LED_PIN = 48` | Toggles every `5 s` when Serial JSON telemetry is emitted. |
| **Pomodoro Button (`BOOT`)** | Built-in | **`GPIO 0`** | `BOOT_BTN_PIN = 0` | `INPUT_PULLUP`; falling edge (`HIGH -> LOW`) toggles `25:00` Focus ↔ Idle. (`WIFI_AP_STA` keeps AP mode always running; no long-press required.) |

### 2.3. Step-by-Step Wiring Guide (Node 1)
1. **Plug the 16×2 I2C LCD** into any red Grove I2C port (`I2C1`–`I2C4`, mapped to `SDA = GPIO 11`, `SCL = GPIO 12`) using a 4-pin Grove cable (or jumper wires to `GND`, `VCC`, `GPIO 11`, `GPIO 12`).
2. **Wire the Active Buzzer** to the board header: `VCC → 3.3V`, `GND → GND`, `I/O (SIG) → GPIO 10` (`D7`).
3. **Connect USB Type-C** from Node 1 directly to your PC/Laptop (`115200 baud` Serial Monitor / `gateway_main.py`).

---

## 3. Node 2 — Wireless Environment & Presence Satellite (YoloUNO #2)

### 3.1. Component List
- YoloUNO ESP32-S3 #2
- DHT20 Temperature & Humidity Sensor (`I2C 0x38`)
- MS-CDS05 Analog LDR Light Sensor (`GPIO 1`)
- AM312 PIR Human Presence Sensor (`GPIO 18`)
- Built-in Status LED (`GPIO 48`)

### 3.2. Verified GPIO Pinout Table (Node 2)

| Sensor / Peripheral | Sensor Pin | YoloUNO (ESP32-S3) Pin | Firmware Macro / Addr | Technical & Conversion Notes |
| :--- | :---: | :---: | :--- | :--- |
| **DHT20 Temp/Humi** | `VCC`, `GND` | `3.3V`, `GND` | — | Red Grove I2C port. |
| | `SDA`, `SCL` | **`GPIO 11`**, **`GPIO 12`** | `PIN_I2C_SDA = 11`, `PIN_I2C_SCL = 12` (`0x38`) | Hot-plug probed; 1 retry (`50 ms`); falls back to `28.5 °C / 60.0 %` if absent. |
| **MS-CDS05 Light Sensor** | `VCC` | **`3.3V`** | — | **Never connect `VCC` to `5V`** — ESP32-S3 ADC pins are `3.3 V` max. |
| | `GND` | `GND` | — | Common ground. |
| | `AO` (Analog Out) | **`GPIO 1`** (`A0` / `ADC1_CH0`) | `PIN_MSCDS05_AO = 1` | 12-bit (`0..4095`), `ADC_11db`, 8-sample average (`200 µs` spacing). Formula: `lux = (4095 - raw_adc) * 1000.0 / 4095.0`. |
| | `DO` (Digital Out) | *Not Connected (NC)* | — | Leave `DO` floating/unplugged. |
| **AM312 PIR Presence** | `VCC`, `GND`, `OUT` | `3.3V`, `GND`, **`GPIO 18`** | `PIN_PIR_PRESENCE = 18` | `INPUT`; `digitalRead(18) == HIGH` → `presence = true` (`1`), `LOW` → `false` (`0`). |
| **TX Status LED** | Built-in | **`GPIO 48`** | `PIN_STATUS_LED = 48` | Pulses `HIGH` for `50 ms` every `5 s` after ESP-NOW & BLE transmission. |

> [!IMPORTANT]
> **Why MS-CDS05 MUST use `GPIO 1` (`ADC1_CH0`) instead of `ADC2`**:
> On ESP32-S3, **ADC2** pins share hardware with the Wi-Fi / ESP-NOW radio and fail or suffer heavy noise while transmitting. **`GPIO 1` (`A0`)** belongs to **ADC1**, operating independently alongside ESP-NOW (`T06`) and BLE (`T03`).

### 3.3. Step-by-Step Wiring Guide (Node 2)
1. **Plug the DHT20** into the red Grove I2C port (`GPIO 11` SDA, `GPIO 12` SCL).
2. **Wire the MS-CDS05 Light Sensor**: `VCC → 3.3V`, `GND → GND`, `AO → A0 (GPIO 1)`, leave `DO` unconnected.
3. **Wire the AM312 PIR Sensor**: `VCC → 3.3V`, `GND → GND`, `OUT → GPIO 18`.
4. **Power Node 2** via USB-C (either from a 5 V power bank/adapter for wireless placement at the study corner, or from a PC USB port when capturing Serial Monitor logs / running `test100`).

---

## 4. Power Supply & Hardware Troubleshooting Checklist

### 4.1. Power Architecture
- **Node 1**: Powered via **PC USB-C** (`5 V` VBUS stepped down onboard to `3.3 V`) so it simultaneously runs the USB Serial link (`115200 baud`) to `gateway_main.py`.
- **Node 2**: **Fully wireless operation** — only needs a `5 V` USB-C power bank/charger (or PC USB during `test100` benchmarking); sends telemetry to Node 1 over **ESP-NOW** and to phones over **BLE**.

### 4.2. Troubleshooting Checklist

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| **LCD blank or DHT20 not found** | Wrong I2C port, loose Grove cable, or LCD address `0x3F` instead of `0x27` | Type `scan` in Serial Monitor (`115200 baud`). Verify `0x38` (DHT20) and `0x27` (LCD) appear on `GPIO 11/12`. Update `LCD_I2C_ADDR` in `config.h` if LCD reports `0x3F`. |
| **Active Buzzer rings continuously at boot** | Polarity mismatch (`Active-LOW` vs `Active-HIGH` module) | Check `BUZZER_ACTIVE_LOW` in `config.h` (`1` for Active-LOW modules, `0` for Active-HIGH) and ensure `stopBuzzer()` runs during `setup()`. |
| **Node 2 ESP-NOW packets stop after Node 1 joins Wi-Fi** | Connecting Node 1 to a router/hotspot changes its Wi-Fi radio channel (e.g., Ch 1 → Ch 6) | Press **Reset** on Node 2 or type `sync` in Node 2 Serial Monitor so `syncChannelWithNode1AP()` rescans `"SmartDesk_Clock_AP"` and switches channels. |
| **Node 1 cannot join Wi-Fi STA** | Router/hotspot is **5 GHz only** | ESP32-S3 only supports **2.4 GHz Wi-Fi**. On iPhone Personal Hotspot, enable **Maximize Compatibility**. |
| **`gateway_main.py` throws `Serial error` / Access Denied** | PlatformIO / VS Code Serial Monitor still holds the `COM` port open | Close the Serial Monitor terminal (`Ctrl+C`) before running `python gateway_main.py --port COMx`. |
| **MS-CDS05 always reads `0 lx` or `1000 lx`** | `VCC` plugged into `5V`, or `DO` wired instead of `AO` | Confirm `VCC → 3.3V` and `AO → GPIO 1` (`A0`). Covering the LDR should drop `lux` smoothly below `150`. |
