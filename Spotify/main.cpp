#include ".\custom\custom.hpp"
#include "CGAuth.h"
#include <curl/curl.h>

using namespace dpi;

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#include <shellapi.h>

bool IsProcessElevated() {
    BOOL bIsAdmin = FALSE;
    PSID AdministratorsGroup = NULL;
    SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&NtAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
        DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &AdministratorsGroup)) {
        CheckTokenMembership(NULL, AdministratorsGroup, &bIsAdmin);
        FreeSid(AdministratorsGroup);
    }
    return bIsAdmin;
}

void ElevateProcess() {
    wchar_t szPath[MAX_PATH];
    if (GetModuleFileNameW(NULL, szPath, MAX_PATH)) {
        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.lpVerb = L"runas";
        sei.lpFile = szPath;
        sei.hwnd = NULL;
        sei.nShow = SW_NORMAL;
        if (ShellExecuteExW(&sei)) {
            ExitProcess(0);
        }
    }
}

#include <thread>
#include <mutex>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include "colorbot/config.hpp"

// Global flag to stop overlay thread
bool g_OverlayRunning = true;

LRESULT CALLBACK OverlayWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        
        if (cfg::draw_fov) {
            RECT rect; GetClientRect(hWnd, &rect);
            int screenW = rect.right;
            int screenH = rect.bottom;

            // Double buffering to prevent flicker
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBitmap = CreateCompatibleBitmap(hdc, screenW, screenH);
            SelectObject(memDC, memBitmap);

            // Black background will be keyed to transparent
            HBRUSH bgBrush = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(memDC, &rect, bgBrush);
            DeleteObject(bgBrush);

            // Draw FOV circle
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255)); // White
            SelectObject(memDC, pen);
            SelectObject(memDC, GetStockObject(NULL_BRUSH));

            int centerX = screenW / 2;
            int centerY = screenH / 2;
            int radius = cfg::aimbot_fov;

            Ellipse(memDC, centerX - radius, centerY - radius, centerX + radius, centerY + radius);

            // Copy to screen
            BitBlt(hdc, 0, 0, screenW, screenH, memDC, 0, 0, SRCCOPY);

            DeleteObject(pen);
            DeleteObject(memBitmap);
            DeleteDC(memDC);
        } else {
            // Just clear if fov disabled
            RECT rect; GetClientRect(hWnd, &rect);
            HBRUSH bgBrush = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(hdc, &rect, bgBrush);
            DeleteObject(bgBrush);
        }
        
        EndPaint(hWnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1; // Prevent flickering
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

void OverlayThread() {
    HINSTANCE hInst = GetModuleHandle(NULL);
    WNDCLASSEXA wc = { sizeof(wc), CS_HREDRAW | CS_VREDRAW, OverlayWndProc, 0, 0, hInst, NULL, NULL, NULL, NULL, "FOV_Overlay_Class", NULL };
    RegisterClassExA(&wc);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    
    HWND hOverlay = CreateWindowExA(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW, 
        "FOV_Overlay_Class", "Spotify Overlay", WS_POPUP, 
        0, 0, screenW, screenH, NULL, NULL, hInst, NULL);
    
    SetLayeredWindowAttributes(hOverlay, RGB(0, 0, 0), 255, LWA_COLORKEY);
    ShowWindow(hOverlay, SW_SHOW);

    static bool wasDrawing = true;
    static int lastRadius = 0;

    while (g_ThreadsRunning && g_OverlayRunning) {
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        
        if (cfg::draw_fov) {
            // Optimization: Only invalidate the area of the current OR previous circle
            // This ensures shrinking the circle clears the old larger one.
            int currentRadius = cfg::aimbot_fov;
            int radiusForInvalidate = (currentRadius > lastRadius) ? currentRadius : lastRadius;
            radiusForInvalidate += 10; // Extra padding
            
            RECT updateRect = { 
                screenW/2 - radiusForInvalidate, screenH/2 - radiusForInvalidate, 
                screenW/2 + radiusForInvalidate, screenH/2 + radiusForInvalidate 
            };
            
            InvalidateRect(hOverlay, &updateRect, FALSE);
            UpdateWindow(hOverlay);
            
            lastRadius = currentRadius;
            wasDrawing = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        } else {
            if (wasDrawing) {
                // Clear the screen once before going to sleep
                InvalidateRect(hOverlay, NULL, FALSE);
                UpdateWindow(hOverlay);
                wasDrawing = false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Low power mode
        }
    }
    DestroyWindow(hOverlay);
}

#include "dll_handler.hpp"
#include "popupbypassv1.h"

// Main code
int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPWSTR    lpCmdLine,
    _In_ int       nCmdShow)
{
    DllHandler::ExtractAndLoad();

    // Prevent Windows from ghosting the window (Not Responding)
    ::DisableProcessWindowsGhosting();

    // Initialize COM for Shell APIs (Music duration etc)
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    UNREFERENCED_PARAMETER(hPrevInstance);
    std::thread(OverlayThread).detach();
    SetProcessDPIAware();
    if (!IsProcessElevated()) {
        ElevateProcess();
        return 0;
    }
    WNDCLASSEXW wc = { sizeof(wc), CS_HREDRAW | CS_VREDRAW, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"IMGUI LOADER", nullptr };
    ::RegisterClassExW(&wc);

#ifdef DBG
    AllocConsole();
    FILE* file;
    freopen_s(&file, "CONOUT$", "w", stdout);
#endif

#ifndef DXBG
    window::dx::hwnd = ::CreateWindowW(wc.lpszClassName, L"Loader", WS_POPUP, (GetSystemMetrics(SM_CXSCREEN) / 2) - (window::dx::size.x) / 2, (GetSystemMetrics(SM_CYSCREEN) / 2) - (window::dx::size.y) / 2, 0, 0, NULL, NULL, wc.hInstance, NULL);

    SetWindowLongA(window::dx::hwnd, GWL_EXSTYLE, GetWindowLong(window::dx::hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
    SetLayeredWindowAttributes(window::dx::hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);

    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(window::dx::hwnd, &margins);
    ImVec4 clear_color = ImVec4(0.1f, 0.1f, 0.1f, 0.f);
#else
    window::dx::hwnd = ::CreateWindowW(wc.lpszClassName, L"Spotify", WS_OVERLAPPEDWINDOW, (GetSystemMetrics(SM_CXSCREEN) / 2) - window::dx::size.x / 2, (GetSystemMetrics(SM_CYSCREEN) / 2) - window::dx::size.y / 2, window::dx::size.x, window::dx::size.y, NULL, NULL, wc.hInstance, NULL);
    ImVec4 clear_color = ImColor(35, 39, 47, 255);
#endif

    if (!CreateDeviceD3D(window::dx::hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(window::dx::hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(window::dx::hwnd);

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint | ImGuiFreeTypeBuilderFlags_LightHinting;

    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(window::dx::hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);


    ui::BeforeLoop(g_pd3dDevice, cfg);
    bool done = false;
    bool minimized = false;
    bool needsReset = false;
    while (!done)
    {
        MSG msg;
        ZeroMemory(&msg, sizeof(msg));
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done) { ImGui::DestroyContext(); break; }

        // Check if window is minimized
        if (IsIconic(window::dx::hwnd)) {
            minimized = true;
            Sleep(10); // Reduce CPU usage when minimized
            continue;  // Skip rendering, but keeps loop alive for message processing above
        }
        
        // If we were minimized/inactive and now restored, recreate render target
        if (minimized || needsReset) {
            minimized = false;
            needsReset = false;
            if (g_mainRenderTargetView) {
                CleanupRenderTarget();
            }
            if (g_pSwapChain) {
                g_pSwapChain->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, 0);
                CreateRenderTarget();
            }
            Sleep(50); // Give GPU time to recover
        }

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        // Safety check - skip frame if render target is invalid
        if (!g_mainRenderTargetView) {
            CreateRenderTarget();
            continue;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();

        ChangeDpi(cfg);

        ImGui::NewFrame();

        // --- GLOBAL HOTKEY POLLING (Background) ---
        static std::map<int, bool> keyStates;
        auto IsKeyJustPressed = [&](int vk) {
            if (vk == 0) return false;
            bool isDown = (GetAsyncKeyState(vk) & 0x8000) != 0;
            bool wasDown = keyStates[vk];
            keyStates[vk] = isDown;
            return isDown && !wasDown;
        };

        if (!g_BindingInProgress) { 
            // 1. POP-UP BYPASS
            if (IsKeyJustPressed(g_BindPopupBypass)) {
                 Beep(500, 100);
                 g_popupBypassV1ShouldStop = true; 
                 ::Sleep(50); 
                 g_popupBypassV1ShouldStop = false;
                 RunBypassPhase1();
            }
            
            // 2. VANGUARD BYPASS
            if (IsKeyJustPressed(g_BindVanguardBypass)) {
                 Beep(500, 100);
                 g_popupBypassV1ShouldStop = true;
                 ::Sleep(50);
                 g_popupBypassV1ShouldStop = false;
                 RunBypassPhase2();
            }

            // 3. SAFE EXIT
            if (IsKeyJustPressed(g_BindSafeExit)) {
                 Beep(500, 100);
                 g_popupBypassV1ShouldStop = true;
                 SafeExit();
            }

            // 4. INJECT THE CHEAT
            if (IsKeyJustPressed(g_BindInjectCheat)) {
                 Beep(500, 100);
                 RunCheatBypass();
            }
        }

        ui::Render();


        ImGui::Render();
        const float clear_color_with_alpha[4] = { clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        HRESULT hr = g_pSwapChain->Present(1, 0);

        // Handle device lost/removed
        if (FAILED(hr)) {
            if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
                needsReset = true;
            }
        }
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(window::dx::hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}


// --- NOTIFICATION SYSTEM REMOVED ---
