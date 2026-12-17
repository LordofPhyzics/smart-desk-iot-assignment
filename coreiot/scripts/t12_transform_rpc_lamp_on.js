// T12 - Transformation script: turn the telemetry into an RPC request
// Next node: Action > rpc call request
var rpc = {method: "setLamp", params: true};
return {msg: rpc, metadata: metadata, msgType: msgType};
