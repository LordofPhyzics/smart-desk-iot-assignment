// T13 - Transformation script after Create alarm --[Created]-->
// Builds the JSON body for Telegram's sendMessage API.
// Replace CHAT_ID with your own chat id (see tutorial, step T13.1).
var d = msg.details;
var lines = "Smart Desk alert\n";
if (d.temperature != null && d.temperature > 33) {
    lines = lines + "High temperature: " + d.temperature + " C\n";
}
if (d.sit_minutes != null && d.sit_minutes > 60) {
    lines = lines + "You have been sitting for " + d.sit_minutes + " minutes. Take a break!\n";
}
var body = {chat_id: "CHAT_ID", text: lines};
return {msg: body, metadata: metadata, msgType: msgType};
