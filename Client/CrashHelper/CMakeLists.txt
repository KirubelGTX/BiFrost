# CMakeLists.txt (CrashHelper)
# Builds Zbf (Zeus BiFrost), the watchdog that relaunches BiFrostClient if it dies.
# Output is forced next to BiFrostClient.exe.
add_executable(Zbf WIN32 Zbf.cpp)
target_link_libraries(Zbf shell32)
set_target_properties(Zbf PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:BiFrostClient>")