#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../../Engine/Component/LightComponent.h"
#include "../Camera/MainCamera.h"
#include "../../Engine/Core/HitboxDebugRenderer.h"
#include "../Actor/Body/ActorBody.h"
#include "../GameObject/Arena.h"
#include "../../Engine/Core/Skybox.h"
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "../../Engine/Core/VfxLibrary.h"
#include "../../Engine/Core/LookProfile.h"
#include "FightTuning.h"
#include "../GameObject/ArenaMover.h"
#include <functional>
#include <random>
#include "ScenarioDirector.h"
#include "ScreenFx.h"
#include "StatusResolver.h"
#include "BodyAura.h"
#include "RageGauge.h"
#include "../Events/EventBus.h"
#include "../Hud/HudGauges.h"
#include "../Actor/Runtime/Actor.h"
#include "../Cutscene/CutscenePlayer.h"

class DemoScene : public BaseScene {
public:
	explicit DemoScene(FightTuning& tuning) : m_tune(tuning) {}
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
protected:
	enum class Flow
	{
		Cutscene,
		Playing,
		PlayerDown,
		Continue,
		Victory,
		FadeToTitle
	};

	void InitEffects(ID3D11Device* device);
	void InitCamera(ID3D11Device* device);
	void InitSkybox(ID3D11Device* device);
	void InitArena(ID3D11Device* device);
	void SpawnActors(ID3D11Device* device);
	void ConnectCamera();
	void ConnectEnemy();
	void InitDirector();
	void InitTestTools();
	void InitHud();
	void StartFlow();
	void UpdateTestTools();
	void UpdateBodies(float realDeltaTime);
	void UpdateCamera(float realDeltaTime);
	void FadeBodiesNearCamera();
	void ResolveHits();
	void UpdateDirector(float realDeltaTime);
	void UpdateHitMotion(float realDeltaTime);
	void UpdateEffects(float realDeltaTime, float gameDeltaTime);
	void FinishTick();
	void UpdateFlow(float deltaTime);
	CutscenePlayer m_cutscenes;
	void SetUpCutscenes();
	static bool SkipPressed();
	bool m_playIntro = true;
	DirectX::XMFLOAT3 m_playerSpawnPoint{ 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_enemySpawnPoint{ 5.0f, 0.0f, 5.0f };
	bool m_enemyWasRoaring = false;
	float m_fightRoarShakeAmplitude = 0.07f;
	float m_roarShakeRampIn = 0.25f;
	void ChangeFlow(Flow next) { m_flow = next; m_flowTime = 0.0f; }
	void DrawHud();
	void DrawDebugUI();
	float GetPlayerDownProgress() const;

	std::unique_ptr<MainCamera>				 m_main_camera = nullptr;
	std::unique_ptr<ActorBody>				 m_enemy = nullptr;
	std::unique_ptr<Arena>					 m_arena = nullptr;
	std::unique_ptr<Skybox>					 m_skybox = nullptr;

	CameraComponent* m_camera = nullptr;
	HitboxDebugRenderer m_HitboxDebugRenderer;
	ParticleSystem m_particles;
	VfxLibrary m_vfx;
	EventBus m_eventBus;
	StatusResolver m_status;
	ScenarioDirector m_director;
	static constexpr const char* kDirectorPath = "Game/Assets/Tuning/director.json";
	static constexpr const char* kCameraPath = "Game/Assets/Tuning/camera.json";
	static constexpr const char* kPlayerActorId = "player";
	std::vector<std::unique_ptr<ActorRuntime>> m_actors;
	std::unique_ptr<ActorRuntime> m_enemyActor;
	void UpdateBehaviors(float realDeltaTime);
	std::vector<HitResult> m_hits;
	GameObject* m_playerBody = nullptr;
	std::function<void(bool scripted, DirectX::XMFLOAT3 move)> m_playerScript;
	float PlayerHpRatio() const;
	bool PlayerDead() const;
	bool FightCenter(DirectX::XMFLOAT3& out) const;
	ActorBody* m_enemyPtr = nullptr;
	Arena* m_arenaPtr = nullptr;
	Flow m_flow = Flow::Playing;
	float m_flowTime = 0.0f;
	float m_continueCount = 0.0f;
	std::string m_pendingScene;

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
	ScreenFx m_screenFx;
	BodyAura m_aura;
	static constexpr const char* kAuraPath = "Game/Assets/Tuning/aura.json";
	RageGauge m_rageGauge;
	static constexpr const char* kRageGaugePath = "Game/Assets/Tuning/rage_gauge.json";
	HudGauges m_hudGauges;
	static constexpr const char* kHudPath = "Game/Assets/Tuning/hud.json";
	GameObject* FindActorBody(const std::string& actorId) const;
	static constexpr const char* kSlowMoProfile = "slowMo";
	float m_emberDebt = 0.0f;
	std::mt19937 m_emberRng{ 7 };
	void UpdateEmbers(float gameDt);
	FightTuning& m_tune;
	LookProfile* m_look = nullptr;
	static constexpr const char* kLookName = "arena";
	std::vector<std::string> m_presetFiles;
	std::string m_fileStatus;
	bool m_lookSlowWasHolding = false;
	void DrawLookFilesUI();
	std::string ReloadTuning();
	void DrawMaterialsUI();

	bool m_lookDev = false;
	void UpdateLookDev();
	void DrawLookDevUI();
	void FireLookHit(int type);
	bool m_lookSlowHold = false;
	float m_lookSlowScale = 0.25f;
	float m_lookDrain = 0.0f;
	bool m_lookRepeat = false;
	int m_lookRepeatType = 1;
	int m_lookRepeatTicks = 60;
	int m_lookTick = 0;
	bool m_lookOrbit = false;
	bool m_lookOrbitWas = false;
	int m_lookOrbitTarget = 0;
	float m_lookOrbitYaw = 180.0f;
	float m_lookOrbitPitch = 8.0f;
	float m_lookOrbitDistance = 1.6f;
	float m_lookOrbitHeight = 1.6f;
	void UpdateLookOrbit();
	bool m_showPlayerBoxes = true;
	bool m_showEnemyBoxes = true;

	ArenaCollider m_playerArenaCollider;
	ArenaCollider m_enemyArenaCollider;
	ArenaCollider ArenaColliderOf(const ActorRuntime& actor) const;
	struct PushTouchedArena { bool player = false, enemy = false; };
	PushTouchedArena ResolveBodyPush(float playerShare);
	void ResolveArenaWalls();
	float m_playerPushShare = 0.9f;

};