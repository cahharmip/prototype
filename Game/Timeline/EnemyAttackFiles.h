#pragma once
#include "EnemyAttackSlowdown.h"
#include "TimelineFile.h"
#include <iterator>
#include <string>
#include <vector>

// Where the enemy's attacks live as data, shared by the game (Enemy) and the editor's Timeline tab, so both read the
// same files the same way. A file's name is the attack's playlist name: other data names its hits by it
// ("attack_pattern3.slam" in enemy_attack_events.json, director.json; "attack_pattern3" in enemy_attacks.json).
namespace EnemyAttackFiles
{
	constexpr const char* kFolder = "Game/Assets/Timelines/Enemy/";
	constexpr const char* kExtension = ".timeline";
	// the slow wind-ups and the Director beats are added (and logged) in this order
	constexpr const char* kNames[] = { "attack", "attack_basic", "attack_pattern1", "attack_pattern2", "attack_pattern3" };
	constexpr int kCount = (int)std::size(kNames);

	inline std::string PathOf(const std::string& name) { return std::string(kFolder) + name + kExtension; }

	// an attack's hits are its hitbox windows, in file order
	inline std::vector<EnemyAttackSlowdown::Hit> HitsOf(const TimelineFile::Doc& doc)
	{
		std::vector<EnemyAttackSlowdown::Hit> hits;
		for (const TimelineFile::Track& t : doc.tracks)
			if (t.kind == TimelineFile::Kind::Hitbox) hits.push_back({ t.id, t.start, t.end, t.swipe });
		return hits;
	}
}
