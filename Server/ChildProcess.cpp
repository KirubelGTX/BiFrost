// ChildProcess.cpp
// Kitchen for ChildProcess.h: starts and stops the helper programs (node, tailscale).
// Every helper is put in one Windows job set to "kill all when the job closes".
// So closing the Server app, or crashing it, kills every helper. Nothing is left behind.
// Helpers start with no console window and are never hidden from the app.
#include "ChildProcess.h"

static HANDLE KillTogetherJob = nullptr;

// DescribeError: turns the last Windows error number into a short text. Calls GetLastError.
static std::wstring DescribeError(const wchar_t* Step) {
    return std::wstring(Step) + L" failed, Windows error " + std::to_wstring(GetLastError());
}

// CreateChildJob: makes the kill-together job, call once at app start. Calls CreateJobObjectW, SetInformationJobObject.
bool CreateChildJob(std::wstring& Error) {
    KillTogetherJob = CreateJobObjectW(nullptr, nullptr);
    if (!KillTogetherJob) { Error = DescribeError(L"CreateJobObject"); return false; }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION Limits = {};
    Limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(KillTogetherJob, JobObjectExtendedLimitInformation, &Limits, sizeof(Limits))) {
        Error = DescribeError(L"SetInformationJobObject");
        CloseHandle(KillTogetherJob);
        KillTogetherJob = nullptr;
        return false;
    }
    return true;
}

// StartHiddenChild: runs a command with no window and adds it to the job. Calls CreateProcessW, AssignProcessToJobObject, ResumeThread.
HANDLE StartHiddenChild(const std::wstring& CommandLine, const std::wstring& WorkFolder, std::wstring& Error) {
    if (!KillTogetherJob) { Error = L"The job does not exist yet, call CreateChildJob first"; return nullptr; }
    std::wstring Command = CommandLine;
    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    PROCESS_INFORMATION Info = {};
    const wchar_t* Folder = WorkFolder.empty() ? nullptr : WorkFolder.c_str();
    if (!CreateProcessW(nullptr, &Command[0], nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, Folder, &Startup, &Info)) {
        Error = DescribeError(L"CreateProcess");
        return nullptr;
    }
    if (!AssignProcessToJobObject(KillTogetherJob, Info.hProcess)) {
        Error = DescribeError(L"AssignProcessToJobObject");
        TerminateProcess(Info.hProcess, 1);
        CloseHandle(Info.hThread);
        CloseHandle(Info.hProcess);
        return nullptr;
    }
    ResumeThread(Info.hThread);
    CloseHandle(Info.hThread);
    return Info.hProcess;
}

// RunAndWait: runs one command with no window, waits max 30 s, true only on exit code 0. Calls CreateProcessW, WaitForSingleObject, GetExitCodeProcess, TerminateProcess.
bool RunAndWait(const std::wstring& CommandLine, const std::wstring& WorkFolder, std::wstring& Error) {
    std::wstring Command = CommandLine;
    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    PROCESS_INFORMATION Info = {};
    const wchar_t* Folder = WorkFolder.empty() ? nullptr : WorkFolder.c_str();
    if (!CreateProcessW(nullptr, &Command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, Folder, &Startup, &Info)) {
        Error = DescribeError(L"CreateProcess");
        return false;
    }
    CloseHandle(Info.hThread);
    bool Ok = false;
    if (WaitForSingleObject(Info.hProcess, 30000) == WAIT_TIMEOUT) {
        TerminateProcess(Info.hProcess, 1);
        Error = L"Command took longer than 30 seconds: " + CommandLine;
    } else {
        DWORD Code = 1;
        GetExitCodeProcess(Info.hProcess, &Code);
        if (Code == 0) Ok = true;
        else Error = L"Command failed with exit code " + std::to_wstring(Code) + L": " + CommandLine;
    }
    CloseHandle(Info.hProcess);
    return Ok;
}

// IsChildAlive: true while the helper is still running. Calls WaitForSingleObject.
bool IsChildAlive(HANDLE Child) {
    if (!Child) return false;
    return WaitForSingleObject(Child, 0) == WAIT_TIMEOUT;
}

// StopChild: kills one helper and releases its handle. Calls TerminateProcess, CloseHandle.
void StopChild(HANDLE Child) {
    if (!Child) return;
    TerminateProcess(Child, 0);
    CloseHandle(Child);
}

// CloseChildJob: closes the job, which kills every helper still alive. Calls CloseHandle.
void CloseChildJob() {
    if (KillTogetherJob) CloseHandle(KillTogetherJob);
    KillTogetherJob = nullptr;
}