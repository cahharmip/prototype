#include "TesterModes.h"
#include "../../Engine/Core/Headless.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <map>
#include <string>

namespace
{
	// "actor/mode" -> option id the tester picked. Kept for the whole process (not saved): a Retry keeps the mode
	// being tested, a new game session starts from the files' defaults
	std::map<std::string, std::string> s_picked;

	std::string Key(const ActorRuntime& a, const ModeDecl& m) { return a.id + "/" + m.id; }
	std::wstring Wide(const std::string& s) { return Debug::ToWideString(s.c_str()); }

	void Log(const ActorRuntime& a, int mode, const wchar_t* why)
	{
		const ModeDecl& m = a.modes.Decls()[mode];
		Debug::Log(L"Mode " + Wide(a.id) + L"." + Wide(m.id) + L" = " + Wide(a.modes.Chosen(mode).id) + L" (" + why + L")\n");
	}

	// the label sits just above the player's HP bar (DemoScene::DrawHud: x 40, top at H - 60), one line per mode
	constexpr float kLabelX = 40.0f;
	constexpr float kLabelBottomFromScreenBottom = 66.0f;
	constexpr float kLabelSize = 20.0f;
}

void TesterModes::Apply(std::vector<std::unique_ptr<ActorRuntime>>& actors)
{
	std::wstring problems;
	for (auto& a : actors)
		for (int i = 0; i < (int)a->modes.Decls().size(); ++i)
		{
			const ModeDecl& m = a->modes.Decls()[i];
			if (Headless::Active())
			{
				const std::wstring value = m.headlessFlag.empty() ? L"" : Headless::Flag(Wide(m.headlessFlag));
				if (value.empty()) { Log(*a, i, L"default"); continue; }
				int option = -1;
				for (int o = 0; o < (int)m.options.size(); ++o) if (Wide(m.options[o].id) == value) option = o;
				if (option < 0)
				{
					std::wstring known;
					for (const ModeOption& o : m.options) known += (known.empty() ? L"" : L"|") + Wide(o.id);
					problems += L"  " + Wide(m.headlessFlag) + L" " + value + L": not an option of " + Wide(a->id) + L"." + Wide(m.id) + L" (" + known + L")\n";
					continue;
				}
				a->modes.Choose(i, option);
				Log(*a, i, Wide(m.headlessFlag).c_str());
				continue;
			}
			auto picked = s_picked.find(Key(*a, m));
			if (picked == s_picked.end()) continue;
			a->modes.Choose(i, m.FindOption(picked->second)); // an option the file no longer has: Choose ignores it
			Log(*a, i, L"kept from before the restart");
		}
	if (!problems.empty()) Headless::Refuse(problems);
}

void TesterModes::Switch(ActorRuntime& actor, int mode, int option)
{
	if (mode < 0 || mode >= (int)actor.modes.Decls().size()) return;
	const ModeDecl& m = actor.modes.Decls()[mode];
	if (option < 0 || option >= (int)m.options.size()) return;
	actor.modes.Choose(mode, option);
	s_picked[Key(actor, m)] = m.options[option].id;
	Log(actor, mode, L"switched by the tester");
}

void TesterModes::DrawPanel(std::vector<std::unique_ptr<ActorRuntime>>& actors)
{
	bool any = false;
	for (const auto& a : actors) any |= !a->modes.Decls().empty();
	if (!any || !ImGui::CollapsingHeader("Test modes", ImGuiTreeNodeFlags_DefaultOpen)) return;
	for (auto& a : actors)
		for (int i = 0; i < (int)a->modes.Decls().size(); ++i)
		{
			const ModeDecl& m = a->modes.Decls()[i];
			ImGui::PushID(Key(*a, m).c_str());
			ImGui::TextUnformatted((a->name + ": " + m.name).c_str());
			for (int o = 0; o < (int)m.options.size(); ++o)
			{
				ImGui::SameLine();
				if (ImGui::RadioButton(m.options[o].name.c_str(), a->modes.Choice(i) == o) && a->modes.Choice(i) != o) Switch(*a, i, o);
			}
			ImGui::PopID();
		}
}

void TesterModes::DrawLabel(ImDrawList* dl, ImFont* font, float screenHeight, const std::vector<std::unique_ptr<ActorRuntime>>& actors)
{
	float y = screenHeight - kLabelBottomFromScreenBottom;
	for (const auto& a : actors)
		for (int i = 0; i < (int)a->modes.Decls().size(); ++i)
		{
			const std::string text = a->modes.Decls()[i].name + ": " + a->modes.Chosen(i).name + "   (F1 to switch)";
			y -= font->CalcTextSizeA(kLabelSize, FLT_MAX, 0.0f, text.c_str()).y;
			dl->AddText(font, kLabelSize, ImVec2(kLabelX + 1.0f, y + 1.0f), IM_COL32(0, 0, 0, 200), text.c_str()); // shadow: readable on the bright arena
			dl->AddText(font, kLabelSize, ImVec2(kLabelX, y), IM_COL32(225, 215, 240, 255), text.c_str());
		}
}
