#pragma once
#include "../../Engine/Component/Timeline.h"
#include "TimelineFile.h"
#include <string>
#include <vector>

// An attack's hits = the hitbox bars of its .timeline file, read from the doc the game built the timeline from. The
// Director's beats (EnemyAttackEvents) are placed from them. A slow wind-up before a hit is the file's own
// play-speed bar, like the player's, not something added here.
namespace AttackHits
{
	// one hit = one collider window of the attack, [start, end) in 60 Hz timeline frames
	struct Hit
	{
		std::string id;
		int colliderStart = 0;
		int colliderEnd = 0;
	};
	struct Attack
	{
		std::string timeline;       // its playlist name
		Timeline* target = nullptr; // the built timeline
		std::vector<Hit> hits;
		bool refused = false;       // its timeline file was refused: it has no hits to place anything from
	};

	// an attack's hits are its hitbox bars, in file order
	std::vector<Hit> HitsOf(const TimelineFile::Doc& doc);
}
