#pragma once
#include "../Engine/Library/imgui/imgui.h"

namespace EditorStyle
{
	constexpr ImVec4 WithAlpha(ImVec4 c, float a) { return ImVec4(c.x, c.y, c.z, a); }

	inline constexpr ImVec4 kBackground{ 0.867f, 0.918f, 0.969f, 1.0f };
	inline constexpr ImVec4 kPanel{ 0.922f, 0.953f, 0.988f, 1.0f };
	inline constexpr ImVec4 kPanelRaised{ 0.976f, 0.988f, 1.000f, 1.0f };
	inline constexpr ImVec4 kField{ 0.827f, 0.882f, 0.949f, 1.0f };
	inline constexpr ImVec4 kFieldHover{ 0.761f, 0.839f, 0.933f, 1.0f };
	inline constexpr ImVec4 kLine{ 0.663f, 0.761f, 0.867f, 1.0f };
	inline constexpr ImVec4 kText{ 0.071f, 0.129f, 0.212f, 1.0f };
	inline constexpr ImVec4 kTextMuted{ 0.231f, 0.302f, 0.420f, 1.0f };
	inline constexpr ImVec4 kAccent{ 0.078f, 0.325f, 0.627f, 1.0f };
	inline constexpr ImVec4 kAccentHover{ 0.075f, 0.310f, 0.588f, 1.0f };
	inline constexpr ImVec4 kAccentDim = WithAlpha(kAccent, 0.11f);
	inline constexpr ImVec4 kOnFill{ 1.0f, 1.0f, 1.0f, 1.0f };
	inline constexpr ImVec4 kGood{ 0.071f, 0.341f, 0.188f, 1.0f };
	inline constexpr ImVec4 kWarn{ 0.459f, 0.261f, 0.000f, 1.0f };
	inline constexpr ImVec4 kBad{ 0.580f, 0.106f, 0.106f, 1.0f };
	inline constexpr ImVec4 kRefusedCard{ 0.976f, 0.871f, 0.871f, 1.0f };
	inline constexpr ImVec4 kProblemCard{ 0.984f, 0.906f, 0.906f, 1.0f };
	inline constexpr ImVec4 kWarningCard{ 0.980f, 0.937f, 0.847f, 1.0f };
	inline constexpr ImVec4 kHairline = kLine;
	inline constexpr ImVec4 kRowHover = WithAlpha(kText, 0.06f);
	inline constexpr ImVec4 kRowAlt = WithAlpha(kText, 0.03f);
	inline constexpr ImVec4 kSheetGroup = WithAlpha(kText, 0.045f);
	inline constexpr ImVec4 kModalDim = WithAlpha(kText, 0.35f);
	inline constexpr ImVec4 kViewportBar{ 0.059f, 0.106f, 0.169f, 0.78f };
	inline constexpr ImVec4 kViewportText{ 0.918f, 0.949f, 0.984f, 1.0f };
	inline constexpr ImVec4 kViewportTextMuted{ 0.659f, 0.729f, 0.820f, 1.0f };
	inline constexpr ImVec4 kChipInput = kAccentHover;
	inline constexpr ImVec4 kChipAttribute{ 0.028f, 0.346f, 0.384f, 1.0f };
	inline constexpr ImVec4 kChipEffect{ 0.356f, 0.184f, 0.610f, 1.0f };
	inline constexpr ImVec4 kChipCurrent{ 0.134f, 0.336f, 0.141f, 1.0f };
	inline constexpr ImVec4 kChipSignal = kWarn;
	inline constexpr ImVec4 kChipTask{ 0.265f, 0.300f, 0.346f, 1.0f };
	inline constexpr ImVec4 kChipMode{ 0.540f, 0.120f, 0.340f, 1.0f };
	inline constexpr float kChipTint = 0.06f;
	inline constexpr float kChipOutline = 0.45f;
	inline constexpr float kChipFill = 0.92f;

	inline constexpr float kBodySize = 17.0f;
	inline constexpr float kHeadingSize = 18.0f;
	inline constexpr float kTitleSize = 22.0f;

	struct Fonts
	{
		ImFont* body = nullptr;
		ImFont* heading = nullptr;
		ImFont* title = nullptr;
	};
	const Fonts& GetFonts();

	void Apply();

	void SectionTitle(const char* text);
	bool AccentButton(const char* label, ImVec2 size = ImVec2(0, 0));
	bool QuietButton(const char* label, ImVec2 size = ImVec2(0, 0));
	void Hint(const char* text);
	void Hairlines(ImVec2 min, ImVec2 max);
	bool BeginCard(const char* id, float height = 0.0f, float width = 0.0f);
	void EndCard();
	float Chip(const char* text, ImVec4 colour, bool fill = false);
}
