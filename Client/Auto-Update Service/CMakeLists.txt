# CMakeLists.txt
# Builds au.exe, the Client's auto-update checker. Reuses DeviceIdentity.cpp and ClientCrypto.cpp
# from the Client folder (same device id, password and lock/unlock code as the main Client).
add_executable(BiFrostAutoUpdate
    au.cpp
    UpdateMap.cpp
    ../DeviceIdentity.cpp
    ../ClientCrypto.cpp
)
target_link_libraries(BiFrostAutoUpdate PRIVATE winhttp bcrypt shell32)
set_target_properties(BiFrostAutoUpdate PROPERTIES OUTPUT_NAME "au")