#pragma once
#include "EnemyAttackSlowdown.h"
#include "TimelineFile.h"
#include "../../Engine/Component/AnimationData.h"
#include "../../Engine/Core/AssetCache.h"
#include <string>
#include <vector>

// Where the enemy's attacks live as data, and the names its files may use, shared by the game (Enemy) and the editor's
// Timeline tab, so both read the same files and check them against the same names. A file's name is the attack's
// playlist name: other data names its hits by it ("attack_pattern3.slam" in enemy_attack_events.json, director.json;
// "attack_pattern3" in enemy_attacks.json).
namespace EnemyAttackFiles
{
	constexpr const char* kFolder = "Game/Assets/Timelines/Enemy/";
	constexpr const char* kExtension = ".timeline";
	// the slow wind-ups and the Director beats are added (and logged) in this order
	constexpr const char* kNames[] = { "attack", "attack_basic", "attack_pattern1", "attack_pattern2", "attack_pattern3" };

	// What the enemy offers a file. Enemy binds them in THIS order (its colliders / tracking functions sit in arrays
	// of the same size, checked at compile time), so a name is written once, here.
	constexpr const char* kHitboxes[] = { "leftHand", "rightHand", "slam" };
	constexpr const char* kTracking[] = { "swipe", "swipeLand", "comboReach", "hookReach", "thrustReach", "punchReach", "closeReach" };

	// every clip the enemy loads (name it is loaded under -> .anim file); an attack file may name any of them
	struct ClipFile
	{
		const char* name;
		const char* path;
	};
	constexpr ClipFile kClips[] = {
		{ "roar", "Game/Assets/Animations/Monster/monster_roar_animation.anim" },
		{ "monster_hurt", "Game/Assets/Animations/Monster/monster_hurt_animation.anim" },
		{ "monster_swipe", "Game/Assets/Animations/Monster/monster_attack_swipe_animation.anim" },
		{ "monster_death", "Game/Assets/Animations/Monster/monster_death_animation.anim" },
		{ "monster_attack_quick_punch_animation", "Game/Assets/Animations/Monster/monster_attack_quick_punch_animation.anim" },
		{ "monster_thrust_right", "Game/Assets/Animations/Monster/monster_thrust_right.anim" },
		{ "monster_attack_sequence_animation", "Game/Assets/Animations/Monster/monster_attack_sequence_animation.anim" },
		{ "monster_hook_left_animation_edit", "Game/Assets/Animations/Monster/monster_hook_left_animation_edit.anim" },
		{ "monster_hook_right_animation_edit", "Game/Assets/Animations/Monster/monster_hook_right_animation_edit.anim" },
		{ "monster_run", "Game/Assets/Animations/Monster/monster_run_animation.anim" },
		{ "monster_strafe_left", "Game/Assets/Animations/Monster/monster_strafing_left.anim" },
		{ "monster_strafe_right", "Game/Assets/Animations/Monster/monster_strafing_right.anim" },
	};

	inline std::string PathOf(const std::string& name) { return std::string(kFolder) + name + kExtension; }

	// The offer as names, with each clip's length read from its .anim header (the same frame rule the game bakes with):
	// the editor checks a file exactly as the game will, without loading the enemy.
	inline TimelineFile::Offer OfferFromFiles()
	{
		TimelineFile::Offer offer;
		for (const char* h : kHitboxes) offer.hitboxes.push_back(h);
		for (const char* t : kTracking) offer.tracking.push_back(t);
		offer.clipFrames = [](const std::string& clip)
			{
				for (const ClipFile& c : kClips)
				{
					double seconds = 0.0;
					if (clip == c.name) return AssetCache::ReadAnimationSeconds(c.path, seconds) ? AnimationData::FrameCount(seconds) : -1;
				}
				return -1;
			};
		return offer;
	}

	// an attack's hits are its hitbox windows, in file order
	inline std::vector<EnemyAttackSlowdown::Hit> HitsOf(const TimelineFile::Doc& doc)
	{
		std::vector<EnemyAttackSlowdown::Hit> hits;
		for (const TimelineFile::Track& t : doc.tracks)
			if (t.kind == TimelineFile::Kind::Hitbox) hits.push_back({ t.id, t.start, t.end, t.swipe });
		return hits;
	}
}
