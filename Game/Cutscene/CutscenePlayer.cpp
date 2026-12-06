#include "CutscenePlayer.h"
#include "CutsceneBars.h"
#include "../../Engine/pch.h"
#include "../Data/DataFile.h"
#include "../Data/DataReader.h"
#include "../Actor/Body/ActorBody.h"
#include <algorithm>
#include <filesystem>

namespace
{
	constexpr int kVersion = 1;

	void ReadBars(DataReader& owner, const char* key, std::vector<std::unique_ptr<ICutsceneBar>>& bars)
	{
		for (DataReader& item : owner.Items(key))
		{
			std::string type;
			item.Text("type", type);
			std::unique_ptr<ICutsceneBar> bar = CutsceneBars::Make(type);
			if (bar == nullptr)
			{
				std::string types;
				for (const std::string& known : CutsceneBars::Types()) types += (types.empty() ? "" : ", ") + known;
				item.Problems().Warn(item.Where() + ".type = \"" + type + "\" is not a bar type (" + types + "): the bar is left out");
				// its other keys are the unknown type's: not worth a warning each
				for (const std::string& other : item.Keys()) (void)other;
				continue;
			}
			if (bar->Read(item)) bars.push_back(std::move(bar));
		}
	}

	void ReadUntil(DataReader& beat, Cutscene::Until& until)
	{
		DataReader reader = beat.Child("until");
		const int named = (int)reader.Has("seconds") + (int)reader.Has("reached") + (int)reader.Has("clipDone") + (int)reader.Has("barsDone");
		if (named != 1) reader.Problems().Warn(reader.Where() + " needs exactly one of seconds, reached, clipDone, barsDone (read in that order)");
		if (reader.Has("seconds"))
		{
			until.type = Cutscene::Until::Type::Seconds;
			reader.Number("seconds", until.seconds, 0.0f, 60.0f);
		}
		else if (reader.Has("reached"))
		{
			until.type = Cutscene::Until::Type::Reached;
			reader.Text("reached", until.actor);
			if (until.actor != "player") reader.Problems().Warn(reader.Where() + ".reached: only \"player\" walks to his spot (read as player)");
			until.actor = "player";
			until.seconds = 4.0f;
			reader.Number("timeoutSeconds", until.seconds, 0.0f, 60.0f);
		}
		else if (reader.Has("clipDone"))
		{
			until.type = Cutscene::Until::Type::ClipDone;
			reader.Text("clipDone", until.actor);
			if (until.actor != "enemy") reader.Problems().Warn(reader.Where() + ".clipDone: only the enemy's clip is watched (read as enemy)");
			until.actor = "enemy";
		}
		else if (reader.Has("barsDone"))
		{
			bool isWaiting = true;
			reader.Flag("barsDone", isWaiting);
			until.type = Cutscene::Until::Type::BarsDone;
		}
	}
}

void Cutscene::Read(DataReader& file)
{
	file.Text("displayName", displayName);
	for (DataReader& beatReader : file.Items("beats"))
	{
		Beat beat;
		beatReader.Text("id", beat.id);
		ReadUntil(beatReader, beat.until);
		ReadBars(beatReader, "bars", beat.bars);
		beats.push_back(std::move(beat));
	}
	ReadBars(file, "end", endBars);
	ReadBars(file, "skip", skipBars);
	DataReader release = file.Child("release");
	release.Number("seconds", releaseSeconds, 0.0f, 10.0f);
	release.Number("skipSeconds", skipSeconds, 0.0f, 10.0f);
}

void CutscenePlayer::Load()
{
	m_current = nullptr;
	m_cutscenes.clear();
	std::vector<std::filesystem::path> files;
	std::error_code ec;
	for (const auto& entry : std::filesystem::directory_iterator(kFolder, ec))
		if (entry.is_regular_file(ec) && entry.path().extension() == ".cutscene") files.push_back(entry.path());
	std::sort(files.begin(), files.end());
	for (const std::filesystem::path& path : files)
	{
		Cutscene cutscene;
		DataFile file("cutscene", kVersion);
		file.SetRootReader(&cutscene);
		if (!file.Load(path.generic_string())) continue;
		Debug::Log(Debug::ToWideString(("Cutscene " + path.stem().string() + ": " + std::to_string(cutscene.beats.size()) + " beats, " +
			std::to_string(cutscene.endBars.size()) + " end bars\n").c_str()));
		m_cutscenes.emplace(path.stem().string(), std::move(cutscene));
	}
}

void CutscenePlayer::Play(const std::string& name)
{
	auto found = m_cutscenes.find(name);
	if (found == m_cutscenes.end())
	{
		Debug::Log(Debug::ToWideString(("Cutscene: no \"" + name + "\" in " + kFolder + ": nothing played\n").c_str()));
		return;
	}
	m_current = &found->second;
	m_isReleasing = false;
	StartBeat(0);
}

void CutscenePlayer::StartBeat(size_t index)
{
	m_beat = index;
	m_time = 0.0f;
	if (m_beat >= m_current->beats.size()) { EnterEnd(m_current->releaseSeconds); return; }
	for (std::unique_ptr<ICutsceneBar>& bar : m_current->beats[m_beat].bars) bar->Start(m_stage);
}

bool CutscenePlayer::BeatIsOver(const Cutscene::Beat& beat, bool barsDone) const
{
	switch (beat.until.type)
	{
	case Cutscene::Until::Type::Seconds: return m_time >= beat.until.seconds;
	case Cutscene::Until::Type::Reached:
	{
		if (m_stage.player == nullptr) return true;
		// past the spot along the spots' line (or it took too long)
		const DirectX::XMFLOAT3 position = m_stage.player->transform->GetPosition();
		const DirectX::XMFLOAT2 direction = m_stage.SpotDirection();
		const float along = (position.x - m_stage.playerSpot.x) * direction.x + (position.z - m_stage.playerSpot.z) * direction.y;
		return along >= 0.0f || m_time > beat.until.seconds;
	}
	case Cutscene::Until::Type::ClipDone: return m_stage.enemy == nullptr || m_stage.enemy->IsTimelineFinished();
	default: return barsDone;
	}
}

bool CutscenePlayer::Update(float deltaTime)
{
	if (m_current == nullptr) return false;
	m_time += deltaTime;
	if (m_isReleasing)
	{
		if (m_time < m_current->releaseSeconds) return false;
		m_current = nullptr;
		return true;
	}
	Cutscene::Beat& beat = m_current->beats[m_beat];
	bool barsDone = true;
	for (std::unique_ptr<ICutsceneBar>& bar : beat.bars) barsDone &= bar->Update(m_stage, deltaTime);
	if (BeatIsOver(beat, barsDone)) StartBeat(m_beat + 1);
	return false;
}

void CutscenePlayer::EnterEnd(float releaseSeconds)
{
	m_stage.releaseSeconds = releaseSeconds;
	for (std::unique_ptr<ICutsceneBar>& bar : m_current->endBars) bar->Start(m_stage);
	m_isReleasing = true;
	m_time = 0.0f;
}

void CutscenePlayer::Skip()
{
	if (m_current == nullptr || m_isReleasing) return;
	for (size_t later = m_beat + 1; later < m_current->beats.size(); ++later)
		for (std::unique_ptr<ICutsceneBar>& bar : m_current->beats[later].bars) bar->Settle(m_stage);
	for (std::unique_ptr<ICutsceneBar>& bar : m_current->skipBars) bar->Start(m_stage);
	EnterEnd(m_current->skipSeconds);
}

void CutscenePlayer::Stop()
{
	m_current = nullptr;
	m_isReleasing = false;
}
