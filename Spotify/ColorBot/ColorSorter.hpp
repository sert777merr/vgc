#pragma once
#include <iostream>

#include <vector>
#include <cmath>
#include <windows.h>
#include <memory> 
#include <mutex>  
#include "Config.hpp"
#include "vec2.hpp"

inline bool useIstrigFilter = false;

class PixelSearcher {
private:
    static constexpr int size = 60;
    int monitor = 0;

public:

    void RGBtoHSV(int r, int g, int b, float& h, float& s, float& v) {
        double red = r / 255.0;
        double green = g / 255.0;
        double blue = b / 255.0;

        double max_value = (red > green) ? ((red > blue) ? red : blue) : ((green > blue) ? green : blue);
        double min_value = (red < green) ? ((red < blue) ? red : blue) : ((green < blue) ? green : blue);
        double delta = max_value - min_value;

        if (max_value == 0) {
            s = 0;
        }
        else {
            s = delta / max_value;
        }

        if (max_value == min_value) {
            h = 0;
        }
        else {
            if (max_value == red) {
                h = (green - blue) / delta + (green < blue ? 6 : 0);
            }
            else if (max_value == green) {
                h = (blue - red) / delta + 2;
            }
            else {
                h = (red - green) / delta + 4;
            }
            h /= 6;
        }

        v = max_value;
    }

    bool IsPurpleColor(int red, int green, int blue) {
        float hue, saturation, value;
        RGBtoHSV(red, green, blue, hue, saturation, value);

        int hue_int = static_cast<int>(hue * 360);
        int saturation_int = static_cast<int>(saturation * 100);
        int value_int = static_cast<int>(value * 100);

        // Always use config values set by the UI
        if (red >= cfg::menorRGB[0] && red <= cfg::maiorRGB[0] &&
            green >= cfg::menorRGB[1] && green <= cfg::maiorRGB[1] &&
            blue >= cfg::menorRGB[2] && blue <= cfg::maiorRGB[2] &&
            hue_int >= cfg::menorHSV[0] && hue_int <= cfg::maiorHSV[0] &&
            saturation_int >= cfg::menorHSV[1] && saturation_int <= cfg::maiorHSV[1] &&
            value_int >= cfg::menorHSV[2] && value_int <= cfg::maiorHSV[2]) {
            return true;
        }

        return false;
    }

};
inline void ProcessImage(BYTE* screenData, int w, int h) {

    PixelSearcher PS;
    Vector2 middle_screen(Width / 2, Height / 2);

    struct PurplePixel {
        int x;
        int y;
    };

    std::vector<PurplePixel> purplePixels; 
    int closestX = 0;
    int closestY = 0;
    const int MAX_INT_VALUE = 2147483647; 
    int closestDistanceSquared = MAX_INT_VALUE; 

    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w * 4; i += 4) {
            int red = screenData[i + (j * w * 4) + 2];
            int green = screenData[i + (j * w * 4) + 1];
            int blue = screenData[i + (j * w * 4) + 0];

            if (PS.IsPurpleColor(red, green, blue)) {
                oX = i / 4 + (middle_screen.x - (w / 2));
                oY = j + (middle_screen.y - (h / 2));
                silent_x = (i / 4) - (w / 2);
                silent_y = j - (h / 2);
                PurplePixel pixel;
                int dx = (i / 4) - (w / 2) + cfg::head_offset_x;
                int dy = j - (h / 2) + cfg::head_offset_y;
                int distanceSquared = dx * dx + dy * dy;
                if (distanceSquared < closestDistanceSquared) {
                    closestDistanceSquared = distanceSquared;
                    pixel.x = dx;
                    pixel.y = dy;
                }
                purplePixels.push_back(pixel);
            }
        }
    }

    if (!purplePixels.empty()) {
        std::sort(purplePixels.begin(), purplePixels.end(), [](const PurplePixel& a, const PurplePixel& b) {
            return a.x < b.x;
            });

        int highestY = h; 
        for (const auto& pixel : purplePixels) {
            if (pixel.y < highestY) {
                highestY = pixel.y;
                closestX = pixel.x;
                closestY = pixel.y;
            }
        }
    }

    aim_x = closestX;
    aim_y = closestY;
}

inline void Triggerbot() {

    int pixel_sens = 90;
    int pixelcolorcustom;
    if (cfg::color_mode == 0 || cfg::color_mode == 1) {
        pixelcolorcustom = RGB(235, 105, 254);
    }
    else if (cfg::color_mode == 2) {
        pixelcolorcustom = RGB(255, 255, 85);
    }
    else if (cfg::color_mode == 3) {
        pixelcolorcustom = RGB(254, 99, 106);
    }

    COLORREF pixel_color = pixelcolorcustom;
    int leftbound = Width / 2 - cfg::triggerbot_fovX;
    int rightbound = Width / 2 + cfg::triggerbot_fovX;
    int topbound = Height / 2 - cfg::triggerbot_fovY;
    int bottombound = Height / 2 + cfg::triggerbot_fovY;

        if ((GetAsyncKeyState)(cfg::triggerbot_key) && cfg::triggerbot_ativo) {
            HDC hdcScreen = GetDC(NULL);
            HDC hdcMem = CreateCompatibleDC(hdcScreen);

            int width = rightbound - leftbound;
            int height = bottombound - topbound;

            BITMAPINFOHEADER bmpInfo = { 0 };
            bmpInfo.biSize = sizeof(BITMAPINFOHEADER);
            bmpInfo.biPlanes = 1;
            bmpInfo.biBitCount = 32;
            bmpInfo.biWidth = width;
            bmpInfo.biHeight = -height;
            bmpInfo.biCompression = BI_RGB;
            LPBYTE lpBits = NULL;
            HBITMAP hBitmap = CreateDIBSection(hdcScreen, (BITMAPINFO*)&bmpInfo, DIB_RGB_COLORS, (LPVOID*)&lpBits, NULL, 0);
            if (hBitmap != NULL) {
                SelectObject(hdcMem, hBitmap);
                BitBlt(hdcMem, 0, 0, width, height, hdcScreen, leftbound, topbound, SRCCOPY);
                for (int i = 0; i < width * height; i++) {
                    int r = lpBits[i * 4 + 2];
                    int g = lpBits[i * 4 + 1];
                    int b = lpBits[i * 4];
                    if (abs(r - GetRValue(pixel_color)) < pixel_sens &&
                        abs(g - GetGValue(pixel_color)) < pixel_sens &&
                        abs(b - GetBValue(pixel_color)) < pixel_sens)
                    {
                        if (!((GetAsyncKeyState)(VK_LBUTTON))) {
                            XD.MouseEvent(0, 0, Driver::LeftButtonDown);
                            std::this_thread::sleep_for(std::chrono::milliseconds(1));
                            XD.MouseEvent(0, 0, Driver::LeftButtonUp);
                            std::this_thread::sleep_for(std::chrono::milliseconds(cfg::triggerbot_delay));
                        }
                        break;
                    }
                }
                DeleteObject(hBitmap);
            }
            DeleteDC(hdcMem);
            ReleaseDC(NULL, hdcScreen);
        }
}


inline void CaptureScreen() {


    bool moved_mouse = false;
    bool skipNextFrames = false;
    Vector2 middle_screen(Width / 2, Height / 2);

    BYTE* screenData = (BYTE*)malloc(Width * Height);

    while (true) {
        // Only run if tab is active OR background running is enabled
        if (!cfg::is_game_tab_active && !cfg::run_background) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Low power mode
            continue;
        }

        int w, h;
        {
            std::lock_guard<std::mutex> lock(fovMutex);
            w = currentFOV * 2;
            h = currentFOV * 2;
        }
        HDC hScreen = GetDC(NULL);
        HDC hDC = CreateCompatibleDC(hScreen);
        HBITMAP hBitmap = CreateCompatibleBitmap(hScreen, w, h);
        // BYTE* screenData = (BYTE*)malloc(Width * Height); // Moved outside

        if (!skipNextFrames) {
            if (moved_mouse) {
                Aimbot(aim_x, aim_y, cfg::aimbot_smooth);
                // Magnet(aim_x, aim_y, cfg::aimassist_smooth);
                moved_mouse = false;
            }
            SelectObject(hDC, hBitmap);
            BitBlt(hDC, 0, 0, w, h, hScreen, middle_screen.x - (w / 2), middle_screen.y - (h / 2), SRCCOPY);

            BITMAPINFO  bmi = { 0 };
            bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h;
            bmi.bmiHeader.biCompression = BI_RGB;


            GetDIBits(hDC, hBitmap, 0, h, screenData, &bmi, DIB_RGB_COLORS);

            ProcessImage(screenData, w, h);
            Triggerbot();
            DeleteObject(hBitmap);
            DeleteDC(hDC);
            ReleaseDC(NULL, hScreen);
            // free(screenData); // Moved outside

        }
        
        // Enforce minimum sleep to prevent CPU starvation/lock contention
        int sleepTime = (cfg::sleep < 1) ? 1 : cfg::sleep;
        std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
        skipNextFrames = false;
        moved_mouse = true;
    }
    
    // Cleanup if loop ever breaks (though it's infinite)
    if (screenData) free(screenData);
}
