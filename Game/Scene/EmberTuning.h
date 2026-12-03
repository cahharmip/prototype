#pragma once
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"
#include <DirectXMath.h>

// Ambient embers: glowing flecks drifting up around the fight (always, not on hits). They belong to the arena: the
// "embers" section of Game/Assets/Tuning/arena.json (next to the arena's hidden parts).
class EmberTuning : public ISectionReader
{
public:
	bool isOn = true;
	float perSecond = 30.0f;
	float radius = 14.0f;           // metres around the fighters
	float rise = 0.5f;              // metres per second, upward
	DirectX::XMFLOAT3 color{ 1.0f, 0.42f, 0.12f };
	float length = 0.3f;            // streak length (m at full speed)
	float width = 0.04f;            // streak width (m)
	float lifeMin = 2.0f, lifeMax = 4.0f; // seconds of game time
	float heightMax = 4.0f;         // metres above the floor they start at

	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI();
	void Validate();
};
