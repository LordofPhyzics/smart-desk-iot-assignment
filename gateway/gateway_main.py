"""
T08 - PC Local IoT Gateway for the Smart Desk Clock.

    Node 1 (USB Serial, JSON lines)  <-->  this gateway  <-->  CoreIOT (MQTT 1883)
                                              |
                                              +--> SQLite (N06 events, telemetry, command queue for T10 UI)

Run:
    python gateway_main.py              # uses settings in .env
    python gateway_main.py --no-mqtt    # local test without CoreIOT
"""
import argparse
import json
import os
import signal
import threading
import time

from dotenv import load_dotenv
import paho.mqtt.client as mqtt

from event_logger_db import EventLogger
from node1_link import open_link
from protocol import GET_COMMANDS, SET_COMMANDS, TELEMETRY_KEYS, make_command, parse_line, to_bool

TOPIC_TELEMETRY = "v1/devices/me/telemetry"
TOPIC_ATTRIBUTES = "v1/devices/me/attributes"
TOPIC_RPC_REQUEST = "v1/devices/me/rpc/request/+"
TOPIC_RPC_RESPONSE = "v1/devices/me/rpc/response/"


def log(*args):
    print(time.strftime("[%H:%M:%S]"), *args, flush=True)


class Gateway:
    def __init__(self, cfg, use_mqtt=True):
        self.cfg = cfg
        self.state = {}                         # latest telemetry from Node 1
        self.running = True
        self.events = EventLogger(cfg["db_path"])
        self.link = open_link(cfg["serial_port"], cfg["baud"], sim_period=cfg["sim_period"])
        log(f"Node 1 link: {cfg['serial_port']}")
        self.mqtt = self._make_mqtt() if use_mqtt else None

    # ------------------------------------------------------------------ MQTT
    def _make_mqtt(self):
        c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="SMART_DESK_GATEWAY")
        c.username_pw_set(self.cfg["token"])          # CoreIOT: access token = username
        c.on_connect = self._on_connect
        c.on_disconnect = lambda *a: log("CoreIOT disconnected, retrying...")
        c.on_message = self._on_rpc
        c.reconnect_delay_set(min_delay=1, max_delay=30)
        c.connect_async(self.cfg["host"], self.cfg["port"], keepalive=60)
        c.loop_start()
        return c

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code == 0:
            log("Connected to CoreIOT")
            client.subscribe(TOPIC_RPC_REQUEST)
        else:
            log("CoreIOT connection failed:", reason_code)

    def _on_rpc(self, client, userdata, msg):
        """RPC from CoreIOT dashboard switches or RuleChain (T11, T12)."""
        req_id = msg.topic.split("/")[-1]
        try:
            req = json.loads(msg.payload)
        except json.JSONDecodeError:
            return
        method, params = req.get("method", ""), req.get("params")
        log(f"RPC <- CoreIOT: {method} {params}")
        result = self.handle_command(method, params, source="coreiot")
        client.publish(TOPIC_RPC_RESPONSE + req_id, json.dumps(result))

    def publish(self, topic, payload: dict):
        if self.mqtt and self.mqtt.is_connected():
            self.mqtt.publish(topic, json.dumps(payload), qos=1)

    # ------------------------------------------------------------- commands
    def handle_command(self, method, params=None, source="local_ui"):
        """Shared by CoreIOT RPC and the local Streamlit UI. Returns the RPC result."""
        if method in GET_COMMANDS:
            return self.state.get(GET_COMMANDS[method])
        if method == "getState":
            return self.state
        if method in SET_COMMANDS:
            value = None if method == "resetPomodoro" else to_bool(params)
            self.link.write(make_command(SET_COMMANDS[method], value))
            if method == "setLamp":
                self.state["lamp"] = value          # optimistic update so the switch stays put
            elif method == "muteBuzzer":
                self.state["buzzer_muted"] = value
            if source == "coreiot":
                self.events.record_command(method, value, source)
            log(f"CMD -> Node 1: {method} {value if value is not None else ''} (from {source})")
            return value if value is not None else True
        log("Unknown command:", method)
        return {"error": f"unknown method {method}"}

    def _command_queue_loop(self):
        """T10: commands queued by the Streamlit UI in SQLite."""
        while self.running:
            for c in self.events.take_pending_commands():
                self.handle_command(c["cmd"], c["value"], source=c["source"])
            time.sleep(0.5)

    # ------------------------------------------------------------ Node 1 RX
    def _reader_loop(self):
        while self.running:
            try:
                line = self.link.readline()
            except Exception as e:                    # cable unplugged, port busy...
                log("Serial error:", e)
                time.sleep(2)
                continue
            data = parse_line(line)
            if not data:
                continue
            if data.get("type") == "ack":
                log(f"ACK <- Node 1: {data.get('cmd')} {data.get('value', '')}")
                continue
            if data.get("type", "telemetry") != "telemetry":
                continue
            telemetry = {k: data[k] for k in TELEMETRY_KEYS if k in data}
            self._on_telemetry(telemetry)

    def _on_telemetry(self, t):
        old_lamp = self.state.get("lamp")
        self.state.update(t)
        new_events = self.events.process(t)
        self.publish(TOPIC_TELEMETRY, t)
        if t.get("lamp") != old_lamp:
            self.publish(TOPIC_ATTRIBUTES, {"lamp_state": t.get("lamp")})
        for e in new_events:
            log(f"EVENT {e['event_type']}: {e['message']}")
            self.publish(TOPIC_TELEMETRY, {"last_event": e["event_type"], "last_event_msg": e["message"]})
        log(f"TEL {'-> CoreIOT' if self.mqtt else '(local)'}: T={t.get('temperature')}°C H={t.get('humidity')}% "
            f"L={t.get('light')}lx P={t.get('presence')} lamp={t.get('lamp')} {t.get('pomodoro')}")

    # ----------------------------------------------------------------- run
    def run(self):
        threading.Thread(target=self._reader_loop, daemon=True).start()
        threading.Thread(target=self._command_queue_loop, daemon=True).start()
        while self.running:
            time.sleep(0.5)

    def stop(self, *args):
        self.running = False
        if self.mqtt:
            self.mqtt.loop_stop()
            self.mqtt.disconnect()
        self.link.close()
        log("Gateway stopped")


def load_config():
    load_dotenv()
    return {
        "host": os.getenv("COREIOT_HOST", "app.coreiot.io"),
        "port": int(os.getenv("COREIOT_PORT", "1883")),
        "token": os.getenv("COREIOT_ACCESS_TOKEN", ""),
        "serial_port": os.getenv("SERIAL_PORT", "SIM"),
        "baud": int(os.getenv("SERIAL_BAUD", "115200")),
        "db_path": os.getenv("DB_PATH", "smart_desk.db"),
        "sim_period": float(os.getenv("PUBLISH_INTERVAL_S", "5")),
    }


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description="Smart Desk PC Gateway (T08)")
    ap.add_argument("--no-mqtt", action="store_true", help="do not connect to CoreIOT (local test)")
    ap.add_argument("--port", help="override SERIAL_PORT, e.g. COM3 or SIM")
    ap.add_argument("--period", type=float, help="simulator period in seconds")
    args = ap.parse_args()

    cfg = load_config()
    if args.port:
        cfg["serial_port"] = args.port
    if args.period:
        cfg["sim_period"] = args.period
    if not args.no_mqtt and (not cfg["token"] or cfg["token"].startswith("***")):
        raise SystemExit("Set COREIOT_ACCESS_TOKEN in .env, or run with --no-mqtt")

    gw = Gateway(cfg, use_mqtt=not args.no_mqtt)
    signal.signal(signal.SIGINT, lambda *a: (gw.stop(), exit(0)))
    log("Gateway running - Ctrl+C to stop")
    gw.run()
