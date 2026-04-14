#ifndef POPUPBYPASSV1_H
#define POPUPBYPASSV1_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif


#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#pragma comment(lib, "ws2_32.lib")
#include <string>
#include <sstream>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <stdio.h>
#include <fstream>
#include <shellapi.h>
#include <sddl.h>
#include <map>
#include <atomic>
#include <vector>
#include <psapi.h>
#include <iphlpapi.h>
#include <algorithm>
#include <tlhelp32.h>
#include "main.hpp"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "iphlpapi.lib")

inline void KillProcessByName(const std::wstring& filename) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe; pe.dwSize = sizeof(pe);
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, filename.c_str()) == 0) {
                HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hProc) {
                    TerminateProcess(hProc, 9);
                    CloseHandle(hProc);
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
}

inline void RunSilent(const std::wstring& cmd) {
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    
    std::wstring cmdMutable = cmd;
    if (CreateProcessW(NULL, &cmdMutable[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

inline DWORD GetProcessPID(const std::wstring& processName) {
    DWORD pid = 0;
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe32;
        pe32.dwSize = sizeof(pe32);
        if (Process32FirstW(hSnapshot, &pe32)) {
            do {
                if (processName == pe32.szExeFile) {
                    pid = pe32.th32ProcessID;
                    break;
                }
            } while (Process32NextW(hSnapshot, &pe32));
        }
        CloseHandle(hSnapshot);
    }
    return pid;
}

static HANDLE g_FreezeHandle = nullptr;
inline void FreezeProcess(HANDLE h) {
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (hNtdll) {
        typedef LONG(WINAPI* PNtSuspendProcess)(HANDLE);
        auto pNtSuspendProcess = (PNtSuspendProcess)GetProcAddress(hNtdll, "NtSuspendProcess");
        if (pNtSuspendProcess) {
            pNtSuspendProcess(h);
            g_FreezeHandle = h;
        }
    }
}

inline void UnfreezeProcess() {
    if (g_FreezeHandle) {
        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (hNtdll) {
            typedef LONG(WINAPI* PNtResumeProcess)(HANDLE);
            auto pNtResumeProcess = (PNtResumeProcess)GetProcAddress(hNtdll, "NtResumeProcess");
            if (pNtResumeProcess) {
                pNtResumeProcess(g_FreezeHandle);
            }
        }
        CloseHandle(g_FreezeHandle);
        g_FreezeHandle = nullptr;
    }
}



#ifndef NTSTATUS
typedef LONG NTSTATUS;
#endif


typedef NTSTATUS (WINAPI *PNtSuspendProcess)(HANDLE ProcessHandle);
typedef NTSTATUS (WINAPI *PNtResumeProcess)(HANDLE ProcessHandle);

static HANDLE g_JobObjectHandle = nullptr;

inline bool RestrictProcessResources(HANDLE hProcess) {
    // Force RAM to disk aggressively
    EmptyWorkingSet(hProcess);

    // initialize job object once if not exists
    if (!g_JobObjectHandle) {
        g_JobObjectHandle = CreateJobObject(NULL, NULL);
        if (!g_JobObjectHandle) return false;

        JOBOBJECT_EXTENDED_LIMIT_INFORMATION extendedInfo = {};
        extendedInfo.BasicLimitInformation.LimitFlags = 
            JOB_OBJECT_LIMIT_PROCESS_MEMORY | 
            JOB_OBJECT_LIMIT_JOB_MEMORY | 
            JOB_OBJECT_LIMIT_AFFINITY;
        extendedInfo.ProcessMemoryLimit = 20 * 1024 * 1024; // Lowered to 20 MB Cap
        extendedInfo.JobMemoryLimit = 20 * 1024 * 1024;
        extendedInfo.BasicLimitInformation.Affinity = 0x1; // Single Core

        if (!SetInformationJobObject(g_JobObjectHandle, JobObjectExtendedLimitInformation, &extendedInfo, sizeof(extendedInfo))) {
            CloseHandle(g_JobObjectHandle);
            g_JobObjectHandle = nullptr;
            return false;
        }

        JOBOBJECT_CPU_RATE_CONTROL_INFORMATION cpuRate = {};
        cpuRate.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
        cpuRate.CpuRate = 10; // 0.1% CPU Cap (10000 = 100%)

        SetInformationJobObject(g_JobObjectHandle, JobObjectCpuRateControlInformation, &cpuRate, sizeof(cpuRate));
    }

    // Assign process to the existing job object
    if (!AssignProcessToJobObject(g_JobObjectHandle, hProcess)) {
        // If it fails because process is already in the job, that's fine.
        // We still forced EmptyWorkingSet above
    }

    return true;
}

inline bool EnableDebugPrivilege() {
    HANDLE hToken;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        return false;
    }

    LUID luid;
    if (!LookupPrivilegeValueA(nullptr, "SeDebugPrivilege", &luid)) {
        CloseHandle(hToken);
        return false;
    }

    TOKEN_PRIVILEGES tp;
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    bool result = AdjustTokenPrivileges(hToken, FALSE, &tp, 0, nullptr, nullptr) != FALSE;
    CloseHandle(hToken);

    return result;
}


inline HANDLE g_popupv1VgcProcessHandle = nullptr;
inline std::atomic<bool> g_popupv1VgcSuspended(false);
inline std::atomic<bool> g_popupv1DnsSuspended(false);


inline bool SuspendVGCProcessPopupV1(DWORD vgcPid) {
    try {

        if (g_popupv1VgcSuspended.load()) {
            return true;
        }


        EnableDebugPrivilege();

        if (vgcPid == 0) {
            vgcPid = GetProcessPID(L"vgc.exe");
            if (vgcPid == 0) {
                return false;
            }
        }


        HANDLE hProcess = OpenProcess(PROCESS_SUSPEND_RESUME | PROCESS_QUERY_INFORMATION, FALSE, vgcPid);
        if (!hProcess) {
            return false;
        }


        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (!hNtdll) {
            CloseHandle(hProcess);
            return false;
        }

        PNtSuspendProcess pNtSuspendProcess = (PNtSuspendProcess)GetProcAddress(hNtdll, "NtSuspendProcess");
        if (!pNtSuspendProcess) {
            CloseHandle(hProcess);
            return false;
        }


        NTSTATUS status = pNtSuspendProcess(hProcess);

        if (status == 0) {

            if (g_popupv1VgcProcessHandle && g_popupv1VgcProcessHandle != hProcess) {
                CloseHandle(g_popupv1VgcProcessHandle);
            }
            g_popupv1VgcProcessHandle = hProcess;
            g_popupv1VgcSuspended.store(true);


            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return true;
        } else {
            CloseHandle(hProcess);
            return false;
        }
    } catch (...) {
        return false;
    }
}


inline bool UnsuspendVGCProcessPopupV1() {
    try {

        if (!g_popupv1VgcSuspended.load() || !g_popupv1VgcProcessHandle) {
            return true;
        }


        EnableDebugPrivilege();


        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (!hNtdll) {
            return false;
        }

        PNtResumeProcess pNtResumeProcess = (PNtResumeProcess)GetProcAddress(hNtdll, "NtResumeProcess");
        if (!pNtResumeProcess) {
            return false;
        }


        NTSTATUS status = pNtResumeProcess(g_popupv1VgcProcessHandle);


        CloseHandle(g_popupv1VgcProcessHandle);
        g_popupv1VgcProcessHandle = nullptr;
        g_popupv1VgcSuspended.store(false);


        std::this_thread::sleep_for(std::chrono::milliseconds(10));


        return (status == 0);
    } catch (...) {
        return false;
    }
}



inline UINT16 Ntohs(UINT16 value) {
    return ((value & 0xFF00) >> 8) | ((value & 0x00FF) << 8);
}


inline DWORD GetPopupV1DnscacheServicePID() {
    try {
        SC_HANDLE scManager = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS);
        if (!scManager) {
            return 0;
        }

        SC_HANDLE service = OpenServiceW(scManager, L"Dnscache", SERVICE_QUERY_STATUS);
        if (!service) {
            CloseServiceHandle(scManager);
            return 0;
        }

        SERVICE_STATUS_PROCESS ssp;
        DWORD bytesNeeded;
        DWORD pid = 0;

        if (QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, (LPBYTE)&ssp, sizeof(SERVICE_STATUS_PROCESS), &bytesNeeded)) {
            if (ssp.dwCurrentState == SERVICE_RUNNING) {
                pid = ssp.dwProcessId;
            }
        }

        CloseServiceHandle(service);
        CloseServiceHandle(scManager);

        return pid;
    } catch (...) {
        return 0;
    }
}


inline bool SuspendPopupV1DnscacheService() {
    try {

        EnableDebugPrivilege();


        DWORD pid = GetPopupV1DnscacheServicePID();
        if (pid == 0) {
            return false;
        }


        HANDLE hProcess = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, pid);
        if (!hProcess) {
            return false;
        }


        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (!hNtdll) {
            CloseHandle(hProcess);
            return false;
        }

        PNtSuspendProcess pNtSuspendProcess = (PNtSuspendProcess)GetProcAddress(hNtdll, "NtSuspendProcess");
        if (!pNtSuspendProcess) {
            CloseHandle(hProcess);
            return false;
        }


        NTSTATUS status = pNtSuspendProcess(hProcess);
        CloseHandle(hProcess);

        if (status == 0) g_popupv1DnsSuspended.store(true);
        return (status == 0);
    } catch (...) {
        return false;
    }
}


inline bool UnsuspendPopupV1DnscacheService() {
    try {

        EnableDebugPrivilege();


        DWORD pid = GetPopupV1DnscacheServicePID();
        if (pid == 0) {
            return false;
        }


        HANDLE hProcess = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, pid);
        if (!hProcess) {
            return false;
        }


        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (!hNtdll) {
            CloseHandle(hProcess);
            return false;
        }

        PNtResumeProcess pNtResumeProcess = (PNtResumeProcess)GetProcAddress(hNtdll, "NtResumeProcess");
        if (!pNtResumeProcess) {
            CloseHandle(hProcess);
            return false;
        }



        NTSTATUS status = 0;
        // FIX: Call NtResumeProcess multiple times (Force Resume)
        // Because Phase 1 calls Suspend multiple times, we need to decrement the suspend count all the way to 0.
        for(int i=0; i<20; i++) {
            status = pNtResumeProcess(hProcess);
        }
        if (status == 0) g_popupv1DnsSuspended.store(false);
        
        CloseHandle(hProcess);


        return (status == 0);
    } catch (...) {
        return false;
    }
}


inline bool RemoveVGCFirewallRules() {
    try {
        RunSilent(L"netsh advfirewall firewall delete rule name=\"VGC_Block_Out_PopupV2\" > nul 2>&1");
        RunSilent(L"netsh advfirewall firewall delete rule name=\"VGC_Block_In_PopupV2\" > nul 2>&1");
        RunSilent(L"netsh advfirewall firewall delete rule name=all program=\"C:\\Program Files\\Riot Vanguard\\vgc.exe\" > nul 2>&1");
        RunSilent(L"netsh advfirewall firewall delete rule name=all program=\"C:\\Riot Games\\Riot Client\\RiotClientServices.exe\" > nul 2>&1");
        RunSilent(L"netsh advfirewall firewall delete rule name=all program=\"C:\\Riot Games\\VALORANT\\live\\VALORANT.exe\" > nul 2>&1");
        Sleep(100);
        return true;
    } catch (...) {
        return false;
    }
}



extern std::atomic<bool> g_popupBypassV1ShouldStop;
extern std::atomic<int> g_BypassStep; // 0: Idle, 1: P1 Run, 2: P1 Done, 3: P2 Run, 4: P2 Done
extern std::atomic<int> g_FLXValue;




inline bool IsPopupBypassAdmin() {
    BOOL isAdmin = FALSE;
    PSID administratorsGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;

    if (AllocateAndInitializeSid(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
        DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &administratorsGroup)) {
        CheckTokenMembership(nullptr, administratorsGroup, &isAdmin);
        FreeSid(administratorsGroup);
    }

    return isAdmin == TRUE;
}


inline HANDLE GetVGCProcessHandleWithAdmin(DWORD pid) {

    EnableDebugPrivilege();


    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (hProcess) {
        return hProcess;
    }




    hProcess = OpenProcess(
        PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
        PROCESS_CREATE_THREAD | PROCESS_SET_INFORMATION | PROCESS_DUP_HANDLE | PROCESS_TERMINATE |
        PROCESS_SUSPEND_RESUME | PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE, pid);

    if (hProcess) {
        return hProcess;
    }


    hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    return hProcess;
}


inline HANDLE GetVGCProcessHandleWithElevation(DWORD pid) {
    if (!IsPopupBypassAdmin()) return nullptr;
    
    EnableDebugPrivilege();
    Sleep(100);


    HANDLE hProcess = GetVGCProcessHandleWithAdmin(pid);
    if (hProcess) {
        return hProcess;
    }


    EnableDebugPrivilege();
    Sleep(200);

    hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hProcess) {

        DWORD error = GetLastError();


    }

    return hProcess;
}


inline int GetVGCThreadCount(DWORD pid) {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }

    THREADENTRY32 te32;
    te32.dwSize = sizeof(THREADENTRY32);

    int threadCount = 0;
    if (Thread32First(hSnapshot, &te32)) {
        do {
            if (te32.th32OwnerProcessID == pid) {
                threadCount++;
            }
        } while (Thread32Next(hSnapshot, &te32));
    }

    CloseHandle(hSnapshot);
    return threadCount;
}


inline bool WaitForVGCProcess() {
    int maxWaitTime = 300;
    int waited = 0;

    while (waited < maxWaitTime && !g_popupBypassV1ShouldStop.load()) {
        std::string vgcExeStr = "vgc.exe";
        std::wstring vgcExe(vgcExeStr.begin(), vgcExeStr.end());
        DWORD pid = GetProcessPID(vgcExe.c_str());
        if (pid != 0) {
            return true;
        }
        Sleep(1000);
        waited++;
    }

    return false;
}


inline bool WaitForVGCFullyLoaded(DWORD vgcPid) {
    int maxWaitTime = 120;
    int waited = 0;

    while (waited < maxWaitTime && !g_popupBypassV1ShouldStop.load()) {
        int threadCount = GetVGCThreadCount(vgcPid);
        if (threadCount > 10) {
            return true;
        }
        Sleep(1000);
        waited++;
    }

    return false;
}


inline std::vector<DWORD> GetProcessIdsFromPort443() {
    std::vector<DWORD> processIds;
    PMIB_TCPTABLE_OWNER_PID pTcpTable = nullptr;
    DWORD dwSize = 0;
    DWORD dwRetVal = 0;


    dwRetVal = GetExtendedTcpTable(nullptr, &dwSize, TRUE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    if (dwRetVal == ERROR_INSUFFICIENT_BUFFER) {
        pTcpTable = (MIB_TCPTABLE_OWNER_PID*)malloc(dwSize);
        if (pTcpTable == nullptr) {
            return processIds;
        }
    } else {
        return processIds;
    }


    dwRetVal = GetExtendedTcpTable(pTcpTable, &dwSize, TRUE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    if (dwRetVal != NO_ERROR) {
        free(pTcpTable);
        return processIds;
    }


    for (DWORD i = 0; i < pTcpTable->dwNumEntries; i++) {
        MIB_TCPROW_OWNER_PID* row = &pTcpTable->table[i];



        USHORT remotePort = Ntohs((USHORT)row->dwRemotePort);


        if (remotePort == 443 && row->dwState == 5) {
            DWORD pid = row->dwOwningPid;

            if (std::find(processIds.begin(), processIds.end(), pid) == processIds.end()) {
                processIds.push_back(pid);
            }
        }
    }

    free(pTcpTable);
    return processIds;
}


inline std::wstring GetExeNameFromProcessId(DWORD processId) {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processId);
    if (!hProcess) {
        return L"";
    }

    wchar_t processPath[MAX_PATH] = {0};
    if (GetProcessImageFileNameW(hProcess, processPath, MAX_PATH)) {
        CloseHandle(hProcess);
        std::wstring pathStr = processPath;
        size_t lastSlash = pathStr.find_last_of(L"\\");
        if (lastSlash != std::wstring::npos) {
            std::wstring exeName = pathStr.substr(lastSlash + 1);
            std::transform(exeName.begin(), exeName.end(), exeName.begin(), ::towlower);
            return exeName;
        }
    }

    CloseHandle(hProcess);
    return L"";
}






inline void SetProcessPriority(DWORD pid, DWORD priorityClass) {
    HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (hProcess) {
        SetPriorityClass(hProcess, priorityClass);
        CloseHandle(hProcess);
    }
}


inline void AddFirewallRule(const std::wstring& name, const std::wstring& programPath, bool outbound) {
    std::wstringstream ss;
    ss << L"netsh advfirewall firewall add rule name=\"" << name
       << L"\" dir=" << (outbound ? L"out" : L"in")
       << L" action=block program=\"" << programPath
       << L"\" enable=yes profile=any > nul 2>&1";
    RunSilent(ss.str());
}


inline void RemoveFirewallRule(const std::wstring& name) {
    std::wstringstream ss;
    ss << L"netsh advfirewall firewall delete rule name=\"" << name << L"\" > nul 2>&1";
    RunSilent(ss.str());
}




inline void CleanupFirewallRulesV1() {
    RemoveFirewallRule(L"Block vgc.exe Outbound");
    RemoveFirewallRule(L"Block vgc.exe Inbound");
    RemoveFirewallRule(L"Block vgm.exe Outbound");
    RemoveFirewallRule(L"Riot Voice UDP");
    RemoveFirewallRule(L"Riot Voice TCP");
    RemoveFirewallRule(L"Riot Voice Out UDP");
    RemoveFirewallRule(L"Riot Voice Out TCP");
}


inline void SuspendVgcThreads(DWORD pid, std::vector<DWORD>& suspendedThreads) {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot != INVALID_HANDLE_VALUE) {
        THREADENTRY32 te;
        te.dwSize = sizeof(THREADENTRY32);

        if (Thread32First(hSnapshot, &te)) {
            do {
                if (te.th32OwnerProcessID == pid) {
                    bool alreadySuspended = false;
                    for (DWORD tid : suspendedThreads) {
                        if (tid == te.th32ThreadID) {
                            alreadySuspended = true;
                            break;
                        }
                    }
                    if (!alreadySuspended) {
                        HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                        if (hThread) {
                            SuspendThread(hThread);
                            suspendedThreads.push_back(te.th32ThreadID);
                            CloseHandle(hThread);
                        }
                    }
                }
            } while (Thread32Next(hSnapshot, &te));
        }
        CloseHandle(hSnapshot);
    }
}


inline void ResumeVgcThreads(std::vector<DWORD>& suspendedThreads) {
    for (DWORD threadID : suspendedThreads) {
        HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, threadID);
        if (hThread) {
            ResumeThread(hThread);
            CloseHandle(hThread);
        }
    }
    suspendedThreads.clear();
}



#include "Logger.hpp" // Added for logging

inline bool SetSystemTimeBack() {
    try {
        // Saati 1 saat geri al - Valorant'ta negatif kuyruk süresi için
        RunSilent(L"powershell -WindowStyle Hidden -Command \"Set-Date (Get-Date).AddHours(-1)\"");
        return true;
    } catch (...) {
        return false;
    }
}

inline bool RestoreSystemTime() {
    try {
        RunSilent(L"net start w32time");
        RunSilent(L"reg add \"HKLM\\SYSTEM\\CurrentControlSet\\Services\\W32Time\\Parameters\" /v Type /t REG_SZ /d NTP /f");
        RunSilent(L"w32tm /resync");
        return true;
    } catch (...) {
        return false;
    }
}

// ... existing code ...



// Helper to check for ESTABLISHED TCP connections for a specific PID
inline bool HasEstablishedConnection(DWORD pid) {
    PMIB_TCPTABLE_OWNER_PID pTcpTable = NULL;
    DWORD dwSize = 0;
    
    // First call to get size
    GetExtendedTcpTable(NULL, &dwSize, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    
    pTcpTable = (PMIB_TCPTABLE_OWNER_PID)malloc(dwSize);
    if (pTcpTable == NULL) return false;

    if (GetExtendedTcpTable(pTcpTable, &dwSize, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) == NO_ERROR) {
        for (DWORD i = 0; i < pTcpTable->dwNumEntries; i++) {
            if (pTcpTable->table[i].dwOwningPid == pid) {
                if (pTcpTable->table[i].dwState == MIB_TCP_STATE_ESTAB) {
                    free(pTcpTable);
                    return true;
                }
            }
        }
    }
    
    free(pTcpTable);
    return false;
}

// Phase 1: Game Wait -> Monitor Connection -> Throttling Trigger
// "Bant Daraltma" Logic
inline void RunBypassPhase1() {
    if (g_BypassStep.load() == 1) return; // Already running
    
    g_BypassStep = 1; // Running Phase 1 (Orange)
    std::thread([]() {
        Logger::Add("Waiting for Game...", IM_COL32(255, 165, 0, 255));
        
        // 1. Wait for Game (VALORANT-Win64-Shipping.exe)
        bool gameFound = false;
        while (!g_popupBypassV1ShouldStop.load()) {
            DWORD gamePid = GetProcessPID(L"VALORANT-Win64-Shipping.exe");
            if (gamePid != 0) {
                 gameFound = true;
                 break;
            }
            Sleep(500);
        }
        if (!gameFound) { g_BypassStep = 0; return; }

        Logger::Add("Game Found. Wait...", IM_COL32(255, 255, 0, 255));
        
        // 2. Wait 8 Seconds
        for(int i=0; i<80; i++) {
            if(g_popupBypassV1ShouldStop.load()) { g_BypassStep = 0; return; }
            Sleep(100);
        }

        // 3. Find VGC
        Logger::Add("Searching for VGC...", IM_COL32(255, 255, 0, 255));
        DWORD vgcPid = 0;
        for(int i=0; i<20; i++) { // Try for ~20 seconds
            if(g_popupBypassV1ShouldStop.load()) { g_BypassStep = 0; return; }
            vgcPid = GetProcessPID(L"vgc.exe");
            if (vgcPid != 0) break;
            Sleep(1000);
        }

        if (vgcPid == 0) {
            Logger::Add("VGC Not Found!", IM_COL32(255, 0, 0, 255));
            g_BypassStep = 0;
            return;
        }
        
        Logger::Add("Monitoring VGC Connections...", IM_COL32(0, 255, 255, 255));

        // 4. Monitor Connections
        bool triggered = false;
        while (!g_popupBypassV1ShouldStop.load()) {
            if (HasEstablishedConnection(vgcPid)) {
                triggered = true;
                break;
            }
            Sleep(50); // Fast poll
        }

        if (!triggered) { g_BypassStep = 0; return; }

        // --- TRIGGER SEQUENCE ---
        Logger::Add("Connection Triggering...", IM_COL32(0, 255, 0, 255));
        Beep(800, 100);
        g_FLXValue = 1;

        Sleep(440); // time.sleep(0.44)
        
        SuspendPopupV1DnscacheService(); // suspend_dnscache()
        Logger::Add("Start Match FAST !", IM_COL32(255, 165, 0, 255));
        
        Sleep(50); // wait(50)
        
        // vgc() -> Freeze
        HANDLE vgcHandle = GetVGCProcessHandleWithElevation(vgcPid);
        if (vgcHandle) {
             FreezeProcess(vgcHandle);
             // Keep handle for unfreeze shortly
        }

        // terminate_dnscache_simple() x2 -> Ensure suspended/stopped
        SuspendPopupV1DnscacheService(); 
        SuspendPopupV1DnscacheService();

        Sleep(30); // wait(30)

        // suspend_dnscache() -> explicit suspend again
        SuspendPopupV1DnscacheService();

        // uvgc() -> Unfreeze
        if (vgcHandle) {
            UnfreezeProcess(); // Uses g_FreezeHandle which FreezeProcess sets, but we also passed handle.
            // Just to be sure we use the global unfreeze logic which handles NTResume
            CloseHandle(vgcHandle);
        } else {
            UnfreezeProcess(); // Fallback
        }
        


        // monitor_stop_event.set() -> Phase 1 End
        g_BypassStep = 2; // Blink Orange (Phase 1 Complete)
        Beep(1000, 200);
        g_FLXValue = 3;
    }).detach();
}

// Phase 2: Freeze, Time, Firewall, Resources
inline void RunBypassPhase2() {
    if (g_BypassStep.load() == 3) return; // Already running
    
    g_BypassStep = 3; // Running Phase 2 (Green)
    std::thread([]() {
        Logger::Add("Bypass initiated. Wait...", IM_COL32(0, 255, 0, 255));
        
        DWORD vgcPid = GetProcessPID(L"vgc.exe");
        if (vgcPid == 0) {
            Logger::Add("VGC Lost!", IM_COL32(255, 0, 0, 255));
            g_BypassStep = 2; // Return to prev state
            return;
        }

        // 1. Freeze
        SetProcessPriority(vgcPid, IDLE_PRIORITY_CLASS);
        std::vector<DWORD> suspendedThreads;
        SuspendVgcThreads(vgcPid, suspendedThreads); 
        
        HANDLE vgcHandle = GetVGCProcessHandleWithElevation(vgcPid);
        if (vgcHandle) {
            FreezeProcess(vgcHandle);
             CloseHandle(vgcHandle); 
        }

        // 2. Time
        SetSystemTimeBack();

        // 3. Firewall
        AddFirewallRule(L"Block vgc.exe Outbound", L"C:\\Program Files\\Riot Vanguard\\vgc.exe", true);
        AddFirewallRule(L"Block vgm.exe Outbound", L"C:\\Program Files\\Riot Vanguard\\vgm.exe", true);
        AddFirewallRule(L"Block vgc.exe Inbound", L"C:\\Program Files\\Riot Vanguard\\vgc.exe", false);

        // 4. Resources
        HANDLE newVgcHandle = GetVGCProcessHandleWithElevation(vgcPid);
        if (newVgcHandle) {
            RestrictProcessResources(newVgcHandle);
            CloseHandle(newVgcHandle);
        }

        // Phase 2 Complete
        Sleep(1000);
        g_BypassStep = 4; // Active state
        Logger::Add("Bypass Active! (Click to Exit)", IM_COL32(0, 255, 0, 255));
        
        for(int i=0; i<3; i++) { Beep(1000 + (i * 200), 150); Sleep(100); }

        // FLX Value Increaser (Runs while Phase 2 is active)
        while (g_BypassStep.load() == 4 && !g_popupBypassV1ShouldStop.load()) {
            for (int i = 0; i < 60; i++) { // Wait 60 seconds
                if (g_BypassStep.load() != 4 || g_popupBypassV1ShouldStop.load()) return;
                Sleep(1000);
            }
            g_FLXValue += (rand() % 5) + 1; // Increase by 1-5
        }
    }).detach();
}


inline bool StopVGCWFPBlocking() {
    try {
        // WFP (Windows Filtering Platform) filtrelerini ve Vanguard ağ blokajlarını temizle
        RunSilent(L"netsh advfirewall firewall delete rule name=all program=\"C:\\Program Files\\Riot Vanguard\\vgc.exe\"");
        RunSilent(L"netsh wfp filter delete all"); // Tüm WFP filtrelerini temizle (temel ağ blokajını kırar)
        RunSilent(L"netsh winsock reset");         // Ağ protokollerini sıfırla
        return true;
    } catch (...) {
        return false;
    }
}



inline void RunExitingNetworkFix() {
    std::string batchCode = R"(
@echo off
setlocal EnableDelayedExpansion

netsh interface ipv6 uninstall
netsh advfirewall firewall set rule group="File and Printer Sharing" new enable=no
netsh int tcp set global autotuninglevel=normal
netsh interface set interface "Microsoft Network Adapter Multiplexor Protocol" admin=disabled
sc config lltdsvc start=disabled
netsh advfirewall firewall set rule group="Network Discovery" new enable=no

reg add "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\Tcpip6\Parameters" /v DisabledComponents /t REG_DWORD /d 0xFFFFFFFF /f
netsh advfirewall firewall set rule group="Network Discovery" new enable=no
sc config lltdsvc start=disabled

reg add "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\Tcpip6\Parameters" /v DisabledComponents /t REG_DWORD /d 0xFFFFFFFF /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v EEE /t REG_DWORD /d 0 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces" /v NetworkAddress /t REG_SZ /d "" /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v ArpOffload /t REG_DWORD /d 0 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v TcpAckFrequency /t REG_DWORD /d 1 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v TcpChecksumOffloadIPv4 /t REG_DWORD /d 0 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v LargeSendOffloadv2IPv6 /t REG_DWORD /d 0 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v TcpChecksumOffloadIPv6 /t REG_DWORD /d 0 /f
reg add "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" /v UdpChecksumOffloadIPv6 /t REG_DWORD /d 0 /f

set KEY_NAME=HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\Tcpip6\Parameters
set VALUE_NAME_DNS=Dhcpv6DNSServers
set VALUE_NAME_SEARCHLIST=Dhcpv6DomainSearchList
set VALUE_NAME_DUID=Dhcpv6DUID
set VALUE_NAME_DISABLED=DisabledComponents

set "RANDOM_DNS="
set "RANDOM_SEARCHLIST="
set "RANDOM_DUID="

for /l %%i in (1,1,14) do call :generateRandomByte RANDOM_DNS
for /l %%i in (1,1,14) do call :generateRandomByte RANDOM_SEARCHLIST
for /l %%i in (1,1,14) do call :generateRandomByte RANDOM_DUID

reg add "%KEY_NAME%" /v "%VALUE_NAME_DNS%" /t REG_BINARY /d !RANDOM_DNS! /f
reg add "%KEY_NAME%" /v "%VALUE_NAME_SEARCHLIST%" /t REG_BINARY /d !RANDOM_SEARCHLIST! /f
reg add "%KEY_NAME%" /v "%VALUE_NAME_DUID%" /t REG_BINARY /d !RANDOM_DUID! /f

ipconfig /flushdns
ipconfig /registerdns
ipconfig /release
ipconfig /renew
netsh winsock reset 

sc stop vgc >nul 2>&1
if exist "C:\Program Files\Riot Vanguard\Logs\*" del /q "C:\Program Files\Riot Vanguard\Logs\*" >nul 2>&1
if exist "C:\Windows\vgkbootstatus.dat" del /q "C:\Windows\vgkbootstatus.dat" >nul 2>&1
if exist "C:\Windows\392667600.dat" del /q "C:\Windows\392667600.dat" >nul 2>&1

exit /b

:generateRandomByte
set /a "byte=!random! %% 256"
set "hexValue=00!byte!"
set "hexValue=!hexValue:~-2!"
set "%1=!%1!!hexValue!"
exit /b
)";
    
    char path[MAX_PATH];
    GetTempPathA(MAX_PATH, path);
    std::string tempPath = std::string(path) + "netfix_cleanup.bat";
    
    std::ofstream outfile(tempPath);
    if (outfile.is_open()) {
        outfile << batchCode;
        outfile.close();
        
        SHELLEXECUTEINFOA sei = { sizeof(sei) };
        sei.lpVerb = "open";
        sei.lpFile = tempPath.c_str();
        sei.nShow = SW_HIDE;
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        if (ShellExecuteExA(&sei)) {
            WaitForSingleObject(sei.hProcess, INFINITE);
            CloseHandle(sei.hProcess);
        }
        std::remove(tempPath.c_str());
    }
}


extern bool g_CfgSafeValShipping;
extern bool g_CfgSafeVal;
extern bool g_CfgSafeHook;
extern bool g_CfgSafeRiot;

inline void SafeExit() {
    if (g_BypassStep.load() == 5) return; // Already running
    
    g_BypassStep = 5; // Exit running
    Logger::Add("safe exit running... wait", IM_COL32(255, 0, 0, 255));
    g_popupBypassV1ShouldStop = true;
    
    std::thread([]() {
        // 0. IMMEDIATE DNS RECOVERY
        // We must ensure Dnscache (svchost) is running before anything else, 
        // otherwise subsequent network commands or cleanups might hang.
        UnsuspendPopupV1DnscacheService();
        Logger::Add("Processing. Please wait.", IM_COL32(200, 200, 200, 255));

        // 1. Kill Selected Processes
        if (g_CfgSafeValShipping) {
            KillProcessByName(L"VALORANT-Win64-Shipping.exe");
            RunSilent(L"cmd /c taskkill /F /T /IM VALORANT-Win64-Shipping.exe > nul 2>&1");
            Logger::Add("Closed VALORANT-Win64-Shipping.exe", IM_COL32(200, 200, 200, 255));
        }

        if (g_CfgSafeVal) {
            KillProcessByName(L"VALORANT.exe");
            RunSilent(L"cmd /c taskkill /F /T /IM VALORANT.exe > nul 2>&1");
            Logger::Add("Closed VALORANT.exe", IM_COL32(200, 200, 200, 255));
        }
        
        if (g_CfgSafeHook) {
            KillProcessByName(L"hook.exe");
            RunSilent(L"cmd /c taskkill /F /T /IM hook.exe > nul 2>&1");
            Logger::Add("Closed hook.exe", IM_COL32(200, 200, 200, 255));
        }
        
        if (g_CfgSafeRiot) {
            KillProcessByName(L"RiotClientServices.exe");
            RunSilent(L"cmd /c taskkill /F /T /IM RiotClientServices.exe > nul 2>&1");
            Logger::Add("Closed RiotClientServices.exe", IM_COL32(200, 200, 200, 255));
        }

        Logger::Add("being removed/repaired", IM_COL32(200, 200, 200, 255));
        Sleep(1000);

        // FIX: Unfreeze FIRST so system/services can interact with the process
        // Otherwise 'sc stop vgc' in network fix will hang waiting for a frozen process.
        UnfreezeProcess(); 

        DWORD vgcPid = GetProcessPID(L"vgc.exe");
        if (vgcPid != 0) {
            HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
            if (hSnapshot != INVALID_HANDLE_VALUE) {
                THREADENTRY32 te; te.dwSize = sizeof(te);
                if (Thread32First(hSnapshot, &te)) {
                    do {
                        if (te.th32OwnerProcessID == vgcPid) {
                            HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                            if (hThread) { ResumeThread(hThread); CloseHandle(hThread); }
                        }
                    } while (Thread32Next(hSnapshot, &te));
                }
                CloseHandle(hSnapshot);
            }
            SetProcessPriority(vgcPid, NORMAL_PRIORITY_CLASS);
        }
        
        // Clean up Job Object (Resource Restrictions)
        if (g_JobObjectHandle) {
            CloseHandle(g_JobObjectHandle);
            g_JobObjectHandle = nullptr;
        }


        // NOW run network fix and file cleanup
        RunExitingNetworkFix();
        
        CleanupFirewallRulesV1();
        RestoreSystemTime();
        
        Sleep(500);
        Logger::Add("bypass processing stopped", IM_COL32(200, 200, 200, 255));

        // Restart Riot Client ONLY if we closed it
        if (g_CfgSafeRiot) {
            Sleep(1000);
            Logger::Add("Riot client is opening, wait.", IM_COL32(255, 255, 0, 255));
            ShellExecuteA(NULL, "open", "C:\\Riot Games\\Riot Client\\RiotClientServices.exe", "", "C:\\Riot Games\\Riot Client\\", SW_SHOWNORMAL);
            Sleep(5000); 
            Logger::Add("Riot client opened", IM_COL32(0, 255, 0, 255));
        } else {
             Logger::Add("Riot client NOT restarted (User setting)", IM_COL32(255, 255, 0, 255));
        }
        
        Logger::Add("Safe exit completed.", IM_COL32(0, 255, 0, 255));
        
        g_BypassStep = 6; // Done (triggers green blink in UI)
    }).detach();
}

#endif
