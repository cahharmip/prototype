#include "EditorStyle.h"
#include <windows.h>

namespace
{
	EditorStyle::Fonts g_fonts;

	ImFont* AddFont(const char* file, float size)
	{
		// the atlas copies what it needs; a missing file (a Windows without Segoe UI) keeps ImGui's own font
		if (GetFileAttributesA(file) == INVALID_FILE_ATTRIBUTES) return nullptr;
		ImFontConfig config;
		config.OversampleH = 2; // crisper small text at the body size
		return ImGui::GetIO().Fonts->AddFontFromFileTTF(file, size, &config);
	}
}

namespace EditorStyle
{
	const Fonts& GetFonts() { return g_fonts; }

	void Apply()
	{
		ImGuiIO& io = ImGui::GetIO();
		g_fonts.body = AddFont("C:/Windows/Fonts/segoeui.ttf", kBodySize);
		g_fonts.heading = AddFont("C:/Windows/Fonts/seguisb.ttf", kHeadingSize);
		g_fonts.title = AddFont("C:/Windows/Fonts/segoeuib.ttf", kTitleSize);
		if (g_fonts.body) io.FontDefault = g_fonts.body;
		if (!g_fonts.heading) g_fonts.heading = g_fonts.body;
		if (!g_fonts.title) g_fonts.title = g_fonts.heading;

		ImGuiStyle& s = ImGui::GetStyle();
		s = ImGuiStyle(); // start from the neutral metrics, not the dark preset the engine set
		s.WindowPadding = ImVec2(14, 12);
		s.FramePadding = ImVec2(10, 6);
		s.CellPadding = ImVec2(10, 6);
		s.ItemSpacing = ImVec2(10, 8);
		s.ItemInnerSpacing = ImVec2(8, 6);
		s.IndentSpacing = 18;
		s.ScrollbarSize = 12;
		s.GrabMinSize = 10;
		s.WindowRounding = 0;   // the panels tile the window: square outer edges
		s.ChildRounding = 8;
		s.FrameRounding = 6;
		s.PopupRounding = 8;
		s.ScrollbarRounding = 6;
		s.GrabRounding = 6;
		s.TabRounding = 6;
		s.WindowBorderSize = 0;
		s.ChildBorderSize = 1;
		s.PopupBorderSize = 1;
		s.FrameBorderSize = 0;
		s.TabBorderSize = 0;
		s.SeparatorTextBorderSize = 2;
		s.WindowTitleAlign = ImVec2(0.0f, 0.5f);
		s.SelectableTextAlign = ImVec2(0.0f, 0.5f);

		ImVec4* c = s.Colors;
		c[ImGuiCol_Text] = kText;
		c[ImGuiCol_TextDisabled] = kTextMuted;
		c[ImGuiCol_WindowBg] = kPanel;
		c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_PopupBg] = kPanelRaised;
		c[ImGuiCol_Border] = kLine;
		c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_FrameBg] = kField;
		c[ImGuiCol_FrameBgHovered] = kFieldHover;
		c[ImGuiCol_FrameBgActive] = kFieldHover;
		c[ImGuiCol_TitleBg] = kBackground;
		c[ImGuiCol_TitleBgActive] = kBackground;
		c[ImGuiCol_TitleBgCollapsed] = kBackground;
		c[ImGuiCol_MenuBarBg] = kBackground;
		c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_ScrollbarGrab] = kLine; // the field blue is too faint on the cards for a thumb you need to find
		c[ImGuiCol_ScrollbarGrabHovered] = kTextMuted;
		c[ImGuiCol_ScrollbarGrabActive] = kAccent;
		c[ImGuiCol_CheckMark] = kAccent;
		c[ImGuiCol_SliderGrab] = kAccent;
		c[ImGuiCol_SliderGrabActive] = kAccentHover;
		c[ImGuiCol_Button] = kField;
		c[ImGuiCol_ButtonHovered] = kFieldHover;
		c[ImGuiCol_ButtonActive] = kAccentDim;
		c[ImGuiCol_Header] = kAccentDim;            // the selected row
		c[ImGuiCol_HeaderHovered] = kRowHover;
		c[ImGuiCol_HeaderActive] = kAccentDim;
		c[ImGuiCol_Separator] = kLine;
		c[ImGuiCol_SeparatorHovered] = kAccent;
		c[ImGuiCol_SeparatorActive] = kAccent;
		c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_ResizeGripHovered] = kAccentDim;
		c[ImGuiCol_ResizeGripActive] = kAccent;
		c[ImGuiCol_Tab] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_TabHovered] = kField;
		c[ImGuiCol_TabSelected] = kPanelRaised;
		c[ImGuiCol_TabSelectedOverline] = kAccent;
		c[ImGuiCol_TabDimmed] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_TabDimmedSelected] = kPanelRaised;
		c[ImGuiCol_TabDimmedSelectedOverline] = kAccent;
		c[ImGuiCol_TableHeaderBg] = kBackground;
		c[ImGuiCol_TableBorderStrong] = kLine;
		c[ImGuiCol_TableBorderLight] = ImVec4(kLine.x, kLine.y, kLine.z, 0.55f);
		c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
		c[ImGuiCol_TableRowBgAlt] = kRowAlt;
		c[ImGuiCol_TextSelectedBg] = kAccentDim;
		c[ImGuiCol_NavHighlight] = kAccent;
		c[ImGuiCol_ModalWindowDimBg] = kModalDim;
	}

	void SectionTitle(const char* text)
	{
		ImGui::PushFont(g_fonts.heading);
		ImGui::TextUnformatted(text);
		ImGui::PopFont();
		const ImVec2 p = ImGui::GetCursorScreenPos();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->AddRectFilled(ImVec2(p.x, p.y - 4), ImVec2(p.x + 28, p.y - 2), ImGui::GetColorU32(kAccent), 1.0f);
		ImGui::Dummy(ImVec2(0, 2));
	}

	bool AccentButton(const char* label, ImVec2 size)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccentHover);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, kAccent);
		ImGui::PushStyleColor(ImGuiCol_Text, kOnAccent);
		const bool pressed = ImGui::Button(label, size);
		ImGui::PopStyleColor(4);
		return pressed;
	}

	bool QuietButton(const char* label, ImVec2 size)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, kAccentHover);
		const bool pressed = ImGui::Button(label, size);
		ImGui::PopStyleColor(2);
		return pressed;
	}

	void Hint(const char* text)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, kTextMuted);
		ImGui::TextWrapped("%s", text);
		ImGui::PopStyleColor();
	}

	void Hairlines(ImVec2 min, ImVec2 max)
	{
		// ImGui's background list draws under every window: only the gaps between the panels stay visible
		ImGui::GetBackgroundDrawList()->AddRectFilled(min, max, ImGui::GetColorU32(kHairline));
	}

	bool BeginCard(const char* id, float height, float width)
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, kPanelRaised);
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 12));
		const bool open = ImGui::BeginChild(id, ImVec2(width, height), ImGuiChildFlags_Border | (height <= 0.0f ? ImGuiChildFlags_AutoResizeY : 0) | ImGuiChildFlags_AlwaysUseWindowPadding);
		return open;
	}

	void EndCard()
	{
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		ImGui::Dummy(ImVec2(0, 4));
	}

	float Chip(const char* text, ImVec4 colour, bool fill)
	{
		const ImVec2 pad(8, 2);
		const ImVec2 ts = ImGui::CalcTextSize(text);
		const ImVec2 size(ts.x + pad.x * 2, ts.y + pad.y * 2);
		const ImVec2 p = ImGui::GetCursorScreenPos();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec4 back(colour.x, colour.y, colour.z, fill ? kChipFill : kChipTint);
		dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), ImGui::GetColorU32(back), size.y * 0.5f);
		if (!fill) dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), ImGui::GetColorU32(ImVec4(colour.x, colour.y, colour.z, kChipOutline)), size.y * 0.5f);
		dl->AddText(ImVec2(p.x + pad.x, p.y + pad.y), ImGui::GetColorU32(fill ? kOnAccent : colour), text);
		ImGui::Dummy(size);
		return size.x;
	}
}
