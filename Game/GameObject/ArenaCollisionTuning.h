#pragma once
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"

class ArenaCollisionTuning : public ISectionReader
{
public:
	static constexpr float kMinBodyAboveStep = 0.1f;

	bool isOn = true;
	float stepHeight = 0.3f;
	float skin = 0.01f;
	int maxSlides = 3;

	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI(float lowestBodyHeight);
	void Validate();
};
