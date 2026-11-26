#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../../Engine/Component/LightComponent.h"
#include "../GameObject/Cube.h"
#include "../Camera/MainCamera.h"
#include "../GameObject/DirectionalLight.h"
#include "../../Engine/Core/HitboxDebugRenderer.h"
#include "../GameObject/Enemy.h"
#include "../GameObject/Floor.h"
#include "../GameObject/Arena.h"
#include "../GameObject/BlobShadow.h"
#include "../../Engine/Core/Skybox.h"
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "../../Engine/Core/VfxLibrary.h"
#include "../../Engine/Core/LookProfile.h"
#include "FightTuning.h"
#include <functional>
#include <random>
#include "ScenarioDirector.h"
#include "StatusResolver.h"
#include "../Actor/Runtime/Actor.h"

class DemoScene : public BaseScene {
public:
	// R09: the game-side tuning is owned by Game and shared with the look-dev scene (was: static inline members)
	explicit DemoScene(FightTuning& tuning) : m_tune(tuning) {}
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
protected: // LookDevScene is a DemoScene in look-dev mode
	enum class Flow
	{
		Intro,
		Playing,
		PlayerDown,
		Continue,
		Victory,
		FadeToTitle
	};

	void UpdateFlow(float deltaTime);
	// Intro: the player runs in, the enemy drops from the sky (shake), the camera pushes in (FOV) while it roars
	// (shake), then the camera goes back to normal and the fight starts. Steps in order:
	enum class IntroStep { PlayerEnter, PlayerSettle, EnemyFall, Landed, Roar, Release };
	void StartIntro();
	void UpdateIntro(float deltaTime);
	void SetIntroStep(IntroStep step) { m_introStep = step; m_introTime = 0.0f; }
	IntroStep m_introStep = IntroStep::PlayerEnter;
	float m_introTime = 0.0f;
	float m_enemyFallSpeed = 0.0f;
	bool m_playIntro = true;              // F1 > Intro: off = straight into the fight
	// TUNE (F1 > Intro)
	DirectX::XMFLOAT3 m_playerSpot{ 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_enemySpot{ 5.0f, 0.0f, 5.0f };
	float m_playerEnterDistance = 6.0f;   // starts this far behind his spot (away from the enemy) and runs in
	float m_settleSeconds = 0.4f;
	float m_dropHeight = 18.0f;
	float m_dropGravity = 45.0f;          // m/s^2: 18 m takes ~0.9 s
	float m_landShakeSeconds = 0.6f;
	float m_landShakeAmplitude = 0.35f;
	float m_landHoldSeconds = 0.5f;       // after the landing, before the roar
	float m_roarFov = 42.0f;              // the push-in during the roar (normal 70)
	float m_roarFovSeconds = 0.5f;
	float m_roarShakeAmplitude = 0.12f;
	float m_releaseSeconds = 0.9f;        // camera back to normal
	// the roar before each attack in the fight shakes the camera too (lighter than the intro's)
	bool m_enemyWasRoaring = false;
	float m_fightRoarShakeAmplitude = 0.07f;
	float m_roarShakeRampIn = 0.25f;      // seconds to full: the roar swells, the shake follows (intro too)
	void ChangeFlow(Flow next) { m_flow = next; m_flowTime = 0.0f; }
	void DrawHud();
	void DrawDebugUI();
	float GetPlayerDownProgress() const;

	std::unique_ptr<MainCamera>				 m_main_camera = nullptr;
	std::unique_ptr<Enemy>					 m_enemy = nullptr;
	std::unique_ptr<Floor>					 m_floor = nullptr;
	std::unique_ptr<Arena>					 m_arena = nullptr;
	std::unique_ptr<BlobShadow>				 m_blobShadow = nullptr;
	std::unique_ptr<Skybox>					 m_skybox = nullptr;

	CameraComponent* m_camera = nullptr; //cache camera
	HitboxDebugRenderer m_HitboxDebugRenderer;
	ParticleSystem m_particles;
	VfxLibrary m_vfx; // VFX: textured effects by name (Game/Assets/Vfx/*.vfx.json), drawn by m_particles
	// D-02 frame flow after the actors moved: Event resolver (hits) -> Status resolver (verdict) -> Director (cues)
	StatusResolver m_status;
	ScenarioDirector m_director;
	static constexpr const char* kStatusPath = "Game/Assets/Tuning/status.json";
	static constexpr const char* kDirectorPath = "Game/Assets/Tuning/director.json";
	static constexpr const char* kActorsFolder = "Game/Assets/Actors/";
	static constexpr const char* kPlayerActorId = "player"; // the actor whose body the camera, HUD and flow follow
	std::vector<std::unique_ptr<ActorRuntime>> m_actors; // every actor file; each has its body in m_objects
	void UpdateActors(float realDeltaTime);
	// the player actor's body (S2b); null when its file is missing or refused: then the fight runs with the enemy
	// alone and everything below tolerates "no player".
	GameObject* m_playerBody = nullptr;
	// the intro's run-in drives the player's brain (scripted, move direction) through its body's motor
	std::function<void(bool scripted, DirectX::XMFLOAT3 move)> m_playerScript;
	float PlayerHpRatio() const;
	bool PlayerDead() const;
	bool FightCenter(DirectX::XMFLOAT3& out) const; // between the fighters, or the one that is there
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
	// F07 slow-mo clarity layer (Bayonetta's Witch Time idea): while the world is slowed, it loses colour and the
	// screen edges darken to the game's purple, so slow motion reads as a deliberate reward, never as frame drops.
	float m_slowClarity = 0.0f;           // 0..1, eased per tick toward how slowed the world is
	void UpdateSlowClarity();
	// F10 damage feedback: the player's HP drops -> the screen edges flash red, peak then fade (frames)
	float m_lastPlayerHp = 1.0f;
	int m_hurtFlashAge = -1;              // ticks since the hit, -1 = none
	void DrawEdgeBands(struct ImDrawList* dl, DirectX::XMFLOAT3 color, float alpha) const;
	void DrawSlowVignette(struct ImDrawList* dl) const;
	GameObject* m_blobPtr = nullptr;
	float m_emberDebt = 0.0f;
	std::mt19937 m_emberRng{ 7 };
	void UpdateEmbers(float gameDt);
	// R09 the look and the game tuning, both data (JSON) and both shared with the look-dev scene
	FightTuning& m_tune;
	LookProfile* m_look = nullptr;                    // the renderer's "arena" profile
	static constexpr const char* kLookName = "arena"; // Game/Assets/Look/arena.look.json
	static constexpr const char* kTuningPath = "Game/Assets/Tuning/fight.json";
	std::vector<std::string> m_presetFiles;           // the presets folder listing (UI)
	std::string m_fileStatus;                         // the last save / load result, shown in the panels
	bool m_lookSlowWasHolding = false;
	void DrawLookFilesUI();                           // save / reload / presets of the look + the tuning
	void DrawMaterialsUI();

	// Look-dev mode (LookDevScene): the same arena and fighters, the enemy idle (no target = its state machine
	// stays in Idle), no intro, no flow. Effects are fired by hand through the REAL paths (the hit resolver and
	// the HUD layers), so what you see is what the fight shows. F1 > Look-dev.
	bool m_lookDev = false;
	void UpdateLookDev();
	void DrawLookDevUI();
	void FireLookHit(int type);           // 0 enemy hits player, 1 player hits enemy, 2 counter, 3 perfect dodge, 4 absorbed
	bool m_lookSlowHold = false;          // hold the world at the slow-motion scale (the F07 layer follows)
	float m_lookSlowScale = 0.25f;
	float m_lookDrain = 0.0f;             // preview the player-down colour drain, 0..1 (0 = off)
	bool m_lookRepeat = false;            // fire the chosen hit again every m_lookRepeatTicks
	int m_lookRepeatType = 1;
	int m_lookRepeatTicks = 60;
	int m_lookTick = 0;
	// look-dev orbit camera: circle a fighter to judge faces / skin / materials up close (the intro's cinematic shot)
	bool m_lookOrbit = false;
	bool m_lookOrbitWas = false;
	int m_lookOrbitTarget = 0;      // 0 player, 1 enemy
	float m_lookOrbitYaw = 180.0f;  // degrees round the target, 0 = its +z
	float m_lookOrbitPitch = 8.0f;  // degrees up
	float m_lookOrbitDistance = 1.6f;
	float m_lookOrbitHeight = 1.6f; // what it looks at, above the feet
	void UpdateLookOrbit();
	bool m_showPlayerBoxes = true;
	bool m_showEnemyBoxes = true;

	// Pushbox (body circles on the floor), see ResolveBodyPush
	void ResolveBodyPush(float playerShare);
	float m_playerBodyRadius = 0.7f;
	float m_enemyBodyRadius = 1.4f;
	float m_playerHeight = 1.8f; // R11b: body heights for the camera fade
	float m_enemyHeight = 3.0f;
	// R11b: the fighters are kept inside the arena walls (two spheres up the body, pushed out sideways). Before
	// this they walked through walls and the camera arm started inside them.
	// Off by default in S1: with proto/main's body radii (0.7 / 1.4 m) the enemy's spawn spot already touches the
	// arena geometry and would be pushed 0.5 m on tick 0 (a gameplay change this slice must not make). The Director
	// turns it on together with the pushbox he wants (R11 was tuned with 0.3 / 0.8 m).
	bool m_keepInsideWalls = false; // TUNE in F1 > Body push
	float m_wallProbeLow = 0.5f;  // m above the feet
	float m_wallProbeHigh = 1.3f;
	void ResolveWalls();
	bool KeepInsideWalls(GameObject* who, float radius);
	float m_playerPushShare = 0.9f; // the enemy is heavier: the player takes 90% of the overlap
	// closest the two can get = 0.7 + 1.4 = 2.1 m. Enemy combo reaches below that are set to 2.15 (see Enemy.h)

};