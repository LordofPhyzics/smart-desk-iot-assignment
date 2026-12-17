# Smart Desk Clock & Multi-Node Workspace Environment Monitoring System

**Course**: Internet of Things (IoT) – Semester 261 (Academic Year 2026–2027)  
**Instructor**: Dr. Nguyễn Hòa Hưng  
**Platform**: CoreIOT Cloud (`app.coreiot.io`) & ESP32-S3 (YoloUNO)

---

## 1. System Overview

This project implements a multi-device **Smart Desk Clock & Workspace Companion** consisting of:
1. **Node 1 – Smart Desk Clock Main Station (`firmware/node1_smart_clock/`)**:
   - Real-time NTP Clock, Alarm, and 25-minute Pomodoro Focus Timer displayed on an I2C 16x2 LCD.
   - Smart Desk Lamp (Onboard WS2812B NeoPixel RGB LED) & Piezo Buzzer actuator control.
   - **On-device Web Server (`T07`)** on Port 80 (AP + STA mode) for local Wi-Fi configuration, alarm setup, and lamp control.
   - **Over-The-Air (OTA) Firmware Update (`T14`)** client connected to CoreIOT.
2. **Node 2 – Wireless Room Environment & Presence Satellite Node (`firmware/node2_env_sensor/`)**:
   - Reads ambient temperature & humidity (**DHT20 I2C**), desk illuminance (**MS-CDS05 Analog LDR**), and user seating presence (**AM312 PIR**).
   - Broadcasts live sensor data via **BLE GATT Server (`T03`)** and transmits packets every 5 seconds to Node 1 via **ESP-NOW (`T06`)**.
3. **PC Local IoT Gateway & Custom Event Dashboard (`gateway/`)**:
   - **Python Local IoT Gateway (`T08`)** aggregating telemetry to CoreIOT over MQTT (`port 1883`) and distributing remote RPC commands.
   - **Local Monitoring & Control UI (`T10`)** and **Custom Event-Detecting Dashboard (`N06`)** built with Streamlit & SQLite/CSV.
4. **CoreIOT Cloud Platform (`coreiot/`)**:
   - Remote Monitoring & Control Dashboard (`T11`), automated **RuleChain (`T12`)**, and **Threshold Alert Notifications (`T13`)** via Discord Webhook.

---

## 2. Repository Directory Structure

```text
smart-desk-iot-assignment/
├── firmware/
│   ├── node1_smart_clock/           # [Member 1] Node 1 PlatformIO Project (Clock, LCD, WebServer T07, OTA T14)
│   └── node2_env_sensor/            # [Member 2] Node 2 PlatformIO Project (DHT20, MS-CDS05, PIR, BLE T03, ESP-NOW T06)
├── gateway/                         # [Member 3] PC Local IoT Gateway (T08), Local UI (T10) & Event Dashboard (N06)
├── coreiot/                         # [Member 3] Exported CoreIOT Dashboard & RuleChain JSON files (T11, T12, T13)
├── docs/                            # [All Members] Architecture diagrams, hardware photos, screenshots & test data
├── .gitignore                       # Excludes build folders (.pio/) and secret credentials (config.h, .env)
└── README.md                        # System documentation and user guide
```

---

## 3. Quick Start Guide

### 3.1. Node 1 & Node 2 Firmware (VS Code + PlatformIO)
1. Copy `include/config.example.h` to `include/config.h` inside each firmware directory and fill in your Wi-Fi credentials / MAC address / CoreIOT token.
2. Build and flash to the **YoloUNO (ESP32-S3)** board:
   ```bash
   cd firmware/node1_smart_clock
   pio run -e yolo_uno -t upload
   pio device monitor -b 115200
   ```

### 3.2. PC Local IoT Gateway (Python 3.10+)
1. Copy `gateway/.env.example` to `gateway/.env` and set your `COREIOT_ACCESS_TOKEN` and `SERIAL_PORT`.
2. Install dependencies and start the Gateway / Dashboard:
   ```bash
   cd gateway
   pip install -r requirements.txt
   python gateway_main.py
   streamlit run dashboard_app.py
   ```
