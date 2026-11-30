// T13 - "Alarm details builder" inside the Create alarm node
var details = {};
details.temperature = msg.temperature;
details.sit_minutes = msg.sit_minutes;
details.light = msg.light;
return details;
