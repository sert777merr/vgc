#include "Driver.hpp"
#include <fstream>
#include <filesystem>
#include <TlHelp32.h>
#include <string>
#include <cstdlib>
#include <iostream>
#include <windows.h>
#include <tchar.h>
#include <strsafe.h>

// ------------------------ Random String ------------------------
std::string RandomString(const int len)
{
    static const char alphanum[] =
        "0123456789"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";

    std::string tmp_s;
    tmp_s.reserve(len);

    for (int i = 0; i < len; ++i)
        tmp_s += alphanum[rand() % (sizeof(alphanum) - 1)];

    return tmp_s;
}

// ------------------------ Get PID ------------------------
DWORD GetProcessPidByName(const wchar_t* ProcessName)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (!hSnapshot || hSnapshot == INVALID_HANDLE_VALUE)
        return 0;

    PROCESSENTRY32 ProcessEntry;
    ProcessEntry.dwSize = sizeof(ProcessEntry);

    if (Process32First(hSnapshot, &ProcessEntry))
    {
        do
        {
            if (_wcsicmp(ProcessEntry.szExeFile, ProcessName) == 0)
            {
                CloseHandle(hSnapshot);
                return ProcessEntry.th32ProcessID;
            }
        } while (Process32Next(hSnapshot, &ProcessEntry));
    }

    CloseHandle(hSnapshot);
    return 0;
}

// ------------------------ Driver Functions ------------------------
namespace Driver
{
    // ------------------ Helper: Service Load ------------------
    bool LoadDriverService(const std::string& driverName, const std::string& driverPath)
    {
        SC_HANDLE scManager = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
        if (!scManager)
            return false;

        std::ofstream log("driver_log.txt", std::ios::app);
        log << "[*] Initializing component...\n";
        log.close();
        
        // Try to open existing service to check/delete it
        SC_HANDLE scService = OpenServiceA(scManager, driverName.c_str(), SERVICE_ALL_ACCESS);
        if (scService) {
            // Service exists, delete it to ensure path is updated
            SERVICE_STATUS status;
            ControlService(scService, SERVICE_CONTROL_STOP, &status);
            DeleteService(scService);
            CloseServiceHandle(scService);
            scService = nullptr;
            // Short sleep to allow SCM to mark for deletion
            Sleep(100);
        }

        // Create new service with correct path - NO QUOTES this time
        scService = CreateServiceA(
            scManager,
            driverName.c_str(),
            driverName.c_str(),
            SERVICE_ALL_ACCESS,
            SERVICE_KERNEL_DRIVER,
            SERVICE_DEMAND_START,
            SERVICE_ERROR_IGNORE,
            driverPath.c_str(), 
            nullptr, nullptr, nullptr, nullptr, nullptr
        );

        if (!scService)
        {
            DWORD err = GetLastError();
            std::ofstream log("driver_log.txt", std::ios::app);
            log << "[-] CreateServiceA failed, error: " << err << "\n";
            log.close();
            CloseServiceHandle(scManager);
            return false;
        }

        // Start service
        if (!StartServiceA(scService, 0, nullptr))
        {
            DWORD err = GetLastError();
            if (err != ERROR_SERVICE_ALREADY_RUNNING)
            {
                std::ofstream log("driver_log.txt", std::ios::app);
                log << "[-] StartServiceA failed, error: " << err << "\n";
                log.close();
            }
        }

        SERVICE_STATUS_PROCESS ssp{};
        DWORD bytesNeeded;
        if (QueryServiceStatusEx(scService, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&ssp), sizeof(ssp), &bytesNeeded)) {
            // Success
        }

        CloseServiceHandle(scService);
        CloseServiceHandle(scManager);

        return (ssp.dwCurrentState == SERVICE_RUNNING || ssp.dwCurrentState == SERVICE_START_PENDING);
    }




    // ------------------ Comms ------------------
    void Comms::CreateDeviceDrv()
    {
        // Try first if driver is already running
        hDriver = CreateFileA(
            "\\\\.\\cla300",
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );
        DWORD initialErr = GetLastError();

        std::ofstream log("driver_log.txt", std::ios::app);
        if (hDriver != INVALID_HANDLE_VALUE)
        {
            std::cout << "[+] System connected successfully\n";
            log << "[+] System connected successfully\n";
            log.close();
            return;
        }
        else
        {
            std::cout << "[-] System not running, error: " << initialErr << "\n";
            log << "[-] System not running, error: " << initialErr << "\n";
        }
        log.close();


        // Load driver from Temp if not connected
        wchar_t tempPathW[MAX_PATH];
        GetTempPathW(MAX_PATH, tempPathW);
        std::wstring driverPathW = std::wstring(tempPathW) + L"Spotify_Deps\\cla300.sys";
        
        std::string driverFullPath;
        {
            // Simple conversion for service API
            char path[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, driverPathW.c_str(), -1, path, MAX_PATH, NULL, NULL);
            driverFullPath = path;
        }

        if (!std::filesystem::exists(driverPathW))
        {
            std::ofstream logF("driver_log.txt", std::ios::app);
            logF << "[-] Component file not found.\n";
            logF.close();
            return;
        }

        bool loaded = LoadDriverService("cla300", driverFullPath);
        
        std::ofstream logFinal("driver_log.txt", std::ios::app);
        logFinal << "[*] Attempted to load component service: " << (loaded ? "Success" : "Failed") << "\n";
        logFinal.close();



        // Try open device again
        hDriver = CreateFileA(
            "\\\\.\\cla300",
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );
        DWORD finalErr = GetLastError();

        log.open("driver_log.txt", std::ios::app);
        if (hDriver != INVALID_HANDLE_VALUE)
        {
            std::cout << "[+] Driver connected\n";
            log << "[+] Driver connected\n";
        }
        else
        {
            std::cout << "[-] System still not connected, error: " << finalErr << "\n";
            log << "[-] System still not connected, error: " << finalErr << "\n";
        }

        log.close();
    }

    void Comms::TryInitDriver()
    {
        CreateDeviceDrv();
        if (!IsConnected())
        {
            std::cout << "[*] UDMapper called (dummy)\n";
            std::ofstream log("driver_log.txt", std::ios::app);
            log << "[*] UDMapper called (dummy)\n";
            log.close();

            UDMapper();
            CreateDeviceDrv();
        }
    }

    void Comms::UDMapper()
    {
        std::cout << "[*] UDMapper called (dummy)\n";
        std::ofstream log("driver_log.txt", std::ios::app);
        log << "[*] UDMapper called (dummy)\n";
        log.close();
    }

    void Comms::Disconnect()
    {
        if (hDriver != INVALID_HANDLE_VALUE)
        {
            CloseHandle(hDriver);
            hDriver = INVALID_HANDLE_VALUE;

            // Stop the service so it can be fresh loaded next time
            SC_HANDLE scManager = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
            if (scManager) {
                SC_HANDLE scService = OpenServiceA(scManager, "cla300", SERVICE_STOP | DELETE);
                if (scService) {
                    SERVICE_STATUS status;
                    ControlService(scService, SERVICE_CONTROL_STOP, &status);
                    CloseServiceHandle(scService);
                }
                CloseServiceHandle(scManager);
            }

            std::cout << "[*] Driver disconnected and service stopped\n";
            std::ofstream log("driver_log.txt", std::ios::app);
            log << "[*] Driver disconnected and service stopped\n";
            log.close();
        }
    }

    bool Comms::MouseEvent(double x, double y, MouseFlags ButtonFlags)
    {
        if (!IsConnected())
            return false;

        NF_MOUSE_REQUEST MouseRequest{};
        MouseRequest.x = static_cast<int>(x);
        MouseRequest.y = static_cast<int>(y);
        MouseRequest.ButtonFlags = static_cast<short>(ButtonFlags);

        BOOL result = DeviceIoControl(
            hDriver,
            IO_SEND_MOUSE_EVENT,
            &MouseRequest,
            sizeof(MouseRequest),
            nullptr,
            0,
            nullptr,
            nullptr
        );

        return result == TRUE;
    }
}
