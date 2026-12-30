# CMakeLists.txt
# Builds aus.exe, the Server-side auto-update helper. Reuses ClientCrypto.cpp from the Client folder
# (same PBKDF2 + AES-256-GCM lock/unlock code, Windows BCrypt only).
add_executable(BiFrostAusHelper
    aus.cpp
    UpdateMap.cpp
    ../../Client/ClientCrypto.cpp
)
target_link_libraries(BiFrostAusHelper PRIVATE winhttp bcrypt ws2_32)
set_target_properties(BiFrostAusHelper PROPERTIES OUTPUT_NAME "aus")