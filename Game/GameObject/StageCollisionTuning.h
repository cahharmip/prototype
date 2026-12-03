#pragma once
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"

// How the fighters' bodies meet the arena: walls and pillars stop and slide them (StageMover). A body's own size
// (radius, height) is that actor's stats (bodyRadius, bodyHeight). File: Game/Assets/Tuning/stage.json.
class StageCollisionTuning : public ISectionReader
{
public:
	// the least a body's height may stand above stepHeight: less would leave no band for walls to block in, i.e. stage
	// collision silently off for that body (a rule, not a tuning)
	static constexpr float kMinBodyAboveStep = 0.1f; // m

	bool isOn = true;
	float stepHeight = 0.3f; // m above the feet: lower geometry (the sand's bumps, a kerb) is walked over
	float skin = 0.01f;      // m kept between a body and the wall it stops at
	int maxSlides = 3;       // walls one step may slide along (a corner = 2)

	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	// lowestBodyHeight: the shortest fighter in this fight, so the step slider can't reach it
	void DrawUI(float lowestBodyHeight);
	void Validate();
};
