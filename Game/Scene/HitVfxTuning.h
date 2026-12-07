#pragma once
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"
#include "../GameObject/HitWeight.h"
#include <string>

class HitVfxTuning : public ISectionReader
{
public:
	struct Row
	{
		std::string effect;
		float scale = 1.0f;
		std::string splash;
		float splashScale = 1.0f;
	};
	Row rows[HitWeight::kCount] = {
		{ "hit_light", 1.0f, "splash_light", 1.3f }, { "hit_medium", 1.0f, "splash_light", 1.5f }, { "hit_heavy", 1.0f, "splash_heavy", 1.0f },
		{ "hit_counter", 1.0f, "splash_counter", 1.0f }, { "hit_finisher", 1.0f, "splash_fury", 1.0f } };
	float sparkEmissive = 6.0f;

	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI();
	void Validate();
};
