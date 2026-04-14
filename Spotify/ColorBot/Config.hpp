#pragma once
#include <Windows.h>


namespace cfg
{
    inline int color_mode = 0;

    inline bool aimbot_ativo{ false };
    inline int aimkey = { 0 };
    inline int aimkey2 = { 0 };
    inline int head_offset_x{ 0 };
    inline int head_offset_y{ 0 };
    inline int aimbot_fov{ 0 };
    inline float aimbot_smooth{ 0.0f };
    inline int speed{ 0 };
    inline int sleep{ 0 };

    inline bool recoil_ativo{ false };
    inline int recoil_length{ 0 };
    inline int recoil_sleep{ 0 };
    inline int time_to_start{ 0 };
    inline int recoil_key = { 0 };
    inline float recoil_speed{ 0.0f };
    inline double recoil_offset{ 0 };

    inline bool aimassist_ativo{ false };
    inline int assist_aimkey = { 0 };
    inline int assist_head_offset_x{ 0 };
    inline int assist_head_offset_y{ 0 };
    inline int aimassist_fov{ 0 };
    inline float aimassist_smooth{ 0.0f };
    inline int assist_speed{ 0 };
    inline int assist_sleep{ 0 };

    inline bool flicker_ativo{ false };
    inline int flicker_key{ 0 };
    inline int flicker_fov{ 0 };
    inline int flicker_delay_between_shots{ 0 };
    inline float flicker_distance = 0.0f;

    inline bool silent_ativo{ false };
    inline int silent_key{ 0 };
    inline int silent_head_offset_x{ 0 };
    inline int silent_head_offset_y{ 0 };
    inline int silent_fov{ 0 };
    inline int silent_delay_between_shots{ 0 };
    inline float distance = 0.0f;

    inline bool triggerbot_ativo{ false };
    inline bool draw_fov{ false };
    inline int triggerbot_key{ 0 };
    inline int triggerbot_delay{ 0 };
    inline int triggerbot_fovX{ 0 };
    inline int triggerbot_fovY{ 0 };

    // cores
    inline int menorRGB[3] = { 70, 0, 120 };
    inline int maiorRGB[3] = { 255, 190, 255 };
    inline int menorHSV[3] = { 270, 38, 40 };
    inline int maiorHSV[3] = { 310, 100, 100 };

    inline bool run_background{ false };
    inline bool is_game_tab_active{ false };
}