#pragma once
#include "../pch.h"
#include "ShadowMap.h"
#include "PostProcess.h"

// R09 look profile (ルック設定 / like Unreal's post-process volume + sky/light setup, Unity's volume profile):
// everything that decides how a scene LOOKS, as data. Loaded from / saved to JSON (Game/Assets/Look/*.look.json),
// so a look is an asset: tuned in F1, saved, versioned in git, swapped by loading another file (the presets).
// The Renderer keeps one profile per name: scenes that use the same name share it live (the fight and look-dev).
// Defaults = the R08 gladiator-dusk look; a file only has to list what differs.
struct LookProfile
{
	// sun (the one shadow-casting light)
	float sunPitch = 26.0f;                 // degrees down from level (90 = straight down)
	float sunYaw = -135.0f;                 // degrees round the arena
	DirectX::XMFLOAT3 sunColor{ 1.0f, 0.82f, 0.6f }; // linear light
	float sunIntensity = 1.6f;
	DirectX::XMFLOAT3 ambient{ 0.15f, 0.15f, 0.15f }; // flat ambient under everything
	// sky / ground hemisphere ambient and the fill light
	float hemiStrength = 0.195f;            // 0 = off (0.195: the Director's value, c5908be)
	DirectX::XMFLOAT3 skyColor{ 0.50f, 0.52f, 0.58f };    // from above
	DirectX::XMFLOAT3 groundColor{ 0.55f, 0.38f, 0.22f }; // bounced off the sand
	float fillStrength = 0.35f;             // 0 = off
	DirectX::XMFLOAT3 fillColor{ 0.80f, 0.86f, 1.0f };
	float fillYaw = 180.0f;                 // degrees round from the sun (180 = from the other side)
	float fillPitch = 20.0f;                // degrees down from level
	// R04 height fog
	bool fogOn = true;
	float fogDensity = 0.016f;              // per metre at ground level
	float fogFalloff = 0.10f;               // 1/m: how fast it thins with height
	float fogStart = 4.0f;                  // metres of clear air in front of the camera
	float fogMaxOpacity = 0.8f;
	DirectX::XMFLOAT3 fogColor{ 0.55f, 0.42f, 0.30f };    // linear light: warm dust
	DirectX::XMFLOAT3 fogSunColor{ 2.4f, 1.55f, 0.75f };  // toward the sun: brighter, golden
	float fogSunPower = 3.5f;               // sun glow sharpness
	// R05 sky reflections
	float envStrength = 0.7f;
	// R02 shadows, R08 subject focus
	ShadowSettings shadow;
	float focusHeight = 1.2f;               // metres above the fighters' feet: where the depth of field focuses
	// R03/R04/R08 post
	PostSettings post;

	DirectX::XMFLOAT3 SunDirection() const; // the way the sun's light travels (from pitch / yaw)
	DirectX::XMFLOAT3 FillDirection() const;
	bool Load(const std::string& path);     // false = file missing / broken: the profile keeps its values
	bool Save(const std::string& path) const;
	void DrawTuningUI(unsigned shadowMapSize = 2048); // the Lighting panel (sun, sky, fill, fog, shadows, post)
	void Validate();                        // clamp everything to the slider ranges (called by Load)
};
