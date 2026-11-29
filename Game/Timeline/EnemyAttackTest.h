#pragma once
#include <string>

// Help for tuning the enemy's attacks in the running game (Game/Assets/Tuning/enemy_attack_test.json):
//   repeatAttackKey  a key (the actor files' key names: "T", "5" ...): each press makes every enemy attack the next
//                    attack of its timeline folder, by name; after the last one it is off (the enemy picks again)
//   fileCheckTicks   how often the attack files' save times are checked, in 60 Hz enemy updates (counted whatever
//                    the time scale, so a slow motion does not delay a reload)
namespace EnemyAttackTest
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_attack_test.json";

	struct Tuning
	{
		int repeatKey = -1;       // virtual key, -1 = none
		std::string repeatKeyName;
		int fileCheckTicks = 0;   // 0 = the files are not watched
	};
	// false = refused (ONE log message with every problem): no repeat key and no reload
	bool Load(const std::string& path, Tuning& out);
}
