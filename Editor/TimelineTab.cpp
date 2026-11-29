#include "TimelineTab.h"
#include "EditorStyle.h"
#include "../Game/Timeline/EnemyAttackFiles.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace
{
	constexpr float kListWidth = 320.0f;   // the attack list on the left; the lanes take the rest
	constexpr float kPanelGap = 1.0f;
	constexpr float kLabelWidth = 250.0f;  // the lane names column
	constexpr float kRulerHeight = 30.0f;
	constexpr float kLaneHeight = 30.0f;
	constexpr float kSectionHeight = 30.0f;
	constexpr float kBarInset = 4.0f;      // a bar's gap to its lane's edges
	constexpr float kRounding = 4.0f;
	constexpr float kMinLabelSpacing = 46.0f; // pixels between two ruler numbers
	constexpr float kMinTextWidth = 24.0f;    // a bar narrower than this shows no name (only its tooltip)
	constexpr float kBarAlpha = 0.88f;
	constexpr float kFadeAlpha = 0.42f;    // the part of a clip that crossfades in from the one before it
	constexpr float kHoverLineAlpha = 0.45f;

	// one colour per kind of lane, from the editor palette, so a lane's kind reads before its name
	const ImVec4& ColourOf(TimelineFile::Kind kind)
	{
		switch (kind)
		{
		case TimelineFile::Kind::Hitbox: return EditorStyle::kChipMode; // not the error red: a hitbox is not a problem
		case TimelineFile::Kind::Tracking: return EditorStyle::kChipAttribute;
		default: return EditorStyle::kChipEffect;
		}
	}
	const ImVec4& kClipColour = EditorStyle::kAccent;
	const ImVec4& kAddedColour = EditorStyle::kWarn; // windows the game adds at load, not written in the file

	struct Bar
	{
		int start = 0, end = 0; // [start, end) timeline frames
		int fadeEnd = -1;       // a clip: [start, fadeEnd) crossfades in (-1 = none)
		ImVec4 colour;
		std::string text;       // inside the bar, when it fits
		std::string tip;
	};
	struct Row
	{
		std::string label, sub; // sub: muted, after the label
		bool section = false;   // a heading row, no lane
		std::vector<Bar> bars;
	};

	std::string Frames(int s, int e)
	{
		return "frames " + std::to_string(s) + "-" + std::to_string(e) + " (" + std::to_string(e - s) + " f)";
	}
	std::string Speed(float x) { char b[32]; snprintf(b, sizeof(b), "x%g", x); return b; }

	std::vector<Row> RowsOf(const TimelineTab::Entry& e, const EnemyAttackSlowdown::Plan& slow)
	{
		const TimelineFile::Doc& d = e.doc;
		std::vector<Row> rows;
		rows.push_back({ "Animation", "clips in a row", true, {} });
		std::vector<TimelineFile::Clip> clips = d.clips;
		std::stable_sort(clips.begin(), clips.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
		for (size_t i = 0; i < clips.size(); ++i)
		{
			const TimelineFile::Clip& c = clips[i];
			Bar bar{ c.start, c.End(), -1, kClipColour, c.clip, "" };
			bar.tip = c.clip + "\n" + Frames(c.start, c.End()) + " = clip frames " + std::to_string(c.clipIn) + "-" + std::to_string(c.clipOut);
			if (i > 0 && clips[i - 1].End() > c.start)
			{
				bar.fadeEnd = (std::min)(clips[i - 1].End(), c.End());
				bar.tip += "\ncrossfades in from " + clips[i - 1].clip + " over " + Frames(c.start, bar.fadeEnd);
			}
			rows.push_back({ "clip " + std::to_string(i + 1), "", false, { bar } });
		}

		rows.push_back({ "Tracks", "in the file", true, {} });
		for (const TimelineFile::Track& t : d.tracks)
		{
			Bar bar{ t.start, t.end, -1, ColourOf(t.kind), "", "" };
			std::string sub;
			if (t.kind == TimelineFile::Kind::Hitbox)
			{
				sub = t.hitbox + (t.swipe ? ", swipe" : "");
				bar.text = "hit";
				bar.tip = "hitbox \"" + t.hitbox + "\" is on, " + Frames(t.start, t.end) + (t.swipe ? "\nthe swipe clip: no slow wind-up" : "");
			}
			else if (t.kind == TimelineFile::Kind::Tracking)
			{
				sub = t.tracking;
				bar.text = "track";
				bar.tip = "turns + slides toward the player (" + t.tracking + "), " + Frames(t.start, t.end);
			}
			else
			{
				sub = "play speed " + Speed(t.speed);
				bar.text = Speed(t.speed);
				bar.tip = "plays " + Speed(t.speed) + ", " + Frames(t.start, t.end);
			}
			if (!t.note.empty()) bar.tip += "\n" + t.note;
			rows.push_back({ t.id, sub, false, { bar } });
		}

		rows.push_back({ "Added when the game loads", "", true, {} });
		Row added{ "slow wind-ups", "enemy_attacks.json", false, {} };
		for (const EnemyAttackSlowdown::Placed& p : slow.windows)
		{
			if (p.attack->timeline != e.name) continue;
			added.bars.push_back({ p.window.start, p.window.end, -1, kAddedColour, Speed(p.window.speed),
				"slow wind-up before hit \"" + p.hit + "\": " + Frames(p.window.start, p.window.end) + " at " + Speed(p.window.speed) + p.note });
		}
		rows.push_back(added);
		return rows;
	}

	int RulerStep(float pixelsPerFrame)
	{
		for (int step : { 1, 2, 5, 10, 20, 25, 50, 100, 200, 500 })
			if (step * pixelsPerFrame >= kMinLabelSpacing) return step;
		return 1000;
	}
}

void TimelineTab::Reload()
{
	const std::string keep = Selected() != nullptr ? Selected()->name : "";
	m_entries.clear();
	const TimelineFile::Offer offer = EnemyAttackFiles::OfferFromFiles();
	for (const char* name : EnemyAttackFiles::kNames)
	{
		Entry e{ name, EnemyAttackFiles::PathOf(name), {}, {} };
		TimelineFile::Check(e.path, offer, e.doc, e.problems);
		m_entries.push_back(e);
	}
	// the slow wind-ups, placed by the game's own rule from the files' hitbox and play-speed windows
	m_attacks.clear();
	std::vector<std::vector<EnemyAttackSlowdown::Window>> own;
	for (const Entry& e : m_entries)
	{
		const bool refused = !e.problems.empty();
		m_attacks.push_back({ e.name, nullptr, refused ? std::vector<EnemyAttackSlowdown::Hit>{} : EnemyAttackFiles::HitsOf(e.doc), refused });
		std::vector<EnemyAttackSlowdown::Window> windows;
		if (!refused)
			for (const TimelineFile::Track& t : e.doc.tracks)
				if (t.kind == TimelineFile::Kind::PlaySpeed) windows.push_back({ t.start, t.end, t.speed });
		own.push_back(windows);
	}
	m_slow = EnemyAttackSlowdown::Place(EnemyAttackSlowdown::kPath, m_attacks, own);
	m_selected = 0;
	if (!keep.empty()) Select(keep);
}

void TimelineTab::Select(const std::string& name)
{
	for (size_t i = 0; i < m_entries.size(); ++i)
		if (m_entries[i].name == name) m_selected = (int)i;
}

const TimelineTab::Entry* TimelineTab::Selected() const
{
	return m_selected >= 0 && m_selected < (int)m_entries.size() ? &m_entries[m_selected] : nullptr;
}

int TimelineTab::SlowWindowCount(const std::string& name) const
{
	int n = 0;
	for (const EnemyAttackSlowdown::Placed& p : m_slow.windows) n += p.attack->timeline == name ? 1 : 0;
	return n;
}

void TimelineTab::Draw(ImVec2 origin, ImVec2 size)
{
	EditorStyle::Hairlines(origin, ImVec2(origin.x + size.x, origin.y + size.y));
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

	ImGui::SetNextWindowPos(origin);
	ImGui::SetNextWindowSize(ImVec2(kListWidth, size.y));
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kPanel);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
	ImGui::Begin("##timeline_list", nullptr, flags);
	DrawList(ImGui::GetContentRegionAvail());
	ImGui::End();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();

	const ImVec2 bodyPos(origin.x + kListWidth + kPanelGap, origin.y);
	const ImVec2 bodySize(size.x - kListWidth - kPanelGap, size.y);
	ImGui::SetNextWindowPos(bodyPos);
	ImGui::SetNextWindowSize(bodySize);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 16));
	ImGui::Begin("##timeline_body", nullptr, flags);
	if (const Entry* e = Selected()) DrawTimeline(*e, ImGui::GetContentRegionAvail());
	else EditorStyle::Hint("No timeline files found.");
	ImGui::End();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void TimelineTab::DrawList(ImVec2 size)
{
	EditorStyle::SectionTitle("Enemy attacks");
	ImGui::Dummy(ImVec2(0, 4));
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		const Entry& e = m_entries[i];
		ImGui::PushID((int)i);
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float rowH = ImGui::GetTextLineHeight() * 2.0f + 12.0f;
		if (ImGui::Selectable("##entry", m_selected == (int)i, ImGuiSelectableFlags_AllowOverlap, ImVec2(0, rowH))) m_selected = (int)i;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const std::string title = e.problems.empty() ? e.doc.displayName : e.name;
		dl->AddText(ImVec2(p.x + 8, p.y + 5), ImGui::GetColorU32(EditorStyle::kText), title.c_str());
		const int slow = SlowWindowCount(e.name);
		const std::string sub = e.problems.empty() ? e.name + EnemyAttackFiles::kExtension + ", " + std::to_string(e.doc.length) + " f" +
			(slow > 0 ? ", " + std::to_string(slow) + " slow" : "")
			: "refused (" + std::to_string(e.problems.size()) + " problems)";
		dl->AddText(ImVec2(p.x + 8, p.y + 7 + ImGui::GetTextLineHeight()),
			ImGui::GetColorU32(e.problems.empty() ? EditorStyle::kTextMuted : EditorStyle::kBad), sub.c_str());
		ImGui::PopID();
	}
	ImGui::Dummy(ImVec2(0, 8));
	if (EditorStyle::QuietButton("Reload files")) Reload();
	ImGui::Dummy(ImVec2(0, 4));
	EditorStyle::Hint("Read-only for now: change a .timeline file in a text editor, then press Reload files. The game reads the same files when it starts.");
}

void TimelineTab::DrawTimeline(const Entry& e, ImVec2 size)
{
	ImGui::PushFont(EditorStyle::GetFonts().title);
	ImGui::TextUnformatted(e.problems.empty() ? e.doc.displayName.c_str() : e.name.c_str());
	ImGui::PopFont();
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	if (e.problems.empty())
		ImGui::Text("%s    %d frames (60 Hz timeline frames)    %s", e.path.c_str(), e.doc.length, e.doc.loop ? "loops" : "plays once");
	else ImGui::TextUnformatted(e.path.c_str());
	ImGui::PopStyleColor();
	ImGui::Dummy(ImVec2(0, 6));

	if (!e.problems.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kRefusedCard);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
		ImGui::BeginChild("##refused", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::PushFont(EditorStyle::GetFonts().heading);
		ImGui::TextColored(EditorStyle::kBad, "This timeline file is refused (%d problem%s)", (int)e.problems.size(), e.problems.size() == 1 ? "" : "s");
		ImGui::PopFont();
		EditorStyle::Hint("The game refuses it too and skips this attack. Fix the file, then press Reload files.");
		ImGui::Separator();
		for (const std::string& p : e.problems) ImGui::BulletText("%s", p.c_str());
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
		return;
	}
	if (!m_slow.problems.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kWarningCard);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
		ImGui::BeginChild("##slow_refused", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::TextColored(EditorStyle::kWarn, "%s is refused, so no attack gets a slow wind-up:", EnemyAttackSlowdown::kPath);
		for (const std::string& p : m_slow.problems) ImGui::BulletText("%s", p.c_str());
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
		ImGui::Dummy(ImVec2(0, 4));
	}

	EditorStyle::BeginCard("##lanes");
	DrawLanes(e);
	EditorStyle::EndCard();

	// the legend: a lane's colour is its kind
	auto key = [](const char* text, const ImVec4& colour)
	{
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float h = ImGui::GetTextLineHeight();
		ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 3), ImVec2(p.x + 22, p.y + h - 3),
			ImGui::GetColorU32(EditorStyle::WithAlpha(colour, kBarAlpha)), kRounding);
		ImGui::Dummy(ImVec2(28, h));
		ImGui::SameLine(0, 0);
		ImGui::TextUnformatted(text);
		ImGui::SameLine(0, 22);
	};
	key("clip", kClipColour);
	key("hitbox on", ColourOf(TimelineFile::Kind::Hitbox));
	key("tracking", ColourOf(TimelineFile::Kind::Tracking));
	key("play speed", ColourOf(TimelineFile::Kind::PlaySpeed));
	key("added at load", kAddedColour);
	ImGui::NewLine();
	ImGui::Dummy(ImVec2(0, 4));
	EditorStyle::Hint("Frames are 60 Hz timeline frames, [start, end). A play-speed window and the slow wind-ups change how long a "
		"frame lasts in the game, never which frame a window opens on. The Director's beats (attack started, hit wind-up, "
		"hit active, impact) are posted at each hitbox's frames; enemy_attack_events.json names the impacts.");
}

void TimelineTab::DrawLanes(const Entry& e)
{
	const int length = (std::max)(e.doc.length, 1);
	const std::vector<Row> rows = RowsOf(e, m_slow);
	ImDrawList* dl = ImGui::GetWindowDrawList();
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const float width = ImGui::GetContentRegionAvail().x;
	const float x0 = origin.x + kLabelWidth;
	const float laneW = (std::max)(width - kLabelWidth - 6.0f, 60.0f);
	const float ppf = laneW / (float)length;
	auto X = [&](float frame) { return x0 + frame * ppf; };
	float height = kRulerHeight;
	for (const Row& r : rows) height += r.section ? kSectionHeight : kLaneHeight;
	const float lineH = ImGui::GetTextLineHeight();
	ImFont* heading = EditorStyle::GetFonts().heading != nullptr ? EditorStyle::GetFonts().heading : ImGui::GetFont();

	// ruler: a number every `step` frames, a small tick every step / 5 when there is room
	const int step = RulerStep(ppf);
	const int minor = step >= 5 && step / 5 * ppf >= 6.0f ? step / 5 : step;
	const ImU32 lineCol = ImGui::GetColorU32(EditorStyle::kLine);
	const ImU32 textMuted = ImGui::GetColorU32(EditorStyle::kTextMuted);
	for (int f = 0; f <= length; f += minor)
	{
		const bool major = f % step == 0;
		dl->AddLine(ImVec2(X((float)f), origin.y + kRulerHeight - (major ? 9.0f : 5.0f)), ImVec2(X((float)f), origin.y + kRulerHeight), lineCol);
		if (major)
		{
			const std::string n = std::to_string(f);
			dl->AddText(ImVec2(X((float)f) - ImGui::CalcTextSize(n.c_str()).x * 0.5f, origin.y + 2), textMuted, n.c_str());
			// a faint guide down through the lanes, so a window's frame can be read off the ruler
			dl->AddLine(ImVec2(X((float)f), origin.y + kRulerHeight), ImVec2(X((float)f), origin.y + height),
				ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kLine, 0.45f)));
		}
	}
	dl->AddLine(ImVec2(x0, origin.y + kRulerHeight), ImVec2(x0 + laneW, origin.y + kRulerHeight), lineCol);
	dl->AddText(ImVec2(origin.x, origin.y + 2), textMuted, "frame");

	std::string tip;
	float y = origin.y + kRulerHeight;
	for (size_t i = 0; i < rows.size(); ++i)
	{
		const Row& r = rows[i];
		const float h = r.section ? kSectionHeight : kLaneHeight;
		if (r.section)
		{
			dl->AddText(heading, EditorStyle::kHeadingSize, ImVec2(origin.x, y + h - lineH - 4),
				ImGui::GetColorU32(EditorStyle::kText), r.label.c_str());
			if (!r.sub.empty())
			{
				const float w = heading->CalcTextSizeA(EditorStyle::kHeadingSize, FLT_MAX, 0.0f, r.label.c_str()).x;
				dl->AddText(ImVec2(origin.x + w + 10, y + h - lineH - 3), textMuted, r.sub.c_str());
			}
			y += h;
			continue;
		}
		if (i % 2 == 0) dl->AddRectFilled(ImVec2(origin.x, y), ImVec2(x0 + laneW, y + h), ImGui::GetColorU32(EditorStyle::kRowAlt));
		dl->AddText(ImVec2(origin.x + 12, y + (h - lineH) * 0.5f), ImGui::GetColorU32(EditorStyle::kText), r.label.c_str());
		if (!r.sub.empty())
		{
			const float w = ImGui::CalcTextSize(r.label.c_str()).x;
			dl->PushClipRect(ImVec2(origin.x, y), ImVec2(x0 - 6, y + h), true);
			dl->AddText(ImVec2(origin.x + 12 + w + 8, y + (h - lineH) * 0.5f), textMuted, r.sub.c_str());
			dl->PopClipRect();
		}
		for (const Bar& b : r.bars)
		{
			const ImVec2 a(X((float)b.start), y + kBarInset), c(X((float)b.end), y + h - kBarInset);
			dl->AddRectFilled(a, c, ImGui::GetColorU32(EditorStyle::WithAlpha(b.colour, kBarAlpha)), kRounding);
			if (b.fadeEnd > b.start)
				dl->AddRectFilled(a, ImVec2(X((float)b.fadeEnd), c.y), ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kPanelRaised, 1.0f - kFadeAlpha)), kRounding);
			// the name starts on the solid part (after a crossfade) and is cut at the bar's end, so a short clip still
			// shows the start of its name; the tooltip has all of it
			const float solid = b.fadeEnd > b.start ? X((float)b.fadeEnd) : a.x;
			if (!b.text.empty() && c.x - solid > kMinTextWidth)
			{
				dl->PushClipRect(ImVec2(solid, a.y), ImVec2(c.x - 4, c.y), true);
				dl->AddText(ImVec2(solid + 6, y + (h - lineH) * 0.5f), ImGui::GetColorU32(EditorStyle::kOnFill), b.text.c_str());
				dl->PopClipRect();
			}
			if (ImGui::IsMouseHoveringRect(a, c)) tip = r.label + ": " + b.tip;
		}
		y += h;
	}

	// the frame under the mouse
	const ImVec2 m = ImGui::GetIO().MousePos;
	if (m.x >= x0 && m.x <= x0 + laneW && m.y >= origin.y && m.y <= origin.y + height)
	{
		const int f = (std::min)((int)((m.x - x0) / ppf), length - 1);
		dl->AddLine(ImVec2(X((float)f), origin.y), ImVec2(X((float)f), origin.y + height),
			ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kAccent, kHoverLineAlpha)), 2.0f);
		ImGui::SetTooltip("frame %d%s%s", f, tip.empty() ? "" : "\n", tip.c_str());
	}
	ImGui::Dummy(ImVec2(width, height));
}
