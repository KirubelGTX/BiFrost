# CMakeLists.txt
# Root build recipe for project BiFrost.
# Sets the shared rules (C++20, runtime baked in so it runs on plain Windows 11)
# and adds each app folder. Server gets added when it exists.
cmake_minimum_required(VERSION 3.20)
project(BiFrost CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
add_subdirectory(Client)
add_subdirectory(Server)