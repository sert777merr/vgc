#pragma once
#define DPI(...) dpi::s(__VA_ARGS__, dpi::value)
#include "..\main.hpp"

inline void SetFonts(ImFontConfig cfg);

namespace dpi
{
    inline float stored = 1.f;
    inline float value = 1.f;
    inline bool changed = false;

    inline ImVec2 s(const ImVec2& vec, float dpi)   { return ImVec2(roundf(vec.x * dpi), roundf(vec.y * dpi)); }
    inline ImVec2 s(float x, float y, float dpi)    { return ImVec2(roundf(x * dpi), roundf(y * dpi)); }
    inline float s(float var, float dpi)            { return roundf(var * dpi); }
    inline float speed(float speed)                 { return speed / ImGui::GetIO().Framerate; };

    inline void ChangeDpi(ImFontConfig cfg)
        /*
            Note: This function goes between
                >> ImGui_ImplWin32_NewFrame();
                >> ImGui::NewFrame();
        */
    {
        ImGuiIO& io = ImGui::GetIO();

        if (changed)
        {
            io.Fonts->Clear();
            {
                SetFonts(cfg);

                changed = false;
            }
            io.Fonts->Build();

            ImGui_ImplDX11_CreateDeviceObjects();
        }
    }

    inline void AdjustDpi(const float& max_value, const float& min_value, const float& arg_value = 0.5)
        /*
            Note: This goes between:
                >> ImGui::End();
                >> ImGui::Render();
        */
    {
        ImGuiIO& io = GetIO();

        if (io.KeyCtrl && io.MouseWheel != 0.0f)
        {
            if (io.MouseWheel > 0 && stored < min_value)
            {
                stored += arg_value;
                changed = true;
            }

            if (io.MouseWheel < 0 && stored > max_value)
            {
                stored -= arg_value;
                changed = true;
            }
        }
        value = ImLerp(value, stored, speed(30.f));
    }
}

// Not dpi related stuff but i dont feel like im creating another file tbh

inline void SetFonts(ImFontConfig cfg)
{
    ImGuiIO& io = GetIO(); (void)io;

    for (int i = 0; i < IM_ARRAYSIZE(f.inter); i++)
        f.inter[i] = io.Fonts->AddFontFromMemoryTTF(Inter, sizeof(Inter), f.inter_sizes[i] * dpi::stored, &cfg);

    for (int i = 0; i < IM_ARRAYSIZE(f.Lexend); i++)
        f.Lexend[i] = io.Fonts->AddFontFromMemoryTTF(LexendExa, sizeof(LexendExa), f.LexendSizes[i] * dpi::stored, &cfg);

    for (int i = 0; i < IM_ARRAYSIZE(f.Icons); i++)
        f.Icons[i] = io.Fonts->AddFontFromMemoryTTF(icons, sizeof(icons), f.IconSizes[i] * dpi::stored, &cfg);

    for (int i = 0; i < IM_ARRAYSIZE(f.Icons2); i++)
        f.Icons2[i] = io.Fonts->AddFontFromMemoryTTF(Icons2, sizeof(Icons2), f.Icon2Sizes[i] * dpi::stored, &cfg);
}

inline void TREADY(float* alpha, float& obj_pos, const float& pos, float& counter, const float& delay, bool* absolute) {
    if (counter != 0 && delay != 0) alpha_a(alpha, in);
    else *alpha = GetStyle().Alpha;
    if (delay != 0) obj_pos = ImLerp(obj_pos, pos, 0.05);
    if (*alpha > 0.95) counter = 0;
    *absolute = (obj_pos >= pos - 2);
}

inline void TIMER(float* timer, float* time, const float& delay, bool* ready) {
    *timer += ImGui::GetTime() - *time;
    *time = ImGui::GetTime();
    if (*timer >= delay) *ready = true;
}