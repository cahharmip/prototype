#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../../Engine/Component/LightComponent.h"
#include "../GameObject/Cube.h"
#include "../GameObject/TestLoadModel.h"
#include "../Camera/MainCamera.h"
#include "../GameObject/DirectionalLight.h"
#include "../../Engine/Core/HitboxDebugRenderer.h"
#include "../GameObject/Player.h"
#include "../GameObject/Enemy.h"
#include "../GameObject/Floor.h"
#include "../GameObject/Arena.h"
#include "../GameObject/BlobShadow.h"
#include "../../Engine/Core/Skybox.h"
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "ScenarioResolver.h"

class DemoScene : public BaseScene {
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
private:
	enum class Flow
	{
		Playing,
		PlayerDown,
		Continue,
		Victory,
		FadeToTitle
	};

	void UpdateFlow(float deltaTime);
	void ChangeFlow(Flow next) { m_flow = next; m_flowTime = 0.0f; }
	void DrawHud();
	void DrawDebugUI();
	float GetPlayerDownProgress() const;

	LightComponent* m_light = nullptr;
	std::unique_ptr<MainCamera>				 m_main_camera = nullptr;
	std::unique_ptr<DirectionalLight>		 m_directional_light = nullptr;
	std::unique_ptr<Player>					 m_player = nullptr;
	std::unique_ptr<Enemy>					 m_enemy = nullptr;
	std::unique_ptr<Floor>					 m_floor = nullptr;
	std::unique_ptr<Arena>					 m_arena = nullptr;
	std::unique_ptr<BlobShadow>				 m_blobShadow = nullptr;
	std::unique_ptr<Skybox>					 m_skybox = nullptr;

	CameraComponent* m_camera = nullptr; //cache camera
	HitboxDebugRenderer m_HitboxDebugRenderer;
	ParticleSystem m_particles;
	ScenarioResolver m_scenarioResolver;
	Player* m_playerPtr = nullptr;
	Enemy* m_enemyPtr = nullptr;
	Arena* m_arenaPtr = nullptr;
	Flow m_flow = Flow::Playing;
	float m_flowTime = 0.0f;
	float m_continueCount = 0.0f;
	std::string m_pendingScene;

	//TUNE
	float m_playerDownSeconds = 5.0f;
	float m_continueSeconds = 10.0f;
	float m_victoryHoldSeconds = 3.0f;
	float m_fadeSeconds = 1.0f;
	float m_drainEnd = 0.55f;
	float m_lidsHalfEnd = 0.25f;
	float m_lidsHoldEnd = 0.70f;
	float m_lidsHalfOpen = 0.4f;
	float m_lidsEffectStart = 0.3f;
	bool m_showHitboxes = false;
	bool m_showPlayerBoxes = true;
	bool m_showEnemyBoxes = true;

	// Pushbox (body circles on the floor), see ResolveBodyPush
	void ResolveBodyPush();
	float m_playerBodyRadius = 0.7f;
	float m_enemyBodyRadius = 1.4f;
	float m_playerPushShare = 0.9f; // the enemy is heavier: the player takes 90% of the overlap
	// closest the two can get = 0.7 + 1.4 = 2.1 m. Enemy combo reaches below that are set to 2.15 (see Enemy.h)

};