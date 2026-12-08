#include "TesterModes.h"
#include "../../Engine/Core/Headless.h"
#include "../../Engine/Core/ImGuiLayer.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include <fstream>
#include <map>
#include <string>

namespace
{
	constexpr const char* kLabelPath = "Game/Assets/Tuning/test_modes.json";

	std::map<std::string, std::string> s_picked;

	struct LabelLook
	{
		bool ok = false;
		float gapAboveBar = 0.0f;
		float size = 0.0f;
		ImVec4 color{};
		ImVec4 shadowColor{};
		float shadowOffset = 0.0f;
		std::string hint;
	};
	LabelLook s_look;

	std::string Key(const Actor& a, const ModeDecl& m) { return a.GetId() + "/" + m.id; }
	std::wstring Wide(const std::string& s) { return Debug::ToWideString(s.c_str()); }
	std::string Narrow(const std::wstring& s)
	{
		const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
		std::string out(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), n, nullptr, nullptr);
		return out;
	}

	void Log(const Actor& a, int mode, const wchar_t* why)
	{
		const ModeDecl& m = a.GetModes().GetDecls()[mode];
		Debug::Log(L"Mode " + Wide(a.GetId()) + L"." + Wide(m.id) + L" = " + Wide(a.GetModes().Chosen(mode).id) + L" (" + why + L")\n");
	}

	void LoadLook()
	{
		s_look = LabelLook{};
		std::vector<std::string> problems;
		std::ifstream in(kLabelPath);
		nlohmann::json root = in ? nlohmann::json::parse(in, nullptr, false) : nlohmann::json();
		const nlohmann::json* label = root.is_object() && root.contains("label") && root["label"].is_object() ? &root["label"] : nullptr;
		if (label == nullptr) problems.push_back(in ? "no \"label\" object" : "cannot open the file");
		auto number = [&](const char* key, float& out, float lo, float hi)
		{
			if (label == nullptr) return;
			auto it = label->find(key);
			if (it == label->end() || !it->is_number() || it->get<float>() < lo || it->get<float>() > hi)
			{ problems.push_back(std::string("\"") + key + "\" must be a number in " + std::to_string((int)lo) + ".." + std::to_string((int)hi)); return; }
			out = it->get<float>();
		};
		auto colour = [&](const char* key, ImVec4& out)
		{
			if (label == nullptr) return;
			auto it = label->find(key);
			bool good = it != label->end() && it->is_array() && it->size() == 4;
			for (size_t i = 0; good && i < 4; ++i) good = (*it)[i].is_number() && (*it)[i].get<float>() >= 0.0f && (*it)[i].get<float>() <= 1.0f;
			if (!good) { problems.push_back(std::string("\"") + key + "\" must be [r, g, b, a], each 0..1"); return; }
			out = ImVec4((*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>(), (*it)[3].get<float>());
		};
		number("gapAboveBar", s_look.gapAboveBar, 0.0f, 200.0f);
		number("size", s_look.size, 8.0f, 64.0f);
		number("shadowOffset", s_look.shadowOffset, 0.0f, 8.0f);
		colour("color", s_look.color);
		colour("shadowColor", s_look.shadowColor);
		if (label != nullptr)
		{
			if (auto it = label->find("hint"); it != label->end() && it->is_string()) s_look.hint = it->get<std::string>();
			else problems.push_back("\"hint\" must be text (\"\" for none)");
		}
		if (problems.empty()) { s_look.ok = true; return; }
		std::wstring msg = L"TEST MODE LABEL REFUSED " + Wide(kLabelPath) + L" (" + std::to_wstring(problems.size()) + L" problems, no label; F1 still shows the mode):\n";
		for (const std::string& p : problems) msg += L"  - " + Wide(p) + L"\n";
		Debug::Log(msg);
	}
}

std::wstring TesterModes::Apply(std::vector<std::unique_ptr<Actor>>& actors)
{
	LoadLook();
	std::wstring problems;
	std::map<std::string, std::string> flagOwner;
	std::string picked;
	for (auto& a : actors)
		for (int i = 0; i < (int)a->GetModes().GetDecls().size(); ++i)
		{
			const ModeDecl& m = a->GetModes().GetDecls()[i];
			const std::string who = a->GetId() + "." + m.id;
			if (Headless::Active())
			{
				if (m.headlessFlag.empty()) { Log(*a, i, L"default"); continue; }
				if (auto [it, fresh] = flagOwner.emplace(m.headlessFlag, who); !fresh)
				{
					problems += L"  " + Wide(m.headlessFlag) + L" is the flag of both " + Wide(it->second) + L" and " + Wide(who) + L"\n";
					continue;
				}
				const std::wstring value = Headless::Flag(Wide(m.headlessFlag));
				if (value.empty()) { Log(*a, i, L"default"); continue; }
				const int option = m.FindOption(Narrow(value));
				if (option < 0)
				{
					std::wstring known;
					for (const ModeOption& o : m.options) known += (known.empty() ? L"" : L"|") + Wide(o.id);
					problems += L"  " + Wide(m.headlessFlag) + L" " + value + L": not an option of " + Wide(who) + L" (" + known + L")\n";
					continue;
				}
				a->ChooseMode(i, option);
				Log(*a, i, Wide(m.headlessFlag).c_str());
				if (option != m.defaultOption) picked += std::string(picked.empty() ? "" : ",") + "\"" + who + "\":\"" + m.options[option].id + "\"";
				continue;
			}
			auto kept = s_picked.find(Key(*a, m));
			if (kept == s_picked.end()) continue;
			const int option = m.FindOption(kept->second);
			if (option < 0) continue;
			a->ChooseMode(i, option);
			Log(*a, i, L"the tester's pick, kept through the restart");
		}
	if (problems.empty() && !picked.empty()) Headless::WriteLine("{\"modes\":{" + picked + "}}");
	return problems;
}

void TesterModes::Switch(Actor& actor, int mode, int option)
{
	if (mode < 0 || mode >= (int)actor.GetModes().GetDecls().size()) return;
	const ModeDecl& m = actor.GetModes().GetDecls()[mode];
	if (option < 0 || option >= (int)m.options.size()) return;
	actor.ChooseMode(mode, option);
	s_picked[Key(actor, m)] = m.options[option].id;
	Log(actor, mode, L"switched by the tester");
	if (Headless::Active())
		Headless::WriteLine("{\"modes\":{\"" + actor.GetId() + "." + m.id + "\":\"" + m.options[option].id + "\"},\"fromTick\":" + std::to_string(Headless::Tick()) + "}");
}

void TesterModes::DrawPanel(std::vector<std::unique_ptr<Actor>>& actors)
{
	bool any = false;
	for (const auto& a : actors) any |= !a->GetModes().GetDecls().empty();
	if (!any || !ImGui::CollapsingHeader("Test modes", ImGuiTreeNodeFlags_DefaultOpen)) return;
	for (auto& a : actors)
		for (int i = 0; i < (int)a->GetModes().GetDecls().size(); ++i)
		{
			const ModeDecl& m = a->GetModes().GetDecls()[i];
			ImGui::PushID(Key(*a, m).c_str());
			ImGui::TextUnformatted((a->GetName() + ": " + m.name).c_str());
			for (int o = 0; o < (int)m.options.size(); ++o)
			{
				ImGui::SameLine();
				if (ImGui::RadioButton(m.options[o].name.c_str(), a->GetModes().Choice(i) == o) && a->GetModes().Choice(i) != o) Switch(*a, i, o);
			}
			ImGui::PopID();
		}
}

void TesterModes::DrawLabel(ImDrawList* dl, ImFont* font, const ImVec2& barTopLeft, const std::vector<std::unique_ptr<Actor>>& actors)
{
	if (!s_look.ok || ImGuiLayer::Get().IsDebugVisible()) return;
	float y = barTopLeft.y - s_look.gapAboveBar;
	for (const auto& a : actors)
		for (int i = 0; i < (int)a->GetModes().GetDecls().size(); ++i)
		{
			std::string text = a->GetModes().GetDecls()[i].name + ": " + a->GetModes().Chosen(i).name;
			if (!s_look.hint.empty()) text += "   " + s_look.hint;
			y -= font->CalcTextSizeA(s_look.size, FLT_MAX, 0.0f, text.c_str()).y;
			const float o = s_look.shadowOffset;
			dl->AddText(font, s_look.size, ImVec2(barTopLeft.x + o, y + o), ImGui::ColorConvertFloat4ToU32(s_look.shadowColor), text.c_str());
			dl->AddText(font, s_look.size, ImVec2(barTopLeft.x, y), ImGui::ColorConvertFloat4ToU32(s_look.color), text.c_str());
		}
}
