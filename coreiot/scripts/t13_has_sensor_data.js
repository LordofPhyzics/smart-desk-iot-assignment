// T13 - Script filter [1]: only real sensor telemetry continues.
// Gateway also posts {"last_event": ...} messages without temperature; skip them
// so they are not treated as "back to normal" and do not clear the alarm.
return msg.temperature != null;
