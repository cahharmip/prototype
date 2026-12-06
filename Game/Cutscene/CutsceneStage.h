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

// What a cutscene's bars act on: the scene's receivers and its two fighters, by the names a file uses ("player",
// "enemy"), and the two spots they stand on when a fight starts. The scene fills it once its actors exist.
struct CutsceneStage
{
	MainCamera* camera = nullptr;
	GameObject* player = nullptr;
	ActorBody* enemy = nullptr;
	BodyAura* aura = nullptr;
	VfxLibrary* vfx = nullptr;
	StatusResolver* status = nullptr;
	// the player's brain while a cutscene holds him: scripted = his input is off, move = where he walks (0 = stands)
	std::function<void(bool scripted, DirectX::XMFLOAT3 move)> playerScript;
	DirectX::XMFLOAT3 playerSpot{};
	DirectX::XMFLOAT3 enemySpot{};
	// the seconds the end state's camera blends take: the file's release, or its skip value when skipped
	float releaseSeconds = 0.0f;

	// the player spot -> enemy spot direction on the ground (straight ahead +Z when the spots meet)
	DirectX::XMFLOAT2 SpotDirection() const
	{
		const float dx = enemySpot.x - playerSpot.x, dz = enemySpot.z - playerSpot.z;
		const float length = sqrtf(dx * dx + dz * dz);
		return { length > 0.001f ? dx / length : 0.0f, length > 0.001f ? dz / length : 1.0f };
	}
	GameObject* Actor(const std::string& name) const;   // "player" / "enemy"; null = no such actor here
	const DirectX::XMFLOAT3* Spot(const std::string& name) const; // "playerSpot" / "enemySpot"; null = none
};
