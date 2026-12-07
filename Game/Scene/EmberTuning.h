#pragma once
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"
#include <DirectXMath.h>

class EmberTuning : public ISectionReader
{
public:
	bool isOn = true;
	float perSecond = 30.0f;
	float radius = 14.0f;
	float rise = 0.5f;
	DirectX::XMFLOAT3 color{ 1.0f, 0.42f, 0.12f };
	float length = 0.3f;
	float width = 0.04f;
	float lifeMin = 2.0f, lifeMax = 4.0f;
	float heightMax = 4.0f;

	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI();
	void Validate();
};
