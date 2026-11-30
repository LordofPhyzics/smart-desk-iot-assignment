"""
Transport to Node 1.
  SerialLink    : real board on a COM port (pyserial)
  SimulatedNode : fake Node 1 in software, same interface, for testing without hardware
"""
import json
import math
import random
import threading
import time


class SerialLink:
    def __init__(self, port: str, baud: int = 115200):
        import serial  # pyserial
        self.ser = serial.Serial(port, baud, timeout=1)
        self.lock = threading.Lock()

    def readline(self) -> str:
        return self.ser.readline().decode("utf-8", errors="ignore")

    def write(self, text: str):
        with self.lock:
            self.ser.write(text.encode("utf-8"))

    def close(self):
        self.ser.close()


class SimulatedNode:
    """Behaves like Node 1: emits telemetry every `period` s and obeys commands."""

    def __init__(self, period: float = 5.0):
        self.period = period
        self.lamp = False
        self.buzzer_muted = False
        self.pomodoro = "focus"
        self.pomodoro_left = 25 * 60
        self.sit_minutes = 0
        self.tick = 0
        self._out = []                 # lines waiting to be read by the gateway
        self._cv = threading.Condition()
        self._running = True
        threading.Thread(target=self._loop, daemon=True).start()

    # --- same interface as SerialLink ---
    def readline(self) -> str:
        with self._cv:
            if not self._out:
                self._cv.wait(timeout=1)
            return self._out.pop(0) if self._out else ""

    def write(self, text: str):
        for raw in text.splitlines():
            try:
                cmd = json.loads(raw)
            except json.JSONDecodeError:
                continue
            name, value = cmd.get("cmd"), cmd.get("value")
            if name == "setLamp":
                self.lamp = bool(value)
            elif name == "muteBuzzer":
                self.buzzer_muted = bool(value)
            elif name == "resetPomodoro":
                self.pomodoro, self.pomodoro_left = "focus", 25 * 60
            self._emit({"type": "ack", "cmd": name, "value": value})

    def close(self):
        self._running = False

    # --- internals ---
    def _emit(self, obj):
        with self._cv:
            self._out.append(json.dumps(obj) + "\n")
            self._cv.notify()

    def _loop(self):
        while self._running:
            k = self.tick
            self.tick += 1
            # compressed "day": every event type shows up within ~100 samples for a demo
            light = max(0, int(400 + 350 * math.sin(k / 8) + random.uniform(-30, 30)))
            temp = round(30 + 4 * math.sin(k / 15) + random.uniform(-0.3, 0.3), 1)
            presence = 0 if k % 90 >= 80 else 1               # leaves the desk now and then
            self.sit_minutes = self.sit_minutes + 1 if presence else 0  # 1 "minute" per tick (sped up)
            self.pomodoro_left -= 60
            if self.pomodoro_left <= 0:
                if self.pomodoro == "focus":
                    self.pomodoro, self.pomodoro_left = "break", 5 * 60
                else:
                    self.pomodoro, self.pomodoro_left = "focus", 25 * 60
            self._emit({"type": "telemetry", "temperature": temp,
                        "humidity": round(random.uniform(55, 80), 1), "light": light,
                        "presence": presence, "lamp": self.lamp,
                        "buzzer_muted": self.buzzer_muted, "pomodoro": self.pomodoro,
                        "pomodoro_left": self.pomodoro_left, "sit_minutes": self.sit_minutes,
                        "fw": "v1.0.0-sim"})
            time.sleep(self.period)


def open_link(port: str, baud: int, sim_period: float = 5.0):
    if port.upper() == "SIM":
        return SimulatedNode(period=sim_period)
    return SerialLink(port, baud)
