// PingWorker.js
// Runs in its own worker thread, started by Server.js. It only answers "are you alive?" with "alive".
// Listens on 127.0.0.1:8081. Funnel sends the public /ping here. No other logic, no files, no state.
// Whatever Server.js is busy with, this thread keeps answering.
const http = require("http");
const Port = 8081;

// AnswerAlive: replies "alive" to any knock. Calls Res.writeHead, Res.end.
function AnswerAlive(Req, Res) {
  Res.writeHead(200, { "Content-Type": "text/plain" });
  Res.end("alive");
}

http.createServer(AnswerAlive).listen(Port, "127.0.0.1");