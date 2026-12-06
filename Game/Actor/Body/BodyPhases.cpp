#include "BodyPhases.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Data/DataProblems.h"
#include "../../Data/DataReader.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

void BodyPhases::Read(const std::string& actorFile)
{
	m_count = 1;
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("phases")) return;
	DataProblems problems;
	{
		DataReader section(root["phases"], "phases", problems);
		section.Number("breakHoldFrame", m_breakHoldFrame, 0.0f, 600.0f);
		int listed = 0;
		for (DataReader& phase : section.Items("list"))
		{
			std::string id, name;
			phase.Text("id", id);
			phase.Text("name", name);
			++listed;
		}
		if (listed == 0) problems.Warn("phases.list has no phase: read as one");
		m_count = (std::max)(1, listed);
	}
	problems.Log(actorFile + " (phases)");
}

void BodyPhases::EnterBreak(TimelinePlaylist& playlist, const std::string& timeline) const
{
	playlist.Play(timeline, true);
}

void BodyPhases::HoldBreakPose(TimelinePlaylist& playlist, const std::string& timeline) const
{
	if (playlist.IsCurrent(timeline) && !playlist.IsFrozen() && playlist.CurrentFrame() >= m_breakHoldFrame)
		playlist.Freeze(kHeldForever);
}

void BodyPhases::PlayCutsceneClip(TimelinePlaylist& playlist, const std::string& timeline, bool letGo) const
{
	if (letGo) playlist.Unfreeze();
	playlist.Play(timeline, true);
}

void BodyPhases::StartNext(TimelinePlaylist& playlist)
{
	++m_phase;
	playlist.Unfreeze();
}
