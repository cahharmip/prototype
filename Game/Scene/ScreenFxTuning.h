#pragma once
#include "../../Engine/Core/PostProcess.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"
#include <DirectXMath.h>
#include <string>
#include <vector>

class ScreenFxTuning : public ISectionReader
{
public:
	struct ScreenProfile
	{
		std::string id;
		int inFrames = 4;
		int outFrames = 12;
		float saturation = 0.35f;
		float bandStrength = 0.0f;
		float bandWidth = 0.22f;
		DirectX::XMFLOAT3 bandColor{ 0.18f, 0.05f, 0.28f };
		EdgeEcho echo{ 1.0f };
	};
	std::vector<ScreenProfile> screenProfiles{ ScreenProfile{ "slowMo" } };
	const ScreenProfile* FindScreenProfile(const std::string& id) const
	{
		for (const ScreenProfile& profile : screenProfiles) if (profile.id == id) return &profile;
		return nullptr;
	}
	int hurtFlashFrames = 20;
	float hurtFlashStrength = 0.65f;
	float hurtFlashWidth = 0.22f;
	DirectX::XMFLOAT3 hurtFlashColor{ 0.75f, 0.02f, 0.02f };

	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI();
	void Validate();
};
