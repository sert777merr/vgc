#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "shell32.lib")

#define IMGUI_DEFINE_MATH_OPERATORS

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include ".\ext\freetype\imgui_freetype.h"
#include ".\ext\fonts.h"
#include ".\ext\texture_loader.h"

#include <iostream>
#include <ctime>
#include <d3d11.h>
#include <algorithm>
#include <dwmapi.h>
#include <map>
#include <vector>
#include <string>
#include <filesystem>
#include <cmath>
#include <mutex>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

/* ----------------------------DEFINES------------------------------------ */

//#define DXBG                                // If you by any chance want to add any custom item, enable this for a better debugging
//#define DBG                                 // Shows the console, really helpful
//#define ITMDBG                              // Ended up using imgui's debug tool, not really important
#define GETCENTER(ARGS) ((window->Size - CalcTextSize(ARGS)) / 2)

/* ----------------------------------------------------------------------- */

inline float alphaa = 0;
inline bool g_IsClosing = false;
inline float g_CloseAnim = 0.0f;
inline float g_TextAnim = 0.0f;
enum class SideWindow { None, Settings, Info, Monitor, Instalock, HWID, Colorbot };
inline SideWindow g_CurrentSideWindow = SideWindow::None;
inline SideWindow g_TargetSideWindow = SideWindow::None;
inline float g_SideAnim = 0.0f;

enum class LeftWindow { None, Playlist, Configuration };
inline LeftWindow g_CurrentLeftWindow = LeftWindow::None;
inline LeftWindow g_TargetLeftWindow = LeftWindow::None;
inline float g_LeftAnim = 0.0f;

inline bool g_ShowPlaylist = false; 
inline bool g_ShowConfig = false;   
inline bool g_ShowTopTab = false;
inline float g_TopTabAnim = 0.0f;
inline std::string g_City = "ISTANBUL"; // User city
inline float g_Temperature = 22.5f; // Placeholder temperature (Celsius)
inline bool g_SideTransitionShift = false; // special sliding shift state
inline bool g_RestorePlaylistAfterColorbot = false; // remember if playlist was open
inline bool g_RestoreConfigAfterColorbot = false;   // remember if config was open

// Settings State
enum class AppTheme { Dark, Light, RGB, Custom, Blur };
enum class AppLang { English, Turkish };
enum class BgEffect { None, Stars, Snow, Molecules, Comets, Bubbles, Sperm, Dildos };
enum class AppCursor { MiddleFinger, BlurredCircle, CurrentCircle, Normal };

inline AppTheme g_CurrentTheme = AppTheme::Dark;
inline std::string g_LicenseExpiry = "N/A";
inline std::string g_AppVersion = "2.0";
inline std::string g_LicenseKey = "N/A";
inline std::string g_HWID = "N/A";
inline std::string g_UserName = "Guest";
inline AppLang g_CurrentLang = AppLang::English;
inline BgEffect g_CurrentEffect = BgEffect::Stars;
inline AppCursor g_CurrentCursor = AppCursor::CurrentCircle;

// Custom Theme Colors
inline ImVec4 g_CustomThemeMain = ImColor(255, 80, 20, 255);
inline ImVec4 g_CustomThemeBg = ImColor(10, 8, 8, 255);

// Theme Interpolation Globals
inline ImVec4 g_ThemeMain = ImColor(255, 80, 20, 255);
inline ImVec4 g_ThemeBg = ImColor(10, 8, 8, 255);
inline ImVec4 g_ThemeChild = ImColor(8, 8, 8, 255);
inline ImVec4 g_ThemeText = ImColor(255, 255, 255, 255);

inline bool g_ShowMusic = false;
inline float g_MusicAnim = 0.0f;
inline std::string g_MusicPath = "C:\\"; // Default path
inline bool g_IsPlaying = false;
inline float g_MusicProgress = 0.0f;
inline std::string g_CurrentSong = "No Song Selected";
inline std::vector<std::string> g_Playlist;
inline char g_PlaylistSearch[128] = "";
inline ID3D11ShaderResourceView* g_CurrentSongThumb = nullptr;
inline int g_CurrentTrackIdx = -1;
inline bool g_RepeatMode = false;
inline bool g_ShuffleMode = false;
inline int g_Volume = 100; // 0-100
inline bool g_MicMode = false; // Microphone output mode
inline std::string g_Shortcut1 = "";
inline std::string g_Shortcut2 = "";
inline std::string g_Shortcut3 = "";
inline int g_PingMs = 0;
inline std::string g_WeatherTemp = "0";
inline std::string g_WeatherDesc = "Loading...";
inline bool g_ThreadsRunning = true;
inline bool g_AutoLogin = true; // Added Auto-Login Toggle State
inline std::string g_CpuSerial = "Loading...";
inline std::string g_BiosSerial = "Loading...";
inline std::string g_MoboSerial = "Loading...";
inline std::string g_BiosUuid = "Loading...";
inline std::string g_DiskSerial = "Loading...";
inline std::string g_TpmSerial = "Loading...";

// Bypass Settings
inline int g_BindPopupBypass = 0;
inline int g_BindVanguardBypass = 0;
inline int g_BindSafeExit = 0;
inline int g_BindInjectCheat = 0;
inline bool g_BindingInProgress = false;


struct Notification {
    std::string title;
    std::string message;
    bool closed = false;
    float alpha = 0.0f;
};
inline std::vector<Notification> g_Notifications;
inline std::mutex g_NotifyMutex;

#define LNG(en, tr) ((g_CurrentLang == AppLang::English) ? en : tr)


inline void PushNotify(const std::string& title_en, const std::string& title_tr, const std::string& msg_en, const std::string& msg_tr) {
    // Two quick high-pitched beeps
    ::Beep(1200, 100); 
    ::Sleep(50);
    ::Beep(1200, 100);
}

inline void PushNotify(const std::string& title, const std::string& msg) {
    PushNotify(title, title, msg, msg);
}

inline ID3D11Device* g_pd3dDevice = nullptr;
inline ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
inline IDXGISwapChain* g_pSwapChain = nullptr;
inline UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
inline ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

using namespace ImGui;

struct _fonts {
    float inter_sizes[3] = { 16.f, 19.f, 27.f };
    ImFont* inter[IM_ARRAYSIZE(inter_sizes)];
    
    float LexendSizes[2] = { 32.f, 54.f };
    ImFont* Lexend[IM_ARRAYSIZE(LexendSizes)];

    float IconSizes[2] = { 20.f, 24.f };
    ImFont* Icons[IM_ARRAYSIZE(IconSizes)];

    float Icon2Sizes[1] = { 14.f };
    ImFont* Icons2[IM_ARRAYSIZE(Icon2Sizes)];
}; inline _fonts f;

struct DelayAnim {
    float y_pos;
    float time = 0; 
    float timer;
    float alpha;
    bool ready;
    bool absolute;
};

namespace window
{
    namespace ui
    {
        inline ImVec2 size = ImVec2(570, 370);
    }

    namespace dx
    {
        inline HWND hwnd;
#ifdef DXBG
        inline ImVec2 size = { 1280, 780 };
#else
        inline ImVec2 size = ui::size;
#endif
    }
}

namespace images {
    inline ID3D11ShaderResourceView* BgTexture;
    inline ID3D11ShaderResourceView* Product1;
    inline ID3D11ShaderResourceView* Product2;
}

namespace ui {
    void BeforeLoop(ID3D11Device* dvc, ImFontConfig cfg);
    void Render();
}
void RunCheatBypass();

namespace variables {
    inline bool AllowHover = true;
}

namespace colors {
    inline ImVec4 Main              = ImColor(255, 80, 20, 255);  // Much brighter orange-red
    inline ImVec4 Second            = ImColor(255, 80, 20, 128);
    inline ImVec4 BgTextureColor    = ImColor(255, 80, 20, 255);

    inline ImVec4 Bg                = ImColor(10, 8, 8, 255);     // Darker than original (17,14,13) but not pitch black (5,5,5)
    inline ImVec4 Border            = ImColor(25, 25, 25, 255 / 2); // Darker border
    inline ImVec4 ChildBg           = ImColor(8, 8, 8, 255);      // Darker child bg

    inline ImVec4 White             = ImVec4(1, 1, 1, 1);
    inline ImVec4 Transparent       = ImVec4(0, 0, 0, 0);

    inline ImVec4 LightGray         = ImColor(210, 210, 210, 255);
    inline ImVec4 Gray1             = ImColor(182, 182, 182, 255);
    inline ImVec4 Gray2             = ImColor(162, 162, 162, 255);
    inline ImVec4 Gray3             = ImColor(103, 103, 103, 255);
    inline ImVec4 rect_col          = ImColor(20, 20, 20, 170);
    inline ImVec4 Mask              = ImColor(7, 4, 7, 244);

    inline ImVec4 Red               = ImColor(160, 31, 31, 255);
    inline ImVec4 Green             = ImColor(31, 160, 70, 255);
}

enum alpha_state {
    in,
    out
};

inline void alpha_a(float* _a, alpha_state state = in, const float& factor = 1.f) {
    switch (state)
    {
    case in: *_a = std::clamp(*_a + (factor * ImGui::GetIO().DeltaTime * 2.f), 0.0f, 1.f); break;
    case out: *_a = std::clamp(*_a - (factor * ImGui::GetIO().DeltaTime * 2.f), 0.0f, 1.f); break;
    }
}