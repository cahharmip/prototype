#pragma once
#include "EnemyAttackSlowdown.h"
#include "TimelineFile.h"
#include "../Actor/Body/ActorBody.h"
#include "../../Engine/Component/AnimationData.h"
#include "../../Engine/Core/AssetCache.h"
#include <iterator>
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
	constexpr int kLeftHand = 0, kRightHand = 1, kSlam = 2; // their places in kHitboxes
	// swipe: the swipe's turn (yaw offset + head twist) and a warp toward the reach (warpGain, maxStep);
	// swipeLand: the same turn, landing exactly on the reach by the window's end (maxStep);
	// the others: face the target and land exactly on the reach (maxStep). Each window carries its own numbers.
	constexpr const char* kTracking[] = { "swipe", "swipeLand", "comboReach", "hookReach", "thrustReach", "punchReach", "closeReach" };

	// The actor these attacks belong to. Its body section is the enemy's model, clips (an attack file may name any of
	// them) and colliders (a hitbox name above is a collider id there): the game builds the enemy from it, and the
	// editor's Timeline tab reads the same file for its clip list and preview.
	constexpr const char* kActorFile = "Game/Assets/Actors/enemy.actor.json";

	inline std::string PathOf(const std::string& name) { return std::string(kFolder) + name + kExtension; }

	// The offer as names, with each of the body's clips' length read from its .anim header (the same frame rule the
	// game bakes with): the editor checks a file exactly as the game will, without loading the enemy.
	inline TimelineFile::Offer OfferFromFiles(const ActorBody::BodyDef& body)
	{
		TimelineFile::Offer offer;
		for (const char* h : kHitboxes) offer.hitboxes.push_back(h);
		for (const char* t : kTracking) offer.tracking.push_back(t);
		offer.clipFrames = [clips = body.clips](const std::string& clip)
			{
				for (const ActorBody::ClipDef& c : clips)
				{
					double seconds = 0.0;
					if (clip == c.id) return AssetCache::ReadAnimationSeconds(c.file, seconds) ? AnimationData::FrameCount(seconds) : -1;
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

	// its own play-speed windows (the slow wind-ups are placed around them)
	inline std::vector<EnemyAttackSlowdown::Window> OwnWindowsOf(const TimelineFile::Doc& doc)
	{
		std::vector<EnemyAttackSlowdown::Window> windows;
		for (const TimelineFile::Track& t : doc.tracks)
			if (t.kind == TimelineFile::Kind::PlaySpeed) windows.push_back({ t.start, t.end, t.speed });
		return windows;
	}
}
