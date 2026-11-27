#pragma once
#include "../Engine/Library/imgui/imgui.h"

// The Badass Editor look (D-50, Q-40): its own palette, fonts, spacing, rounding and table styling, set once on top
// of ImGui. Every colour the panels use comes from here, so the look is changed in one place.
namespace EditorStyle
{
	// a palette colour at another opacity: tints and washes stay tied to the colour they come from
	constexpr ImVec4 WithAlpha(ImVec4 c, float a) { return ImVec4(c.x, c.y, c.z, a); }

	// palette (D-57): a light-blue theme. Pale blue panels, near-white cards, dark navy text, one strong blue accent for
	// what is selected / to press. Every text colour below reaches WCAG AA (4.5:1) on every surface it is drawn on:
	// panels, cards, fields, the message cards and the sheet's rows with every tint stacked (alternate row + group band
	// + selection / hover), so a designer can read it for hours.
	inline constexpr ImVec4 kBackground{ 0.867f, 0.918f, 0.969f, 1.0f };  // the window behind the panels; the sheet
	inline constexpr ImVec4 kPanel{ 0.922f, 0.953f, 0.988f, 1.0f };       // side panels, one step lighter than the back
	inline constexpr ImVec4 kPanelRaised{ 0.976f, 0.988f, 1.000f, 1.0f }; // cards, popups, the open tab: near white
	inline constexpr ImVec4 kField{ 0.827f, 0.882f, 0.949f, 1.0f };       // inputs and buttons: a blue a step darker than the back, so a field reads as a field on every panel
	inline constexpr ImVec4 kFieldHover{ 0.761f, 0.839f, 0.933f, 1.0f };  // hover darkens on a light theme (lightening would vanish into the cards)
	inline constexpr ImVec4 kLine{ 0.663f, 0.761f, 0.867f, 1.0f };        // borders, separators, scrollbar grab
	inline constexpr ImVec4 kText{ 0.071f, 0.129f, 0.212f, 1.0f };        // dark navy, not black: softer on the blue, still >= 13:1
	inline constexpr ImVec4 kTextMuted{ 0.231f, 0.302f, 0.420f, 1.0f };   // labels and hints
	inline constexpr ImVec4 kAccent{ 0.078f, 0.325f, 0.627f, 1.0f };      // the theme's strong blue: dark enough for white text on it and for blue text on every panel
	inline constexpr ImVec4 kAccentHover{ 0.075f, 0.310f, 0.588f, 1.0f }; // darker, not lighter: also used as link-like text, where darker reads better
	inline constexpr ImVec4 kAccentDim = WithAlpha(kAccent, 0.11f);       // the selected row: a light blue tint, so the coloured chips on that row stay readable
	inline constexpr ImVec4 kOnFill{ 1.0f, 1.0f, 1.0f, 1.0f };            // text on any solid fill: the accent button, the LAYER / TODO / status chips
	// status colours: deep shades, because a light background washes out the bright ones a dark theme uses
	inline constexpr ImVec4 kGood{ 0.071f, 0.341f, 0.188f, 1.0f };
	inline constexpr ImVec4 kWarn{ 0.459f, 0.261f, 0.000f, 1.0f };
	inline constexpr ImVec4 kBad{ 0.580f, 0.106f, 0.106f, 1.0f };         // the deepest of the three: red loses the most contrast on the blue rows
	// message cards behind the problem / warning lists: opaque pale red / amber. A see-through tint of the status colour
	// mixes with the blue behind it into mauve / grey and stops reading as "error" / "warning"; these keep >= 5:1 for kBad
	inline constexpr ImVec4 kRefusedCard{ 0.976f, 0.871f, 0.871f, 1.0f }; // a whole file refused
	inline constexpr ImVec4 kProblemCard{ 0.984f, 0.906f, 0.906f, 1.0f }; // problems in a loaded file
	inline constexpr ImVec4 kWarningCard{ 0.980f, 0.937f, 0.847f, 1.0f };
	// the 1 px hairlines between panels. Current design: the engine clears every frame to black (the game wants that), so
	// each tab paints its own panel gaps in this border blue before drawing the panels. The alternative is a clear colour
	// the editor can set in Engine/ (GraphicDevice::BeginFrame); that is an engine change, left to the Director.
	inline constexpr ImVec4 kHairline = kLine;
	// table rows: navy at a low alpha, because white-on-light (the dark theme's trick) is invisible here
	inline constexpr ImVec4 kRowHover = WithAlpha(kText, 0.06f);
	inline constexpr ImVec4 kRowAlt = WithAlpha(kText, 0.03f);
	inline constexpr ImVec4 kSheetGroup = WithAlpha(kText, 0.045f);       // a group's row band in the sheet (stacks on kRowAlt)
	inline constexpr ImVec4 kModalDim = WithAlpha(kText, 0.35f);          // behind a modal: dims without going black
	// the 3D viewport is the engine's own render (dark, unchanged by this theme), so the text drawn over it stays light
	inline constexpr ImVec4 kViewportBar{ 0.059f, 0.106f, 0.169f, 0.78f };
	inline constexpr ImVec4 kViewportText{ 0.918f, 0.949f, 0.984f, 1.0f };
	inline constexpr ImVec4 kViewportTextMuted{ 0.659f, 0.729f, 0.820f, 1.0f };
	// condition chips in the Behavior sheet: one hue per kind of condition, so a row reads at a glance. Deep shades:
	// the chip text is drawn in its own hue on a kChipTint wash of it, and must stay >= 4.5:1 on the darkest row stack
	inline constexpr ImVec4 kChipInput = kAccentHover;                       // a button: the accent's blue (the player's hand), its deep shade for text
	inline constexpr ImVec4 kChipAttribute{ 0.028f, 0.346f, 0.384f, 1.0f }; // a value of the actor (teal)
	inline constexpr ImVec4 kChipEffect{ 0.356f, 0.184f, 0.610f, 1.0f };    // an effect on the actor (violet)
	inline constexpr ImVec4 kChipCurrent{ 0.134f, 0.336f, 0.141f, 1.0f };   // a value of the current state (green)
	inline constexpr ImVec4 kChipEvent = kWarn;                              // something that happened: the warning amber, the one amber of the theme
	inline constexpr ImVec4 kChipTask{ 0.265f, 0.300f, 0.346f, 1.0f };      // the Task says it is done (slate)
	inline constexpr ImVec4 kChipMode{ 0.540f, 0.120f, 0.340f, 1.0f };      // a tester's test mode (rose): a switch outside play, unlike every other hue
	inline constexpr float kChipTint = 0.06f;    // the wash behind an outlined chip: low, so its coloured text keeps contrast on stacked row tints
	inline constexpr float kChipOutline = 0.45f; // its rim: enough to show the chip's edge on any row
	inline constexpr float kChipFill = 0.92f;    // a filled chip (LAYER, TODO): near solid, kOnFill text on it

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
	void Hairlines(ImVec2 min, ImVec2 max);             // paints kHairline under the panels in this rect (call before them)
	bool BeginCard(const char* id, float height = 0.0f, float width = 0.0f); // a raised block that groups one section (0 = fill)
	void EndCard();
	// a small rounded label drawn inline (a condition, a TODO badge); returns its width. `fill` = solid background
	float Chip(const char* text, ImVec4 colour, bool fill = false);
}
