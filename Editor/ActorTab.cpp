#include "ActorTab.h"
#include "EditorStyle.h"
#include "ModelPreview.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace
{
	const char* kModelFolder = "Game/Assets/Model";
	const char* kMaterialFolder = "Game/Assets/Materials";
	const char* kClipFolder = "Game/Assets/Animations";
	constexpr float kListWidth = 250.0f;     // the actor list (ID + name)
	constexpr float kViewportShare = 0.42f;  // of the tab's width
	constexpr float kLabelWidth = 150.0f;    // the left column of a form row
	constexpr float kPanelGap = 1.0f;        // a hairline between the three panels

	std::vector<std::string> Scan(const char* folder, const char* tail)
	{
		std::vector<std::string> out;
		std::error_code ec;
		const size_t n = strlen(tail);
		for (auto it = std::filesystem::recursive_directory_iterator(folder, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
		{
			const std::string p = it->path().generic_string();
			if (it->is_regular_file(ec) && p.size() > n && p.compare(p.size() - n, n, tail) == 0) out.push_back(p);
		}
		std::sort(out.begin(), out.end());
		return out;
	}

	std::string ShortName(const std::string& path)
	{
		std::string name = std::filesystem::path(path).filename().string();
		for (const char* tail : { ".actor.json", ".mat.json", ".model", ".anim" })
		{
			const size_t n = strlen(tail);
			if (name.size() > n && name.compare(name.size() - n, n, tail) == 0) return name.substr(0, name.size() - n);
		}
		return name;
	}

	std::string Str(const OrderedJson& j, const char* key)
	{
		auto it = j.find(key);
		return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
	}
	double Num(const OrderedJson& j, const char* key, double fallback)
	{
		auto it = j.find(key);
		return it != j.end() && it->is_number() ? it->get<double>() : fallback;
	}
	// whole values stay whole in the file ("10", not "10.0"): the diff shows only what the designer changed
	OrderedJson NumberValue(double v)
	{
		if (std::fabs(v) < 1e9 && v == std::floor(v)) return OrderedJson((long long)v);
		return OrderedJson(v);
	}
	std::string Shown(double v)
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%g", v);
		return buf;
	}
	const OrderedJson* List(const OrderedJson& doc, const char* key)
	{
		auto it = doc.find(key);
		return it != doc.end() && it->is_array() ? &*it : nullptr;
	}

	// one form row: a muted label on the left, the widget on the right
	void Label(const char* text)
	{
		ImGui::AlignTextToFramePadding();
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
		ImGui::TextUnformatted(text);
		ImGui::PopStyleColor();
		ImGui::SameLine(kLabelWidth);
	}

	const char* ClockLabel(const std::string& clock)
	{
		if (clock == "real") return "real time";
		if (clock == "owner") return "own time";
		return "world time";
	}

	bool BeginPanel(const char* id, ImVec2 pos, ImVec2 size, bool background)
	{
		ImGui::SetNextWindowPos(pos);
		ImGui::SetNextWindowSize(size);
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoBringToFrontOnFocus | (background ? 0 : ImGuiWindowFlags_NoBackground);
		return ImGui::Begin(id, nullptr, flags);
	}
}

// ---- the entry lists: what each one's window edits (format-driven: only these keys are touched) ----------------
struct ActorTab::Field
{
	enum class Kind { Id, Text, Number, Whole, Choice, Bone, Clip, Offset, Changes };
	const char* key;
	const char* label;
	Kind kind;
	std::vector<std::pair<std::string, std::string>> choices; // value, what the designer reads
	const char* help = nullptr;
	bool capsuleOnly = false;
};

struct ActorTab::ListSpec
{
	const char* key;
	const char* singular;
	std::vector<Field> fields;
	OrderedJson defaults;
};

const ActorTab::ListSpec& ActorTab::Spec(const std::string& list)
{
	using K = Field::Kind;
	static const ListSpec attributes{ "attributes", "attribute", {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text },
		{ "base", "Value", K::Number, {}, "the start value" },
		{ "min", "Lowest", K::Number }, { "max", "Highest", K::Number } },
		OrderedJson{ { "id", "" }, { "name", "New attribute" }, { "base", 0 }, { "min", 0 }, { "max", 100 } } };
	static const ListSpec effects{ "effects", "effect", {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text },
		{ "tag", "Tag", K::Text, {}, "the group it belongs to (rules can ask for it)" },
		{ "durationFrames", "Lasts (frames)", K::Whole, {}, "frames at 60 per second; 0 = until removed" },
		{ "clock", "Counts in", K::Choice, { { "world", "World time (slows with slow motion)" }, { "real", "Real time (ignores slow motion)" }, { "owner", "Own time (this actor's clock)" } } },
		{ "maxStacks", "Max stacks", K::Whole },
		{ "modifiers", "Changes", K::Changes } },
		OrderedJson{ { "id", "" }, { "name", "New effect" }, { "tag", "Buff" }, { "durationFrames", 600 }, { "clock", "world" }, { "maxStacks", 1 }, { "modifiers", OrderedJson::array() } } };
	static const ListSpec colliders{ "colliders", "collider", {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text },
		{ "bone", "Follows bone", K::Bone },
		{ "shape", "Shape", K::Choice, { { "capsule", "Capsule" }, { "sphere", "Sphere" } } },
		{ "radius", "Radius (m)", K::Number },
		{ "halfHeight", "Half length (m)", K::Number, {}, "from the centre to each end, along the bone", true },
		{ "offset", "Offset from bone", K::Offset, {}, "in the bone's own units" } },
		OrderedJson{ { "id", "" }, { "name", "New collider" }, { "bone", "" }, { "shape", "capsule" }, { "radius", 0.2 }, { "halfHeight", 0.3 }, { "offset", OrderedJson::array({ 0, 0, 0 }) } } };
	static const ListSpec animations{ "animations", "animation", {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text }, { "file", "Clip file", K::Clip } },
		OrderedJson{ { "id", "" }, { "name", "" }, { "file", "" } } };
	static const ListSpec timelines{ "timelines", "timeline", {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text } },
		OrderedJson{ { "id", "" }, { "name", "New timeline" } } };
	if (list == "attributes") return attributes;
	if (list == "effects") return effects;
	if (list == "colliders") return colliders;
	if (list == "animations") return animations;
	return timelines;
}

// ---- setup ------------------------------------------------------------------------------------------------------
void ActorTab::Init(ActorWorkspace* workspace, ModelPreview* preview)
{
	m_ws = workspace;
	m_preview = preview;
	RescanAssets();
}

void ActorTab::RescanAssets()
{
	m_models = Scan(kModelFolder, ".model");
	m_materials = Scan(kMaterialFolder, ".mat.json");
	m_clips = Scan(kClipFolder, ".anim");
	m_bonesOf.clear();
}

void ActorTab::Select(const std::string& actorId)
{
	const std::string id = actorId.empty() && m_ws->Count() > 0 ? m_ws->At(0).Id() : actorId;
	if (id == m_selectedId) return;
	m_selectedId = id;
	m_clip = m_timeline = m_layer = 0;
	m_attributeRow = m_effectRow = m_colliderRow = -1;
	m_scaleEditing = false;
	m_scrollTop = true; // another actor starts at its top
	m_entry.open = false;
	m_renaming = -1;
}

int ActorTab::Current() const { return m_ws->Find(m_selectedId); }

void ActorTab::OpenEntry(const std::string& list, int index)
{
	const int a = Current();
	if (a < 0 || m_ws->At(a).refused) return;
	const ListSpec& spec = Spec(list);
	m_entry = EntryWindow{};
	m_entry.open = m_entry.justOpened = true;
	m_entry.list = spec.key;
	const OrderedJson* entries = List(m_ws->At(a).doc, spec.key);
	if (index >= 0 && entries != nullptr && index < (int)entries->size())
	{
		m_entry.index = index;
		m_entry.entry = (*entries)[index];
	}
	else
	{
		m_entry.entry = spec.defaults;
		if (list == "colliders" && !m_bones.empty()) m_entry.entry["bone"] = m_bones.front();
		if (list == "animations" && !m_clips.empty())
		{
			m_entry.entry["file"] = m_clips.front();
			m_entry.entry["name"] = ShortName(m_clips.front());
		}
	}
}

// ---- the tab ----------------------------------------------------------------------------------------------------
ActorTab::Goto ActorTab::Draw(ImVec2 origin, ImVec2 size)
{
	Goto go = Goto::None;
	if (Current() < 0) Select(""); // first frame, or the selected actor went away (Reload / Undo of an add)
	const float viewportWidth = std::floor(size.x * kViewportShare);
	const float partsWidth = size.x - kListWidth - viewportWidth - 2 * kPanelGap;

	if (BeginPanel("##actor_list", origin, ImVec2(kListWidth, size.y), true)) DrawActorList(ImGui::GetContentRegionAvail());
	ImGui::End();

	const int a = Current();
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
	if (BeginPanel("##actor_parts", ImVec2(origin.x + kListWidth + kPanelGap, origin.y), ImVec2(partsWidth, size.y), true))
	{
		if (a >= 0) DrawParts(a, ImGui::GetContentRegionAvail(), go);
		else EditorStyle::Hint("No actors yet. Press \"+ Add Actor\" on the left.");
	}
	ImGui::End();
	ImGui::PopStyleColor();

	// the viewport: see-through, the engine draws the model into this rectangle
	const ImVec2 vpPos(origin.x + size.x - viewportWidth, origin.y);
	if (BeginPanel("##actor_viewport", vpPos, ImVec2(viewportWidth, size.y), false))
	{
		const bool hovered = ImGui::IsWindowHovered();
		if (a >= 0 && !m_ws->At(a).refused) UpdatePreview(a);
		else { m_preview->SetModel("", "", 1.0f); }
		const bool show = a >= 0 && !m_ws->At(a).refused;
		if (show) m_preview->Draw(vpPos.x, vpPos.y, viewportWidth, size.y, hovered);

		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->AddRectFilled(vpPos, ImVec2(vpPos.x + viewportWidth, vpPos.y + 40), ImGui::GetColorU32(ImVec4(0.067f, 0.071f, 0.086f, 0.78f)));
		ImGui::SetCursorScreenPos(ImVec2(vpPos.x + 14, vpPos.y + 9));
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TextUnformatted("Viewport");
		ImGui::PopFont();
		if (show)
		{
			const OrderedJson& doc = m_ws->At(a).doc;
			std::string what = "no model";
			if (auto m = doc.find("model"); m != doc.end() && m->is_object() && !Str(*m, "file").empty()) what = ShortName(Str(*m, "file"));
			const OrderedJson* clips = List(doc, "animations");
			if (clips && m_clip < (int)clips->size()) what += "  ·  playing " + Str((*clips)[m_clip], "name");
			ImGui::SameLine();
			ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
			ImGui::TextUnformatted(what.c_str());
			ImGui::PopStyleColor();
		}
		const std::string& status = show ? m_preview->Status() : std::string("Nothing to show");
		if (!status.empty())
		{
			const ImVec2 ts = ImGui::CalcTextSize(status.c_str());
			ImGui::SetCursorScreenPos(ImVec2(vpPos.x + (viewportWidth - ts.x) * 0.5f, vpPos.y + size.y * 0.5f));
			ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
			ImGui::TextUnformatted(status.c_str());
			ImGui::PopStyleColor();
		}
		ImGui::SetCursorScreenPos(ImVec2(vpPos.x + 14, vpPos.y + size.y - 30));
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
		ImGui::TextUnformatted("Drag: orbit   Wheel: zoom   Double-click: frame the body");
		ImGui::PopStyleColor();
	}
	ImGui::End();

	DrawAddActor();
	DrawTodoModel();
	if (a >= 0) DrawEntryWindow(a);
	return go;
}

void ActorTab::DrawActorList(ImVec2 size)
{
	EditorStyle::SectionTitle("Actors");
	const float buttonHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
	if (ImGui::BeginTable("##actors", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY | ImGuiTableFlags_PadOuterX,
		ImVec2(0, size.y - buttonHeight - ImGui::GetTextLineHeightWithSpacing() - 52)))
	{
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 86);
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TableHeadersRow();
		ImGui::PopFont();
		for (int i = 0; i < m_ws->Count(); ++i)
		{
			const ActorDocument& d = m_ws->At(i);
			ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight());
			ImGui::TableSetColumnIndex(0);
			ImGui::PushID(i);
			const bool selected = d.Id() == m_selectedId;
			if (d.refused) ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kBad);
			if (ImGui::Selectable(d.Id().c_str(), selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, ImGui::GetFrameHeight())))
			{
				Select(d.Id());
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !d.refused)
				{
					m_renaming = i;
					strncpy_s(m_renameBuffer, d.Name().c_str(), _TRUNCATE);
					m_renameFocus = true;
				}
			}
			if (d.refused) ImGui::PopStyleColor();
			if (d.refused && ImGui::IsItemHovered()) ImGui::SetTooltip("This file is refused: select it to see why");
			ImGui::TableSetColumnIndex(1);
			if (m_renaming == i)
			{
				if (m_renameFocus) { ImGui::SetKeyboardFocusHere(); m_renameFocus = false; }
				ImGui::SetNextItemWidth(-1);
				const bool enter = ImGui::InputText("##rename", m_renameBuffer, sizeof(m_renameBuffer), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
				if (ImGui::IsKeyPressed(ImGuiKey_Escape)) m_renaming = -1;
				else if (enter || ImGui::IsItemDeactivated())
				{
					const std::string name = m_renameBuffer;
					// only the display name changes: the id (what other files reference) stays (Q-12)
					if (!name.empty() && name != d.Name()) m_ws->Edit(i, [&](OrderedJson& doc) { doc["name"] = name; });
					m_renaming = -1;
				}
			}
			else
			{
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted((d.Name() + (d.dirty ? "  *" : "")).c_str());
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	EditorStyle::Hint("Double-click to rename");
	if (EditorStyle::AccentButton("+ Add Actor", ImVec2(-1, 0)))
	{
		m_addActorOpen = true;
		m_addActorName[0] = '\0';
	}
}

bool ActorTab::SectionStart(Section, const char* title)
{
	EditorStyle::SectionTitle(title);
	return true;
}

void ActorTab::ScrollMark(Section s)
{
	// called in the scroll region right before a section's card (inside the card it would scroll the card)
	if (m_scrollPending && m_scrollTo == s) { ImGui::SetScrollHereY(0.0f); m_scrollPending = false; }
}

void ActorTab::DrawParts(int a, ImVec2, Goto& go)
{
	const ActorDocument& d = m_ws->At(a);
	if (m_scrollTo != Section::Top) { m_scrollPending = true; m_scrollTop = false; }

	ImGui::PushFont(EditorStyle::GetFonts().title);
	ImGui::TextUnformatted(d.Name().c_str());
	ImGui::PopFont();
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("ID  %s     %s", d.Id().c_str(), d.path.c_str());
	ImGui::PopStyleColor();
	ImGui::Dummy(ImVec2(0, 2));
	if (d.refused) { DrawRefused(d); return; }

	ImGui::BeginChild("##parts_scroll", ImVec2(0, 0), ImGuiChildFlags_None);
	DrawProblems(d);
	ScrollMark(Section::Model); DrawModel(a);
	ScrollMark(Section::Animations); DrawAnimations(a);
	ScrollMark(Section::Timelines); DrawTimelines(a, go);
	ScrollMark(Section::Behaviors); DrawBehaviors(a, go);
	ScrollMark(Section::Attributes); DrawAttributes(a);
	ScrollMark(Section::Effects); DrawEffects(a);
	ScrollMark(Section::Colliders); DrawColliders(a);
	if (m_scrollTop) { ImGui::SetScrollY(0.0f); m_scrollTop = false; }
	if (!m_scrollPending) m_scrollTo = Section::Top;
	ImGui::EndChild();
}

void ActorTab::DrawRefused(const ActorDocument& d)
{
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.30f, 0.09f, 0.09f, 0.55f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
	ImGui::BeginChild("##refused", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PushFont(EditorStyle::GetFonts().heading);
	ImGui::TextColored(EditorStyle::kBad, "This actor file is refused (%d problem%s)", (int)d.problems.size(), d.problems.size() == 1 ? "" : "s");
	ImGui::PopFont();
	EditorStyle::Hint("The game would refuse it too, so nothing of it is shown or editable. Fix the file, then press Reload.");
	ImGui::Separator();
	for (const std::string& p : d.problems) ImGui::BulletText("%s", p.c_str());
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void ActorTab::DrawProblems(const ActorDocument& d)
{
	if (d.problems.empty()) return;
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.30f, 0.09f, 0.09f, 0.45f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 10));
	ImGui::BeginChild("##problems", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::TextColored(EditorStyle::kBad, "The game would refuse this actor: %d problem%s (it cannot be saved like this)", (int)d.problems.size(), d.problems.size() == 1 ? "" : "s");
	for (const std::string& p : d.problems) ImGui::BulletText("%s", p.c_str());
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
	ImGui::Dummy(ImVec2(0, 4));
}

bool ActorTab::PickFromList(const char* id, const OrderedJson* list, int& selected, const char* empty)
{
	const int n = list ? (int)list->size() : 0;
	if (selected >= n) selected = n > 0 ? n - 1 : 0;
	const std::string current = n > 0 ? Str((*list)[selected], "name") : std::string(empty);
	bool changed = false;
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo(id, current.c_str()))
	{
		for (int i = 0; i < n; ++i)
		{
			ImGui::PushID(i);
			if (ImGui::Selectable(Str((*list)[i], "name").c_str(), i == selected)) { changed = i != selected; selected = i; }
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	return changed;
}

void ActorTab::DrawModel(int a)
{
	const OrderedJson& doc = m_ws->At(a).doc;
	const OrderedJson model = doc.contains("model") && doc["model"].is_object() ? doc["model"] : OrderedJson::object();
	auto setModel = [&](const char* key, OrderedJson value)
	{
		m_ws->Edit(a, [&](OrderedJson& d)
			{
				OrderedJson m = d.contains("model") && d["model"].is_object() ? d["model"] : OrderedJson::object();
				ActorFormat::Set(m, key, value, ActorFormat::EntryOrder("model"));
				if (!m.contains("scale")) ActorFormat::Set(m, "scale", 1, ActorFormat::EntryOrder("model"));
				ActorFormat::Set(d, "model", m, ActorFormat::TopLevelOrder());
			});
	};
	EditorStyle::BeginCard("##card_model");
	SectionStart(Section::Model, "Model");
	Label("Select Model");
	const std::string file = Str(model, "file");
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo("##model", file.empty() ? "(none)" : ShortName(file).c_str()))
	{
		for (const std::string& m : m_models)
			if (ImGui::Selectable(ShortName(m).c_str(), m == file) && m != file) setModel("file", m);
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ Add Model")) m_todoModelOpen = true;

	Label("Material");
	const std::string material = Str(model, "material");
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo("##material", material.empty() ? "(none: plain grey)" : ShortName(material).c_str()))
	{
		if (ImGui::Selectable("(none: plain grey)", material.empty()) && !material.empty()) setModel("material", "");
		for (const std::string& m : m_materials)
			if (ImGui::Selectable(ShortName(m).c_str(), m == material) && m != material) setModel("material", m);
		ImGui::EndCombo();
	}
	Label("Scale");
	if (!m_scaleEditing) m_scaleEdit = Num(model, "scale", 1.0);
	ImGui::SetNextItemWidth(120);
	ImGui::InputDouble("##scale", &m_scaleEdit, 0.0, 0.0, "%g");
	m_scaleEditing = ImGui::IsItemActive();
	if (ImGui::IsItemDeactivatedAfterEdit() && m_scaleEdit != Num(model, "scale", 1.0)) setModel("scale", NumberValue(m_scaleEdit));
	ImGui::SameLine();
	EditorStyle::Hint("model units to metres");
	EditorStyle::EndCard();
}

void ActorTab::DrawAnimations(int a)
{
	const OrderedJson* clips = List(m_ws->At(a).doc, "animations");
	EditorStyle::BeginCard("##card_anims");
	SectionStart(Section::Animations, "Animations");
	Label("Play in viewport");
	PickFromList("##clip", clips, m_clip, "(no animations yet)");
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ Add Animation")) OpenEntry("animations", -1);
	if (clips && !clips->empty())
	{
		ImGui::SameLine();
		if (EditorStyle::QuietButton("Edit##clip")) OpenEntry("animations", m_clip);
		ImGui::Dummy(ImVec2(kLabelWidth - ImGui::GetStyle().ItemSpacing.x, 0));
		ImGui::SameLine();
		EditorStyle::Hint((std::to_string(clips->size()) + " clip" + (clips->size() == 1 ? "" : "s") + "  ·  " + ShortName(Str((*clips)[m_clip], "file"))).c_str());
	}
	EditorStyle::EndCard();
}

void ActorTab::DrawTimelines(int a, Goto& go)
{
	const OrderedJson* timelines = List(m_ws->At(a).doc, "timelines");
	EditorStyle::BeginCard("##card_timelines");
	SectionStart(Section::Timelines, "Timelines");
	Label("Timelines");
	PickFromList("##timeline", timelines, m_timeline, "(no timelines yet)");
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ Add Timeline")) OpenEntry("timelines", -1);
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ New Timeline")) go = Goto::Timeline;
	if (timelines && !timelines->empty())
	{
		ImGui::Dummy(ImVec2(kLabelWidth - ImGui::GetStyle().ItemSpacing.x, 0));
		ImGui::SameLine();
		if (EditorStyle::QuietButton("Edit##timeline")) OpenEntry("timelines", m_timeline);
	}
	EditorStyle::EndCard();
}

void ActorTab::DrawBehaviors(int a, Goto& go)
{
	const OrderedJson& doc = m_ws->At(a).doc;
	const OrderedJson* layers = nullptr;
	if (auto b = doc.find("behavior"); b != doc.end() && b->is_object()) layers = List(*b, "layers");
	EditorStyle::BeginCard("##card_behaviors");
	SectionStart(Section::Behaviors, "Behaviors");
	Label("Select Behaviors");
	PickFromList("##behavior", layers, m_layer, "(no behavior yet)");
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ New Behaviors")) go = Goto::Behavior;
	if (layers && !layers->empty())
	{
		const OrderedJson* states = List((*layers)[m_layer], "states");
		ImGui::Dummy(ImVec2(kLabelWidth - ImGui::GetStyle().ItemSpacing.x, 0));
		ImGui::SameLine();
		const size_t n = states ? states->size() : 0;
		EditorStyle::Hint((std::to_string(n) + " state" + (n == 1 ? "" : "s") + "  ·  edited in the Behavior Editor").c_str());
	}
	EditorStyle::EndCard();
}

void ActorTab::DrawAttributes(int a)
{
	const OrderedJson* list = List(m_ws->At(a).doc, "attributes");
	EditorStyle::BeginCard("##card_attributes");
	SectionStart(Section::Attributes, "Attributes");
	EditorStyle::Hint("Values the actor's effects and rules work with (HP, move speed ...).");
	if (ImGui::BeginTable("##attributes", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH))
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 80);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Range", ImGuiTableColumnFlags_WidthFixed, 110);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TableHeadersRow();
		ImGui::PopFont();
		for (int i = 0; list && i < (int)list->size(); ++i)
		{
			const OrderedJson& e = (*list)[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::PushID(i);
			if (ImGui::Selectable(Str(e, "name").c_str(), m_attributeRow == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_attributeRow = i;
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) OpenEntry("attributes", i);
			}
			ImGui::PopID();
			ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted("Number"); // the runtime keeps every attribute as a number
			ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(Shown(Num(e, "base", 0)).c_str());
			ImGui::TableSetColumnIndex(3); ImGui::TextDisabled("%s to %s", Shown(Num(e, "min", 0)).c_str(), Shown(Num(e, "max", 0)).c_str());
		}
		ImGui::EndTable();
	}
	if (EditorStyle::QuietButton("+ Add entry##attr")) OpenEntry("attributes", -1);
	ImGui::SameLine();
	ImGui::BeginDisabled(m_attributeRow < 0);
	if (EditorStyle::QuietButton("Edit entry##attr")) OpenEntry("attributes", m_attributeRow);
	ImGui::EndDisabled();
	EditorStyle::EndCard();
}

void ActorTab::DrawEffects(int a)
{
	const OrderedJson* list = List(m_ws->At(a).doc, "effects");
	EditorStyle::BeginCard("##card_effects");
	SectionStart(Section::Effects, "Effects");
	if (ImGui::BeginTable("##effects", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH))
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Lasts", ImGuiTableColumnFlags_WidthFixed, 150);
		ImGui::TableSetupColumn("Stacks", ImGuiTableColumnFlags_WidthFixed, 56);
		ImGui::TableSetupColumn("Changes", ImGuiTableColumnFlags_WidthStretch);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TableHeadersRow();
		ImGui::PopFont();
		for (int i = 0; list && i < (int)list->size(); ++i)
		{
			const OrderedJson& e = (*list)[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::PushID(i);
			if (ImGui::Selectable(Str(e, "name").c_str(), m_effectRow == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_effectRow = i;
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) OpenEntry("effects", i);
			}
			ImGui::PopID();
			ImGui::TableSetColumnIndex(1);
			const int frames = (int)Num(e, "durationFrames", 0);
			ImGui::Text("%s", frames == 0 ? "until removed" : (std::to_string(frames) + " f, " + ClockLabel(Str(e, "clock"))).c_str());
			ImGui::TableSetColumnIndex(2); ImGui::Text("%d", (int)Num(e, "maxStacks", 1));
			ImGui::TableSetColumnIndex(3);
			std::string changes;
			if (const OrderedJson* mods = List(e, "modifiers"))
				for (const OrderedJson& m : *mods)
				{
					const std::string op = Str(m, "op"), amount = Shown(Num(m, "amount", 0));
					if (!changes.empty()) changes += ", ";
					changes += Str(m, "attribute") + (op == "add" ? " +" + amount : op == "multiply" ? " x" + amount : " x(1 + " + amount + " per stack)");
				}
			ImGui::TextDisabled("%s", changes.empty() ? "-" : changes.c_str());
		}
		ImGui::EndTable();
	}
	if (EditorStyle::QuietButton("+ Add effect")) OpenEntry("effects", -1);
	ImGui::SameLine();
	ImGui::BeginDisabled(m_effectRow < 0);
	if (EditorStyle::QuietButton("Edit effect")) OpenEntry("effects", m_effectRow);
	ImGui::EndDisabled();
	EditorStyle::EndCard();
}

void ActorTab::DrawColliders(int a)
{
	const OrderedJson* list = List(m_ws->At(a).doc, "colliders");
	EditorStyle::BeginCard("##card_colliders");
	SectionStart(Section::Colliders, "Colliders");
	EditorStyle::Hint("Shapes that follow a bone: where this actor can be hit (and hit from). Shown in the viewport.");
	if (ImGui::BeginTable("##colliders", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH))
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Bone", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Shape", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 150);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TableHeadersRow();
		ImGui::PopFont();
		for (int i = 0; list && i < (int)list->size(); ++i)
		{
			const OrderedJson& e = (*list)[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::PushID(i);
			if (ImGui::Selectable(Str(e, "name").c_str(), m_colliderRow == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_colliderRow = i;
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) OpenEntry("colliders", i);
			}
			ImGui::PopID();
			std::string bone = Str(e, "bone");
			if (bone.rfind("mixamorig:", 0) == 0) bone = bone.substr(10); // the rig prefix every bone shares
			ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(bone.c_str());
			const bool capsule = Str(e, "shape") != "sphere";
			ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(capsule ? "Capsule" : "Sphere");
			ImGui::TableSetColumnIndex(3);
			if (capsule) ImGui::TextDisabled("r %s m, length %s m", Shown(Num(e, "radius", 0)).c_str(), Shown(2 * Num(e, "halfHeight", 0)).c_str());
			else ImGui::TextDisabled("r %s m", Shown(Num(e, "radius", 0)).c_str());
		}
		ImGui::EndTable();
	}
	if (EditorStyle::QuietButton("+ Add collider")) OpenEntry("colliders", -1);
	ImGui::SameLine();
	ImGui::BeginDisabled(m_colliderRow < 0);
	if (EditorStyle::QuietButton("Edit collider")) OpenEntry("colliders", m_colliderRow);
	ImGui::EndDisabled();
	EditorStyle::EndCard();
}

void ActorTab::DrawModifiers(int a, OrderedJson& entry)
{
	if (!entry.contains("modifiers") || !entry["modifiers"].is_array()) entry["modifiers"] = OrderedJson::array();
	OrderedJson& mods = entry["modifiers"];
	const OrderedJson* attributes = List(m_ws->At(a).doc, "attributes");
	static const std::pair<const char*, const char*> kOps[] = { { "add", "adds" }, { "multiply", "multiplies by" }, { "multiplyPerStack", "x (1 + amount per stack)" } };
	int remove = -1;
	for (int i = 0; i < (int)mods.size(); ++i)
	{
		OrderedJson& m = mods[i];
		ImGui::PushID(i);
		const std::string attr = Str(m, "attribute"), op = Str(m, "op");
		ImGui::SetNextItemWidth(140);
		if (ImGui::BeginCombo("##attr", attr.empty() ? "(attribute)" : attr.c_str()))
		{
			for (int k = 0; attributes && k < (int)attributes->size(); ++k)
			{
				const std::string id = Str((*attributes)[k], "id");
				if (ImGui::Selectable((Str((*attributes)[k], "name") + "##" + id).c_str(), id == attr)) m["attribute"] = id;
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		const char* opLabel = "(how)";
		for (const auto& o : kOps) if (op == o.first) opLabel = o.second;
		ImGui::SetNextItemWidth(190);
		if (ImGui::BeginCombo("##op", opLabel))
		{
			for (const auto& o : kOps) if (ImGui::Selectable(o.second, op == o.first)) m["op"] = o.first;
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		double amount = Num(m, "amount", 0);
		ImGui::SetNextItemWidth(80);
		if (ImGui::InputDouble("##amount", &amount, 0.0, 0.0, "%g")) m["amount"] = NumberValue(amount);
		ImGui::SameLine();
		if (ImGui::SmallButton("Remove")) remove = i;
		ImGui::PopID();
	}
	if (remove >= 0) mods.erase(remove);
	if (EditorStyle::QuietButton("+ Add change"))
	{
		OrderedJson m = OrderedJson::object();
		m["attribute"] = attributes && !attributes->empty() ? Str((*attributes)[0], "id") : "";
		m["op"] = "add";
		m["amount"] = 0;
		mods.push_back(m);
	}
}

void ActorTab::DrawEntryWindow(int a)
{
	if (!m_entry.open) return;
	const ListSpec& spec = Spec(m_entry.list);
	const std::string title = std::string(m_entry.index < 0 ? "Add " : "Edit ") + spec.singular + "###entry";
	if (m_entry.justOpened) { ImGui::OpenPopup(title.c_str()); m_entry.justOpened = false; }
	ImGui::SetNextWindowSize(ImVec2(640, 0), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal(title.c_str(), &m_entry.open, ImGuiWindowFlags_NoSavedSettings)) return;

	OrderedJson& e = m_entry.entry;
	const bool isNew = m_entry.index < 0;
	const bool capsule = Str(e, "shape") != "sphere";
	for (const Field& f : spec.fields)
	{
		if (f.capsuleOnly && !capsule) continue;
		ImGui::PushID(f.key);
		Label(f.label);
		const std::vector<std::string>& order = ActorFormat::EntryOrder(spec.key);
		auto put = [&](OrderedJson v) { ActorFormat::Set(e, f.key, std::move(v), order); };
		switch (f.kind)
		{
		case Field::Kind::Id:
			if (isNew)
			{
				char buf[96];
				strncpy_s(buf, Str(e, "id").c_str(), _TRUNCATE);
				ImGui::SetNextItemWidth(220);
				if (ImGui::InputTextWithHint("##v", "made from the name", buf, sizeof(buf))) put(std::string(buf));
				ImGui::SameLine();
				EditorStyle::Hint("fixed once added");
			}
			else
			{
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(Str(e, "id").c_str());
				ImGui::SameLine();
				EditorStyle::Hint("(stable: other files refer to it)");
			}
			break;
		case Field::Kind::Text:
		{
			char buf[128];
			strncpy_s(buf, Str(e, f.key).c_str(), _TRUNCATE);
			ImGui::SetNextItemWidth(300);
			if (ImGui::InputText("##v", buf, sizeof(buf))) put(std::string(buf));
			break;
		}
		case Field::Kind::Number:
		{
			double v = Num(e, f.key, 0);
			ImGui::SetNextItemWidth(140);
			if (ImGui::InputDouble("##v", &v, 0.0, 0.0, "%g")) put(NumberValue(v));
			break;
		}
		case Field::Kind::Whole:
		{
			int v = (int)Num(e, f.key, 0);
			ImGui::SetNextItemWidth(140);
			if (ImGui::InputInt("##v", &v)) put(v);
			break;
		}
		case Field::Kind::Choice:
		{
			const std::string current = Str(e, f.key);
			const char* shown = current.c_str();
			for (const auto& c : f.choices) if (c.first == current) shown = c.second.c_str();
			ImGui::SetNextItemWidth(300);
			if (ImGui::BeginCombo("##v", shown))
			{
				for (const auto& c : f.choices) if (ImGui::Selectable(c.second.c_str(), c.first == current)) put(c.first);
				ImGui::EndCombo();
			}
			break;
		}
		case Field::Kind::Bone:
		case Field::Kind::Clip:
		{
			const std::vector<std::string>& options = f.kind == Field::Kind::Bone ? m_bones : m_clips;
			const std::string current = Str(e, f.key);
			ImGui::SetNextItemWidth(360);
			if (ImGui::BeginCombo("##v", current.empty() ? "(pick one)" : current.c_str(), ImGuiComboFlags_HeightLarge))
			{
				for (const std::string& o : options)
					if (ImGui::Selectable(o.c_str(), o == current))
					{
						put(o);
						// a new clip is named after its file until the designer names it
						if (f.kind == Field::Kind::Clip && isNew) ActorFormat::Set(e, "name", ShortName(o), order);
					}
				ImGui::EndCombo();
			}
			if (f.kind == Field::Kind::Bone && options.empty()) { ImGui::SameLine(); EditorStyle::Hint("select a model first"); }
			break;
		}
		case Field::Kind::Offset:
		{
			double v[3] = { 0, 0, 0 };
			if (e.contains(f.key) && e[f.key].is_array())
				for (int k = 0; k < 3 && k < (int)e[f.key].size(); ++k) v[k] = e[f.key][k].is_number() ? e[f.key][k].get<double>() : 0.0;
			ImGui::SetNextItemWidth(300);
			if (ImGui::InputScalarN("##v", ImGuiDataType_Double, v, 3, nullptr, nullptr, "%g"))
				put(OrderedJson::array({ NumberValue(v[0]), NumberValue(v[1]), NumberValue(v[2]) }));
			break;
		}
		case Field::Kind::Changes:
			ImGui::NewLine();
			DrawModifiers(a, e);
			break;
		}
		if (f.help && f.kind != Field::Kind::Changes)
		{
			ImGui::Dummy(ImVec2(kLabelWidth - ImGui::GetStyle().ItemSpacing.x, 0));
			ImGui::SameLine();
			EditorStyle::Hint(f.help);
		}
		ImGui::PopID();
	}

	if (!m_entry.error.empty()) ImGui::TextColored(EditorStyle::kBad, "%s", m_entry.error.c_str());
	ImGui::Separator();
	const OrderedJson* entries = List(m_ws->At(a).doc, spec.key);
	if (EditorStyle::AccentButton(isNew ? "Add" : "Apply", ImVec2(110, 0)))
	{
		std::vector<std::string> taken;
		for (int i = 0; entries && i < (int)entries->size(); ++i) if (i != m_entry.index) taken.push_back(Str((*entries)[i], "id"));
		if (Str(e, "name").empty()) m_entry.error = "Give it a name.";
		else
		{
			if (isNew && Str(e, "id").empty()) ActorFormat::Set(e, "id", ActorWorkspace::MakeId(Str(e, "name"), taken), ActorFormat::EntryOrder(spec.key));
			if (std::find(taken.begin(), taken.end(), Str(e, "id")) != taken.end()) m_entry.error = "The ID \"" + Str(e, "id") + "\" is already used in this list.";
			else
			{
				const std::string key = spec.key;
				const int index = m_entry.index;
				const OrderedJson value = e;
				m_ws->Edit(a, [&](OrderedJson& d)
					{
						OrderedJson list = d.contains(key) && d[key].is_array() ? d[key] : OrderedJson::array();
						if (index < 0) list.push_back(value);
						else list[index] = value;
						ActorFormat::Set(d, key, list, ActorFormat::TopLevelOrder());
					});
				if (index < 0)
				{
					const int last = (int)List(m_ws->At(a).doc, key.c_str())->size() - 1;
					if (key == "animations") m_clip = last;
					if (key == "timelines") m_timeline = last;
					if (key == "attributes") m_attributeRow = last;
					if (key == "effects") m_effectRow = last;
					if (key == "colliders") m_colliderRow = last;
				}
				m_entry.open = false;
				ImGui::CloseCurrentPopup();
			}
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(110, 0))) { m_entry.open = false; ImGui::CloseCurrentPopup(); }
	if (!isNew)
	{
		ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 110);
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kBad);
		if (ImGui::Button("Remove", ImVec2(110, 0)))
		{
			const std::string key = spec.key;
			const int index = m_entry.index;
			m_ws->Edit(a, [&](OrderedJson& d) { if (d.contains(key) && d[key].is_array() && index < (int)d[key].size()) d[key].erase(index); });
			m_attributeRow = m_effectRow = m_colliderRow = -1;
			m_entry.open = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::PopStyleColor();
	}
	ImGui::EndPopup();
}

void ActorTab::DrawAddActor()
{
	if (m_addActorOpen) { ImGui::OpenPopup("Add actor"); m_addActorOpen = false; }
	ImGui::SetNextWindowSize(ImVec2(460, 0), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal("Add actor", nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
	Label("Name");
	ImGui::SetNextItemWidth(260);
	if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
	const bool enter = ImGui::InputText("##name", m_addActorName, sizeof(m_addActorName), ImGuiInputTextFlags_EnterReturnsTrue);
	EditorStyle::Hint("Its ID is made from the name and never changes; the name can be changed any time.");
	ImGui::BeginDisabled(m_addActorName[0] == '\0');
	if (EditorStyle::AccentButton("Add", ImVec2(110, 0)) || (enter && m_addActorName[0] != '\0'))
	{
		const int i = m_ws->AddActor(m_addActorName);
		Select(m_ws->At(i).Id());
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(110, 0))) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

void ActorTab::DrawTodoModel()
{
	if (m_todoModelOpen) { ImGui::OpenPopup("Add model"); m_todoModelOpen = false; }
	ImGui::SetNextWindowSize(ImVec2(480, 0), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal("Add model", nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
	ImGui::TextColored(EditorStyle::kWarn, "TODO: coming later");
	EditorStyle::Hint("Importing a model (FBX to .model) needs the model converter, which is not built yet. "
		"Until then, a programmer cooks the .model into Game/Assets/Model/ and it appears in Select Model.");
	if (EditorStyle::AccentButton("OK", ImVec2(110, 0))) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

void ActorTab::UpdatePreview(int a)
{
	const OrderedJson& doc = m_ws->At(a).doc;
	const OrderedJson model = doc.contains("model") && doc["model"].is_object() ? doc["model"] : OrderedJson::object();
	const std::string file = Str(model, "file");
	if (file != m_bonesOf) { m_bones = ModelPreview::Bones(file); m_bonesOf = file; }
	m_preview->SetModel(file, Str(model, "material"), (float)Num(model, "scale", 1.0));
	const OrderedJson* clips = List(doc, "animations");
	m_preview->SetClip(clips && m_clip < (int)clips->size() ? Str((*clips)[m_clip], "file") : std::string());
	std::vector<ModelPreview::ColliderShape> shapes;
	if (const OrderedJson* list = List(doc, "colliders"))
		for (int i = 0; i < (int)list->size(); ++i)
		{
			const OrderedJson& e = (*list)[i];
			ModelPreview::ColliderShape s;
			s.bone = Str(e, "bone");
			s.capsule = Str(e, "shape") != "sphere";
			s.radius = (float)Num(e, "radius", 0.1);
			s.halfHeight = (float)Num(e, "halfHeight", 0.0);
			if (e.contains("offset") && e["offset"].is_array() && e["offset"].size() == 3)
				s.offset = { (float)e["offset"][0].get<double>(), (float)e["offset"][1].get<double>(), (float)e["offset"][2].get<double>() };
			// the open entry window shows its live values: the shape moves while the designer types
			if (m_entry.open && m_entry.list == "colliders" && m_entry.index == i)
			{
				const OrderedJson& w = m_entry.entry;
				s.bone = Str(w, "bone");
				s.capsule = Str(w, "shape") != "sphere";
				s.radius = (float)Num(w, "radius", s.radius);
				s.halfHeight = (float)Num(w, "halfHeight", s.halfHeight);
			}
			s.selected = i == m_colliderRow;
			shapes.push_back(s);
		}
	m_preview->SetColliders(std::move(shapes));
}
