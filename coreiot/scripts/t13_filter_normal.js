// T13 - Script filter [4a] "Back to normal" (hysteresis), connected from [1] Has sensor data --True-->.
// True -> Clear alarm. Alarm is cleared only when temperature has dropped clearly below the
// 33 C threshold (32 C), so sensor noise around 33 C cannot create/clear the alarm repeatedly
// (each new "Created" would send another Discord message).
return (msg.temperature < 32)
    && (msg.sit_minutes == null || msg.sit_minutes <= 60);
