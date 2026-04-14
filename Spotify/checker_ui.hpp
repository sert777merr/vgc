#pragma once
#define IMGUI_DEFINE_MATH_OPERATORS
#include ".\custom\custom.hpp"
#include "checker_impl.hpp"
#include <commdlg.h>
#include <shlobj.h>

extern float g_MonitorWidth;
extern bool g_MonitorExpanded;
extern char g_ComboBuffer[MAX_PATH];
extern char g_OutputBuffer[MAX_PATH];

// Helper to copy text to clipboard
inline void CopyToClipboard(const std::string& text) {
    if (OpenClipboard(NULL)) {
        EmptyClipboard();
        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
        if (hg) {
            memcpy(GlobalLock(hg), text.c_str(), text.size() + 1);
            GlobalUnlock(hg);
            SetClipboardData(CF_TEXT, hg);
        }
        CloseClipboard();
    }
}

inline void DrawMonitorPanel(ImDrawList* draw, ImVec2 pos, ImVec2 size) {
    ImGuiIO& io = ImGui::GetIO();
    float panelSpacing = DPI(15.0f);
    float mainPanelWidth = DPI(230.0f);
    
    ImVec2 winPos = ImGui::GetWindowPos();
    ImVec2 relCursor = pos - winPos;

    // --- LEFT PANEL: CONTROLS ---
    {
        ImGui::SetCursorPos(relCursor + DPI(ImVec2(5, 0)));
        ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_Text), "VALORANT CHECKER");

        ImVec2 expSize = ImVec2(DPI(20), DPI(20));
        ImGui::SetCursorPos(relCursor + ImVec2(mainPanelWidth - expSize.x - DPI(10), 0));
        if (ImGui::InvisibleButton("##MonitorToggleBtnV4", expSize)) {
            g_MonitorExpanded = !g_MonitorExpanded;
        }
        ImU32 expCol = ImGui::IsItemHovered() ? ImGui::GetColorU32(g_ThemeMain) : ImGui::GetColorU32(ImVec4(0.5f,0.5f,0.5f,1));
        ImVec2 c = ImGui::GetItemRectMin() + expSize * 0.5f; float as = DPI(4);
        if (g_MonitorExpanded) { draw->AddLine(c + ImVec2(as/2,-as), c + ImVec2(-as/2,0), expCol, 2.0f); draw->AddLine(c + ImVec2(-as/2,0), c + ImVec2(as/2,as), expCol, 2.0f); }
        else { draw->AddLine(c + ImVec2(-as/2,-as), c + ImVec2(as/2,0), expCol, 2.0f); draw->AddLine(c + ImVec2(as/2,0), c + ImVec2(-as/2,as), expCol, 2.0f); }

        float curY = DPI(40);
        ImGui::SetCursorPos(relCursor + ImVec2(DPI(5), curY));
        ImGui::TextColored(ImVec4(0.5f,0.5f,0.5f,1), "Combo List:");
        
        curY += DPI(18);
        ImVec2 inP = relCursor + ImVec2(DPI(5), curY);
        float inW = mainPanelWidth - DPI(10), inH = DPI(28);
        draw->AddRectFilled(winPos + inP, winPos + inP + ImVec2(inW, inH), ImGui::GetColorU32(ImVec4(0.06f, 0.06f, 0.06f, 0.9f)), DPI(5));
        draw->AddRect(winPos + inP, winPos + inP + ImVec2(inW, inH), ImGui::GetColorU32(g_ThemeMain), DPI(5));

        ImGui::SetCursorPos(inP + ImVec2(inW - DPI(30), 0));
        if (ImGui::InvisibleButton("##BrowseBtnV4", ImVec2(DPI(30), inH))) {
            OPENFILENAMEA ofn; char szf[260] = {0}; ZeroMemory(&ofn, sizeof(ofn)); ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFile = szf; ofn.nMaxFile = sizeof(szf); ofn.lpstrFilter = "Text Files\0*.txt\0All Files\0*.*\0";
            if (GetOpenFileNameA(&ofn)) { 
                strcpy_s(g_ComboBuffer, szf); 
                Checker::g_ComboPath = szf; 
                
                // Auto-set output directory
                std::filesystem::path p(szf);
                Checker::g_OutputPath = p.parent_path().string();
                strcpy_s(g_OutputBuffer, Checker::g_OutputPath.c_str());
            }
        }
        draw->AddText(winPos + inP + ImVec2(inW - DPI(20), (inH-ImGui::GetTextLineHeight())/2), ImGui::IsItemHovered() ? ImGui::GetColorU32(g_ThemeMain) : ImGui::GetColorU32(ImVec4(1,1,1,1)), "...");

        ImGui::SetCursorPos(inP + ImVec2(DPI(8), (inH - ImGui::GetTextLineHeight())/2));
        ImGui::SetNextItemWidth(inW - DPI(40));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0,0,0,0)); ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0,0,0,0));
        ImGui::InputText("##ComboPathV4", g_ComboBuffer, MAX_PATH);
        ImGui::PopStyleColor(2);

        // Output Folder Selection
        curY += inH + DPI(10);
        ImGui::SetCursorPos(relCursor + ImVec2(DPI(5), curY));
        ImGui::TextColored(ImVec4(0.5f,0.5f,0.5f,1), "Output Folder:");

        curY += DPI(18);
        ImVec2 outP = relCursor + ImVec2(DPI(5), curY);
        draw->AddRectFilled(winPos + outP, winPos + outP + ImVec2(inW, inH), ImGui::GetColorU32(ImVec4(0.06f, 0.06f, 0.06f, 0.9f)), DPI(5));
        draw->AddRect(winPos + outP, winPos + outP + ImVec2(inW, inH), ImGui::GetColorU32(g_ThemeMain), DPI(5));

        ImGui::SetCursorPos(outP + ImVec2(inW - DPI(30), 0));
        if (ImGui::InvisibleButton("##OutBrowseBtnV4", ImVec2(DPI(30), inH))) {
            char path[MAX_PATH];
            BROWSEINFOA bi = { 0 };
            bi.lpszTitle = "Select Output Folder";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
            if (pidl != 0) {
                SHGetPathFromIDListA(pidl, path);
                CoTaskMemFree(pidl);
                Checker::g_OutputPath = path;
                strcpy_s(g_OutputBuffer, path);
            }
        }
        draw->AddText(winPos + outP + ImVec2(inW - DPI(20), (inH-ImGui::GetTextLineHeight())/2), ImGui::IsItemHovered() ? ImGui::GetColorU32(g_ThemeMain) : ImGui::GetColorU32(ImVec4(1,1,1,1)), "...");

        ImGui::SetCursorPos(outP + ImVec2(DPI(8), (inH - ImGui::GetTextLineHeight())/2));
        ImGui::SetNextItemWidth(inW - DPI(40));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0,0,0,0)); ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0,0,0,0));
        ImGui::InputText("##OutputPathV4", g_OutputBuffer, MAX_PATH);
        ImGui::PopStyleColor(2);

        curY += inH + DPI(15);
        ImVec2 sbP = relCursor + ImVec2(DPI(5), curY);
        ImVec2 sbS = ImVec2(DPI(34), DPI(34));
        ImGui::SetCursorPos(sbP);
        if (ImGui::InvisibleButton("##StartBtnV4", sbS)) {
            if (Checker::g_Running) Checker::g_Running = false;
            else { Checker::g_Running = true; std::thread(Checker::Worker).detach(); }
        }
        ImU32 sC = ImGui::IsItemHovered() ? ImGui::GetColorU32(g_ThemeMain) : ImGui::GetColorU32(ImVec4(0.9f,0.9f,0.9f,1));
        draw->AddRect(winPos + sbP, winPos + sbP + sbS, sC, DPI(6));
        if (Checker::g_Running) draw->AddRectFilled(winPos + sbP + DPI(ImVec2(10,10)), winPos + sbP + DPI(ImVec2(24,24)), sC, DPI(2));
        else draw->AddTriangleFilled(winPos + sbP + DPI(ImVec2(12,9)), winPos + sbP + DPI(ImVec2(12,25)), winPos + sbP + DPI(ImVec2(24,17)), sC);

        ImGui::SetCursorPos(sbP + ImVec2(sbS.x + DPI(8), -DPI(2)));
        ImGui::TextColored(colors::Green, "Hits: %d", Checker::g_Success.load());
        ImGui::SetCursorPos(sbP + ImVec2(sbS.x + DPI(8), DPI(14)));
        ImGui::TextColored(colors::Red, "Fail: %d", Checker::g_Fail.load());

        curY += sbS.y + DPI(12);
        draw->AddRectFilled(winPos + relCursor + ImVec2(DPI(5), curY), winPos + relCursor + ImVec2(mainPanelWidth - DPI(10), curY + DPI(3)), ImGui::GetColorU32(ImVec4(0.1f,0.1f,0.1f,1)), DPI(2));
        draw->AddRectFilled(winPos + relCursor + ImVec2(DPI(5), curY), winPos + relCursor + ImVec2(DPI(5) + (mainPanelWidth - DPI(15)) * Checker::g_Progress, curY + DPI(3)), ImGui::GetColorU32(g_ThemeMain), DPI(2));
    }

    // --- RIGHT PANEL: PROCESS LOGS ---
    if (size.x > mainPanelWidth + panelSpacing) {
        ImVec2 rRelPos = relCursor + ImVec2(mainPanelWidth + panelSpacing, 0);
        ImVec2 rSize = ImVec2(size.x - (mainPanelWidth + panelSpacing), size.y);

        // Header with Copy button
        ImGui::SetCursorPos(rRelPos + ImVec2(DPI(5), 0));
        ImGui::TextColored(g_ThemeMain, "PROCESS LOGS");
        
        // Copy All Button
        ImGui::SetCursorPos(rRelPos + ImVec2(rSize.x - DPI(55), 0));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.1f, 0.1f, 0.1f, 0.8f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, g_ThemeMain);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(g_ThemeMain.x * 0.8f, g_ThemeMain.y * 0.8f, g_ThemeMain.z * 0.8f, 1));
        if (ImGui::SmallButton("Copy")) {
            std::string allLogs;
            std::lock_guard<std::mutex> lock(Checker::g_LogMutex);
            for (const auto& log : Checker::g_Logs) allLogs += log + "\n";
            CopyToClipboard(allLogs);
        }
        ImGui::PopStyleColor(3);

        ImVec2 conRelPos = rRelPos + ImVec2(0, DPI(22));
        ImVec2 conSize = ImVec2(rSize.x, rSize.y - DPI(25));

        draw->AddRectFilled(winPos + conRelPos, winPos + conRelPos + conSize, ImGui::GetColorU32(ImVec4(0.04f, 0.04f, 0.04f, 0.98f)), DPI(5));
        draw->AddRect(winPos + conRelPos, winPos + conRelPos + conSize, ImGui::GetColorU32(ImVec4(1, 1, 1, 0.08f)), DPI(5));

        ImGui::SetCursorPos(conRelPos + DPI(ImVec2(5, 5)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.05f, 0.05f, 0.05f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, g_ThemeMain);
        
        // Child with BOTH scrollbars
        if (ImGui::BeginChild("##ColoredLogScrollV4", conSize - DPI(ImVec2(10, 10)), false, 
            ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
            
            ImGui::SetWindowFontScale(0.85f);
            
            std::lock_guard<std::mutex> lock(Checker::g_LogMutex);
            if (Checker::g_Logs.empty()) {
                ImGui::TextColored(ImVec4(0.4f,0.4f,0.4f,1), "System idle. Waiting for tasks...");
            } else {
                for (const auto& log : Checker::g_Logs) {
                    ImVec4 col = ImVec4(0.9f, 0.9f, 0.9f, 1.0f);
                    if (log.find("Success") != std::string::npos || log.find("✅") != std::string::npos) col = colors::Green;
                    else if (log.find("Fail") != std::string::npos || log.find("❌") != std::string::npos) col = colors::Red;
                    else if (log.find("Trying") != std::string::npos || log.find("🔹") != std::string::npos) col = g_ThemeMain;
                    
                    ImGui::TextColored(col, "%s", log.c_str());
                }
            }
            
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 35) ImGui::SetScrollHereY(1.0f);
            ImGui::SetWindowFontScale(1.0f);
        }
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar();
    }
}
