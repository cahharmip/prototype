#include "ActorTab.h"
#include "EditorStyle.h"
#include "JsonFields.h"
#include "../Game/Actor/Runtime/Task.h"
#include "ModelPreview.h"
#include "FbxImport.h"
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
	// a "between" collider's bone `i` (0 / 1), "" = not one
	std::string Between(const OrderedJson& j, size_t i)
	{
		auto it = j.find("between");
		return it != j.end() && it->is_array() && it->size() == 2 && (*it)[i].is_string() ? (*it)[i].get<std::string>() : std::string();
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
	// the actor file's "body" section (the game's schema: ActorBody.h); an empty object when there is none
	const OrderedJson& Body(const OrderedJson& doc)
	{
		static const OrderedJson kNone = OrderedJson::object();
		auto it = doc.find("body");
		return it != doc.end() && it->is_object() ? *it : kNone;
	}
	// what a row shows: its name, or its id for the body's lists (the game gives clips and colliders no name)
	std::string Title(const OrderedJson& e)
	{
		const std::string name = Str(e, "name");
		return name.empty() ? Str(e, "id") : name;
	}
	// a field key may name a key of a sub-object ("limb.from") or an item of a list ("between.1")
	const OrderedJson* Find(const OrderedJson& e, const std::string& key)
	{
		const size_t dot = key.find('.');
		auto it = e.find(key.substr(0, dot));
		if (it == e.end()) return nullptr;
		if (dot == std::string::npos) return &*it;
		const std::string rest = key.substr(dot + 1);
		if (it->is_array())
		{
			const size_t i = rest.empty() || !std::all_of(rest.begin(), rest.end(), ::isdigit) ? SIZE_MAX : std::stoul(rest);
			return i < it->size() ? &(*it)[i] : nullptr;
		}
		return it->is_object() ? Find(*it, rest) : nullptr;
	}
	std::string FieldText(const OrderedJson& e, const std::string& key)
	{
		const OrderedJson* v = Find(e, key);
		return v && v->is_string() ? v->get<std::string>() : std::string();
	}
	double FieldNumber(const OrderedJson& e, const std::string& key, double fallback)
	{
		const OrderedJson* v = Find(e, key);
		return v && v->is_number() ? v->get<double>() : fallback;
	}
	std::string NoRigPrefix(std::string bone)
	{
		if (bone.rfind("mixamorig:", 0) == 0) bone = bone.substr(10); // the rig prefix every bone shares
		return bone;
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
	// YesNo: true / false; Side: strikeSide (-1 / 1, no key = neither); Placement: on a bone or along a limb
	enum class Kind { Id, Text, Number, Whole, Choice, Bone, Clip, Offset, Changes, YesNo, Side, Placement };
	// which colliders a field belongs to (the game reads "bone" OR "limb" OR "between", "halfHeight" only on a capsule,
	// and a "between" collider is always a sphere)
	enum class Show { Always, OnBone, OnBoneCapsule, OnLimb, Between, NotBetween };
	const char* key;
	const char* label;
	Kind kind;
	std::vector<std::pair<std::string, std::string>> choices; // value, what the designer reads
	const char* help = nullptr;
	Show show = Show::Always;
};

struct ActorTab::ListSpec
{
	const char* key;
	const char* singular;
	const char* section; // "" = a top-level list, "body" = a list inside the body section
	bool named;          // entries carry a "name" (stats, effects); the body's lists have only the id
	std::vector<Field> fields;
	OrderedJson defaults;
};

const ActorTab::ListSpec& ActorTab::Spec(const std::string& list)
{
	using K = Field::Kind;
	using S = Field::Show;
	static const ListSpec stats{ "stats", "stat", "", true, {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text },
		{ "unit", "Unit", K::Text, {}, "shown next to the value (m/s, x); empty for a plain count" },
		{ "min", "Lowest", K::Number }, { "max", "Highest", K::Number },
		{ "default", "Starts at", K::Number, {}, "the value when the fight starts" } },
		OrderedJson{ { "id", "" }, { "name", "New stat" }, { "unit", "" }, { "min", 0 }, { "max", 100 }, { "default", 0 } } };
	static const ListSpec effects{ "effects", "effect", "", true, {
		{ "id", "ID", K::Id }, { "name", "Name", K::Text },
		{ "tag", "Tag", K::Text, {}, "the group it belongs to (rules can ask for it)" },
		{ "durationFrames", "Lasts (frames)", K::Whole, {}, "frames at 60 per second; 0 = until removed" },
		{ "clock", "Counts in", K::Choice, { { "world", "World time (slows with slow motion)" }, { "real", "Real time (ignores slow motion)" }, { "owner", "Own time (this actor's clock)" } } },
		{ "maxStacks", "Max stacks", K::Whole },
		{ "modifiers", "Changes", K::Changes } },
		OrderedJson{ { "id", "" }, { "name", "New effect" }, { "tag", "Buff" }, { "durationFrames", 600 }, { "clock", "world" }, { "maxStacks", 1 }, { "modifiers", OrderedJson::array() } } };
	// the game's collider fields (ActorBody.h), in its words for the designer
	static const ListSpec colliders{ "colliders", "collider", "body", false, {
		{ "id", "ID", K::Id, {}, "what Tasks and timelines call it" },
		{ "role", "Does", K::Choice, { { "hurt", "Gets hit (where this actor can be hit)" }, { "attack", "Hits (an attack: it hits others)" },
			{ "counter", "Gets hit by counters only (every other attack passes through)" } } },
		{ "enabled", "On from the start", K::YesNo, {}, "a Task turns it on and off while it plays (a fist only during the punch)" },
		{ "shape", "Shape", K::Choice, { { "capsule", "Capsule" }, { "sphere", "Sphere" } }, nullptr, S::NotBetween },
		{ "radius", "Radius (m)", K::Number },
		{ "placement", "Placed", K::Placement },
		{ "bone", "Follows bone", K::Bone, {}, nullptr, S::OnBone },
		{ "halfHeight", "Half length (m)", K::Number, {}, "from the centre to each end, along the bone", S::OnBoneCapsule },
		{ "offset", "Offset from bone", K::Offset, {}, "in the bone's own units", S::OnBone },
		{ "limb.from", "Limb starts at", K::Bone, {}, "the bone the limb comes from (the forearm for a fist)", S::OnLimb },
		{ "limb.joint", "Past the joint", K::Bone, {}, "the capsule lies past this joint, pointing along the limb", S::OnLimb },
		{ "limb.back", "Starts (m past it)", K::Number, {}, "a minus value starts it before the joint", S::OnLimb },
		{ "limb.reach", "Ends (m past it)", K::Number, {}, nullptr, S::OnLimb },
		{ "between.0", "Between bone", K::Bone, {}, "the sphere sits halfway between this bone and the next one", S::Between },
		{ "between.1", "and bone", K::Bone, {}, nullptr, S::Between },
		// "strikePoint" (where the counter knee's wind starts) stays in the file but is not set here
		{ "strikeSide", "Camera kick side", K::Side, {}, "the camera kicks toward the side that strikes" } },
		OrderedJson{ { "id", "" }, { "shape", "capsule" }, { "role", "hurt" }, { "enabled", true }, { "radius", 0.2 }, { "bone", "" }, { "halfHeight", 0.3 } } };
	static const ListSpec clips{ "clips", "animation", "body", false, {
		{ "id", "ID", K::Id, {}, "what states and Tasks play it by" }, { "file", "Clip file", K::Clip } },
		OrderedJson{ { "id", "" }, { "file", "" } } };
	if (list == "stats") return stats;
	if (list == "effects") return effects;
	if (list == "colliders") return colliders;
	return clips;
}

const OrderedJson* ActorTab::Entries(const OrderedJson& doc, const ListSpec& spec)
{
	return List(spec.section[0] != '\0' ? Body(doc) : doc, spec.key);
}

void ActorTab::EditBody(int a, const std::function<void(OrderedJson& body)>& change)
{
	m_ws->Edit(a, [&](OrderedJson& d)
		{
			OrderedJson body = Body(d);
			change(body);
			ActorFormat::Set(d, "body", std::move(body), ActorFormat::TopLevelOrder());
		});
}

void ActorTab::EditList(int a, const ListSpec& spec, const std::function<void(OrderedJson& list)>& change)
{
	const std::string key = spec.key;
	auto apply = [&](OrderedJson& owner)
	{
		OrderedJson list = owner.contains(key) && owner[key].is_array() ? owner[key] : OrderedJson::array();
		change(list);
		ActorFormat::Set(owner, key, std::move(list), spec.section[0] != '\0' ? ActorFormat::EntryOrder(spec.section) : ActorFormat::TopLevelOrder());
	};
	if (spec.section[0] != '\0') EditBody(a, apply);
	else m_ws->Edit(a, apply);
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
	m_ws->Select(actorId);
	FollowSelection();
}

void ActorTab::FollowSelection()
{
	const std::string id = m_ws->SelectedId();
	if (id == m_viewOf) return;
	m_viewOf = id;
	m_clip = -1; // UpdatePreview picks the animation it stands in
	m_layer = 0;
	m_statRow = m_effectRow = m_colliderRow = -1;
	m_scaleEditing = m_yawEditing = false;
	m_scrollTop = true; // another actor starts at its top
	m_entry.open = false;
	m_renaming = -1;
}

int ActorTab::Current() const { return m_ws->Selected(); }

void ActorTab::OpenEntry(const std::string& list, int index)
{
	const int a = Current();
	if (a < 0 || m_ws->At(a).refused) return;
	const ListSpec& spec = Spec(list);
	if (spec.key != list) return; // not one of the tab's lists
	m_entry = EntryWindow{};
	m_entry.open = m_entry.justOpened = true;
	m_entry.list = spec.key;
	const OrderedJson* entries = Entries(m_ws->At(a).doc, spec);
	if (index >= 0 && entries != nullptr && index < (int)entries->size())
	{
		m_entry.index = index;
		m_entry.entry = (*entries)[index];
	}
	else
	{
		m_entry.entry = spec.defaults;
		if (list == "colliders" && !m_bones.empty()) m_entry.entry["bone"] = m_bones.front();
		if (list == "clips" && !m_clips.empty()) m_entry.entry["file"] = m_clips.front();
	}
}

// ---- the tab ----------------------------------------------------------------------------------------------------
ActorTab::Goto ActorTab::Draw(ImVec2 origin, ImVec2 size)
{
	Goto go = Goto::None;
	FollowSelection(); // picked in another tab, or the selected actor went away (Reload / Undo of an add)
	const float viewportWidth = std::floor(size.x * kViewportShare);
	const float partsWidth = size.x - kListWidth - viewportWidth - 2 * kPanelGap;
	EditorStyle::Hairlines(origin, ImVec2(origin.x + size.x - viewportWidth, origin.y + size.y)); // not under the viewport: it would cover the model

	if (BeginPanel("##actor_list", origin, ImVec2(kListWidth, size.y), true)) DrawActorList(ImGui::GetContentRegionAvail());
	ImGui::End();

	const int a = Current();
	if (a >= 0 && m_clip == -1) // an actor opens on the animation it stands in (kNoClip = held still on purpose)
	{
		const OrderedJson& body = Body(m_ws->At(a).doc);
		if (const OrderedJson* clips = List(body, "clips"))
			for (int i = 0; i < (int)clips->size(); ++i) if (Str((*clips)[i], "id") == Str(body, "standClip")) m_clip = i;
	}
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
	if (BeginPanel("##actor_parts", ImVec2(origin.x + kListWidth + kPanelGap, origin.y), ImVec2(partsWidth, size.y), true))
	{
		if (a >= 0) DrawParts(a, ImGui::GetContentRegionAvail(), go);
		else if (m_ws->Count() > 0) EditorStyle::Hint("Please select an actor in the list on the left.");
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
		dl->AddRectFilled(vpPos, ImVec2(vpPos.x + viewportWidth, vpPos.y + 40), ImGui::GetColorU32(EditorStyle::kViewportBar));
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportText); // the overlay sits on the dark render, not on a panel
		ImGui::SetCursorScreenPos(ImVec2(vpPos.x + 14, vpPos.y + 9));
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TextUnformatted("Viewport");
		ImGui::PopFont();
		if (show)
		{
			const OrderedJson& body = Body(m_ws->At(a).doc);
			ImGui::SameLine();
			ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportTextMuted);
			ImGui::TextUnformatted(Str(body, "model").empty() ? "no model" : ShortName(Str(body, "model")).c_str());
			ImGui::PopStyleColor();
			ImGui::SameLine(0.0f, 16.0f);
			ImGui::TextUnformatted("Animation");
			ImGui::SameLine();
			ImGui::PopStyleColor(); // the combo and buttons draw in the panel colours, readable on their own fills
			DrawViewportClips(a);
			ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportText);
		}
		const std::string& status = show ? m_preview->Status() : std::string("Nothing to show");
		if (!status.empty())
		{
			const ImVec2 ts = ImGui::CalcTextSize(status.c_str());
			ImGui::SetCursorScreenPos(ImVec2(vpPos.x + (viewportWidth - ts.x) * 0.5f, vpPos.y + size.y * 0.5f));
			ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportTextMuted);
			ImGui::TextUnformatted(status.c_str());
			ImGui::PopStyleColor();
		}
		ImGui::SetCursorScreenPos(ImVec2(vpPos.x + 14, vpPos.y + size.y - 30));
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportTextMuted);
		ImGui::TextUnformatted("Drag: orbit   Wheel: zoom   Double-click: frame the body");
		if (!m_importMessage.empty())
		{
			ImGui::SetCursorScreenPos(ImVec2(vpPos.x + 14, vpPos.y + 48));
			ImGui::TextUnformatted(m_importMessage.c_str());
		}
		ImGui::PopStyleColor();
		ImGui::PopStyleColor(); // kViewportText, pushed with the overlay bar above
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
			const bool selected = i == Current();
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
	ScrollMark(Section::Behaviors); DrawBehaviors(a, go);
	ScrollMark(Section::Stats); DrawStats(a);
	ScrollMark(Section::Effects); DrawEffects(a);
	ScrollMark(Section::Colliders); DrawColliders(a);
	ScrollMark(Section::Settings); DrawSettings(a);
	if (m_scrollTop) { ImGui::SetScrollY(0.0f); m_scrollTop = false; }
	if (!m_scrollPending) m_scrollTo = Section::Top;
	ImGui::EndChild();
}

void ActorTab::DrawRefused(const ActorDocument& d)
{
	ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kRefusedCard);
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
	ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kProblemCard);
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
	if (selected >= n || selected < 0) selected = n > 0 ? std::clamp(selected, 0, n - 1) : 0;
	const std::string current = n > 0 ? Title((*list)[selected]) : std::string(empty);
	bool changed = false;
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo(id, current.c_str()))
	{
		for (int i = 0; i < n; ++i)
		{
			ImGui::PushID(i);
			if (ImGui::Selectable(Title((*list)[i]).c_str(), i == selected)) { changed = i != selected; selected = i; }
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	return changed;
}

void ActorTab::DrawModel(int a)
{
	const OrderedJson& doc = m_ws->At(a).doc;
	const OrderedJson& body = Body(doc);
	auto set = [&](const char* key, OrderedJson value)
	{
		EditBody(a, [&](OrderedJson& b) { ActorFormat::Set(b, key, value, ActorFormat::EntryOrder("body")); });
	};
	// a combo over files or ids; picking one writes it to body[key]
	auto pick = [&](const char* id, const char* key, const std::vector<std::pair<std::string, std::string>>& options, const char* none)
	{
		const std::string current = Str(body, key);
		std::string shown = current.empty() ? none : current;
		for (const auto& o : options) if (o.first == current) shown = o.second;
		ImGui::SetNextItemWidth(260);
		if (ImGui::BeginCombo(id, shown.c_str(), ImGuiComboFlags_HeightLarge))
		{
			for (const auto& o : options)
				if (ImGui::Selectable(o.second.c_str(), o.first == current) && o.first != current) set(key, o.first);
			ImGui::EndCombo();
		}
	};
	auto files = [](const std::vector<std::string>& paths)
	{
		std::vector<std::pair<std::string, std::string>> out;
		for (const std::string& p : paths) out.push_back({ p, ShortName(p) });
		return out;
	};
	auto entries = [](const OrderedJson* list)
	{
		std::vector<std::pair<std::string, std::string>> out;
		for (int i = 0; list && i < (int)list->size(); ++i) out.push_back({ Str((*list)[i], "id"), Title((*list)[i]) });
		return out;
	};
	// a number committed when the field is left (one undo step per edit, not per typed digit)
	auto number = [&](const char* id, const char* key, double fallback, double& edit, bool& editing)
	{
		if (!editing) edit = Num(body, key, fallback);
		ImGui::SetNextItemWidth(120);
		ImGui::InputDouble(id, &edit, 0.0, 0.0, "%g");
		editing = ImGui::IsItemActive();
		if (ImGui::IsItemDeactivatedAfterEdit() && edit != Num(body, key, fallback)) set(key, NumberValue(edit));
	};

	EditorStyle::BeginCard("##card_model");
	SectionStart(Section::Model, "Model");
	Label("Select Model");
	pick("##model", "model", files(m_models), "(none)");
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ Add Model")) m_todoModelOpen = true;
	Label("Material");
	pick("##material", "materials", files(m_materials), "(none)");
	Label("Scale");
	number("##scale", "scale", 1.0, m_scaleEdit, m_scaleEditing);
	ImGui::SameLine();
	EditorStyle::Hint("model units to metres");
	Label("Turned (degrees)");
	number("##yaw", "yaw", 0.0, m_yawEdit, m_yawEditing);
	ImGui::SameLine();
	EditorStyle::Hint("so the model faces forward");
	Label("Stands in");
	pick("##stand", "standClip", entries(List(body, "clips")), "(pick an animation)");
	ImGui::SameLine();
	// ticked = the viewport plays the stand animation; unticked = the viewport holds the model still
	const int stand = ClipIndex(a, Str(body, "standClip"));
	bool playing = stand >= 0 && m_clip == stand;
	ImGui::BeginDisabled(stand < 0);
	if (ImGui::Checkbox("Play in preview", &playing)) m_clip = playing ? stand : kNoClip;
	ImGui::EndDisabled();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("The stand animation plays when nothing else does");
	EditorStyle::EndCard();
}

int ActorTab::ClipIndex(int a, const std::string& id) const
{
	const OrderedJson* clips = List(Body(m_ws->At(a).doc), "clips");
	for (int i = 0; clips && i < (int)clips->size(); ++i) if (Str((*clips)[i], "id") == id) return i;
	return -1;
}

// on the viewport's bar: which animation the viewport plays, and the actor's animation list (add / edit)
void ActorTab::DrawViewportClips(int a)
{
	const OrderedJson* clips = List(Body(m_ws->At(a).doc), "clips");
	const bool any = clips && !clips->empty();
	const std::string shown = m_clip >= 0 && any && m_clip < (int)clips->size() ? Str((*clips)[m_clip], "id")
		: any ? std::string("(still)") : std::string("(no animations yet)");
	ImGui::SetNextItemWidth(170);
	if (ImGui::BeginCombo("##viewport_clip", shown.c_str(), ImGuiComboFlags_HeightLarge))
	{
		if (any && ImGui::Selectable("(still)", m_clip < 0)) m_clip = kNoClip;
		for (int i = 0; any && i < (int)clips->size(); ++i)
			if (ImGui::Selectable(Title((*clips)[i]).c_str(), i == m_clip)) m_clip = i;
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::SmallButton("+ Add")) OpenEntry("clips", -1);
	ImGui::SameLine();
	if (ImGui::SmallButton("Import FBX...")) ImportFbx(a);
	ImGui::SameLine();
	ImGui::Checkbox("In place", &m_importInPlace);
	if (ImGui::IsItemHovered()) ImGui::SetTooltip("Imported clips lose their root motion: the hips keep their height, not their travel");
	ImGui::SameLine();
	ImGui::BeginDisabled(m_clip < 0);
	if (ImGui::SmallButton("Edit")) OpenEntry("clips", m_clip);
	ImGui::EndDisabled();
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

void ActorTab::DrawStats(int actorIndex)
{
	const OrderedJson* list = List(m_ws->At(actorIndex).doc, "stats");
	EditorStyle::BeginCard("##card_stats");
	SectionStart(Section::Stats, "Stats");
	EditorStyle::Hint("Every number this actor has (HP, move speed ...): effects change them for a while, rules read them.");
	if (ImGui::BeginTable("##stats", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH))
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Starts at", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Unit", ImGuiTableColumnFlags_WidthFixed, 60);
		ImGui::TableSetupColumn("Range", ImGuiTableColumnFlags_WidthFixed, 110);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TableHeadersRow();
		ImGui::PopFont();
		for (int row = 0; list && row < (int)list->size(); ++row)
		{
			const OrderedJson& stat = (*list)[row];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::PushID(row);
			if (ImGui::Selectable(Str(stat, "name").c_str(), m_statRow == row, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_statRow = row;
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) OpenEntry("stats", row);
			}
			ImGui::PopID();
			const std::string unit = Str(stat, "unit");
			ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(Shown(Num(stat, "default", 0)).c_str());
			ImGui::TableSetColumnIndex(2); ImGui::TextDisabled("%s", unit.empty() ? "-" : unit.c_str());
			ImGui::TableSetColumnIndex(3); ImGui::TextDisabled("%s to %s", Shown(Num(stat, "min", 0)).c_str(), Shown(Num(stat, "max", 0)).c_str());
		}
		ImGui::EndTable();
	}
	if (EditorStyle::QuietButton("+ Add entry##stat")) OpenEntry("stats", -1);
	ImGui::SameLine();
	ImGui::BeginDisabled(m_statRow < 0);
	if (EditorStyle::QuietButton("Edit entry##stat")) OpenEntry("stats", m_statRow);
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
					changes += Str(m, "stat") + (op == "add" ? " +" + amount : op == "multiply" ? " x" + amount : " x(1 + " + amount + " per stack)");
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
	const OrderedJson* list = List(Body(m_ws->At(a).doc), "colliders");
	EditorStyle::BeginCard("##card_colliders");
	SectionStart(Section::Colliders, "Colliders");
	EditorStyle::Hint("Shapes that follow the body: where this actor gets hit, and what it hits with. Shown in the viewport.");
	if (ImGui::BeginTable("##colliders", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH))
	{
		ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Does", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Follows", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Shape", ImGuiTableColumnFlags_WidthFixed, 64);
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
			const bool on = !e.contains("enabled") || e["enabled"] != false;
			if (ImGui::Selectable((Title(e) + (on ? "" : "  (off)")).c_str(), m_colliderRow == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_colliderRow = i;
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) OpenEntry("colliders", i);
			}
			ImGui::PopID();
			const std::string role = Str(e, "role");
			ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(role == "attack" ? "Hits" : role == "counter" ? "Gets hit by counters" : "Gets hit");
			const bool onLimb = e.contains("limb");
			const std::string between = Between(e, 0).empty() ? std::string() : NoRigPrefix(Between(e, 0)) + " + " + NoRigPrefix(Between(e, 1));
			const std::string follows = onLimb ? NoRigPrefix(FieldText(e, "limb.from")) + " > " + NoRigPrefix(FieldText(e, "limb.joint")) :
				!between.empty() ? "between " + between : NoRigPrefix(Str(e, "bone"));
			ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(follows.c_str());
			const bool capsule = Str(e, "shape") != "sphere";
			ImGui::TableSetColumnIndex(3); ImGui::TextUnformatted(capsule ? "Capsule" : "Sphere");
			ImGui::TableSetColumnIndex(4);
			const double length = onLimb ? FieldNumber(e, "limb.reach", 0) - FieldNumber(e, "limb.back", 0) : 2 * Num(e, "halfHeight", 0);
			if (capsule) ImGui::TextDisabled("r %s m, length %s m", Shown(Num(e, "radius", 0)).c_str(), Shown(length).c_str());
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

void ActorTab::DrawSettings(int a)
{
	// the sections whose numbers the game reads for this body (each part's own reader checks them on load)
	static const std::pair<const char*, const char*> kSections[] = {
		{ "neckTwist", "Neck twist (its face stays on the target in a wind-up)" },
		{ "tracking", "Tracking (how fast it turns toward its target)" },
		{ "controller", "Controller (when its AI attacks)" },
		{ "holds", "Holds (counter hold, Fury hold)" },
		{ "groundSlam", "Ground slam (its event and dust ring)" },
		{ "phases", "Phases" } };
	const OrderedJson& doc = m_ws->At(a).doc;
	const OrderedJson* states = doc.contains("behavior") && doc["behavior"].contains("layers") && doc["behavior"]["layers"].is_array() &&
		!doc["behavior"]["layers"].empty() ? &doc["behavior"]["layers"][0]["states"] : nullptr;
	const bool anyTuning = states != nullptr && states->is_array() &&
		std::any_of(states->begin(), states->end(), [](const OrderedJson& state) { return state.contains("tuning") && state["tuning"].is_object(); });
	if (!anyTuning && std::none_of(std::begin(kSections), std::end(kSections), [&](const auto& section) { return doc.contains(section.first); })) return;
	EditorStyle::BeginCard("##card_settings");
	SectionStart(Section::Settings, "Settings");
	EditorStyle::Hint("Numbers its body reads when the fight loads (save, then reload the game to see them).");
	for (const auto& [key, title] : kSections)
	{
		if (!doc.contains(key) || !doc[key].is_object()) continue;
		if (!ImGui::TreeNodeEx(title, ImGuiTreeNodeFlags_DefaultOpen)) continue;
		const std::string section = key;
		JsonFields::Draw(key, doc[key], [&](const JsonFields::Path& path, const OrderedJson& value)
			{
				m_ws->Edit(a, [&](OrderedJson& d) { JsonFields::SetAt(d[section], path, value); });
			});
		ImGui::TreePop();
	}
	// each state's Task settings (its "tuning"): what the state's code reads, e.g. a run speed
	for (size_t i = 0; anyTuning && i < states->size(); ++i)
	{
		const OrderedJson& state = (*states)[i];
		if (!state.contains("tuning") || !state["tuning"].is_object() || state["tuning"].empty()) continue;
		const std::string title = Str(state, "name") + " (" + Str(state, "id") + ")  " + kTaskLabel + " " + Str(state, "task");
		ImGui::PushID((int)i);
		if (ImGui::TreeNodeEx(title.c_str(), ImGuiTreeNodeFlags_None))
		{
			JsonFields::Draw("##tuning", state["tuning"], [&](const JsonFields::Path& path, const OrderedJson& value)
				{
					m_ws->Edit(a, [&](OrderedJson& d) { JsonFields::SetAt(d["behavior"]["layers"][0]["states"][i]["tuning"], path, value); });
				});
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	EditorStyle::EndCard();
}

void ActorTab::DrawModifiers(int actorIndex, OrderedJson& entry)
{
	if (!entry.contains("modifiers") || !entry["modifiers"].is_array()) entry["modifiers"] = OrderedJson::array();
	OrderedJson& modifiers = entry["modifiers"];
	const OrderedJson* stats = List(m_ws->At(actorIndex).doc, "stats");
	static const std::pair<const char*, const char*> kOps[] = { { "add", "adds" }, { "multiply", "multiplies by" }, { "multiplyPerStack", "x (1 + amount per stack)" } };
	int removeIndex = -1;
	for (int index = 0; index < (int)modifiers.size(); ++index)
	{
		OrderedJson& modifier = modifiers[index];
		ImGui::PushID(index);
		const std::string statId = Str(modifier, "stat"), op = Str(modifier, "op");
		ImGui::SetNextItemWidth(140);
		if (ImGui::BeginCombo("##stat", statId.empty() ? "(stat)" : statId.c_str()))
		{
			for (int statIndex = 0; stats && statIndex < (int)stats->size(); ++statIndex)
			{
				const std::string id = Str((*stats)[statIndex], "id");
				if (ImGui::Selectable((Str((*stats)[statIndex], "name") + "##" + id).c_str(), id == statId)) modifier["stat"] = id;
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		const char* opLabel = "(how)";
		for (const auto& option : kOps) if (op == option.first) opLabel = option.second;
		ImGui::SetNextItemWidth(190);
		if (ImGui::BeginCombo("##op", opLabel))
		{
			for (const auto& option : kOps) if (ImGui::Selectable(option.second, op == option.first)) modifier["op"] = option.first;
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		double amount = Num(modifier, "amount", 0);
		ImGui::SetNextItemWidth(80);
		if (ImGui::InputDouble("##amount", &amount, 0.0, 0.0, "%g")) modifier["amount"] = NumberValue(amount);
		ImGui::SameLine();
		if (ImGui::SmallButton("Remove")) removeIndex = index;
		ImGui::PopID();
	}
	if (removeIndex >= 0) modifiers.erase(removeIndex);
	if (EditorStyle::QuietButton("+ Add change"))
	{
		OrderedJson modifier = OrderedJson::object();
		modifier["stat"] = stats && !stats->empty() ? Str((*stats)[0], "id") : "";
		modifier["op"] = "add";
		modifier["amount"] = 0;
		modifiers.push_back(modifier);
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
	const std::vector<std::string>& order = ActorFormat::EntryOrder(spec.key);
	for (const Field& f : spec.fields)
	{
		const bool capsule = Str(e, "shape") != "sphere";
		const bool onLimb = e.contains("limb");
		const bool between = e.contains("between");
		if (f.show == Field::Show::OnBone && (onLimb || between)) continue;
		if (f.show == Field::Show::OnBoneCapsule && (onLimb || between || !capsule)) continue;
		if (f.show == Field::Show::OnLimb && !onLimb) continue;
		if (f.show == Field::Show::Between && !between) continue;
		if (f.show == Field::Show::NotBetween && between) continue;
		ImGui::PushID(f.key);
		Label(f.label);
		const std::string key = f.key;
		// "limb.from" writes "from" inside "limb", each at its canonical place
		auto put = [&](OrderedJson v)
		{
			const size_t dot = key.find('.');
			if (dot == std::string::npos) { ActorFormat::Set(e, key, std::move(v), order); return; }
			const std::string head = key.substr(0, dot);
			if (head == "between") // a pair of bones: item 0 or 1, the other kept
			{
				OrderedJson pair = e.contains(head) && e[head].is_array() && e[head].size() == 2 ? e[head] : OrderedJson::array({ "", "" });
				pair[key.substr(dot + 1) == "1" ? 1 : 0] = std::move(v);
				ActorFormat::Set(e, head, std::move(pair), order);
				return;
			}
			OrderedJson sub = e.contains(head) && e[head].is_object() ? e[head] : OrderedJson::object();
			ActorFormat::Set(sub, key.substr(dot + 1), std::move(v), ActorFormat::EntryOrder(head));
			ActorFormat::Set(e, head, std::move(sub), order);
		};
		switch (f.kind)
		{
		case Field::Kind::Id:
			if (isNew)
			{
				char buf[96];
				strncpy_s(buf, Str(e, "id").c_str(), _TRUNCATE);
				ImGui::SetNextItemWidth(220);
				if (ImGui::InputTextWithHint("##v", spec.named ? "made from the name" : "made from the file", buf, sizeof(buf))) put(std::string(buf));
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
			strncpy_s(buf, FieldText(e, key).c_str(), _TRUNCATE);
			ImGui::SetNextItemWidth(300);
			if (ImGui::InputText("##v", buf, sizeof(buf))) put(std::string(buf));
			break;
		}
		case Field::Kind::Number:
		{
			double v = FieldNumber(e, key, 0);
			ImGui::SetNextItemWidth(140);
			if (ImGui::InputDouble("##v", &v, 0.0, 0.0, "%g")) put(NumberValue(v));
			break;
		}
		case Field::Kind::Whole:
		{
			int v = (int)FieldNumber(e, key, 0);
			ImGui::SetNextItemWidth(140);
			if (ImGui::InputInt("##v", &v)) put(v);
			break;
		}
		case Field::Kind::Choice:
		{
			const std::string current = FieldText(e, key);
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
		case Field::Kind::YesNo:
		{
			// a key a new entry does not carry is optional: "no" removes it, so the file only says what is set
			const OrderedJson* v = Find(e, key);
			const bool optional = !spec.defaults.contains(key);
			bool on = v && v->is_boolean() ? v->get<bool>() : !optional;
			if (ImGui::Checkbox("##v", &on))
			{
				if (!on && optional) e.erase(key);
				else put(on);
			}
			break;
		}
		case Field::Kind::Side:
		{
			const double side = FieldNumber(e, key, 0);
			const char* shown = side < 0 ? "Left" : side > 0 ? "Right" : "Neither";
			ImGui::SetNextItemWidth(160);
			if (ImGui::BeginCombo("##v", shown))
			{
				if (ImGui::Selectable("Neither", side == 0)) e.erase(key);
				if (ImGui::Selectable("Left", side < 0)) put(-1);
				if (ImGui::Selectable("Right", side > 0)) put(1);
				ImGui::EndCombo();
			}
			break;
		}
		case Field::Kind::Placement:
		{
			ImGui::SetNextItemWidth(300);
			const char* kOnBone = "On a bone";
			const char* kOnLimb = "Along a limb (past a joint)";
			const char* kBetween = "Between two bones (a sphere)";
			if (ImGui::BeginCombo("##v", onLimb ? kOnLimb : between ? kBetween : kOnBone))
			{
				// the bone it is on now, to carry into the new placement
				const std::string bone = onLimb ? FieldText(e, "limb.joint") : between ? Between(e, 0) : Str(e, "bone");
				if (ImGui::Selectable(kOnBone, !onLimb && !between) && (onLimb || between))
				{
					e.erase("limb");
					e.erase("between");
					ActorFormat::Set(e, "bone", bone, order);
					if (capsule) ActorFormat::Set(e, "halfHeight", 0.3, order);
				}
				if (ImGui::Selectable(kOnLimb, onLimb) && !onLimb)
				{
					// the game reads a limb capsule from the limb's bones only: the bone keys go
					for (const char* k : { "bone", "halfHeight", "offset", "between" }) e.erase(std::string(k));
					ActorFormat::Set(e, "shape", "capsule", order);
					ActorFormat::Set(e, "limb", OrderedJson{ { "from", bone }, { "joint", bone }, { "reach", 0.2 }, { "back", 0 } }, order);
				}
				if (ImGui::Selectable(kBetween, between) && !between)
				{
					// the game reads only the two bones (and the radius) of a between sphere
					for (const char* k : { "bone", "halfHeight", "offset", "limb" }) e.erase(std::string(k));
					ActorFormat::Set(e, "shape", "sphere", order);
					ActorFormat::Set(e, "between", OrderedJson::array({ bone, bone }), order);
				}
				ImGui::EndCombo();
			}
			break;
		}
		case Field::Kind::Bone:
		case Field::Kind::Clip:
		{
			const std::vector<std::string>& options = f.kind == Field::Kind::Bone ? m_bones : m_clips;
			const std::string current = FieldText(e, key);
			ImGui::SetNextItemWidth(360);
			if (ImGui::BeginCombo("##v", current.empty() ? "(pick one)" : current.c_str(), ImGuiComboFlags_HeightLarge))
			{
				for (const std::string& o : options)
					if (ImGui::Selectable(o.c_str(), o == current))
					{
						put(o);
						// a new clip's ID is made from its file until the designer types one
						if (f.kind == Field::Kind::Clip && isNew) ActorFormat::Set(e, "id", ShortName(o), order);
					}
				ImGui::EndCombo();
			}
			if (f.kind == Field::Kind::Bone && options.empty()) { ImGui::SameLine(); EditorStyle::Hint("select a model first"); }
			break;
		}
		case Field::Kind::Offset:
		{
			double v[3] = { 0, 0, 0 };
			if (const OrderedJson* o = Find(e, key); o && o->is_array())
				for (int k = 0; k < 3 && k < (int)o->size(); ++k) v[k] = (*o)[k].is_number() ? (*o)[k].get<double>() : 0.0;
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
	const OrderedJson* entries = Entries(m_ws->At(a).doc, spec);
	if (EditorStyle::AccentButton(isNew ? "Add" : "Apply", ImVec2(110, 0)))
	{
		std::vector<std::string> taken;
		for (int i = 0; entries && i < (int)entries->size(); ++i) if (i != m_entry.index) taken.push_back(Str((*entries)[i], "id"));
		if (spec.named && Str(e, "name").empty()) m_entry.error = "Give it a name.";
		else if (!spec.named && Str(e, "id").empty()) m_entry.error = "Give it an ID.";
		else
		{
			if (isNew && Str(e, "id").empty()) ActorFormat::Set(e, "id", ActorWorkspace::MakeId(Str(e, "name"), taken), order);
			if (std::find(taken.begin(), taken.end(), Str(e, "id")) != taken.end()) m_entry.error = "The ID \"" + Str(e, "id") + "\" is already used in this list.";
			else
			{
				const std::string key = spec.key;
				const int index = m_entry.index;
				const OrderedJson value = e;
				EditList(a, spec, [&](OrderedJson& list)
					{
						if (index < 0) list.push_back(value);
						else list[index] = value;
					});
				if (index < 0)
				{
					const int last = (int)Entries(m_ws->At(a).doc, spec)->size() - 1;
					if (key == "clips") m_clip = last;
					if (key == "stats") m_statRow = last;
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
			const int index = m_entry.index;
			EditList(a, spec, [&](OrderedJson& list) { if (index < (int)list.size()) list.erase(index); });
			m_statRow = m_effectRow = m_colliderRow = -1;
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
	const OrderedJson& body = Body(m_ws->At(a).doc);
	const std::string file = Str(body, "model");
	if (file != m_bonesOf) { m_bones = ModelPreview::Bones(file); m_bonesOf = file; }
	m_preview->SetModel(file, Str(body, "materials"), (float)Num(body, "scale", 1.0));
	const OrderedJson* clips = List(body, "clips");
	m_preview->SetClip(clips && m_clip >= 0 && m_clip < (int)clips->size() ? Str((*clips)[m_clip], "file") : std::string());
	std::vector<ModelPreview::ColliderShape> shapes;
	if (const OrderedJson* list = List(body, "colliders"))
		for (int i = 0; i < (int)list->size(); ++i)
		{
			// the open entry window shows its live values: the shape moves while the designer types
			const bool live = m_entry.open && m_entry.list == "colliders" && m_entry.index == i;
			const OrderedJson& e = live ? m_entry.entry : (*list)[i];
			ModelPreview::ColliderShape s;
			s.capsule = Str(e, "shape") != "sphere";
			s.radius = (float)Num(e, "radius", 0.1);
			s.onLimb = e.contains("limb");
			if (s.onLimb)
			{
				s.bone = FieldText(e, "limb.from");
				s.joint = FieldText(e, "limb.joint");
				s.reach = (float)FieldNumber(e, "limb.reach", 0.0);
				s.back = (float)FieldNumber(e, "limb.back", 0.0);
			}
			else if (!Between(e, 0).empty())
			{
				s.bone = Between(e, 0);
				s.bone2 = Between(e, 1);
			}
			else
			{
				s.bone = Str(e, "bone");
				s.halfHeight = (float)Num(e, "halfHeight", 0.0);
				const OrderedJson* o = Find(e, "offset");
				if (o && o->is_array() && o->size() == 3 && (*o)[0].is_number() && (*o)[1].is_number() && (*o)[2].is_number())
					s.offset = { (*o)[0].get<float>(), (*o)[1].get<float>(), (*o)[2].get<float>() };
			}
			s.attack = Str(e, "role") == "attack";
			s.enabled = !e.contains("enabled") || e["enabled"] != false;
			s.selected = i == m_colliderRow;
			shapes.push_back(s);
		}
	m_preview->SetColliders(std::move(shapes));
}

void ActorTab::ImportFbx(int a)
{
	std::string fbx;
	if (!FbxImport::PickFbx(fbx)) return;
	const std::string actorId = m_ws->At(a).Id();
	const std::string anim = FbxImport::AnimPathFor(actorId, fbx);
	std::string message;
	if (!FbxImport::ConvertAnimation(fbx, anim, m_importInPlace, message))
	{
		m_importMessage = "Import failed: " + message;
		return;
	}
	// a clip id the actor does not use yet (the file name; _2, _3 ... when taken)
	const OrderedJson* clips = List(Body(m_ws->At(a).doc), "clips");
	const std::string base = FbxImport::ClipIdFor(fbx);
	std::string id = base;
	for (int n = 2; ClipIndex(a, id) >= 0; ++n) id = base + "_" + std::to_string(n);
	bool known = false; // the same file imported again: its clip entry is already there, only the .anim was rewritten
	for (int i = 0; clips && i < (int)clips->size(); ++i) if (Str((*clips)[i], "file") == anim) { known = true; m_clip = i; }
	if (!known)
	{
		const OrderedJson entry{ { "id", id }, { "file", anim } };
		EditList(a, Spec("clips"), [&](OrderedJson& list) { list.push_back(entry); });
		m_clip = (int)List(Body(m_ws->At(a).doc), "clips")->size() - 1;
	}
	RescanAssets(); // the new .anim shows in the animation pickers too
	m_importMessage = known ? "Re-imported \"" + id + "\"" : "Imported \"" + id + "\" (Save to keep it)";
}
