#pragma once
#include "../../Engine/Core/PostProcess.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include "../Data/ISectionReader.h"
#include <DirectXMath.h>
#include <string>
#include <vector>

// What the screen-effect receiver (ScreenFx) plays: named screen profiles the Director's cues ask for, and the hurt
// flash. File: Game/Assets/Tuning/screen_fx.json.
// "slowMo": the screen edges leave an afterimage that drifts outward like wind, over a colour drain and purple edge
// bands, so slow motion reads as a reward, never as frame drops.
class ScreenFxTuning : public ISectionReader
{
public:
	struct ScreenProfile
	{
		std::string id;
		int inFrames = 4;                 // ticks to reach full (fast in: it has to land with the hit)
		int outFrames = 12;               // ticks to fade out (slow out: no pop back)
		float saturation = 0.35f;         // colour left at full strength (1 = no change)
		float bandStrength = 0.0f;        // edge band alpha at full strength (0 = no bands)
		float bandWidth = 0.22f;          // share of the screen each edge band covers
		DirectX::XMFLOAT3 bandColor{ 0.18f, 0.05f, 0.28f }; // the HUD's purple, darkened
		EdgeEcho echo{ 1.0f };            // the engine's screen-edge echo; its strength = at full (0 = no echo)
	};
	std::vector<ScreenProfile> screenProfiles{ ScreenProfile{ "slowMo" } };
	const ScreenProfile* FindScreenProfile(const std::string& id) const
	{
		for (const ScreenProfile& profile : screenProfiles) if (profile.id == id) return &profile;
		return nullptr;
	}
	// the screen edges flash red when the player is hit (ticks)
	int hurtFlashFrames = 20;
	float hurtFlashStrength = 0.65f;      // edge alpha at the peak
	float hurtFlashWidth = 0.22f;         // share of the screen each edge band covers
	DirectX::XMFLOAT3 hurtFlashColor{ 0.75f, 0.02f, 0.02f };

	// the file's keys: "screenProfiles" (by id), "hurtFlash"
	void Read(DataReader& section) override;
	nlohmann::json ToJson() const;
	void DrawUI();
	void Validate(); // clamp to the slider ranges
};
