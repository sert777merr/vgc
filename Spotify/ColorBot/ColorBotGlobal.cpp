#include "imgui.h"
#include "Aimbot.hpp"
#include "Config.hpp"
#include "Driver.hpp"
#include <mutex>


Driver::Comms XD;
std::mutex fovMutex; 
int currentFOV = 0; 
bool key_ativa = false;
int aim_x = 0;
int aim_y = 0;
int Width = 1920; 
int Height = 1080;
int oX = 0, oY = 0;
int silent_x = 0, silent_y = 0;
int fov = 0;

int SelectedTab = 0;
ImFont* font2 = nullptr;
ImFont* font3 = nullptr;

namespace Menu {
    float DPI_SCALE = 1.0f;
    ImFont* Bold = nullptr;
    ImFont* Medium = nullptr;
    ImFont* Regular = nullptr;
    ImFont* Light = nullptr;
    ImColor MenuColor = ImColor(128, 0, 128);
}
