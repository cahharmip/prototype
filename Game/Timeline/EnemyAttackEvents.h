#pragma once
#include "AttackHits.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace EnemyAttackEvents
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_attack_events.json";
	using Post = std::function<void(const char* id, const std::string& name)>;
	using Names = std::vector<std::pair<std::string, std::string>>;

	Names Attach(const std::string& path, const std::string& actorId, const std::vector<AttackHits::Attack>& attacks,
		const Post& post, const std::string& only = "");
}
