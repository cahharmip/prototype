#pragma once
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"
#include "../GameObject/HitWeight.h"
#include <string>

// The textured effect each hit weight plays at the contact point (Game/Assets/Vfx/<effect>.vfx.json), the
// directional impact splash it sprays, and how bright the sparks burn. Rows = HitWeight::Index; the Director's VFX
// actions read them. File: Game/Assets/Tuning/hit_vfx.json.
class HitVfxTuning : public ISectionReader
{
public:
	struct Row
	{
		std::string effect; // empty = none
		float scale = 1.0f;       // size x
		std::string splash; // empty = none
		float splashScale = 1.0f; // size and speed x
	};
	Row rows[HitWeight::kCount] = {
		{ "hit_light", 1.0f, "splash_light", 1.3f }, { "hit_medium", 1.0f, "splash_light", 1.5f }, { "hit_heavy", 1.0f, "splash_heavy", 1.0f },
		{ "hit_counter", 1.0f, "splash_counter", 1.0f }, { "hit_finisher", 1.0f, "splash_fury", 1.0f } };
	// sparks brighter than any lit surface (HDR), so they bloom
	float sparkEmissive = 6.0f;

	// the file's keys: "hitVfx" (light, medium, heavy, counter, finisher), "sparkEmissive"
	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI();
	void Validate();
};
