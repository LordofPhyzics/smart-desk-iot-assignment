#pragma once
#include <Arduino.h>

// Stored in Flash (PROGMEM) to avoid allocating large HTML Strings on Heap
static const char DASHBOARD_HTML[] PROGMEM = R"WEBUI(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>SmartDeskClock — Operations Console</title>
  <style>
    :root {
      --bg-canvas: #070b14;
      --bg-surface: #0f172a;
      --bg-elevated: #162038;
      --bg-inset: #090e1a;
      --border: rgba(148, 163, 184, 0.16);
      --border-strong: rgba(148, 163, 184, 0.28);
      --text: #f8fafc;
      --muted: #94a3b8;
      --dim: #64748b;
      --cyan: #38bdf8;
      --emerald: #10b981;
      --amber: #f59e0b;
      --rose: #f43f5e;
      --violet: #8b5cf6;
      --lamp-rgb: 255, 220, 180;
      --mono: ui-monospace, "Cascadia Code", "Fira Code", Consolas, monospace;
      --sans: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
    }
    * { box-sizing: border-box; }
    html, body { margin: 0; padding: 0; }
    body {
      font-family: var(--sans);
      color: var(--text);
      background:
        radial-gradient(900px 420px at 18% -8%, rgba(56, 189, 248, 0.14), transparent 60%),
        radial-gradient(760px 380px at 88% -10%, rgba(139, 92, 246, 0.12), transparent 60%),
        var(--bg-canvas);
      min-height: 100vh;
      line-height: 1.45;
      -webkit-font-smoothing: antialiased;
    }
    .topbar {
      position: sticky;
      top: 0;
      z-index: 30;
      background: rgba(7, 11, 20, 0.84);
      backdrop-filter: blur(12px);
      border-bottom: 1px solid var(--border);
    }
    .topbar-inner {
      max-width: 1120px;
      margin: 0 auto;
      padding: 12px 20px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      flex-wrap: wrap;
    }
    .brand {
      display: flex;
      align-items: center;
      gap: 10px;
    }
    .brand-mark {
      width: 34px;
      height: 34px;
      border-radius: 10px;
      background: linear-gradient(135deg, rgba(56, 189, 248, 0.22), rgba(139, 92, 246, 0.22));
      border: 1px solid rgba(56, 189, 248, 0.35);
      display: grid;
      place-items: center;
      color: var(--cyan);
    }
    .brand-title { font-weight: 700; font-size: 1rem; letter-spacing: -0.01em; }
    .brand-sub { font-size: 0.72rem; color: var(--muted); }
    .badge {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 4px 10px;
      border-radius: 999px;
      font-size: 0.73rem;
      font-weight: 600;
      border: 1px solid var(--border);
      background: var(--bg-elevated);
      color: var(--muted);
      font-family: var(--mono);
    }
    .badge.cyan { color: var(--cyan); border-color: rgba(56, 189, 248, 0.35); background: rgba(56, 189, 248, 0.1); }
    .badge.live { color: var(--emerald); border-color: rgba(16, 185, 129, 0.35); background: rgba(16, 185, 129, 0.1); }
    .badge.warn { color: var(--amber); border-color: rgba(245, 158, 11, 0.4); background: rgba(245, 158, 11, 0.12); }
    .badge.danger { color: var(--rose); border-color: rgba(244, 63, 94, 0.42); background: rgba(244, 63, 94, 0.14); }
    .dot {
      width: 7px;
      height: 7px;
      border-radius: 50%;
      background: currentColor;
      box-shadow: 0 0 8px currentColor;
    }
    .badge.live .dot { animation: pulse 2s infinite; }
    @keyframes pulse { 0%, 100% { opacity: 1; } 50% { opacity: 0.35; } }
    .nav-group {
      display: flex;
      align-items: center;
      gap: 10px;
      flex-wrap: wrap;
    }
    .nav {
      display: inline-flex;
      background: var(--bg-surface);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 3px;
      gap: 4px;
    }
    .nav a {
      text-decoration: none;
      color: var(--muted);
      font-size: 0.82rem;
      font-weight: 600;
      padding: 6px 12px;
      border-radius: 7px;
      display: inline-flex;
      align-items: center;
      gap: 6px;
      transition: background 0.15s, color 0.15s;
    }
    .nav a:hover { color: var(--text); }
    .nav a.active { background: var(--bg-elevated); color: var(--cyan); }
    .container {
      max-width: 1120px;
      margin: 0 auto;
      padding: 18px 20px 32px;
    }
    .status-strip {
      display: flex;
      align-items: center;
      justify-content: space-between;
      flex-wrap: wrap;
      gap: 10px;
      background: rgba(15, 23, 42, 0.85);
      border: 1px solid var(--border);
      border-radius: 14px;
      padding: 10px 14px;
      margin-bottom: 18px;
      font-size: 0.8rem;
      color: var(--muted);
    }
    .strip-item { display: inline-flex; align-items: center; gap: 7px; }
    .strip-item strong { color: var(--text); font-weight: 600; }
    .mono { font-family: var(--mono); font-variant-numeric: tabular-nums; }
    .grid-main {
      display: grid;
      grid-template-columns: minmax(0, 1.2fr) minmax(0, 0.85fr);
      gap: 18px;
      align-items: start;
    }
    .col { display: flex; flex-direction: column; gap: 18px; min-width: 0; }
    .card {
      background: linear-gradient(180deg, rgba(22, 32, 56, 0.55), rgba(15, 23, 42, 0.96));
      border: 1px solid var(--border);
      border-radius: 18px;
      padding: 18px 20px;
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.04), 0 12px 30px -18px rgba(0, 0, 0, 0.8);
      transition: border-color 0.25s, box-shadow 0.25s;
    }
    #lampCard.lamp-on {
      border-color: rgba(var(--lamp-rgb), 0.55);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.06), 0 16px 38px -18px rgba(var(--lamp-rgb), 0.45);
    }
    .card-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      margin-bottom: 14px;
    }
    .card-title {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      font-size: 0.78rem;
      text-transform: uppercase;
      letter-spacing: 0.07em;
      color: var(--muted);
      font-weight: 700;
    }
    .card-title svg { color: var(--cyan); }
    .clock-pomo {
      display: grid;
      grid-template-columns: 1fr auto;
      gap: 18px;
      align-items: center;
    }
    .clock-time {
      font-family: var(--mono);
      font-variant-numeric: tabular-nums;
      font-size: clamp(2.1rem, 4.2vw, 3.05rem);
      font-weight: 700;
      letter-spacing: -0.02em;
      color: var(--text);
      line-height: 1.05;
    }
    .clock-meta {
      margin-top: 8px;
      font-size: 0.8rem;
      color: var(--muted);
      display: flex;
      align-items: center;
      gap: 8px;
    }
    .pomo-actions {
      margin-top: 16px;
      display: flex;
      gap: 10px;
      flex-wrap: wrap;
    }
    .ring-wrap {
      position: relative;
      width: 136px;
      height: 136px;
      display: grid;
      place-items: center;
    }
    .ring-svg { width: 136px; height: 136px; transform: rotate(-90deg); }
    .ring-bg { fill: none; stroke: rgba(148, 163, 184, 0.14); stroke-width: 8; }
    .ring-fg {
      fill: none;
      stroke: var(--cyan);
      stroke-width: 8;
      stroke-linecap: round;
      stroke-dasharray: 339.292;
      stroke-dashoffset: 0;
      transition: stroke-dashoffset 0.5s ease, stroke 0.25s ease;
    }
    .ring-center {
      position: absolute;
      inset: 0;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      text-align: center;
    }
    .ring-val {
      font-family: var(--mono);
      font-variant-numeric: tabular-nums;
      font-size: 1.45rem;
      font-weight: 700;
    }
    .ring-phase {
      font-size: 0.68rem;
      font-weight: 700;
      letter-spacing: 0.08em;
      color: var(--muted);
      margin-top: 2px;
    }
    .metrics-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 12px;
    }
    .metric-card {
      background: var(--bg-inset);
      border: 1px solid var(--border);
      border-radius: 14px;
      padding: 14px;
      display: flex;
      flex-direction: column;
      gap: 8px;
      min-width: 0;
    }
    .metric-top {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 6px;
    }
    .metric-label {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      font-size: 0.78rem;
      color: var(--muted);
      font-weight: 600;
    }
    .metric-val {
      font-family: var(--mono);
      font-variant-numeric: tabular-nums;
      font-size: 1.65rem;
      font-weight: 700;
      color: var(--text);
      line-height: 1.1;
    }
    .metric-unit { font-size: 0.85rem; color: var(--muted); font-weight: 500; margin-left: 3px; }
    .spark-wrap { width: 100%; height: 48px; }
    .spark-svg { width: 100%; height: 48px; display: block; overflow: visible; }
    .metric-foot {
      display: flex;
      justify-content: space-between;
      font-size: 0.72rem;
      color: var(--dim);
      font-family: var(--mono);
      font-variant-numeric: tabular-nums;
    }
    .bar-track {
      height: 7px;
      border-radius: 999px;
      background: rgba(148, 163, 184, 0.14);
      overflow: hidden;
      margin-top: 4px;
    }
    .bar-fill {
      height: 100%;
      width: 0%;
      border-radius: 999px;
      background: linear-gradient(90deg, var(--cyan), var(--emerald));
      transition: width 0.4s ease, background 0.3s ease;
    }
    button {
      font-family: var(--sans);
      border: 1px solid transparent;
      border-radius: 10px;
      padding: 9px 14px;
      font-size: 0.85rem;
      font-weight: 600;
      cursor: pointer;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 7px;
      color: var(--text);
      background: var(--bg-elevated);
      border-color: var(--border);
      transition: transform 0.12s, background 0.18s, border-color 0.18s;
    }
    button:hover { border-color: var(--border-strong); transform: translateY(-1px); }
    button:active { transform: translateY(0); }
    button.primary { background: #0284c7; border-color: rgba(56, 189, 248, 0.45); }
    button.primary:hover { background: #0369a1; }
    button.emerald { background: #059669; border-color: rgba(16, 185, 129, 0.45); }
    button.emerald:hover { background: #047857; }
    button.amber { background: rgba(245, 158, 11, 0.18); color: #fcd34d; border-color: rgba(245, 158, 11, 0.4); }
    button.danger { background: rgba(244, 63, 94, 0.18); color: #fda4af; border-color: rgba(244, 63, 94, 0.45); }
    .btn-row { display: flex; gap: 8px; flex-wrap: wrap; }
    .btn-row > button { flex: 1 1 auto; }
    .lamp-preview {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      background: var(--bg-inset);
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 10px 12px;
      margin-bottom: 12px;
    }
    .swatch-group { display: flex; align-items: center; gap: 10px; }
    .swatch {
      width: 28px;
      height: 28px;
      border-radius: 8px;
      border: 1px solid rgba(255, 255, 255, 0.25);
      background: rgb(var(--lamp-rgb));
    }
    .picker-wrap {
      display: flex;
      align-items: center;
      gap: 8px;
      font-size: 0.78rem;
      color: var(--muted);
    }
    input[type="color"] {
      -webkit-appearance: none;
      appearance: none;
      width: 38px;
      height: 30px;
      border: 1px solid var(--border-strong);
      border-radius: 8px;
      background: transparent;
      padding: 2px;
      cursor: pointer;
    }
    input[type="color"]::-webkit-color-swatch-wrapper { padding: 0; }
    input[type="color"]::-webkit-color-swatch { border: none; border-radius: 5px; }
    .alarm-row {
      display: flex;
      align-items: center;
      gap: 8px;
      flex-wrap: wrap;
      margin-bottom: 12px;
    }
    input[type="time"] {
      flex: 1 1 115px;
      background: var(--bg-inset);
      color: var(--text);
      border: 1px solid var(--border-strong);
      border-radius: 10px;
      padding: 8px 10px;
      font-family: var(--mono);
      font-size: 0.95rem;
      color-scheme: dark;
    }
    .divider { height: 1px; background: var(--border); margin: 12px 0; }
    .buzzer-row {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
    }
    .diag-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 8px;
      margin-bottom: 12px;
    }
    .diag-item {
      background: var(--bg-inset);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 8px 10px;
      min-width: 0;
    }
    .diag-k { font-size: 0.7rem; color: var(--dim); text-transform: uppercase; letter-spacing: 0.05em; }
    .diag-v {
      font-family: var(--mono);
      font-size: 0.8rem;
      color: var(--text);
      margin-top: 2px;
      overflow: hidden;
      text-overflow: ellipsis;
      white-space: nowrap;
    }
    .toast {
      position: fixed;
      right: 18px;
      bottom: 18px;
      z-index: 50;
      background: var(--bg-elevated);
      border: 1px solid rgba(56, 189, 248, 0.45);
      color: var(--text);
      padding: 10px 14px;
      border-radius: 10px;
      font-size: 0.82rem;
      box-shadow: 0 12px 30px rgba(0, 0, 0, 0.55);
      opacity: 0;
      transform: translateY(10px);
      pointer-events: none;
      transition: opacity 0.2s, transform 0.2s;
    }
    .toast.show { opacity: 1; transform: translateY(0); }
    @media (max-width: 860px) {
      .grid-main { grid-template-columns: 1fr; }
      .clock-pomo { grid-template-columns: 1fr; justify-items: start; }
    }
    @media (max-width: 520px) {
      .metrics-grid, .diag-grid { grid-template-columns: 1fr; }
    }
  </style>
</head>
<body>
  <header class="topbar">
    <div class="topbar-inner">
      <div class="brand">
        <div class="brand-mark">
          <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
            <circle cx="12" cy="12" r="9"/><polyline points="12 7 12 12 15.5 14"/>
          </svg>
        </div>
        <div>
          <div class="brand-title">SmartDeskClock</div>
          <div class="brand-sub">YoloUNO ESP32-S3 Console</div>
        </div>
        <span class="badge cyan" id="fwBadge">FW v--</span>
      </div>
      <div class="nav-group">
        <span class="badge live" id="connPill"><span class="dot"></span><span id="connTxt">Live · 2s</span></span>
        <nav class="nav">
          <a href="/" class="active">
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <rect x="3" y="3" width="7" height="9" rx="1"/><rect x="14" y="3" width="7" height="5" rx="1"/>
              <rect x="14" y="12" width="7" height="9" rx="1"/><rect x="3" y="16" width="7" height="5" rx="1"/>
            </svg>
            Dashboard
          </a>
          <a href="/settings">
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <circle cx="12" cy="12" r="3"/>
              <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9c.26.6.85 1 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/>
            </svg>
            Wi-Fi &amp; OTA
          </a>
        </nav>
      </div>
    </div>
  </header>

  <main class="container">
    <section class="status-strip">
      <div class="strip-item">
        <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="#38bdf8" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
          <path d="M2 12h4l3-9 4 18 3-9h6"/>
        </svg>
        <span>Source: <strong id="srcTag">Checking sensors...</strong></span>
      </div>
      <div class="strip-item">
        <span class="badge" id="netPill">AP Mode</span>
        <span class="badge mono" id="chPill">Ch --</span>
        <span class="badge" id="otaPill">OTA: Idle</span>
      </div>
    </section>

    <div class="grid-main">
      <div class="col">
        <section class="card">
          <div class="card-head">
            <span class="card-title">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <circle cx="12" cy="12" r="9"/><polyline points="12 6 12 12 16 14"/>
              </svg>
              System Clock &amp; Pomodoro Studio
            </span>
            <span class="badge" id="pomoBadge">IDLE</span>
          </div>
          <div class="clock-pomo">
            <div>
              <div class="clock-time" id="clock">--:--:--</div>
              <div class="clock-meta">
                <span>GMT+7 Vietnam</span>
                <span>&bull;</span>
                <span id="ntpTag">Offline / Local Clock</span>
              </div>
              <div class="pomo-actions">
                <button class="emerald" onclick="act('/toggle?target=pomo', 'Toggled Pomodoro')" id="pomoBtn">
                  <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                    <polygon points="6 4 20 12 6 20 6 4"/>
                  </svg>
                  <span id="pomoBtnTxt">Start Focus</span>
                </button>
                <button onclick="act('/reset-pomo', 'Pomodoro reset to 25:00')">
                  <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                    <polyline points="1 4 1 10 7 10"/><path d="M3.51 15a9 9 0 1 0 2.13-9.36L1 10"/>
                  </svg>
                  Reset 25:00
                </button>
              </div>
            </div>
            <div class="ring-wrap">
              <svg class="ring-svg" viewBox="0 0 132 132">
                <circle class="ring-bg" cx="66" cy="66" r="54"/>
                <circle class="ring-fg" id="pomoRing" cx="66" cy="66" r="54"/>
              </svg>
              <div class="ring-center">
                <div class="ring-val" id="pomo">25:00</div>
                <div class="ring-phase" id="pomoState">IDLE</div>
              </div>
            </div>
          </div>
        </section>

        <section class="card">
          <div class="card-head">
            <span class="card-title">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <polyline points="22 12 18 12 15 21 9 3 6 12 2 12"/>
              </svg>
              Environment Telemetry &amp; Live Trends
            </span>
            <span class="badge mono">30-sample window</span>
          </div>
          <div class="metrics-grid">
            <div class="metric-card">
              <div class="metric-top">
                <span class="metric-label">
                  <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="#f59e0b" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/>
                  </svg>
                  Temperature
                </span>
                <span class="badge" id="tempAlert">Normal</span>
              </div>
              <div class="metric-val"><span id="temp">--.-</span><span class="metric-unit">&deg;C</span></div>
              <div class="spark-wrap">
                <svg class="spark-svg" id="tempSpark" viewBox="0 0 200 48" preserveAspectRatio="none"></svg>
              </div>
              <div class="metric-foot">
                <span id="tempMin">Min --</span>
                <span id="tempMax">Max --</span>
              </div>
            </div>

            <div class="metric-card">
              <div class="metric-top">
                <span class="metric-label">
                  <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="#38bdf8" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                    <circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41"/>
                  </svg>
                  Desk Light
                </span>
                <span class="badge" id="luxAlert">Good</span>
              </div>
              <div class="metric-val"><span id="lux">---</span><span class="metric-unit">lux</span></div>
              <div class="spark-wrap">
                <svg class="spark-svg" id="luxSpark" viewBox="0 0 200 48" preserveAspectRatio="none"></svg>
              </div>
              <div class="metric-foot">
                <span id="luxMin">Min --</span>
                <span id="luxMax">Max --</span>
              </div>
            </div>

            <div class="metric-card">
              <div class="metric-top">
                <span class="metric-label">
                  <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="#2dd4bf" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
                  </svg>
                  Humidity
                </span>
                <span class="badge">DHT20</span>
              </div>
              <div class="metric-val"><span id="hum">--.-</span><span class="metric-unit">%</span></div>
              <div class="bar-track"><div class="bar-fill" id="humBar"></div></div>
              <div class="metric-foot"><span>0%</span><span>Comfort 40-70%</span><span>100%</span></div>
            </div>

            <div class="metric-card">
              <div class="metric-top">
                <span class="metric-label">
                  <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="#10b981" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M20 21v-2a4 4 0 0 0-4-4H8a4 4 0 0 0-4 4v2"/><circle cx="12" cy="7" r="4"/>
                  </svg>
                  Presence &amp; Sitting
                </span>
                <span class="badge" id="presBadge">Empty</span>
              </div>
              <div class="metric-val"><span id="sitMin">0</span><span class="metric-unit">min</span></div>
              <div class="bar-track"><div class="bar-fill" id="sitBar"></div></div>
              <div class="metric-foot"><span id="pres">Empty</span><span>Break limit: 60m</span></div>
            </div>
          </div>
        </section>
      </div>

      <div class="col">
        <section class="card" id="lampCard">
          <div class="card-head">
            <span class="card-title">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <path d="M9 18h6"/><path d="M10 22h4"/>
                <path d="M15.09 14c.18-.98.65-1.74 1.41-2.5A4.65 4.65 0 0 0 18 8 6 6 0 0 0 6 8c0 1 .23 2.23 1.5 3.5A4.61 4.61 0 0 1 8.91 14"/>
              </svg>
              Smart Desk Lamp (NeoPixel)
            </span>
            <span class="badge" id="lampBadge">OFF</span>
          </div>

          <div class="lamp-preview">
            <div class="swatch-group">
              <div class="swatch" id="lampSwatch"></div>
              <div>
                <div class="mono" style="font-size:0.86rem;font-weight:700;" id="lampHex">#FFDCB4</div>
                <div class="mono" style="font-size:0.72rem;color:var(--muted);" id="lampRgb">rgb(255, 220, 180)</div>
              </div>
            </div>
            <label class="picker-wrap">
              <span>Custom RGB</span>
              <input type="color" id="lampColor" value="#ffdcb4" aria-label="RGB Desk Lamp Color">
            </label>
          </div>

          <div class="btn-row" style="margin-bottom:10px;">
            <button class="primary" onclick="act('/toggle?target=lamp', 'Toggled Desk Lamp')">
              <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <path d="M18.36 6.64a9 9 0 1 1-12.73 0"/><line x1="12" y1="2" x2="12" y2="12"/>
              </svg>
              <span id="lampBtnTxt">Turn Lamp ON</span>
            </button>
          </div>

          <div class="btn-row">
            <button class="amber" onclick="setRgb(255,220,180)">Warm Study</button>
            <button class="emerald" onclick="setRgb(0,255,100)">Break Green</button>
            <button onclick="setRgb(0,180,255)">Cool Blue</button>
          </div>
        </section>

        <section class="card">
          <div class="card-head">
            <span class="card-title">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <path d="M18 8A6 6 0 0 0 6 8c0 7-3 9-3 9h18s-3-2-3-9"/>
                <path d="M13.73 21a2 2 0 0 1-3.46 0"/>
              </svg>
              Alarm &amp; Active Buzzer
            </span>
            <span class="badge" id="alarmBadge">OFF</span>
          </div>

          <div class="alarm-row">
            <input type="time" id="alarmTime" value="07:00" aria-label="Alarm Time">
            <button class="primary" onclick="saveAlarm()">Save</button>
            <button onclick="offAlarm()">Off</button>
          </div>

          <div class="divider"></div>

          <div class="buzzer-row">
            <div>
              <div style="font-size:0.84rem;font-weight:600;">Active Buzzer (GPIO 10)</div>
              <div style="font-size:0.74rem;color:var(--muted);" id="buzzerSub">Audio alerts enabled</div>
            </div>
            <button id="buzzerBtn" onclick="toggleMute()">Mute Buzzer</button>
          </div>
        </section>

        <section class="card">
          <div class="card-head">
            <span class="card-title">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <rect x="4" y="4" width="16" height="16" rx="2"/><rect x="9" y="9" width="6" height="6"/>
                <line x1="9" y1="1" x2="9" y2="4"/><line x1="15" y1="1" x2="15" y2="4"/>
                <line x1="9" y1="20" x2="9" y2="23"/><line x1="15" y1="20" x2="15" y2="23"/>
              </svg>
              Device &amp; Network Diagnostics
            </span>
            <span class="badge">Node 1</span>
          </div>
          <div class="diag-grid">
            <div class="diag-item"><div class="diag-k">STA MAC</div><div class="diag-v" id="macVal">--</div></div>
            <div class="diag-item"><div class="diag-k">Wi-Fi Channel</div><div class="diag-v" id="chVal">--</div></div>
            <div class="diag-item"><div class="diag-k">AP IP</div><div class="diag-v" id="apIpVal">192.168.4.1</div></div>
            <div class="diag-item"><div class="diag-k">STA LAN IP</div><div class="diag-v" id="staIpVal">Disconnected</div></div>
          </div>
          <button style="width:100%;" onclick="window.location='/settings'">
            <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/>
              <path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><line x1="12" y1="20" x2="12.01" y2="20"/>
            </svg>
            Open Wi-Fi &amp; CoreIOT OTA Console
          </button>
        </section>
      </div>
    </div>
  </main>

  <div class="toast" id="toast"></div>

  <script>
    const CIRC = 339.292;
    const MAX_PTS = 30;
    let lastData = {};
    let alarmDirty = false;
    let lampEditUntil = 0;
    let colorTimer = null;
    let toastTimer = null;

    function loadHist(key) {
      try {
        const arr = JSON.parse(sessionStorage.getItem(key) || '[]');
        return Array.isArray(arr) ? arr.slice(-MAX_PTS) : [];
      } catch (e) { return []; }
    }
    let tempHist = loadHist('sdc_temp_hist');
    let luxHist  = loadHist('sdc_lux_hist');

    function pushHist(arr, key, val) {
      if (typeof val !== 'number' || !isFinite(val)) return;
      arr.push(val);
      if (arr.length > MAX_PTS) arr.shift();
      try { sessionStorage.setItem(key, JSON.stringify(arr)); } catch (e) {}
    }

    function showToast(msg) {
      const el = document.getElementById('toast');
      el.textContent = msg;
      el.classList.add('show');
      clearTimeout(toastTimer);
      toastTimer = setTimeout(() => el.classList.remove('show'), 2200);
    }

    function toHex2(n) { return Math.max(0, Math.min(255, n | 0)).toString(16).padStart(2, '0'); }
    function rgbToHex(r, g, b) { return '#' + toHex2(r) + toHex2(g) + toHex2(b); }

    function renderSpark(svgId, arr, color, gradId) {
      const svg = document.getElementById(svgId);
      if (!svg || arr.length === 0) return;
      const pts = arr.length === 1 ? [arr[0], arr[0]] : arr;
      let min = Math.min(...pts), max = Math.max(...pts);
      if (max - min < 0.01) { min -= 1; max += 1; }
      const w = 200, h = 48, pad = 4;
      const coords = pts.map((v, i) => {
        const x = (i / (pts.length - 1)) * w;
        const y = h - pad - ((v - min) / (max - min)) * (h - pad * 2);
        return [x.toFixed(1), y.toFixed(1)];
      });
      const linePts = coords.map(p => p[0] + ',' + p[1]).join(' ');
      const areaD = 'M 0,' + h + ' L ' + coords.map(p => p[0] + ' ' + p[1]).join(' L ') + ' L ' + w + ',' + h + ' Z';
      const last = coords[coords.length - 1];
      svg.innerHTML =
        `<defs><linearGradient id="${gradId}" x1="0" y1="0" x2="0" y2="1">` +
        `<stop offset="0%" stop-color="${color}" stop-opacity="0.34"/>` +
        `<stop offset="100%" stop-color="${color}" stop-opacity="0.0"/>` +
        `</linearGradient></defs>` +
        `<path d="${areaD}" fill="url(#${gradId})"/>` +
        `<polyline fill="none" stroke="${color}" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" points="${linePts}"/>` +
        `<circle cx="${last[0]}" cy="${last[1]}" r="3" fill="${color}"/>`;
    }

    function act(url, label) {
      fetch(url).then(r => r.json()).then(d => {
        updateUI(d);
        if (label) showToast(label);
      }).catch(() => showToast('Request failed — check node link'));
    }

    function setRgb(r, g, b) {
      lampEditUntil = Date.now() + 600;
      document.getElementById('lampColor').value = rgbToHex(r, g, b);
      act(`/lamp-color?r=${r}&g=${g}&b=${b}`, `Lamp RGB -> (${r}, ${g}, ${b})`);
    }

    function saveAlarm() {
      const val = document.getElementById('alarmTime').value || '07:00';
      const parts = val.split(':');
      alarmDirty = false;
      act(`/set-alarm?hour=${parts[0]}&min=${parts[1]}&enabled=1`, `Alarm saved for ${val}`);
    }

    function offAlarm() {
      alarmDirty = false;
      act('/set-alarm?enabled=0', 'Alarm disabled');
    }

    function toggleMute() {
      const next = lastData.buzzer_muted ? 0 : 1;
      act(`/mute?state=${next}`, next ? 'Active Buzzer muted' : 'Active Buzzer unmuted');
    }

    function updateUI(d) {
      if (!d) return;
      lastData = d;
      document.getElementById('fwBadge').textContent = 'FW v' + (d.fw || '--');
      document.getElementById('srcTag').textContent = d.sensor_src || '--';

      const netPill = document.getElementById('netPill');
      if (d.sta_connected) {
        netPill.className = 'badge live';
        netPill.textContent = 'STA ' + d.sta_ip;
      } else {
        netPill.className = 'badge cyan';
        netPill.textContent = 'AP ' + (d.ap_ip || '192.168.4.1');
      }
      document.getElementById('chPill').textContent = 'Ch ' + (d.wifi_ch || '--');
      document.getElementById('otaPill').textContent = 'OTA: ' + (d.ota_status || 'Idle');

      document.getElementById('clock').textContent = d.clock || '--:--:--';
      document.getElementById('ntpTag').textContent = d.sta_connected ? 'NTP pool.ntp.org Synced' : 'Local Boot Clock (Offline)';

      document.getElementById('pomo').textContent = d.pomo || '25:00';
      const phase = d.pomo_state || 'IDLE';
      document.getElementById('pomoState').textContent = phase;
      const pomoBadge = document.getElementById('pomoBadge');
      pomoBadge.textContent = phase;
      pomoBadge.className = 'badge ' + (phase === 'FOCUS' ? 'warn' : (phase === 'BREAK' ? 'live' : ''));

      const ring = document.getElementById('pomoRing');
      const total = d.pomo_total || 1500;
      const rem = typeof d.pomo_sec === 'number' ? d.pomo_sec : total;
      const ratio = phase === 'IDLE' ? 1 : Math.max(0, Math.min(1, rem / total));
      ring.style.strokeDashoffset = (CIRC * (1 - ratio)).toFixed(2);
      ring.style.stroke = phase === 'FOCUS' ? 'var(--amber)' : (phase === 'BREAK' ? 'var(--emerald)' : 'var(--cyan)');

      document.getElementById('pomoBtnTxt').textContent = phase === 'IDLE' ? 'Start Focus' : 'Stop Pomodoro';

      const temp = Number(d.temp);
      document.getElementById('temp').textContent = isFinite(temp) ? temp.toFixed(1) : '--.-';
      const tempAlert = document.getElementById('tempAlert');
      tempAlert.textContent = temp > 33 ? 'High >33C' : 'Normal';
      tempAlert.className = 'badge ' + (temp > 33 ? 'danger' : 'live');
      pushHist(tempHist, 'sdc_temp_hist', temp);
      renderSpark('tempSpark', tempHist, '#f59e0b', 'gradTemp');
      if (tempHist.length) {
        document.getElementById('tempMin').textContent = 'Min ' + Math.min(...tempHist).toFixed(1);
        document.getElementById('tempMax').textContent = 'Max ' + Math.max(...tempHist).toFixed(1);
      }

      const lux = Number(d.lux);
      document.getElementById('lux').textContent = isFinite(lux) ? lux.toFixed(0) : '---';
      const luxAlert = document.getElementById('luxAlert');
      luxAlert.textContent = lux < 150 ? 'Low <150lx' : 'Optimal';
      luxAlert.className = 'badge ' + (lux < 150 ? 'warn' : 'live');
      pushHist(luxHist, 'sdc_lux_hist', lux);
      renderSpark('luxSpark', luxHist, '#38bdf8', 'gradLux');
      if (luxHist.length) {
        document.getElementById('luxMin').textContent = 'Min ' + Math.min(...luxHist).toFixed(0);
        document.getElementById('luxMax').textContent = 'Max ' + Math.max(...luxHist).toFixed(0);
      }

      const hum = Number(d.hum);
      document.getElementById('hum').textContent = isFinite(hum) ? hum.toFixed(1) : '--.-';
      document.getElementById('humBar').style.width = (isFinite(hum) ? Math.max(0, Math.min(100, hum)) : 0) + '%';

      const presBadge = document.getElementById('presBadge');
      presBadge.textContent = d.presence ? 'At Desk' : 'Empty';
      presBadge.className = 'badge ' + (d.presence ? 'live' : '');
      document.getElementById('pres').textContent = d.presence ? 'Seated' : 'Empty';
      const sit = d.sit_minutes || 0;
      document.getElementById('sitMin').textContent = sit;
      const sitBar = document.getElementById('sitBar');
      sitBar.style.width = Math.min(100, (sit / 60) * 100).toFixed(1) + '%';
      sitBar.style.background = sit > 60 ? 'var(--amber)' : 'linear-gradient(90deg, var(--cyan), var(--emerald))';

      const r = d.lamp_r ?? 255, g = d.lamp_g ?? 220, b = d.lamp_b ?? 180;
      const hex = rgbToHex(r, g, b);
      const lampCard = document.getElementById('lampCard');
      lampCard.style.setProperty('--lamp-rgb', `${r}, ${g}, ${b}`);
      lampCard.classList.toggle('lamp-on', !!d.lamp);
      document.getElementById('lampHex').textContent = hex.toUpperCase();
      document.getElementById('lampRgb').textContent = `rgb(${r}, ${g}, ${b})`;
      const picker = document.getElementById('lampColor');
      if (document.activeElement !== picker && Date.now() > lampEditUntil) {
        picker.value = hex;
      }
      const lampBadge = document.getElementById('lampBadge');
      lampBadge.textContent = d.lamp ? 'ON' : 'OFF';
      lampBadge.className = 'badge ' + (d.lamp ? 'warn' : '');
      document.getElementById('lampBtnTxt').textContent = d.lamp ? 'Turn Lamp OFF' : 'Turn Lamp ON';

      const alarmEl = document.getElementById('alarmTime');
      if (!alarmDirty && document.activeElement !== alarmEl && d.alarm) {
        alarmEl.value = d.alarm;
      }
      const alarmBadge = document.getElementById('alarmBadge');
      if (d.alarm_ringing) {
        alarmBadge.textContent = 'RINGING';
        alarmBadge.className = 'badge danger';
      } else if (d.alarm_enabled) {
        alarmBadge.textContent = 'ON ' + d.alarm;
        alarmBadge.className = 'badge cyan';
      } else {
        alarmBadge.textContent = 'OFF';
        alarmBadge.className = 'badge';
      }

      const bBtn = document.getElementById('buzzerBtn');
      const bSub = document.getElementById('buzzerSub');
      if (d.buzzer_muted) {
        bBtn.textContent = 'Unmute Buzzer';
        bBtn.className = 'danger';
        bSub.textContent = 'Muted — alerts silenced';
      } else {
        bBtn.textContent = 'Mute Buzzer';
        bBtn.className = '';
        bSub.textContent = 'Audio alerts enabled';
      }

      document.getElementById('macVal').textContent = d.mac || '--';
      document.getElementById('chVal').textContent = 'Channel ' + (d.wifi_ch || '--');
      document.getElementById('apIpVal').textContent = d.ap_ip || '192.168.4.1';
      document.getElementById('staIpVal').textContent = d.sta_connected ? d.sta_ip : 'Disconnected';

      const connPill = document.getElementById('connPill');
      connPill.className = 'badge live';
      document.getElementById('connTxt').textContent = 'Live · 2s';
    }

    function poll() {
      fetch('/sensors').then(r => r.json()).then(updateUI).catch(() => {
        const connPill = document.getElementById('connPill');
        connPill.className = 'badge danger';
        document.getElementById('connTxt').textContent = 'Offline';
      });
    }

    document.getElementById('alarmTime').addEventListener('input', () => { alarmDirty = true; });

    document.getElementById('lampColor').addEventListener('input', (e) => {
      lampEditUntil = Date.now() + 600;
      const v = e.target.value;
      const r = parseInt(v.slice(1, 3), 16);
      const g = parseInt(v.slice(3, 5), 16);
      const b = parseInt(v.slice(5, 7), 16);
      clearTimeout(colorTimer);
      colorTimer = setTimeout(() => {
        fetch(`/lamp-color?r=${r}&g=${g}&b=${b}`).then(res => res.json()).then(updateUI).catch(() => {});
      }, 120);
    });

    document.getElementById('lampColor').addEventListener('change', (e) => {
      const v = e.target.value;
      setRgb(parseInt(v.slice(1, 3), 16), parseInt(v.slice(3, 5), 16), parseInt(v.slice(5, 7), 16));
    });

    poll();
    setInterval(poll, 2000);
  </script>
</body>
</html>
)WEBUI";

static const char SETTINGS_HTML[] PROGMEM = R"WEBUI(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>SmartDeskClock — Wi-Fi &amp; CoreIOT OTA Console</title>
  <style>
    :root {
      --bg-canvas: #070b14;
      --bg-surface: #0f172a;
      --bg-elevated: #162038;
      --bg-inset: #090e1a;
      --border: rgba(148, 163, 184, 0.16);
      --border-strong: rgba(148, 163, 184, 0.28);
      --text: #f8fafc;
      --muted: #94a3b8;
      --dim: #64748b;
      --cyan: #38bdf8;
      --emerald: #10b981;
      --amber: #f59e0b;
      --rose: #f43f5e;
      --violet: #8b5cf6;
      --mono: ui-monospace, "Cascadia Code", "Fira Code", Consolas, monospace;
      --sans: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
    }
    * { box-sizing: border-box; }
    html, body { margin: 0; padding: 0; }
    body {
      font-family: var(--sans);
      color: var(--text);
      background:
        radial-gradient(900px 420px at 18% -8%, rgba(56, 189, 248, 0.14), transparent 60%),
        radial-gradient(760px 380px at 88% -10%, rgba(139, 92, 246, 0.14), transparent 60%),
        var(--bg-canvas);
      min-height: 100vh;
      line-height: 1.45;
      -webkit-font-smoothing: antialiased;
    }
    .topbar {
      position: sticky;
      top: 0;
      z-index: 30;
      background: rgba(7, 11, 20, 0.84);
      backdrop-filter: blur(12px);
      border-bottom: 1px solid var(--border);
    }
    .topbar-inner {
      max-width: 1120px;
      margin: 0 auto;
      padding: 12px 20px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      flex-wrap: wrap;
    }
    .brand { display: flex; align-items: center; gap: 10px; }
    .brand-mark {
      width: 34px;
      height: 34px;
      border-radius: 10px;
      background: linear-gradient(135deg, rgba(56, 189, 248, 0.22), rgba(139, 92, 246, 0.22));
      border: 1px solid rgba(56, 189, 248, 0.35);
      display: grid;
      place-items: center;
      color: var(--cyan);
    }
    .brand-title { font-weight: 700; font-size: 1rem; letter-spacing: -0.01em; }
    .brand-sub { font-size: 0.72rem; color: var(--muted); }
    .badge {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 4px 10px;
      border-radius: 999px;
      font-size: 0.73rem;
      font-weight: 600;
      border: 1px solid var(--border);
      background: var(--bg-elevated);
      color: var(--muted);
      font-family: var(--mono);
    }
    .badge.cyan { color: var(--cyan); border-color: rgba(56, 189, 248, 0.35); background: rgba(56, 189, 248, 0.1); }
    .badge.live { color: var(--emerald); border-color: rgba(16, 185, 129, 0.35); background: rgba(16, 185, 129, 0.1); }
    .badge.violet { color: #c4b5fd; border-color: rgba(139, 92, 246, 0.45); background: rgba(139, 92, 246, 0.14); }
    .badge.danger { color: var(--rose); border-color: rgba(244, 63, 94, 0.42); background: rgba(244, 63, 94, 0.14); }
    .dot { width: 7px; height: 7px; border-radius: 50%; background: currentColor; box-shadow: 0 0 8px currentColor; }
    .badge.live .dot { animation: pulse 2s infinite; }
    @keyframes pulse { 0%, 100% { opacity: 1; } 50% { opacity: 0.35; } }
    .nav-group { display: flex; align-items: center; gap: 10px; flex-wrap: wrap; }
    .nav {
      display: inline-flex;
      background: var(--bg-surface);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 3px;
      gap: 4px;
    }
    .nav a {
      text-decoration: none;
      color: var(--muted);
      font-size: 0.82rem;
      font-weight: 600;
      padding: 6px 12px;
      border-radius: 7px;
      display: inline-flex;
      align-items: center;
      gap: 6px;
      transition: background 0.15s, color 0.15s;
    }
    .nav a:hover { color: var(--text); }
    .nav a.active { background: var(--bg-elevated); color: var(--cyan); }
    .container { max-width: 1120px; margin: 0 auto; padding: 18px 20px 32px; }
    .grid-main {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 18px;
      align-items: start;
    }
    .card {
      background: linear-gradient(180deg, rgba(22, 32, 56, 0.55), rgba(15, 23, 42, 0.96));
      border: 1px solid var(--border);
      border-radius: 18px;
      padding: 20px;
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.04), 0 12px 30px -18px rgba(0, 0, 0, 0.8);
    }
    .card-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      margin-bottom: 14px;
    }
    .card-title {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      font-size: 0.78rem;
      text-transform: uppercase;
      letter-spacing: 0.07em;
      color: var(--muted);
      font-weight: 700;
    }
    .card-title svg { color: var(--cyan); }
    .diag-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 8px;
      margin-bottom: 16px;
    }
    .diag-item {
      background: var(--bg-inset);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 8px 10px;
      min-width: 0;
    }
    .diag-k { font-size: 0.7rem; color: var(--dim); text-transform: uppercase; letter-spacing: 0.05em; }
    .diag-v {
      font-family: var(--mono);
      font-size: 0.82rem;
      color: var(--text);
      margin-top: 2px;
      overflow: hidden;
      text-overflow: ellipsis;
      white-space: nowrap;
    }
    label.field-lbl {
      display: block;
      font-size: 0.76rem;
      color: var(--muted);
      font-weight: 600;
      margin-bottom: 6px;
    }
    .input-wrap {
      position: relative;
      margin-bottom: 12px;
    }
    input[type="text"], input[type="password"] {
      width: 100%;
      padding: 10px 12px;
      border-radius: 10px;
      border: 1px solid var(--border-strong);
      background: var(--bg-inset);
      color: var(--text);
      font-family: var(--sans);
      font-size: 0.9rem;
    }
    input[type="text"]:focus, input[type="password"]:focus {
      outline: none;
      border-color: var(--cyan);
    }
    .eye-btn {
      position: absolute;
      right: 8px;
      top: 50%;
      transform: translateY(-50%);
      background: transparent;
      border: none;
      color: var(--muted);
      padding: 4px;
      cursor: pointer;
    }
    .eye-btn:hover { color: var(--text); transform: translateY(-50%); }
    .hint {
      font-size: 0.78rem;
      color: var(--muted);
      background: rgba(56, 189, 248, 0.08);
      border: 1px solid rgba(56, 189, 248, 0.22);
      border-radius: 10px;
      padding: 8px 10px;
      margin-bottom: 14px;
    }
    button.action {
      width: 100%;
      font-family: var(--sans);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 10px 14px;
      font-size: 0.88rem;
      font-weight: 600;
      cursor: pointer;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 8px;
      color: var(--text);
      background: var(--bg-elevated);
      margin-bottom: 10px;
      transition: transform 0.12s, background 0.18s, border-color 0.18s;
    }
    button.action:hover { border-color: var(--border-strong); transform: translateY(-1px); }
    button.action.primary { background: #0284c7; border-color: rgba(56, 189, 248, 0.45); }
    button.action.primary:hover { background: #0369a1; }
    button.action.ota { background: #7c3aed; border-color: rgba(167, 139, 250, 0.5); }
    button.action.ota:hover { background: #6d28d9; }
    .ota-box {
      background: var(--bg-inset);
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 12px;
      margin-bottom: 14px;
    }
    .ota-row {
      display: flex;
      justify-content: space-between;
      align-items: center;
      gap: 10px;
      font-size: 0.82rem;
    }
    .ota-status {
      margin-top: 8px;
      font-family: var(--mono);
      font-size: 0.78rem;
      color: var(--cyan);
      word-break: break-word;
    }
    .divider { height: 1px; background: var(--border); margin: 14px 0; }
    .console {
      background: #050811;
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 10px 12px;
      font-family: var(--mono);
      font-size: 0.76rem;
      color: #cbd5e1;
      height: 138px;
      overflow-y: auto;
      white-space: pre-wrap;
      word-break: break-word;
    }
    @media (max-width: 860px) {
      .grid-main { grid-template-columns: 1fr; }
    }
    @media (max-width: 520px) {
      .diag-grid { grid-template-columns: 1fr; }
    }
  </style>
</head>
<body>
  <header class="topbar">
    <div class="topbar-inner">
      <div class="brand">
        <div class="brand-mark">
          <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
            <circle cx="12" cy="12" r="9"/><polyline points="12 7 12 12 15.5 14"/>
          </svg>
        </div>
        <div>
          <div class="brand-title">SmartDeskClock</div>
          <div class="brand-sub">Network &amp; CoreIOT OTA Console</div>
        </div>
        <span class="badge cyan" id="fwBadge">FW v--</span>
      </div>
      <div class="nav-group">
        <span class="badge live" id="connPill"><span class="dot"></span><span id="connTxt">Live · 2s</span></span>
        <nav class="nav">
          <a href="/">
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <rect x="3" y="3" width="7" height="9" rx="1"/><rect x="14" y="3" width="7" height="5" rx="1"/>
              <rect x="14" y="12" width="7" height="9" rx="1"/><rect x="3" y="16" width="7" height="5" rx="1"/>
            </svg>
            Dashboard
          </a>
          <a href="/settings" class="active">
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <circle cx="12" cy="12" r="3"/>
              <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9c.26.6.85 1 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/>
            </svg>
            Wi-Fi &amp; OTA
          </a>
        </nav>
      </div>
    </div>
  </header>

  <main class="container">
    <div class="grid-main">
      <section class="card">
        <div class="card-head">
          <span class="card-title">
            <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/>
              <path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><line x1="12" y1="20" x2="12.01" y2="20"/>
            </svg>
            Wi-Fi Configuration (STA Mode)
          </span>
          <span class="badge" id="staBadge">AP Fallback</span>
        </div>

        <div class="diag-grid">
          <div class="diag-item"><div class="diag-k">AP SSID</div><div class="diag-v">SmartDesk_Clock_AP</div></div>
          <div class="diag-item"><div class="diag-k">AP IP</div><div class="diag-v" id="apIpVal">192.168.4.1</div></div>
          <div class="diag-item"><div class="diag-k">STA LAN IP</div><div class="diag-v" id="staIpVal">Disconnected</div></div>
          <div class="diag-item"><div class="diag-k">Wi-Fi Channel</div><div class="diag-v" id="chVal">--</div></div>
          <div class="diag-item"><div class="diag-k">STA MAC</div><div class="diag-v" id="macVal">--</div></div>
          <div class="diag-item"><div class="diag-k">NTP Server</div><div class="diag-v">pool.ntp.org (GMT+7)</div></div>
        </div>

        <form id="wifiForm">
          <label class="field-lbl" for="ssid">Wi-Fi Network Name (SSID)</label>
          <div class="input-wrap">
            <input id="ssid" type="text" placeholder="Enter 2.4 GHz Wi-Fi SSID" required>
          </div>
          <label class="field-lbl" for="pass">Wi-Fi Password</label>
          <div class="input-wrap">
            <input id="pass" type="password" placeholder="Leave blank if open network" style="padding-right:38px;">
            <button type="button" class="eye-btn" onclick="togglePass()" aria-label="Toggle password visibility">
              <svg id="eyeSvg" width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
                <path d="M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z"/><circle cx="12" cy="12" r="3"/>
              </svg>
            </button>
          </div>
          <div class="hint">
            Note: ESP32-S3 supports <strong>2.4 GHz Wi-Fi only</strong>. On iPhone Hotspot, enable <em>Maximize Compatibility</em>.
          </div>
          <button type="submit" class="action primary">
            <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <polyline points="23 4 23 10 17 10"/><path d="M20.49 15a9 9 0 1 1-2.12-9.36L23 10"/>
            </svg>
            Connect Wi-Fi &amp; Sync NTP
          </button>
        </form>
      </section>

      <section class="card">
        <div class="card-head">
          <span class="card-title">
            <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
              <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/>
              <polyline points="7 10 12 15 17 10"/><line x1="12" y1="15" x2="12" y2="3"/>
            </svg>
            CoreIOT OTA Firmware Console (T14)
          </span>
          <span class="badge violet" id="fwVerBadge">v--</span>
        </div>

        <div class="ota-box">
          <div class="ota-row">
            <span style="color:var(--muted);">Package Title: <strong id="fwTitle" style="color:var(--text);">SmartDeskClock</strong></span>
            <span class="badge mono" id="clockMini">--:--:--</span>
          </div>
          <div class="ota-status" id="otaStatus">Status: Idle</div>
        </div>

        <button class="action ota" onclick="triggerCoreIotOta()">
          <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
            <path d="M18 10h-1.26A8 8 0 1 0 9 20h9a5 5 0 0 0 0-10z"/>
          </svg>
          Check &amp; Update from CoreIOT (T14)
        </button>

        <div class="divider"></div>

        <label class="field-lbl" for="otaUrl">Optional: Direct .bin Firmware URL (HTTP / HTTPS)</label>
        <div class="input-wrap">
          <input id="otaUrl" type="text" placeholder="http://192.168.1.x:8000/firmware.bin">
        </div>
        <button class="action" onclick="triggerCustomOta()">
          <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">
            <polyline points="8 17 12 21 16 17"/><line x1="12" y1="12" x2="12" y2="21"/>
            <path d="M20.88 18.09A5 5 0 0 0 18 9h-1.26A8 8 0 1 0 3 16.29"/>
          </svg>
          Flash from Custom URL
        </button>

        <div class="field-lbl" style="margin-top:12px;">Live Activity Log</div>
        <div class="console" id="consoleLog"></div>
      </section>
    </div>
  </main>

  <script>
    let ssidSeeded = false;
    let lastOtaStatus = '';
    let lastStaIp = '';

    function appendLog(msg) {
      const box = document.getElementById('consoleLog');
      const now = new Date().toTimeString().slice(0, 8);
      box.textContent += `[${now}] ${msg}\n`;
      box.scrollTop = box.scrollHeight;
    }

    function togglePass() {
      const el = document.getElementById('pass');
      el.type = el.type === 'password' ? 'text' : 'password';
    }

    document.getElementById('wifiForm').onsubmit = function(e) {
      e.preventDefault();
      const s = document.getElementById('ssid').value.trim();
      const p = document.getElementById('pass').value;
      appendLog(`Connecting to STA SSID "${s}"...`);
      fetch(`/connect?ssid=${encodeURIComponent(s)}&pass=${encodeURIComponent(p)}`)
        .then(r => r.text())
        .then(t => appendLog(t))
        .catch(() => appendLog('Failed to send Wi-Fi connect request.'));
    };

    function triggerCoreIotOta() {
      appendLog('Checking CoreIOT shared attributes (fw_title, fw_version)...');
      fetch('/ota')
        .then(r => r.text())
        .then(t => appendLog(t))
        .catch(() => appendLog('OTA trigger request failed.'));
    }

    function triggerCustomOta() {
      const raw = document.getElementById('otaUrl').value.trim();
      if (!raw) {
        appendLog('Enter a direct .bin URL first, or click Check & Update from CoreIOT.');
        return;
      }
      appendLog(`Starting custom OTA from ${raw}...`);
      fetch(`/ota?url=${encodeURIComponent(raw)}`)
        .then(r => r.text())
        .then(t => appendLog(t))
        .catch(() => appendLog('Custom OTA trigger failed.'));
    }

    function updateSettings(d) {
      if (!d) return;
      document.getElementById('fwBadge').textContent = 'FW v' + (d.fw || '--');
      document.getElementById('fwVerBadge').textContent = 'v' + (d.fw || '--');
      document.getElementById('fwTitle').textContent = d.fw_title || 'SmartDeskClock';
      document.getElementById('clockMini').textContent = d.clock || '--:--:--';
      document.getElementById('apIpVal').textContent = d.ap_ip || '192.168.4.1';
      document.getElementById('staIpVal').textContent = d.sta_connected ? d.sta_ip : 'Disconnected';
      document.getElementById('chVal').textContent = 'Channel ' + (d.wifi_ch || '--');
      document.getElementById('macVal').textContent = d.mac || '--';

      const staBadge = document.getElementById('staBadge');
      staBadge.textContent = d.sta_connected ? ('STA ' + d.sta_ip) : 'AP Fallback';
      staBadge.className = 'badge ' + (d.sta_connected ? 'live' : 'cyan');

      const ssidInput = document.getElementById('ssid');
      if (!ssidSeeded && document.activeElement !== ssidInput && d.sta_ssid) {
        ssidInput.value = d.sta_ssid;
        ssidSeeded = true;
      }

      if (d.ota_status) {
        document.getElementById('otaStatus').textContent = 'Status: ' + d.ota_status;
        if (d.ota_status !== lastOtaStatus) {
          if (lastOtaStatus !== '') appendLog('OTA -> ' + d.ota_status);
          lastOtaStatus = d.ota_status;
        }
      }
      if (d.sta_connected && d.sta_ip !== lastStaIp) {
        if (lastStaIp !== '') appendLog(`Wi-Fi STA connected: http://${d.sta_ip}/ (Ch ${d.wifi_ch})`);
        lastStaIp = d.sta_ip;
      }

      const connPill = document.getElementById('connPill');
      connPill.className = 'badge live';
      document.getElementById('connTxt').textContent = 'Live · 2s';
    }

    function poll() {
      fetch('/sensors').then(r => r.json()).then(updateSettings).catch(() => {
        const connPill = document.getElementById('connPill');
        connPill.className = 'badge danger';
        document.getElementById('connTxt').textContent = 'Offline';
      });
    }

    appendLog('Console ready. Polling /sensors every 2s.');
    poll();
    setInterval(poll, 2000);
  </script>
</body>
</html>
)WEBUI";
