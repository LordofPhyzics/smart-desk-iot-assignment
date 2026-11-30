// T13 - Transformation script [5] after Create alarm --[Created]-->
// Builds the JSON body for a Discord channel webhook ({"content": "..."}).
var d = msg.details;
var text = "**Smart Desk alert**\n";
if (d.temperature != null && d.temperature > 33) {
    text = text + "High temperature: " + d.temperature + " C\n";
}
if (d.sit_minutes != null && d.sit_minutes > 60) {
    text = text + "Sitting for " + d.sit_minutes + " minutes. Take a break!\n";
}
return {msg: {content: text}, metadata: metadata, msgType: msgType};
