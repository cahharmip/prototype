#include "BehaviorTab.h"
#include "ActorPicker.h"
#include "EditorStyle.h"
#include "JsonFields.h"
#include "../Game/Actor/Runtime/Task.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

using BehaviorFormat::Pick;
using BehaviorFormat::RowKind;
using BehaviorFormat::Text;

namespace
{
	constexpr float kInspectorWidth = 600.0f; // the right panel; the sheet takes the rest
	constexpr float kTopBarHeight = 64.0f;
	constexpr float kEffectsHeight = 54.0f;   // the read-only effects strip under the sheet
	constexpr float kPanelGap = 1.0f;
	constexpr float kLabelWidth = 130.0f;     // the inspector's left column
	constexpr float kIndent = 20.0f;          // per hierarchy level in the sheet
	constexpr float kChipGap = 6.0f;
	constexpr float kVerdictMaxHeight = 150.0f; // the problem list scrolls inside past this (the sheet stays in view)
	constexpr float kStateColumn = 180.0f, kLeaveColumn = 210.0f, kTaskColumn = 120.0f, kNumberColumn = 26.0f;

	// ---- small widgets that commit on Enter / focus loss (one undo step per edit, not per key) ------------------
	std::unordered_map<ImGuiID, std::string> g_textDrafts;
	std::unordered_map<ImGuiID, double> g_numberDrafts;

	bool EditText(const char* id, const std::string& value, std::string& out, float width)
	{
		const ImGuiID key = ImGui::GetID(id);
		auto it = g_textDrafts.find(key);
		if (it == g_textDrafts.end()) it = g_textDrafts.emplace(key, value).first;
		char buf[256];
		strncpy_s(buf, it->second.c_str(), _TRUNCATE);
		ImGui::SetNextItemWidth(width);
		if (ImGui::InputText(id, buf, sizeof(buf))) it->second = buf;
		const bool commit = ImGui::IsItemDeactivatedAfterEdit();
		if (commit) out = it->second;
		if (!ImGui::IsItemActive()) g_textDrafts.erase(key); // the next frame shows the document again
		return commit && out != value;
	}

	bool EditNumber(const char* id, double value, double& out, float width)
	{
		const ImGuiID key = ImGui::GetID(id);
		auto it = g_numberDrafts.find(key);
		if (it == g_numberDrafts.end()) it = g_numberDrafts.emplace(key, value).first;
		ImGui::SetNextItemWidth(width);
		ImGui::InputDouble(id, &it->second, 0.0, 0.0, "%g");
		const bool commit = ImGui::IsItemDeactivatedAfterEdit();
		if (commit) out = it->second;
		if (!ImGui::IsItemActive()) g_numberDrafts.erase(key);
		return commit && out != value;
	}

	// whole values stay whole in the file ("3", not "3.0"): the diff shows only what the designer changed
	OrderedJson NumberValue(double v)
	{
		if (std::fabs(v) < 1e9 && v == std::floor(v)) return OrderedJson((long long)v);
		return OrderedJson(v);
	}
	double Num(const OrderedJson& j, const char* key, double fallback)
	{
		if (!j.is_object()) return fallback;
		auto it = j.find(key);
		if (it == j.end()) return fallback;
		if (it->is_boolean()) return it->get<bool>() ? 1.0 : 0.0;
		return it->is_number() ? it->get<double>() : fallback;
	}

	// a combo over picks; returns true with `out` = the chosen id
	bool PickCombo(const char* id, const std::vector<Pick>& list, const std::string& current, std::string& out, float width, const char* empty = "(none)")
	{
		std::string shown = current.empty() ? std::string(empty) : current;
		for (const Pick& p : list) if (p.id == current) shown = p.name;
		bool changed = false;
		ImGui::SetNextItemWidth(width);
		if (ImGui::BeginCombo(id, shown.c_str()))
		{
			if (list.empty()) ImGui::TextDisabled("%s", "nothing to choose yet");
			for (size_t i = 0; i < list.size(); ++i)
			{
				ImGui::PushID((int)i);
				if (ImGui::Selectable(list[i].name.c_str(), list[i].id == current) && list[i].id != current) { out = list[i].id; changed = true; }
				if (list[i].name != list[i].id && ImGui::IsItemHovered()) ImGui::SetTooltip("ID: %s", list[i].id.c_str());
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		return changed;
	}

	bool TextCombo(const char* id, const std::vector<std::pair<std::string, std::string>>& options, const std::string& current, std::string& out, float width)
	{
		std::vector<Pick> picks;
		for (const auto& o : options) picks.push_back({ o.first, o.second });
		return PickCombo(id, picks, current, out, width);
	}

	void Label(const char* text)
	{
		ImGui::AlignTextToFramePadding();
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
		ImGui::TextUnformatted(text);
		ImGui::PopStyleColor();
		ImGui::SameLine(kLabelWidth);
	}

	bool RemoveButton(const char* id)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, EditorStyle::kAccentDim);
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
		const bool pressed = ImGui::Button(id, ImVec2(ImGui::GetFrameHeight(), 0));
		ImGui::PopStyleColor(3);
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("Remove");
		return pressed;
	}

	ImVec4 ChipColour(RowKind k)
	{
		switch (k)
		{
		case RowKind::Input: return EditorStyle::kChipInput;
		case RowKind::Stat: return EditorStyle::kChipAttribute;
		case RowKind::Effect: return EditorStyle::kChipEffect;
		case RowKind::Current: return EditorStyle::kChipCurrent;
		case RowKind::Event: return EditorStyle::kChipEvent;
		case RowKind::TaskDone: return EditorStyle::kChipTask;
		case RowKind::Mode: return EditorStyle::kChipMode;
		default: return EditorStyle::kBad;
		}
	}

	float ChipWidth(const std::string& text) { return ImGui::CalcTextSize(text.c_str()).x + 16.0f; }
	float ChipHeight() { return ImGui::GetTextLineHeight() + 4.0f; }
	float ChipInset() { return (ImGui::GetFrameHeight() - ChipHeight()) * 0.5f; } // a chip centred on a text line

	// how many lines a chip list takes in `width` (the sheet sizes each row before drawing it)
	int ChipLines(const std::vector<std::string>& texts, float width)
	{
		int lines = 1;
		float x = 0;
		for (const std::string& t : texts)
		{
			const float w = ChipWidth(t);
			if (x > 0 && x + w > width) { ++lines; x = 0; }
			x += w + kChipGap;
		}
		return lines;
	}

	void DrawChips(const std::vector<std::string>& texts, const std::vector<RowKind>& kinds, float width)
	{
		const ImVec2 start = ImGui::GetCursorScreenPos();
		float x = 0, y = 0;
		for (size_t i = 0; i < texts.size(); ++i)
		{
			const float w = ChipWidth(texts[i]);
			if (x > 0 && x + w > width) { x = 0; y += ChipHeight() + 4.0f; }
			ImGui::SetCursorScreenPos(ImVec2(start.x + x, start.y + y));
			EditorStyle::Chip(texts[i].c_str(), ChipColour(kinds[i]));
			x += w + kChipGap;
		}
	}

	const std::vector<std::pair<std::string, std::string>>& Ops()
	{
		static const std::vector<std::pair<std::string, std::string>> ops = {
			{ "==", "=" }, { "!=", "is not" }, { "<", "<" }, { "<=", "<=" }, { ">", ">" }, { ">=", ">=" } };
		return ops;
	}

	// the row kinds a designer picks from (Q-41 words); "Button" only when the behavior reads input (D-53)
	std::vector<Pick> RowKinds(bool readInput, bool hasModes)
	{
		std::vector<Pick> k;
		if (readInput) k.push_back({ "input", "Button" });
		k.push_back({ "stat", "Stat" });
		k.push_back({ "effect", "Effect" });
		k.push_back({ "current", "State value" });
		k.push_back({ "event", "Event" });
		k.push_back({ "taskDone", std::string(kTaskLabel) + " finished" });
		if (hasModes) k.push_back({ "mode", "Test mode" }); // only an actor that declares a mode can ask for one
		return k;
	}

	std::string KindId(RowKind k)
	{
		switch (k)
		{
		case RowKind::Input: return "input";
		case RowKind::Stat: return "stat";
		case RowKind::Effect: return "effect";
		case RowKind::Current: return "current";
		case RowKind::Event: return "event";
		case RowKind::TaskDone: return "taskDone";
		case RowKind::Mode: return "mode";
		default: return "";
		}
	}

	// a fresh row of a kind, pointing at the first thing the actor offers for it
	OrderedJson NewRow(const std::string& kind, const BehaviorFormat::Vocabulary& v)
	{
		auto first = [](const std::vector<Pick>& l) { return l.empty() ? std::string() : l.front().id; };
		if (kind == "input") return OrderedJson{ { "input", first(v.inputs) }, { "is", "pressed" } };
		if (kind == "stat") return OrderedJson{ { "stat", first(v.stats) }, { "op", "<=" }, { "value", 0 } };
		if (kind == "effect") return OrderedJson{ { "effect", first(v.effects) } };
		if (kind == "current") return OrderedJson{ { "current", first(v.params) }, { "value", true } };
		if (kind == "event") return OrderedJson{ { "event", first(v.events) } };
		if (kind == "mode")
		{
			const std::string mode = first(v.modes);
			return OrderedJson{ { "mode", mode }, { "is", first(v.OptionsOf(mode)) } };
		}
		return OrderedJson{ { "taskDone", true } };
	}

	const std::vector<std::pair<std::string, std::string>>& ActionKinds()
	{
		static const std::vector<std::pair<std::string, std::string>> kinds = {
			{ "AddEffect", "Add effect" }, { "RemoveEffect", "Remove effect" }, { "Post", "Send event" },
			{ "Consume", "Use up event" }, { "SetParam", "Set state value" }, { "ClearInputBuffer", "Forget buffered buttons" } };
		return kinds;
	}

	OrderedJson NewAction(const std::string& what, const BehaviorFormat::Vocabulary& v)
	{
		auto first = [](const std::vector<Pick>& l) { return l.empty() ? std::string() : l.front().id; };
		if (what == "AddEffect" || what == "RemoveEffect") return OrderedJson{ { "do", what }, { "effect", first(v.effects) } };
		if (what == "Post") return OrderedJson{ { "do", what }, { "event", v.ownEvents > 0 ? v.events.front().id : std::string() }, { "to", "self" } };
		if (what == "Consume") return OrderedJson{ { "do", what }, { "event", first(v.events) } };
		if (what == "SetParam") return OrderedJson{ { "do", what }, { "param", first(v.params) }, { "value", true } };
		return OrderedJson{ { "do", "ClearInputBuffer" } };
	}

	// the params a state sees: its parents' first, then its own (a child's default overrides the parent's)
	struct ShownParam
	{
		std::string id, name, type, from;
		OrderedJson value;
		int ownIndex = -1; // index in the state's own "params", -1 = inherited
	};
	std::vector<ShownParam> ParamsOf(const OrderedJson& states, int state)
	{
		std::vector<int> chain;
		for (int s = state; s >= 0 && chain.size() <= states.size(); s = BehaviorFormat::ParentOf(states, s)) chain.insert(chain.begin(), s);
		std::vector<ShownParam> out;
		for (int s : chain)
		{
			auto ps = states[s].find("params");
			if (ps == states[s].end() || !ps->is_array()) continue;
			for (size_t i = 0; i < ps->size(); ++i)
			{
				const OrderedJson& p = (*ps)[i];
				ShownParam sp{ Text(p, "id"), Text(p, "name"), Text(p, "type"), Text(states[s], "name"), p.value("default", OrderedJson()), s == state ? (int)i : -1 };
				auto same = std::find_if(out.begin(), out.end(), [&](const ShownParam& o) { return o.id == sp.id; });
				if (same != out.end()) *same = sp; else out.push_back(sp);
			}
		}
		return out;
	}

	bool IsBoolParam(const OrderedJson* states, const std::string& id)
	{
		if (!states) return false;
		for (const auto& s : *states)
			if (auto ps = s.find("params"); ps != s.end() && ps->is_array())
				for (const auto& p : *ps) if (Text(p, "id") == id) return Text(p, "type") == "bool";
		return false;
	}
}

// ---- selection ---------------------------------------------------------------------------------------------------
void BehaviorTab::SelectActor(const std::string& actorId)
{
	m_ws->Select(actorId);
	FollowSelection();
}

void BehaviorTab::FollowSelection()
{
	const std::string id = m_ws->SelectedId();
	if (id == m_viewOf) return;
	m_viewOf = id;
	m_layer = 0;
	m_state = -1;
}

void BehaviorTab::SelectRow(int layer, int state)
{
	m_layer = layer;
	m_state = state;
	m_scrollToSelection = true;
}

int BehaviorTab::Current() const { return m_ws->Selected(); }

void BehaviorTab::Clamp(const OrderedJson& doc)
{
	const OrderedJson* layers = BehaviorFormat::Layers(doc);
	const int n = layers ? (int)layers->size() : 0;
	if (m_layer >= n) { m_layer = n - 1; m_state = -1; }
	if (m_layer < 0) { m_layer = n > 0 ? 0 : -1; m_state = -1; }
	const OrderedJson* states = BehaviorFormat::States(doc, m_layer);
	if (!states || m_state >= (int)states->size()) m_state = states && !states->empty() ? (int)states->size() - 1 : -1;
}

OrderedJson* BehaviorTab::Owner(OrderedJson& doc, const Place& place)
{
	if (!doc.contains("behavior")) return nullptr;
	OrderedJson& layers = doc["behavior"]["layers"];
	if (!layers.is_array() || place.layer < 0 || place.layer >= (int)layers.size()) return nullptr;
	OrderedJson& states = layers[place.layer]["states"];
	if (!states.is_array() || place.state < 0 || place.state >= (int)states.size()) return nullptr;
	OrderedJson& state = states[place.state];
	if (place.reaction < 0) return &state;
	if (!state.contains("reactions") || place.reaction >= (int)state["reactions"].size()) return nullptr;
	return &state["reactions"][place.reaction];
}

void BehaviorTab::EditState(int actor, int layer, int state, const std::function<void(OrderedJson&)>& change)
{
	m_ws->Edit(actor, [&](OrderedJson& doc)
		{
			if (OrderedJson* s = Owner(doc, Place{ layer, state, -1 })) change(*s);
		});
}

// ---- the tab -----------------------------------------------------------------------------------------------------
void BehaviorTab::Draw(ImVec2 origin, ImVec2 size)
{
	FollowSelection(); // picked in another tab, or the selected actor went away (Reload / Undo of an add)
	const int a = Current();
	EditorStyle::Hairlines(origin, ImVec2(origin.x + size.x, origin.y + size.y));
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

	ImGui::SetNextWindowPos(origin);
	ImGui::SetNextWindowSize(ImVec2(size.x, kTopBarHeight));
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kPanel);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
	ImGui::Begin("##behavior_top", nullptr, flags);
	DrawTopBar(a, size.x);
	ImGui::End();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();

	const float bodyY = origin.y + kTopBarHeight + kPanelGap;
	const float bodyH = size.y - kTopBarHeight - kPanelGap;
	const float sheetW = size.x - kInspectorWidth - kPanelGap;

	ImGui::SetNextWindowPos(ImVec2(origin.x, bodyY));
	ImGui::SetNextWindowSize(ImVec2(sheetW, bodyH));
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
	ImGui::Begin("##behavior_sheet", nullptr, flags);
	if (a < 0 && m_ws->Count() > 0) EditorStyle::Hint("Please select an actor (the box above, or the Actor Editor's list).");
	else if (a < 0) EditorStyle::Hint("No actors yet. Add one in the Actor Editor first: the actor supplies the words a behavior uses.");
	else if (m_ws->At(a).refused)
	{
		const ActorDocument& d = m_ws->At(a);
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kRefusedCard);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
		ImGui::BeginChild("##refused", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TextColored(EditorStyle::kBad, "This actor file is refused (%d problem%s)", (int)d.problems.size(), d.problems.size() == 1 ? "" : "s");
		ImGui::PopFont();
		EditorStyle::Hint("The game would refuse it too, so its behavior can't be edited. Fix the file, then press Reload.");
		ImGui::Separator();
		for (const std::string& p : d.problems)
		{
			ImGui::BulletText("%s", BehaviorFormat::Readable(p, d.doc).c_str());
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("In the file: %s", p.c_str());
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}
	else DrawSheet(a, ImGui::GetContentRegionAvail());
	ImGui::End();
	ImGui::PopStyleColor();

	ImGui::SetNextWindowPos(ImVec2(origin.x + sheetW + kPanelGap, bodyY));
	ImGui::SetNextWindowSize(ImVec2(kInspectorWidth, bodyH));
	ImGui::Begin("##behavior_inspector", nullptr, flags);
	if (a >= 0 && !m_ws->At(a).refused) DrawInspector(a, ImGui::GetContentRegionAvail());
	ImGui::End();
}

void BehaviorTab::DrawTopBar(int a, float width)
{
	// D-52: the actor first: it supplies the attributes, effects, buttons and events the rows can use
	ImGui::AlignTextToFramePadding();
	ImGui::PushFont(EditorStyle::GetFonts().heading);
	ImGui::TextUnformatted("Actor");
	ImGui::PopFont();
	ImGui::SameLine();
	if (std::string chosen; ActorPicker("##actor", *m_ws, 200, chosen)) SelectActor(chosen);

	ImGui::SameLine(0, 24);
	ImGui::PushFont(EditorStyle::GetFonts().heading);
	ImGui::TextUnformatted("Behavior");
	ImGui::PopFont();
	ImGui::SameLine();
	// one behavior per actor file today (its "behavior" section)
	const bool usable = a >= 0 && !m_ws->At(a).refused;
	const std::string behaviorName = usable ? m_ws->At(a).Name() + " behavior" : std::string("(none)");
	ImGui::SetNextItemWidth(220);
	if (ImGui::BeginCombo("##behavior", behaviorName.c_str()))
	{
		ImGui::Selectable(behaviorName.c_str(), true);
		ImGui::TextDisabled("One behavior per actor for now");
		ImGui::EndCombo();
	}

	ImGui::SameLine(0, 24);
	if (usable)
	{
		const OrderedJson& doc = m_ws->At(a).doc;
		bool readInput = doc.contains("behavior") && doc["behavior"].is_object() && doc["behavior"].value("isReadInput", false);
		if (ImGui::Checkbox("Reads input", &readInput))
			m_ws->Edit(a, [&](OrderedJson& d)
				{
					if (!d.contains("behavior") || !d["behavior"].is_object()) BehaviorFormat::AddLayer(d, "Main");
					ActorFormat::Set(d["behavior"], "isReadInput", readInput, { "isReadInput", "layers" });
				});
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("isReadInput: offers the Button conditions (the actor's input actions).\nThe enemy keeps it too, to read the player's input later.");
	}

	// the verdict, right-aligned: what the game's loader says about this file right now
	if (usable)
	{
		const ActorDocument& d = m_ws->At(a);
		const size_t warnings = BehaviorFormat::Warnings(d.doc).size();
		std::string text = d.problems.empty() ? "The game loads it" : std::to_string(d.problems.size()) + (d.problems.size() == 1 ? " problem" : " problems");
		if (warnings) text += "  ·  " + std::to_string(warnings) + (warnings == 1 ? " warning" : " warnings");
		const float w = ChipWidth(text);
		ImGui::SameLine(width - w - 32);
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4);
		EditorStyle::Chip(text.c_str(), !d.problems.empty() ? EditorStyle::kBad : warnings ? EditorStyle::kWarn : EditorStyle::kGood);
	}
}

void BehaviorTab::DrawVerdict(const ActorDocument& d, const std::vector<std::string>& warnings)
{
	// Q-13: one message listing every problem, from the game's own loader
	if (!d.problems.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kProblemCard);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 10));
		ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, kVerdictMaxHeight));
		ImGui::BeginChild("##problems", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::TextColored(EditorStyle::kBad, "The game would refuse this actor: %d problem%s. Save is refused until all are fixed.", (int)d.problems.size(), d.problems.size() == 1 ? "" : "s");
		for (const std::string& p : d.problems)
		{
			ImGui::BulletText("%s", BehaviorFormat::Readable(p, d.doc).c_str());
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("In the file: %s", p.c_str());
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}
	if (!warnings.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kWarningCard);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 8));
		ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, kVerdictMaxHeight * 0.75f));
		ImGui::BeginChild("##warnings", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::TextColored(EditorStyle::kWarn, "The game loads it, but:");
		for (const std::string& w : warnings) ImGui::BulletText("%s", w.c_str());
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}
}

void BehaviorTab::DrawSheet(int a, ImVec2 size)
{
	const ActorDocument& d = m_ws->At(a);
	Clamp(d.doc);
	m_words = BehaviorFormat::Collect(d.doc, m_layer, m_ws->Context());
	const std::vector<std::string> warnings = BehaviorFormat::Warnings(d.doc);

	DrawVerdict(d, warnings); // above the scroll: a problem never scrolls out of view
	ImGui::BeginChild("##sheet_scroll", ImVec2(0, ImGui::GetContentRegionAvail().y - kEffectsHeight), ImGuiChildFlags_None);
	const OrderedJson* layers = BehaviorFormat::Layers(d.doc);
	if (!layers || layers->empty()) EditorStyle::Hint("This behavior has no layers yet. Press \"+ Layer\" to start.");
	const int nLayers = layers ? (int)layers->size() : 0;
	for (int l = 0; l < nLayers; ++l)
	{
		ImGui::PushID(l);
		DrawLayerHeader(a, l);
		const OrderedJson* states = BehaviorFormat::States(m_ws->At(a).doc, l);
		if (ImGui::BeginTable("##states", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_PadOuterX))
		{
			ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, kNumberColumn);
			ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, kStateColumn);
			ImGui::TableSetupColumn("Enters when (all true)", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("Can be left", ImGuiTableColumnFlags_WidthFixed, kLeaveColumn);
			ImGui::TableSetupColumn(kTaskLabel, ImGuiTableColumnFlags_WidthFixed, kTaskColumn);
			ImGui::PushFont(EditorStyle::GetFonts().heading);
			ImGui::TableHeadersRow();
			ImGui::PopFont();
			// the stretch column's width: the table minus the fixed columns and the cell padding
			const float condWidth = std::max(120.0f, ImGui::GetContentRegionAvail().x - (kNumberColumn + kStateColumn + kLeaveColumn + kTaskColumn) - 10 * ImGui::GetStyle().CellPadding.x - 8);
			const int n = states ? (int)states->size() : 0;
			for (int s = 0; s < n; ++s) DrawStateRow(a, l, s, condWidth);
			ImGui::EndTable();
		}
		if (!states || states->empty()) EditorStyle::Hint("No states in this layer yet.");
		ImGui::Dummy(ImVec2(0, 10));
		ImGui::PopID();
	}
	if (EditorStyle::QuietButton("+ Layer"))
	{
		int added = -1;
		m_ws->Edit(a, [&](OrderedJson& doc) { added = BehaviorFormat::AddLayer(doc, nLayers == 0 ? "Action" : "New layer"); });
		if (added >= 0) SelectRow(added, -1);
	}
	ImGui::EndChild();
	DrawEffectsStrip(m_ws->At(a).doc);
}

void BehaviorTab::DrawLayerHeader(int a, int l)
{
	const OrderedJson& layer = (*BehaviorFormat::Layers(m_ws->At(a).doc))[l];
	const OrderedJson* states = BehaviorFormat::States(m_ws->At(a).doc, l);
	auto nameOf = [&](const std::string& id)
	{
		const int i = states ? BehaviorFormat::IndexOf(*states, id) : -1;
		return i >= 0 ? Text((*states)[i], "name") : (id.empty() ? std::string("(not set)") : id);
	};
	const bool selected = m_layer == l && m_state < 0;
	ImGui::PushStyleColor(ImGuiCol_Header, EditorStyle::kAccentDim);
	const ImVec2 at = ImGui::GetCursorPos();
	if (ImGui::Selectable("##layer", selected, ImGuiSelectableFlags_AllowOverlap, ImVec2(0, 34))) SelectRow(l, -1);
	ImGui::PopStyleColor();
	ImGui::SetCursorPos(ImVec2(at.x + 6, at.y + 6));
	EditorStyle::Chip("LAYER", EditorStyle::kAccent, true);
	ImGui::SameLine(0, 10);
	ImGui::SetCursorPosY(at.y + 5);
	ImGui::PushFont(EditorStyle::GetFonts().title);
	ImGui::TextUnformatted(Text(layer, "name").c_str());
	ImGui::PopFont();
	ImGui::SameLine(0, 16);
	ImGui::SetCursorPosY(at.y + 9);
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("starts in %s   ·   returns to %s%s", nameOf(Text(layer, "initial")).c_str(), nameOf(Text(layer, "fallback")).c_str(),
		l > 0 ? "   ·   not run yet (first layer only)" : "");
	ImGui::PopStyleColor();
	ImGui::SameLine();
	ImGui::SetCursorPos(ImVec2(ImGui::GetContentRegionMax().x - 190, at.y + 3));
	if (EditorStyle::QuietButton("+ State")) { SelectRow(l, m_layer == l ? m_state : -1); AddState(a, false); }
	ImGui::SameLine(0, 2);
	if (EditorStyle::QuietButton("+ Group")) { SelectRow(l, m_layer == l ? m_state : -1); AddState(a, true); }
	ImGui::SetCursorPos(ImVec2(at.x, at.y + 38));
}

void BehaviorTab::DrawStateRow(int a, int l, int s, float condWidth)
{
	const ActorDocument& d = m_ws->At(a);
	const OrderedJson& states = *BehaviorFormat::States(d.doc, l);
	const OrderedJson& st = states[s];
	const bool group = st.value("group", false);
	const int depth = BehaviorFormat::Depth(states, s);
	bool broken = false;
	for (const std::string& p : d.problems)
	{
		int pl, ps;
		if (BehaviorFormat::ProblemPlace(p, pl, ps) && pl == l && ps == s) broken = true;
	}

	std::vector<std::string> chips;
	std::vector<RowKind> kinds;
	if (auto req = st.find("require"); req != st.end() && req->is_array())
		for (const auto& row : *req)
		{
			chips.push_back(BehaviorFormat::RowText(row, m_words));
			kinds.push_back(BehaviorFormat::Known(row, m_words) ? BehaviorFormat::KindOf(row) : RowKind::Unknown); // red: the actor has no such thing
		}
	const float rowH = std::max(ImGui::GetFrameHeight(), ChipLines(chips, condWidth) * (ChipHeight() + 4.0f));

	ImGui::TableNextRow(ImGuiTableRowFlags_None, rowH);
	if (group) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, ImGui::GetColorU32(EditorStyle::kSheetGroup));
	ImGui::TableSetColumnIndex(0);
	ImGui::PushID(s);
	const bool selected = m_layer == l && m_state == s;
	const ImVec2 cell = ImGui::GetCursorPos();
	if (ImGui::Selectable("##row", selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap, ImVec2(0, rowH))) SelectRow(l, s);
	if (selected && m_scrollToSelection) { if (!ImGui::IsItemVisible()) ImGui::SetScrollHereY(0.4f); m_scrollToSelection = false; }
	ImGui::SetCursorPos(ImVec2(cell.x, cell.y + (ImGui::GetFrameHeight() - ImGui::GetTextLineHeight()) * 0.5f));
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("%d", s + 1);
	ImGui::PopStyleColor();

	ImGui::TableSetColumnIndex(1);
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + depth * kIndent);
	ImGui::AlignTextToFramePadding();
	if (broken) ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kBad);
	if (group)
	{
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TextUnformatted(Text(st, "name").c_str());
		ImGui::PopFont();
		ImGui::SameLine();
		ImGui::TextDisabled("group");
	}
	else ImGui::TextUnformatted(Text(st, "name").c_str());
	if (broken) ImGui::PopStyleColor();
	if (broken && ImGui::IsItemHovered()) ImGui::SetTooltip("The game refuses something on this row (see the list above)");

	ImGui::TableSetColumnIndex(2);
	if (chips.empty())
	{
		// a leaf with no conditions anywhere above it is only reached as the start / return state
		bool any = false;
		for (int p = BehaviorFormat::ParentOf(states, s); p >= 0 && !any; p = BehaviorFormat::ParentOf(states, p))
			any = states[p].contains("require") && !states[p]["require"].empty();
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled("%s", group ? "(its states decide)" : any ? "(the group's conditions)" : "(only as start / return state)");
	}
	else
	{
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ChipInset());
		DrawChips(chips, kinds, condWidth);
	}

	ImGui::TableSetColumnIndex(3);
	if (!group)
	{
		std::string leave = "always";
		if (auto lw = st.find("leaveWhen"); lw != st.end())
		{
			if (lw->is_string()) leave = lw->get<std::string>();
			else if (lw->is_array()) leave = "while " + std::to_string(lw->size()) + " condition" + (lw->size() == 1 ? "" : "s");
		}
		else if (st.contains("parent")) leave = "as its group";
		const float lineY = ImGui::GetCursorPosY();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(leave.c_str());
		for (const char* flag : { "forced", "final" })
			if (st.value(flag, false))
			{
				ImGui::SameLine();
				ImGui::SetCursorPosY(lineY + ChipInset());
				EditorStyle::Chip(flag, std::string(flag) == "forced" ? EditorStyle::kBad : EditorStyle::kTextMuted);
			}
	}

	ImGui::TableSetColumnIndex(4);
	if (!group)
	{
		const std::string task = Text(st, kTaskFileKey);
		if (task == kTodoTaskId)
		{
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ChipInset());
			EditorStyle::Chip(kTodoTaskId, EditorStyle::kWarn, true);
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("Needs a programmer: the game logs \"would enter\" and skips it");
		}
		else { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(task.empty() ? "-" : task.c_str()); }
	}
	ImGui::PopID();
}

void BehaviorTab::DrawEffectsStrip(const OrderedJson& doc)
{
	// D-06: there is no Status layer; the actor's effects are listed here, edited in the Actor tab
	ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kPanel);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 10));
	ImGui::BeginChild("##effects_strip", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::AlignTextToFramePadding();
	ImGui::PushFont(EditorStyle::GetFonts().heading);
	ImGui::TextUnformatted("Effects");
	ImGui::PopFont();
	ImGui::SameLine(0, 14);
	bool any = false;
	if (auto e = doc.find("effects"); e != doc.end() && e->is_array())
		for (const auto& eff : *e)
		{
			any = true;
			char buf[160];
			snprintf(buf, sizeof(buf), "%s  ·  %d stacks  ·  %d f", Text(eff, "name").c_str(), (int)Num(eff, "maxStacks", 1), (int)Num(eff, "durationFrames", 0));
			EditorStyle::Chip(buf, EditorStyle::kChipEffect);
			ImGui::SameLine(0, kChipGap);
		}
	if (!any) { ImGui::TextDisabled("none"); ImGui::SameLine(0, 14); }
	ImGui::TextDisabled("(read-only here: edited in the Actor Editor)");
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void BehaviorTab::AddState(int a, bool group)
{
	const OrderedJson* states = BehaviorFormat::States(m_ws->At(a).doc, m_layer);
	if (!states) return;
	// under the selected group, or next to the selected state (same parent)
	int parent = -1, after = -1;
	if (m_state >= 0 && m_state < (int)states->size())
	{
		if ((*states)[m_state].value("group", false)) parent = m_state;
		else { parent = BehaviorFormat::ParentOf(*states, m_state); after = m_state; }
	}
	int added = -1;
	m_ws->Edit(a, [&](OrderedJson& doc) { added = BehaviorFormat::AddState(doc, m_layer, group ? "New group" : "New state", group, parent, after); });
	if (added >= 0) SelectRow(m_layer, added);
}

// ---- inspector ---------------------------------------------------------------------------------------------------
void BehaviorTab::DrawInspector(int a, ImVec2)
{
	const OrderedJson& doc = m_ws->At(a).doc;
	Clamp(doc);
	if (m_layer < 0) { EditorStyle::Hint("Add a layer, then select a row of the sheet to edit it here."); return; }
	ImGui::BeginChild("##inspector_scroll", ImVec2(0, 0), ImGuiChildFlags_None);
	if (m_state < 0) DrawLayerInspector(a, m_layer);
	else DrawStateInspector(a, m_layer, m_state);
	ImGui::EndChild();
}

void BehaviorTab::DrawLayerInspector(int a, int l)
{
	const OrderedJson& layer = (*BehaviorFormat::Layers(m_ws->At(a).doc))[l];
	const OrderedJson* states = BehaviorFormat::States(m_ws->At(a).doc, l);
	ImGui::PushFont(EditorStyle::GetFonts().title);
	ImGui::Text("Layer  %s", Text(layer, "name").c_str());
	ImGui::PopFont();
	ImGui::TextDisabled("ID  %s", Text(layer, "id").c_str());
	EditorStyle::BeginCard("##layer_card");
	EditorStyle::SectionTitle("Layer");
	auto setKey = [&](const char* key, const OrderedJson& value)
	{
		m_ws->Edit(a, [&](OrderedJson& doc)
			{
				OrderedJson& lj = doc["behavior"]["layers"][l];
				if (value.is_null()) lj.erase(key); else ActorFormat::Set(lj, key, value, BehaviorFormat::LayerOrder());
			});
	};
	Label("Name");
	std::string text;
	if (EditText("##layer_name", Text(layer, "name"), text, 260) && !text.empty()) setKey("name", text);
	std::vector<Pick> leaves;
	if (states) for (const auto& s : *states) if (!s.value("group", false)) leaves.push_back({ Text(s, "id"), Text(s, "name") });
	Label("Starts in");
	if (PickCombo("##initial", leaves, Text(layer, "initial"), text, 260, "(not set)")) setKey("initial", text);
	Label("Returns to");
	std::vector<Pick> withNone = leaves;
	withNone.insert(withNone.begin(), { "", "(none)" });
	if (PickCombo("##fallback", withNone, Text(layer, "fallback"), text, 260, "(none)")) setKey("fallback", text.empty() ? OrderedJson() : OrderedJson(text));
	EditorStyle::Hint("Where a state goes when its \"Ends when\" conditions are true.");
	EditorStyle::EndCard();
	EditorStyle::Hint("Order in the sheet = priority: the first state whose conditions are all true wins. Select a state to edit it.");
	if (l > 0) EditorStyle::Hint("The game runs the first layer only for now (D-10). This one is checked, not run.");
}

void BehaviorTab::DrawStateInspector(int a, int l, int s)
{
	const OrderedJson& doc = m_ws->At(a).doc;
	const OrderedJson& states = *BehaviorFormat::States(doc, l);
	const OrderedJson& st = states[s];
	const bool group = st.value("group", false);

	ImGui::PushFont(EditorStyle::GetFonts().title);
	ImGui::TextUnformatted(Text(st, "name").c_str());
	ImGui::PopFont();
	ImGui::SameLine();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4);
	ImGui::TextDisabled("%s  ·  ID %s  ·  priority %d", group ? "group" : "state", Text(st, "id").c_str(), s + 1);

	// order + remove
	if (ImGui::Button("Move up")) { int to = -1; m_ws->Edit(a, [&](OrderedJson& d) { to = BehaviorFormat::MoveState(d, l, s, -1); }); if (to >= 0) SelectRow(l, to); }
	ImGui::SameLine();
	if (ImGui::Button("Move down")) { int to = -1; m_ws->Edit(a, [&](OrderedJson& d) { to = BehaviorFormat::MoveState(d, l, s, +1); }); if (to >= 0) SelectRow(l, to); }
	ImGui::SameLine();
	ImGui::BeginDisabled(!BehaviorFormat::CanRemove(states, s));
	if (ImGui::Button("Remove")) { int to = -1; m_ws->Edit(a, [&](OrderedJson& d) { to = BehaviorFormat::RemoveState(d, l, s); }); SelectRow(l, to); ImGui::EndDisabled(); return; }
	ImGui::EndDisabled();
	if (!BehaviorFormat::CanRemove(states, s) && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Move or remove the states inside this group first");
	ImGui::Dummy(ImVec2(0, 4));

	// --- the state itself
	EditorStyle::BeginCard("##state_card");
	EditorStyle::SectionTitle(group ? "Group" : "State");
	std::string text;
	Label("Name");
	if (EditText("##state_name", Text(st, "name"), text, 260) && !text.empty()) EditState(a, l, s, [&](OrderedJson& j) { j["name"] = text; });
	Label("Parent");
	std::vector<Pick> parents{ { "", "(top level)" } };
	for (int i = 0; i < (int)states.size(); ++i)
		if (i != s && states[i].value("group", false) && !BehaviorFormat::IsUnder(states, i, s)) parents.push_back({ Text(states[i], "id"), Text(states[i], "name") });
	if (PickCombo("##parent", parents, Text(st, "parent"), text, 260, "(top level)"))
	{
		const int p = text.empty() ? -1 : BehaviorFormat::IndexOf(states, text);
		int to = -1;
		m_ws->Edit(a, [&](OrderedJson& d) { to = BehaviorFormat::SetParent(d, l, s, p); });
		if (to >= 0) SelectRow(l, to);
	}
	if (!group)
	{
		// D-20: the word comes from kTaskLabel only
		Label(kTaskLabel);
		std::vector<Pick> tasks;
		for (const std::string& t : m_words.tasks) tasks.push_back({ t, t });
		tasks.push_back({ kTodoTaskId, std::string(kTodoTaskId) + " (needs programmer)" });
		if (PickCombo("##task", tasks, Text(st, kTaskFileKey), text, 260))
			EditState(a, l, s, [&](OrderedJson& j)
				{
					BehaviorFormat::SetStateKey(j, kTaskFileKey, text);
					if (text != kTodoTaskId) BehaviorFormat::SetStateKey(j, "todoNote", OrderedJson());
				});
		if (Text(st, kTaskFileKey) == kTodoTaskId)
		{
			Label("Note");
			if (EditText("##todo_note", Text(st, "todoNote"), text, 340))
				EditState(a, l, s, [&](OrderedJson& j) { BehaviorFormat::SetStateKey(j, "todoNote", text.empty() ? OrderedJson() : OrderedJson(text)); });
			ImGui::Dummy(ImVec2(kLabelWidth - ImGui::GetStyle().ItemSpacing.x, 0));
			ImGui::SameLine();
			EditorStyle::Hint((std::string("For the programmer: what this action should do. Until its ") + kTaskLabel + " exists, the game logs \"would enter\" and skips it.").c_str());
		}
		// Timeline: the Task plays it (its tuning names it); shown so the designer sees what runs
		Label("Timeline");
		std::string timeline;
		if (auto t = st.find("tuning"); t != st.end() && t->is_object())
			for (const char* key : { "timeline", "clip", "stanceClip" }) if (timeline.empty()) timeline = Text(*t, key);
		ImGui::TextDisabled("%s", timeline.empty() ? (std::string("(chosen by the ") + kTaskLabel + ")").c_str() : (timeline + "  (from the " + kTaskLabel + "'s settings)").c_str());
	}
	else EditorStyle::Hint((std::string("A group runs no ") + kTaskLabel + ": its conditions, values and reactions apply to every state inside it.").c_str());
	EditorStyle::EndCard();
	// --- its Task's settings (the state's "tuning"): the numbers the Task reads when the fight loads
	if (auto tuning = st.find("tuning"); !group && tuning != st.end() && tuning->is_object() && !tuning->empty())
	{
		EditorStyle::BeginCard("##tuning_card");
		EditorStyle::SectionTitle((std::string(kTaskLabel) + " settings").c_str());
		EditorStyle::Hint("Its numbers and names; the game checks them when it loads (save, then reload the game to see them).");
		JsonFields::Draw("##tuning", *tuning, [&](const JsonFields::Path& path, const OrderedJson& value)
			{
				EditState(a, l, s, [&](OrderedJson& j) { JsonFields::SetAt(j["tuning"], path, value); });
			});
		EditorStyle::EndCard();
	}

	// --- enters when
	EditorStyle::BeginCard("##require_card");
	EditorStyle::SectionTitle("Enters when");
	EditorStyle::Hint("All rows must be true (and the group's). An OR is two states.");
	DrawRows(a, Place{ l, s, -1 }, "require", "+ Add condition");
	EditorStyle::EndCard();

	EditorStyle::BeginCard("##params_card");
	EditorStyle::SectionTitle("State values");
	DrawParams(a, l, s);
	EditorStyle::EndCard();

	if (!group)
	{
		EditorStyle::BeginCard("##enter_card");
		EditorStyle::SectionTitle("On enter");
		DrawActions(a, Place{ l, s, -1 }, "onEnter", "+ Add action");
		EditorStyle::EndCard();
	}

	EditorStyle::BeginCard("##reactions_card");
	EditorStyle::SectionTitle("Reactions");
	EditorStyle::Hint("While in this state: when the rows are true, do the actions (the state stays).");
	DrawReactions(a, l, s);
	EditorStyle::EndCard();

	if (!group)
	{
		const OrderedJson& layer = (*BehaviorFormat::Layers(doc))[l];
		const int fb = BehaviorFormat::IndexOf(states, Text(layer, "fallback"));
		EditorStyle::BeginCard("##exit_card");
		EditorStyle::SectionTitle("Ends when");
		EditorStyle::Hint(("All rows true: back to " + (fb >= 0 ? Text(states[fb], "name") : std::string("the layer's return state (not set)")) + ". No rows: it never ends this way.").c_str());
		DrawRows(a, Place{ l, s, -1 }, "exit", "+ Add row");
		EditorStyle::EndCard();
	}
	if (!group)
	{
		// --- can be left / options
		EditorStyle::BeginCard("##leave_card");
		EditorStyle::SectionTitle("Interrupting");
		Label("Can be left");
		std::string mode = "inherit";
		if (auto lw = st.find("leaveWhen"); lw != st.end()) mode = lw->is_array() ? "rows" : lw->is_string() ? lw->get<std::string>() : "inherit";
		const std::vector<std::pair<std::string, std::string>> modes = {
			{ "inherit", st.contains("parent") ? "As its group" : "Always (default)" }, { "always", "Always" },
			{ "never", "Never (only a forced state)" }, { "rows", "While these rows hold" } };
		if (TextCombo("##leave", modes, mode, text, 260))
			EditState(a, l, s, [&](OrderedJson& j)
				{
					OrderedJson v = text == "inherit" ? OrderedJson() : text == "rows" ? OrderedJson::array() : OrderedJson(text);
					BehaviorFormat::SetStateKey(j, "leaveWhen", v);
				});
		if (mode == "rows") DrawRows(a, Place{ l, s, -1 }, "leaveWhen", "+ Add row");
		auto flag = [&](const char* key, const char* label, const char* help)
		{
			bool on = st.value(key, false);
			if (ImGui::Checkbox(label, &on)) EditState(a, l, s, [&](OrderedJson& j) { BehaviorFormat::SetStateKey(j, key, on ? OrderedJson(true) : OrderedJson()); });
			ImGui::SameLine();
			ImGui::TextDisabled("%s", help);
		};
		flag("forced", "Forced", "takes over even when the current state can't be left (Hurt)");
		flag("restartable", "Restartable", "may start again while it runs (a combo)");
		flag("final", "Final", "once in, nothing else is ever chosen (Dead)");
		EditorStyle::EndCard();
	}

}

void BehaviorTab::DrawParams(int a, int l, int s)
{
	const OrderedJson& states = *BehaviorFormat::States(m_ws->At(a).doc, l);
	const std::vector<ShownParam> params = ParamsOf(states, s);
	EditorStyle::Hint("Values that live only while this state runs (a cancel window): rows, timelines and colliders can use them.");
	if (!params.empty() && ImGui::BeginTable("##params", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH))
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 120);
		ImGui::TableSetupColumn("Starts at", ImGuiTableColumnFlags_WidthFixed, 110);
		ImGui::TableSetupColumn("##x", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TableHeadersRow();
		ImGui::PopFont();
		static const std::vector<std::pair<std::string, std::string>> types = { { "bool", "Yes / no" }, { "int", "Whole number" }, { "float", "Number" } };
		for (size_t i = 0; i < params.size(); ++i)
		{
			const ShownParam& p = params[i];
			ImGui::PushID((int)i);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			const bool own = p.ownIndex >= 0;
			auto editParam = [&](const std::function<void(OrderedJson&)>& change)
			{
				EditState(a, l, s, [&](OrderedJson& j) { change(j["params"][p.ownIndex]); });
			};
			std::string text;
			if (own)
			{
				if (EditText("##pname", p.name, text, -1) && !text.empty()) editParam([&](OrderedJson& pj) { pj["name"] = text; });
			}
			else { ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("%s  (from %s)", p.name.c_str(), p.from.c_str()); }
			ImGui::TableSetColumnIndex(1);
			if (own)
			{
				if (TextCombo("##ptype", types, p.type, text, -1))
					editParam([&](OrderedJson& pj) { pj["type"] = text; pj["default"] = text == "bool" ? OrderedJson(false) : OrderedJson(0); });
			}
			else { ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("%s", p.type.c_str()); }
			ImGui::TableSetColumnIndex(2);
			if (own && p.type == "bool")
			{
				bool on = p.value.is_boolean() ? p.value.get<bool>() : Num(OrderedJson{ { "v", p.value } }, "v", 0) != 0;
				if (ImGui::Checkbox("##pdef", &on)) editParam([&](OrderedJson& pj) { pj["default"] = on; });
				ImGui::SameLine(0, 4);
				ImGui::TextDisabled("%s", on ? "yes" : "no");
			}
			else if (own)
			{
				double v = 0;
				if (EditNumber("##pdef", p.value.is_number() ? p.value.get<double>() : 0.0, v, -1))
					editParam([&](OrderedJson& pj) { pj["default"] = p.type == "int" ? OrderedJson((long long)std::llround(v)) : NumberValue(v); });
			}
			else
			{
				ImGui::AlignTextToFramePadding();
				ImGui::TextDisabled("%s", p.value.is_boolean() ? (p.value.get<bool>() ? "yes" : "no") : p.value.dump().c_str());
			}
			ImGui::TableSetColumnIndex(3);
			if (own && RemoveButton("x##p")) EditState(a, l, s, [&](OrderedJson& j)
				{
					j["params"].erase(j["params"].begin() + p.ownIndex);
					if (j["params"].empty()) j.erase("params");
				});
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if (EditorStyle::QuietButton("+ Add value"))
	{
		std::vector<std::string> taken;
		for (const ShownParam& p : params) taken.push_back(p.id);
		const std::string id = ActorWorkspace::MakeId("new value", taken);
		EditState(a, l, s, [&](OrderedJson& j)
			{
				BehaviorFormat::AddRow(j, "params", OrderedJson{ { "id", id }, { "name", "New value" }, { "type", "bool" }, { "default", false } });
			});
	}
}

void BehaviorTab::DrawRows(int a, Place place, const char* list, const char* addLabel)
{
	OrderedJson& doc = const_cast<OrderedJson&>(m_ws->At(a).doc); // read only here; every write goes through Edit
	const OrderedJson* owner = Owner(doc, place);
	if (!owner) return;
	const OrderedJson* rows = owner->contains(list) && (*owner)[list].is_array() ? &(*owner)[list] : nullptr;
	const OrderedJson* states = BehaviorFormat::States(m_ws->At(a).doc, place.layer);
	auto editRow = [&](int i, const std::function<void(OrderedJson&)>& change)
	{
		m_ws->Edit(a, [&](OrderedJson& d) { if (OrderedJson* o = Owner(d, place)) change((*o)[list][i]); });
	};
	const std::vector<Pick> kinds = RowKinds(m_words.readInput, !m_words.modes.empty());
	const int n = rows ? (int)rows->size() : 0;
	ImGui::PushID(list);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, ImGui::GetStyle().ItemSpacing.y)); // a row's widgets fit the panel
	for (int i = 0; i < n; ++i)
	{
		const OrderedJson& row = (*rows)[i];
		const RowKind kind = BehaviorFormat::KindOf(row);
		ImGui::PushID(i);
		std::string text;
		// NOT toggle first: it reads as a prefix ("NOT Attack pressed")
		bool negate = row.value("not", false);
		ImGui::PushStyleColor(ImGuiCol_Button, negate ? EditorStyle::kAccentDim : EditorStyle::kField);
		ImGui::PushStyleColor(ImGuiCol_Text, negate ? EditorStyle::kAccentHover : EditorStyle::kTextMuted);
		if (ImGui::Button("NOT", ImVec2(40, 0))) editRow(i, [&](OrderedJson& r) { if (negate) r.erase("not"); else r["not"] = true; });
		ImGui::PopStyleColor(2);
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("The row holds when this is NOT so");
		ImGui::SameLine();
		std::vector<Pick> kindPicks = kinds;
		if (kind == RowKind::Input && !m_words.readInput) kindPicks.insert(kindPicks.begin(), { "input", "Button (needs Reads input)" });
		if (kind == RowKind::Mode && m_words.modes.empty()) kindPicks.push_back({ "mode", "Test mode (none declared)" });
		if (PickCombo("##kind", kindPicks, KindId(kind), text, 108))
			editRow(i, [&](OrderedJson& r) { const bool keepNot = r.value("not", false); r = NewRow(text, m_words); if (keepNot) r["not"] = true; });
		ImGui::SameLine();
		auto opCombo = [&](const char* key)
		{
			std::string op = Text(row, "op");
			if (op.empty()) op = "==";
			ImGui::SameLine();
			if (TextCombo("##op", Ops(), op, text, 60)) editRow(i, [&](OrderedJson& r) { ActorFormat::Set(r, "op", text, { "input", "stat", "effect", "current", "op", key }); });
		};
		auto valueField = [&](const char* key, bool asBool)
		{
			ImGui::SameLine();
			if (asBool)
			{
				bool on = Num(row, key, 0) != 0;
				if (ImGui::Checkbox("##val", &on)) editRow(i, [&](OrderedJson& r) { r[key] = on; });
				ImGui::SameLine(0, 2);
				ImGui::TextDisabled("%s", on ? "yes" : "no");
			}
			else
			{
				double v = 0;
				if (EditNumber("##val", Num(row, key, 0), v, 56)) editRow(i, [&](OrderedJson& r) { r[key] = NumberValue(v); });
			}
		};
		switch (kind)
		{
		case RowKind::Input:
		{
			if (PickCombo("##subject", m_words.inputs, Text(row, "input"), text, 132)) editRow(i, [&](OrderedJson& r) { r["input"] = text; });
			ImGui::SameLine();
			static const std::vector<std::pair<std::string, std::string>> is = { { "pressed", "pressed" }, { "held", "held" }, { "released", "released" } };
			std::string cur = Text(row, "is");
			if (TextCombo("##is", is, cur.empty() ? "pressed" : cur, text, 100)) editRow(i, [&](OrderedJson& r) { r["is"] = text; });
			break;
		}
		case RowKind::Stat:
		{
			if (PickCombo("##subject", m_words.stats, Text(row, "stat"), text, 132)) editRow(i, [&](OrderedJson& r) { r["stat"] = text; });
			opCombo("value");
			// "max" = the attribute's own max (the game reads the word): shown as the word, never as a number box
			// that reads 0, and a toggle switches between it and a number
			const bool isMax = Text(row, "value") == "max";
			if (isMax)
			{
				ImGui::SameLine();
				ImGui::TextUnformatted("max");
			}
			else valueField("value", false);
			ImGui::SameLine();
			ImGui::PushStyleColor(ImGuiCol_Button, isMax ? EditorStyle::kAccentDim : EditorStyle::kField);
			ImGui::PushStyleColor(ImGuiCol_Text, isMax ? EditorStyle::kAccentHover : EditorStyle::kTextMuted);
			if (ImGui::Button("MAX", ImVec2(40, 0))) editRow(i, [&](OrderedJson& r) { if (isMax) r["value"] = 0; else r["value"] = "max"; });
			ImGui::PopStyleColor(2);
			if (ImGui::IsItemHovered()) ImGui::SetTooltip(isMax ? "Compares with the attribute's own max. Click for a number" : "Compare with the attribute's own max");
			break;
		}
		case RowKind::Effect:
		{
			if (PickCombo("##subject", m_words.effects, Text(row, "effect"), text, 132)) editRow(i, [&](OrderedJson& r) { r["effect"] = text; });
			ImGui::SameLine();
			static const std::vector<std::pair<std::string, std::string>> modes = { { "on", "is on" }, { "stacks", "stacks" } };
			const bool stacks = row.contains("stacks");
			if (TextCombo("##mode", modes, stacks ? "stacks" : "on", text, 76))
				editRow(i, [&](OrderedJson& r)
					{
						if (text == "stacks") { r["op"] = ">="; r["stacks"] = 1; }
						else { r.erase("op"); r.erase("stacks"); }
					});
			if (stacks) { opCombo("stacks"); valueField("stacks", false); }
			break;
		}
		case RowKind::Current:
		{
			const std::string param = Text(row, "current");
			if (PickCombo("##subject", m_words.params, param, text, 132, "(no state values)")) editRow(i, [&](OrderedJson& r) { r["current"] = text; });
			opCombo("value");
			valueField("value", IsBoolParam(states, param));
			break;
		}
		case RowKind::Event:
			if (PickCombo("##subject", m_words.events, Text(row, "event"), text, 200)) editRow(i, [&](OrderedJson& r) { r["event"] = text; });
			break;
		case RowKind::TaskDone:
			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled("its %s says it is done", kTaskLabel);
			break;
		case RowKind::Mode:
		{
			const std::string mode = Text(row, "mode");
			if (PickCombo("##subject", m_words.modes, mode, text, 132, "(no test modes)"))
				editRow(i, [&](OrderedJson& r) { r["mode"] = text; r["is"] = m_words.OptionsOf(text).empty() ? std::string() : m_words.OptionsOf(text).front().id; });
			ImGui::SameLine();
			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled("is");
			ImGui::SameLine();
			if (PickCombo("##option", m_words.OptionsOf(mode), Text(row, "is"), text, 132)) editRow(i, [&](OrderedJson& r) { r["is"] = text; });
			break;
		}
		default:
			ImGui::TextColored(EditorStyle::kBad, "unreadable row");
			break;
		}
		ImGui::SameLine();
		ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight()));
		if (RemoveButton("x"))
		{
			m_ws->Edit(a, [&](OrderedJson& d)
				{
					OrderedJson* o = Owner(d, place);
					if (!o) return;
					(*o)[list].erase((*o)[list].begin() + i);
					// an empty require / exit list is dropped (the file stays as small as the designer's intent);
					// leaveWhen keeps [] since "while these rows hold" with no rows is a mode the designer picked
					if ((*o)[list].empty() && std::string(list) != "leaveWhen" && std::string(list) != "when") o->erase(list);
				});
			ImGui::PopID();
			break;
		}
		ImGui::PopID();
	}
	ImGui::PopStyleVar();
	if (EditorStyle::QuietButton(addLabel))
	{
		const std::string kind = m_words.readInput && !m_words.inputs.empty() ? "input" : !m_words.stats.empty() ? "stat" : "event";
		m_ws->Edit(a, [&](OrderedJson& d) { if (OrderedJson* o = Owner(d, place)) BehaviorFormat::AddRow(*o, list, NewRow(kind, m_words)); });
	}
	ImGui::PopID();
}

void BehaviorTab::DrawActions(int a, Place place, const char* list, const char* addLabel)
{
	OrderedJson& doc = const_cast<OrderedJson&>(m_ws->At(a).doc); // read only here; every write goes through Edit
	const OrderedJson* owner = Owner(doc, place);
	if (!owner) return;
	const OrderedJson* actions = owner->contains(list) && (*owner)[list].is_array() ? &(*owner)[list] : nullptr;
	auto editAction = [&](int i, const std::function<void(OrderedJson&)>& change)
	{
		m_ws->Edit(a, [&](OrderedJson& d) { if (OrderedJson* o = Owner(d, place)) change((*o)[list][i]); });
	};
	std::vector<Pick> ownEvents(m_words.events.begin(), m_words.events.begin() + std::min(m_words.ownEvents, m_words.events.size()));
	const int n = actions ? (int)actions->size() : 0;
	ImGui::PushID(list);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, ImGui::GetStyle().ItemSpacing.y));
	for (int i = 0; i < n; ++i)
	{
		const OrderedJson& act = (*actions)[i];
		const std::string what = Text(act, "do");
		ImGui::PushID(i);
		std::string text;
		if (TextCombo("##do", ActionKinds(), what, text, 170)) editAction(i, [&](OrderedJson& x) { x = NewAction(text, m_words); });
		ImGui::SameLine();
		if (what == "AddEffect" || what == "RemoveEffect")
		{
			if (PickCombo("##arg", m_words.effects, Text(act, "effect"), text, 180)) editAction(i, [&](OrderedJson& x) { x["effect"] = text; });
		}
		else if (what == "Post")
		{
			if (PickCombo("##arg", ownEvents, Text(act, "event"), text, 150, "(declare an event)")) editAction(i, [&](OrderedJson& x) { x["event"] = text; });
			ImGui::SameLine();
			static const std::vector<std::pair<std::string, std::string>> to = { { "self", "to itself" }, { "director", "to the Director" } };
			std::string cur = Text(act, "to");
			if (TextCombo("##to", to, cur.empty() ? "self" : cur, text, 130)) editAction(i, [&](OrderedJson& x) { x["to"] = text; });
		}
		else if (what == "Consume")
		{
			if (PickCombo("##arg", m_words.events, Text(act, "event"), text, 180)) editAction(i, [&](OrderedJson& x) { x["event"] = text; });
		}
		else if (what == "SetParam")
		{
			const std::string param = Text(act, "param");
			if (PickCombo("##arg", m_words.params, param, text, 150, "(no state values)")) editAction(i, [&](OrderedJson& x) { x["param"] = text; });
			ImGui::SameLine();
			if (IsBoolParam(BehaviorFormat::States(m_ws->At(a).doc, place.layer), param))
			{
				bool on = Num(act, "value", 0) != 0;
				if (ImGui::Checkbox("##v", &on)) editAction(i, [&](OrderedJson& x) { x["value"] = on; });
			}
			else
			{
				double v = 0;
				if (EditNumber("##v", Num(act, "value", 0), v, 64)) editAction(i, [&](OrderedJson& x) { x["value"] = NumberValue(v); });
			}
		}
		else ImGui::Dummy(ImVec2(1, ImGui::GetFrameHeight()));
		ImGui::SameLine();
		ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight()));
		if (RemoveButton("x"))
		{
			m_ws->Edit(a, [&](OrderedJson& d)
				{
					OrderedJson* o = Owner(d, place);
					if (!o) return;
					(*o)[list].erase((*o)[list].begin() + i);
					if ((*o)[list].empty() && std::string(list) == "onEnter") o->erase(list);
				});
			ImGui::PopID();
			break;
		}
		ImGui::PopID();
	}
	ImGui::PopStyleVar();
	if (EditorStyle::QuietButton(addLabel))
	{
		const std::string what = !m_words.effects.empty() ? "AddEffect" : "ClearInputBuffer";
		m_ws->Edit(a, [&](OrderedJson& d) { if (OrderedJson* o = Owner(d, place)) BehaviorFormat::AddRow(*o, list, NewAction(what, m_words)); });
	}
	ImGui::PopID();
}

void BehaviorTab::DrawReactions(int a, int l, int s)
{
	const OrderedJson& st = (*BehaviorFormat::States(m_ws->At(a).doc, l))[s];
	const int n = st.contains("reactions") && st["reactions"].is_array() ? (int)st["reactions"].size() : 0;
	for (int r = 0; r < n; ++r)
	{
		ImGui::PushID(r);
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kField);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 8));
		ImGui::BeginChild("##reaction", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(EditorStyle::kTextMuted, "Reaction %d", r + 1);
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - 150);
		bool removed = false;
		if (EditorStyle::QuietButton("Remove reaction"))
		{
			EditState(a, l, s, [&](OrderedJson& j) { j["reactions"].erase(j["reactions"].begin() + r); if (j["reactions"].empty()) j.erase("reactions"); });
			removed = true;
		}
		if (!removed)
		{
			ImGui::TextUnformatted("When");
			DrawRows(a, Place{ l, s, r }, "when", "+ Add row");
			ImGui::TextUnformatted("Do");
			DrawActions(a, Place{ l, s, r }, "do", "+ Add action");
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
		ImGui::PopID();
		if (removed) break;
	}
	if (EditorStyle::QuietButton("+ Add reaction"))
	{
		const std::string kind = !m_words.events.empty() ? "event" : "stat";
		const OrderedJson reaction{ { "when", OrderedJson::array({ NewRow(kind, m_words) }) },
			{ "do", OrderedJson::array({ NewAction(!m_words.effects.empty() ? "AddEffect" : "ClearInputBuffer", m_words) }) } };
		EditState(a, l, s, [&](OrderedJson& j) { BehaviorFormat::AddRow(j, "reactions", reaction); });
	}
}
