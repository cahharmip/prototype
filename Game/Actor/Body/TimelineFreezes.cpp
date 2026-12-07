#include "TimelineFreezes.h"
#include "../../../Engine/Component/BaseCollider.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Data/DataProblems.h"
#include "../../Data/DataReader.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <fstream>
#include <sstream>

void TimelineFreezes::Read(const std::string& actorFile)
{
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("freezes")) return;
	DataProblems problems;
	{
		DataReader section(root["freezes"], "freezes", problems);
		section.Whole("counterMaxFrames", m_tuning.counterMaxFrames, 1, 3600);
		section.Whole("furyFreezeFrames", m_tuning.furyFreezeFrames, 1, 60);
	}
	problems.Log(actorFile + " (holds)");
}

void TimelineFreezes::StartCounterFreeze(TimelinePlaylist& playlist)
{
	m_counterFrozen = true;
	m_counterFrozenFrames = 0;
	playlist.Freeze(m_tuning.counterMaxFrames + kCounterFreezeMargin);
}

bool TimelineFreezes::EndCounterFreeze(TimelinePlaylist& playlist)
{
	if (!m_counterFrozen) return false;
	m_counterFrozen = false;
	playlist.Unfreeze();
	return true;
}

void TimelineFreezes::FreezeForFury(TimelinePlaylist& playlist)
{
	m_furyFrozen = true;
	playlist.Freeze(m_tuning.furyFreezeFrames);
}

void TimelineFreezes::EndFuryFreeze(TimelinePlaylist& playlist)
{
	if (!m_furyFrozen) return;
	m_furyFrozen = false;
	playlist.Unfreeze();
}

bool TimelineFreezes::AfterUpdate(TimelinePlaylist& playlist, const std::vector<BaseCollider*>& attackBoxes, bool getsTimeUnderFury)
{
	if (m_furyFrozen)
	{
		if (!getsTimeUnderFury && !playlist.IsFrozen()) playlist.Freeze(m_tuning.furyFreezeFrames);
		for (BaseCollider* box : attackBoxes) box->SetEnable(false);
	}
	if (!m_counterFrozen) return false;
	for (BaseCollider* box : attackBoxes) box->SetEnable(false);
	return ++m_counterFrozenFrames >= m_tuning.counterMaxFrames;
}

bool TimelineFreezes::HitStopped(const TimelinePlaylist& playlist) const
{
	return playlist.IsFrozen() && !m_furyFrozen && !m_counterFrozen;
}
