#include "custom.hpp"
#include <iphlpapi.h>
#include <icmpapi.h>
#include <commdlg.h>
#include <shlobj.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")


void style() {
	ImGuiStyle& style = GetStyle();

	style.WindowBorderSize = 0.f;
	style.WindowPadding = { 0, 0 };
	style.WindowShadowSize = 0.f;
	style.Colors[ImGuiCol_ChildBg] = colors::Transparent;
	style.ItemSpacing = DPI(ImVec2(18, 15));
	style.ScrollbarSize = 3.0f;
    style.ScrollbarRounding = 12.0f;
}

// Animation states
static float g_OpenAnim = 0.0f;

// Core window sync: centers during anims, follows ImGui during drag
void SyncWindow(HWND g_hwnd, float w, float h, bool forceCenterOnScreen, bool forceCenterInPlace) {
    float final_w = dpi::s(w, dpi::value);
    float final_h = dpi::s(h, dpi::value);
    
    RECT rc;
    GetWindowRect(g_hwnd, &rc);
    int current_w = rc.right - rc.left;
    int current_h = rc.bottom - rc.top;

    if (forceCenterOnScreen) {
        float screen_w = (float)GetSystemMetrics(SM_CXSCREEN);
        float screen_h = (float)GetSystemMetrics(SM_CYSCREEN);
        int x = (int)((screen_w - final_w) / 2);
        int y = (int)((screen_h - final_h) / 2);
        ::MoveWindow(g_hwnd, x, y, (int)final_w, (int)final_h, TRUE);
    } else if (forceCenterInPlace) {
        // Shrink towards its own center at current position
        int x = rc.left + (current_w - (int)final_w) / 2;
        int y = rc.top + (current_h - (int)final_h) / 2;
        ::MoveWindow(g_hwnd, x, y, (int)final_w, (int)final_h, TRUE);
    } else {
        // Normal Dragging logic: If the ImGui window moved from (0,0), move the HWND
        ImVec2 pos = ImGui::GetWindowPos();
        if (pos.x != 0 || pos.y != 0) {
            ::MoveWindow(g_hwnd, rc.left + (int)pos.x, rc.top + (int)pos.y, (int)final_w, (int)final_h, TRUE);
        } else {
            // Just sync size
            ::MoveWindow(g_hwnd, rc.left, rc.top, (int)final_w, (int)final_h, TRUE);
        }
    }
    ImGui::SetWindowPos(ImVec2(0, 0));
}

bool Gui::Begin(const std::string& name, const ImVec2& size) {
    ImGuiContext& g = *GImGui;
    if (!g_IsClosing) {
        if (g_OpenAnim < 1.0f) {
            g_OpenAnim += g.IO.DeltaTime * 1.5f;
            if (g_OpenAnim > 1.0f) g_OpenAnim = 1.0f;
        }

        // RIGHT SIDE ANIMATION LOGIC (Settings, Info)
        if (g_TargetSideWindow == SideWindow::Settings || g_TargetSideWindow == SideWindow::Info || g_TargetSideWindow == SideWindow::Monitor || g_TargetSideWindow == SideWindow::Instalock || g_TargetSideWindow == SideWindow::HWID || g_TargetSideWindow == SideWindow::Colorbot) {
            if (g_CurrentSideWindow != g_TargetSideWindow) {
                if (g_SideAnim > 0.0f) {
                    g_SideAnim -= g.IO.DeltaTime * 2.2f;
                    if (g_SideAnim < 0.0f) g_SideAnim = 0.0f;
                } else {
                    g_CurrentSideWindow = g_TargetSideWindow;
                }
            } else {
                if (g_SideAnim < 1.0f) {
                    g_SideAnim += g.IO.DeltaTime * 2.2f;
                    if (g_SideAnim > 1.0f) g_SideAnim = 1.0f;
                }
            }
        } else {
            // Target is None -> Close right side animation only
            if (g_SideAnim > 0.0f) {
                g_SideAnim -= g.IO.DeltaTime * 2.2f;
                if (g_SideAnim < 0.0f) { g_SideAnim = 0.0f; g_CurrentSideWindow = SideWindow::None; }
            }
        }

        // --- LEFT SIDE LOGIC (PLAYLIST / CONFIGURATION) ---
        if (g_TargetLeftWindow != LeftWindow::None) {
            if (g_CurrentLeftWindow != g_TargetLeftWindow) {
                // Changing tabs: Close current first
                if (g_LeftAnim > 0.0f) {
                    g_LeftAnim -= g.IO.DeltaTime * 1.6f;
                    if (g_LeftAnim < 0.0f) g_LeftAnim = 0.0f;
                } else {
                    g_CurrentLeftWindow = g_TargetLeftWindow;
                }
            } else {
                // Opening current
                if (g_LeftAnim < 1.0f) {
                    g_LeftAnim += g.IO.DeltaTime * 1.6f;
                    if (g_LeftAnim > 1.0f) g_LeftAnim = 1.0f;
                }
            }
        } else {
            // Target is None: Close
            if (g_LeftAnim > 0.0f) {
                g_LeftAnim -= g.IO.DeltaTime * 1.6f;
                if (g_LeftAnim < 0.0f) { g_LeftAnim = 0.0f; g_CurrentLeftWindow = LeftWindow::None; }
            }
        }
        
        // Sync legacy toggle booleans for UI consistency
        g_ShowPlaylist = (g_TargetLeftWindow == LeftWindow::Playlist);
        g_ShowConfig = (g_TargetLeftWindow == LeftWindow::Configuration);

        // --- TOP TAB LOGIC (TOP SIDE) ---
        float tTarget = g_ShowTopTab ? 1.0f : 0.0f;
        if (g_TopTabAnim != tTarget) {
            g_TopTabAnim += (tTarget - g_TopTabAnim) * g.IO.DeltaTime * 1.6f;
            if (tTarget == 1.0f && g_TopTabAnim > 1.0f) g_TopTabAnim = 1.0f;
            if (tTarget == 0.0f && g_TopTabAnim < 0.0f) g_TopTabAnim = 0.0f;
        }

    } else {
        // CLOSE LOGIC
        g_TargetSideWindow = SideWindow::None;
        g_TargetLeftWindow = LeftWindow::None;
        
        if (g_SideAnim > 0.0f) {
            g_SideAnim -= g.IO.DeltaTime * 3.0f;
            if (g_SideAnim < 0.0f) g_SideAnim = 0.0f;
        } 
        if (g_LeftAnim > 0.0f) {
            g_LeftAnim -= g.IO.DeltaTime * 3.0f;
            if (g_LeftAnim < 0.0f) g_LeftAnim = 0.0f;
        }
        
        if (g_MusicAnim > 0.0f) {
            g_ShowMusic = false;
            g_MusicAnim -= g.IO.DeltaTime * 3.0f;
            if (g_MusicAnim < 0.0f) g_MusicAnim = 0.0f;
        } else if (g_TopTabAnim > 0.0f) {
            g_ShowTopTab = false;
            g_TopTabAnim -= g.IO.DeltaTime * 3.0f;
            if (g_TopTabAnim < 0.0f) g_TopTabAnim = 0.0f;
        } else {
            if (g_TextAnim >= 1.0f) {
                if (g_CloseAnim < 1.0f) {
                    g_CloseAnim += g.IO.DeltaTime * 3.5f;
                    if (g_CloseAnim >= 1.0f) {
                        g_CloseAnim = 1.0f;
                        PostQuitMessage(0);
                        return false;
                    }
                }
            }
        }
    }

    float curW = size.x;
    float curH = size.y;

    if (g_IsClosing && g_TextAnim >= 1.0f) {
        if (g_CloseAnim < 0.6f) {
            float t = g_CloseAnim / 0.6f;
            curW = size.x - (size.x - 2.0f) * t;
            curH = size.y;
        }
        else {
            float t = (g_CloseAnim - 0.6f) / 0.4f;
            curW = 2.0f;
            curH = size.y - (size.y - 2.0f) * t; 
        }
    } else if (!g_IsClosing) {
        if (g_OpenAnim < 0.4f) {
            float t = g_OpenAnim / 0.4f;
            float ease = 1.0f - pow(1.0f - t, 3.0f);
            curH = 2.0f + (size.y - 2.0f) * ease;
            curW = 2.0f;
        } else {
            float t = (g_OpenAnim - 0.4f) / 0.6f;
            float ease = 1.0f - pow(1.0f - t, 3.0f);
            curH = size.y;
            curW = 2.0f + (size.x - 2.0f) * ease;
        }
    }

    // SNAP TO PIXELS to avoid jitter
    float currentWidth = floorf(curW + 0.5f);
    float currentHeight = floorf(curH + 0.5f);

    // --- ANIMATION CALCULATION ---
    float easedLeftAnim = g_LeftAnim * g_LeftAnim * (3.0f - 2.0f * g_LeftAnim);
    float easedSideAnim = g_SideAnim * g_SideAnim * (3.0f - 2.0f * g_SideAnim);

    float gap = DPI(1.0f);
    float pFullWidth = (DPI(250.0f) + gap);
    float lSideWidth = easedLeftAnim * pFullWidth / dpi::value;

    float effectiveRightWidth = (g_CurrentSideWindow == SideWindow::Monitor && g_MonitorWidth > DPI(250.0f)) ? g_MonitorWidth : 
                                ((g_CurrentSideWindow == SideWindow::Colorbot) ? DPI(570.0f) : DPI(250.0f));
    float rSideWidth = easedSideAnim * (effectiveRightWidth + gap) / dpi::value;
    float baseW = currentWidth / dpi::value;

    float workspaceWidth = (baseW + lSideWidth + rSideWidth) * dpi::value;
    
    // Vertical Expansion for Music Window (BOTTOM)
    float bottomHeight = DPI(80.0f);
    float easedMusicAnim = g_MusicAnim * g_MusicAnim * (3.0f - 2.0f * g_MusicAnim); 
    
    // Vertical Expansion for Top Tab (TOP)
    float topHeight = DPI(80.0f);
    float easedTopTabAnim = g_TopTabAnim * g_TopTabAnim * (3.0f - 2.0f * g_TopTabAnim);
    
    float workspaceHeight = currentHeight + (easedMusicAnim * (bottomHeight + DPI(1.0f))) + (easedTopTabAnim * (topHeight + DPI(1.0f)));

    float mTarget = g_ShowMusic ? 1.0f : 0.0f;
    g_MusicAnim += (mTarget - g_MusicAnim) * g.IO.DeltaTime * 2.2f;

#ifndef DXBG
    // --- STABLE WINDOW SYNC ---
    static float anchorX = -1.0f, anchorY = -1.0f;
    static bool init = false;

    float tFullHeight = (topHeight + gap);
    
    float currentLOffset = easedLeftAnim * pFullWidth;
    float currentTOffset = easedTopTabAnim * tFullHeight;

    if (!init) {
        RECT rc_i; GetWindowRect(window::dx::hwnd, &rc_i);
        anchorX = (float)rc_i.left + currentLOffset; 
        anchorY = (float)rc_i.top + currentTOffset;
        init = true;
    }

    int finalW = (int)floorf((baseW + lSideWidth + rSideWidth) * dpi::value + 0.5f);
    int finalH = (int)floorf(workspaceHeight + 0.5f);

    // Calculate top panel offset for HWND positioning
    float topPanelOffset = floorf(easedTopTabAnim * (topHeight + DPI(2.0f)) + 0.5f); 

    if (g_OpenAnim < 1.0f && !g_IsClosing) {
        float sw = (float)GetSystemMetrics(SM_CXSCREEN), sh = (float)GetSystemMetrics(SM_CYSCREEN);
        int tx = (int)((sw - (float)finalW) / 2.0f);
        int ty = (int)((sh - (float)finalH) / 2.0f);
        ::SetWindowPos(window::dx::hwnd, NULL, tx, ty, finalW, finalH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        anchorX = (float)tx + currentLOffset;
        anchorY = (float)ty + currentTOffset;
    } else {
        static bool isDragging = false;
        static POINT dragOffset;

        // Check click start
        if (ImGui::IsMouseClicked(0)) {
            // Only start drag if NOT hovering an interactive item (buttons, inputs, scrollbars)
            // IsAnyItemHovered relies on the previous frame's hit-test, which is perfect for this check at Start-Of-Frame.
            if (!ImGui::IsAnyItemHovered()) {
                isDragging = true;
                POINT pt; ::GetCursorPos(&pt);
                RECT rc; ::GetWindowRect(window::dx::hwnd, &rc);
                dragOffset.x = pt.x - rc.left;
                dragOffset.y = pt.y - rc.top;
            }
        }

        if (isDragging && ImGui::IsMouseDown(0)) {
            POINT pt; ::GetCursorPos(&pt);
            int newX = pt.x - dragOffset.x;
            int newY = pt.y - dragOffset.y;
            
            anchorX = (float)newX + currentLOffset;
            anchorY = (float)newY + currentTOffset;
        } else {
            isDragging = false; // Stop dragging if mouse released
        }
        
        if (g_SideTransitionShift) {
            // Use -1 as sentinel because 0 is valid offset
            static float lastLOffset = -1.0f;
            if (lastLOffset == -1.0f) lastLOffset = currentLOffset;
            
            float diff = lastLOffset - currentLOffset;
            anchorX -= diff; 
            lastLOffset = currentLOffset;
            
            // Terminate when animation finishes
            if (g_TargetLeftWindow == LeftWindow::None && g_LeftAnim <= 0.001f) { 
                // Transition finished
            }
            else if (g_TargetLeftWindow != LeftWindow::None && g_LeftAnim >= 0.999f) {
                g_SideTransitionShift = false; lastLOffset = -1.0f;
            }
        }

        int wx = (int)roundf(anchorX - currentLOffset);
        int wy = (int)roundf(anchorY - currentTOffset);

        RECT curR; ::GetWindowRect(window::dx::hwnd, &curR);
        if (curR.left != wx || curR.top != wy || (curR.right - curR.left) != finalW || (curR.bottom - curR.top) != finalH) {
            ::SetWindowPos(window::dx::hwnd, NULL, wx, wy, finalW, finalH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        }
    }
    
    int targetWx = (int)roundf(anchorX - currentLOffset);
    int targetWy = (int)roundf(anchorY - currentTOffset);

    g_ExactLOffset = anchorX - (float)targetWx;
    g_ExactTOffset = anchorY - (float)targetWy;
    
    SetNextWindowPos({ g_ExactLOffset, g_ExactTOffset }, ImGuiCond_Always);
#endif
	SetNextWindowSize(ImVec2(currentWidth, currentHeight));
	ImGui::Begin(name.c_str(), nullptr, WindowFlags);
	ImGuiWindow* window = GetCurrentWindow();

	if (window->SkipItems) return false;

    float pad = (currentWidth > 15.0f && currentHeight > 15.0f) ? 4.0f : 0.0f;
	ImRect BackgroundPos = ImRect(window->Pos + ImVec2(pad, pad), window->Pos + ImVec2(currentWidth - pad, currentHeight - pad));

    if (BackgroundPos.Min.x > BackgroundPos.Max.x) std::swap(BackgroundPos.Min.x, BackgroundPos.Max.x);
    if (BackgroundPos.Min.y > BackgroundPos.Max.y) std::swap(BackgroundPos.Min.y, BackgroundPos.Max.y);

    float rounding = (currentWidth > 10.0f && currentHeight > 10.0f) ? DPI(15.f) : 0.0f;

	window->DrawList->AddRectFilled(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Bg), rounding);
    
    if (g_OpenAnim > 0.4f && !g_IsClosing) {
        float time = (float)ImGui::GetTime() * 0.8f;
        float s = sinf(time);
        
        ImVec4 baseCol = colors::BgTextureColor;
        ImVec4 targetCol;
        
        if (s < 0.0f) {
            float t = s + 1.0f;
            targetCol = ImVec4(baseCol.x * t, baseCol.y * t, baseCol.z * t, baseCol.w);
        } else {
            float t = s;
            ImVec4 brightCol = ImVec4(
                ImMin(1.0f, baseCol.x + 0.15f),
                ImMin(1.0f, baseCol.y + 0.35f),
                ImMin(1.0f, baseCol.z + 0.45f),
                baseCol.w
            );
            targetCol = ImVec4(
                baseCol.x + (brightCol.x - baseCol.x) * t,
                baseCol.y + (brightCol.y - baseCol.y) * t,
                baseCol.z + (brightCol.z - baseCol.z) * t,
                baseCol.w
            );
        }
        
        window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(targetCol), rounding);
    }
    
    if (currentWidth > 10.0f && currentHeight > 10.0f) {
	    window->DrawList->AddRect(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Border), rounding, 0, DPI(4.f));
    } else {
        window->DrawList->AddRectFilled(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Main), 0);
    }
	
    if (g_OpenAnim > 0.4f && !g_IsClosing) {
        window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(colors::BgTextureColor), rounding);
    }

    ImGui::PushClipRect(BackgroundPos.Min, BackgroundPos.Max, true);

#ifndef DXBG
    bool isOpening = (g_OpenAnim < 1.0f && !g_IsClosing);
    bool isClosingAnim = (g_IsClosing && g_TextAnim >= 1.0f);
    // SyncWindow is removed because our manual MoveWindow logic in Begin is more precise for side panels
#endif
    style();
    return true;
}

void Gui::SideBegin(const std::string& name, const ImVec2& size) {
    // Playlist and Configuration go to LEFT, Settings/Info go to RIGHT
    bool isPlaylist = (name == "PLAYLIST");
    bool isConfig = (name == "CONFIGURATION");
    float anim = (isPlaylist || isConfig) ? g_LeftAnim : g_SideAnim;
    bool isActive = (isPlaylist && g_CurrentLeftWindow == LeftWindow::Playlist) || (isConfig && g_CurrentLeftWindow == LeftWindow::Configuration) || (!isPlaylist && !isConfig);
    
    if (anim <= 0.0f || !isActive) return;

    float mainWidth = DPI(570.0f);
    float gap = DPI(1.0f);
    float sideTotalWidth = DPI(250.0f);
    float topPanelHeight = DPI(80.0f);
    
    // Calculate top offset so side panels align with main window
    float easedLeftAnim = g_LeftAnim * g_LeftAnim * (3.0f - 2.0f * g_LeftAnim); // Define here for SideBegin
    float easedTopTabAnim = g_TopTabAnim * g_TopTabAnim * (3.0f - 2.0f * g_TopTabAnim);
    float topOffset = easedTopTabAnim * (topPanelHeight + gap);
    
    float easedAnim = anim * anim * (3.0f - 2.0f * anim);
    float targetWidth = (g_CurrentSideWindow == SideWindow::Monitor && !isPlaylist && !isConfig) ? g_MonitorWidth : 
                        ((g_CurrentSideWindow == SideWindow::Colorbot && !isPlaylist && !isConfig) ? mainWidth : sideTotalWidth);
    float currentSideWidth = easedAnim * targetWidth;
    float windowWidth = easedAnim * (targetWidth + gap);

    if (isPlaylist || isConfig) {
        // Playlist and Config stay at the very left of the HWND
        float currentLOffset = easedAnim * (targetWidth + gap);
        SetNextWindowPos(ImVec2(g_ExactLOffset - currentLOffset, g_ExactTOffset));
        SetNextWindowSize(ImVec2(windowWidth, size.y));
    } else {
        // Settings stay at the very right
        SetNextWindowPos(ImVec2(g_ExactLOffset + mainWidth + gap, g_ExactTOffset));
        SetNextWindowSize(ImVec2(windowWidth, size.y));
    }
    PushStyleVar(ImGuiStyleVar_Alpha, anim);
    ImGui::Begin((isPlaylist || isConfig) ? "LeftSideWindow" : "SideWindow", nullptr, WindowFlags);
    ImGuiWindow* window = GetCurrentWindow();

    float pad = 4.0f;
    ImRect BackgroundPos = ImRect(window->Pos + ImVec2(pad, pad), window->Pos + ImVec2(windowWidth - gap - pad, size.y - pad));
    float rounding = DPI(15.f);

    window->DrawList->AddRectFilled(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Bg), rounding);

    float time = (float)ImGui::GetTime() * 2.2f;
    float s = sinf(time);
    ImVec4 baseCol = colors::BgTextureColor;
    ImVec4 targetCol;
    if (s < 0.0f) {
        float t = s + 1.0f;
        targetCol = ImVec4(baseCol.x * t, baseCol.y * t, baseCol.z * t, baseCol.w);
    } else {
        float t = s;
        ImVec4 brightCol = ImVec4(ImMin(1.0f, baseCol.x + 0.15f), ImMin(1.0f, baseCol.y + 0.35f), ImMin(1.0f, baseCol.z + 0.45f), baseCol.w);
        targetCol = ImVec4(baseCol.x + (brightCol.x - baseCol.x) * t, baseCol.y + (brightCol.y - baseCol.y) * t, baseCol.z + (brightCol.z - baseCol.z) * t, baseCol.w);
    }
    
    window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(targetCol), rounding);
    window->DrawList->AddRect(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Border), rounding, 0, DPI(4.f));
    window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(colors::BgTextureColor), rounding);

    ImGui::PushClipRect(BackgroundPos.Min, BackgroundPos.Max, true);
}

void Gui::BottomBegin(const std::string& name, const ImVec2& size) {
    if (g_MusicAnim <= 0.0f) return;

    float mainHeight = DPI(370.0f);
    float gap = DPI(1.0f);
    float sideTotalWidth = DPI(250.0f);
    
    float leftSideAnim = g_LeftAnim;
    float easedLeftSideAnim = leftSideAnim * leftSideAnim * (3.0f - 2.0f * leftSideAnim);
    float easedSideAnim = g_SideAnim * g_SideAnim * (3.0f - 2.0f * g_SideAnim);
    float leftSideWidth = easedLeftSideAnim * (sideTotalWidth + gap);
    float mainWidth = DPI(570.0f);
    // Dynamic width handling for Bottom bar
    float effectiveRightWidth = (g_CurrentSideWindow == SideWindow::Monitor) ? g_MonitorWidth : 
                                ((g_CurrentSideWindow == SideWindow::Colorbot) ? mainWidth : sideTotalWidth);
    float rightSideWidth = easedSideAnim * (effectiveRightWidth + gap);
    
    float totalWidth = leftSideWidth + mainWidth + rightSideWidth;

    // Offset for top tab
    float easedTopTabAnim = g_TopTabAnim * g_TopTabAnim * (3.0f - 2.0f * g_TopTabAnim);
    float topPanelHeight = DPI(80.0f);
    float topOffset = easedTopTabAnim * (topPanelHeight + gap);

    // Bottom panel covers the entire width of the expanded window
    SetNextWindowPos(ImVec2(g_ExactLOffset - leftSideWidth, g_ExactTOffset + mainHeight + gap));
    SetNextWindowSize(ImVec2(totalWidth, size.y));
    
    PushStyleVar(ImGuiStyleVar_Alpha, g_MusicAnim);
    ImGui::Begin("MusicWindow", nullptr, WindowFlags);
    ImGuiWindow* window = GetCurrentWindow();

    float pad = 4.0f;
    ImRect BackgroundPos = ImRect(window->Pos + ImVec2(pad, pad), window->Pos + ImVec2(totalWidth - pad, size.y - pad));
    float rounding = DPI(15.f);

    window->DrawList->AddRectFilled(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Bg), rounding);

    float time = (float)ImGui::GetTime() * 2.2f;
    float s = sinf(time);
    ImVec4 baseCol = colors::BgTextureColor;
    ImVec4 targetCol;
    if (s < 0.0f) {
        float t = s + 1.0f;
        targetCol = ImVec4(baseCol.x * t, baseCol.y * t, baseCol.z * t, baseCol.w);
    } else {
        float t = s;
        ImVec4 brightCol = ImVec4(ImMin(1.0f, baseCol.x + 0.15f), ImMin(1.0f, baseCol.y + 0.35f), ImMin(1.0f, baseCol.z + 0.45f), baseCol.w);
        targetCol = ImVec4(baseCol.x + (brightCol.x - baseCol.x) * t, baseCol.y + (brightCol.y - baseCol.y) * t, baseCol.z + (brightCol.z - baseCol.z) * t, baseCol.w);
    }
    
    window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(targetCol), rounding);
    window->DrawList->AddRect(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Border), rounding, 0, DPI(4.f));
    window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(colors::BgTextureColor), rounding);

    ImGui::PushClipRect(BackgroundPos.Min, BackgroundPos.Max, true);
    PopStyleVar();
}

void Gui::TopBegin(const std::string& name, const ImVec2& size) {
    if (g_TopTabAnim <= 0.0f) return;

    float gap = DPI(1.0f);
    float sideTotalWidth = DPI(250.0f);
    
    float leftSideAnim = g_LeftAnim;
    float easedLeftSideAnim = leftSideAnim * leftSideAnim * (3.0f - 2.0f * leftSideAnim);
    float easedSideAnim = g_SideAnim * g_SideAnim * (3.0f - 2.0f * g_SideAnim);
    float easedTopTabAnim = g_TopTabAnim * g_TopTabAnim * (3.0f - 2.0f * g_TopTabAnim);
    
    float leftSideWidth = easedLeftSideAnim * (sideTotalWidth + gap);
    float mainWidth = DPI(570.0f);
    // Dynamic width handling for Top bar
    float effectiveRightWidth = (g_CurrentSideWindow == SideWindow::Monitor) ? g_MonitorWidth : 
                                ((g_CurrentSideWindow == SideWindow::Colorbot) ? mainWidth : sideTotalWidth);
    float rightSideWidth = easedSideAnim * (effectiveRightWidth + gap);
    
    float totalWidth = leftSideWidth + mainWidth + rightSideWidth;
    float currentHeight = size.y * easedTopTabAnim;

    // Top panel is above the main window
    SetNextWindowPos(ImVec2(g_ExactLOffset - leftSideWidth, g_ExactTOffset - currentHeight - gap));
    SetNextWindowSize(ImVec2(totalWidth, currentHeight));
    
    PushStyleVar(ImGuiStyleVar_Alpha, g_TopTabAnim);
    ImGui::Begin("TopWindow", nullptr, WindowFlags);
    ImGuiWindow* window = GetCurrentWindow();
    ImDrawList* draw = window->DrawList;

    float pad = 4.0f;
    ImRect BackgroundPos = ImRect(window->Pos + ImVec2(pad, pad), window->Pos + ImVec2(totalWidth - pad, currentHeight - pad));
    float rounding = DPI(15.f);

    window->DrawList->AddRectFilled(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Bg), rounding);

    float timeAnim = (float)ImGui::GetTime() * 0.8f;
    float s = sinf(timeAnim);
    ImVec4 baseCol = colors::BgTextureColor;
    ImVec4 targetCol;
    if (s < 0.0f) {
        float t = s + 1.0f;
        targetCol = ImVec4(baseCol.x * t, baseCol.y * t, baseCol.z * t, baseCol.w);
    } else {
        float t = s;
        ImVec4 brightCol = ImVec4(ImMin(1.0f, baseCol.x + 0.15f), ImMin(1.0f, baseCol.y + 0.35f), ImMin(1.0f, baseCol.z + 0.45f), baseCol.w);
        targetCol = ImVec4(baseCol.x + (brightCol.x - baseCol.x) * t, baseCol.y + (brightCol.y - baseCol.y) * t, baseCol.z + (brightCol.z - baseCol.z) * t, baseCol.w);
    }
    
    window->DrawList->AddImageRounded(images::BgTexture, BackgroundPos.Min, BackgroundPos.Max, { 0, 0 }, { 1, 1 }, GetColorU32(targetCol), rounding);
    window->DrawList->AddRect(BackgroundPos.Min, BackgroundPos.Max, GetColorU32(colors::Border), rounding, 0, DPI(4.f));

    // LIVE CLOCK & DATE (LEFT SIDE)
    if (g_TopTabAnim > 0.5f) {
        time_t now = time(0);
        struct tm tstruct;
        localtime_s(&tstruct, &now);

        char timeStr[16], dateStr[128];
        strftime(timeStr, sizeof(timeStr), "%H:%M:%S", &tstruct);

        const char* monthsTR[] = { "Ocak", "Subat", "Mart", "Nisan", "Mayis", "Haziran", "Temmuz", "Agustos", "Eylul", "Ekim", "Kasim", "Aralik" };
        const char* daysTR[] = { "Pazar", "Pazartesi", "Sali", "Carsamba", "Persembe", "Cuma", "Cumartesi" };
        const char* monthsEN[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
        const char* daysEN[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

        const char** months = (g_CurrentLang == AppLang::English) ? monthsEN : monthsTR;
        const char** days = (g_CurrentLang == AppLang::English) ? daysEN : daysTR;

        sprintf_s(dateStr, "%d %s %d %s", tstruct.tm_mday, months[tstruct.tm_mon], tstruct.tm_year + 1900, days[tstruct.tm_wday]);

        ImGui::PushFont(f.Lexend[1]); // 54px font
        ImVec2 timeSize = ImGui::CalcTextSize(timeStr);
        ImVec2 timePos = BackgroundPos.Min + ImVec2(DPI(22), DPI(2)); // Moved up
        draw->AddText(timePos, GetColorU32(g_ThemeMain), timeStr); // Use theme color
        ImGui::PopFont();

        ImGui::PushFont(f.inter[1]); // 19px font
        ImVec2 datePos = timePos + ImVec2(0, timeSize.y - DPI(12)); // Reduced gap, moving date up
        draw->AddText(datePos, GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f)), dateStr); // Use faded text color
        ImGui::PopFont();

        // Status Area (WiFi/Ping and Weather)
        ImVec4 wifiColor;
        if (g_PingMs < 60) wifiColor = ImVec4(0.2f, 0.9f, 0.3f, 1.0f); // Green
        else if (g_PingMs < 150) wifiColor = ImVec4(1.0f, 0.7f, 0.1f, 1.0f); // Orange
        else wifiColor = ImVec4(0.9f, 0.2f, 0.2f, 1.0f); // Red

        ImVec2 statusPos = timePos + ImVec2(timeSize.x + DPI(25), DPI(15)); // Moved DOWN (from 8 to 15)
        
        // 1. WiFi Icon & Ping Text
        ImU32 wifiCol = GetColorU32(wifiColor);
        draw->AddBezierQuadratic(statusPos + DPI(ImVec2(-6, 0)), statusPos + DPI(ImVec2(0, -8)), statusPos + DPI(ImVec2(6, 0)), wifiCol, 1.5f);
        draw->AddBezierQuadratic(statusPos + DPI(ImVec2(-4, 2)), statusPos + DPI(ImVec2(0, -4)), statusPos + DPI(ImVec2(4, 2)), wifiCol, 1.5f);
        draw->AddCircleFilled(statusPos + DPI(ImVec2(0, 4)), DPI(2), wifiCol);

        char pingBuf[32]; sprintf_s(pingBuf, "%d ms", g_PingMs);
        PushFont(f.inter[0]);
        draw->AddText(statusPos + DPI(ImVec2(10, -4)), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.6f)), pingBuf);
        PopFont();

        // 2. Weather (Icon + Temp + Desc)
        ImVec2 weatherPos = statusPos + ImVec2(0, DPI(32)); // Moved DOWN (from 28 to 32)
        
        // Simple Cloud Icon - Subtly themed
        ImU32 cloudCol = GetColorU32(ImLerp(ImVec4(0.8f, 0.85f, 1.0f, 1.0f), g_ThemeMain, 0.15f));
        draw->AddCircleFilled(weatherPos + DPI(ImVec2(-4, 2)), DPI(4), cloudCol);
        draw->AddCircleFilled(weatherPos + DPI(ImVec2(0, -1)), DPI(5), cloudCol);
        draw->AddCircleFilled(weatherPos + DPI(ImVec2(5, 1)), DPI(4), cloudCol);
        draw->AddRectFilled(weatherPos + DPI(ImVec2(-4, 2)), weatherPos + DPI(ImVec2(5, 6)), cloudCol);

        std::string weatherText = g_WeatherTemp + " " + (g_CurrentLang == AppLang::English ? "Cloudy" : "Bulutlu"); // Default if parse fails
        if (!g_WeatherDesc.empty()) weatherText = g_WeatherTemp + " " + g_WeatherDesc;

        PushFont(f.inter[0]);
        draw->AddText(weatherPos + DPI(ImVec2(15, -4)), GetColorU32(ImVec4(g_ThemeText.x, g_ThemeText.y, g_ThemeText.z, 0.8f)), weatherText.c_str());
        PopFont();

        // --- APP SHORTCUTS (RIGHT SIDE) ---
        // Icon texture cache
        static std::map<std::string, ID3D11ShaderResourceView*> iconCache;

        float shortcutSize = DPI(50.0f);
        float shortcutSpacing = DPI(10.0f);
        ImVec2 shortcutStart = BackgroundPos.Max - ImVec2(DPI(20) + shortcutSize * 3 + shortcutSpacing * 2, DPI(15) + shortcutSize);

        auto GetExeIcon = [&](const std::string& exePath) -> ID3D11ShaderResourceView* {
            if (exePath.empty()) return nullptr;
            if (iconCache.find(exePath) != iconCache.end()) return iconCache[exePath];
            
            // Initialize COM for Shell operations if needed
            static bool comInit = false;
            if (!comInit) {
                CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
                comInit = true;
            }
            
            // Extract icon using shell info (supports .exe, .lnk, etc.)
            SHFILEINFOA sfi = {0};
            if (!SHGetFileInfoA(exePath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON)) {
                iconCache[exePath] = nullptr;
                return nullptr;
            }
            HICON hIcon = sfi.hIcon;
            
            // Convert HICON to bitmap
            ICONINFO iconInfo;
            GetIconInfo(hIcon, &iconInfo);
            
            BITMAP bmp;
            GetObject(iconInfo.hbmColor, sizeof(BITMAP), &bmp);
            
            int width = bmp.bmWidth;
            int height = bmp.bmHeight;
            
            // Get bitmap bits
            HDC hdc = GetDC(NULL);
            HDC hdcMem = CreateCompatibleDC(hdc);
            HBITMAP hbmOld = (HBITMAP)SelectObject(hdcMem, iconInfo.hbmColor);
            
            BITMAPINFO bmi = {0};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = width;
            bmi.bmiHeader.biHeight = -height; // top-down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            
            std::vector<unsigned char> pixels(width * height * 4);
            GetDIBits(hdcMem, iconInfo.hbmColor, 0, height, pixels.data(), &bmi, DIB_RGB_COLORS);
            
            // Swap BGRA to RGBA
            for (int i = 0; i < width * height; i++) {
                std::swap(pixels[i * 4], pixels[i * 4 + 2]);
            }
            
            SelectObject(hdcMem, hbmOld);
            DeleteDC(hdcMem);
            ReleaseDC(NULL, hdc);
            DeleteObject(iconInfo.hbmColor);
            DeleteObject(iconInfo.hbmMask);
            DestroyIcon(hIcon);
            
            // Create D3D11 texture
            D3D11_TEXTURE2D_DESC desc = {0};
            desc.Width = width;
            desc.Height = height;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            
            D3D11_SUBRESOURCE_DATA initData = {0};
            initData.pSysMem = pixels.data();
            initData.SysMemPitch = width * 4;
            
            ID3D11Texture2D* pTexture = nullptr;
            ID3D11ShaderResourceView* pSRV = nullptr;
            if (g_pd3dDevice && SUCCEEDED(g_pd3dDevice->CreateTexture2D(&desc, &initData, &pTexture))) {
                g_pd3dDevice->CreateShaderResourceView(pTexture, nullptr, &pSRV);
                pTexture->Release();
            }
            
            iconCache[exePath] = pSRV;
            return pSRV;
        };

        auto DrawShortcut = [&](const char* id, ImVec2 pos, std::string& path) {
            bool hovered = false;
            bool rmClicked = false;
            bool rmHovered = false;
            
            // Draw background first
            static std::map<std::string, float> anims;
            float& anim = anims[id];
            
            ImU32 bgCol = GetColorU32(ImLerp(ImVec4(0.15f, 0.15f, 0.15f, 0.6f), g_ThemeMain, anim * 0.3f));
            draw->AddRectFilled(pos, pos + ImVec2(shortcutSize, shortcutSize), bgCol, DPI(8.0f));
            draw->AddRect(pos, pos + ImVec2(shortcutSize, shortcutSize), IM_COL32(255,255,255,30), DPI(8.0f));

            if (!path.empty()) {
                // Get and draw app icon - FULL SIZE
                ID3D11ShaderResourceView* iconTex = GetExeIcon(path);
                ImVec2 iconMin = pos + ImVec2(DPI(2), DPI(2));
                ImVec2 iconMax = pos + ImVec2(shortcutSize - DPI(2), shortcutSize - DPI(2));
                
                if (iconTex) {
                    draw->AddImageRounded((ImTextureID)iconTex, iconMin, iconMax, ImVec2(0,0), ImVec2(1,1), IM_COL32_WHITE, DPI(6.0f));
                } else {
                    // Fallback - draw app placeholder
                    draw->AddRectFilled(iconMin, iconMax, GetColorU32(g_ThemeMain), DPI(6.0f));
                    ImVec2 center = pos + ImVec2(shortcutSize * 0.5f, shortcutSize * 0.5f);
                    draw->AddTriangleFilled(center + DPI(ImVec2(-8, -10)), center + DPI(ImVec2(-8, 10)), center + DPI(ImVec2(10, 0)), IM_COL32_WHITE);
                }
                
                // Remove button (small X in top-right corner) - CHECK THIS FIRST
                float rmSize = DPI(14.0f);
                ImVec2 rmPos = pos + ImVec2(shortcutSize - rmSize - DPI(1), DPI(1));
                
                // Check if mouse is over remove button area
                ImVec2 mousePos = GetIO().MousePos;
                rmHovered = (mousePos.x >= rmPos.x && mousePos.x <= rmPos.x + rmSize &&
                             mousePos.y >= rmPos.y && mousePos.y <= rmPos.y + rmSize);
                
                // Draw remove button when hovering the shortcut area
                ImVec2 shortcutMax = pos + ImVec2(shortcutSize, shortcutSize);
                bool overShortcut = (mousePos.x >= pos.x && mousePos.x <= shortcutMax.x &&
                                     mousePos.y >= pos.y && mousePos.y <= shortcutMax.y);
                
                if (overShortcut) {
                    draw->AddRectFilled(rmPos, rmPos + ImVec2(rmSize, rmSize), rmHovered ? IM_COL32(220, 60, 60, 255) : IM_COL32(180, 50, 50, 200), DPI(3.0f));
                    ImVec2 rmCenter = rmPos + ImVec2(rmSize * 0.5f, rmSize * 0.5f);
                    draw->AddLine(rmCenter - DPI(ImVec2(4, 4)), rmCenter + DPI(ImVec2(4, 4)), IM_COL32_WHITE, 2.0f);
                    draw->AddLine(rmCenter + DPI(ImVec2(4, -4)), rmCenter + DPI(ImVec2(-4, 4)), IM_COL32_WHITE, 2.0f);
                }
                
                // Handle remove click
                if (rmHovered && IsMouseClicked(0)) {
                    std::string oldPath = path;
                    path = "";
                    // Clear from cache
                    auto it = iconCache.find(oldPath);
                    if (it != iconCache.end()) {
                        if (it->second) it->second->Release();
                        iconCache.erase(it);
                    }
                    rmClicked = true;
                    SaveSettings(); // Auto-save on remove
                }
                
                // Handle shortcut click (run app) - only if not clicking remove
                if (!rmClicked && !rmHovered && overShortcut && IsMouseClicked(0)) {
                    std::string dir = path.substr(0, path.find_last_of("\\/"));
                    ShellExecuteA(NULL, "open", path.c_str(), NULL, dir.c_str(), SW_SHOWNORMAL);
                }
                
                anim += ((overShortcut ? 1.0f : 0.0f) - anim) * ImGui::GetIO().DeltaTime * 12.0f;
            } else {
                // Empty slot - draw plus sign
                ImVec2 center = pos + ImVec2(shortcutSize * 0.5f, shortcutSize * 0.5f);
                draw->AddLine(center - DPI(ImVec2(12, 0)), center + DPI(ImVec2(12, 0)), IM_COL32(200,200,200,100), 2.0f);
                draw->AddLine(center - DPI(ImVec2(0, 12)), center + DPI(ImVec2(0, 12)), IM_COL32(200,200,200,100), 2.0f);
                
                // Check hover
                ImVec2 mousePos = GetIO().MousePos;
                ImVec2 shortcutMax = pos + ImVec2(shortcutSize, shortcutSize);
                bool overShortcut = (mousePos.x >= pos.x && mousePos.x <= shortcutMax.x &&
                                     mousePos.y >= pos.y && mousePos.y <= shortcutMax.y);
                
                anim += ((overShortcut ? 1.0f : 0.0f) - anim) * ImGui::GetIO().DeltaTime * 12.0f;
                
                if (overShortcut && IsMouseClicked(0)) {
                    // Open file dialog
                    OPENFILENAMEA ofn = {0};
                    char fileName[1024] = ""; // Increased buffer for long paths
                    ofn.lStructSize = sizeof(ofn);
                    ofn.lpstrFilter = "Supported Files (*.exe;*.lnk)\0*.exe;*.lnk\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = fileName;
                    ofn.nMaxFile = sizeof(fileName);
                    
                    // Start in Desktop by default to make it easier to find Valorant/Riot
                    char desktopPath[MAX_PATH];
                    SHGetSpecialFolderPathA(NULL, desktopPath, CSIDL_DESKTOPDIRECTORY, FALSE);
                    ofn.lpstrInitialDir = desktopPath;

                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                    if (GetOpenFileNameA(&ofn)) {
                        path = fileName;
                        SaveSettings(); // Auto-save on add
                    }
                }
            }
        };

        DrawShortcut("##Shortcut1", shortcutStart, g_Shortcut1);
        DrawShortcut("##Shortcut2", shortcutStart + ImVec2(shortcutSize + shortcutSpacing, 0), g_Shortcut2);
        DrawShortcut("##Shortcut3", shortcutStart + ImVec2((shortcutSize + shortcutSpacing) * 2, 0), g_Shortcut3);
    }

    ImGui::PushClipRect(BackgroundPos.Min, BackgroundPos.Max, true);
    PopStyleVar();
}

void Gui::Child(const std::string& name, const ImVec2& pos, const ImVec2& size) {
	SetNextWindowPos(pos);
	BeginChild(name.c_str(), size, NULL);
}

bool Gui::Text(const std::string& text, const ImVec2& pos, const float& delay, ImVec4 col) {
	ImGuiWindow* window = GetCurrentWindow();
	ImGuiStyle& style = GetStyle();

	if (window->SkipItems) return false;

	ImGuiID id = window->GetID(text.c_str());
	static std::map<ImGuiID, DelayAnim> DAnim;
	auto& d = DAnim.emplace(id, DelayAnim{ pos.y + 10 }).first->second;

	float Y = (delay != 0) ? d.y_pos : pos.y;

	if (pos.x != 0) SetCursorPosX(pos.x);
	if (pos.y != 0) SetCursorPosY(Y);

	if (d.time == 0)
		d.time = GetTime();

	if (d.ready) {
		TREADY(&d.alpha, d.y_pos, pos.y, d.timer, delay, &d.absolute);
		if (d.absolute) PushStyleVar(ImGuiStyleVar_Alpha, d.alpha);
		ImGui::TextColoredV(col, text.c_str(), NULL);
		if (d.absolute) PopStyleVar();
	}
	else TIMER(&d.timer, &d.time, delay, &d.ready);

	return true;
}

bool Gui::ChildVoid(const std::string& name, const std::string& icon, const ImVec2& pos, const ImVec2& size, const float& delay, bool(*function)()) {
	ImGuiWindow* window = GetCurrentWindow();
	ImGuiStyle& style = GetStyle();

	if (window->SkipItems) return false;

	ImGuiID id = window->GetID(name.c_str());
	static std::map<ImGuiID, DelayAnim> DAnim;
	auto& d = DAnim.emplace(id, DelayAnim{ pos.y + 10 }).first->second;

	float Y = (delay != 0) ? d.y_pos : pos.y;

	if (pos.x != 0) SetCursorPosX(pos.x);
	if (pos.y != 0) SetCursorPosY(Y);

	if (d.time == 0)
		d.time = GetTime();

	if (d.ready) {
		TREADY(&d.alpha, d.y_pos, pos.y, d.timer, delay, &d.absolute);
		if (d.absolute) PushStyleVar(ImGuiStyleVar_Alpha, d.alpha);
		SetCursorPos(pos + DPI(ImVec2(0, 45)));
		BeginChild(name.c_str(), size - DPI(ImVec2(0, 45)), NULL);
		function();
		EndChild();
		if (d.absolute) PopStyleVar();
	}
	else TIMER(&d.timer, &d.time, delay, &d.ready);

	return true;
}