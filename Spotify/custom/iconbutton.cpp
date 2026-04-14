#include "custom.hpp"
#include <unordered_map>

struct IconBtn {
	ImVec4 col;
	float time = 0.1;
};

auto Gui::IconButton(const std::string& icon, const ImVec2& pos) -> bool {
	ImGuiWindow* window = GetCurrentWindow();
	if (window->SkipItems) return false;

	ImGuiID id = window->GetID(icon.c_str());
	static std::map<ImGuiID, IconBtn> anim;
	auto& w = anim.emplace(id, IconBtn{}).first->second;

	PushFont(f.Icons2[0]);

	ImVec2 text_size = CalcTextSize(icon.c_str());

	SetCursorPos(pos);
	bool result = InvisibleButton(icon.c_str(), text_size);

	bool hov = IsItemHovered();
	bool act = IsItemActive();

	ImVec4 col = act ? colors::White : hov ? colors::Gray2 : colors::Gray3;

	w.col = ImLerp(w.col, col, w.time);

	window->DrawList->AddText(window->Pos + pos, GetColorU32(w.col), icon.c_str());

	PopFont();
	return result;
}