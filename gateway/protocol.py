"""
Message contract between Node 1 (ESP32-S3) and the PC gateway.

Node 1 -> PC  (one JSON object per line, every 5 s):
  {"type": "telemetry", "temperature": 29.5, "humidity": 65.2, "light": 120,
   "presence": 1, "lamp": false, "buzzer_muted": false,
   "pomodoro": "focus", "pomodoro_left": 1312, "sit_minutes": 42, "fw": "v1.0.0"}

PC -> Node 1  (one JSON object per line):
  {"cmd": "setLamp", "value": true}
  {"cmd": "muteBuzzer", "value": true}
  {"cmd": "resetPomodoro"}

Node 1 -> PC  (optional acknowledgement after a command):
  {"type": "ack", "cmd": "setLamp", "value": true}
"""
import json

TELEMETRY_KEYS = ("temperature", "humidity", "light", "presence", "lamp",
                  "buzzer_muted", "pomodoro", "pomodoro_left", "sit_minutes", "fw")
TELEMETRY_ALIASES = {
    "temp": "temperature",
    "humi": "humidity",
    "lux": "light",
    "pomo_sec": "pomodoro_left",
}

# RPC methods accepted from CoreIOT / local UI and the Node 1 command they map to
SET_COMMANDS = {"setLamp": "setLamp", "muteBuzzer": "muteBuzzer", "resetPomodoro": "resetPomodoro"}
GET_COMMANDS = {"getLamp": "lamp", "getBuzzerMuted": "buzzer_muted", "getPomodoro": "pomodoro"}


def parse_line(line: str):
    """Return a dict for a valid JSON line from Node 1, else None (debug prints are ignored)."""
    line = line.strip()
    if not line.startswith("{"):
        return None
    try:
        data = json.loads(line)
    except json.JSONDecodeError:
        return None
    return data if isinstance(data, dict) else None


def normalize_telemetry(data: dict) -> dict:
    """Map legacy Node 1 keys to canonical names and enforce expected value types."""
    out = {k: data[k] for k in TELEMETRY_KEYS if k in data}
    for alias, canonical in TELEMETRY_ALIASES.items():
        if canonical not in out and alias in data:
            out[canonical] = data[alias]
    for bkey in ("lamp", "buzzer_muted"):
        if bkey in out:
            out[bkey] = to_bool(out[bkey])
    if "presence" in out:
        out["presence"] = 1 if to_bool(out["presence"]) else 0
    return out


def make_command(cmd: str, value=None) -> str:
    msg = {"cmd": cmd}
    if value is not None:
        msg["value"] = value
    return json.dumps(msg) + "\n"


def to_bool(value) -> bool:
    if isinstance(value, str):
        return value.strip().lower() in ("true", "1", "on")
    return bool(value)
