#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include "popupbypassv1.h"
#include <mmsystem.h>
#include ".\custom\custom.hpp"
#include "checker_ui.hpp"
#include "instalock_impl.hpp"
#include <iphlpapi.h>
#include <icmpapi.h>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#include ".\ext\assets.h" // Embedded images
#include ".\ext\stb_image.h" // GIF loading
#include ".\emb\embedded_files.h" // Base64 files
#include "CGAuth.h"
#include "json.hpp"
#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <propsys.h>
#include <propkey.h>
#pragma comment(lib, "Propsys.lib")
#include <thumbcache.h>
#pragma comment(lib, "shlwapi.lib")
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devguid.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <Audioclient.h>
#include <cwctype>
#include <algorithm>
#include <process.h>
#include <wininet.h>
#include <thread>
#include <commdlg.h>
#include <locale>
#include <sstream>
#pragma comment(lib, "Comdlg32.lib")
#include "ColorBot/Aimbot.hpp"
#include "ColorBot/ColorSorter.hpp"
#include "ColorBot/Config.hpp"
#include "ColorBot/ColorBotCustom.hpp"
#include "ColorBot/ColorBotMain.hpp"




#pragma comment(lib, "wininet.lib")

#include "Logger.hpp"
#include <tlhelp32.h>
#include <fstream>

// --- LICENSE MANAGER ---
// --- DWM ACCENT API ---
typedef enum _WINDOWCOMPOSITIONATTRIB {
    WCA_ACCENT_POLICY = 19
} WINDOWCOMPOSITIONATTRIB;

typedef enum _ACCENT_STATE {
    ACCENT_DISABLED = 0,
    ACCENT_ENABLE_GRADIENT = 1,
    ACCENT_ENABLE_TRANSPARENTGRADIENT = 2,
    ACCENT_ENABLE_BLURBEHIND = 3,
    ACCENT_ENABLE_ACRYLICBLURBEHIND = 4,
    ACCENT_INVALID_STATE = 5
} ACCENT_STATE;

typedef struct _ACCENT_POLICY {
    ACCENT_STATE AccentState;
    DWORD AccentFlags;
    DWORD GradientColor;
    DWORD AnimationId;
} ACCENT_POLICY;

typedef struct _WINDOWCOMPOSITIONATTRIBDATA {
    WINDOWCOMPOSITIONATTRIB Attrib;
    PVOID pvData;
    SIZE_T cbData;
} WINDOWCOMPOSITIONATTRIBDATA;

typedef BOOL(WINAPI* pSetWindowCompositionAttribute)(HWND, WINDOWCOMPOSITIONATTRIBDATA*);

// Helper to set blur
void SetWindowBlur(HWND hwnd, bool enable) {
    HMODULE hUser = GetModuleHandleA("user32.dll");
    if (hUser) {
        pSetWindowCompositionAttribute SetWindowCompositionAttribute = (pSetWindowCompositionAttribute)GetProcAddress(hUser, "SetWindowCompositionAttribute");
        if (SetWindowCompositionAttribute) {
            ACCENT_POLICY policy = { (enable ? ACCENT_ENABLE_BLURBEHIND : ACCENT_DISABLED), 0, 0, 0 };
            
            // Try Acrylic for W10+
            if(enable) {
                // Check if Windows 10 build 17063+ (Simple check, or just default to BlurBehind which falls back gracefully or Acrylic if supported)
                // We will use ACCENT_ENABLE_BLURBEHIND for "Aero" look which is safer, 
                // OR ACCENT_ENABLE_ACRYLICBLURBEHIND for stronger blur. 
                // Let's stick to standard BlurBehind for compatibility, commonly referred to as "Blur".
                // If user wants "Sansürlenmiş gibi" (Censored), Acrylic is too clear sometimes? No, Acrylic is heavily blurred.
                // Let's use standard ACCENT_ENABLE_BLURBEHIND to start.
                policy.AccentState = ACCENT_ENABLE_BLURBEHIND;
            }

            WINDOWCOMPOSITIONATTRIBDATA data = { WCA_ACCENT_POLICY, &policy, sizeof(ACCENT_POLICY) };
            SetWindowCompositionAttribute(hwnd, &data);
        }
    }
}

static char licenseBuffer[128] = ""; // Global buffer for license key
static std::string authError = "";
static float authErrorTimer = 0.0f;
static float g_AuthCooldown = 0.0f;
static ImVec4 g_BlurThemeAccent = ImColor(0, 255, 255, 255); // Global Blur Accent

std::string GetLicenseFile() {
    char path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, path))) {
        return std::string(path) + "\\Spotify_License.dat";
    }
    return "license.dat";
}

void SaveLicense(const std::string& key) {
    std::ofstream out(GetLicenseFile());
    if (out.is_open()) {
        out << key;
        out.close();
    }
}

std::string LoadLicense() {
    std::ifstream in(GetLicenseFile());
    std::string key;
    if (in.is_open()) {
        std::getline(in, key);
        in.close();
    }
    return key;
}

// Typing Effect Variables
static std::string savedLicenseKey = "";
static bool typingStarted = false;
static int typingIndex = 0;
static float typingTimer = 0.0f;
static float typingSpeed = 0.05f; // Seconds per char

// Helper for Process Checking
bool IsProcessActive(const std::wstring& processName) {
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(PROCESSENTRY32W);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
    if (snapshot == INVALID_HANDLE_VALUE) return false;

    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (processName == entry.szExeFile) {
                CloseHandle(snapshot);
                return true;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return false;
}

// Helper to kill process by name
void KillProcName(const std::wstring& processName) {
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(PROCESSENTRY32W);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
    if (snapshot == INVALID_HANDLE_VALUE) return;

    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (processName == entry.szExeFile) {
                HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, entry.th32ProcessID);
                if (hProcess) {
                    TerminateProcess(hProcess, 0);
                    CloseHandle(hProcess);
                }
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
}

#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "Ole32.lib")

std::atomic<bool> g_popupBypassV1ShouldStop(false);

using namespace dpi;
namespace fs = std::filesystem;

float g_MonitorWidth = 250.0f;
bool g_MonitorExpanded = false;
char g_ComboBuffer[MAX_PATH] = "";
char g_OutputBuffer[MAX_PATH] = "";

// --- CONFIGURATION SETTINGS ---
// --- CONFIGURATION SETTINGS ---
bool g_CfgBypassPopup = true;
bool g_CfgBypassVGC = true;
bool g_CfgBypassDelay = true;

std::atomic<int> g_BypassStep(0);
std::atomic<int> g_FLXValue(0);
std::atomic<bool> g_VgcStopped(false);


bool g_CfgSafeValShipping = true;
bool g_CfgSafeVal = true;
bool g_CfgSafeHook = true;
bool g_CfgSafeRiot = true;

char g_CfgCheatDll[MAX_PATH] = "";


static void OpenDllFileDialog() {
    OPENFILENAMEA ofn;
    char szFile[MAX_PATH] = { 0 };
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = "DLL Files (*.dll)\0*.dll\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) == TRUE) {
        strcpy_s(g_CfgCheatDll, szFile);
    }
}

// Helper to get thumbnail from Windows Shell
static HRESULT GetThumbnailFromShell(const std::wstring& path, ID3D11Device* device, ID3D11ShaderResourceView** outSRV) {
    *outSRV = nullptr;
    IShellItem* pItem = nullptr;
    HRESULT hr = SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&pItem));
    if (FAILED(hr)) return hr;

    IShellItemImageFactory* pFactory = nullptr;
    hr = pItem->QueryInterface(IID_PPV_ARGS(&pFactory));
    if (SUCCEEDED(hr)) {
        HBITMAP hBitmap = NULL;
        SIZE size = { 256, 256 };
        hr = pFactory->GetImage(size, SIIGBF_RESIZETOFIT, &hBitmap);
        if (SUCCEEDED(hr)) {
            BITMAP bm;
            GetObject(hBitmap, sizeof(bm), &bm);
            
            BITMAPINFOHEADER bi = {0};
            bi.biSize = sizeof(BITMAPINFOHEADER);
            bi.biWidth = bm.bmWidth;
            bi.biHeight = -bm.bmHeight; // top-down
            bi.biPlanes = 1;
            bi.biBitCount = 32;
            bi.biCompression = BI_RGB;

            HDC hdc = GetDC(NULL);
            std::vector<uint32_t> pixels(bm.bmWidth * bm.bmHeight);
            GetDIBits(hdc, hBitmap, 0, bm.bmHeight, pixels.data(), (BITMAPINFO*)&bi, DIB_RGB_COLORS);
            ReleaseDC(NULL, hdc);

            // Create texture
            D3D11_TEXTURE2D_DESC desc = {0};
            desc.Width = bm.bmWidth; desc.Height = bm.bmHeight;
            desc.MipLevels = 1; desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1; desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

            D3D11_SUBRESOURCE_DATA subData = {0};
            subData.pSysMem = pixels.data();
            subData.SysMemPitch = bm.bmWidth * 4;

            ID3D11Texture2D* pTex = nullptr;
            if (SUCCEEDED(device->CreateTexture2D(&desc, &subData, &pTex))) {
                device->CreateShaderResourceView(pTex, NULL, outSRV);
                pTex->Release();
            }
            DeleteObject(hBitmap);
        }
        pFactory->Release();
    }
    pItem->Release();
    return hr;
}

// Helper to get true duration in ms using Shell (Details Tab)
static float GetDurationFromShell(const std::wstring& path) {
    IShellItem2* pItem = nullptr;
    HRESULT hr = SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&pItem));
    float ms = 0;
    if (SUCCEEDED(hr)) {
        PROPVARIANT prop;
        PropVariantInit(&prop);
        hr = pItem->GetProperty(PKEY_Media_Duration, &prop);
        if (SUCCEEDED(hr)) {
            ULONGLONG ticks = 0;
            if (prop.vt == VT_UI8) ticks = prop.uhVal.QuadPart;
            else if (prop.vt == VT_I8) ticks = (ULONGLONG)prop.hVal.QuadPart;
            ms = (float)((double)ticks / 10000.0);
            PropVariantClear(&prop);
        }
        pItem->Release();
    }
    return ms;
}

// IPolicyConfig interface
MIDL_INTERFACE("f8679f50-850a-41cf-9c72-430f290290c8")
IPolicyConfig : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, struct DeviceShareMode*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, struct DeviceShareMode*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR wszDeviceId, ERole eRole) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};

// IPolicyConfig definition moved up
static const CLSID CLSID_PolicyConfigClient = { 0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9} };

// --- HELPER FUNCTIONS FOR STRING CONVERSION ---
std::wstring ToWString(const std::string& str) {
    if (str.empty()) return std::wstring();
    // Use CP_ACP for local filesystem paths (Turkish characters support)
    int size_needed = MultiByteToWideChar(CP_ACP, 0, &str[0], (int)str.size(), NULL, 0);
    std::wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_ACP, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
    return wstrTo;
}

// Helper for hidden shell command execution
static std::string ExecCommand(const char* cmd) {
    std::string result;
    HANDLE hRead, hWrite;
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    if (CreatePipe(&hRead, &hWrite, &sa, 0)) {
        STARTUPINFOA si = { sizeof(STARTUPINFOA) };
        si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        si.wShowWindow = SW_HIDE;
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;

        PROCESS_INFORMATION pi = { 0 };
        char cmdBuf[512];
        // Use cmd.exe /c
        sprintf_s(cmdBuf, "cmd.exe /c %s", cmd);

        if (CreateProcessA(NULL, cmdBuf, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            CloseHandle(hWrite); // Close write end in parent
            
            char buffer[128];
            DWORD bytesRead;
            while (ReadFile(hRead, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
                buffer[bytesRead] = 0;
                result += buffer;
            }
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        } else {
            CloseHandle(hWrite);
        }
        CloseHandle(hRead);
    }
    return result;
}

static std::string TrimString(const std::string& str) {
    auto first = str.find_first_not_of(" \t\r\n");
    if (std::string::npos == first) return "";
    auto last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

// Strip headers from wmic output
static std::string ParseWmic(const std::string& raw) {
    std::istringstream iss(raw);
    std::string line, content;
    bool headerSkipped = false;
    while (std::getline(iss, line)) {
        std::string trimmed = TrimString(line);
        if (trimmed.empty()) continue;
        if (!headerSkipped) { headerSkipped = true; continue; } // Skip first line (header)
        if (!content.empty()) content += " ";
        content += trimmed;
    }
    return content.empty() ? "N/A" : content;
}

// Special parser for Disk which has Model and Serial
static std::string ParseDiskUrl(const std::string& raw) {
    // raw:
    // Model                SerialNumber
    // Samsung SSD...       S123...
    std::istringstream iss(raw);
    std::string line, content;
    bool headerSkipped = false;
     while (std::getline(iss, line)) {
        std::string trimmed = TrimString(line);
        if (trimmed.empty()) continue;
        if (!headerSkipped) { headerSkipped = true; continue; }
        // For disk, just return the first valid line we find, often the main drive
        return trimmed;
    }
    return "N/A";
}

static void RefreshHWID() {
    std::thread([]() {
        g_CpuSerial = "Please Wait...";
        g_BiosSerial = "Please Wait...";
        g_MoboSerial = "Please Wait...";
        g_BiosUuid = "Please Wait...";
        g_DiskSerial = "Please Wait...";
        g_TpmSerial = "Please Wait...";

        // CPU Serial
        std::string rawCpu = ExecCommand("wmic cpu get serialnumber");
        g_CpuSerial = ParseWmic(rawCpu);

        // BIOS Serial
        std::string rawBios = ExecCommand("wmic bios get serialnumber");
        g_BiosSerial = ParseWmic(rawBios);

        // Mobo Serial
        std::string rawMobo = ExecCommand("wmic baseboard get serialnumber");
        g_MoboSerial = ParseWmic(rawMobo);

        // BIOS UUID
        std::string rawUuid = ExecCommand("wmic path win32_computersystemproduct get uuid");
        g_BiosUuid = ParseWmic(rawUuid);

        // Disk Serial
        std::string rawDisk = ExecCommand("wmic diskdrive get model, serialnumber");
        g_DiskSerial = ParseDiskUrl(rawDisk);

        // TPM Serial - escape double quotes
        std::string tpmStatus = TrimString(ExecCommand("powershell.exe -Command \"(Get-Tpm).TpmEnabled\""));
        if (tpmStatus == "True") {
            std::string rawTpm = ExecCommand("powershell.exe -Command \"(Get-TpmEndorsementKeyInfo -Hash Sha256).PublicKeyHash\"");
            g_TpmSerial = TrimString(rawTpm);
            if (g_TpmSerial.empty()) g_TpmSerial = "Not Found / Error";
        } else {
            g_TpmSerial = "TPM Kapali";
        }
    }).detach();
}

std::string ToString(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
    return strTo;
}

// --- VB-CABLE AUDIO ROUTING ---
static std::wstring g_OriginalAudioDevice = L"";
static std::wstring g_OriginalMicDevice = L""; // Original microphone
static bool g_VBCableAvailable = false;
inline std::wstring g_DefaultSpeaker = L""; // User's preferred speaker
inline std::wstring g_DefaultMic = L""; // User's preferred microphone
inline std::vector<std::wstring> g_AudioDevices; // List of available audio devices
inline std::vector<std::wstring> g_MicDevices; // List of available mic devices

float g_SaveMessageTimer = 0.0f;
// Modified SaveSettings to support silent mode
void SaveSettings(bool silent) {
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string settingsPath = std::filesystem::path(exePath).parent_path().string() + "\\settings.cfg";

    std::ofstream f(settingsPath, std::ios::trunc);
    if (f.is_open()) {
        f << "[THEME] = " << (int)g_CurrentTheme << "\n";
        f << "[LANG] = " << (int)g_CurrentLang << "\n";
        f << "[EFFECT] = " << (int)g_CurrentEffect << "\n";
        f << "[CURSOR] = " << (int)g_CurrentCursor << "\n";
        f << "[CUSTOM_MAIN] = " << g_CustomThemeMain.x << " " << g_CustomThemeMain.y << " " << g_CustomThemeMain.z << " " << g_CustomThemeMain.w << "\n";
        f << "[CUSTOM_BG] = " << g_CustomThemeBg.x << " " << g_CustomThemeBg.y << " " << g_CustomThemeBg.z << " " << g_CustomThemeBg.w << "\n";
        f << "[BLUR_ACCENT] = " << g_BlurThemeAccent.x << " " << g_BlurThemeAccent.y << " " << g_BlurThemeAccent.z << " " << g_BlurThemeAccent.w << "\n";
        f << "[SPEAKER] = " << ToString(g_DefaultSpeaker) << "\n";
        f << "[MIC] = " << ToString(g_DefaultMic) << "\n";
        f << "[MUSIC_PATH] = " << g_MusicPath << "\n";
        f << "[SHORTCUT1] = " << g_Shortcut1 << "\n";
        f << "[SHORTCUT2] = " << g_Shortcut2 << "\n";
        f << "[SHORTCUT3] = " << g_Shortcut3 << "\n";

        // Colorbot Settings
        f << "[AIMBOT] = " << cfg::aimbot_ativo << " " << cfg::aimbot_fov << " " << cfg::aimbot_smooth << " " << cfg::speed << " " << cfg::sleep << "\n";
        f << "[TRIGGER] = " << cfg::triggerbot_ativo << " " << cfg::triggerbot_delay << " " << cfg::triggerbot_fovX << " " << cfg::triggerbot_fovY << "\n";
        f << "[RECOIL] = " << cfg::recoil_ativo << " " << cfg::recoil_length << " " << cfg::recoil_speed << " " << cfg::recoil_sleep << " " << cfg::time_to_start << "\n";
        f << "[KEYS] = " << cfg::aimkey << " " << cfg::aimkey2 << " " << cfg::triggerbot_key << " " << cfg::recoil_key << "\n";
        f << "[OFFSET] = " << cfg::head_offset_x << " " << cfg::head_offset_y << "\n";
        f << "[MODE] = " << cfg::color_mode << " " << cfg::run_background << "\n";
        f << "[MIN_RGB] = " << cfg::menorRGB[0] << " " << cfg::menorRGB[1] << " " << cfg::menorRGB[2] << "\n";
        f << "[MAX_RGB] = " << cfg::maiorRGB[0] << " " << cfg::maiorRGB[1] << " " << cfg::maiorRGB[2] << "\n";
        f << "[AUTOLOGIN] = " << g_AutoLogin << "\n"; 
        if (g_AutoLogin) f << "[LICENSE] = " << std::string(licenseBuffer) << "\n";
        else f << "[LICENSE] = \n";
        
        // Configuration Tab Settings
        f << "[SAFE_VAL] = " << g_CfgSafeValShipping << " " << g_CfgSafeVal << " " << g_CfgSafeHook << " " << g_CfgSafeRiot << "\n";
        f << "[CHEAT] = " << g_CfgCheatDll << "\n";
        f << "[BINDS] = " << g_BindPopupBypass << " " << g_BindVanguardBypass << " " << g_BindSafeExit << " " << g_BindInjectCheat << "\n";

        f.close();
        if (!silent) g_SaveMessageTimer = 3.0f;
    }
}

// Background thread for Ping
void PingThread() {
    while (g_ThreadsRunning) {
        HANDLE hIcmpFile = IcmpCreateFile();
        if (hIcmpFile != INVALID_HANDLE_VALUE) {
            IPAddr destAddr = inet_addr("8.8.8.8");
            char sendData[32]; strcpy_s(sendData, sizeof(sendData), "ping");
            DWORD replySize = sizeof(ICMP_ECHO_REPLY) + sizeof(sendData);
            LPVOID replyBuffer = malloc(replySize);
            DWORD numReplies = IcmpSendEcho(hIcmpFile, destAddr, sendData, sizeof(sendData), NULL, replyBuffer, replySize, 1000);
            if (numReplies != 0) {
                PICMP_ECHO_REPLY echoReply = (PICMP_ECHO_REPLY)replyBuffer;
                g_PingMs = (int)echoReply->RoundTripTime;
            } else { g_PingMs = 999; }
            free(replyBuffer);
            IcmpCloseHandle(hIcmpFile);
        }
        std::this_thread::sleep_for(std::chrono::seconds(3));
    }
}

// Background thread for Weather
void WeatherThread() {
    while (g_ThreadsRunning) {
        HINTERNET hInternet = InternetOpenA("Spotify", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (hInternet) {
            // Use wttr.in with language support
            std::string url = "http://wttr.in/?format=%t|%C";
            if (g_CurrentLang == AppLang::Turkish) url += "&lang=tr";
            else url += "&lang=en";

            HINTERNET hConnect = InternetOpenUrlA(hInternet, url.c_str(), NULL, 0, INTERNET_FLAG_RELOAD, 0);
            if (hConnect) {
                char buffer[128] = {0};
                DWORD bytesRead;
                if (InternetReadFile(hConnect, buffer, sizeof(buffer) - 1, &bytesRead)) {
                    std::string res = buffer;
                    size_t pipe = res.find('|');
                    if (pipe != std::string::npos) {
                        g_WeatherTemp = res.substr(0, pipe);
                        g_WeatherDesc = res.substr(pipe + 1);
                        // Basic cleanup for odd characters
                        g_WeatherTemp.erase(std::remove(g_WeatherTemp.begin(), g_WeatherTemp.end(), '+'), g_WeatherTemp.end());
                    }
                }
                InternetCloseHandle(hConnect);
            }
            InternetCloseHandle(hInternet);
        }
        std::this_thread::sleep_for(std::chrono::minutes(15)); // Update every 15 mins
    }
}

// Get default audio endpoint device name (Render or Capture)
std::wstring GetDefaultDeviceName(EDataFlow flow) {
    std::wstring result;
    CoInitialize(NULL);
    IMMDeviceEnumerator* pEnumerator = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        IMMDevice* pDevice = nullptr;
        if (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(flow, eConsole, &pDevice))) {
            IPropertyStore* pProps = nullptr;
            if (SUCCEEDED(pDevice->OpenPropertyStore(STGM_READ, &pProps))) {
                PROPVARIANT varName;
                PropVariantInit(&varName);
                if (SUCCEEDED(pProps->GetValue(PKEY_Device_FriendlyName, &varName))) {
                    result = varName.pwszVal;
                    PropVariantClear(&varName);
                }
                pProps->Release();
            }
            pDevice->Release();
        }
        pEnumerator->Release();
    }
    CoUninitialize();
    return result;
}

// Check if VB-Cable is installed
bool IsVBCableInstalled() {
    bool found = false;
    CoInitialize(NULL);
    IMMDeviceEnumerator* pEnumerator = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        IMMDeviceCollection* pCollection = nullptr;
        if (SUCCEEDED(pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCollection))) {
            UINT count = 0;
            pCollection->GetCount(&count);
            for (UINT i = 0; i < count; i++) {
                IMMDevice* pDevice = nullptr;
                if (SUCCEEDED(pCollection->Item(i, &pDevice))) {
                    IPropertyStore* pProps = nullptr;
                    if (SUCCEEDED(pDevice->OpenPropertyStore(STGM_READ, &pProps))) {
                        PROPVARIANT varName;
                        PropVariantInit(&varName);
                        if (SUCCEEDED(pProps->GetValue(PKEY_Device_FriendlyName, &varName))) {
                            std::wstring name = varName.pwszVal;
                            if (name.find(L"CABLE") != std::wstring::npos || name.find(L"VB-Audio") != std::wstring::npos) {
                                found = true;
                            }
                            PropVariantClear(&varName);
                        }
                        pProps->Release();
                    }
                    pDevice->Release();
                }
                if (found) break;
            }
            pCollection->Release();
        }
        pEnumerator->Release();
    }
    CoUninitialize();
    return found;
}

// Get list of all audio output/input devices
void RefreshDeviceLists() {
    g_AudioDevices.clear();
    g_MicDevices.clear();
    CoInitialize(NULL);
    IMMDeviceEnumerator* pEnumerator = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        // Render Devices (Speakers)
        IMMDeviceCollection* pCollection = nullptr;
        if (SUCCEEDED(pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCollection))) {
            UINT count = 0; pCollection->GetCount(&count);
            for (UINT i = 0; i < count; i++) {
                IMMDevice* pDevice = nullptr;
                if (SUCCEEDED(pCollection->Item(i, &pDevice))) {
                    IPropertyStore* pProps = nullptr;
                    if (SUCCEEDED(pDevice->OpenPropertyStore(STGM_READ, &pProps))) {
                        PROPVARIANT varName; PropVariantInit(&varName);
                        if (SUCCEEDED(pProps->GetValue(PKEY_Device_FriendlyName, &varName))) {
                            g_AudioDevices.push_back(varName.pwszVal); PropVariantClear(&varName);
                        }
                        pProps->Release();
                    }
                    pDevice->Release();
                }
            }
            pCollection->Release();
        }
        // Capture Devices (Microphones)
        if (SUCCEEDED(pEnumerator->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &pCollection))) {
            UINT count = 0; pCollection->GetCount(&count);
            for (UINT i = 0; i < count; i++) {
                IMMDevice* pDevice = nullptr;
                if (SUCCEEDED(pCollection->Item(i, &pDevice))) {
                    IPropertyStore* pProps = nullptr;
                    if (SUCCEEDED(pDevice->OpenPropertyStore(STGM_READ, &pProps))) {
                        PROPVARIANT varName; PropVariantInit(&varName);
                        if (SUCCEEDED(pProps->GetValue(PKEY_Device_FriendlyName, &varName))) {
                            g_MicDevices.push_back(varName.pwszVal); PropVariantClear(&varName);
                        }
                        pProps->Release();
                    }
                    pDevice->Release();
                }
            }
            pCollection->Release();
        }
        pEnumerator->Release();
    }
    CoUninitialize();
}



// Helper for case-insensitive string search
// Global Theme Variables (Moved up)
bool ContainsCaseInsensitive(const std::wstring& str, const std::wstring& sub) {
    auto it = std::search(
        str.begin(), str.end(),
        sub.begin(), sub.end(),
        [](wchar_t c1, wchar_t c2) {
            return std::towlower(c1) == std::towlower(c2);
        }
    );
    return (it != str.end());
}

// Set default audio device by searching for name
bool SetDefaultDeviceByName(const std::wstring& name, EDataFlow flow) {
    bool success = false;
    CoInitialize(NULL);
    IMMDeviceEnumerator* pEnumerator = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        IMMDeviceCollection* pCollection = nullptr;
        if (SUCCEEDED(pEnumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &pCollection))) {
            UINT count = 0;
            pCollection->GetCount(&count);
            
            // First pass: Try EXACT match
            for (UINT i = 0; i < count; i++) {
                IMMDevice* pDevice = nullptr;
                if (SUCCEEDED(pCollection->Item(i, &pDevice))) {
                    IPropertyStore* pProps = nullptr;
                    if (SUCCEEDED(pDevice->OpenPropertyStore(STGM_READ, &pProps))) {
                        PROPVARIANT varName;
                        PropVariantInit(&varName);
                        if (SUCCEEDED(pProps->GetValue(PKEY_Device_FriendlyName, &varName))) {
                            std::wstring devName = varName.pwszVal;
                            if (devName == name) {
                                LPWSTR pwszID = nullptr;
                                if (SUCCEEDED(pDevice->GetId(&pwszID))) {
                                    IPolicyConfig* pPolConfig = nullptr;
                                    if (SUCCEEDED(CoCreateInstance(CLSID_PolicyConfigClient, NULL, CLSCTX_ALL, __uuidof(IPolicyConfig), (void**)&pPolConfig))) {
                                        pPolConfig->SetDefaultEndpoint(pwszID, eConsole);
                                        pPolConfig->SetDefaultEndpoint(pwszID, eMultimedia);
                                        pPolConfig->SetDefaultEndpoint(pwszID, eCommunications);
                                        pPolConfig->Release();
                                        success = true;
                                    }
                                    CoTaskMemFree(pwszID);
                                }
                            }
                            PropVariantClear(&varName);
                        }
                        pProps->Release();
                    }
                    pDevice->Release();
                }
                if (success) break;
            }

            // Second pass: Try PARTIAL match (if exact failed)
            if (!success) {
                for (UINT i = 0; i < count; i++) {
                    IMMDevice* pDevice = nullptr;
                    if (SUCCEEDED(pCollection->Item(i, &pDevice))) {
                        IPropertyStore* pProps = nullptr;
                        if (SUCCEEDED(pDevice->OpenPropertyStore(STGM_READ, &pProps))) {
                            PROPVARIANT varName;
                            PropVariantInit(&varName);
                            if (SUCCEEDED(pProps->GetValue(PKEY_Device_FriendlyName, &varName))) {
                                std::wstring devName = varName.pwszVal;
                                if (ContainsCaseInsensitive(devName, name)) {
                                    LPWSTR pwszID = nullptr;
                                    if (SUCCEEDED(pDevice->GetId(&pwszID))) {
                                        IPolicyConfig* pPolConfig = nullptr;
                                        if (SUCCEEDED(CoCreateInstance(CLSID_PolicyConfigClient, NULL, CLSCTX_ALL, __uuidof(IPolicyConfig), (void**)&pPolConfig))) {
                                            pPolConfig->SetDefaultEndpoint(pwszID, eConsole);
                                            pPolConfig->SetDefaultEndpoint(pwszID, eMultimedia);
                                            pPolConfig->SetDefaultEndpoint(pwszID, eCommunications);
                                            pPolConfig->Release();
                                            success = true;
                                        }
                                        CoTaskMemFree(pwszID);
                                    }
                                }
                                PropVariantClear(&varName);
                            }
                            pProps->Release();
                        }
                        pDevice->Release();
                    }
                    if (success) break;
                }
            }
            pCollection->Release();
        }
        pEnumerator->Release();
    }
    CoUninitialize();
    return success;
}

// Enable/Disable VB-Cable microphone mode
void ToggleVBCableMicMode(bool enable) {
    if (enable) {
        // Save checks (Optional/Fallback)
        if (g_DefaultSpeaker.empty()) g_OriginalAudioDevice = GetDefaultDeviceName(eRender);
        if (g_DefaultMic.empty()) g_OriginalMicDevice = GetDefaultDeviceName(eCapture);
        
        // --- ACTIVATE MODE ---
        // 1. Set Speaker Output to VB-Cable Input (Render Device)
        // Searches for any render device containing "CABLE" (usually CABLE Input)
        SetDefaultDeviceByName(L"CABLE", eRender);
        
        // 2. Set Mic Input to VB-Cable Output (Capture Device)
        // Searches for any capture device containing "CABLE" (usually CABLE Output)
        SetDefaultDeviceByName(L"CABLE", eCapture);
        
    } else {
        // --- DEACTIVATE MODE (RESTORE) ---
        
        // 1. Restore Speaker
        if (!g_DefaultSpeaker.empty()) {
            SetDefaultDeviceByName(g_DefaultSpeaker, eRender);
        } else if (!g_OriginalAudioDevice.empty()) {
            SetDefaultDeviceByName(g_OriginalAudioDevice, eRender);
        }
        
        // 2. Restore Mic
        if (!g_DefaultMic.empty()) {
            SetDefaultDeviceByName(g_DefaultMic, eCapture);
        } else if (!g_OriginalMicDevice.empty()) {
            SetDefaultDeviceByName(g_OriginalMicDevice, eCapture);
        }
    }
}

// --- UTILITIES ---

bool WriteFileFromBytes(const unsigned char* data, size_t size, const fs::path& path) {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(data), size);
    return true;
}



// --- EMBEDDED FILE EXTRACTION ---
static bool g_FilesExtracted = false;

std::string GetTempRewPath() {
    char tempPath[MAX_PATH];
    GetTempPathA(MAX_PATH, tempPath);
    return std::string(tempPath) + "temprew\\";
}

void KillProcessByName(const char* filename) {
    char cmd[256];
    sprintf_s(cmd, "/F /IM \"%s\"", filename);
    
    SHELLEXECUTEINFOA sei = { sizeof(sei) };
    sei.lpVerb = "open";
    sei.lpFile = "taskkill.exe";
    sei.lpParameters = cmd;
    sei.hwnd = NULL;
    sei.nShow = SW_HIDE; // Hidden taskkill
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    
    ShellExecuteExA(&sei);
    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, 1000); // Wait up to 1 sec for kill
        CloseHandle(sei.hProcess);
    }
}

bool ManualExtractFile(const unsigned char* data, size_t size, const std::string& filename) {
    std::string path = GetTempRewPath() + filename;
    
    // First, try to kill the process if it's running (Fix: Error 32)
    KillProcessByName(filename.c_str());
    
    // Valid wait for file release
    Sleep(100);

    // Try to delete existing file (clear readonly attribute first)
    SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path.c_str());
    
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        // If still fails, maybe just continue if file exists and size matches?
        if (std::filesystem::exists(path) && std::filesystem::file_size(path) == size) {
            return true; // File exists and is correct, skip overwriting
        }
        
        char err[256];
        sprintf_s(err, "Failed to open file for writing: %s\nError: %d\n(Process might still be running)", filename.c_str(), GetLastError());
        MessageBoxA(NULL, err, "Extraction Error", MB_ICONERROR);
        return false;
    }
    file.write(reinterpret_cast<const char*>(data), size);
    file.close();
    
    return true;
}

bool ExtractEmbeddedFiles() {
    // Force re-extraction every time to ensure fresh files
    // if (g_FilesExtracted) return true;
    
    std::string tempDir = GetTempRewPath();
    CreateDirectoryA(tempDir.c_str(), NULL);
    
    // Manually extract each file using the arrays from embedded namespace
    // Note: Variable names must match what is generated in embedded_files.h
    
    if (!ManualExtractFile(embedded::hook_exe, embedded::hook_exe_size, "hook.exe")) return false;
    
    g_FilesExtracted = true;
    return true;
}



// --- CHEAT BUTTON: Run hook.exe with DLL (hidden CMD) ---
void RunCheatBypass() {
    if (!ExtractEmbeddedFiles()) {
        MessageBoxA(NULL, "Failed to extract embedded files!", "Error", MB_ICONERROR);
        return;
    }
    
    std::string tempDir = GetTempRewPath();
    std::string hookExe = tempDir + "hook.exe";
    
    if (strlen(g_CfgCheatDll) == 0 || !std::filesystem::exists(g_CfgCheatDll)) {
        return;
    }
    std::string dllPath = g_CfgCheatDll; 
    
    SHELLEXECUTEINFOA sei = { sizeof(sei) };
    sei.lpVerb = "runas"; 
    sei.lpFile = hookExe.c_str();
    sei.lpParameters = dllPath.c_str(); // Pass DLL path as argument
    sei.lpDirectory = tempDir.c_str();
    sei.hwnd = NULL;
    sei.nShow = SW_HIDE; // HIDE WINDOW
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    
    if (!ShellExecuteExA(&sei)) {
        // If failed (e.g. user said No to UAC), show error
        DWORD err = GetLastError();
        char msg[128]; sprintf_s(msg, "ShellExecute failed: %d", err);
        MessageBoxA(NULL, msg, "Execution Error", MB_ICONERROR);
    } else {
        if (sei.hProcess) CloseHandle(sei.hProcess);
    }
}

// --- ONE CLICK BUTTON: Registry + GPU Disable + Batch + Restart ---

// --- GIF SUPPORT ---
struct GifFrame {
    ID3D11ShaderResourceView* texture;
    int delay; // in ms
};

struct GifAnimation {
    std::vector<GifFrame> frames;
    int width, height;
    float totalDuration;
    
    void Update(float time, ID3D11ShaderResourceView** outTexture) {
        if (frames.empty()) { *outTexture = nullptr; return; }
        if (frames.size() == 1) { *outTexture = frames[0].texture; return; }

        // Simple loop
        float t = fmod(time * 1000.0f, totalDuration);
        float currentT = 0;
        for (const auto& f : frames) {
            currentT += f.delay;
            if (t < currentT) {
                *outTexture = f.texture;
                return;
            }
        }
        *outTexture = frames.back().texture;
    }
};

// --- GLOBAL HELPERS & STATE ---
struct Star {
    ImVec2 pos;
    float speed;
    float len;
    float alpha;
};

static std::vector<Star> stars;
static bool initialized = false;
static bool isLoggedIn = false;
static bool showPassword = false;

// Assets
namespace user_images {
    ID3D11ShaderResourceView* Avatar = nullptr;
    ID3D11ShaderResourceView* NameTag = nullptr;
    ImVec2 NameTagSize = ImVec2(0,0);
    GifAnimation DecorationGif;

    // Footer Icons
    ID3D11ShaderResourceView* IconCG = nullptr;
    ID3D11ShaderResourceView* IconDC = nullptr;
    ID3D11ShaderResourceView* IconTG = nullptr;

    // Input Icons
    ID3D11ShaderResourceView* IconKey = nullptr;
    ID3D11ShaderResourceView* IconEyeOpen = nullptr;
    ID3D11ShaderResourceView* IconEyeClosed = nullptr;

    // Logo
    ID3D11ShaderResourceView* LogoCheatGlobal = nullptr;
    ImVec2 LogoSize = ImVec2(0,0);

}

    // --- COLORBOT STATE MANAGEMENT ---
    struct ColorbotState {
        int color_mode;
        bool aimbot_ativo, recoil_ativo, aimassist_ativo, flicker_ativo, silent_ativo, triggerbot_ativo, draw_fov;
        int aimkey, aimkey2, head_offset_x, head_offset_y, aimbot_fov, speed, sleep;
        int recoil_length, recoil_sleep, time_to_start, recoil_key;
        float aimbot_smooth, recoil_speed;
        int assist_aimkey, assist_head_offset_x, assist_head_offset_y, aimassist_fov, assist_speed, assist_sleep;
        float aimassist_smooth;
        int flicker_key, flicker_fov, flicker_delay_between_shots;
        float flicker_distance;
        int silent_key, silent_head_offset_x, silent_head_offset_y, silent_fov, silent_delay_between_shots;
        float silent_distance;
        int triggerbot_key, triggerbot_delay, triggerbot_fovX, triggerbot_fovY;
        int menorRGB[3], maiorRGB[3], menorHSV[3], maiorHSV[3];
    };

    static ColorbotState g_BackupState;
    static bool g_IsConfigLoaded = false;

    static void BackupColorbotState() {
        g_BackupState.color_mode = cfg::color_mode;
        g_BackupState.aimbot_ativo = cfg::aimbot_ativo;
        g_BackupState.aimkey = cfg::aimkey; g_BackupState.aimkey2 = cfg::aimkey2;
        g_BackupState.head_offset_x = cfg::head_offset_x; g_BackupState.head_offset_y = cfg::head_offset_y;
        g_BackupState.aimbot_fov = cfg::aimbot_fov; g_BackupState.aimbot_smooth = cfg::aimbot_smooth;
        g_BackupState.speed = cfg::speed; g_BackupState.sleep = cfg::sleep;
        
        g_BackupState.recoil_ativo = cfg::recoil_ativo; g_BackupState.recoil_length = cfg::recoil_length;
        g_BackupState.recoil_sleep = cfg::recoil_sleep; g_BackupState.time_to_start = cfg::time_to_start;
        g_BackupState.recoil_key = cfg::recoil_key; g_BackupState.recoil_speed = cfg::recoil_speed;
        
        g_BackupState.triggerbot_ativo = cfg::triggerbot_ativo; g_BackupState.draw_fov = cfg::draw_fov;
        g_BackupState.triggerbot_key = cfg::triggerbot_key; g_BackupState.triggerbot_delay = cfg::triggerbot_delay;
        g_BackupState.triggerbot_fovX = cfg::triggerbot_fovX; g_BackupState.triggerbot_fovY = cfg::triggerbot_fovY;
        
        // Copy arrays
        memcpy(g_BackupState.menorRGB, cfg::menorRGB, sizeof(cfg::menorRGB));
        memcpy(g_BackupState.maiorRGB, cfg::maiorRGB, sizeof(cfg::maiorRGB));
        memcpy(g_BackupState.menorHSV, cfg::menorHSV, sizeof(cfg::menorHSV));
        memcpy(g_BackupState.maiorHSV, cfg::maiorHSV, sizeof(cfg::maiorHSV));
    }

    static void RestoreColorbotState() {
        cfg::color_mode = g_BackupState.color_mode;
        cfg::aimbot_ativo = g_BackupState.aimbot_ativo;
        cfg::aimkey = g_BackupState.aimkey; cfg::aimkey2 = g_BackupState.aimkey2;
        cfg::head_offset_x = g_BackupState.head_offset_x; cfg::head_offset_y = g_BackupState.head_offset_y;
        cfg::aimbot_fov = g_BackupState.aimbot_fov; cfg::aimbot_smooth = g_BackupState.aimbot_smooth;
        cfg::speed = g_BackupState.speed; cfg::sleep = g_BackupState.sleep;
        
        cfg::recoil_ativo = g_BackupState.recoil_ativo; cfg::recoil_length = g_BackupState.recoil_length;
        cfg::recoil_sleep = g_BackupState.recoil_sleep; cfg::time_to_start = g_BackupState.time_to_start;
        cfg::recoil_key = g_BackupState.recoil_key; cfg::recoil_speed = g_BackupState.recoil_speed;
        
        cfg::triggerbot_ativo = g_BackupState.triggerbot_ativo; cfg::draw_fov = g_BackupState.draw_fov;
        cfg::triggerbot_key = g_BackupState.triggerbot_key; cfg::triggerbot_delay = g_BackupState.triggerbot_delay;
        cfg::triggerbot_fovX = g_BackupState.triggerbot_fovX; cfg::triggerbot_fovY = g_BackupState.triggerbot_fovY;

        memcpy(cfg::menorRGB, g_BackupState.menorRGB, sizeof(cfg::menorRGB));
        memcpy(cfg::maiorRGB, g_BackupState.maiorRGB, sizeof(cfg::maiorRGB));
        memcpy(cfg::menorHSV, g_BackupState.menorHSV, sizeof(cfg::menorHSV));
        memcpy(cfg::maiorHSV, g_BackupState.maiorHSV, sizeof(cfg::maiorHSV));
    }

    static void ResetColorbotState() {
        cfg::aimbot_ativo = false; cfg::recoil_ativo = false; cfg::triggerbot_ativo = false; cfg::draw_fov = false;
        cfg::aimbot_fov = 0; cfg::aimbot_smooth = 0; cfg::speed = 0; cfg::sleep = 0;
        cfg::head_offset_x = 0; cfg::head_offset_y = 0;
        cfg::recoil_length = 0; cfg::recoil_sleep = 0; cfg::time_to_start = 0; cfg::recoil_speed = 0;
        cfg::triggerbot_delay = 0; cfg::triggerbot_fovX = 0; cfg::triggerbot_fovY = 0;
        // Reset keys to 0
        cfg::aimkey = 0; cfg::aimkey2 = 0; cfg::recoil_key = 0; cfg::triggerbot_key = 0;
    }

// Texture Loader Helper
bool CreateTexture(ID3D11Device* device, unsigned char* data, int w, int h, ID3D11ShaderResourceView** outSRV) {
    if (!data) return false;
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    
    D3D11_SUBRESOURCE_DATA sub = {};
    sub.pSysMem = data;
    sub.SysMemPitch = w * 4;

    ID3D11Texture2D* tex = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, &sub, &tex))) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    
    HRESULT hr = device->CreateShaderResourceView(tex, &srvDesc, outSRV);
    tex->Release();
    return SUCCEEDED(hr);
}

// Helper to load texture simply
void LoadEmbeddedTexture(ID3D11Device* dvc, const unsigned char* data, int size, ID3D11ShaderResourceView** outSRV) {
    int w, h, comp;
    unsigned char* imgData = stbi_load_from_memory(data, size, &w, &h, &comp, 4);
    if (imgData) {
        CreateTexture(dvc, imgData, w, h, outSRV);
        stbi_image_free(imgData);
    }
}

// Custom Button with Animation
bool RoundedButton(const char* label, const ImVec2& size_arg) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);
    const ImVec2 label_size = ImGui::CalcTextSize(label, NULL, true);
    ImVec2 pos = window->DC.CursorPos;
    ImVec2 size = ImGui::CalcItemSize(size_arg, label_size.x + style.FramePadding.x * 2.0f, label_size.y + style.FramePadding.y * 2.0f);
    const ImRect bb(pos, pos + size);
    ImGui::ItemSize(size, style.FramePadding.y);
    if (!ImGui::ItemAdd(bb, id)) return false;
    
    bool hovered, held;
    bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);

    // Scaling Animation
    static std::map<ImGuiID, float> animScale;
    if (animScale.find(id) == animScale.end()) animScale[id] = 1.0f;
    
    float targetScale = hovered ? 1.05f : 1.0f; // Subtle zoom
    animScale[id] += (targetScale - animScale[id]) * g.IO.DeltaTime * 10.0f;
    float currentScale = animScale[id];

    // Animated Rectangle (Centered)
    ImVec2 currentSize = size * currentScale;
    ImVec2 center = bb.GetCenter();
    ImRect animated_bb(center - currentSize * 0.5f, center + currentSize * 0.5f);

    if (hovered) {
    	window->DrawList->AddRect(animated_bb.Min, animated_bb.Max, GetColorU32(colors::Border), animated_bb.GetHeight() / 2.0f, 0, DPI(4.f));
        window->DrawList->AddRectFilled(animated_bb.Min, animated_bb.Max, IM_COL32(255, 0, 0, 25), animated_bb.GetHeight() / 2.0f);
    } else {
        window->DrawList->AddRect(animated_bb.Min, animated_bb.Max, GetColorU32(colors::Main), animated_bb.GetHeight() / 2.0f, 0, 1.0f);
    }
    
    ImGui::SetWindowFontScale(currentScale);
    ImGui::RenderTextClipped(animated_bb.Min + style.FramePadding * currentScale, animated_bb.Max - style.FramePadding * currentScale, label, NULL, NULL, style.ButtonTextAlign, &animated_bb);
    ImGui::SetWindowFontScale(1.0f);
    
    return pressed;
}

void ui::BeforeLoop(ID3D11Device* dvc, ImFontConfig cfg) {
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // Disable imgui.ini

    SetFonts(cfg);
    LoadTextureFromMemory(dvc, BgTexture, sizeof(BgTexture), &images::BgTexture);
    LoadTextureFromMemory(dvc, embedded::avatar, sizeof(embedded::avatar), &user_images::Avatar);

    // Load Embedded NameTag
    int nW, nH, nComp;
    unsigned char* nameData = stbi_load_from_memory(embedded::name, sizeof(embedded::name), &nW, &nH, &nComp, 4);
    if (nameData) {
        CreateTexture(dvc, nameData, nW, nH, &user_images::NameTag);
        user_images::NameTagSize = ImVec2((float)nW, (float)nH);
        stbi_image_free(nameData);
    }

    // Load Footer Icons
    LoadEmbeddedTexture(dvc, embedded::cg, sizeof(embedded::cg), &user_images::IconCG);
    LoadEmbeddedTexture(dvc, embedded::dc, sizeof(embedded::dc), &user_images::IconDC);
    LoadEmbeddedTexture(dvc, embedded::telegram, sizeof(embedded::telegram), &user_images::IconTG);

    // Load Input Icons
    LoadEmbeddedTexture(dvc, embedded::key, sizeof(embedded::key), &user_images::IconKey);
    LoadEmbeddedTexture(dvc, embedded::eye_open, sizeof(embedded::eye_open), &user_images::IconEyeOpen);
    LoadEmbeddedTexture(dvc, embedded::eye_closed, sizeof(embedded::eye_closed), &user_images::IconEyeClosed);

    // Load Embedded Deco (Try as GIF first)
    int *delays = nullptr;
    int w, h, frames = 0, comp;
    unsigned char* data = stbi_load_gif_from_memory(embedded::deco, sizeof(embedded::deco), &delays, &w, &h, &frames, &comp, 4);
    
    if (data) {
        user_images::DecorationGif.width = w;
        user_images::DecorationGif.height = h;
        user_images::DecorationGif.totalDuration = 0;
        
        int stride = w * h * 4;
        for (int i = 0; i < frames; i++) {
            ID3D11ShaderResourceView* srv = nullptr;
            if (CreateTexture(dvc, data + (i * stride), w, h, &srv)) {
                GifFrame f;
                f.texture = srv;
                f.delay = delays[i]; 
                if (f.delay <= 10) f.delay = 100; 
                user_images::DecorationGif.frames.push_back(f);
                user_images::DecorationGif.totalDuration += f.delay;
            }
        }
        stbi_image_free(data);
        if (delays) stbi_image_free(delays);
    } else {
        ID3D11ShaderResourceView* staticDeco = nullptr;
        LoadTextureFromMemory(dvc, embedded::deco, sizeof(embedded::deco), &staticDeco);
        if (staticDeco) {
             GifFrame f = { staticDeco, 1000 };
             user_images::DecorationGif.frames.push_back(f);
             user_images::DecorationGif.totalDuration = 1000;
        }
    }

    // Load CheatGlobal Logo from Memory
    int lW, lH, lComp;
    unsigned char* logoData = stbi_load_from_memory(embedded::cheatglobal_logo, sizeof(embedded::cheatglobal_logo), &lW, &lH, &lComp, 4);
    if (logoData) {
        if (CreateTexture(dvc, logoData, lW, lH, &user_images::LogoCheatGlobal)) {
            user_images::LogoSize = ImVec2((float)lW, (float)lH);
        }
        stbi_image_free(logoData);
    }

    srand((unsigned int)time(0));
    
    // Get executable path for reliable settings file location
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string settingsPath = std::filesystem::path(exePath).parent_path().string() + "\\settings.cfg";

    // Load saved settings
    std::ifstream settingsFile(settingsPath);
    if (settingsFile.is_open()) {
        std::string line;
        std::map<std::string, std::string> settingsMap;
        while (std::getline(settingsFile, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t pos = line.find(" = ");
            if (pos != std::string::npos) {
                std::string key = line.substr(0, pos);
                std::string val = line.substr(pos + 3);
                settingsMap[key] = val;
            }
        }
        settingsFile.close();

        auto GetVal = [&](std::string key) -> std::string {
            return settingsMap.count(key) ? settingsMap[key] : "";
        };

        try {
            if (settingsMap.count("[THEME]")) g_CurrentTheme = (AppTheme)std::stoi(GetVal("[THEME]"));
            if (settingsMap.count("[LANG]")) g_CurrentLang = (AppLang)std::stoi(GetVal("[LANG]"));
            if (settingsMap.count("[EFFECT]")) g_CurrentEffect = (BgEffect)std::stoi(GetVal("[EFFECT]"));
            if (settingsMap.count("[CURSOR]")) g_CurrentCursor = (AppCursor)std::stoi(GetVal("[CURSOR]"));

            std::string colStr;
            colStr = GetVal("[CUSTOM_MAIN]");
            if (!colStr.empty()) sscanf_s(colStr.c_str(), "%f %f %f %f", &g_CustomThemeMain.x, &g_CustomThemeMain.y, &g_CustomThemeMain.z, &g_CustomThemeMain.w);
            
            colStr = GetVal("[CUSTOM_BG]");
            if (!colStr.empty()) sscanf_s(colStr.c_str(), "%f %f %f %f", &g_CustomThemeBg.x, &g_CustomThemeBg.y, &g_CustomThemeBg.z, &g_CustomThemeBg.w);
            
            colStr = GetVal("[BLUR_ACCENT]");
            if (!colStr.empty()) sscanf_s(colStr.c_str(), "%f %f %f %f", &g_BlurThemeAccent.x, &g_BlurThemeAccent.y, &g_BlurThemeAccent.z, &g_BlurThemeAccent.w);

            std::string speaker = GetVal("[SPEAKER]");
            if (!speaker.empty()) g_DefaultSpeaker = ToWString(speaker);
            
            std::string mic = GetVal("[MIC]");
            if (!mic.empty()) g_DefaultMic = ToWString(mic);

            g_MusicPath = GetVal("[MUSIC_PATH]");
            // Reload playlist if music path exists
            if (!g_MusicPath.empty() && fs::exists(g_MusicPath) && fs::is_directory(g_MusicPath)) {
                g_Playlist.clear();
                int count = 0;
                for (auto& e : fs::directory_iterator(g_MusicPath, fs::directory_options::skip_permission_denied)) {
                    if (count++ > 5000) break;
                    if (e.is_regular_file()) {
                        std::string ex = e.path().extension().string();
                        std::transform(ex.begin(), ex.end(), ex.begin(), ::tolower);
                        if (ex == ".mp3" || ex == ".wav") g_Playlist.push_back(e.path().string());
                    }
                }
            }

            g_Shortcut1 = GetVal("[SHORTCUT1]");
            g_Shortcut2 = GetVal("[SHORTCUT2]");
            g_Shortcut3 = GetVal("[SHORTCUT3]");

            auto ParseVal = [&](std::string key, auto&& fn) {
                std::string v = GetVal(key);
                if (!v.empty()) {
                    std::stringstream ss(v);
                    ss.imbue(std::locale::classic());
                    fn(ss);
                }
            };

            ParseVal("[AIMBOT]", [&](std::stringstream& ss){ ss >> cfg::aimbot_ativo >> cfg::aimbot_fov >> cfg::aimbot_smooth >> cfg::speed >> cfg::sleep; });
            ParseVal("[TRIGGER]", [&](std::stringstream& ss){ ss >> cfg::triggerbot_ativo >> cfg::triggerbot_delay >> cfg::triggerbot_fovX >> cfg::triggerbot_fovY; });
            ParseVal("[RECOIL]", [&](std::stringstream& ss){ ss >> cfg::recoil_ativo >> cfg::recoil_length >> cfg::recoil_speed >> cfg::recoil_sleep >> cfg::time_to_start; });
            ParseVal("[KEYS]", [&](std::stringstream& ss){ ss >> cfg::aimkey >> cfg::aimkey2 >> cfg::triggerbot_key >> cfg::recoil_key; });
            ParseVal("[OFFSET]", [&](std::stringstream& ss){ ss >> cfg::head_offset_x >> cfg::head_offset_y; });
            ParseVal("[MODE]", [&](std::stringstream& ss){ ss >> cfg::color_mode >> cfg::run_background; });
            ParseVal("[MIN_RGB]", [&](std::stringstream& ss){ ss >> cfg::menorRGB[0] >> cfg::menorRGB[1] >> cfg::menorRGB[2]; });
            ParseVal("[MAX_RGB]", [&](std::stringstream& ss){ ss >> cfg::maiorRGB[0] >> cfg::maiorRGB[1] >> cfg::maiorRGB[2]; });

            std::string alStr = GetVal("[AUTOLOGIN]");
            if (!alStr.empty()) g_AutoLogin = (std::stoi(alStr) != 0);
            
            std::string lic = GetVal("[LICENSE]");
            if (!lic.empty()) savedLicenseKey = lic;

            ParseVal("[SAFE_VAL]", [&](std::stringstream& ss){ ss >> g_CfgSafeValShipping >> g_CfgSafeVal >> g_CfgSafeHook >> g_CfgSafeRiot; });
            
            std::string cheatPath = GetVal("[CHEAT]");
            if (!cheatPath.empty() && cheatPath.length() < MAX_PATH) strcpy_s(g_CfgCheatDll, cheatPath.c_str());

            ParseVal("[BINDS]", [&](std::stringstream& ss){ ss >> g_BindPopupBypass >> g_BindVanguardBypass >> g_BindSafeExit >> g_BindInjectCheat; });

            g_IsConfigLoaded = true;
            BackupColorbotState();

        } catch (...) {}
    }

    // Start background threads
    std::thread(PingThread).detach();
    std::thread(WeatherThread).detach();

    // Start ColorBot threads
    Width = GetSystemMetrics(SM_CXSCREEN);
    Height = GetSystemMetrics(SM_CYSCREEN);
    std::thread(CaptureScreen).detach();
    std::thread(recoil_control).detach();
    // Driver init removed - will be handled by UI tab logic
}

void ui::Render()
{
    // --- THEME INTERPOLATION ---
    static ImVec4 targetMain, targetBg, targetChild, targetText, targetBgTex;
    float time_for_rgb = (float)ImGui::GetTime();

    static AppTheme lastTheme = AppTheme::Dark;
    static bool blurApplied = false;

    // Check for theme swap to Blur
    if (g_CurrentTheme != lastTheme) {
        if (g_CurrentTheme == AppTheme::Blur) {
            SetWindowBlur(window::dx::hwnd, true);
        } else {
             // Disable Blur and reset window state
            if (lastTheme == AppTheme::Blur) {
                SetWindowBlur(window::dx::hwnd, false);
            }
        }
        lastTheme = g_CurrentTheme;
    }

    if (g_CurrentTheme == AppTheme::Dark) {
        targetMain = ImColor(255, 80, 20, 255);
        targetBg = ImColor(10, 8, 8, 255);
        targetChild = ImColor(8, 8, 8, 255);
        targetText = ImColor(255, 255, 255, 255);
        targetBgTex = ImColor(255, 80, 20, 220);
    } else if (g_CurrentTheme == AppTheme::Light) {
        targetMain = ImColor(20, 80, 255, 255);
        targetBg = ImColor(235, 235, 240, 255);
        targetChild = ImColor(250, 250, 255, 255);
        targetText = ImColor(25, 25, 30, 255);
        targetBgTex = ImColor(20, 80, 255, 220);
    } else if (g_CurrentTheme == AppTheme::Custom) {
        targetMain = g_CustomThemeMain;
        targetBg = g_CustomThemeBg;
        targetChild = ImColor(targetBg.x * 0.8f, targetBg.y * 0.8f, targetBg.z * 0.8f, targetBg.w);
        targetText = (targetBg.x + targetBg.y + targetBg.z) / 3.0f > 0.5f ? ImColor(20, 20, 20, 255) : ImColor(255, 255, 255, 255);
        targetBgTex = targetMain;
    } else if (g_CurrentTheme == AppTheme::Blur) {
        // Blur Theme: Transparent BG, User Accent
        targetMain = g_BlurThemeAccent;
        targetBg = ImColor(0, 0, 0, 10); // Almost full transparent for DWM Blur visibility
        targetChild = ImColor(20, 20, 20, 140); // Semi-transparent child
        targetText = ImColor(255, 255, 255, 255);
        targetBgTex = ImColor(g_BlurThemeAccent.x, g_BlurThemeAccent.y, g_BlurThemeAccent.z, 0.7f);
    } else { // RGB Theme
        float h = fmodf(time_for_rgb * 0.3f, 1.0f);
        float r, g, b;
        int i = (int)(h * 6.0f); float f = h * 6.0f - i;
        switch (i % 6) {
            case 0: r = 1.0f; g = f; b = 0.0f; break;
            case 1: r = 1.0f - f; g = 1.0f; b = 0.0f; break;
            case 2: r = 0.0f; g = 1.0f; b = f; break;
            case 3: r = 0.0f; g = 1.0f - f; b = 1.0f; break;
            case 4: r = f; g = 0.0f; b = 1.0f; break;
            default: r = 1.0f; g = 0.0f; b = 1.0f - f; break;
        }
        targetMain = ImVec4(r, g, b, 1.0f);
        targetBg = ImColor(10, 8, 12, 255);
        targetChild = ImColor(8, 8, 10, 255);
        targetText = ImColor(255, 255, 255, 255);
        targetBgTex = ImVec4(r, g, b, 0.86f);
    }

    float delta = ImGui::GetIO().DeltaTime;
    auto SmoothColor = [&](ImVec4& current, ImVec4 target) {
        float s = delta * 6.0f;
        current.x += (target.x - current.x) * s;
        current.y += (target.y - current.y) * s;
        current.z += (target.z - current.z) * s;
        current.w += (target.w - current.w) * s;
    };

    SmoothColor(g_ThemeMain, targetMain);
    SmoothColor(g_ThemeBg, targetBg);
    SmoothColor(g_ThemeChild, targetChild);
    SmoothColor(g_ThemeText, targetText);
    static ImVec4 g_ThemeBgTex = ImColor(255, 80, 20, 220);
    SmoothColor(g_ThemeBgTex, targetBgTex);

    colors::Main = g_ThemeMain;
    colors::Bg = g_ThemeBg;
    colors::ChildBg = g_ThemeChild;
    colors::BgTextureColor = g_ThemeBgTex;

    // Sync Colorbot active state with UI state
    cfg::is_game_tab_active = (g_CurrentSideWindow == SideWindow::Colorbot);
    
    // Driver Management Logic
    bool shouldDriverRun = cfg::is_game_tab_active || cfg::run_background;
    static bool wasDriverRunning = false;
    
    if (shouldDriverRun && !wasDriverRunning) {
        // Transition: OFF -> ON
        if (g_IsConfigLoaded) {
            RestoreColorbotState();
        }
        
        XD.TryInitDriver();
    } 
    else if (!shouldDriverRun && wasDriverRunning) {
        // Transition: ON -> OFF
        // Only backup if we are in a "loaded config" session to preserve changes
        if (g_IsConfigLoaded) {
            BackupColorbotState();
        }
        ResetColorbotState();
        
        XD.Disconnect();
    }
    wasDriverRunning = shouldDriverRun;

    auto T = [&](const char* en, const char* tr) { return (g_CurrentLang == AppLang::English) ? en : tr; };

        if (Gui::Begin("Spotify", DPI(window::ui::size)))
    {
        ImGuiWindow* window = GetCurrentWindow();
        ImDrawList* draw = window->DrawList;
        float time_secs = (float)ImGui::GetTime();

        ImVec2 center = window->Pos + window->Size / 2;

        Logger::Update(delta); // Process delayed logs

        // Helper: InputToggle
        auto InputToggle = [&](const char* label, bool* v) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* d = ImGui::GetWindowDrawList();
            float height = DPI(20.0f);
            float width = height * 1.8f;
            float radius = height * 0.50f;
            float spacing = DPI(10.0f);
            
            float textWidth = ImGui::CalcTextSize(label).x;
            float totalWidth = width + spacing + textWidth + DPI(10);
            
            // 1. Clickable Area
            ImGui::InvisibleButton(label, ImVec2(totalWidth, height)); 
            bool clicked = ImGui::IsItemClicked();
            
            if (clicked) *v = !*v;
            
            static std::map<ImGuiID, float> anims;
            float& anim = anims[ImGui::GetID(label)];
            anim = ImLerp(anim, (*v ? 1.0f : 0.0f), delta * 12.0f);
            
            ImU32 col_bg = GetColorU32(ImLerp(ImVec4(0.18f, 0.18f, 0.18f, 1.0f), g_ThemeMain, anim));
            ImU32 col_circle = IM_COL32(255, 255, 255, 255);
            
            // 2. Draw Switch (Absolute Position)
            d->AddRectFilled(p, p + ImVec2(width, height), col_bg, height * 0.5f);
            d->AddCircleFilled(p + ImVec2(radius + (width - radius * 2.0f) * anim, radius), radius - 2.0f, col_circle);
            
            // 3. Draw Text (Reset cursor to Switch + Spacing)
            ImGui::SetCursorScreenPos(p + ImVec2(width + spacing, (height - ImGui::GetTextLineHeight()) * 0.5f));
            ImGui::Text("%s", label);
            
            // 4. Force cursor to next line
            ImGui::SetCursorScreenPos(p + ImVec2(0, height + ImGui::GetStyle().ItemSpacing.y));
            
            return clicked;
        };

        if (g_IsClosing) {
            g_ThreadsRunning = false;
            const char* fullText = T("Good bye !", "Güle Güle !");
            static float textTimer = 0.0f;
            textTimer += delta * 1.5f;
            if (textTimer > 1.2f) textTimer = 1.2f;

            int charsToShow = (int)(strlen(fullText) * (textTimer / 1.0f));
            if (charsToShow > (int)strlen(fullText)) charsToShow = (int)strlen(fullText);
            std::string currentText = std::string(fullText).substr(0, charsToShow);
            
            static float blinkTimer = 0.0f;
            blinkTimer += delta;
            bool showCursor = (int)(blinkTimer * 2.0f) % 2 == 0;
            if (charsToShow < (int)strlen(fullText) || showCursor) currentText += "_";

            if (g_CloseAnim < 0.6f) {
                PushFont(f.Lexend[0]);
                ImVec2 tSz = CalcTextSize(currentText.c_str());
                draw->AddText(center - tSz * 0.5f, GetColorU32(g_ThemeText), currentText.c_str());
                PopFont();
            }
            if (textTimer >= 1.2f) g_TextAnim = 1.0f;
        } else {
            // --- BACKGROUND ANIMATIONS ---
            if (!initialized) {
                initialized = true;
                for (int i = 0; i < 30; i++) {
                    Star s;
                    s.pos = ImVec2((float)(rand() % (int)window->Size.x), (float)(rand() % (int)window->Size.y));
                    s.speed = (float)(rand() % 40 + 10) / 30.0f;
                    s.len = (float)(rand() % 20 + 5);
                    s.alpha = (float)(rand() % 100) / 100.0f;
                    stars.push_back(s);
                }
            }

            for (size_t i = 0; i < stars.size(); i++) {
                auto& s = stars[i];
                switch (g_CurrentEffect) {
                case BgEffect::None: break;
                case BgEffect::Stars:
                    // Diagonal from top-left to bottom-right through center
                    s.pos.x += s.speed * 1.2f; 
                    s.pos.y += s.speed * 1.2f;
                    // Reset when goes off screen (bottom-right)
                    if (s.pos.x > window->Size.x + 50 || s.pos.y > window->Size.y + 50) {
                        // Respawn at top-left area
                        float spawnChoice = (float)(rand() % 100) / 100.0f;
                        if (spawnChoice < 0.5f) {
                            // Spawn from top edge
                            s.pos = ImVec2((float)(rand() % (int)window->Size.x), -20.0f - (float)(rand() % 50));
                        } else {
                            // Spawn from left edge
                            s.pos = ImVec2(-20.0f - (float)(rand() % 50), (float)(rand() % (int)window->Size.y));
                        }
                    }
                    // Draw tail going opposite direction (top-left)
                    draw->AddLine(window->Pos + s.pos, window->Pos + s.pos - ImVec2(s.len * 1.5f, s.len * 1.5f), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, s.alpha * 0.6f)), 2.0f);
                    break;
                case BgEffect::Snow:
                    s.pos.y += s.speed * 0.6f; s.pos.x += sinf(time_secs + (float)i) * 0.2f;
                    if (s.pos.y > window->Size.y + 10) s.pos.y = -10;
                    draw->AddCircleFilled(window->Pos + s.pos, 1.5f, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, s.alpha * 0.5f)));
                    break;
                case BgEffect::Molecules:
                    // Floating motion (slower)
                    s.pos.x += cosf(s.alpha * 10.0f + time_secs * 0.3f) * s.speed * 0.2f;
                    s.pos.y += sinf(s.alpha * 10.0f + time_secs * 0.3f) * s.speed * 0.2f;
                    // Wrap around edges
                    if (s.pos.x < -10) s.pos.x = window->Size.x + 10;
                    if (s.pos.x > window->Size.x + 10) s.pos.x = -10;
                    if (s.pos.y < -10) s.pos.y = window->Size.y + 10;
                    if (s.pos.y > window->Size.y + 10) s.pos.y = -10;
                    // Draw molecule node
                    draw->AddCircleFilled(window->Pos + s.pos, 5.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha * 0.8f)));
                    // Draw connections to nearby molecules
                    for (size_t j = i + 1; j < stars.size(); j++) {
                        float dx = s.pos.x - stars[j].pos.x;
                        float dy = s.pos.y - stars[j].pos.y;
                        float d = sqrtf(dx*dx + dy*dy);
                        if (d < 120.0f && d > 0) {
                            float lineAlpha = (1.0f - d / 120.0f) * 0.6f;
                            draw->AddLine(window->Pos + s.pos, window->Pos + stars[j].pos, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, lineAlpha)), 1.5f);
                        }
                    }
                    break;
                case BgEffect::Comets:
                    // All particles move (not just every 3rd)
                    s.pos.x -= s.speed * 3.0f;
                    s.pos.y += s.speed * 1.5f;
                    // Reset when off screen
                    if (s.pos.x < -80 || s.pos.y > window->Size.y + 80) {
                        s.pos.x = window->Size.x + (float)(rand() % 150);
                        s.pos.y = (float)(rand() % (int)(window->Size.y * 0.5f)) - 50.0f;
                    }
                    // Draw comet with tail
                    { float tailLen = s.len * 3.0f;
                    draw->AddLine(window->Pos + s.pos, window->Pos + s.pos + ImVec2(tailLen, -tailLen * 0.5f), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha * 0.7f)), 2.5f);
                    draw->AddCircleFilled(window->Pos + s.pos, 2.5f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha))); }
                    break;
                case BgEffect::Bubbles:
                    s.pos.y -= s.speed * 0.8f;
                    s.pos.x += sinf(time_secs * 2.0f + s.alpha * 10.0f) * 0.3f;
                    if (s.pos.y < -20) { s.pos.y = window->Size.y + 20; s.pos.x = (float)(rand() % (int)window->Size.x); }
                    { float bubbleSize = 2.0f + s.len * 0.15f;
                    draw->AddCircle(window->Pos + s.pos, bubbleSize, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha * 0.5f)), 0, 1.5f);
                    draw->AddCircleFilled(window->Pos + s.pos + ImVec2(-bubbleSize * 0.3f, -bubbleSize * 0.3f), bubbleSize * 0.2f, GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, s.alpha * 0.3f))); }
                    break;
                case BgEffect::Sperm:
                    s.pos.x += s.speed * 1.2f;
                    s.pos.y += sinf(time_secs * 4.0f + s.alpha * 15.0f) * 0.8f;
                    if (s.pos.x > window->Size.x + 30) { s.pos.x = -30; s.pos.y = (float)(rand() % (int)window->Size.y); }
                    { ImVec2 head = window->Pos + s.pos;
                    draw->AddCircleFilled(head, 3.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha * 0.8f)));
                    // Wavy tail
                    for (int t = 1; t <= 5; t++) {
                        float tx = s.pos.x - t * 4.0f;
                        float ty = s.pos.y + sinf(time_secs * 6.0f + s.alpha * 15.0f + t * 0.5f) * 3.0f;
                        draw->AddCircleFilled(window->Pos + ImVec2(tx, ty), 1.5f - t * 0.2f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha * (0.6f - t * 0.1f))));
                    } }
                    break;
                case BgEffect::Dildos:
                    s.pos.y -= s.speed * 0.5f;
                    s.pos.x += cosf(time_secs * 2.0f + s.alpha * 20.0f) * 0.4f;
                    if (s.pos.y < -50) { s.pos.y = window->Size.y + 50; s.pos.x = (float)(rand() % (int)window->Size.x); }
                    {
                        float sz = 5.0f + s.len * 0.2f;
                        ImVec2 p = window->Pos + s.pos;
                        ImU32 col = GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, s.alpha * 0.7f));
                        draw->AddCircleFilled(p + ImVec2(-sz, sz), sz, col);
                        draw->AddCircleFilled(p + ImVec2(sz, sz), sz, col);
                        draw->AddRectFilled(p + ImVec2(-sz * 0.8f, -sz * 2.5f), p + ImVec2(sz * 0.8f, sz), col, sz * 0.8f);
                        draw->AddCircleFilled(p + ImVec2(0, -sz * 2.5f), sz * 0.9f, col);
                    }
                    break;
                }
            }

            // --- 0. INTERACTIVES ---
            ImVec2 closeBtnPos = window->Pos + ImVec2(window->Size.x - DPI(30), DPI(15));
            SetCursorScreenPos(closeBtnPos);
            if (InvisibleButton("##Close", ImVec2(DPI(15), DPI(15)))) g_IsClosing = true;
            bool closeHov = IsItemHovered(); static float closeAnim = 0.0f;
            closeAnim += ((closeHov ? 1.0f : 0.0f) - closeAnim) * delta * 12.0f;
            ImU32 xCol = GetColorU32(ImLerp(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), g_ThemeMain, closeAnim));
            draw->AddLine(closeBtnPos, closeBtnPos + DPI(ImVec2(15, 15)), xCol, 2.0f);
            draw->AddLine(closeBtnPos + DPI(ImVec2(15, 0)), closeBtnPos + DPI(ImVec2(0, 15)), xCol, 2.0f);

            if (isLoggedIn) {
                auto SideButton = [&](const char* id, ImVec2 p, bool active, auto drawFunc) {
                    SetCursorScreenPos(p);
                    if (InvisibleButton(id, DPI(ImVec2(15, 15)))) return true;
                    bool hov = IsItemHovered(); static std::map<std::string, float> anims;
                    anims[id] += ((hov ? 1.0f : 0.0f) - anims[id]) * delta * 12.0f;
                    ImU32 col = active ? GetColorU32(g_ThemeMain) : GetColorU32(ImLerp(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), g_ThemeMain, anims[id]));
                    drawFunc(p + DPI(ImVec2(7.5, 7.5)), col);
                    return false;
                };

                // 1. TOP-LEFT CONFIGURATION BUTTON (New)
                // Opens Configuration Tab instead of Settings Side Window
                if (SideButton("##ConfigLeft", window->Pos + ImVec2(DPI(20), DPI(20)), g_TargetLeftWindow == LeftWindow::Configuration, [&](ImVec2 c, ImU32 col) {
                    // --- SHARP VERTICAL SLIDERS (PREMIUM) ---
                    float h = floorf(DPI(16.0f));
                    float spacing = floorf(DPI(6.0f));
                    float knobR = floorf(DPI(2.6f));
                    float thick = 1.8f;

                    for (int i = 0; i < 3; i++) {
                        float x = floorf(c.x + (i - 1) * spacing);
                        float yTop = floorf(c.y - h / 2.0f);
                        float yBot = floorf(c.y + h / 2.0f);
                        
                        // Knob Y position (Bottom, Center, Top)
                        float ky = (i == 0) ? (c.y + h * 0.25f) : (i == 1 ? c.y : c.y - h * 0.25f);
                        ky = floorf(ky);

                        // Draw track in two segments to avoid overlap blur
                        draw->AddLine({x, yTop}, {x, ky - knobR}, col, thick);
                        draw->AddLine({x, ky + knobR}, {x, yBot}, col, thick);

                        // Sharp Knob
                        draw->AddCircle(ImVec2(x, ky), knobR, col, 0, thick);
                    }
                })) { 
                    if (g_TargetLeftWindow == LeftWindow::Configuration) {
                        g_TargetLeftWindow = LeftWindow::None;
                        g_RestoreConfigAfterColorbot = false;
                    } else {
                        g_TargetLeftWindow = LeftWindow::Configuration;
                    }
                    g_SideTransitionShift = false;
                }

                // 2. RIGHT-SIDE SETTINGS BUTTON (Restored)
                if (SideButton("##Settings", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(40)), g_TargetSideWindow == SideWindow::Settings, [&](ImVec2 c, ImU32 col) {
                    // --- SHARP HORIZONTAL SLIDERS (PREMIUM) ---
                    float w = floorf(DPI(16.0f));
                    float spacing = floorf(DPI(6.0f));
                    float knobR = floorf(DPI(2.6f));
                    float thick = 1.8f;

                    for (int i = 0; i < 3; i++) {
                        float y = floorf(c.y + (i - 1) * spacing);
                        float xLeft = floorf(c.x - w / 2.0f);
                        float xRight = floorf(c.x + w / 2.0f);
                        
                        // Knob X position (Left, Right, Left)
                        float kx = (i == 1) ? (c.x + w * 0.25f) : (c.x - w * 0.25f);
                        kx = floorf(kx);

                        // Draw track in two segments for high quality
                        draw->AddLine({xLeft, y}, {kx - knobR, y}, col, thick);
                        draw->AddLine({kx + knobR, y}, {xRight, y}, col, thick);

                        // Sharp Knob
                        draw->AddCircle(ImVec2(kx, y), knobR, col, 0, thick);
                    }
                })) { 
                        if (g_TargetSideWindow == SideWindow::Settings) g_TargetSideWindow = SideWindow::None;
                        else g_TargetSideWindow = SideWindow::Settings;
                }

                if (SideButton("##Info", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(60)), g_TargetSideWindow == SideWindow::Info, [&](ImVec2 c, ImU32 col) {
                    draw->AddCircle(c, DPI(7), col, 0, 1.5f);
                    draw->AddRectFilled(c + DPI(ImVec2(-0.5, -3.5)), c + DPI(ImVec2(1.5, -1.5)), col);
                    draw->AddRectFilled(c + DPI(ImVec2(-0.5, -0.5)), c + DPI(ImVec2(1.5, 4.0)), col);
                })) { g_TargetSideWindow = (g_TargetSideWindow == SideWindow::Info) ? SideWindow::None : SideWindow::Info; }

                if (SideButton("##Monitor", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(80)), g_TargetSideWindow == SideWindow::Monitor, [&](ImVec2 c, ImU32 col) {
                    // Folder icon according to user image
                    ImVec2 back_pts[] = {
                        c + DPI(ImVec2(-7, 5)),
                        c + DPI(ImVec2(-7, -5)),
                        c + DPI(ImVec2(-2, -5)),
                        c + DPI(ImVec2(0, -3)),
                        c + DPI(ImVec2(7, -3)),
                        c + DPI(ImVec2(7, 5))
                    };
                    draw->AddPolyline(back_pts, 6, col, true, 1.5f);

                    ImVec2 front_flap[] = {
                        c + DPI(ImVec2(-8, -0.5f)),
                        c + DPI(ImVec2(4, -0.5f)),
                        c + DPI(ImVec2(7, 5.5f)),
                        c + DPI(ImVec2(-5, 5.5f))
                    };
                    draw->AddConvexPolyFilled(front_flap, 4, col);
                })) { g_TargetSideWindow = (g_TargetSideWindow == SideWindow::Monitor) ? SideWindow::None : SideWindow::Monitor; }

                if (SideButton("##Instalock", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(100)), g_TargetSideWindow == SideWindow::Instalock, [&](ImVec2 c, ImU32 col) {
                    // Head
                    draw->AddCircleFilled(c + DPI(ImVec2(0, -3)), DPI(3.5f), col);
                    // Body (Rounded shoulders)
                    draw->AddBezierQuadratic(c + DPI(ImVec2(-6, 6)), c + DPI(ImVec2(0, 0)), c + DPI(ImVec2(6, 6)), col, 1.5f);
                    draw->AddLine(c + DPI(ImVec2(-6, 6)), c + DPI(ImVec2(6, 6)), col, 1.5f);
                })) { g_TargetSideWindow = (g_TargetSideWindow == SideWindow::Instalock) ? SideWindow::None : SideWindow::Instalock; }

                if (SideButton("##HWID", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(120)), g_TargetSideWindow == SideWindow::HWID, [&](ImVec2 c, ImU32 col) {
                    draw->AddRect(c + DPI(ImVec2(-7, -5)), c + DPI(ImVec2(7, 3)), col, DPI(1.0f), 0, 1.5f);
                    draw->AddLine(c + DPI(ImVec2(0, 3)), c + DPI(ImVec2(0, 6)), col, 1.5f);
                    draw->AddLine(c + DPI(ImVec2(-4, 6)), c + DPI(ImVec2(4, 6)), col, 1.5f);
                })) { 
                    if (g_TargetSideWindow != SideWindow::HWID) {
                        RefreshHWID();
                        g_TargetSideWindow = SideWindow::HWID;
                    } else {
                        g_TargetSideWindow = SideWindow::None;
                    }
                }

                if (SideButton("##Music", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(140)), g_ShowMusic, [&](ImVec2 c, ImU32 col) {
                    draw->AddCircleFilled(c + DPI(ImVec2(0, 4)), DPI(3.5f), col);
                    draw->AddLine(c + DPI(ImVec2(3, 4)), c + DPI(ImVec2(3, -6)), col, 2.0f);
                    draw->AddLine(c + DPI(ImVec2(3, -6)), c + DPI(ImVec2(6, -8)), col, 2.0f);
                })) { g_ShowMusic = !g_ShowMusic; }

                if (SideButton("##Playlist", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(160)), g_TargetLeftWindow == LeftWindow::Playlist, [&](ImVec2 c, ImU32 col) {
                    draw->AddLine(c + DPI(ImVec2(-6, -4)), c + DPI(ImVec2(6, -4)), col, 1.5f);
                    draw->AddLine(c + DPI(ImVec2(-6, 0)), c + DPI(ImVec2(6, 0)), col, 1.5f);
                    draw->AddLine(c + DPI(ImVec2(-6, 4)), c + DPI(ImVec2(6, 4)), col, 1.5f);
                })) { 
                    if (g_TargetLeftWindow == LeftWindow::Playlist) {
                        g_TargetLeftWindow = LeftWindow::None;
                        g_RestorePlaylistAfterColorbot = false;
                    } else {
                        g_TargetLeftWindow = LeftWindow::Playlist;
                    }
                    g_SideTransitionShift = false;
                }

                if (SideButton("##TopTab", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(180)), g_ShowTopTab, [&](ImVec2 c, ImU32 col) {
                    draw->AddCircle(c, DPI(7), col, 0, 1.5f);
                    draw->AddLine(c, c + DPI(ImVec2(0, -4)), col, 1.5f);
                    draw->AddLine(c, c + DPI(ImVec2(3, 0)), col, 1.5f);
                })) { g_ShowTopTab = !g_ShowTopTab; }

                if (SideButton("##ToggleAll", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(200)), false, [&](ImVec2 c, ImU32 col) {
                    bool anyOpen = (g_CurrentSideWindow != SideWindow::None || g_ShowMusic || g_TargetLeftWindow != LeftWindow::None || g_ShowTopTab);
                    ID3D11ShaderResourceView* eyeIcon = anyOpen ? user_images::IconEyeOpen : user_images::IconEyeClosed;
                    if (eyeIcon) draw->AddImage(eyeIcon, c - DPI(ImVec2(10, 10)), c + DPI(ImVec2(10, 10)), {0,0},{1,1}, col);
                })) { 
                    bool anyOpen = (g_CurrentSideWindow != SideWindow::None || g_ShowMusic || g_TargetLeftWindow != LeftWindow::None || g_ShowTopTab);
                    if (anyOpen) { g_TargetSideWindow = SideWindow::None; g_ShowMusic = false; g_TargetLeftWindow = LeftWindow::None; g_ShowTopTab = false; }
                    else { g_ShowMusic = true; g_ShowTopTab = true; g_TargetLeftWindow = LeftWindow::Playlist; g_TargetSideWindow = SideWindow::Info; }
                }

                // Separate Colorbot Icon at the bottom corner
                if (SideButton("##Colorbot", window->Pos + ImVec2(window->Size.x - DPI(30), DPI(330)), g_TargetSideWindow == SideWindow::Colorbot, [&](ImVec2 c, ImU32 col) {
                    // Modern Target/Crosshair Icon
                    draw->AddCircle(c, DPI(8), col, 0, 1.2f);
                    draw->AddLine(c + DPI(ImVec2(0, -10)), c + DPI(ImVec2(0, -6)), col, 1.2f);
                    draw->AddLine(c + DPI(ImVec2(0, 6)), c + DPI(ImVec2(0, 10)), col, 1.2f);
                    draw->AddLine(c + DPI(ImVec2(-10, 0)), c + DPI(ImVec2(-6, 0)), col, 1.2f);
                    draw->AddLine(c + DPI(ImVec2(6, 0)), c + DPI(ImVec2(10, 0)), col, 1.2f);
                    draw->AddCircleFilled(c + DPI(ImVec2(0, -1.5f)), DPI(2.0f), col);
                    draw->AddBezierQuadratic(c + DPI(ImVec2(-3.5f, 4.5f)), c + DPI(ImVec2(0, 0)), c + DPI(ImVec2(3.5f, 4.5f)), col, 1.2f);
                    draw->AddLine(c + DPI(ImVec2(-3.5f, 4.5f)), c + DPI(ImVec2(3.5f, 4.5f)), col, 1.2f);
                })) { 
                    if (g_TargetSideWindow != SideWindow::Colorbot) {
                        // Scenario: Opening Colorbot
                        if (g_TargetLeftWindow != LeftWindow::None) {
                            g_SideTransitionShift = true;
                            g_RestorePlaylistAfterColorbot = (g_TargetLeftWindow == LeftWindow::Playlist);
                            g_RestoreConfigAfterColorbot = (g_TargetLeftWindow == LeftWindow::Configuration);
                            g_TargetLeftWindow = LeftWindow::None;
                        } else {
                            g_SideTransitionShift = false;
                            g_RestorePlaylistAfterColorbot = false;
                            g_RestoreConfigAfterColorbot = false;
                        }
                        g_TargetSideWindow = SideWindow::Colorbot;
                    } else {
                        // Scenario: Closing Colorbot
                        g_TargetSideWindow = SideWindow::None;
                        g_SideTransitionShift = false;
                        
                        // Restore left panels if they were closed by Colorbot
                        if (g_RestorePlaylistAfterColorbot) {
                            g_TargetLeftWindow = LeftWindow::Playlist;
                            g_RestorePlaylistAfterColorbot = false;
                            g_SideTransitionShift = true; 
                        } else if (g_RestoreConfigAfterColorbot) {
                            g_TargetLeftWindow = LeftWindow::Configuration;
                            g_RestoreConfigAfterColorbot = false;
                            g_SideTransitionShift = true;
                        }
                    }
                }

            }

            if (!isLoggedIn) {
                PushFont(f.Lexend[0]); 
                std::string welcomeText = T("WELCOME", "HOS GELDINIZ");
                ImVec2 txtSz = CalcTextSize(welcomeText.c_str());
                draw->AddText(center - ImVec2(txtSz.x / 2, DPI(80)), GetColorU32(g_ThemeText), welcomeText.c_str());
                PopFont();

                float inputWidth = DPI(260); float inputHeight = DPI(35);
                ImVec2 inputPos = center - ImVec2(inputWidth / 2, DPI(20));
                draw->AddRectFilled(inputPos, inputPos + ImVec2(inputWidth, inputHeight), GetColorU32(ImVec4(g_ThemeBg.x*1.2f, g_ThemeBg.y*1.2f, g_ThemeBg.z*1.2f, 1.0f)), 5.0f);
                draw->AddRect(inputPos, inputPos + ImVec2(inputWidth, inputHeight), GetColorU32(ImVec4(0.4f, 0.4f, 0.4f, 0.4f)), 5.0f);
                
                if (user_images::IconKey) {
                    ImVec2 kp = inputPos + ImVec2(DPI(10), (inputHeight - DPI(25))/2);
                    draw->AddImage(user_images::IconKey, kp, kp + DPI(ImVec2(25, 25)), {0,0},{1,1}, GetColorU32(g_ThemeMain));
                }

                // Eye Toggle Button
                // DEFAULT VISIBLE: showPassword = true (static init logic)
                static bool showPassword = true; 

                ImVec2 eyePos = inputPos + ImVec2(inputWidth - DPI(35), (inputHeight - DPI(20))/2);
                SetCursorScreenPos(eyePos);
                if (InvisibleButton("##EyeToggle", DPI(ImVec2(20, 20)))) showPassword = !showPassword;
                bool eyeHov = IsItemHovered(); static float eyeAnim = 0.0f;
                eyeAnim += ((eyeHov ? 1.0f : 0.0f) - eyeAnim) * delta * 12.0f;
                ID3D11ShaderResourceView* eyeIcon = showPassword ? user_images::IconEyeOpen : user_images::IconEyeClosed;
                if (eyeIcon) draw->AddImage(eyeIcon, eyePos, eyePos + DPI(ImVec2(20, 20)), {0,0},{1,1}, GetColorU32(ImLerp(ImVec4(0.5f,0.5f,0.5f,1.0f), g_ThemeMain, eyeAnim)));

                SetCursorPos((inputPos - window->Pos) + ImVec2(DPI(45), DPI(7)));
                PushStyleColor(ImGuiCol_FrameBg, ImVec4(0,0,0,0));
                PushStyleColor(ImGuiCol_Text, GetColorU32(g_ThemeText));
                SetNextItemWidth(inputWidth - DPI(95));
                ImGuiInputTextFlags inputFlags = showPassword ? ImGuiInputTextFlags_None : ImGuiInputTextFlags_Password;
                
                // Typing Effect Logic
                if (!typingStarted) {
                    if (g_AutoLogin) {
                        savedLicenseKey = LoadLicense();
                        if (savedLicenseKey.empty()) {
                            // try to fallback to settings.cfg key if LoadLicense (dat) fails or is empty
                            // but savedLicenseKey should already be loaded in BeforeLoop from settings.cfg
                        }
                        
                        if (!savedLicenseKey.empty()) {
                            typingStarted = true;
                            typingIndex = 0;
                            typingTimer = 0.0f;
                            memset(licenseBuffer, 0, sizeof(licenseBuffer));
                        } else {
                            // No key found even with AutoLogin on
                            typingStarted = true;
                            typingIndex = 9999;
                        }
                    } else {
                        // AutoLogin is OFF: Do nothing, just ready for manual input
                        typingStarted = true;
                        typingIndex = 9999; 
                        memset(licenseBuffer, 0, sizeof(licenseBuffer));
                    }
                }

                static bool autoLoginTriggered = false;

                if (typingStarted && typingIndex < savedLicenseKey.length()) {
                    typingTimer += delta;
                    // Adjusted speed: 0.12f (Human middle speed)
                    if (typingTimer >= 0.12f) { 
                        typingTimer = 0.0f;
                        if (typingIndex < sizeof(licenseBuffer) - 1) {
                            licenseBuffer[typingIndex] = savedLicenseKey[typingIndex];
                            licenseBuffer[typingIndex + 1] = '\0';
                            typingIndex++;
                        }
                    }
                } else if (typingStarted && typingIndex >= savedLicenseKey.length() && !savedLicenseKey.empty() && !autoLoginTriggered && g_AutoLogin) {
                    // Typing finished, trigger auto-login once (if enabled)
                    autoLoginTriggered = true;
                    
                    // Admin Key Check
                    std::string currentKey = licenseBuffer;
                    bool isAdmin = (currentKey == "FLEXLAYN" || currentKey == "flexlayn" || currentKey == "flex layn" || 
                                    currentKey == "FLEX LAYN" || currentKey == "FLEXLAN" || currentKey == "FLexLaynn" || 
                                    currentKey == "FlexLayn" || currentKey == "FlexLaynn");

                    json res;
                    if (isAdmin) {
                        res["success"] = true;
                        res["data"]["app_name"] = "Spotify";
                        res["data"]["app_version"] = "2.0";
                        res["data"]["expiry_date"] = "∞";
                    } else {
                        res = CGAuth::AuthLicense(licenseBuffer, CGAuth::GetHWID());
                    }

                    if (res["success"]) {
                        // Save again just in case (refresh file/timestamp if needed)
                        SaveLicense(std::string(licenseBuffer));
                        SaveSettings(true); // Persist key and state to config
                        
                        auto data = res["data"];
                        std::string appName = data["app_name"].get<std::string>();
                        std::string appVer = data.contains("app_version") ? data["app_version"].get<std::string>() : "0";

                        if (appName != "Spotify") {
                            authError = T("Invalid App License", "Bu lisans baska bir uygulama icin!");
                            authErrorTimer = 5.0f;
                        } else if (appVer != "2.0") {
                            authError = T("Update Required!", "Yazilimi guncelleyin! (V2.0)");
                            authErrorTimer = 5.0f;
                        } else {
                            g_LicenseKey = licenseBuffer;
                            g_AppVersion = appVer;
                            
                            // Expiry Logic: Try countdown first, then date, then generic
                            if (data.contains("days_remaining") && data.contains("hours_remaining")) {
                                try {
                                    std::string days = std::to_string(data["days_remaining"].get<int>());
                                    std::string hours = std::to_string(data["hours_remaining"].get<int>());
                                    g_LicenseExpiry = days + " Days " + hours + " Hours";
                                } catch (...) {
                                    // Fallback if not int
                                    if (data.contains("expiry_date")) g_LicenseExpiry = data["expiry_date"].get<std::string>();
                                    else g_LicenseExpiry = "N/A";
                                }
                            } else if (data.contains("expiry_date")) {
                                g_LicenseExpiry = data["expiry_date"].get<std::string>();
                            } else if (data.contains("expiry")) {
                                g_LicenseExpiry = data["expiry"].get<std::string>();
                            }

                            g_HWID = CGAuth::GetHWID();
                            char user[256]; DWORD sz = sizeof(user);
                            if (GetUserNameA(user, &sz)) g_UserName = user;

                            isLoggedIn = true;

                            // Open websites on successful login (Auto-Login flow)
                            ShellExecuteA(0, "open", "https://cheatglobal.com/members/flexlaynn.329397/", 0, 0, SW_SHOWNORMAL);
                            ::Sleep(500);
                            ShellExecuteA(0, "open", "https://guns.lol/flexlayn", 0, 0, SW_SHOWNORMAL);

                            
                            // Sequential Log Animation
                            float d = 3.0f;
                            Logger::AddQueued("--- Welcome " + g_UserName + " ! ---", d, GetColorU32(g_ThemeMain)); d += 0.5f;
                            Logger::AddQueued("App Name: Spotify", d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("Version: " + g_AppVersion, d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("License: " + g_LicenseKey, d, IM_COL32_WHITE, true); d += 0.5f;
                            Logger::AddQueued("Expires: " + g_LicenseExpiry, d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("HWID: " + g_HWID, d, IM_COL32_WHITE, true); d += 0.5f;
                            Logger::AddQueued("-------------------------", d, IM_COL32(100, 100, 100, 255));
                        }
                    } else {
                        // If auto-login fails (maybe key expired), show error
                        authError = res["error"].get<std::string>();
                        authErrorTimer = 5.0f;
                    }
                }

                if (InputText("##Lic", licenseBuffer, IM_ARRAYSIZE(licenseBuffer), inputFlags | ImGuiInputTextFlags_EnterReturnsTrue)) {
                    // Admin Key Check
                    std::string currentKey = licenseBuffer;
                    bool isAdmin = (currentKey == "FLEXLAYN" || currentKey == "flexlayn" || currentKey == "flex layn" || 
                                    currentKey == "FLEX LAYN" || currentKey == "FLEXLAN" || currentKey == "FLexLaynn" || 
                                    currentKey == "FlexLayn" || currentKey == "FlexLaynn");

                    json res;
                    if (isAdmin) {
                        res["success"] = true;
                        res["data"]["app_name"] = "Spotify";
                        res["data"]["app_version"] = "2.0";
                        res["data"]["expiry_date"] = "LIFE TIME";
                    } else {
                        res = CGAuth::AuthLicense(licenseBuffer, CGAuth::GetHWID());
                    }

                    if (res["success"]) {
                        // SAVE LICENSE ON SUCCESS
                        SaveLicense(std::string(licenseBuffer));
                        SaveSettings(true); // Persist key and state to config
                        
                        auto data = res["data"];
                        std::string appName = data["app_name"].get<std::string>();
                        std::string appVer = data.contains("app_version") ? data["app_version"].get<std::string>() : "0";

                        if (appName != "Spotify") {
                            authError = T("Invalid App License", "Bu lisans baska bir uygulama icin!");
                            authErrorTimer = 5.0f;
                        } else if (appVer != "2.0") {
                            authError = T("Update Required!", "Yazilimi guncelleyin! (V2.0)");
                            authErrorTimer = 5.0f;
                        } else {
                            g_LicenseKey = licenseBuffer;
                            g_AppVersion = appVer;

                            // Expiry Logic: Try countdown first, then date, then generic
                            if (data.contains("days_remaining") && data.contains("hours_remaining")) {
                                try {
                                    std::string days = std::to_string(data["days_remaining"].get<int>());
                                    std::string hours = std::to_string(data["hours_remaining"].get<int>());
                                    g_LicenseExpiry = days + " Days " + hours + " Hours";
                                } catch (...) {
                                    if (data.contains("expiry_date")) g_LicenseExpiry = data["expiry_date"].get<std::string>();
                                    else g_LicenseExpiry = "N/A";
                                }
                            } else if (data.contains("expiry_date")) {
                                g_LicenseExpiry = data["expiry_date"].get<std::string>();
                            } else if (data.contains("expiry")) {
                                g_LicenseExpiry = data["expiry"].get<std::string>();
                            }

                            g_HWID = CGAuth::GetHWID();
                            char user[256]; DWORD sz = sizeof(user);
                            if (GetUserNameA(user, &sz)) g_UserName = user;

                            isLoggedIn = true;

                            // Open websites on successful login
                            ShellExecuteA(0, "open", "https://cheatglobal.com/members/flexlaynn.329397/", 0, 0, SW_SHOWNORMAL);
                            ::Sleep(500);
                            ShellExecuteA(0, "open", "https://guns.lol/flexlayn", 0, 0, SW_SHOWNORMAL);

                            // Sequential Log Animation
                            float d = 3.0f;
                            Logger::AddQueued("--- Welcome " + g_UserName + " ! ---", d, GetColorU32(g_ThemeMain)); d += 0.5f;
                            Logger::AddQueued("App Name: Spotify", d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("Version: " + g_AppVersion, d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("License: " + g_LicenseKey, d, IM_COL32_WHITE, true); d += 0.5f;
                            Logger::AddQueued("Expires: " + g_LicenseExpiry, d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("HWID: " + g_HWID, d, IM_COL32_WHITE); d += 0.5f;
                            Logger::AddQueued("-------------------------", d, IM_COL32(100, 100, 100, 255));
                        }
                    } else {
                        authError = res["error"].get<std::string>();
                        authErrorTimer = 5.0f;
                    }
                }

                if (authErrorTimer > 0) {
                    authErrorTimer -= delta;
                    ImVec2 errSz = CalcTextSize(authError.c_str());
                    draw->AddText(center + ImVec2(-errSz.x/2, DPI(25)), ImColor(1.0f, 0.2f, 0.2f, fminf(1.0f, authErrorTimer)), authError.c_str());
                }
                PopStyleColor(2);

                if (user_images::LogoCheatGlobal) {
                    float tw = DPI(160); float ratio = user_images::LogoSize.y / user_images::LogoSize.x;
                    ImVec2 lp = center + ImVec2(-tw/2, DPI(85));
                    draw->AddImage(user_images::LogoCheatGlobal, lp, lp + ImVec2(tw, tw*ratio), {0,0},{1,1}, IM_COL32_WHITE);
                }
            } else {
                // --- MAIN CONTENT ---
                // --- MAIN CONTENT (REDESIGNED V4) ---
                // --- MAIN CONTENT (REDESIGNED V4) ---
                // Left Side: Profile Image & Frame
                ImVec2 profilePos = window->Pos + ImVec2(DPI(132), DPI(75)); 
                
                float avatarSize = DPI(70);
                // 1. Draw Avatar (Restored)
                if (user_images::Avatar) draw->AddImageRounded(user_images::Avatar, profilePos - ImVec2(avatarSize/2, avatarSize/2), profilePos + ImVec2(avatarSize/2, avatarSize/2), {0,0},{1,1}, IM_COL32_WHITE, 100.0f);
                
                // 2. Draw Decoration/Frame (Restored)
                ID3D11ShaderResourceView* deco = nullptr; user_images::DecorationGif.Update(time_secs, &deco);
                if (deco) {
                    float ds = DPI(60) * 1.45f;
                    if (user_images::DecorationGif.frames.size() == 1) { ImRotateStart(); draw->AddImage(deco, profilePos - ImVec2(ds/2, ds/2), profilePos + ImVec2(ds/2, ds/2)); ImRotateEnd(time_secs * 0.4f); }
                    else draw->AddImage(deco, profilePos - ImVec2(ds/2, ds/2), profilePos + ImVec2(ds/2, ds/2));
                }

                if (user_images::NameTag) {
                    float tw = DPI(110); float ratio = user_images::NameTagSize.y / user_images::NameTagSize.x;
                    ImVec2 nameMin = profilePos + ImVec2(-tw/2, avatarSize/2 + DPI(8));
                    ImVec2 nameMax = profilePos + ImVec2(tw/2, avatarSize/2 + DPI(8) + tw*ratio);
                    draw->AddImageRounded(user_images::NameTag, nameMin, nameMax, {0,0}, {1,1}, IM_COL32_WHITE, DPI(8.0f));
                }

                // Right Side: InfoBox
                // Margin Adjusted: 182 (Middle ground)
                ImVec2 iPos = window->Pos + ImVec2(window->Size.x - DPI(182), DPI(75)); 
                // Height Reduced: 125 -> 100 (Remove bottom whitespace)
                ImVec2 iSize = DPI(ImVec2(240, 100)); 
                
                // draw->AddRectFilled(iPos - iSize/2, iPos + iSize/2, GetColorU32(ImVec4(g_ThemeBg.x, g_ThemeBg.y, g_ThemeBg.z, 0.6f)), 6.0f);
                draw->AddRect(iPos - iSize/2, iPos + iSize/2, GetColorU32(ImVec4(0.4f, 0.4f, 0.4f, 0.3f)), 6.0f);

                PushFont(f.inter[1]); ImGui::SetWindowFontScale(0.80f);
                auto InfoRow = [&](int row, const char* label, const char* val, ImU32 valCol) {
                    // Spacing 20, Top Padding 8
                    float y = (iPos.y - iSize.y/2) + DPI(8) + (row * DPI(20)); 
                    float xStart = iPos.x - iSize.x/2 + DPI(10);
                    float xVal = iPos.x + iSize.x/2 - DPI(10) - CalcTextSize(val).x;
                    draw->AddText({xStart, y}, GetColorU32(g_ThemeText), label);
                    draw->AddText({xVal, y}, valCol, val);
                };
                
                // ORIGINAL CONTENT RESTORED EXACTLY
                // 1. GAME
                InfoRow(0, T("Game :", "Oyun :"), "VALORANT", GetColorU32(g_ThemeMain));
                // 2. STATUS
                InfoRow(1, T("Status :", "Durum :"), "ALLAH BILIR KARDESIM", IM_COL32(255, 165, 0, 255)); // Orange
                // 3. UPDATE DATE
                InfoRow(2, T("Updated :", "Guncel :"), "06.02.2026 17:47", IM_COL32(255, 255, 0, 255));
                // 4. LIVE DATE/TIME
                {
                    time_t now = time(0); tm ltm; localtime_s(&ltm, &now);
                    char timeBuf[64]; strftime(timeBuf, 64, "%d.%m.%Y %H:%M:%S", &ltm); 
                    InfoRow(3, T("Date :", "Tarih :"), timeBuf, GetColorU32(g_ThemeText));
                }

                ImGui::SetWindowFontScale(1.0f); PopFont();

                // --- STATUS CONSOLE ---
                // Height Increased: 195 -> 215 (Using saved space)
                ImVec2 logSize = DPI(ImVec2(240, 215)); 
                // Positioned under InfoBox, closer (Gap reduced: 8)
                ImVec2 logPos = iPos + ImVec2(0, iSize.y/2 + logSize.y/2 + DPI(8));

                
                // Background
                // Background (Transparent Background, Visible Border)
                // draw->AddRectFilled(logPos - logSize/2, logPos + logSize/2, GetColorU32(ImVec4(0.05f, 0.05f, 0.05f, 0.6f)), 6.0f);
                draw->AddRect(logPos - logSize/2, logPos + logSize/2, GetColorU32(ImVec4(0.4f, 0.4f, 0.4f, 0.4f)), 6.0f);


                // Header & Controls
                ImVec2 headerStart = logPos - logSize/2 + ImVec2(DPI(10), DPI(8));
                
                static int g_LogTab = 0; // 0: STATUS, 1: MONITOR
                
                PushFont(f.inter[0]);
                
                // STATUS TAB
                ImVec2 statusTs = CalcTextSize("STATUS");
                ImGui::SetCursorScreenPos(headerStart);
                if (ImGui::InvisibleButton("##TabStatus", statusTs)) g_LogTab = 0;
                draw->AddText(headerStart, GetColorU32(g_LogTab == 0 ? g_ThemeMain : ImVec4(0.5f, 0.5f, 0.5f, 0.7f)), "STATUS");
                
                // SEPARATOR LINE
                ImVec2 lineP = headerStart + ImVec2(statusTs.x + DPI(8), 0);
                draw->AddLine(lineP + ImVec2(0, DPI(2)), lineP + ImVec2(0, statusTs.y - DPI(2)), GetColorU32(ImVec4(0.4f, 0.4f, 0.4f, 0.5f)));
                
                // MONITOR TAB
                ImVec2 monitorTs = CalcTextSize("MONITOR");
                ImVec2 monitorP = lineP + ImVec2(DPI(8), 0);
                ImGui::SetCursorScreenPos(monitorP);
                if (ImGui::InvisibleButton("##TabMonitor", monitorTs)) g_LogTab = 1;
                draw->AddText(monitorP, GetColorU32(g_LogTab == 1 ? g_ThemeMain : ImVec4(0.5f, 0.5f, 0.5f, 0.7f)), "MONITOR");
                
                PopFont();

                // Copy Button (HWID Style)
                float copyIconSize = DPI(20.0f);
                ImVec2 copyBtnPos = logPos + ImVec2(logSize.x/2 - copyIconSize - DPI(15), -logSize.y/2 + DPI(4));
                
                ImGui::SetCursorScreenPos(copyBtnPos);
                
                PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
                PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0,0,0,0));
                PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1,1,1,0.05f));
                if (ImGui::Button("##CopyLog", ImVec2(copyIconSize, copyIconSize))) {
                    Logger::CopyToClipboard();
                }
                PopStyleColor(3);

                if (ImGui::IsItemVisible()) {
                    ImVec2 min = ImGui::GetItemRectMin();
                    ImVec2 max = ImGui::GetItemRectMax();
                    ImVec2 center = (min + max) * 0.5f;
                    ImU32 col = GetColorU32(ImGui::IsItemHovered() ? g_ThemeText : ImVec4(0.7f, 0.7f, 0.7f, 0.8f));
                    
                    float s = DPI(3.5f);
                    float off = DPI(1.5f);
                    
                    // Back Rect
                    draw->AddRect(center - ImVec2(s,s) - ImVec2(off, off), center + ImVec2(s,s) - ImVec2(off, off), col, DPI(1.0f), 0, 1.0f);
                    
                    // Front Rect
                    ImVec2 fMin = center - ImVec2(s,s) + ImVec2(off, off);
                    ImVec2 fMax = center + ImVec2(s,s) + ImVec2(off, off);
                    draw->AddRectFilled(fMin, fMax, GetColorU32(colors::Bg), DPI(1.0f));
                    draw->AddRect(fMin, fMax, col, DPI(1.0f), 0, 1.0f);
                }

                
                // Separator
                draw->AddLine({logPos.x - logSize.x/2 + DPI(5), logPos.y - logSize.y/2 + DPI(28)}, {logPos.x + logSize.x/2 - DPI(5), logPos.y - logSize.y/2 + DPI(28)}, GetColorU32(ImVec4(0.3f, 0.3f, 0.3f, 0.5f)));

                // Log Content
                ImGui::SetCursorScreenPos(logPos - logSize/2 + ImVec2(DPI(10), DPI(35)));
                ImGui::BeginChild("LogRegion", logSize - ImVec2(DPI(10), DPI(45)), false, ImGuiWindowFlags_NoBackground);
                
                PushFont(f.inter[0]); ImGui::SetWindowFontScale(0.85f);
                PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, DPI(2))); 
                
                if (g_LogTab == 0) {
                    std::lock_guard<std::mutex> lock(Logger::logMutex); // Thread-safe read
                    for (auto& log : Logger::logs) {
                        bool isBlurredEntry = log.blurred && (log.msg.find("License: ") == 0 || log.msg.find("HWID: ") == 0);
                        
                        if (isBlurredEntry) {
                            std::string prefix = (log.msg.find("License: ") == 0) ? "License: " : "HWID: ";
                            std::string key = log.msg.substr(prefix.length());
                            
                            ImU32 dispCol = (log.color == IM_COL32_WHITE) ? GetColorU32(g_ThemeText) : log.color;
                            ImGui::TextColored(ImColor(dispCol), "> %s", prefix.c_str());
                            ImGui::SameLine(0, 0);
                            
                            ImVec2 p_min = ImGui::GetCursorScreenPos();
                            ImVec2 textSize = ImGui::CalcTextSize(key.c_str());
                            
                            // Interaction ID for this log
                            ImGui::PushID(log.msg.c_str());
                            ImGui::InvisibleButton("##reveal", textSize);
                            
                            // State Toggle Logic
                            ImGuiStorage* storage = ImGui::GetStateStorage();
                            ImGuiID revealID = ImGui::GetID("reveal_toggle");
                            bool isRevealed = storage->GetBool(revealID, false);
                            
                            if (ImGui::IsItemClicked()) {
                                isRevealed = !isRevealed;
                                storage->SetBool(revealID, isRevealed);
                            }
                            
                            if (isRevealed) {
                                // Draw Full Clear Text
                                ImU32 dispCol = (log.color == IM_COL32_WHITE) ? GetColorU32(g_ThemeText) : log.color;
                                ImGui::GetWindowDrawList()->AddText(p_min, ImColor(dispCol), key.c_str());
                            } else {
                                // High-Density Smooth Smear (Smaller steps = smoother blur)
                                for (float x_off = -2.0f; x_off <= 2.0f; x_off += 0.5f) {
                                    for (float y_off = -2.0f; y_off <= 2.0f; y_off += 0.5f) {
                                        // Very low alpha per pass to build up a smooth cloud
                                        ImGui::GetWindowDrawList()->AddText(p_min + ImVec2(x_off, y_off), IM_COL32(255, 255, 255, 12), key.c_str());
                                    }
                                }
                                // White Semi-Transparent "Frosted Glass" Overlay
                                ImGui::GetWindowDrawList()->AddRectFilled(
                                    p_min - ImVec2(2, 2), 
                                    p_min + textSize + ImVec2(2, 2), 
                                    IM_COL32(220, 220, 220, 40), // Slightly more opaque
                                    2.0f
                                );
                            }
                            ImGui::PopID();
                        }
 else {
                            ImU32 dispCol = (log.color == IM_COL32_WHITE) ? GetColorU32(g_ThemeText) : log.color;
                            ImGui::TextColored(ImColor(dispCol), "> %s", log.msg.c_str());
                            if (log.blurred && !ImGui::IsItemHovered()) {
                                ImVec2 p_min = ImGui::GetItemRectMin();
                                ImVec2 p_max = ImGui::GetItemRectMax();
                                ImGui::GetWindowDrawList()->AddRectFilled(p_min, p_max, IM_COL32(20, 20, 20, 252), 2.0f);
                            }
                        }
                    }
                } else {
                    // --- MONITOR TAB CONTENT ---
                    PushFont(f.inter[1]);
                    
                    auto MonRow = [&](const char* label, const char* val, ImU32 valCol) {
                        TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "%s", label);
                        SameLine(DPI(110));
                        TextColored(ImColor(valCol), "%s", val);
                        Spacing();
                    };

                    // 1. VGC PROCESS
                    DWORD vgcPid = GetProcessPID(L"vgc.exe");
                    const char* vgcStat = (vgcPid == 0) ? T("STOPPED", "DURDURULDU") : T("RUNNING", "CALISIYOR");
                    ImU32 vgcCol = (vgcPid == 0) ? IM_COL32(0, 255, 0, 255) : IM_COL32(255, 0, 0, 255);
                    MonRow(T("VGC.sys :", "VGC.sys :"), vgcStat, vgcCol);

                    // 2. DNS / SVCHOST
                    const char* dnsStat = g_popupv1DnsSuspended.load() ? T("SUSPENDED", "ASKIYA ALINDI") : T("ACTIVE", "AKTIF");
                    ImU32 dnsCol = g_popupv1DnsSuspended.load() ? IM_COL32(255, 165, 0, 255) : IM_COL32(0, 255, 0, 255);
                    MonRow(T("HOST :", "HOST :"), dnsStat, dnsCol);

                    // 3. CONNECTION (FLX Visualization)
                    char connBuf[64];
                    int step = g_BypassStep.load();
                    sprintf_s(connBuf, "%d FLX", g_FLXValue.load());
                    
                    ImU32 connCol = IM_COL32(150, 150, 150, 255); // Default Gray
                    if (step == 1 || step == 2) {
                        connCol = IM_COL32(255, 0, 0, 255); // Red for P1
                    } else if (step == 3 || step == 4) {
                        connCol = IM_COL32(0, 120, 255, 255); // Blue for P2
                    }

                    MonRow(T("Connection :", "Baglanti :"), connBuf, connCol);

                    // 4. BYPASS STEP
                    int currentStep = g_BypassStep.load();
                    const char* stepStrs[] = { "IDLE", "POP-UP BP", "P1: DONE", "VGC-S BP", "P2: LIVE", "SAFE EXIT", "COMPLETED" };
                    if (currentStep >= 0 && currentStep < 7) {
                        MonRow(T("Current Step:", "Guncel Adim:"), stepStrs[currentStep], IM_COL32_WHITE);
                    }

                    PopFont();
                }
                
                if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f); 
                
                PopStyleVar();
                ImGui::SetWindowFontScale(1.0f); PopFont();
                ImGui::EndChild();


                 // --- BUTTONS ---
                // Redesigned Grid:
                // [BYPASS] [SAFE EXIT]
                // [CHEAT]
                // [     SETTINGS     ]
                
                auto RoundedBtn = [&](const char* label, ImVec2 size, bool forcedActive = false) {
                    ImVec2 p = GetCursorScreenPos(); bool pr = InvisibleButton(label, size);
                    bool hov = IsItemHovered() || forcedActive, act = IsItemActive(); static std::map<std::string, float> anims;
                    
                    anims[label] += ((hov ? 1.0f : 0.0f) - anims[label]) * delta * 12.0f;
                    ImU32 col = GetColorU32(ImLerp(ImVec4(g_ThemeBg.x*1.5f, g_ThemeBg.y*1.5f, g_ThemeBg.z*1.5f, 1.0f), g_ThemeMain, anims[label]));
                    if (act) col = GetColorU32(g_ThemeMain);
                    
                    draw->AddRectFilled(p, p + size, col, 5.0f);
                    ImVec2 ts = CalcTextSize(label); 
                    draw->AddText(p + (size - ts)*0.5f, (anims[label] > 0.5f || act) ? IM_COL32_WHITE : GetColorU32(g_ThemeText), label);
                    return pr;
                };

                auto InputToggle = [&](const char* label, bool* v) {
                    ImVec2 p = GetCursorScreenPos();
                    ImDrawList* d = GetWindowDrawList();
                    float height = DPI(20.0f);
                    float width = height * 1.8f;
                    float radius = height * 0.50f;
                    
                    ImGui::InvisibleButton(label, ImVec2(width, height));
                    bool hover = ImGui::IsItemHovered();
                    
                    if (ImGui::IsItemClicked()) *v = !*v;
                    
                    float t = *v ? 1.0f : 0.0f;
                    
                    static std::map<ImGuiID, float> anims;
                    float& anim = anims[ImGui::GetID(label)];
                    anim = ImLerp(anim, t, delta * 10.0f);
                    
                    ImU32 col_bg = GetColorU32(ImLerp(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), g_ThemeMain, anim));
                    ImU32 col_circle = IM_COL32(255, 255, 255, 255);
                    
                    d->AddRectFilled(p, p + ImVec2(width, height), col_bg, height * 0.5f);
                    d->AddCircleFilled(p + ImVec2(radius + (width - radius * 2.0f) * anim, radius), radius - 2.0f, col_circle);
                    
                    ImGui::SameLine();
                    ImGui::Text("%s", label);
                    
                    return ImGui::IsItemClicked();
                };


                float bw = DPI(100); float bh = DPI(35);
                float spacingX = DPI(15); float spacingY = DPI(15);
                
                // FIXED POSITIONING: Based on Window Top + Profile Area
                // Profile Center is at DPI(120)
                
                float startY = DPI(170); // Reverted to original position
                
                // Center X Calculation
                float groupW = (bw * 2) + spacingX;
                
                // Center target: DPI(132) to match Profile (shifted right)
                float startX = DPI(132) - groupW / 2;

                // Adjust for first button (top-left of the group)
                ImVec2 startPos = window->Pos + ImVec2(startX, startY);

                // HELPER: NEON GLOW EFFECT
                auto DrawNeonGlow = [&](ImVec2 p, ImVec2 s, ImU32 col, float intensity) {
                    ImVec4 c = ImGui::ColorConvertU32ToFloat4(col);
                    // Draw multiple transparent layers expanding outward
                    for (int i = 0; i < 15; i++) { 
                        float alpha = (1.0f - (i / 15.0f)) * 0.20f * intensity; // intense start, fade out
                        draw->AddRectFilled(p - ImVec2((float)i+1, (float)i+1), p + s + ImVec2((float)i+1, (float)i+1), GetColorU32(ImVec4(c.x, c.y, c.z, alpha)), 5.0f + i);
                    }
                };

                const char* lbs[] = { "VANGUARD BYPASS", "INJECT THE CHEAT", "STOP VGC" };
                
                // 3 Buttons Vertical - FULL WIDTH (groupW)
                for (int i = 0; i < 3; i++) {
                    ImVec2 p = startPos + ImVec2(0, i * (bh + spacingY));
                    SetCursorScreenPos(p);
                    
                    // --- BUTTON INTERACTION (MUST BE FIRST FOR CORRECT HOVER) ---
                    bool pressed = InvisibleButton(lbs[i], {groupW, bh});
                    bool hov = IsItemHovered();
                    bool act = IsItemActive();
                    
                    static std::map<std::string, float> anims;
                    anims[lbs[i]] += ((hov ? 1.0f : 0.0f) - anims[lbs[i]]) * delta * 12.0f;

                    if (i == 0) {
                        // --- CUSTOM BYPASS BUTTON LOGIC ---
                        int step = g_BypassStep.load();
                        
                        // Default Idle Colors (Non-transparent)
                        ImU32 btnCol = GetColorU32(ImLerp(ImVec4(g_ThemeBg.x*1.5f, g_ThemeBg.y*1.5f, g_ThemeBg.z*1.5f, 1.0f), g_ThemeMain, anims[lbs[i]]));
                        if (act) btnCol = GetColorU32(g_ThemeMain);
                        ImU32 textCol = (anims[lbs[i]] > 0.5f || act) ? IM_COL32_WHITE : GetColorU32(g_ThemeText);
                        
                        // State Overrides (Active Steps)
                        if (step == 1) { // Running Phase 1 -> Orange
                            btnCol = IM_COL32(255, 165, 0, 255);
                            textCol = IM_COL32_WHITE;
                        } 
                        else if (step == 2) { // Phase 1 Done -> Blink Orange
                            float blink = (float)(sin(ImGui::GetTime() * 10.0f) * 0.5f + 0.5f);
                            btnCol = GetColorU32(ImLerp(ImVec4(1.0f, 0.65f, 0.0f, 0.2f), ImVec4(1.0f, 0.65f, 0.0f, 1.0f), blink));
                            textCol = IM_COL32_WHITE;
                        }
                        else if (step == 3) { // Running Phase 2 -> Green
                            btnCol = IM_COL32(0, 255, 0, 255);
                            textCol = IM_COL32_WHITE;
                        }
                        else if (step == 4) { // Phase 2 Done -> Blink Red
                            float blink = (float)(sin(ImGui::GetTime() * 10.0f) * 0.5f + 0.5f);
                            btnCol = GetColorU32(ImLerp(ImVec4(1.0f, 0.0f, 0.0f, 0.2f), ImVec4(1.0f, 0.0f, 0.0f, 1.0f), blink));
                            textCol = IM_COL32_WHITE;
                        }
                        else if (step == 5) { // Safe Exit Running -> Red Static
                             btnCol = IM_COL32(255, 0, 0, 255);
                             textCol = IM_COL32_WHITE;
                        }
                        else if (step == 6) { // Safe Exit Done -> Blink Green Once
                            static float doneTimer = 0.0f;
                            if (doneTimer == 0.0f) doneTimer = ImGui::GetTime();
                            
                            float diff = (float)(ImGui::GetTime() - doneTimer);
                            if (diff < 1.0f) {
                                float blink = (float)(sin(diff * 20.0f) * 0.5f + 0.5f);
                                btnCol = GetColorU32(ImLerp(ImVec4(0.0f, 1.0f, 0.0f, 0.0f), ImVec4(0.0f, 1.0f, 0.0f, 1.0f), blink));
                                textCol = IM_COL32_WHITE;
                            } else {
                                g_BypassStep = 0;
                                doneTimer = 0.0f;
                            }
                        }

                        // Interaction Logic
                        if (pressed) {
                             Beep(500, 100);
                             if (step < 2) { 
                                 g_popupBypassV1ShouldStop = true;
                                 ::Sleep(10);
                                 g_popupBypassV1ShouldStop = false;
                                 RunBypassPhase1();
                             }
                             else if (step == 2) RunBypassPhase2();
                             else if (step == 3) {
                                 g_popupBypassV1ShouldStop = true;
                                 ::Sleep(10);
                                 g_popupBypassV1ShouldStop = false;
                                 RunBypassPhase2();
                             }
                             else if (step == 4) SafeExit();
                        }

                        // GLOW EFFECT (Unified)
                        float glowIntensity = (step != 0) ? 1.0f : (0.2f + (anims[lbs[i]] * 0.6f));
                        ImU32 glowCol = (step != 0) ? btnCol : GetColorU32(g_ThemeMain);
                        DrawNeonGlow(p, ImVec2(groupW, bh), glowCol, glowIntensity);
                        
                        // Draw Body
                        draw->AddRectFilled(p, p + ImVec2(groupW, bh), btnCol, 5.0f);
                        
                        ImVec2 ts = CalcTextSize(lbs[i]);
                        draw->AddText(p + (ImVec2(groupW, bh) - ts)*0.5f, textCol, lbs[i]);

                    } else if (i == 1) {
                        // INJECT THE CHEAT BUTTON
                        ImU32 col = GetColorU32(ImLerp(ImVec4(g_ThemeBg.x*1.5f, g_ThemeBg.y*1.5f, g_ThemeBg.z*1.5f, 1.0f), g_ThemeMain, anims[lbs[i]]));
                        if (act) col = GetColorU32(g_ThemeMain);
                        
                        // GLOW EFFECT
                        float glowIntensity = 0.2f + (anims[lbs[i]] * 0.8f);
                        DrawNeonGlow(p, {groupW, bh}, GetColorU32(g_ThemeMain), glowIntensity);

                        draw->AddRectFilled(p, p + ImVec2(groupW, bh), col, 5.0f);
                        ImVec2 ts = CalcTextSize(lbs[i]); 
                        draw->AddText(p + (ImVec2(groupW, bh) - ts)*0.5f, (anims[lbs[i]] > 0.5f || act) ? IM_COL32_WHITE : GetColorU32(g_ThemeText), lbs[i]);

                        if (pressed) {
                            Beep(500, 100);
                            std::thread([]() {
                                Logger::Add((g_CurrentLang == AppLang::English) ? "Cheat Bypass Init..." : "Cheat Bypass Baslatiliyor...", IM_COL32(0, 255, 255, 255));
                                RunCheatBypass();
                                Beep(800, 100);
                            }).detach();
                        }
                    } else if (i == 2) {
                        // STOP VGC BUTTON
                        bool vgcStopped = g_VgcStopped.load();
                        
                        // Check if VGC is running to update state
                        DWORD vgcPid = GetProcessPID(L"vgc.exe");
                        if (vgcPid == 0) {
                            g_VgcStopped.store(false); // Reset if VGC not running
                            vgcStopped = false;
                        }
                        
                        ImU32 btnCol;
                        ImU32 textCol;
                        
                        if (vgcStopped) {
                            // VGC is stopped -> Green button
                            btnCol = IM_COL32(0, 255, 0, 255);
                            textCol = IM_COL32_WHITE;
                        } else {
                            // Normal state
                            btnCol = GetColorU32(ImLerp(ImVec4(g_ThemeBg.x*1.5f, g_ThemeBg.y*1.5f, g_ThemeBg.z*1.5f, 1.0f), g_ThemeMain, anims[lbs[i]]));
                            if (act) btnCol = GetColorU32(g_ThemeMain);
                            textCol = (anims[lbs[i]] > 0.5f || act) ? IM_COL32_WHITE : GetColorU32(g_ThemeText);
                        }
                        
                        // GLOW EFFECT
                        float glowIntensity = vgcStopped ? 1.0f : (0.2f + (anims[lbs[i]] * 0.8f));
                        ImU32 glowCol = vgcStopped ? IM_COL32(0, 255, 0, 255) : GetColorU32(g_ThemeMain);
                        DrawNeonGlow(p, {groupW, bh}, glowCol, glowIntensity);

                        draw->AddRectFilled(p, p + ImVec2(groupW, bh), btnCol, 5.0f);
                        ImVec2 ts = CalcTextSize(lbs[i]); 
                        draw->AddText(p + (ImVec2(groupW, bh) - ts)*0.5f, textCol, lbs[i]);

                        if (pressed) {
                            std::thread([]() {
                                DWORD pid = GetProcessPID(L"vgc.exe");
                                if (pid != 0) {
                                    // Stop VGC service
                                    RunSilent(L"net stop vgc");
                                    ::Sleep(500);
                                    
                                    // Kill the process if still running
                                    KillProcessByName(L"vgc.exe");
                                    
                                    g_VgcStopped.store(true);
                                    Logger::Add((g_CurrentLang == AppLang::English) ? "VGC Stopped" : "VGC Durduruldu", IM_COL32(0, 255, 0, 255));
                                    Beep(600, 300); // Long beep
                                } else {
                                    Logger::Add((g_CurrentLang == AppLang::English) ? "VGC not running" : "VGC calismiypr", IM_COL32(255, 165, 0, 255));
                                    Beep(300, 100);
                                }
                            }).detach();
                        }
                    }
                }

                // REMOVED CONFIGURATION BUTTON FROM HERE
                ImVec2 settingsPos = startPos + ImVec2(0, 3.1f * (bh + spacingY)); // Adjusted for 3 buttons now

                // --- ICONS (MOVED LOWER) ---
                float standardIconSize = DPI(30); float centerIconSize = DPI(45); float tgIconSize = DPI(38); float iconSpacing = DPI(10);
                float iconsW = standardIconSize + centerIconSize + tgIconSize + (iconSpacing * 2);
                
                // Center icons relative to the BUTTON GROUP logic
                float btnGroupCenterLocalX = startX + groupW / 2;
                float iconsLocalX = btnGroupCenterLocalX - iconsW / 2;
                
                // Moved icons down to be below "INJECT THE CHEAT" button without overlapping
                float iconsLocalY = (settingsPos.y - window->Pos.y) - DPI(5.0f);

                // iconsBase is already in Local Window Space now. No need to subtract window->Pos.
                
                ImVec2 iconsBase = ImVec2(iconsLocalX, iconsLocalY);

                static float animScaleCG = 1.0f, animScaleDC = 1.0f, animScaleTG = 1.0f;
                float animSpeed = 6.0f;

                auto DrawIcon = [&](const char* id, ID3D11ShaderResourceView* img, ImVec2 pos, ImVec2 sz, float& scale, const char* url, ImU32 tint = IM_COL32_WHITE) {
                    SetCursorPos(pos);
                    if (InvisibleButton(id, sz)) ShellExecuteA(0, "open", url, 0, 0, SW_SHOWNORMAL);
                    float target = IsItemHovered() ? 1.2f : 1.0f;
                    scale += (target - scale) * delta * animSpeed;
                    if (img) {
                        ImVec2 curSz = sz * scale;
                        ImVec2 curP = (pos + window->Pos) - (curSz - sz) * 0.5f;
                        draw->AddImage(img, curP, curP + curSz, {0,0}, {1,1}, tint);
                    }
                };

                // Blue tint for DC and Telegram icons
                ImU32 blueTint = IM_COL32(0, 120, 255, 255);
                
                // iconsBase is already in Local Window Space now. No need to subtract window->Pos.
                
                DrawIcon("btnCG", user_images::IconCG, {iconsBase.x, iconsBase.y + (centerIconSize - standardIconSize)/2}, {standardIconSize, standardIconSize}, animScaleCG, "https://cheatglobal.com/members/flexlaynn.329397/", IM_COL32_WHITE);
                
                DrawIcon("btnDC", user_images::IconDC, {iconsBase.x + standardIconSize + iconSpacing, iconsBase.y}, {centerIconSize, centerIconSize}, animScaleDC, "https://discord.gg/7s6EcREnHD", blueTint);
                
                DrawIcon("btnTG", user_images::IconTG, {iconsBase.x + standardIconSize + centerIconSize + (iconSpacing * 2), iconsBase.y + (centerIconSize - tgIconSize)/2}, {tgIconSize, tgIconSize}, animScaleTG, "https://t.me/sexonXEON", blueTint);

            }
        }
        ImGui::PopClipRect();
        ImGui::End();

        // --- MUSIC ENGINE ---
        static auto MusicCmd = [](std::string cmd) -> std::string {
            char buf[128] = {0}; mciSendStringA(cmd.c_str(), buf, 128, NULL); return std::string(buf);
        };
        static float curMs = 0, totMs = 0, mciTotMs = 0;
        static auto PlayTrack = [&](int idx) {
            if (idx < 0 || idx >= (int)g_Playlist.size()) return;
            g_CurrentTrackIdx = idx; std::string fullPath = g_Playlist[idx];
            g_CurrentSong = fullPath.substr(fullPath.find_last_of("\\/") + 1);
            curMs = 0; totMs = 0; mciTotMs = 0; g_MusicProgress = 0;
            MusicCmd("close mymusic wait");
            // Force mpegvideo type for MP3 files to handle VBR duration correctly
            if (fullPath.find(".mp3") != std::string::npos || fullPath.find(".MP3") != std::string::npos)
                MusicCmd("open \"" + fullPath + "\" type mpegvideo alias mymusic wait");
            else
                MusicCmd("open \"" + fullPath + "\" alias mymusic wait");
            
            MusicCmd("set mymusic time format milliseconds");
            
            // 1. Precise Method: Get length from Windows Details (Shell)
            totMs = GetDurationFromShell(std::filesystem::path(fullPath).wstring());
            
            // 2. Accurate MCI Method: Seek to end to find the real last millisecond
            // This is much more reliable than "status length" for VBR files
            MusicCmd("seek mymusic to end wait");
            std::string endPosStr = MusicCmd("status mymusic position");
            MusicCmd("seek mymusic to start wait");
            if (!endPosStr.empty()) {
                std::string cleanLen;
                for (char c : endPosStr) if (std::isdigit(c)) cleanLen += c;
                if (!cleanLen.empty()) {
                    mciTotMs = (float)atoll(cleanLen.c_str());
                    // If Shell failed, trust the Seek-to-End position
                    if (totMs <= 0) totMs = mciTotMs;
                }
            }

            // 3. Bitrate/Filesize Method: Pure math fallback for glitchy MCI reports
            if (totMs <= 0 || totMs > 1800000) { 
                 std::string brStr = MusicCmd("status mymusic bitrate");
                 std::string cleanBr;
                 for (char c : brStr) if (std::isdigit(c)) cleanBr += c;
                 if (!cleanBr.empty()) {
                     long long br = atoll(cleanBr.c_str()); 
                     if (br > 0) {
                        try {
                            auto fsz = std::filesystem::file_size(fullPath);
                            double bps = (br < 1000) ? (double)br * 1000.0 : (double)br;
                            float est = (float)((double)fsz / (bps / 8.0) * 1000.0);
                            if (totMs <= 0 || totMs > est * 1.5f || totMs < est * 0.5f) totMs = est;
                        } catch(...) {}
                     }
                 }
            }

            // 4. Standard Length Fallback
            if (totMs <= 0) {
                std::string regLen = MusicCmd("status mymusic length");
                if (!regLen.empty()) {
                    std::string cleanLen;
                    for (char c : regLen) if (std::isdigit(c)) cleanLen += c;
                    if (!cleanLen.empty()) totMs = (float)atoll(cleanLen.c_str());
                }
            }
            if (mciTotMs <= 0) mciTotMs = totMs;
            // Load Album Art (Embedded preferred)
            if (g_CurrentSongThumb) { g_CurrentSongThumb->Release(); g_CurrentSongThumb = nullptr; }
            if (FAILED(GetThumbnailFromShell(ToWString(fullPath), g_pd3dDevice, &g_CurrentSongThumb))) {
                // Fallback to local files
                std::string dir = fs::path(fullPath).parent_path().string();
                const char* arts[] = { "cover.jpg", "folder.jpg", "album.jpg", "cover.png", "folder.png" };
                for (auto art : arts) {
                    std::string artPath = dir + "\\" + art;
                    if (fs::exists(artPath)) {
                        LoadTextureFromFile(g_pd3dDevice, artPath.c_str(), &g_CurrentSongThumb);
                        break;
                    }
                }
            }
            MusicCmd("setaudio mymusic volume to " + std::to_string(g_Volume * 10));
            MusicCmd("play mymusic");
        };

        // Spacebar to play/pause music
        if (IsKeyPressed(ImGuiKey_Space) && !g_IsClosing && !g_Playlist.empty() && g_MusicAnim > 0.0f) {
            if (g_IsPlaying) MusicCmd("pause mymusic");
            else { if (g_CurrentTrackIdx == -1) PlayTrack(0); else MusicCmd("resume mymusic"); }
        }

        // --- SIDE WINDOW DRAWING HELPERS ---
        // 'T' and 'delta' are already defined above in ui::Render.
        auto Label = [&](const char* text) {
            PushFont(f.inter[1]); TextColored(g_ThemeMain, text); PopFont();
        };
        auto SideRoundedButton = [&](const char* label, ImVec2 size, ImDrawList* drawList) {
            ImVec2 p = GetCursorScreenPos(); bool pr = InvisibleButton(label, size);
            bool hov = IsItemHovered(), act = IsItemActive(); static std::map<std::string, float> anims;
            anims[label] += ((hov ? 1.0f : 0.0f) - anims[label]) * delta * 12.0f;
            ImU32 col = GetColorU32(ImLerp(ImVec4(g_ThemeBg.x*1.2f, g_ThemeBg.y*1.2f, g_ThemeBg.z*1.2f, 0.4f), g_ThemeMain, anims[label]));
            if (act) col = GetColorU32(g_ThemeMain);
            drawList->AddRectFilled(p, p + size, col, 5.0f);
            ImVec2 ts = CalcTextSize(label); drawList->AddText(p + (size - ts)*0.5f, (anims[label] > 0.5f || act) ? IM_COL32_WHITE : GetColorU32(g_ThemeText), label);
            return pr;
        };

        auto SideCombo = [&](const char* label, const char* preview, bool* opened, ImVec2 size, ImDrawList* drawList, auto contentFunc) {
            ImVec2 p = GetCursorScreenPos(); 
            ImGuiID id = GetID(label);
            bool pressed = InvisibleButton(label, size);
            if (pressed) *opened = !(*opened);

            bool hov = IsItemHovered(); static std::map<ImGuiID, float> anims;
            anims[id] += ((hov || *opened ? 1.0f : 0.0f) - anims[id]) * delta * 12.0f;

            ImU32 col = GetColorU32(ImVec4(g_ThemeChild.x*1.1f, g_ThemeChild.y*1.1f, g_ThemeChild.z*1.1f, 1.0f));
            drawList->AddRectFilled(p, p + size, col, 4.0f);
            drawList->AddRect(p, p + size, GetColorU32(ImLerp(ImVec4(1,1,1,0.05f), g_ThemeMain, anims[id])), 4.0f);

            drawList->AddText(p + DPI(ImVec2(10, (size.y/DPI(1.0f) - 16)/2.0f)), GetColorU32(g_ThemeText), preview);
            // arrow
            ImVec2 arrowPos = p + size - DPI(ImVec2(15, size.y/DPI(2.5f)));
            drawList->AddTriangleFilled(arrowPos + DPI(ImVec2(-4, 0)), arrowPos + DPI(ImVec2(4, 0)), arrowPos + DPI(ImVec2(0, 4)), GetColorU32(ImLerp(ImVec4(0.5,0.5,0.5,1), g_ThemeMain, anims[id])));

            if (*opened) {
                // Auto-scroll ONLY when just clicked
                if (pressed) {
                    float windowHeight = ImGui::GetWindowHeight();
                    float scrollY = ImGui::GetScrollY();
                    float cursorY = ImGui::GetCursorPosY(); 
                    float contentHeight = DPI(60.0f); 
                    float elementBottom = cursorY + contentHeight;
                    
                    if (elementBottom > (scrollY + windowHeight - DPI(20))) {
                         ImGui::SetScrollY(elementBottom - windowHeight + DPI(30));
                    }
                }

                contentFunc();
            } else {
                 if (pressed && !*opened) {
                      float headerY = ImGui::GetCursorPosY() - size.y - ImGui::GetStyle().ItemSpacing.y; 
                      if (ImGui::GetScrollY() > headerY) {
                          ImGui::SetScrollY(headerY - DPI(100));
                      }
                 }
            }
        };

        auto StyledSliderInt = [&](const char* label, int* v, int v_min, int v_max, const char* format) {
            float width = ImGui::GetContentRegionAvail().x - DPI(10);
            float height = DPI(18);
            
            ImGui::Text("%s", label);
            
            ImGui::SetNextItemWidth(width);
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.15f, 0.15f, 0.15f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, g_ThemeMain);
            ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, g_ThemeMain);
            ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 4.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
            
            bool changed = ImGui::SliderInt(std::string("##" + std::string(label)).c_str(), v, v_min, v_max, format);
            
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(5);
            return changed;
        };

        // --- PLAYLIST WINDOW RENDERING (LEFT) ---
        if (g_CurrentLeftWindow == LeftWindow::Playlist && g_LeftAnim > 0.0f) {
            float easedAnim = g_LeftAnim * g_LeftAnim * (3.0f - 2.0f * g_LeftAnim);
            float gap = DPI(1.0f);
            float windowWidth = easedAnim * (DPI(250.0f) + gap);
            Gui::SideBegin("PLAYLIST", DPI(ImVec2(250, 370)));
            ImGuiWindow* sWindow = GetCurrentWindow(); ImDrawList* sDraw = sWindow->DrawList;

            // --- Draw Effects on Playlist Panel ---
            for (size_t i = 0; i < stars.size(); i++) {
                auto& s = stars[i];
                ImVec2 effectPos = sWindow->Pos + ImVec2(fmodf(s.pos.x, sWindow->Size.x), fmodf(s.pos.y, sWindow->Size.y));
                float effectAlpha = s.alpha * 0.4f * g_LeftAnim;
                switch (g_CurrentEffect) {
                case BgEffect::Stars:
                    sDraw->AddLine(effectPos, effectPos - ImVec2(s.len, s.len), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)), 1.5f);
                    break;
                case BgEffect::Snow:
                    sDraw->AddCircleFilled(effectPos, 1.2f, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)));
                    break;
                case BgEffect::Molecules:
                    sDraw->AddCircleFilled(effectPos, 4.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    for (size_t j = i + 1; j < stars.size(); j++) {
                        ImVec2 otherPos = sWindow->Pos + ImVec2(fmodf(stars[j].pos.x, sWindow->Size.x), fmodf(stars[j].pos.y, sWindow->Size.y));
                        float dx = effectPos.x - otherPos.x, dy = effectPos.y - otherPos.y;
                        float d = sqrtf(dx*dx + dy*dy);
                        if (d < 80.0f && d > 0) {
                            float lineAlpha = (1.0f - d / 80.0f) * effectAlpha * 0.8f;
                            sDraw->AddLine(effectPos, otherPos, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, lineAlpha)), 1.2f);
                        }
                    }
                    break;
                case BgEffect::Comets:
                    if (i % 5 == 0) sDraw->AddLine(effectPos, effectPos + ImVec2(s.len * 2.0f, -s.len), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 2.0f);
                    break;
                case BgEffect::Bubbles:
                    sDraw->AddCircle(effectPos, 2.0f + s.len * 0.1f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 0, 1.2f);
                    break;
                case BgEffect::Sperm:
                    sDraw->AddCircleFilled(effectPos, 2.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    break;
                                case BgEffect::Dildos:
                    {
                        float sz = 4.0f + s.len * 0.15f;
                        ImU32 col = GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha));
                        sDraw->AddCircleFilled(effectPos + ImVec2(-sz, sz), sz, col);
                        sDraw->AddCircleFilled(effectPos + ImVec2(sz, sz), sz, col);
                        sDraw->AddRectFilled(effectPos + ImVec2(-sz * 0.8f, -sz * 2.5f), effectPos + ImVec2(sz * 0.8f, sz), col, sz * 0.8f);
                        sDraw->AddCircleFilled(effectPos + ImVec2(0, -sz * 2.5f), sz * 0.9f, col);
                    }
                    break;
                }
            }

            // --- Use ImGui's built-in scrollbar like Settings/Info ---
            PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0, 0, 0, 0));
            PushStyleColor(ImGuiCol_ScrollbarGrab, g_ThemeMain);

            ImGui::SetCursorPos(DPI(ImVec2(10, 10)));
            ImGui::BeginChild("##PlaylistScroll", DPI(ImVec2(230, 350)), false, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove);

            SetCursorPosY(GetCursorPosY() + DPI(5.0f));
            
            // Search Bar
            PushStyleColor(ImGuiCol_FrameBg, GetColorU32(ImVec4(g_ThemeBg.x*1.2f, g_ThemeBg.y*1.2f, g_ThemeBg.z*1.2f, 0.4f)));
            PushStyleVar(ImGuiStyleVar_FrameRounding, DPI(10.0f));
            SetNextItemWidth(DPI(210));
            InputTextWithHint("##PlaylistSearch", T("Search song...", "Muzik ara..."), g_PlaylistSearch, 128);
            PopStyleVar();
            PopStyleColor();
            Spacing();
            
            // Marquee animation state - only for hovered/playing
            static std::map<int, float> marqueeOffsets;
            static std::map<int, bool> marqueeDir;
            float marqueeSpeed = 40.0f;
            float maxWidth = DPI(190.0f);
            
            std::string searchKey = g_PlaylistSearch;
            std::transform(searchKey.begin(), searchKey.end(), searchKey.begin(), ::tolower);

            for (int i = 0; i < (int)g_Playlist.size(); i++) {
                std::string fullPath = g_Playlist[i];
                std::string songName = fullPath.substr(fullPath.find_last_of("\\/") + 1);
                
                std::string searchName = songName;
                std::transform(searchName.begin(), searchName.end(), searchName.begin(), ::tolower);
                if (!searchKey.empty() && searchName.find(searchKey) == std::string::npos) continue;

                size_t dotPos = songName.rfind('.');
                if (dotPos != std::string::npos) songName = songName.substr(0, dotPos);
                
                PushID(1000 + i);
                ImVec2 rowPos = GetCursorScreenPos();
                float rowH = DPI(24.0f);
                
                if (InvisibleButton("##Song", ImVec2(maxWidth, rowH))) {
                    PlayTrack(i);
                }
                bool isHovered = IsItemHovered();
                bool isCurrentTrack = (i == g_CurrentTrackIdx);
                bool shouldAnimate = isHovered || isCurrentTrack;
                
                PushFont(f.inter[0]);
                ImVec2 textSize = CalcTextSize(songName.c_str());
                
                sDraw->PushClipRect(rowPos, rowPos + ImVec2(maxWidth, rowH), true);
                
                ImU32 textCol = isCurrentTrack ? GetColorU32(g_ThemeMain) : GetColorU32(isHovered ? g_ThemeMain : g_ThemeText);
                
                if (textSize.x > maxWidth && shouldAnimate) {
                    // Marquee only for hovered or playing
                    if (marqueeOffsets.find(i) == marqueeOffsets.end()) { marqueeOffsets[i] = 0.0f; marqueeDir[i] = false; }
                    float& offset = marqueeOffsets[i];
                    bool& goingRight = marqueeDir[i];
                    
                    float maxOffset = textSize.x - maxWidth + DPI(15);
                    if (!goingRight) {
                        offset += delta * marqueeSpeed;
                        if (offset >= maxOffset) { offset = maxOffset; goingRight = true; }
                    } else {
                        offset -= delta * marqueeSpeed;
                        if (offset <= 0) { offset = 0; goingRight = false; }
                    }
                    
                    sDraw->AddText(rowPos + ImVec2(-offset, (rowH - textSize.y) * 0.5f), textCol, songName.c_str());
                } else {
                    // Reset offset when not animating
                    if (marqueeOffsets.find(i) != marqueeOffsets.end()) marqueeOffsets[i] = 0.0f;
                    // Truncate if too long
                    std::string displayName = songName;
                    if (textSize.x > maxWidth) {
                        while (CalcTextSize(displayName.c_str()).x > maxWidth - DPI(10) && displayName.length() > 3) {
                            displayName = displayName.substr(0, displayName.length() - 4) + "...";
                        }
                    }
                    sDraw->AddText(rowPos + ImVec2(0, (rowH - textSize.y) * 0.5f), textCol, displayName.c_str());
                }
                sDraw->PopClipRect();
                PopFont();
                
                // Underline
                sDraw->AddLine(rowPos + ImVec2(0, rowH - DPI(2)), rowPos + ImVec2(maxWidth, rowH - DPI(2)), IM_COL32(255,255,255,25), 1.0f);
                
                PopID();
            }

            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopClipRect(); ImGui::End();
            ImGui::PopStyleVar();
        }

        // --- CONFIGURATION WINDOW RENDERING (LEFT) ---
        if (g_CurrentLeftWindow == LeftWindow::Configuration && g_LeftAnim > 0.0f) {
            float easedAnim = g_LeftAnim * g_LeftAnim * (3.0f - 2.0f * g_LeftAnim);
            float gap = DPI(1.0f);
            float windowWidth = easedAnim * (DPI(250.0f) + gap);
            Gui::SideBegin("CONFIGURATION", DPI(ImVec2(250, 370)));
            ImGuiWindow* sWindow = GetCurrentWindow(); ImDrawList* sDraw = sWindow->DrawList;

            // --- Draw Effects on Config Panel ---
            for (size_t i = 0; i < stars.size(); i++) {
                auto& s = stars[i];
                ImVec2 effectPos = sWindow->Pos + ImVec2(fmodf(s.pos.x, sWindow->Size.x), fmodf(s.pos.y, sWindow->Size.y));
                float effectAlpha = s.alpha * 0.4f * g_LeftAnim;
                switch (g_CurrentEffect) {
                case BgEffect::Stars:
                    sDraw->AddLine(effectPos, effectPos - ImVec2(s.len, s.len), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)), 1.5f);
                    break;
                case BgEffect::Snow:
                    sDraw->AddCircleFilled(effectPos, 1.2f, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)));
                    break;
                case BgEffect::Molecules:
                    sDraw->AddCircleFilled(effectPos, 4.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    break;
                case BgEffect::Comets:
                    if (i % 5 == 0) sDraw->AddLine(effectPos, effectPos + ImVec2(s.len * 2.0f, -s.len), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 2.0f);
                    break;
                case BgEffect::Bubbles:
                    sDraw->AddCircle(effectPos, 2.0f + s.len * 0.1f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 0, 1.2f);
                    break;
                case BgEffect::Sperm:
                    sDraw->AddCircleFilled(effectPos, 2.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    break;
                case BgEffect::Dildos:
                    {
                        float sz = 4.0f + s.len * 0.15f;
                        ImU32 col = GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha));
                        sDraw->AddCircleFilled(effectPos + ImVec2(-sz, sz), sz, col);
                        sDraw->AddCircleFilled(effectPos + ImVec2(sz, sz), sz, col);
                        sDraw->AddRectFilled(effectPos + ImVec2(-sz * 0.8f, -sz * 2.5f), effectPos + ImVec2(sz * 0.8f, sz), col, sz * 0.8f);
                        sDraw->AddCircleFilled(effectPos + ImVec2(0, -sz * 2.5f), sz * 0.9f, col);
                    }
                    break;
                }
            }

            ImGui::SetCursorPos(DPI(ImVec2(10, 10)));
            float scrollWidth = (windowWidth - gap) - DPI(20);
            if (scrollWidth < 1.0f) scrollWidth = 1.0f;
            
            ImGui::BeginChild("##ConfigScroll", ImVec2(scrollWidth, DPI(350)), false, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove);

            SetCursorPosY(GetCursorPosY() + DPI(10.0f));
            
            // --- Helper: KeyBindButton with inline layout ---
            static std::string activeBindLabel = "";
            auto KeyBindButton = [&](const char* label, int* key) {
                ImGui::PushID(label);
                
                float labelWidth = DPI(155); // Fixed width for labels (moved right)
                float keyWidth = DPI(70);    // Fixed width for key button
                
                // Draw label on left
                ImGui::TextColored(g_ThemeMain, label);
                if (ImGui::IsItemClicked()) {
                    Beep(500, 100);
                    g_popupBypassV1ShouldStop = true;
                    ::Sleep(10);
                    g_popupBypassV1ShouldStop = false;
                    
                    std::string lbl = label;
                    if (lbl == "POP-UP BYPASS") RunBypassPhase1();
                    else if (lbl == "VANGUARD BYPASS") RunBypassPhase2();
                    else if (lbl == "SAFE EXIT") SafeExit();
                    else if (lbl == "INJECT THE CHEAT") RunCheatBypass();
                }

                
                // Move to right side for key button
                ImGui::SameLine(labelWidth);
                
                char buf[32] = "key";
                if (*key != 0) {
                     if (*key >= VK_F1 && *key <= VK_F24) sprintf_s(buf, "F%d", *key - VK_F1 + 1);
                     else if (*key >= '0' && *key <= '9') sprintf_s(buf, "%c", *key);
                     else if (*key == VK_DIVIDE) strcpy_s(buf, "/");
                     else if (*key == VK_MULTIPLY) strcpy_s(buf, "*");
                     else if (*key == VK_SUBTRACT) strcpy_s(buf, "-");
                     else sprintf_s(buf, "Key %d", *key);
                }

                ImVec2 btnSize = ImVec2(keyWidth, DPI(22));
                if (ImGui::InvisibleButton(label, btnSize)) {
                    activeBindLabel = label;
                    g_BindingInProgress = true;
                    ImGui::OpenPopup("KeyBindPopup");
                }
                
                ImVec2 p = ImGui::GetItemRectMin();
                ImVec2 sz = ImGui::GetItemRectSize();
                sDraw->AddRectFilled(p, p + sz, GetColorU32(g_ThemeMain), 4.0f);
                
                ImVec2 tSz = CalcTextSize(buf);
                sDraw->AddText(p + (sz - tSz) * 0.5f, IM_COL32_WHITE, buf);

                if (ImGui::BeginPopup("KeyBindPopup")) {
                    ImGui::Text("Press a key...");
                    
                    int pressed = 0;
                    for (int k = 1; k < 256; k++) {
                        if (GetAsyncKeyState(k) & 0x8000) {
                            bool allowed = (k >= VK_F1 && k <= VK_F24) || (k >= '0' && k <= '9') || 
                                           (k == VK_DIVIDE) || (k == VK_MULTIPLY) || (k == VK_SUBTRACT);
                            if (allowed) { pressed = k; break; }
                        }
                    }

                    if (pressed != 0) {
                        *key = pressed;
                        g_BindingInProgress = false;
                        ImGui::CloseCurrentPopup();
                    }
                    
                    ImGui::EndPopup();
                } else {
                    if (activeBindLabel == label) {
                        g_BindingInProgress = false;
                        activeBindLabel = "";
                    }
                }

                ImGui::PopID();
                SetCursorPosY(GetCursorPosY() + DPI(2.0f)); // Reduced spacing between labels
            };

            // KEY BINDINGS SECTION
            KeyBindButton("POP-UP BYPASS", &g_BindPopupBypass);
            KeyBindButton("VANGUARD BYPASS", &g_BindVanguardBypass);
            KeyBindButton("SAFE EXIT", &g_BindSafeExit);
            KeyBindButton("INJECT THE CHEAT", &g_BindInjectCheat);

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            
            SetCursorPosY(GetCursorPosY() + DPI(10.0f));
            
            // CHEAT SECTION (Moved before Safe Exit)
            Label("CHEAT");
            SetCursorPosY(GetCursorPosY() + DPI(5.0f));
            std::string dllLabel = (strlen(g_CfgCheatDll) > 0) ? fs::path(g_CfgCheatDll).filename().string() : "Select DLL File";
            if (SideRoundedButton(dllLabel.c_str(), ImVec2(scrollWidth - DPI(20), DPI(28)), sDraw)) {
                OpenDllFileDialog();
            }
            if (strlen(g_CfgCheatDll) > 0) {
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", g_CfgCheatDll);
            }
            
            SetCursorPosY(GetCursorPosY() + DPI(10.0f));
            ImGui::Separator();
            SetCursorPosY(GetCursorPosY() + DPI(10.0f));
            
            // SAFE EXIT SECTION
            Label("SAFE EXIT");
            SetCursorPosY(GetCursorPosY() + DPI(5.0f));
            InputToggle("VALORANT-Win64-Shipping.exe", &g_CfgSafeValShipping);
            InputToggle("VALORANT.exe", &g_CfgSafeVal);
            InputToggle("hook.exe", &g_CfgSafeHook);
            InputToggle("RiotClientServices.exe", &g_CfgSafeRiot);
            
            SetCursorPosY(GetCursorPosY() + DPI(10.0f));
            ImGui::Separator();
            SetCursorPosY(GetCursorPosY() + DPI(10.0f));
            
            // OTHER SETTINGS / SAVE SECTION
            Label("OTHER SETTINGS");
            SetCursorPosY(GetCursorPosY() + DPI(8.0f));
            
            if (ImGui::InvisibleButton("Save Config", ImVec2(DPI(210), DPI(28)))) {
                 SaveSettings(false);
                 PushNotify("Config", "Saved", "Configuration saved.", "Ayarlar kaydedildi.");
            }
            ImVec2 p = ImGui::GetItemRectMin(); ImVec2 sz = ImGui::GetItemRectSize();
            sDraw->AddRectFilled(p, p + sz, GetColorU32(g_ThemeMain), 4.0f);
            ImVec2 tSz = CalcTextSize("SAVE SETTINGS");
            sDraw->AddText(p + (sz - tSz) * 0.5f, IM_COL32_WHITE, "SAVE SETTINGS");

            // Add spacing after save button
            SetCursorPosY(GetCursorPosY() + DPI(20.0f));

            ImGui::EndChild();
            ImGui::PopClipRect(); ImGui::End();
            ImGui::PopStyleVar();
        }

        // --- SIDE WINDOW RENDERING (RIGHT) ---
        if (g_SideAnim > 0.0f) {
            std::string titleStr = (g_CurrentSideWindow == SideWindow::Info) ? T("INFO", "BILGI") : 
                                  ((g_CurrentSideWindow == SideWindow::Monitor) ? T("MONITOR", "MONITOR") : 
                                  ((g_CurrentSideWindow == SideWindow::Instalock) ? "INSTALOCK" : 
                                  ((g_CurrentSideWindow == SideWindow::HWID) ? "HWID" : 
                                  ((g_CurrentSideWindow == SideWindow::Colorbot) ? "COLORBOT" : T("SETTINGS", "AYARLAR")))));
            float currentSideWidth = (g_CurrentSideWindow == SideWindow::Monitor) ? g_MonitorWidth : 
                                     ((g_CurrentSideWindow == SideWindow::Colorbot) ? DPI(570.0f) : DPI(250.0f));
            Gui::SideBegin(titleStr, ImVec2(currentSideWidth, DPI(370)));
            ImGuiWindow* sWindow = GetCurrentWindow(); ImDrawList* sDraw = sWindow->DrawList;
            
            // Re-sync after SideBegin set the window up
            float effectAlpha = g_SideAnim * 0.4f;

            // --- Draw Effects on Side Panel ---
            for (size_t i = 0; i < stars.size(); i++) {
                auto& s = stars[i];
                ImVec2 effectPos = sWindow->Pos + ImVec2(fmodf(s.pos.x, sWindow->Size.x), fmodf(s.pos.y, sWindow->Size.y));
                float effectAlpha = s.alpha * 0.4f * g_SideAnim;
                switch (g_CurrentEffect) {
                case BgEffect::Stars:
                    sDraw->AddLine(effectPos, effectPos - ImVec2(s.len, s.len), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)), 1.5f);
                    break;
                case BgEffect::Snow:
                    sDraw->AddCircleFilled(effectPos, 1.2f, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)));
                    break;
                case BgEffect::Molecules:
                    sDraw->AddCircleFilled(effectPos, 4.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    // Draw connections on side panel too
                    for (size_t j = i + 1; j < stars.size(); j++) {
                        ImVec2 otherPos = sWindow->Pos + ImVec2(fmodf(stars[j].pos.x, sWindow->Size.x), fmodf(stars[j].pos.y, sWindow->Size.y));
                        float dx = effectPos.x - otherPos.x;
                        float dy = effectPos.y - otherPos.y;
                        float d = sqrtf(dx*dx + dy*dy);
                        if (d < 80.0f && d > 0) {
                            float lineAlpha = (1.0f - d / 80.0f) * effectAlpha * 0.8f;
                            sDraw->AddLine(effectPos, otherPos, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, lineAlpha)), 1.2f);
                        }
                    }
                    break;
                case BgEffect::Comets:
                    if (i % 5 == 0) sDraw->AddLine(effectPos, effectPos + ImVec2(s.len * 2.0f, -s.len), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 2.0f);
                    break;
                case BgEffect::Bubbles:
                    sDraw->AddCircle(effectPos, 2.0f + s.len * 0.1f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 0, 1.2f);
                    break;
                case BgEffect::Sperm:
                    sDraw->AddCircleFilled(effectPos, 2.0f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    break;
                                case BgEffect::Dildos:
                    {
                        float sz = 4.0f + s.len * 0.15f;
                        ImU32 col = GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha));
                        sDraw->AddCircleFilled(effectPos + ImVec2(-sz, sz), sz, col);
                        sDraw->AddCircleFilled(effectPos + ImVec2(sz, sz), sz, col);
                        sDraw->AddRectFilled(effectPos + ImVec2(-sz * 0.8f, -sz * 2.5f), effectPos + ImVec2(sz * 0.8f, sz), col, sz * 0.8f);
                        sDraw->AddCircleFilled(effectPos + ImVec2(0, -sz * 2.5f), sz * 0.9f, col);
                    }
                    break;
                }
            }

            // --- Scrollable Area Start ---
            PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0, 0, 0, 0));
            PushStyleColor(ImGuiCol_ScrollbarGrab, g_ThemeMain);

            ImGui::SetCursorPos(DPI(ImVec2(10, 10)));
            float scrollWidth = (g_CurrentSideWindow == SideWindow::Monitor) ? g_MonitorWidth - DPI(20) : 
                                ((g_CurrentSideWindow == SideWindow::Colorbot) ? DPI(550.0f) : DPI(230));
            ImGui::BeginChild("##SideScroll", ImVec2(scrollWidth, DPI(350)), false, ImGuiWindowFlags_None);



            if (g_CurrentSideWindow == SideWindow::Settings) {
                SetCursorPosY(GetCursorPosY() + DPI(5.0f));
                Label(T("APPLICATION THEME", "UYGULAMA TEMASI"));
                static bool themeOpen = false;
                const char* themeNames[] = { "Dark", "Light", "RGB", T("Custom", "Ozel"), "Blur" };
                SideCombo("##ThemeCombo", themeNames[(int)g_CurrentTheme], &themeOpen, DPI(ImVec2(200, 28)), sDraw, [&]() {
                    if (SideRoundedButton("Dark", DPI(ImVec2(200, 24)), sDraw)) { g_CurrentTheme = AppTheme::Dark; themeOpen = false; }
                    if (SideRoundedButton("Light", DPI(ImVec2(200, 24)), sDraw)) { g_CurrentTheme = AppTheme::Light; themeOpen = false; }
                    if (SideRoundedButton("RGB", DPI(ImVec2(200, 24)), sDraw)) { g_CurrentTheme = AppTheme::RGB; themeOpen = false; }
                    if (SideRoundedButton(T("Custom", "Ozel"), DPI(ImVec2(200, 24)), sDraw)) { g_CurrentTheme = AppTheme::Custom; themeOpen = false; }
                    if (SideRoundedButton("Blur", DPI(ImVec2(200, 24)), sDraw)) { g_CurrentTheme = AppTheme::Blur; themeOpen = false; }
                });

                if (g_CurrentTheme == AppTheme::Custom) {
                    Spacing();
                    Label(T("CUSTOM COLORS", "OZEL RENKLER"));
                    ColorEdit4(T("Main Color", "Ana Renk"), (float*)&g_CustomThemeMain, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel); 
                    SameLine(); Text(T("Main", "Ana"));
                    ColorEdit4(T("Bg Color", "Arkaplan"), (float*)&g_CustomThemeBg, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
                    SameLine(); Text(T("Bg", "Arka"));
                }
                
                if (g_CurrentTheme == AppTheme::Blur) {
                    Spacing();
                    Label(T("BLUR ACCENT COLOR", "BLUR VURGU RENGI"));
                    ColorEdit4(T("Accent Color", "Vurgu Rengi"), (float*)&g_BlurThemeAccent, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoLabel);
                    SameLine(); Text(T("Accent", "Vurgu"));
                }

                Spacing();
                Label(T("LANGUAGE", "DIL SECIMI"));
                static bool langOpen = false;
                const char* langName = (g_CurrentLang == AppLang::English) ? "English" : "Turkce";
                SideCombo("##LangCombo", langName, &langOpen, DPI(ImVec2(200, 28)), sDraw, [&]() {
                    if (SideRoundedButton("English", DPI(ImVec2(200, 24)), sDraw)) { g_CurrentLang = AppLang::English; langOpen = false; }
                    if (SideRoundedButton("Turkce", DPI(ImVec2(200, 24)), sDraw)) { g_CurrentLang = AppLang::Turkish; langOpen = false; }
                });

                Spacing();
                Label(T("BACKGROUND EFFECT", "ARKA PLAN EFEKTI"));
                static bool effectOpen = false;
                const char* effectNames[] = { "None", "Stars", "Snow", "Molecules", "Comets", "Bubbles", "Sperm", "Dildos" };
                SideCombo("##EffectCombo", effectNames[(int)g_CurrentEffect], &effectOpen, DPI(ImVec2(200, 28)), sDraw, [&]() {
                    for (int i = 0; i < 8; i++) {
                        if (SideRoundedButton(effectNames[i], DPI(ImVec2(200, 22)), sDraw)) { g_CurrentEffect = (BgEffect)i; effectOpen = false; }
                    }
                });
                Spacing();
                Label(T("MOUSE CURSOR", "MOUSE IMLECI"));
                static bool cursorOpen = false;
                const char* cursorNames[] = { T("Middle Finger", "Orta Parmak"), T("Blurred Circle", "Blurli Daire"), T("Modern Circle", "Modern Daire"), T("Normal", "Normal") };
                SideCombo("##CursorCombo", cursorNames[(int)g_CurrentCursor], &cursorOpen, DPI(ImVec2(200, 28)), sDraw, [&]() {
                    for (int i = 0; i < 4; i++) {
                        if (SideRoundedButton(cursorNames[i], DPI(ImVec2(200, 22)), sDraw)) { g_CurrentCursor = (AppCursor)i; cursorOpen = false; }
                    }
                });

                Spacing();
                
                // Audio Device Selection
                Label(T("DEFAULT SPEAKER", "VARSAYILAN HOPARLOR"));
                static bool audioListRefreshed = false;
                if (!audioListRefreshed) { RefreshDeviceLists(); audioListRefreshed = true; }
                
                // Show current selection
                std::string currentDevice = "Not Set";
                if (!g_DefaultSpeaker.empty()) {
                    currentDevice = ToString(g_DefaultSpeaker);
                    if (currentDevice.length() > 25) currentDevice = currentDevice.substr(0, 22) + "...";
                }
                PushFont(f.inter[0]);
                TextColored(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f), currentDevice.c_str());
                PopFont();
                
                // List audio devices
                for (size_t i = 0; i < g_AudioDevices.size() && i < 5; i++) { // Max 5 devices shown
                    std::wstring ws = g_AudioDevices[i];
                    std::string devName = ToString(ws);
                    // Skip CABLE devices (those are for input)
                    if (devName.find("CABLE") != std::string::npos) continue;
                    // Truncate long names
                    std::string displayName = devName;
                    if (displayName.length() > 20) displayName = displayName.substr(0, 17) + "...";
                    
                    if (SideRoundedButton(displayName.c_str(), DPI(ImVec2(200, 22)), sDraw)) {
                        g_DefaultSpeaker = g_AudioDevices[i];
                    }
                }
                
                if (SideRoundedButton(T("Refresh Devices", "Cihazlari Yenile"), DPI(ImVec2(200, 22)), sDraw)) {
                    RefreshDeviceLists();
                }
                Spacing();
 
                // Mic Device Selection
                Label(T("DEFAULT MIC", "VARSAYILAN MIKROFON"));
                
                // Show current selection
                std::string currentMic = "Not Set";
                if (!g_DefaultMic.empty()) {
                    currentMic = ToString(g_DefaultMic);
                    if (currentMic.length() > 25) currentMic = currentMic.substr(0, 22) + "...";
                }
                PushFont(f.inter[0]);
                TextColored(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f), currentMic.c_str());
                PopFont();
                
                // List mic devices
                for (size_t i = 0; i < g_MicDevices.size() && i < 5; i++) { // Max 5 devices shown
                    std::wstring ws = g_MicDevices[i];
                    std::string devName = ToString(ws);
                    if (devName.find("CABLE") != std::string::npos) continue; // Skip CABLE
                    std::string displayName = devName;
                    if (displayName.length() > 20) displayName = displayName.substr(0, 17) + "...";
                    
                    if (SideRoundedButton(displayName.c_str(), DPI(ImVec2(200, 22)), sDraw)) {
                        g_DefaultMic = g_MicDevices[i];
                    }
                }
                Spacing();

                // Music Path Selection
                Label(T("MUSIC FOLDER", "MUZIK KLASORU"));
                std::string currentPathDisp = g_MusicPath;
                if (currentPathDisp.length() > 25) currentPathDisp = "..." + currentPathDisp.substr(currentPathDisp.length() - 22);
                PushFont(f.inter[0]);
                TextColored(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f), currentPathDisp.c_str());
                PopFont();

                if (SideRoundedButton(T("Change Folder", "Klasörü Değiştir"), DPI(ImVec2(200, 24)), sDraw)) {
                    BROWSEINFOA bi = { 0 }; bi.lpszTitle = T("Select Music Folder", "Muzik Klasoru Secin");
                    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
                    if (pidl) {
                        char path[MAX_PATH];
                        if (SHGetPathFromIDListA(pidl, path)) {
                            g_MusicPath = path;
                            g_Playlist.clear();
                            for (auto& e : std::filesystem::directory_iterator(path)) {
                                std::string ex = e.path().extension().string(); std::transform(ex.begin(), ex.end(), ex.begin(), ::tolower);
                                if (ex == ".mp3" || ex == ".wav") g_Playlist.push_back(e.path().string());
                            }
                            SaveSettings(); // Auto-save on change
                        }
                        CoTaskMemFree(pidl);
                    }
                }
                Spacing();
                
                // Auto Login Toggle
                bool autoLogin = g_AutoLogin;
                if (InputToggle(T("Auto enter license ?", "Lisans otomatik girilsin mi ?"), &autoLogin)) {
                    g_AutoLogin = autoLogin;
                    SaveSettings(true); // Silent save
                }
                // FIX: Add explicit dummy spacing to ensure no overlap with next button
                ImGui::Dummy(ImVec2(0, DPI(10))); 
                Spacing();
                
                // Save & Reset buttons
                Label(T("ACTIONS", "ISLEMLER"));
                if (SideRoundedButton(T("Save Settings", "Ayarlari Kaydet"), DPI(ImVec2(200, 28)), sDraw)) {
                    SaveSettings();
                }

                if (g_SaveMessageTimer > 0.0f) {
                    g_SaveMessageTimer -= delta;
                    PushFont(f.inter[0]);
                    TextColored(ImVec4(0.2f, 1.0f, 0.3f, (std::min)(1.0f, g_SaveMessageTimer)), T("Settings Saved Successfully!", "Ayarlar Basariyla Kaydedildi!"));
                    PopFont();
                }
                if (SideRoundedButton(T("Reset to Default", "Varsayilana Don"), DPI(ImVec2(200, 28)), sDraw)) {
                    g_CurrentTheme = AppTheme::Dark;
                    g_CurrentLang = AppLang::English;
                    g_CurrentEffect = BgEffect::Stars;
                    g_DefaultSpeaker = L"";
                    g_DefaultMic = L"";
                }
                Spacing(); Spacing();
            }
 else if (g_CurrentSideWindow == SideWindow::Info) {
                PushFont(f.inter[0]); SetCursorPosY(GetCursorPosY() + DPI(5.0f));
                auto Section = [&](const char* title, const char* content) {
                    PushFont(f.inter[1]); TextColored(g_ThemeMain, title); PopFont();
                    PushStyleColor(ImGuiCol_Text, ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.8f));
                    TextWrapped(content); PopStyleColor(); Spacing();
                };
                Section(T("HOW TO USE", "NASIL KULLANILIR"), "");
                Section(T("-- BYPASS --", "-- BYPASS --"), T("- Click the Vanguard Bypass button,\n- the button color will turn orange\n- it will ask you to open the game\n- Open the game, you will hear 2 beeps while opening,\n- in the lobby, join a match fast, select agent\n- when the match starts, character visible,\n- press bypass button again, button turns green\n- you will hear 1 single and 3 rapid beeps\n- hearing the beeps means bypass is successful\n- When bypass is successful, button turns red\n- Press Stop VGC button, you will hear a beep\n- now you can open the cheat, press Inject the Cheat\n-- HAVE A GOOD GAME --\n- After match press Red bypass button\nrepeat the steps", 
                                      "- Vanguard Bypass butonuna tikla,\n- buton rengi turuncu olucak\n- oyunu acmani isteyecek\n- Oyunu ac oyun acilirken 2 bep sesi duyacaksin,\n- lobiye gelince hizlica maca gir, ajanini sec\n- mac basladiginda, karakter gozukunce\n- tekrar bypass butonuna bas buton yesil olcak\n- 1 tek 3 hizli bep sesi duyucaksin\n- bep sesini duydugunda bypass basarili demektir\n- Bypass basarili oldugunda buton kirmizi olucaktir\n- Stop VGC butonuna bas bep sesini duyucaksin\n- artik hileyi acabilirsin Inject the Cheat butonuna bas\n-- IYI OYUNLAR --\n- Mac sonu Kirmizi bypass butonuna bas\nislemleri tekrarla"));

                Section(T("-- ERRORS --", "-- HATALAR --"), T("- You won't get errors but\n- If you receive any error,\n- Perform the Safe Exit process.\n- Once completed, log in using bypass again.", 
                                                  "Hata almazsiniz ama\nHerhangi bir hata alirsaniz,\nGuvenli cikis islemini yapin.\nTamamlaninca tekrar bypass ile giris yapin."));


                PopFont();
            }
            else if (g_CurrentSideWindow == SideWindow::Monitor) {
                if (g_MonitorWidth == 0.0f) g_MonitorWidth = DPI(250.0f);
                float targetW = g_MonitorExpanded ? DPI(500.0f) : DPI(250.0f);
                g_MonitorWidth = ImLerp(g_MonitorWidth, targetW, delta * 9.0f);

                DrawMonitorPanel(sDraw, sWindow->Pos + DPI(ImVec2(10, 8)), ImVec2(g_MonitorWidth - DPI(20), sWindow->Size.y - DPI(20)));
            }
            else if (g_CurrentSideWindow == SideWindow::Instalock) {
                 Instalock::InitAssets();
                 
                 SetCursorPosY(GetCursorPosY() + DPI(5.0f));
                 // Center Title (Visual correction: shift left)
                 std::string title = "VALORANT INSTALOCKER";
                 float windowWidth = ImGui::GetWindowSize().x;
                 float titleW = CalcTextSize(title.c_str()).x;
                 SetCursorPosX(((windowWidth - titleW) * 0.5f) - DPI(10.0f));
                 Label(title.c_str());
                 // Reduced spacing
                 
                 // --- Role Selection (Centered with visual shift) ---
                 float roleIconSize = DPI(32.0f);
                 float roleSpacing = DPI(5.0f);
                 float totalRoleW = (Instalock::g_Roles.size() * roleIconSize) + ((Instalock::g_Roles.size() - 1) * roleSpacing);
                 
                 SetCursorPosX(((windowWidth - totalRoleW) * 0.5f) - DPI(10.0f));
                 
                 ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(roleSpacing, 0));
                 ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0)); 
                 ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0,0,0,0)); // No blue hover
                 ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0,0,0,0));  // No blue active
                 
                 for (const auto& role : Instalock::g_Roles) {
                     bool isSelected = (Instalock::g_SelectedRole == role.role);
                     ImVec4 tint = isSelected ? g_ThemeMain : ImVec4(1, 1, 1, 0.4f);
                     
                     ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, isSelected ? 2.0f : 1.0f);
                     ImGui::PushStyleColor(ImGuiCol_Border, isSelected ? g_ThemeMain : ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
                     
                     if (role.texture) {
                         // ImageButton ID must be unique
                         if (ImGui::ImageButton((role.name + "##role").c_str(), role.texture, ImVec2(roleIconSize, roleIconSize), ImVec2(0, 0), ImVec2(1, 1), ImVec4(0,0,0,0), tint)) {
                             Instalock::g_SelectedRole = role.role;
                         }
                     } else {
                         if (ImGui::Button(role.name.c_str(), ImVec2(roleIconSize, roleIconSize))) {
                             Instalock::g_SelectedRole = role.role;
                         }
                     }
                     if (ImGui::IsItemHovered()) ImGui::SetTooltip(role.name.c_str());
                     
                     ImGui::PopStyleColor(); // Border
                     ImGui::PopStyleVar();   // FrameSize
                     ImGui::SameLine();
                 }
                 ImGui::PopStyleColor(3); // Button, Hover, Active
                 ImGui::PopStyleVar();    // Spacing
                 ImGui::NewLine();
                 // Reduced spacing from Spacing() to nothing or small cursor move
                 SetCursorPosY(GetCursorPosY() + DPI(2.0f)); 

                 // --- Agent Grid ---
                 std::vector<int> visibleIndices;
                 for(int i=0; i<Instalock::g_Agents.size(); i++) {
                     if(Instalock::g_Agents[i].role == Instalock::g_SelectedRole) visibleIndices.push_back(i);
                 }
                 
                 if (!visibleIndices.empty()) {
                     float buttonSz = DPI(48.0f);
                     float itemGap = DPI(10.0f);
                     int cols = 4; // Force 4 columns
                     float gridW = (cols * buttonSz) + ((cols - 1) * itemGap);
                     
                     float padX = (windowWidth - gridW) * 0.5f;
                     if (padX < 0) padX = 0;
                     SetCursorPosX(padX);
                     
                     ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
                     ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
                     ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0,0,0,0));
                     ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0,0,0,0));
                     
                     if (ImGui::BeginTable("AgentGrid", cols)) {
                         for (int idx : visibleIndices) {
                             ImGui::TableNextColumn();
                             
                             bool isSelected = (Instalock::g_SelectedAgentIdx == idx);
                             ImVec4 borderCol = isSelected ? g_ThemeMain : ImVec4(0.3f, 0.3f, 0.3f, 1.0f);
                             ImVec4 tint = isSelected ? ImVec4(1,1,1,1) : ImVec4(1,1,1,0.7f);
                             
                             ImGui::PushStyleColor(ImGuiCol_Border, borderCol);
                             ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, isSelected ? 2.0f : 1.0f);
                             
                             std::string id = Instalock::g_Agents[idx].name + "##agent";
                             bool clicked = false;
                             
                             if (Instalock::g_Agents[idx].texture) {
                                 if (ImGui::ImageButton(id.c_str(), Instalock::g_Agents[idx].texture, ImVec2(buttonSz, buttonSz), ImVec2(0,0), ImVec2(1,1), ImVec4(0,0,0,0), tint)) {
                                     clicked = true;
                                 }
                             } else {
                                 if (ImGui::Button(id.c_str(), ImVec2(buttonSz, buttonSz))) {
                                     clicked = true;
                                 }
                             }
                             
                             if (clicked) {
                                 if (Instalock::g_SelectedAgentIdx == idx) Instalock::g_SelectedAgentIdx = -1; // Deselect
                                 else Instalock::g_SelectedAgentIdx = idx;
                             }
                             
                             ImGui::PopStyleVar(); 
                             ImGui::PopStyleColor();
                             
                             if (ImGui::IsItemHovered()) ImGui::SetTooltip(Instalock::g_Agents[idx].name.c_str());
                         }
                         ImGui::EndTable();
                     }
                     ImGui::PopStyleColor(3);
                     ImGui::PopStyleVar();
                 }
                 
                 // Compact Info Section
                 // Pull up slightly if grid pushed too far
                 SetCursorPosY(GetCursorPosY() - DPI(2.0f)); 
                 
                 float startX = DPI(20.0f); // Consistent left align for text
                 
                 PushFont(f.inter[0]);
                 
                 // Selected Agent
                 SetCursorPosX(startX);
                 TextColored(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f), "Agent:"); SameLine();
                 if (Instalock::g_SelectedAgentIdx != -1) {
                     TextColored(g_ThemeMain, Instalock::g_Agents[Instalock::g_SelectedAgentIdx].name.c_str());
                 } else {
                     TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "None");
                 }
                 
                 // Status - TIGHT spacing, minimal gap
                 // No SetCursorPosY modification -> Standard line height
                 SetCursorPosX(startX);
                 TextColored(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f), "Status:"); SameLine();
                 
                 ImVec4 statusCol = g_ThemeText;
                 if (Instalock::g_Status.find("LOCKING") != std::string::npos) statusCol = ImVec4(0, 1, 0, 1);
                 else if (Instalock::g_Status == "IDLE") statusCol = ImVec4(0.5f, 0.5f, 0.5f, 1);
                 
                 TextColored(statusCol, Instalock::g_Status.c_str());
                 PopFont();
                 
                 // Button immediately below - reduced gap
                 SetCursorPosY(GetCursorPosY() + DPI(2.0f)); 
                 
                 bool isLocking = Instalock::g_Locking;
                 float btnW = DPI(180.0f); // Slightly narrower
                 SetCursorPosX((windowWidth - btnW) * 0.5f);
                 
                 if (SideRoundedButton(isLocking ? T("STOP", "DURDUR") : T("START", "BASLAT"), ImVec2(btnW, DPI(28.0f)), sDraw)) {
                     if (isLocking) Instalock::Stop();
                     else Instalock::Start();
                 }
            }
            else if (g_CurrentSideWindow == SideWindow::HWID) {
                SetCursorPosY(GetCursorPosY() + DPI(5.0f));
                
                auto DrawItem = [&](const char* label, const std::string& val) {
                    float avail = GetContentRegionAvail().x;
                    
                    // Centered Label
                    PushFont(f.inter[0]); 
                    float labelW = CalcTextSize(label).x;
                    SetCursorPosX((avail - labelW) * 0.5f);
                    TextColored(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f), label);
                    PopFont();

                    // Box Container
                    float boxHeight = DPI(28.0f);
                    float copyBtnSize = DPI(20.0f); // Smaller button
                    float spacing = DPI(8.0f);
                    float boxWidth = avail - DPI(40.0f) - copyBtnSize - spacing; 
                    
                    SetCursorPosX(DPI(20));
                    
                    // Box Style
                    PushStyleColor(ImGuiCol_ChildBg, GetColorU32(colors::rect_col));
                    PushStyleColor(ImGuiCol_Border, GetColorU32(colors::Border));
                    PushStyleVar(ImGuiStyleVar_ScrollbarSize, DPI(3.0f)); 
                    PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(DPI(5.f), DPI(4.f))); 
                    
                    BeginChild(label, ImVec2(boxWidth, boxHeight), true, ImGuiWindowFlags_HorizontalScrollbar);
                    
                    PushFont(f.inter[0]);
                    TextColored(g_ThemeMain, val.c_str());
                    PopFont();
                    
                    EndChild();
                    PopStyleVar(2);
                    PopStyleColor(2);

                    // Copy Button
                    SameLine();
                    SetCursorPosY(GetCursorPosY() + (boxHeight - copyBtnSize) * 0.5f); // Vertically center button relative to box
                    SetCursorPosX(DPI(20) + boxWidth + spacing);
                    
                    // Transparent button, only icon visible usually
                    PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
                    PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0,0,0,0));
                    PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1,1,1,0.05f)); // Very subtle hover

                    if (ImGui::Button((std::string("##CPY") + label).c_str(), ImVec2(copyBtnSize, copyBtnSize))) {
                         ImGui::SetClipboardText(val.c_str());
                    }
                    PopStyleColor(3);

                    if (ImGui::IsItemVisible()) {
                        ImDrawList* d = GetWindowDrawList();
                        ImVec2 min = ImGui::GetItemRectMin();
                        ImVec2 max = ImGui::GetItemRectMax();
                        ImVec2 center = (min + max) * 0.5f;
                        ImU32 col = GetColorU32(ImGui::IsItemHovered() ? g_ThemeText : ImVec4(0.7f, 0.7f, 0.7f, 0.8f)); // Brighter when hovered
                        
                        float s = DPI(3.5f); // Half-size of the square (7x7 approx)
                        float off = DPI(1.5f); // Offset between squares

                        // Back Rect (Upper Left)
                        d->AddRect(center - ImVec2(s,s) - ImVec2(off, off), center + ImVec2(s,s) - ImVec2(off, off), col, DPI(1.0f), 0, 1.0f);
                        
                        // Masking Body for Front Rect (to make it look transparent but not clash lines)
                        // Actually, plain overlapping is fine for "delicate" wireframe look.
                        // Or we can fill the front rect with background color to obscure the back line.
                        
                        // Front Rect (Lower Right) - Filled with BG to hide back lines behind it
                        ImVec2 fMin = center - ImVec2(s,s) + ImVec2(off, off);
                        ImVec2 fMax = center + ImVec2(s,s) + ImVec2(off, off);
                        
                        d->AddRectFilled(fMin, fMax, GetColorU32(colors::Bg), DPI(1.0f)); // Clear behind
                        d->AddRect(fMin, fMax, col, DPI(1.0f), 0, 1.0f);
                    }

                    SetCursorPosY(GetCursorPosY() + DPI(5.0f));
                };

                DrawItem("[ CPU SERIAL ]", g_CpuSerial);
                DrawItem("[ BIOS SERIAL ]", g_BiosSerial);
                DrawItem("[ MOTHERBOARD SERIAL ]", g_MoboSerial);
                DrawItem("[ BIOS UUID ]", g_BiosUuid);
                DrawItem("[ DISK SERIAL ]", g_DiskSerial);
                DrawItem("[ TPM SERIAL ]", g_TpmSerial);
            }
            else if (g_CurrentSideWindow == SideWindow::Colorbot) {
                static const char* aimkeys[] = {
                    "None", "Left Mouse", "Right Mouse", "Cancel", "Middle Mouse", "Mouse 5", "Mouse 4", "", 
                    "Backspace", "Tab", "", "", "Clear", "Enter", "", "", "Shift", "Control", "Alt", "Pause", 
                    "Caps Lock", "", "", "", "", "", "", "Escape", "", "", "", "", "Space", "Page Up", 
                    "Page Down", "End", "Home", "Left Arrow", "Up Arrow", "Right Arrow", "Down Arrow", "", 
                    "", "", "Print Screen", "Insert", "Delete", "", "0", "1", "2", "3", "4", "5", "6", "7", 
                    "8", "9", "", "", "", "", "", "", "", "A", "B", "C", "D", "E", "F", "G", "H", "I", 
                    "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", 
                    "", "", "", "", "", "", "Numpad 0", "Numpad 1", "Numpad 2", "Numpad 3", "Numpad 4", 
                    "Numpad 5", "Numpad 6", "Numpad 7", "Numpad 8", "Numpad 9", "Multiply", "Add", "", 
                    "Subtract", "Decimal", "Divide", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", 
                    "F10", "F11", "F12"
                };

                static bool aimkey_waiting = false;
                static bool aimkey2_waiting = false;
                static bool triggerkey_waiting = false;

                ImDrawList* draw = GetWindowDrawList();
                ImVec2 pos = GetWindowPos();
                ImVec2 size = GetWindowSize();

                // UI COMPONENTS FOR COLORBOT
                auto Toggle = [&](const char* label, bool* v) {
                    ImVec2 p = GetCursorScreenPos();
                    float w = DPI(35), h = DPI(18);
                    if (InvisibleButton(label, ImVec2(w + CalcTextSize(label).x + DPI(10), h))) *v = !*v;
                    bool hov = IsItemHovered(); static std::map<std::string, float> anims;
                    anims[label] += ((*v ? 1.0f : 0.0f) - anims[label]) * delta * 12.0f;
                    
                    ImU32 bgCol = GetColorU32(ImLerp(ImVec4(0.15f, 0.15f, 0.15f, 1.0f), g_ThemeMain, anims[label]));
                    draw->AddRectFilled(p, p + ImVec2(w, h), bgCol, h * 0.5f);
                    draw->AddCircleFilled(p + ImVec2(h*0.5f + anims[label]*(w-h), h*0.5f), h*0.4f, IM_COL32_WHITE);
                    draw->AddText(p + ImVec2(w + DPI(8), (h - CalcTextSize(label).y) * 0.5f), GetColorU32(g_ThemeText), label);
                };

                auto CustomSliderBehavior = [&](const char* label, float* v, float min, float max, const char* format, bool isInt) {
                    ImGuiWindow* window = GetCurrentWindow();
                    ImGuiID id = window->GetID(label);
                    ImGuiStyle& style = GetStyle();
                    ImDrawList* draw = window->DrawList;

                    // 1. Draw Label and Value
                    char valBuf[32];
                    if (isInt) sprintf_s(valBuf, "%d", (int)*v);
                    else sprintf_s(valBuf, format, *v);

                    Text(label); 
                    SameLine(GetWindowWidth() - DPI(45));
                    TextDisabled(valBuf);

                    // 2. Slider Geometry
                    ImVec2 pos = GetCursorScreenPos();
                    float width = GetContentRegionAvail().x;
                    float height = DPI(16);
                    float barHeight = DPI(6);
                    ImRect frame(pos, pos + ImVec2(width, height));

                    ItemSize(frame, style.FramePadding.y);
                    if (!ItemAdd(frame, id)) return;

                    // 3. Interaction
                    bool hovered, held;
                    bool pressed = ButtonBehavior(frame, id, &hovered, &held);

                    if (held) {
                        float t = ImClamp((GetIO().MousePos.x - frame.Min.x) / width, 0.0f, 1.0f);
                        *v = min + t * (max - min);
                        if (isInt) *v = floorf(*v + 0.5f);
                    }

                    // 4. Drawing
                    float t = (*v - min) / (max - min);
                    ImVec2 barStart = frame.Min + ImVec2(0, (height - barHeight) * 0.5f);
                    ImVec2 barEnd = barStart + ImVec2(width, barHeight);
                    float rounding = barHeight * 0.5f;

                    // Background Bar
                    draw->AddRectFilled(barStart, barEnd, GetColorU32(ImVec4(0.15f, 0.15f, 0.15f, 1.0f)), rounding);
                    
                    // Progress Bar
                    if (t > 0.0f) {
                        draw->AddRectFilled(barStart, barStart + ImVec2(width * t, barHeight), GetColorU32(g_ThemeMain), rounding);
                    }

                    // Thumb (Grab) - White Circle
                    ImVec2 thumbPos = barStart + ImVec2(width * t, barHeight * 0.5f);
                    draw->AddCircleFilled(thumbPos, DPI(8), IM_COL32_WHITE);
                    draw->AddCircle(thumbPos, DPI(8), IM_COL32(0, 0, 0, 40), 0, 1.0f); // Subtle outline
                };

                auto StyledSlider = [&](const char* label, float* v, float min, float max, const char* format) {
                    CustomSliderBehavior(label, v, min, max, format, false);
                };

                auto StyledSliderInt = [&](const char* label, int* v, int min, int max, const char* format) {
                    float val = (float)*v;
                    CustomSliderBehavior(label, &val, (float)min, (float)max, format, true);
                    *v = (int)val;
                };



                auto RoundedBtn = [&](const char* label, ImVec2 btnSize) {
                    ImVec2 p = GetCursorScreenPos(); bool pr = InvisibleButton(label, btnSize);
                    bool hov = IsItemHovered(), act = IsItemActive(); static std::map<std::string, float> anims;
                    anims[label] += ((hov ? 1.0f : 0.0f) - anims[label]) * delta * 12.0f;
                    ImU32 col = GetColorU32(ImLerp(ImVec4(g_ThemeBg.x*1.5f, g_ThemeBg.y*1.5f, g_ThemeBg.z*1.5f, 1.0f), g_ThemeMain, anims[label]));
                    if (act) col = GetColorU32(g_ThemeMain);
                    draw->AddRectFilled(p, p + btnSize, col, 5.0f);
                    
                    const char* text_end = FindRenderedTextEnd(label);
                    ImVec2 ts = CalcTextSize(label, text_end); 
                    draw->AddText(p + (btnSize - ts)*0.5f, (anims[label] > 0.5f || act) ? IM_COL32_WHITE : GetColorU32(g_ThemeText), label, text_end);
                    return pr;
                };

                auto LodiasButton = [&](int& key, const char* label, ImVec2 btnSize) {
                    const char* preview = (key >= 0 && key < 124) ? aimkeys[key] : T("SELECT KEY", "TUS SECIN");
                    std::string keyText = preview ? preview : T("SELECT KEY", "TUS SECIN");
                    bool* waiting = (std::string(label) == "AimKey") ? &aimkey_waiting : 
                                   ((std::string(label) == "AimKey2") ? &aimkey2_waiting : &triggerkey_waiting);
                    if (*waiting) keyText = T("PRESS KEY", "TUS BAS");

                    // Append unique ID suffix from the label param (e.g. "None##AimKey")
                    std::string btnLabel = keyText + "##" + std::string(label);

                    if (RoundedBtn(btnLabel.c_str(), btnSize)) {
                        if (!(*waiting)) *waiting = true;
                    }

                    if (*waiting) {
                        // Use GetAsyncKeyState for global key detection (includes Mouse & Modifiers)
                        // Loop matches aimkeys array indices (0-123)
                        for (int i = 1; i < 124; i++) {
                            // Skip Left Mouse Button if the user is still holding it from the click
                            // (InvisibleButton triggers on Release, so this is just extra safety against bouncing)
                            if (i == VK_LBUTTON && ImGui::IsMouseDown(ImGuiMouseButton_Left)) continue;

                            if (GetAsyncKeyState(i) & 0x8000) {
                                key = i;
                                *waiting = false;
                                break;
                            }
                        }
                    }
                };

                // Style like PLAGUE but with Spotify Components
                float sidebarWidth = DPI(100.0f);
                SetCursorPos(DPI(ImVec2(10, 10)));
                BeginChild("##Sidebar", ImVec2(sidebarWidth, DPI(330)), false);
                const char* tabs[] = { T("Aimbot", "Aimbot"), T("Trigger", "Tetik"), T("Recoil", "Tepme"), T("Misc", "Diger"), T("Config", "Ayarlar") };
                for (int i = 0; i < 5; i++) {
                    if (RoundedBtn(tabs[i], ImVec2(sidebarWidth - DPI(5), DPI(35.0f)))) SelectedTab = i;
                    SetCursorPosY(GetCursorPosY() + DPI(8.0f));
                }
                EndChild();

                SameLine();
                BeginChild("##Content", ImVec2(size.x - sidebarWidth - DPI(30.0f), DPI(330)), false);
                SetCursorPos(DPI(ImVec2(10, 5)));
                PushStyleVar(ImGuiStyleVar_ItemSpacing, DPI(ImVec2(10, 10)));

                if (SelectedTab == 0) {
                    Toggle(T("Enable Aimbot", "Aimbot Aktif"), &cfg::aimbot_ativo);
                    SameLine(DPI(180));
                    Toggle(T("Draw FOV", "FOV Goster"), &cfg::draw_fov);
                    StyledSliderInt("FOV", &cfg::aimbot_fov, 1, 200, "%d");
                    StyledSlider(T("Smooth", "Yumusaklik"), &cfg::aimbot_smooth, 0.1f, 5.0f, "%.1f");
                    StyledSliderInt(T("Speed", "Hiz"), &cfg::speed, 1, 10, "%d");
                    StyledSliderInt(T("Sleep", "Bekleme"), &cfg::sleep, 0, 100, "%d ms");
                    Text(T("Keybinds", "Tus Atamalari"));
                    float btnW = (GetContentRegionAvail().x - DPI(10.0f)) * 0.5f;
                    LodiasButton(cfg::aimkey, "AimKey", ImVec2(btnW, DPI(30.0f)));
                    SameLine();
                    LodiasButton(cfg::aimkey2, "AimKey2", ImVec2(btnW, DPI(30.0f)));
                } else if (SelectedTab == 1) {
                    Toggle(T("Enable Triggerbot", "Triggerbot Aktif"), &cfg::triggerbot_ativo);
                    StyledSliderInt(T("Delay", "Gecikme"), &cfg::triggerbot_delay, 0, 100, "%d ms");
                    StyledSliderInt(T("FOV X", "FOV X"), &cfg::triggerbot_fovX, 1, 50, "%d");
                    StyledSliderInt(T("FOV Y", "FOV Y"), &cfg::triggerbot_fovY, 1, 50, "%d");
                    Text(T("Triggerbot Key", "Trigger Tusu"));
                    LodiasButton(cfg::triggerbot_key, "TriggerbotKey", ImVec2(GetContentRegionAvail().x, DPI(30.0f)));
                } else if (SelectedTab == 2) {
                    Toggle(T("Enable Recoil Control", "Sekmeme Aktif"), &cfg::recoil_ativo);
                    StyledSliderInt(T("Recoil Length", "Tepme Uzunlugu"), &cfg::recoil_length, 0, 100, "%d");
                    StyledSlider(T("Recoil Speed", "Tepme Hizi"), &cfg::recoil_speed, 0.001f, 1.0f, "%.3f");
                    StyledSliderInt(T("Recoil Sleep", "Tepme Bekleme"), &cfg::recoil_sleep, 0, 20, "%d ms");
                    StyledSliderInt(T("Time To Start", "Baslangic Suresi"), &cfg::time_to_start, 0, 500, "%d ms");
                    Text(T("Recoil Key", "Sekmeme Tusu"));
                    LodiasButton(cfg::recoil_key, "RecoilKey", ImVec2(GetContentRegionAvail().x, DPI(30.0f)));
                } else if (SelectedTab == 3) {
                    Text(T("Miscellaneous Settings", "Diger Ayarlar"));
                    StyledSliderInt(T("Head Offset X", "Kafa X"), &cfg::head_offset_x, -10, 10, "%d");
                    StyledSliderInt(T("Head Offset Y", "Kafa Y"), &cfg::head_offset_y, -10, 10, "%d");
                    Text(T("Theme Color Presets", "Renk Temalari"));
                    if (RoundedBtn(T("Purple", "Mor"), ImVec2(DPI(80), DPI(25)))) {
                         cfg::menorRGB[0] = 70; cfg::menorRGB[1] = 0; cfg::menorRGB[2] = 120;
                         cfg::maiorRGB[0] = 255; cfg::maiorRGB[1] = 190; cfg::maiorRGB[2] = 255;
                         cfg::menorHSV[0] = 270; cfg::menorHSV[1] = 38; cfg::menorHSV[2] = 40;
                         cfg::maiorHSV[0] = 310; cfg::maiorHSV[1] = 100; cfg::maiorHSV[2] = 100;
                         cfg::color_mode = 0;
                    }
                    SameLine();
                    if (RoundedBtn(T("Yellow", "Sari"), ImVec2(DPI(80), DPI(25)))) {
                         cfg::menorRGB[0] = 168; cfg::menorRGB[1] = 168; cfg::menorRGB[2] = 0;
                         cfg::maiorRGB[0] = 255; cfg::maiorRGB[1] = 255; cfg::maiorRGB[2] = 110;
                         cfg::menorHSV[0] = 55; cfg::menorHSV[1] = 5; cfg::menorHSV[2] = 70;
                         cfg::maiorHSV[0] = 65; cfg::maiorHSV[1] = 100; cfg::maiorHSV[2] = 100;
                         cfg::color_mode = 2;
                    }
                    SameLine();
                    if (RoundedBtn(T("Red", "Kirmizi"), ImVec2(DPI(80), DPI(25)))) {
                         cfg::menorRGB[0] = 225; cfg::menorRGB[1] = 45; cfg::menorRGB[2] = 45;
                         cfg::maiorRGB[0] = 255; cfg::maiorRGB[1] = 136; cfg::maiorRGB[2] = 136;
                         cfg::menorHSV[0] = 0; cfg::menorHSV[1] = 37; cfg::menorHSV[2] = 70;
                         cfg::maiorHSV[0] = 10; cfg::maiorHSV[1] = 80; cfg::maiorHSV[2] = 100;
                         cfg::color_mode = 3;
                    }
                    StyledSliderInt(T("Color Mode", "Renk Modu"), &cfg::color_mode, 0, 1, "%d");
                } else if (SelectedTab == 4) {
                    Text(T("Configuration", "Konfigurasyon"));
                    Spacing();
                    
                    if (RoundedBtn(T("Save Config", "Ayarlari Kaydet"), ImVec2(GetContentRegionAvail().x, DPI(30)))) {
                        SaveSettings();
                    }
                    SetCursorPosY(GetCursorPosY() + DPI(10.0f));
                    
                    if (RoundedBtn(T("Load Config", "Ayarlari Yukle"), ImVec2(GetContentRegionAvail().x, DPI(30)))) {
                        char exePath[MAX_PATH];
                        GetModuleFileNameA(NULL, exePath, MAX_PATH);
                        std::string settingsPath = std::filesystem::path(exePath).parent_path().string() + "\\settings.cfg";
                        std::ifstream conf(settingsPath);
                        if (conf.is_open()) {
                            std::string line;
                            std::vector<std::string> lines;
                            while (std::getline(conf, line)) lines.push_back(line);
                            conf.close();

                            size_t idx = 0;
                            auto GetLine = [&]() -> std::string {
                                if (idx >= lines.size()) return "";
                                std::string l = lines[idx++];
                                size_t pos = l.find('=');
                                if (pos != std::string::npos) {
                                    return TrimString(l.substr(pos + 1));
                                }
                                return l;
                            };

                            try {
                                if (idx < lines.size()) g_CurrentTheme = (AppTheme)std::stoi(GetLine());
                                if (idx < lines.size()) g_CurrentLang = (AppLang)std::stoi(GetLine());
                                if (idx < lines.size()) g_CurrentEffect = (BgEffect)std::stoi(GetLine());
                                if (idx < lines.size()) g_CurrentCursor = (AppCursor)std::stoi(GetLine());

                                if (idx < lines.size()) {
                                    std::string colStr = GetLine();
                                    sscanf_s(colStr.c_str(), "%f %f %f %f", &g_CustomThemeMain.x, &g_CustomThemeMain.y, &g_CustomThemeMain.z, &g_CustomThemeMain.w);
                                }
                                if (idx < lines.size()) {
                                    std::string colStr = GetLine();
                                    sscanf_s(colStr.c_str(), "%f %f %f %f", &g_CustomThemeBg.x, &g_CustomThemeBg.y, &g_CustomThemeBg.z, &g_CustomThemeBg.w);
                                }
                                if (idx < lines.size()) {
                                    std::string colStr = GetLine();
                                    sscanf_s(colStr.c_str(), "%f %f %f %f", &g_BlurThemeAccent.x, &g_BlurThemeAccent.y, &g_BlurThemeAccent.z, &g_BlurThemeAccent.w);
                                }
                            } catch (...) {}

                            // Audio and Paths (ignore results but consume lines)
                            GetLine(); GetLine(); GetLine(); GetLine(); GetLine(); GetLine();

                            auto ParseLine = [&](auto&& fn) {
                                if (idx < lines.size()) {
                                    std::stringstream ss(GetLine());
                                    ss.imbue(std::locale::classic());
                                    fn(ss);
                                }
                            };

                            ParseLine([&](std::stringstream& ss){ ss >> cfg::aimbot_ativo >> cfg::aimbot_fov >> cfg::aimbot_smooth >> cfg::speed >> cfg::sleep; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::triggerbot_ativo >> cfg::triggerbot_delay >> cfg::triggerbot_fovX >> cfg::triggerbot_fovY; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::recoil_ativo >> cfg::recoil_length >> cfg::recoil_speed >> cfg::recoil_sleep >> cfg::time_to_start; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::aimkey >> cfg::aimkey2 >> cfg::triggerbot_key >> cfg::recoil_key; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::head_offset_x >> cfg::head_offset_y; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::color_mode >> cfg::run_background; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::menorRGB[0] >> cfg::menorRGB[1] >> cfg::menorRGB[2]; });
                            ParseLine([&](std::stringstream& ss){ ss >> cfg::maiorRGB[0] >> cfg::maiorRGB[1] >> cfg::maiorRGB[2]; });
                            
                            g_IsConfigLoaded = true;
                            BackupColorbotState();
                        }
                    }
                    
                    SetCursorPosY(GetCursorPosY() + DPI(20.0f));
                    SetCursorPosY(GetCursorPosY() + DPI(20.0f));
                    TextWrapped(T("Should Colorbot continue running when this window is closed?", "Pencere kapandiginda Colorbot calismaya devam etsin mi?"));
                    Toggle(T("Run in Background", "Arkaplanda Calis"), &cfg::run_background);
                }

                PopStyleVar();
                EndChild();
            }



            ImGui::EndChild();
            // --- Scrollable Area End ---

            ImGui::PopClipRect(); ImGui::End();
            ImGui::PopStyleVar();
        }



        float mainWidth = DPI(570.0f); 
        float sideWidth = (g_CurrentSideWindow == SideWindow::Monitor && g_SideAnim > 0.1f) ? g_MonitorWidth : 
                          ((g_CurrentSideWindow == SideWindow::Colorbot && g_SideAnim > 0.1f) ? mainWidth : DPI(250.0f));
        float gap = DPI(1.0f);
        float dynamicWidth = mainWidth + (g_SideAnim * (sideWidth + gap));

        // --- TOP TAB RENDERING ---
        if (g_TopTabAnim > 0.0f) {
            Gui::TopBegin("TopTab", ImVec2(dynamicWidth, DPI(80)));
            ImGuiWindow* tWindow = GetCurrentWindow(); ImDrawList* tDraw = tWindow->DrawList;
            ImVec2 tPos = tWindow->Pos; ImVec2 tSize = tWindow->Size;

            for (size_t i = 0; i < stars.size(); i++) {
                auto& s = stars[i];
                ImVec2 effectPos = tPos + ImVec2(fmodf(s.pos.x * 1.5f, tSize.x), fmodf(s.pos.y * 0.3f, tSize.y));
                float effectAlpha = s.alpha * 0.3f * g_TopTabAnim;
                switch (g_CurrentEffect) {
                case BgEffect::Stars:
                    tDraw->AddLine(effectPos, effectPos - ImVec2(s.len * 0.8f, s.len * 0.3f), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)), 1.2f);
                    break;
                case BgEffect::Snow:
                    tDraw->AddCircleFilled(effectPos, 1.0f, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)));
                    break;
                case BgEffect::Molecules:
                    if (i % 2 == 0) tDraw->AddCircleFilled(effectPos, 2.5f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    break;
                case BgEffect::Comets:
                    if (i % 8 == 0) tDraw->AddLine(effectPos, effectPos + ImVec2(s.len * 1.5f, -s.len * 0.5f), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 1.5f);
                    break;
                case BgEffect::Bubbles:
                    if (i % 2 == 0) tDraw->AddCircle(effectPos, 1.5f + s.len * 0.08f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 0, 1.0f);
                    break;
                case BgEffect::Sperm:
                    if (i % 3 == 0) tDraw->AddCircleFilled(effectPos, 1.5f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                    break;
                }
            }
            ImGui::PopClipRect();
            ImGui::End();
        }

        if (g_MusicAnim > 0.001f) {
            std::string mode = MusicCmd("status mymusic mode");
            if (mode == "playing") g_IsPlaying = true; else g_IsPlaying = false;
            
            std::string posStr = MusicCmd("status mymusic position");
            float mciPos = 0;
            if (!posStr.empty()) {
                std::string cleanPos;
                for (char c : posStr) if (std::isdigit(c)) cleanPos += c;
                if (!cleanPos.empty()) mciPos = (float)atoll(cleanPos.c_str());
            }

            // MCI 'status position' with 'time format milliseconds' is the absolute truth for current time.
            // Using it directly for 'curMs' ensures the timer moves at real-time speed (1:1).
            curMs = mciPos;
            
            // Calculate progress based on the duration we found from Shell (totMs).
            // This ensures the progress bar and timer are perfectly synchronized visually.
            if (totMs > 0) {
                g_MusicProgress = std::clamp(curMs / totMs, 0.0f, 1.0f);
            }
            
            // Auto-next track logic
        if (curMs >= totMs - 800 && g_IsPlaying && !g_Playlist.empty()) {
            if (g_RepeatMode) {
                PlayTrack(g_CurrentTrackIdx);
            } else if (g_ShuffleMode) {
                int randIdx = rand() % g_Playlist.size();
                if (randIdx == g_CurrentTrackIdx && g_Playlist.size() > 1) randIdx = (randIdx + 1) % g_Playlist.size();
                PlayTrack(randIdx);
            } else {
                PlayTrack((g_CurrentTrackIdx + 1) % g_Playlist.size());
            }
        }

        Gui::BottomBegin("Music", ImVec2(dynamicWidth, DPI(80)));
        ImGuiWindow* mWindow = GetCurrentWindow(); ImDrawList* mDraw = mWindow->DrawList;
        ImVec2 mPos = mWindow->Pos; ImVec2 mSize = mWindow->Size;

        // --- Draw Effects on Music Panel ---
        for (size_t i = 0; i < stars.size(); i++) {
            auto& s = stars[i];
            ImVec2 effectPos = mPos + ImVec2(fmodf(s.pos.x * 1.5f, mSize.x), fmodf(s.pos.y * 0.3f, mSize.y));
            float effectAlpha = s.alpha * 0.3f * g_MusicAnim;
            switch (g_CurrentEffect) {
            case BgEffect::Stars:
                mDraw->AddLine(effectPos, effectPos - ImVec2(s.len * 0.8f, s.len * 0.3f), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)), 1.2f);
                break;
            case BgEffect::Snow:
                mDraw->AddCircleFilled(effectPos, 1.0f, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, effectAlpha)));
                break;
            case BgEffect::Molecules:
                if (i % 2 == 0) mDraw->AddCircleFilled(effectPos, 2.5f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                break;
            case BgEffect::Comets:
                if (i % 8 == 0) mDraw->AddLine(effectPos, effectPos + ImVec2(s.len * 1.5f, -s.len * 0.5f), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 1.5f);
                break;
            case BgEffect::Bubbles:
                if (i % 2 == 0) mDraw->AddCircle(effectPos, 1.5f + s.len * 0.08f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)), 0, 1.0f);
                break;
            case BgEffect::Sperm:
                if (i % 3 == 0) mDraw->AddCircleFilled(effectPos, 1.5f, GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, effectAlpha)));
                break;
            }
        }

        // --- Album Art / Song Thumbnail ---
        ImVec2 thumbPos = mPos + DPI(ImVec2(25, 23));
        float thumbSize = DPI(30);
        if (g_CurrentSongThumb) {
            mDraw->AddImageRounded(g_CurrentSongThumb, thumbPos, thumbPos + ImVec2(thumbSize, thumbSize), {0,0}, {1,1}, IM_COL32_WHITE, 5.0f);
        } else {
            // Placeholder music icon
            mDraw->AddRectFilled(thumbPos, thumbPos + ImVec2(thumbSize, thumbSize), GetColorU32(ImVec4(0.2f,0.2f,0.2f,0.5f)), 5.0f);
            mDraw->AddCircleFilled(thumbPos + ImVec2(thumbSize/2, thumbSize/2 + DPI(4)), DPI(4), GetColorU32(g_ThemeMain));
            mDraw->AddLine(thumbPos + ImVec2(thumbSize/2 + DPI(3), thumbSize/2 + DPI(4)), thumbPos + ImVec2(thumbSize/2 + DPI(3), thumbSize/2 - DPI(6)), GetColorU32(g_ThemeMain), 1.5f);
        }

        float titleAreaWidth = DPI(120); // Reduced to fit thumbnail
        ImVec2 titlePos = thumbPos + ImVec2(thumbSize + DPI(10), 0);
        ImGui::PushClipRect(titlePos, titlePos + ImVec2(titleAreaWidth, DPI(30)), true);
        PushFont(f.inter[1]); ImVec2 textSize = ImGui::CalcTextSize(g_CurrentSong.c_str());
        float textOffset = 0;
        if (textSize.x > titleAreaWidth) {
            float range = textSize.x - titleAreaWidth + DPI(20);
            textOffset = fmodf((float)ImGui::GetTime() * 40.0f, range + DPI(40));
            if (textOffset > range) textOffset = range;
        }
        mDraw->AddText(titlePos - ImVec2(textOffset, 0), GetColorU32(g_ThemeText), g_CurrentSong.c_str());
        PopFont(); ImGui::PopClipRect();

        ImVec2 ctrlCenter = mPos + ImVec2(mSize.x / 2.0f, DPI(30));
        float spacing = DPI(35.0f);
        auto ControlButton = [&](const char* id, ImVec2 pos, auto drawFunc) {
            SetCursorScreenPos(pos - DPI(ImVec2(12, 12))); InvisibleButton(id, DPI(ImVec2(24, 24)));
            bool hov = IsItemHovered(); static std::map<std::string, float> anims;
            anims[id] += ((hov ? 1.0f : 0.0f) - anims[id]) * delta * 12.0f;
            ImU32 col = GetColorU32(ImLerp(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), g_ThemeMain, anims[id]));
            drawFunc(pos, col); return IsItemClicked();
        };

        // Active toggle button helper
        auto ToggleButton = [&](const char* id, ImVec2 pos, bool active, auto drawFunc) -> bool {
            SetCursorScreenPos(pos - DPI(ImVec2(12, 12))); InvisibleButton(id, DPI(ImVec2(24, 24)));
            bool hov = IsItemHovered(); static std::map<std::string, float> anims;
            anims[id] += ((hov ? 1.0f : 0.0f) - anims[id]) * delta * 12.0f;
            ImU32 col = active ? GetColorU32(g_ThemeMain) : GetColorU32(ImLerp(ImVec4(0.4f, 0.4f, 0.4f, 1.0f), g_ThemeMain, anims[id]));
            drawFunc(pos, col); return IsItemClicked();
        };

        // 1. Shuffle
        if (ToggleButton("##Shuf", ctrlCenter - ImVec2(spacing * 2.5f, 0), g_ShuffleMode, [&](ImVec2 p, ImU32 c) {
            float s = DPI(1.0f);
            // Spotify style shuffle (curved intertwined arrows)
            mDraw->AddBezierQuadratic(p + ImVec2(-7 * s, 4 * s), p + ImVec2(0, 4 * s), p + ImVec2(0, 0), c, 1.8f);
            mDraw->AddBezierQuadratic(p + ImVec2(0, 0), p + ImVec2(0, -4 * s), p + ImVec2(7 * s, -4 * s), c, 1.8f);
            
            mDraw->AddBezierQuadratic(p + ImVec2(-7 * s, -4 * s), p + ImVec2(0, -4 * s), p + ImVec2(0, -1 * s), c, 1.8f);
            mDraw->AddBezierQuadratic(p + ImVec2(0, 1 * s), p + ImVec2(0, 4 * s), p + ImVec2(7 * s, 4 * s), c, 1.8f);

            mDraw->AddTriangleFilled(p + ImVec2(7 * s, -4 * s), p + ImVec2(3 * s, -7 * s), p + ImVec2(3 * s, -1 * s), c);
            mDraw->AddTriangleFilled(p + ImVec2(7 * s, 4 * s), p + ImVec2(3 * s, 1 * s), p + ImVec2(3 * s, 7 * s), c);
        })) {
            g_ShuffleMode = !g_ShuffleMode;
            if (g_ShuffleMode) g_RepeatMode = false;
        }

        // 2. Previous
        if (ControlButton("##Prev", ctrlCenter - ImVec2(spacing * 1.3f, 0), [&](ImVec2 p, ImU32 c) {
            float s = DPI(1.0f);
            mDraw->AddTriangleFilled(p + ImVec2(3 * s, -7 * s), p + ImVec2(3 * s, 7 * s), p + ImVec2(-6 * s, 0), c);
            mDraw->AddRectFilled(p + ImVec2(-9 * s, -7 * s), p + ImVec2(-6 * s, 7 * s), c, 1.0f);
        })) { if (!g_Playlist.empty()) PlayTrack((g_CurrentTrackIdx - 1 + g_Playlist.size()) % g_Playlist.size()); }

        // 3. Play/Pause
        SetCursorScreenPos(ctrlCenter - DPI(ImVec2(22, 22)));
        if (InvisibleButton("##PlayPause", DPI(ImVec2(44, 44)))) {
            if (!g_Playlist.empty()) {
                if (g_IsPlaying) MusicCmd("pause mymusic");
                else { if (g_CurrentTrackIdx == -1) PlayTrack(0); else MusicCmd("resume mymusic"); }
            }
        }
        bool ppHov = IsItemHovered(); static float ppAnim = 0.0f;
        ppAnim += ((ppHov ? 1.0f : 0.0f) - ppAnim) * delta * 12.0f;
        ImU32 ppCol = GetColorU32(ImLerp(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.9f), g_ThemeMain, ppAnim));

        if (g_IsPlaying) {
            mDraw->AddRectFilled(ctrlCenter + DPI(ImVec2(-5, -8)), ctrlCenter + DPI(ImVec2(-1, 8)), ppCol, 2.0f);
            mDraw->AddRectFilled(ctrlCenter + DPI(ImVec2(1, -8)), ctrlCenter + DPI(ImVec2(5, 8)), ppCol, 2.0f);
        } else {
            mDraw->AddTriangleFilled(ctrlCenter + DPI(ImVec2(-4, -9)), ctrlCenter + DPI(ImVec2(-4, 9)), ctrlCenter + DPI(ImVec2(10, 0)), ppCol);
        }

        // 4. Next
        if (ControlButton("##Next", ctrlCenter + ImVec2(spacing * 1.3f, 0), [&](ImVec2 p, ImU32 c) {
            float s = DPI(1.0f);
            mDraw->AddTriangleFilled(p + ImVec2(-3 * s, -7 * s), p + ImVec2(-3 * s, 7 * s), p + ImVec2(6 * s, 0), c);
            mDraw->AddRectFilled(p + ImVec2(6 * s, -7 * s), p + ImVec2(9 * s, 7 * s), c, 1.0f);
        })) { if (!g_Playlist.empty()) PlayTrack((g_CurrentTrackIdx + 1) % g_Playlist.size()); }

        // 5. Repeat
        if (ToggleButton("##Rep", ctrlCenter + ImVec2(spacing * 2.5f, 0), g_RepeatMode, [&](ImVec2 p, ImU32 c) {
            float s = DPI(1.0f);
            // Spotify style repeat (rounded loop with one arrow)
            mDraw->AddRect(p + ImVec2(-8 * s, -5 * s), p + ImVec2(8 * s, 5 * s), c, 3.0f, 0, 1.8f);
            mDraw->AddRectFilled(p + ImVec2(4 * s, -7 * s), p + ImVec2(10 * s, -2 * s), GetColorU32(g_ThemeBg)); // Gap for arrow
            mDraw->AddTriangleFilled(p + ImVec2(9 * s, -5 * s), p + ImVec2(5 * s, -8 * s), p + ImVec2(5 * s, -2 * s), c);
        })) {
            g_RepeatMode = !g_RepeatMode;
            if (g_RepeatMode) g_ShuffleMode = false;
        }

        // Folder (moved right)
        if (ControlButton("##Fold", ctrlCenter + ImVec2(spacing * 4.0f, 0), [&](ImVec2 p, ImU32 c) {
            mDraw->AddRect(p + DPI(ImVec2(-8, -5)), p + DPI(ImVec2(8, 6)), c, 1.0f); 
            mDraw->AddRectFilled(p + DPI(ImVec2(-8, -7)), p + DPI(ImVec2(-2, -5)), c, 1.0f);
        })) {
            BROWSEINFOA bi = {0}; bi.lpszTitle = T("Select Music Folder", "Muzik Klasoru Secin");
            LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
            if (pidl) {
                char path[MAX_PATH];
                if (SHGetPathFromIDListA(pidl, path)) {
                    g_MusicPath = path;
                    g_Playlist.clear(); int count = 0;
                    try {
                        for (auto& e : fs::directory_iterator(path, fs::directory_options::skip_permission_denied)) {
                            if (count++ > 5000) break;
                            try {
                                if (!e.is_regular_file()) continue;
                                std::string ex = e.path().extension().string(); std::transform(ex.begin(), ex.end(), ex.begin(), ::tolower);
                                if (ex == ".mp3" || ex == ".wav") g_Playlist.push_back(e.path().string());
                            } catch(...) { continue; }
                        }
                    } catch(...) {}
                    if (!g_Playlist.empty()) PlayTrack(0);
                    SaveSettings();
                }
                CoTaskMemFree(pidl);
            }
        }

        // Volume slider (right side)
        ImVec2 volPos = mPos + ImVec2(mSize.x - DPI(105), DPI(28));
        float volWidth = DPI(45);
        // Speaker icon
        ImVec2 spkPos = volPos - ImVec2(DPI(18), 0);
        ImU32 spkCol = GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.7f));
        mDraw->AddRectFilled(spkPos + DPI(ImVec2(-4,-3)), spkPos + DPI(ImVec2(0,3)), spkCol);
        mDraw->AddTriangleFilled(spkPos + DPI(ImVec2(-1,-6)), spkPos + DPI(ImVec2(-1,6)), spkPos + DPI(ImVec2(5,0)), spkCol);
        if (g_Volume > 30) mDraw->AddBezierQuadratic(spkPos+DPI(ImVec2(6,-3)), spkPos+DPI(ImVec2(9,0)), spkPos+DPI(ImVec2(6,3)), spkCol, 1.5f);
        if (g_Volume > 60) mDraw->AddBezierQuadratic(spkPos+DPI(ImVec2(8,-5)), spkPos+DPI(ImVec2(12,0)), spkPos+DPI(ImVec2(8,5)), spkCol, 1.5f);
        // Volume bar
        mDraw->AddRectFilled(volPos, volPos + ImVec2(volWidth, DPI(3)), GetColorU32(ImVec4(0.4f,0.4f,0.4f,0.5f)), 1.5f);
        mDraw->AddRectFilled(volPos, volPos + ImVec2(volWidth * (g_Volume/100.0f), DPI(3)), GetColorU32(g_ThemeMain), 1.5f);
        mDraw->AddCircleFilled(volPos + ImVec2(volWidth * (g_Volume/100.0f), DPI(1.5f)), DPI(4), GetColorU32(g_ThemeMain));
        // Volume interaction
        SetCursorScreenPos(volPos - DPI(ImVec2(5, 8)));
        if (InvisibleButton("##Vol", ImVec2(volWidth + DPI(10), DPI(16)))) {
            float newVol = std::clamp((GetIO().MousePos.x - volPos.x) / volWidth * 100.0f, 0.0f, 100.0f);
            g_Volume = (int)newVol;
            MusicCmd("setaudio mymusic volume to " + std::to_string(g_Volume * 10));
        }
        if (IsItemActive()) {
            float newVol = std::clamp((GetIO().MousePos.x - volPos.x) / volWidth * 100.0f, 0.0f, 100.0f);
            if ((int)newVol != g_Volume) {
                g_Volume = (int)newVol;
                MusicCmd("setaudio mymusic volume to " + std::to_string(g_Volume * 10));
            }
        }

        // Microphone button (next to volume)
        ImVec2 micPos = mPos + ImVec2(mSize.x - DPI(35), DPI(28));
        SetCursorScreenPos(micPos - DPI(ImVec2(12, 12)));
        if (InvisibleButton("##MicBtn", DPI(ImVec2(24, 24)))) {
            g_MicMode = !g_MicMode;
            // Toggle VB-Cable routing
            ToggleVBCableMicMode(g_MicMode);
            // Restart music to use new audio device
            if (g_CurrentTrackIdx >= 0 && !g_Playlist.empty()) {
                float savedPos = curMs;
                bool wasPlaying = g_IsPlaying;
                MusicCmd("close mymusic wait");
                Sleep(100); // Wait for device switch
                std::string fullPath = g_Playlist[g_CurrentTrackIdx];
                MusicCmd("open \"" + fullPath + "\" alias mymusic wait");
                MusicCmd("set mymusic time format milliseconds");
                MusicCmd("setaudio mymusic volume to " + std::to_string(g_Volume * 10));
                if (savedPos > 0) MusicCmd("seek mymusic to " + std::to_string((long)savedPos));
                if (wasPlaying) MusicCmd("play mymusic");
            }
        }
        bool micHov = IsItemHovered(); static float micAnim = 0.0f;
        micAnim += ((micHov ? 1.0f : 0.0f) - micAnim) * delta * 12.0f;
        ImU32 micCol = g_MicMode ? GetColorU32(g_ThemeMain) : GetColorU32(ImLerp(ImVec4(0.4f, 0.4f, 0.4f, 1.0f), g_ThemeMain, micAnim));
        // Draw microphone icon
        mDraw->AddCircleFilled(micPos + DPI(ImVec2(0, -4)), DPI(5), micCol); // Mic head
        mDraw->AddRectFilled(micPos + DPI(ImVec2(-3, 1)), micPos + DPI(ImVec2(3, 4)), micCol, DPI(2)); // Mic body
        mDraw->AddLine(micPos + DPI(ImVec2(0, 4)), micPos + DPI(ImVec2(0, 8)), micCol, 2.0f); // Mic stand
        mDraw->AddLine(micPos + DPI(ImVec2(-4, 8)), micPos + DPI(ImVec2(4, 8)), micCol, 2.0f); // Mic base
        // Sound waves when active
        if (g_MicMode) {
            mDraw->AddBezierQuadratic(micPos+DPI(ImVec2(6,-6)), micPos+DPI(ImVec2(9,-4)), micPos+DPI(ImVec2(6,-2)), micCol, 1.5f);
            mDraw->AddBezierQuadratic(micPos+DPI(ImVec2(8,-8)), micPos+DPI(ImVec2(12,-4)), micPos+DPI(ImVec2(8,0)), micCol, 1.5f);
        }

        float bw = mSize.x - DPI(120); ImVec2 bs = mPos + ImVec2((mSize.x - bw)/2.0f, DPI(65));
        mDraw->AddRectFilled(bs, bs+ImVec2(bw, DPI(3)), GetColorU32(ImVec4(0.4f,0.4f,0.4f,0.4f)), 1.5f);
        mDraw->AddRectFilled(bs, bs+ImVec2(bw * g_MusicProgress, DPI(3)), GetColorU32(g_ThemeMain), 1.5f);
        
        SetCursorScreenPos(bs - DPI(ImVec2(0, 10)));
        InvisibleButton("##Seek", {bw, DPI(20)});
        if (IsItemActive() && totMs > 0) {
            g_MusicProgress = std::clamp((GetIO().MousePos.x - bs.x) / bw, 0.0f, 1.0f);
            float targetMs = g_MusicProgress * totMs;
            
            long seekTarget = (long)targetMs;
            
            static float lastSeekTime = 0;
            if (ImGui::GetTime() - lastSeekTime > 0.05f) { // Throttling to avoid MCI lag
                MusicCmd("seek mymusic to " + std::to_string(seekTarget));
                if (g_IsPlaying) MusicCmd("play mymusic");
                lastSeekTime = (float)ImGui::GetTime();
            }
            
            curMs = targetMs;
        }

        // Draw progress thumb (circle) - match image aesthetics
        ImVec2 progressThumbPos = bs + ImVec2(bw * g_MusicProgress, DPI(1.5f));
        mDraw->AddCircleFilled(progressThumbPos, DPI(5.5f), GetColorU32(g_ThemeMain));
        mDraw->AddCircle(progressThumbPos, DPI(5.5f), IM_COL32(255, 255, 255, 200), 32, 1.2f);
        auto FMT = [](float ms) {
            if (ms<0||std::isnan(ms)) ms=0; int s=(int)(ms/1000); char b[16]; sprintf_s(b,"%d:%02d",s/60,s%60); return std::string(b);
        };
        PushFont(f.inter[0]);
        mDraw->AddText(bs - DPI(ImVec2(45, 5)), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.7f)), FMT(curMs).c_str());
        mDraw->AddText(bs + ImVec2(bw + DPI(10), -DPI(5)), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.7f)), FMT(totMs).c_str());
        PopFont(); ImGui::PopClipRect(); ImGui::End();
    }
    AdjustDpi(0.6f, 1.4f, 0.4);

    // --- CUSTOM MOUSE CURSOR ---
    if (g_CurrentCursor == AppCursor::Normal) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
        return;
    }

    ImGui::SetMouseCursor(ImGuiMouseCursor_None); // Hide hardware cursor
    ImVec2 mousePos = GetIO().MousePos;
    ImDrawList* fgDraw = GetForegroundDrawList();

    static float cursorClickAnim = 0.0f;
    cursorClickAnim += ((IsMouseDown(0) ? 1.0f : 0.0f) - cursorClickAnim) * delta * 15.0f;

    ImU32 col = GetColorU32(g_ThemeMain);
    ImU32 colGlow = GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, 0.2f));

    if (g_CurrentCursor == AppCursor::MiddleFinger) {
        // Draw a stylized middle finger
        float scale = 1.0f + cursorClickAnim * 0.2f;
        ImVec2 p = mousePos;
        
        // Palm / Hand back
        fgDraw->AddRectFilled(p + DPI(ImVec2(-6, 2)) * scale, p + DPI(ImVec2(6, 12)) * scale, col, DPI(3.0f));
        // Other fingers (folded)
        fgDraw->AddRectFilled(p + DPI(ImVec2(-7, 5)) * scale, p + DPI(ImVec2(-4, 9)) * scale, col, DPI(1.0f));
        fgDraw->AddRectFilled(p + DPI(ImVec2(4, 5)) * scale, p + DPI(ImVec2(7, 9)) * scale, col, DPI(1.0f));
        // The Middle Finger
        fgDraw->AddRectFilled(p + DPI(ImVec2(-2.5f, -12)) * scale, p + DPI(ImVec2(2.5f, 4)) * scale, col, DPI(2.5f));
        // Highlight / Border for visibility
        fgDraw->AddRect(p + DPI(ImVec2(-2.5f, -12)) * scale, p + DPI(ImVec2(2.5f, 4)) * scale, IM_COL32(255, 255, 255, 100), DPI(2.5f), 0, 1.0f);
    }
    else if (g_CurrentCursor == AppCursor::BlurredCircle) {
        float r = DPI(6.0f) + cursorClickAnim * DPI(3.0f);
        // Draw multiple layers for blur effect
        for (int i = 0; i < 10; i++) {
            float alpha = (1.0f - (float)i / 10.0f) * 0.3f;
            fgDraw->AddCircleFilled(mousePos, r + (float)i * DPI(1.5f), GetColorU32(ImVec4(g_ThemeMain.x, g_ThemeMain.y, g_ThemeMain.z, alpha)), 32);
        }
        fgDraw->AddCircleFilled(mousePos, r, col, 32);
    }
    else if (g_CurrentCursor == AppCursor::CurrentCircle) {
        float baseRadius = DPI(4.0f);
        float glowRadius = baseRadius + DPI(3.0f) + (cursorClickAnim * DPI(2.0f));
        float mainRadius = baseRadius + (cursorClickAnim * DPI(1.0f));

        fgDraw->AddCircleFilled(mousePos, glowRadius, colGlow, 32);
        fgDraw->AddCircleFilled(mousePos, mainRadius, col, 32);
        fgDraw->AddCircle(mousePos, mainRadius, IM_COL32(255, 255, 255, 180), 32, 1.2f);
    }
}}
