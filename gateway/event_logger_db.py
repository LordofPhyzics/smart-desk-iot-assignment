"""
N06: detect workspace events from telemetry and record them in SQLite.
Also keeps every telemetry sample and a small command queue used by the local UI (T10).
"""
import json
import sqlite3
import threading
import time

THRESHOLDS = {"low_light_lux": 150, "high_temp_c": 33.0, "long_sitting_min": 60}

SCHEMA = """
CREATE TABLE IF NOT EXISTS telemetry (
    ts REAL, temperature REAL, humidity REAL, light REAL, presence INTEGER,
    lamp INTEGER, buzzer_muted INTEGER, pomodoro TEXT, pomodoro_left INTEGER, sit_minutes INTEGER);
CREATE TABLE IF NOT EXISTS events (
    id INTEGER PRIMARY KEY AUTOINCREMENT, ts REAL, event_type TEXT, severity TEXT,
    message TEXT, value REAL, ended_ts REAL);
CREATE TABLE IF NOT EXISTS commands (
    id INTEGER PRIMARY KEY AUTOINCREMENT, ts REAL, cmd TEXT, value TEXT,
    source TEXT, status TEXT DEFAULT 'pending');
CREATE INDEX IF NOT EXISTS idx_tel_ts ON telemetry(ts);
CREATE INDEX IF NOT EXISTS idx_evt_ts ON events(ts);
"""


class EventLogger:
    """Condition-based events: an event opens when a condition starts and closes when it ends,
    so a dark room produces ONE 'LOW_LIGHT' row, not one row every 5 seconds."""

    def __init__(self, db_path: str = "smart_desk.db"):
        self.db = sqlite3.connect(db_path, check_same_thread=False)
        self.db.executescript(SCHEMA)
        self.lock = threading.Lock()
        self.open_events = {}          # event_type -> row id of the still-active event
        self.last_pomodoro = None

    # ---------- telemetry + detection ----------
    def process(self, t: dict, now: float = None) -> list:
        now = now or time.time()
        with self.lock:
            self.db.execute(
                "INSERT INTO telemetry VALUES (?,?,?,?,?,?,?,?,?,?)",
                (now, t.get("temperature"), t.get("humidity"), t.get("light"),
                 int(t.get("presence", 0)), int(bool(t.get("lamp"))),
                 int(bool(t.get("buzzer_muted"))), t.get("pomodoro"),
                 t.get("pomodoro_left"), t.get("sit_minutes")))
            new = []
            light, temp = t.get("light"), t.get("temperature")
            presence, sit = int(t.get("presence", 0)), t.get("sit_minutes", 0) or 0

            new += self._condition(now, "LOW_LIGHT",
                                   light is not None and light < THRESHOLDS["low_light_lux"] and presence == 1,
                                   "warning", f"Low desk light: {light} lux while user is present", light)
            new += self._condition(now, "HIGH_TEMP",
                                   temp is not None and temp > THRESHOLDS["high_temp_c"],
                                   "critical", f"High temperature: {temp} °C", temp)
            new += self._condition(now, "LONG_SITTING",
                                   sit > THRESHOLDS["long_sitting_min"],
                                   "warning", f"Sitting for {sit} minutes without a break", sit)

            pomo = t.get("pomodoro")
            if self.last_pomodoro == "focus" and pomo == "break":
                new.append(self._insert(now, "POMODORO_DONE", "info", "Pomodoro focus session completed", None, ended=now))
            self.last_pomodoro = pomo
            self.db.commit()
            return new

    def _condition(self, now, etype, active, severity, message, value):
        if active and etype not in self.open_events:
            row = self._insert(now, etype, severity, message, value)
            self.open_events[etype] = row["id"]
            return [row]
        if not active and etype in self.open_events:
            self.db.execute("UPDATE events SET ended_ts=? WHERE id=?", (now, self.open_events.pop(etype)))
        return []

    def _insert(self, now, etype, severity, message, value, ended=None):
        cur = self.db.execute(
            "INSERT INTO events (ts, event_type, severity, message, value, ended_ts) VALUES (?,?,?,?,?,?)",
            (now, etype, severity, message, value, ended))
        return {"id": cur.lastrowid, "ts": now, "event_type": etype, "severity": severity, "message": message}

    def log_custom(self, etype, severity, message):
        with self.lock:
            row = self._insert(time.time(), etype, severity, message, None, ended=time.time())
            self.db.commit()
            return row

    # ---------- command queue (local UI -> gateway) ----------
    def queue_command(self, cmd, value=None, source="local_ui"):
        with self.lock:
            self.db.execute("INSERT INTO commands (ts, cmd, value, source) VALUES (?,?,?,?)",
                            (time.time(), cmd, json.dumps(value), source))
            self.db.commit()

    def record_command(self, cmd, value=None, source="coreiot"):
        """Keep a history of commands that were already sent (e.g. RPC from CoreIOT)."""
        with self.lock:
            self.db.execute("INSERT INTO commands (ts, cmd, value, source, status) VALUES (?,?,?,?, 'sent')",
                            (time.time(), cmd, json.dumps(value), source))
            self.db.commit()

    def take_pending_commands(self):
        with self.lock:
            rows = self.db.execute(
                "SELECT id, cmd, value, source FROM commands WHERE status='pending' ORDER BY id").fetchall()
            if rows:
                self.db.executemany("UPDATE commands SET status='sent' WHERE id=?", [(r[0],) for r in rows])
                self.db.commit()
            return [{"id": r[0], "cmd": r[1], "value": json.loads(r[2]), "source": r[3]} for r in rows]
