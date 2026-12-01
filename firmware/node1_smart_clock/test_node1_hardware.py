"""
Automated Hardware Verification Script for Node 1: Smart Desk Clock (Member 1)
Board: OhStem YoloUNO ESP32-S3 + DHT20 I2C Sensor
Usage:
    & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware/node1_smart_clock/test_node1_hardware.py
"""

import json
import sys
import time
import serial
from serial.tools import list_ports


def detect_yolo_uno_port(default_port="COM5"):
    ports = list(list_ports.comports())
    for p in ports:
        if "303A:1001" in (p.hwid or "") or p.device == default_port:
            return p.device
    return default_port


def send_and_collect(ser, cmd, wait_sec=1.2):
    ser.write((cmd + "\n").encode("utf-8"))
    ser.flush()
    lines = []
    end_time = time.time() + wait_sec
    while time.time() < end_time:
        raw = ser.readline().decode("utf-8", errors="replace").strip()
        if raw:
            lines.append(raw)
            print("  ", raw)
    return lines


def main():
    port = detect_yolo_uno_port("COM5")
    print("=" * 70)
    print(f" SMART DESK CLOCK - NODE 1 AUTOMATED HARDWARE TEST (Port: {port})")
    print("=" * 70)

    try:
        ser = serial.Serial(port, 115200, timeout=0.4)
        ser.dtr = True
        ser.rts = True
    except Exception as exc:
        print(f"[ERROR] Could not open {port}: {exc}")
        sys.exit(1)

    time.sleep(0.5)
    ser.reset_input_buffer()

    results = {}

    # Test 1: I2C Bus Scan (Verify DHT20 at 0x38)
    print("\n[TEST 1/5] Scanning I2C Bus on Red Ports I2C1-I2C4 (SDA=GPIO11, SCL=GPIO12)...")
    scan_lines = send_and_collect(ser, "scan", wait_sec=1.2)
    results["I2C Bus & DHT20 (0x38)"] = any("0x38" in ln for ln in scan_lines)

    # Test 2: Desk Lamp NeoPixel Control (GPIO 45)
    print("\n[TEST 2/5] Testing Onboard RGB NeoPixel Desk Lamp (GPIO 45 -> ON)...")
    lamp_lines = send_and_collect(ser, "lamp on", wait_sec=0.8)
    results["NeoPixel Desk Lamp (GPIO 45)"] = any("Desk Lamp" in ln and "ON" in ln for ln in lamp_lines)

    # Test 3: Pomodoro Timer State Machine
    print("\n[TEST 3/5] Testing 25-Minute Pomodoro Focus Session Trigger...")
    pomo_lines = send_and_collect(ser, "pomo", wait_sec=0.8)
    results["Pomodoro Timer (25:00)"] = any("[Pomodoro]" in ln for ln in pomo_lines)

    # Test 4: Bidirectional JSON RPC Command (PC Gateway T08 -> Node 1)
    print("\n[TEST 4/5] Testing Gateway JSON RPC Command ({'cmd':'setLamp','value':true})...")
    rpc_lines = send_and_collect(ser, '{"cmd":"setLamp","value":true}', wait_sec=0.8)
    results["Gateway JSON RPC Handler"] = any("[Gateway RPC]" in ln for ln in rpc_lines)

    # Test 5: System Status & Live JSON Telemetry Stream
    print("\n[TEST 5/5] Reading Node 1 System Status & Live DHT20 Telemetry JSON...")
    status_lines = send_and_collect(ser, "status", wait_sec=5.5)

    telemetry_json = None
    for ln in status_lines:
        if ln.startswith("{") and ln.endswith("}"):
            try:
                obj = json.loads(ln)
                if obj.get("type", "telemetry") == "telemetry" and ("temperature" in obj or "temp" in obj):
                    telemetry_json = obj
            except Exception:
                pass

    temp_val = float(telemetry_json.get("temperature", telemetry_json.get("temp", 0))) if telemetry_json else 0.0
    humi_val = float(telemetry_json.get("humidity", telemetry_json.get("humi", 0))) if telemetry_json else 0.0
    results["Live Telemetry JSON Stream"] = (
        telemetry_json is not None
        and 15.0 <= temp_val <= 50.0
        and 10.0 <= humi_val <= 100.0
    )

    ser.close()

    print("\n" + "=" * 70)
    print(" HARDWARE VERIFICATION SUMMARY (FOR CHAPTER 3 & 4 REPORT SCREENSHOT)")
    print("=" * 70)
    all_passed = True
    for name, passed in results.items():
        badge = "[PASS]" if passed else "[FAIL]"
        if not passed:
            all_passed = False
        print(f"  {badge:8s} {name}")

    if telemetry_json:
        print("-" * 70)
        print(
            f"  Live DHT20 Reading : Temperature = {temp_val} C | "
            f"Humidity = {humi_val} % | "
            f"FW = v{telemetry_json.get('fw')}"
        )
    print("=" * 70)

    sys.exit(0 if all_passed else 1)


if __name__ == "__main__":
    main()
