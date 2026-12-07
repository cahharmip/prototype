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
	DirectX::XMFLOAT3 playerSpawnPoint{};
	DirectX::XMFLOAT3 enemySpawnPoint{};
	float releaseSeconds = 0.0f;

	DirectX::XMFLOAT2 SpawnDirection() const
	{
		const float dx = enemySpawnPoint.x - playerSpawnPoint.x, dz = enemySpawnPoint.z - playerSpawnPoint.z;
		const float length = sqrtf(dx * dx + dz * dz);
		return { length > 0.001f ? dx / length : 0.0f, length > 0.001f ? dz / length : 1.0f };
	}
	GameObject* Actor(const std::string& name) const;
	const DirectX::XMFLOAT3* SpawnPoint(const std::string& name) const;
};
