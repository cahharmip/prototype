#pragma once
#include "../../Engine/Component/Timeline.h"
#include <string>
#include <vector>

// S10 / D-84 (F06): the frames right before each enemy hit's collider opens play slower, so the wind-up of every
// hit reads, except swipe hits ("the swipe is a very slow move already"). How many frames and how slow is data:
// Game/Assets/Tuning/enemy_attacks.json. Where each collider opens stays the timeline's own frames; this only adds
// play-speed windows to the BUILT timelines, so the generated timeline files are not edited.
namespace EnemyAttackSlowdown
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_attacks.json";

	// one hit = one collider window of the attack, [start, end) in 60 Hz timeline frames
	struct Hit
	{
		std::string id;
		int colliderStart = 0;
		int colliderEnd = 0;
	};
	// a play-speed window the timeline was authored with (Pattern1's 2x thrust, Pattern3's 2.3x slam), [start, end)
	struct SpeedWindow
	{
		std::string name;
		int start = 0;
		int end = 0;
		float speed = 1.0f;
	};
	struct Attack
	{
		std::string timeline;               // its playlist name = its key in the file
		Timeline* target = nullptr;         // the built timeline the slow windows are added to
		std::vector<Hit> hits;
		std::vector<SpeedWindow> authored;
	};

	// Reads the file, places one slow window per non-swipe hit and adds them to the timelines (one log line each).
	// false = refused: every problem in one message and NO window is added, so the attacks keep their authored speed.
	bool Apply(const std::string& path, const std::vector<Attack>& attacks);
}
