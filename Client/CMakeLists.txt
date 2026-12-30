# CMakeLists.txt (Client)
# Builds BiFrostClient, the hotspot PC app, from Main.cpp, the Hotspot files and the UI folder.
add_executable(BiFrostClient WIN32 Main.cpp HotspotCheck.cpp HotspotState.cpp HotspotConfig.cpp HotspotToggle.cpp HotspotApply.cpp ClientPing.cpp ClientPingLoop.cpp ClientReport.cpp UpdaterHealth.cpp ClientVersion.cpp UpdateWake.cpp ClientLine.cpp ClientCrypto.cpp DeviceIdentity.cpp ClientJoin.cpp BackgroundNotice.cpp StartupCheck.cpp UI/PasswordWindow.cpp UI/HotspotWindow.cpp ZbfLink.cpp)
target_link_libraries(BiFrostClient windowsapp user32 winhttp bcrypt shell32 advapi32)
add_subdirectory(CrashHelper)
add_subdirectory("Auto-Update Service")