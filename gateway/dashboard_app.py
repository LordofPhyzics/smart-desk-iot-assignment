"""
T10 + N06 - Local monitoring, control and event dashboard (Streamlit).

    streamlit run dashboard_app.py

Reads the SQLite database written by gateway_main.py. Control buttons put commands
in the 'commands' table; the gateway picks them up and sends them to Node 1.
"""
import os
import sqlite3
import time
from datetime import datetime, timedelta

import altair as alt
import pandas as pd
import streamlit as st
from dotenv import load_dotenv

from event_logger_db import THRESHOLDS, EventLogger

load_dotenv()
DB_PATH = os.getenv("DB_PATH", "smart_desk.db")

st.set_page_config(page_title="Smart Desk – Local Dashboard", page_icon="🕒", layout="wide")


@st.cache_resource
def get_logger():
    return EventLogger(DB_PATH)          # also creates the tables if the gateway never ran


def query(sql, params=()):
    with sqlite3.connect(DB_PATH) as con:
        return pd.read_sql_query(sql, con, params=params)


def time_chart(df, cols):
    """Line chart with a 24-hour time axis (HH:MM)."""
    long = df.melt(id_vars="time", value_vars=cols, var_name="series", value_name="value")
    return (alt.Chart(long).mark_line()
            .encode(x=alt.X("time:T", title=None, axis=alt.Axis(format="%H:%M")),
                    y=alt.Y("value:Q", title=None),
                    color=alt.Color("series:N", legend=alt.Legend(orient="bottom", title=None)),
                    tooltip=[alt.Tooltip("time:T", format="%H:%M:%S"), "series:N", "value:Q"])
            .properties(height=320))


SEVERITY_ICON = {"critical": "🔴", "warning": "🟠", "info": "🔵"}
EVENT_LABEL = {"LOW_LIGHT": "Low light", "HIGH_TEMP": "High temperature",
               "LONG_SITTING": "Long sitting", "POMODORO_DONE": "Pomodoro completed"}

logger = get_logger()

# ---------------------------------------------------------------- sidebar
st.sidebar.header("Settings")
window = st.sidebar.selectbox("Chart window", ["15 min", "1 hour", "6 hours", "24 hours"], index=1)
minutes = {"15 min": 15, "1 hour": 60, "6 hours": 360, "24 hours": 1440}[window]
st.sidebar.caption(f"Database: `{DB_PATH}`")
st.sidebar.caption(f"Thresholds: light < {THRESHOLDS['low_light_lux']} lx · "
                   f"temp > {THRESHOLDS['high_temp_c']} °C · sitting > {THRESHOLDS['long_sitting_min']} min")

st.title("🕒 Smart Desk – Local Monitoring & Event Dashboard")


def _fmt(val, spec, suffix=""):
    return "--" if pd.isna(val) else f"{val:{spec}}{suffix}"


# ---------------------------------------------------------------- live part (auto refresh)
@st.fragment(run_every=5)
def live_panel():
    latest = query("SELECT * FROM telemetry ORDER BY ts DESC LIMIT 1")
    if latest.empty:
        st.info("No data yet. Start the gateway: `python gateway_main.py`")
        return
    r = latest.iloc[0]
    age = time.time() - r.ts
    status = "🟢 online" if age < 15 else f"🔴 no data for {int(age)} s"
    st.caption(f"Node 1: {status} · last update {datetime.fromtimestamp(r.ts):%H:%M:%S}")

    c = st.columns(6)
    c[0].metric("Temperature", _fmt(r.temperature, ".1f", " °C"))
    c[1].metric("Humidity", _fmt(r.humidity, ".1f", " %"))
    c[2].metric("Light", _fmt(r.light, ".0f", " lx"))
    c[3].metric("Presence", "At desk" if r.presence else "Away")
    c[4].metric("Desk lamp", "ON" if r.lamp else "OFF")
    left = 0 if pd.isna(r.pomodoro_left) else int(r.pomodoro_left)
    c[5].metric(f"Pomodoro ({r.pomodoro or 'idle'})", f"{left // 60:02d}:{left % 60:02d}")

    since = time.time() - minutes * 60
    tel = query("SELECT * FROM telemetry WHERE ts >= ? ORDER BY ts", (since,))
    if not tel.empty:
        tel["time"] = pd.to_datetime(tel.ts, unit="s") + pd.Timedelta(hours=7)   # Asia/Saigon
        g1, g2 = st.columns(2)
        g1.subheader("Temperature & humidity")
        g1.altair_chart(time_chart(tel, ["temperature", "humidity"]), width="stretch")
        g2.subheader("Light (lux)")
        g2.altair_chart(time_chart(tel, ["light"]), width="stretch")

    ev = query("SELECT ts, event_type, severity, message FROM events ORDER BY ts DESC LIMIT 5")
    if not ev.empty:
        st.subheader("Latest events")
        for _, e in ev.iterrows():
            st.write(f"{SEVERITY_ICON.get(e.severity, '⚪')} **{datetime.fromtimestamp(e.ts):%H:%M:%S}** "
                     f"– {e.message}")


live_panel()

# ---------------------------------------------------------------- T10 control
st.divider()
st.subheader("Control Node 1")
b = st.columns(5)
if b[0].button("💡 Lamp ON", width="stretch"):
    logger.queue_command("setLamp", True); st.toast("Lamp ON sent")
if b[1].button("🌑 Lamp OFF", width="stretch"):
    logger.queue_command("setLamp", False); st.toast("Lamp OFF sent")
if b[2].button("🔕 Mute buzzer", width="stretch"):
    logger.queue_command("muteBuzzer", True); st.toast("Mute sent")
if b[3].button("🔔 Unmute buzzer", width="stretch"):
    logger.queue_command("muteBuzzer", False); st.toast("Unmute sent")
if b[4].button("⏱ Reset Pomodoro", width="stretch"):
    logger.queue_command("resetPomodoro"); st.toast("Reset sent")

# ---------------------------------------------------------------- N06 event history
st.divider()
st.subheader("Event history")
f = st.columns(3)
types = f[0].multiselect("Event type", list(EVENT_LABEL), default=list(EVENT_LABEL),
                         format_func=lambda x: EVENT_LABEL[x])
day = f[1].date_input("Day", datetime.now().date())
sev = f[2].multiselect("Severity", ["critical", "warning", "info"], default=["critical", "warning", "info"])

start = datetime.combine(day, datetime.min.time()).timestamp()
events = query("SELECT * FROM events WHERE ts >= ? AND ts < ? ORDER BY ts DESC",
               (start, start + 86400))
events = events[events.event_type.isin(types) & events.severity.isin(sev)]

if events.empty:
    st.info("No events for this filter.")
else:
    view = pd.DataFrame({
        "Start": events.ts.map(lambda t: datetime.fromtimestamp(t).strftime("%H:%M:%S")),
        "End": events.ended_ts.map(lambda t: "" if pd.isna(t) else datetime.fromtimestamp(t).strftime("%H:%M:%S")),
        "Duration (min)": ((events.ended_ts.fillna(time.time()) - events.ts) / 60).round(1),
        "Type": events.event_type.map(EVENT_LABEL),
        "Severity": events.severity.map(lambda s: f"{SEVERITY_ICON.get(s, '')} {s}"),
        "Message": events.message,
    })
    st.dataframe(view, width="stretch", hide_index=True)

    s = st.columns(4)
    s[0].metric("Pomodoros completed", int((events.event_type == "POMODORO_DONE").sum()))
    s[1].metric("Low-light episodes", int((events.event_type == "LOW_LIGHT").sum()))
    s[2].metric("High-temp alerts", int((events.event_type == "HIGH_TEMP").sum()))
    s[3].metric("Long-sitting warnings", int((events.event_type == "LONG_SITTING").sum()))
    st.bar_chart(events.event_type.map(EVENT_LABEL).value_counts())

d = st.columns(2)
d[0].download_button("⬇ Events (CSV)", events.to_csv(index=False), f"events_{day}.csv", "text/csv")
tel_day = query("SELECT * FROM telemetry WHERE ts >= ? AND ts < ? ORDER BY ts", (start, start + 86400))
d[1].download_button("⬇ Telemetry (CSV)", tel_day.to_csv(index=False), f"telemetry_{day}.csv", "text/csv")

with st.expander("Command log"):
    st.dataframe(query("SELECT datetime(ts,'unixepoch','+7 hours') AS time, cmd, value, source, status "
                       "FROM commands ORDER BY ts DESC LIMIT 50"), width="stretch", hide_index=True)
