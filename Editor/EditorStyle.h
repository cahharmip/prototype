#pragma once
#include "../Engine/Library/imgui/imgui.h"

// The Badass Editor look (D-50, Q-40): its own palette, fonts, spacing, rounding and table styling, set once on top
// of ImGui. Every colour the panels use comes from here, so the look is changed in one place.
namespace EditorStyle
{
	// palette: charcoal panels, one ember accent (the game's title red, warmed) for what is selected / to press
	inline constexpr ImVec4 kBackground{ 0.067f, 0.071f, 0.086f, 1.0f };
	inline constexpr ImVec4 kPanel{ 0.102f, 0.110f, 0.133f, 1.0f };
	inline constexpr ImVec4 kPanelRaised{ 0.137f, 0.149f, 0.180f, 1.0f };
	inline constexpr ImVec4 kField{ 0.165f, 0.176f, 0.212f, 1.0f };
	inline constexpr ImVec4 kFieldHover{ 0.204f, 0.216f, 0.259f, 1.0f };
	inline constexpr ImVec4 kLine{ 0.212f, 0.224f, 0.267f, 1.0f };
	inline constexpr ImVec4 kText{ 0.902f, 0.910f, 0.925f, 1.0f };
	inline constexpr ImVec4 kTextMuted{ 0.576f, 0.596f, 0.643f, 1.0f };
	inline constexpr ImVec4 kAccent{ 0.890f, 0.345f, 0.227f, 1.0f };
	inline constexpr ImVec4 kAccentHover{ 0.957f, 0.443f, 0.322f, 1.0f };
	inline constexpr ImVec4 kAccentDim{ 0.890f, 0.345f, 0.227f, 0.22f };
	inline constexpr ImVec4 kGood{ 0.420f, 0.780f, 0.545f, 1.0f };
	inline constexpr ImVec4 kWarn{ 0.957f, 0.722f, 0.290f, 1.0f };
	inline constexpr ImVec4 kBad{ 0.937f, 0.384f, 0.380f, 1.0f };

	// fonts (Segoe UI from the Windows fonts folder; ImGui's own font if a file is missing)
	inline constexpr float kBodySize = 17.0f;
	inline constexpr float kHeadingSize = 18.0f;
	inline constexpr float kTitleSize = 22.0f;

	struct Fonts
	{
		ImFont* body = nullptr;
		ImFont* heading = nullptr; // section titles, column headers
		ImFont* title = nullptr;   // the brand in the top bar
	};
	const Fonts& GetFonts();

	// loads the fonts into the atlas and replaces the style; call before ImGui's first frame (OnImGuiReady)
	void Apply();

	// building blocks shared by every tab
	void SectionTitle(const char* text);                // heading font + a thin accent rule under it
	bool AccentButton(const char* label, ImVec2 size = ImVec2(0, 0)); // the main action of a row
	bool QuietButton(const char* label, ImVec2 size = ImVec2(0, 0));  // secondary actions ("+ Add ...")
	void Hint(const char* text);                        // muted one-line help
	bool BeginCard(const char* id, float height = 0.0f, float width = 0.0f); // a raised block that groups one section (0 = fill)
	void EndCard();
}
