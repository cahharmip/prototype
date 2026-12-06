#pragma once
#include "CutsceneStage.h"
#include "ICutsceneBar.h"
#include "../Data/ISectionReader.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

// A cutscene as data (Game/Assets/Cutscenes/<name>.cutscene): beats in order, then an end state and a release.
//   beat     plays its bars when it starts, then lasts until its "until" holds: seconds on the beat's own clock,
//            the player reached his spot (or a timeout), an actor's clip is done, or its running bars are done
//   end      the bars that leave the fight as it should be (camera back, input back, HP refilled ...)
//   release  the end state's camera blends take release.seconds; the cutscene ends that long after the end state
//   skip     jumps to the end state with release.skipSeconds: a placement not played yet still leaves its actor
//            there, then the file's "skip" bars (if any), then the end bars
// Every second is real time, so a hit stop or a slow motion never stretches a cutscene.
struct Cutscene : public ISectionReader
{
	struct Until
	{
		enum class Type { Seconds, Reached, ClipDone, BarsDone };
		Type type = Type::Seconds;
		float seconds = 0.0f;        // Seconds: the beat's length; Reached: how long it waits at most
		std::string actor = "enemy"; // ClipDone: whose clip; Reached: who walks (the player, to his spot)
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

// Plays one cutscene at a time on the stage it was given. The scene calls Update every tick while one plays and
// Skip on the skip button; the Director starts one with its cutscene.Play action.
class CutscenePlayer
{
public:
	static constexpr const char* kFolder = "Game/Assets/Cutscenes/";

	// every <name>.cutscene in kFolder (a file that can't be read is logged and left out)
	void Load();
	bool Has(const std::string& name) const { return m_cutscenes.count(name) != 0; }
	void SetStage(const CutsceneStage& stage) { m_stage = stage; }

	void Play(const std::string& name); // its first beat starts now
	bool Update(float deltaTime);       // true on the tick it ends (its release is over)
	void Skip();                        // to the end state (nothing while none plays or it is already releasing)
	void Stop();                        // ends it where it is, no end state (the player went down the same tick)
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
	float m_time = 0.0f;       // seconds since the current beat (or the release) started
	bool m_isReleasing = false;
};
