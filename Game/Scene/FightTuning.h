#pragma once
#include "EmberTuning.h"
#include "HitVfxTuning.h"
#include "ScreenFxTuning.h"
#include "../GameObject/StageCollisionTuning.h"

// The fight's game-side tuning, one part per owner and one file each:
//   screen   what ScreenFx plays (screen profiles, hurt flash)   Tuning/screen_fx.json
//   hitVfx   the Director's hit VFX and the sparks' brightness   Tuning/hit_vfx.json
//   embers   the arena's ambient embers                         Tuning/arena.json, its "embers" section
//   stage    how bodies meet the arena (StageMover)              Tuning/stage.json
// ONE object, owned by Game and handed to the fight and the look-dev scene: what you tune in one, the other shows.
// A body's own size is not here: it is each actor's bodyRadius / bodyHeight stats.
struct FightTuning
{
	ScreenFxTuning screen;
	HitVfxTuning hitVfx;
	EmberTuning embers;
	StageCollisionTuning stage;

	static constexpr const char* kScreenFxPath = "Game/Assets/Tuning/screen_fx.json";
	static constexpr const char* kHitVfxPath = "Game/Assets/Tuning/hit_vfx.json";
	static constexpr const char* kArenaPath = "Game/Assets/Tuning/arena.json";
	static constexpr const char* kStagePath = "Game/Assets/Tuning/stage.json";
	// the one file these four were before: a part whose own file is missing is read from it once (logged), and the
	// next Save writes the part's own file
	static constexpr const char* kOldFightPath = "Game/Assets/Tuning/fight.json";

	void Load();
	bool Save() const; // all four (arena.json: only its "embers", the rest of the file kept)
};
