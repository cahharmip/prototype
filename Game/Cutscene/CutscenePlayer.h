#pragma once
#include "CutsceneStage.h"
#include "ICutsceneBar.h"
#include "../Data/ISectionReader.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Cutscene : public ISectionReader
{
	struct Until
	{
		enum class Type { Seconds, Reached, ClipDone, BarsDone };
		Type type = Type::Seconds;
		float seconds = 0.0f;
		std::string actor = "enemy";
	};
	struct Beat
	{
		std::string id;
		Until until;
		std::vector<std::unique_ptr<ICutsceneBar>> bars;
	};

	std::string displayName;
	std::vector<Beat> beats;
	std::vector<std::unique_ptr<ICutsceneBar>> endBars;
	std::vector<std::unique_ptr<ICutsceneBar>> skipBars;
	float releaseSeconds = 0.9f;
	float skipSeconds = 0.3f;

	void Read(DataReader& file) override;
};

class CutscenePlayer
{
public:
	static constexpr const char* kFolder = "Game/Assets/Cutscenes/";

	void Load();
	bool Has(const std::string& name) const { return m_cutscenes.count(name) != 0; }
	void SetStage(const CutsceneStage& stage) { m_stage = stage; }

	void Play(const std::string& name);
	bool Update(float deltaTime);
	void Skip();
	void Stop();
	bool IsPlaying() const { return m_current != nullptr; }
	bool InRelease() const { return m_current != nullptr && m_isReleasing; }

private:
	void StartBeat(size_t index);
	bool BeatIsOver(const Cutscene::Beat& beat, bool barsDone) const;
	void EnterEnd(float releaseSeconds);

	std::map<std::string, Cutscene> m_cutscenes;
	CutsceneStage m_stage;
	Cutscene* m_current = nullptr;
	size_t m_beat = 0;
	float m_time = 0.0f;
	bool m_isReleasing = false;
};
