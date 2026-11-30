# PC Local IoT Gateway (T08) + Local Event Dashboard (T10, N06)

```
Node 1 (USB Serial, JSON lines) <-> gateway_main.py <-> CoreIOT (MQTT :1883)
                                         |
                                         +-> smart_desk.db (SQLite) <-> dashboard_app.py (Streamlit)
```

## Install
```bash
python -m venv .venv
.venv\Scripts\activate            # Windows  (source .venv/bin/activate on Linux/macOS)
pip install -r requirements.txt
copy .env.example .env            # then edit .env
```

## Run
```bash
python gateway_main.py                 # real board: set SERIAL_PORT=COM3 in .env
python gateway_main.py --port SIM      # no board: built-in Node 1 simulator
python gateway_main.py --no-mqtt       # no CoreIOT: local test only
streamlit run dashboard_app.py         # second terminal, opens http://localhost:8501
```

## Files
| File | Role |
|---|---|
| `gateway_main.py` | Serial ↔ MQTT bridge, RPC router, command queue worker |
| `node1_link.py` | `SerialLink` (real COM port) and `SimulatedNode` (software Node 1) |
| `protocol.py` | JSON contract between Node 1 and the gateway |
| `event_logger_db.py` | Event detection (LOW_LIGHT, HIGH_TEMP, LONG_SITTING, POMODORO_DONE) + SQLite storage |
| `dashboard_app.py` | Streamlit UI: live values, charts, controls, event history, CSV export |

## RPC methods (CoreIOT → gateway → Node 1)
| Method | Params | Result |
|---|---|---|
| `setLamp` / `getLamp` | `true/false` | lamp state |
| `muteBuzzer` / `getBuzzerMuted` | `true/false` | buzzer muted state |
| `resetPomodoro` | – | `true` |
| `getPomodoro` / `getState` | – | current phase / full state |
