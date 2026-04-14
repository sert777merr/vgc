#pragma once
#include <vector>
#include <string>
#include <imgui.h>
#include <mutex>

namespace Logger {
    struct LogEntry {
        std::string msg;
        ImU32 color;
        bool blurred;
    };
    
    struct QueuedLog {
        std::string msg;
        ImU32 color;
        float delay;
        bool blurred;
    };

    inline std::vector<LogEntry> logs;
    inline std::vector<QueuedLog> queue;
    inline std::mutex logMutex;

    inline void Add(const std::string& message, ImU32 color = IM_COL32_WHITE, bool blurred = false) {
        std::lock_guard<std::mutex> lock(logMutex);
        logs.push_back({ message, color, blurred });
        if (logs.size() > 100) logs.erase(logs.begin());
    }

    inline void AddQueued(const std::string& message, float delay, ImU32 color = IM_COL32_WHITE, bool blurred = false) {
        std::lock_guard<std::mutex> lock(logMutex);
        queue.push_back({ message, color, delay, blurred });
    }

    inline void Update(float deltaTime) {
        std::lock_guard<std::mutex> lock(logMutex);
        for (auto it = queue.begin(); it != queue.end(); ) {
            it->delay -= deltaTime;
            if (it->delay <= 0.0f) {
                logs.push_back({ it->msg, it->color, it->blurred });
                if (logs.size() > 100) logs.erase(logs.begin());
                it = queue.erase(it);
            } else {
                ++it;
            }
        }
    }

    inline void Clear() {
        std::lock_guard<std::mutex> lock(logMutex);
        logs.clear();
        queue.clear();
    }

    inline void CopyToClipboard() {
        std::lock_guard<std::mutex> lock(logMutex);
        std::string allLogs;
        for (const auto& log : logs) {
            allLogs += log.msg + "\n";
        }
        if (!allLogs.empty()) {
            ImGui::SetClipboardText(allLogs.c_str());
        }
    }
}
