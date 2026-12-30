@echo off
REM Build.bat
REM One-click build + run for project BiFrost.
REM Goes to its own folder, makes build files with Ninja,
REM compiles in Release with static runtime, lists the DLLs the Client exe needs,
REM then stops. Open the exes yourself from File Explorer.
REM Needs cl.exe already loaded (the PowerShell profile does that).
cd /d "%~dp0"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build || exit /b 1
dumpbin /dependents build\Client\BiFrostClient.exe
echo Build done. Open the exes from File Explorer.