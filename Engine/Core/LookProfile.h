#pragma once
#include "../pch.h"
#include "ShadowMap.h"
#include "PostProcess.h"

struct LookProfile
{
	float sunPitch = 26.0f;
	float sunYaw = -135.0f;
	DirectX::XMFLOAT3 sunColor{ 1.0f, 0.82f, 0.6f };
	float sunIntensity = 1.6f;
	DirectX::XMFLOAT3 ambient{ 0.15f, 0.15f, 0.15f };
	float hemiStrength = 0.195f;
	DirectX::XMFLOAT3 skyColor{ 0.50f, 0.52f, 0.58f };
	DirectX::XMFLOAT3 groundColor{ 0.55f, 0.38f, 0.22f };
	float fillStrength = 0.35f;
	DirectX::XMFLOAT3 fillColor{ 0.80f, 0.86f, 1.0f };
	float fillYaw = 180.0f;
	float fillPitch = 20.0f;
	bool fogOn = true;
	float fogDensity = 0.016f;
	float fogFalloff = 0.10f;
	float fogStart = 4.0f;
	float fogMaxOpacity = 0.8f;
	DirectX::XMFLOAT3 fogColor{ 0.55f, 0.42f, 0.30f };
	DirectX::XMFLOAT3 fogSunColor{ 2.4f, 1.55f, 0.75f };
	float fogSunPower = 3.5f;
	float envStrength = 0.7f;
	ShadowSettings shadow;
	float focusHeight = 1.2f;
	PostSettings post;

	DirectX::XMFLOAT3 SunDirection() const;
	DirectX::XMFLOAT3 FillDirection() const;
	bool Load(const std::string& path);
	bool Save(const std::string& path) const;
	void DrawTuningUI(unsigned shadowMapSize = 2048);
	void Validate();
};
