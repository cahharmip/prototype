#pragma once
#include "../../Engine/Core/VfxLibrary.h"
#include <string>
#include <vector>

class GameObject;

// The body-aura receiver (D-87, D-04): ONE shared effect that clings to a body, with data profiles. The Director
// TELLS it (aura.Follow in director.json) which profile a body shows and at what level; how that looks is this
// receiver's business and its numbers are data (Game/Assets/Tuning/aura.json):
//   rush  "a flowing blue-white aura", level = the Adrenaline Rush stacks 1 -> 3, "small at first then bigger"
//   rage  "red like a flame", Badass Mode on
// A profile names a looped VFX effect (Game/Assets/Vfx/<effect>.vfx.json) and a row per level: how much bigger
// (scale), brighter (brightness), thicker (rate) and longer-trailed (trail = particle life) it is at that level.
// Particles are spawned at the body and live in the world, so a moving body leaves its trail behind it.
// It never reads stacks or effects itself: what to show comes only from the tells.
class BodyAura
{
public:
	void SetVfx(VfxLibrary* vfx) { m_vfx = vfx; }   // before Load: the loader checks the effect names
	bool Load(const std::string& path);              // false = refused with every problem listed; then nothing shows
	bool HasProfile(const std::string& id) const { return Find(id) >= 0; }

	// tell verb: `body` shows `profile` at `level` (1 = the first row; above the last row = the last row);
	// level <= 0 = it stops (the live particles fade out on their own life)
	void Show(const std::string& profile, GameObject* body, int level);
	void Update();  // once per tick, before the VFX library spawns: the loops move with their bodies
	void Reset();   // scene start: nothing shows (the VFX library's StopAll has dropped the loops)

private:
	struct Level { float scale = 1.0f, brightness = 1.0f, rate = 1.0f, trail = 1.0f; };
	struct Profile
	{
		std::string id, name, effect;
		float height = 0.0f;       // m above the body's feet the effect is placed (its emitters offset from there)
		std::vector<Level> levels; // level 1 = levels[0]
	};
	struct Running { int profile = -1; GameObject* body = nullptr; int handle = 0; int level = 0; };

	int Find(const std::string& id) const;
	VfxContext ContextFor(const Running& r) const; // the loop's context for its body and level now

	VfxLibrary* m_vfx = nullptr;
	std::vector<Profile> m_profiles;
	std::vector<Running> m_running;
};
