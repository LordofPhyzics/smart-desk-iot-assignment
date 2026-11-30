// T13 - Script filter [2]: True = alert condition, False = back to normal (clears the alarm)
return (msg.temperature > 33)
    || (msg.sit_minutes != null && msg.sit_minutes > 60);
