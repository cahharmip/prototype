#pragma once
#include <string>

namespace EnemyAttackTest
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_attack_test.json";

	struct Tuning
	{
		int repeatKey = -1;
		std::string repeatKeyName;
		int fileCheckTicks = 0;
	};
	bool Load(const std::string& path, Tuning& out);
}
