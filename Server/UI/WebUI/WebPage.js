// WebPage.js
// Holds the main page script, sent locked after login. The login page is LoginPage.js.
// Room 1 map, Requests slide-in panel and spot clicks come from RequestsView.js.
// Client names are shown with textContent, so a nasty name cannot inject code.
const Fs = require("fs");
const Path = require("path");
const { RequestsStyle, RequestsHtml, RequestsScript } = require("./RequestsView");
const PageScript = `
// LockPage: the Server said Locked, reloads the page so the key is wiped and the login page comes back. Calls location.reload.
function LockPage() {
  location.reload();
}

// ShowTools: shows the top Requests button. Calls getElementById.
function ShowTools() {
  document.getElementById("Tools").style.display = "";
}

// ShowMain: shows the map and the top Requests button, starts the map refresh. Calls ShowTools, DrawMainMap, setInterval.
function ShowMain() {
  document.getElementById("Main").style.display = "";
  ShowTools();
  if (typeof DrawMainMap === "function") DrawMainMap();
  Refresh();
}

// Refresh: the one heartbeat, updates the map and the requests. Calls DrawMainMap, DrawRequests.
function Refresh() {
  DrawMainMap();
  DrawRequests();
}

setInterval(Refresh, 2000);
`;

// PageHtml: the page skeleton read from WebPageHtml.html and WebPageStyle.css at Server start, markers swapped for the real parts. Calls fs.readFileSync, replace.
const PageHtml = Fs.readFileSync(Path.join(__dirname, "WebPageHtml.html"), "utf8")
  .replace("{{WebPageStyle}}", function () { return Fs.readFileSync(Path.join(__dirname, "WebPageStyle.css"), "utf8"); })
  .replace("{{RequestsStyle}}", function () { return RequestsStyle; })
  .replace("{{RequestsHtml}}", function () { return RequestsHtml; })
  .replace("{{PageScript}}", function () { return PageScript; })
  .replace("{{RequestsScript}}", function () { return RequestsScript; });

module.exports = { PageHtml };