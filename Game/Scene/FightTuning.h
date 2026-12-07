#pragma once
#include "EmberTuning.h"
#include "HitVfxTuning.h"
#include "ScreenFxTuning.h"
#include "../GameObject/ArenaCollisionTuning.h"

struct FightTuning
{
	ScreenFxTuning screen;
	HitVfxTuning hitVfx;
	EmberTuning embers;
	ArenaCollisionTuning stage;

	static constexpr const char* kScreenFxPath = "Game/Assets/Tuning/screen_fx.json";
	static constexpr const char* kHitVfxPath = "Game/Assets/Tuning/hit_vfx.json";
	static constexpr const char* kArenaPath = "Game/Assets/Tuning/arena.json";
	static constexpr const char* kStagePath = "Game/Assets/Tuning/stage.json";
	static constexpr const char* kOldFightPath = "Game/Assets/Tuning/fight.json";

	void Load();
	bool Save() const;
};
