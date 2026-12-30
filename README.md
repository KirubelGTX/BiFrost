<!-- README.md: explains what BiFrost is, how to build it, how it works and its status -->

# 🌈 BiFrost

Control a Windows PC's Mobile Hotspot (status, on/off, name, password) locally, and see and switch it remotely from a web page.

The Client **never asks for admin** and runs on plain Windows 11 with nothing to install.

## ✨ Features

- Local window: hotspot status, name and password, On/Off and Apply
- Web page with live room maps (Room 1: 22 spots, Room 2: 14 spots)
- Join requests that the admin accepts with a per-PC password
- Remote On/Off switch over a permanent WebSocket line
- Move a PC to another spot with a right click
- Auto-update with sha256 file checks

## 🧩 How it works

| Part | Made with | Job |
|---|---|---|
| Client (`BiFrostClient.exe`) | C++20, Win32, WinHTTP | Controls the hotspot and only connects out |
| Guard (`Zbf.exe`) | C++ | Client and guard restart each other |
| Server app (`BiFrostServer.exe`) | C++ | Starts Node.js and Tailscale Funnel |
| Web server (`Server.js`) | Node.js, built-in modules only | Web page, requests, reports, orders |
| Updaters (`au.exe`, `aus.exe`) | C++ | Fetch and serve new versions |

The Client pings every 10 seconds, then sends an encrypted report. A PC shows offline after 30 seconds without one.

## 🔒 Security

- PBKDF2 + AES-256-GCM for reports, orders and admin messages
- Each PC has its own password
- Admin actions go through one locked route, `POST /api`
- `/ping` and `/request` are open on purpose

## 🛠️ Build

Needs Visual Studio Build Tools ("Desktop development with C++"), CMake and Ninja.

```powershell
.\build.bat
```

Output: `build\Client\BiFrostClient.exe` and `build\Server\BiFrostServer.exe`

## 🚀 Run

**Server PC:** install Node.js and Tailscale (with Funnel enabled), open `BiFrostServer.exe`, accept the admin prompt, set the admin password and press **Start**.

**Client PC:** put `BiFrostClient.exe` and `ServerHost.txt` in the same folder. `ServerHost.txt` holds one line: the Server name, without `https://` or a slash.

## 📁 Files

### Root

- `CMakeLists.txt`: shared build rules, adds Client and Server
- `build.bat`: one-click build and DLL list
- `.gitignore`: keeps build and test stuff out of git
- `PROJECT.txt`: plan, notes and status
- `README.md`: this page
- `LICENSE`: Apache 2.0

### Client/

- `CMakeLists.txt`: Client build recipe
- `Main.cpp`: entry point, opens the window
- `BackgroundNotice.cpp/.h`: hides to tray with a balloon
- `ClientCrypto.cpp/.h`: PBKDF2 and AES-256-GCM locks
- `ClientJoin.cpp/.h`: join request and password challenge
- `ClientLine.cpp/.h`: WebSocket line for On/Off orders
- `ClientPing.cpp/.h`: one HTTPS knock to the Server
- `ClientPingLoop.cpp/.h`: pings every 10 seconds
- `ClientReport.cpp/.h`: sends the encrypted hotspot report
- `ClientVersion.cpp/.h`: TODO
- `DeviceIdentity.cpp/.h`: device id, name, password and updater files
- `HotspotApply.cpp/.h`: changes hotspot name and password
- `HotspotCheck.cpp/.h`: checks the hotspot is allowed
- `HotspotConfig.cpp/.h`: reads hotspot name and password
- `HotspotState.cpp/.h`: reads On/Off state
- `HotspotToggle.cpp/.h`: turns hotspot On/Off
- `StartupCheck.cpp/.h`: starts BiFrost on boot
- `UpdateWake.cpp/.h`: TODO
- `UpdaterHealth.cpp/.h`: checks that au.exe is healthy
- `ZbfLink.cpp/.h`: launches and watches Zbf.exe

### Client/UI/

- `HotspotWindow.cpp/.h`: main window
- `PasswordWindow.cpp/.h`: join password popup

### Client/CrashHelper/

- `CMakeLists.txt`: Zbf build recipe
- `Zbf.cpp`: relaunches the Client if it dies

### Client/Auto-Update Service/

- `CMakeLists.txt`: au.exe build recipe
- `au.cpp`: downloads and swaps in new versions
- `UpdateMap.cpp/.h`: reads the UPDATE.map file

### Server/

- `CMakeLists.txt`: Server build recipe
- `Main.cpp`: entry point, opens the Server window
- `ServerApp.manifest`: asks for admin rights
- `ChildProcess.cpp/.h`: runs hidden helper programs
- `ServerRunner.cpp/.h`: starts and stops Node and Funnel
- `ServerAddress.cpp/.h`: finds local and public address
- `Server.js`: web server and routes
- `PingWorker.js`: answers pings in its own thread
- `AdminLock.js`: locks admin web messages
- `ServerCrypto.js`: PBKDF2 and AES-256-GCM locks
- `DataFolder.js`: reads and writes JSON data files
- `JoinLogic.js`: accept, decline, release and move PCs
- `SpotStore.js`: saves which PC is on which spot
- `CredentialStore.js`: saves accepted PCs and passwords
- `ReportLogic.js`: unlocks and checks reports
- `ReportStore.js`: latest report per PC
- `LineSocket.js`: WebSocket door at /line
- `LineLogic.js`: sends orders and waits for answers
- `RoomLayout.js`: room spot positions
- `UpdateLogic.js`: auto-update routes
- `VersionStore.js`: wanted version per PC

### Server/UI/AppUI/

- `ServerWindow.cpp/.h`: Server app window
- `AdminPasswordBox.cpp/.h`: admin password box

### Server/UI/WebUI/

- `LoginPage.js`: builds the login page
- `LoginPageHtml.html`: login page skeleton
- `LoginStyle.css`: login page look
- `LoginScript.js`: browser side of the login lock
- `WebPage.js`: main map page
- `WebPageHtml.html`: main page skeleton
- `WebPageStyle.css`: shared page look
- `RequestsView.js`: room maps, requests and popups
- `RequestsHtml.html`: requests panel
- `RequestsStyle.css`: maps and popups look
- `StripComments.js`: removes comments before sending the page

### Server/Auto-Update Service/

- `CMakeLists.txt`: aus.exe build recipe
- `aus.cpp`: checks and serves new version files
- `UpdateMap.cpp/.h`: reads the UPDATE.map file

## 🚧 Status

- Built, not tested yet: updater status in the spot popup, Show/Hide password button
- Not tested yet: accepting a PC onto a Room 2 spot
- Changed, not built yet: update check every 1 hour
- Rooms 3 to 5 are locked for now
- Idea: still start the local server when Tailscale is unavailable

## 📜 License

Apache 2.0, see `LICENSE`.
