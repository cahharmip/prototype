#pragma once
#include "EnemyAttackSlowdown.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

// The enemy's attack beats, posted to the Director's inbox from the attack timelines themselves (tracks added to the
// BUILT timelines, at the frames of each hit's own collider window in its .timeline file, so moving a hit moves its
// beats):
//   EnemyAttackStarted  "<timeline>"        frame 0
//   EnemyHitWindup      "<timeline>.<hit>"  where the hit before it ends (frame 0 for the first hit)
//   EnemyHitActive      "<timeline>.<hit>"  its collider opens
//   EnemyImpact         "<timeline>.<hit>"  its collider opens, for the hits the data names as impacts (a blow
//                                           that meets the ground: Game/Assets/Tuning/enemy_attack_events.json)
// Which hits are impacts is data; the frames are the timelines'. The file names the actor whose hits it lists
// ("actor": "enemy"): for any other actor it names no impact and refuses nothing.
namespace EnemyAttackEvents
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_attack_events.json";
	using Post = std::function<void(const char* id, const std::string& name)>;
	using Names = std::vector<std::pair<std::string, std::string>>; // event id -> a name it can carry

	// Adds the tracks. A refused file (every problem in one message) adds the timing beats but no impact.
	// Returns every (event id, name) the tracks can post, so the Director can refuse a row naming none of them.
	// `only` = add the tracks to that attack alone (a reloaded file); the impacts are still checked against every attack.
	Names Attach(const std::string& path, const std::string& actorId, const std::vector<EnemyAttackSlowdown::Attack>& attacks,
		const Post& post, const std::string& only = "");
}
