#pragma once
#include "../../Engine/pch.h"
#include "../GameObject/HitWeight.h"
#include <string>

// R09 the fight's game-side tuning (HUD feedback layers, ambient embers, spark brightness), as data:
// Game/Assets/Tuning/fight.json. ONE object, owned by Game and handed to the fight and the look-dev scene (they
// share it live: what you tune in one, the other shows). Before R09 these were `static inline` members of
// DemoScene: hidden globals. The look (light, fog, post) is the engine's LookProfile; this is only game feel.
struct FightTuning
{
	// F07 slow-mo clarity layer (Bayonetta's Witch Time idea): slowed world loses colour, edges darken to purple
	int clarityInFrames = 4;              // ticks to reach full (fast in: it has to land with the hit)
	int clarityOutFrames = 12;            // ticks to fade out (slow out: no pop back)
	float slowSaturation = 0.35f;         // colour left at full slow-mo (1 = no change)
	float vignetteStrength = 0.75f;       // edge darkness at full slow-mo
	float vignetteWidth = 0.22f;          // share of the screen each edge band covers
	DirectX::XMFLOAT3 vignetteColor{ 0.18f, 0.05f, 0.28f }; // the HUD's purple, darkened
	// F10 damage feedback: the screen edges flash red when the player is hit (ticks)
	int hurtFlashFrames = 20;
	float hurtFlashStrength = 0.65f;      // edge alpha at the peak
	DirectX::XMFLOAT3 hurtFlashColor{ 0.75f, 0.02f, 0.02f };
	// R08 ambient embers: glowing flecks drifting up around the fight (always, not on hits)
	bool embersOn = true;
	float embersPerSecond = 30.0f;
	float embersRadius = 14.0f;           // metres around the fighters
	float embersRise = 0.5f;              // metres per second, upward
	DirectX::XMFLOAT3 emberColor{ 1.0f, 0.42f, 0.12f };
	float emberLength = 0.3f;             // streak length (m at full speed)
	float emberWidth = 0.04f;             // streak width (m)
	float emberLifeMin = 2.0f, emberLifeMax = 4.0f; // seconds of game time
	float emberHeightMax = 4.0f;          // metres above the floor they start at
	// R03 sparks brighter than any lit surface (HDR), so they bloom
	float sparkEmissive = 6.0f;
	// R02 the fake blob under the player, kept or hidden when real shadows are on
	bool blobWithShadows = false;
	// VFX: the textured effect each hit weight plays at the contact point (Game/Assets/Vfx/<effect>.vfx.json).
	// Rows = HitWeight::Index. Before F07 there is no per-strike weight: a normal hit uses Medium, a counter Counter;
	// the other rows are kept so the data already has the shape the Director's cue table (S2a) will read.
	struct HitVfx
	{
		std::string effect; // empty = none
		float scale;       // size x
	};
	HitVfx hitVfx[HitWeight::kCount] = {
		{ "hit_light", 1.0f }, { "hit_medium", 1.0f }, { "hit_heavy", 1.0f }, { "hit_counter", 1.0f }, { "hit_finisher", 1.0f } };

	bool Load(const std::string& path);
	bool Save(const std::string& path) const;
	void DrawFeedbackUI();   // slow-mo + hurt flash
	void DrawAtmosphereUI(); // embers + sparks + blob
	void Validate();         // clamp to the slider ranges (called by Load)
};
