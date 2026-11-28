#pragma once
#include "../../Engine/pch.h"
#include "../../Engine/Core/PostProcess.h"
#include "../GameObject/HitWeight.h"
#include "../GameObject/StageMover.h"
#include <string>
#include <vector>

// R09 the fight's game-side tuning (HUD feedback layers, ambient embers, spark brightness), as data:
// Game/Assets/Tuning/fight.json. ONE object, owned by Game and handed to the fight and the look-dev scene (they
// share it live: what you tune in one, the other shows). Before R09 these were `static inline` members of
// DemoScene: hidden globals. The look (light, fog, post) is the engine's LookProfile; this is only game feel.
struct FightTuning
{
	// Screen profiles: named looks the screen-effect receiver (ScreenFx) plays when the Director tells it. A profile
	// doesn't know why it plays. "slowMo" = F07: the screen edges leave an afterimage that drifts outward like wind
	// (D-45: "the environment has an after image"), over the older colour drain + purple edge bands (Witch Time),
	// so slow motion reads as a reward, never as frame drops. A roar can get its own profile later.
	struct ScreenProfile
	{
		std::string id;
		int inFrames = 4;                 // ticks to reach full (fast in: it has to land with the hit)
		int outFrames = 12;               // ticks to fade out (slow out: no pop back)
		float saturation = 0.35f;         // colour left at full strength (1 = no change)
		float bandStrength = 0.0f;        // edge band alpha at full strength (0 = no bands; the F07 bands were 0.75)
		float bandWidth = 0.22f;          // share of the screen each edge band covers
		DirectX::XMFLOAT3 bandColor{ 0.18f, 0.05f, 0.28f }; // the HUD's purple, darkened
		EdgeEcho echo{ 1.0f };            // the engine's screen-edge echo; its strength = at full (0 = no echo)
	};
	std::vector<ScreenProfile> screenProfiles{ ScreenProfile{ "slowMo" } };
	const ScreenProfile* FindScreenProfile(const std::string& id) const
	{
		for (const ScreenProfile& p : screenProfiles) if (p.id == id) return &p;
		return nullptr;
	}
	// F10 damage feedback: the screen edges flash red when the player is hit (ticks)
	int hurtFlashFrames = 20;
	float hurtFlashStrength = 0.65f;      // edge alpha at the peak
	float hurtFlashWidth = 0.22f;         // share of the screen each edge band covers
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
	// S16 (D-92): each row also names the directional impact splash its weight sprays (vfx.PlaySplash), with its
	// own size so the splash and the flash can be balanced apart
	struct HitVfx
	{
		std::string effect; // empty = none
		float scale;       // size x
		std::string splash; // empty = none
		float splashScale;  // size and speed x
	};
	HitVfx hitVfx[HitWeight::kCount] = {
		{ "hit_light", 1.0f, "splash_light", 1.3f }, { "hit_medium", 1.0f, "splash_light", 1.5f }, { "hit_heavy", 1.0f, "splash_heavy", 1.0f },
		{ "hit_counter", 1.0f, "splash_counter", 1.0f }, { "hit_finisher", 1.0f, "splash_fury", 1.0f } };

	// S9a (D-81) the fighters' bodies against the arena: walls and pillars stop and slide them (StageMover)
	StageCollisionTuning stage;

	bool Load(const std::string& path); // false = refused (every problem logged), nothing of the file is used
	bool Save(const std::string& path) const;
	void DrawFeedbackUI();   // screen profiles + hurt flash
	void DrawAtmosphereUI(); // embers + sparks + blob
	void DrawStageUI();      // stage collision + the bodies
	void Validate();         // clamp to the slider ranges (called by Load)
};
