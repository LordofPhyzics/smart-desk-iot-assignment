// T12 - Script filter: dark desk + user present + lamp currently off
// Node: Filter > script   (works as TBEL or JavaScript)
return msg.light != null && msg.light < 150
    && msg.presence == 1
    && msg.lamp == false;
