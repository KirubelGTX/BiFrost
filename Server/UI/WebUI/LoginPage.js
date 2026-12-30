// LoginPage.js
// Builds the login page (the only page sent before login) from LoginPageHtml.html, WebPageStyle.css, LoginStyle.css and LoginScript.js.
// Files are read once at Server start, glued together, then every comment is stripped. No HTML or CSS code lives in this file.
const Fs = require("fs");
const Path = require("path");
const { StripComments } = require("./StripComments");

// LoginHtml: the login page text, the skeleton file with its markers swapped for the real parts, then every comment taken out. Calls StripComments, fs.readFileSync, replace.
const LoginHtml = StripComments(Fs.readFileSync(Path.join(__dirname, "LoginPageHtml.html"), "utf8")
  .replace("{{WebPageStyle}}", function () { return Fs.readFileSync(Path.join(__dirname, "WebPageStyle.css"), "utf8"); })
  .replace("{{LoginStyle}}", function () { return Fs.readFileSync(Path.join(__dirname, "LoginStyle.css"), "utf8"); })
  .replace("{{LoginScript}}", function () { return Fs.readFileSync(Path.join(__dirname, "LoginScript.js"), "utf8"); }));

module.exports = { LoginHtml };