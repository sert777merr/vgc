#pragma once
#include "dpi.hpp"
#include "..\ext\imrotate.hpp"

inline DWORD WindowFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoTitleBar |
						   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove;
enum UpdateStatus {
	New,
	Old
};

enum SerialStatus {
	Changed,
	Unchanged
};

extern void SaveSettings(bool silent = false);
extern float g_SaveMessageTimer;
extern float g_MonitorWidth;
extern bool g_MonitorExpanded;
inline float g_ExactLOffset = 0.0f;
inline float g_ExactTOffset = 0.0f;

namespace Gui {
	bool Begin(const std::string& name, const ImVec2& size);
	void SideBegin(const std::string& name, const ImVec2& size);
    void BottomBegin(const std::string& name, const ImVec2& size);
    void TopBegin(const std::string& name, const ImVec2& size);
	bool Text(const std::string& text, const ImVec2& pos, const float& delay, ImVec4 col = colors::White);
	void Child(const std::string& name, const ImVec2& pos, const ImVec2& size);
	bool DrawAnimLine(const float& delay, const ImVec2& pos, const float& halfXsize);
	bool ShowInfo(const std::string& text, const std::string& serial, const ImVec2& pos, const float& delay, ImVec4 col);
	bool ChildVoid(const std::string& name, const std::string& icon, const ImVec2& pos, const ImVec2& size, const float& delay, bool(*function)());
	bool Update(const std::string& label, const std::string& feature1, const std::string& feature2, const std::string& feature3, const ImVec2& pos_arg, const float& delay, UpdateStatus status);
	bool Serial(const std::string& name, const std::string& serial, const ImVec2& pos_arg, const float& delay, SerialStatus stauts);
	auto IconButton(const std::string& icon, const ImVec2& pos) -> bool;
}

namespace Items {
	bool Product(const std::string& label, const std::string& description, const ImVec2& pos_arg, const float& delay, ID3D11ShaderResourceView* texture, bool* v = &variables::AllowHover);
	bool Button(const std::string& label, const ImVec2& pos_arg, const ImVec2& size, const float& delay, const std::string& id = "");
	bool Input(const std::string& label, const ImVec2& pos, const float& delay, static char buf[], size_t buf_size, ImGuiInputTextFlags flags);
	bool ArrowButton(const std::string& label, const ImVec2& pos_arg, const float& delay_arg);
	bool Media(const std::string& label, const ImVec2& pos_arg, const float& delay);
	bool Tab(const std::string& label, const std::string& icon, const ImVec2& pos_arg, const float& delay, bool active);
	bool DiscordButton(const std::string& label, const ImVec2& pos_arg, const float& delay);
	bool ItemBox(const std::string& label, const std::string& description, const ImVec2& pos_arg, const float& delay, bool* v);
}

namespace ItemColors 
{
	namespace Button 
	{
		inline ImVec4 BgAct = ImColor(235, 112, 44, 255);
		inline ImVec4 BgHov = colors::Main;
		inline ImVec4 Bg = colors::Second;

		inline ImVec4 TextCAct = ImColor(240, 240, 240, 255);
		inline ImVec4 TextCHov = colors::White;
		inline ImVec4 TextC = ImColor(205, 205, 205, 255);
	}

	namespace Input
	{
		inline ImVec4 LineAct = colors::Main;
		inline ImVec4 Line = colors::Second;
	}

	namespace MediaBall 
	{
		inline ImVec4 IconCol				= ImColor(255, 200, 165, 255);
		inline ImVec4 IconColHov			= colors::White;
		inline ImVec4 Bg					= colors::Second;
		inline ImVec4 Border				= ImVec4(Bg.x, Bg.y, Bg.z, 0.25);
	}

	namespace Tab
	{
		inline ImVec4 Bg					= colors::Second;
		inline ImVec4 Border				= colors::Second;
		inline ImVec4 TextC					= colors::White;
		inline ImVec4 Icon					= ImColor(187, 126, 94, 255);
		inline ImVec4 IconAct				= ImColor(255, 150, 90, 255);
	}

	namespace ItemBox 
	{
		inline ImVec4 Bg					= ImColor(11, 11, 11, 255);
		inline ImVec4 CircleBg				= ImColor(32, 32, 32, 255);
		inline ImVec4 CircleBgAct			= colors::Main;
		inline ImVec4 Circle				= ImColor(100, 100, 100, 255);
		inline ImVec4 CircleAct				= ImColor(217, 217, 217, 255);
		inline ImVec4 TextN					= colors::Gray2;
		inline ImVec4 TextAct				= ImColor(217, 217, 217, 255);
	}
}
