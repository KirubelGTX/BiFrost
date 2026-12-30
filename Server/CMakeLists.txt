# CMakeLists.txt (Server)
# Builds BiFrostServer, the Server Windows app, from Main.cpp, the helper files and the UI\AppUI folder.
# ServerApp.manifest is glued on so Windows asks for admin once at start (Tailscale Funnel needs it).
# SERVER_FOLDER tells the app where Server.js lives (this folder), so it works from any build folder.
add_executable(BiFrostServer WIN32 Main.cpp ChildProcess.cpp ServerRunner.cpp ServerAddress.cpp UI/AppUI/ServerWindow.cpp UI/AppUI/AdminPasswordBox.cpp ServerApp.manifest)
target_compile_definitions(BiFrostServer PRIVATE "SERVER_FOLDER=L\"${CMAKE_CURRENT_SOURCE_DIR}\"")
target_link_libraries(BiFrostServer user32)
target_link_options(BiFrostServer PRIVATE /MANIFESTUAC:NO)
add_subdirectory("Auto-Update Service")