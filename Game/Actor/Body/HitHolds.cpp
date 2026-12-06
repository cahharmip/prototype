#include "HitHolds.h"
#include "../../../Engine/Component/BaseCollider.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Data/DataProblems.h"
#include "../../Data/DataReader.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <fstream>
#include <sstream>

void HitHolds::Read(const std::string& actorFile)
{
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("holds")) return;
	DataProblems problems;
	{
		DataReader section(root["holds"], "holds", problems);
		section.Whole("counterMaxFrames", m_tuning.counterMaxFrames, 1, 3600);
		section.Whole("furyFreezeFrames", m_tuning.furyFreezeFrames, 1, 60);
	}
	problems.Log(actorFile + " (holds)");
}

void HitHolds::StartCounterHold(TimelinePlaylist& playlist)
{
	m_counterHeld = true;
	m_counterHeldFrames = 0;
	playlist.Freeze(m_tuning.counterMaxFrames + kCounterFreezeMargin);
}

bool HitHolds::ReleaseCounterHold(TimelinePlaylist& playlist)
{
	if (!m_counterHeld) return false;
	m_counterHeld = false;
	playlist.Unfreeze();
	return true;
}

void HitHolds::HoldForFury(TimelinePlaylist& playlist)
{
	m_furyHeld = true;
	playlist.Freeze(m_tuning.furyFreezeFrames);
}

void HitHolds::ReleaseFuryHold(TimelinePlaylist& playlist)
{
	if (!m_furyHeld) return;
	m_furyHeld = false;
	playlist.Unfreeze();
}

bool HitHolds::AfterUpdate(TimelinePlaylist& playlist, const std::vector<BaseCollider*>& attackBoxes, bool reacting)
{
	if (m_furyHeld)
	{
		if (!reacting && !playlist.IsFrozen()) playlist.Freeze(m_tuning.furyFreezeFrames);
		for (BaseCollider* box : attackBoxes) box->SetEnable(false);
	}
	if (!m_counterHeld) return false;
	for (BaseCollider* box : attackBoxes) box->SetEnable(false);
	return ++m_counterHeldFrames >= m_tuning.counterMaxFrames;
}

bool HitHolds::HitStopped(const TimelinePlaylist& playlist) const
{
	return playlist.IsFrozen() && !m_furyHeld && !m_counterHeld;
}
