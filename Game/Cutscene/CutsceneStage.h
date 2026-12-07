#pragma once
#include <DirectXMath.h>
#include <cmath>
#include <functional>
#include <string>

class BodyAura;
class ActorBody;
class GameObject;
class MainCamera;
class StatusResolver;
class VfxLibrary;

struct CutsceneStage
{
	MainCamera* camera = nullptr;
	GameObject* player = nullptr;
	ActorBody* enemy = nullptr;
	BodyAura* aura = nullptr;
	VfxLibrary* vfx = nullptr;
	StatusResolver* status = nullptr;
	std::function<void(bool scripted, DirectX::XMFLOAT3 move)> playerScript;
	DirectX::XMFLOAT3 playerSpot{};
	DirectX::XMFLOAT3 enemySpot{};
	float releaseSeconds = 0.0f;

	DirectX::XMFLOAT2 SpotDirection() const
	{
		const float dx = enemySpot.x - playerSpot.x, dz = enemySpot.z - playerSpot.z;
		const float length = sqrtf(dx * dx + dz * dz);
		return { length > 0.001f ? dx / length : 0.0f, length > 0.001f ? dz / length : 1.0f };
	}
	GameObject* Actor(const std::string& name) const;
	const DirectX::XMFLOAT3* Spot(const std::string& name) const;
};
