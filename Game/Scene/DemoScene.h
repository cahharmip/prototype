#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../../Engine/Component/LightComponent.h"
#include "../GameObject/Cube.h"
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
#include "../../Engine/Core/ShadowMap.h"
#include <random>
#include "ScenarioResolver.h"

class DemoScene : public BaseScene {
public:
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
	// F07 slow-mo clarity layer (Bayonetta's Witch Time idea): while the world is slowed, it loses colour and the
	// screen edges darken to the game's purple, so slow motion reads as a deliberate reward, never as frame drops.
	float m_slowClarity = 0.0f;           // 0..1, eased per tick toward how slowed the world is
	static inline int m_clarityInFrames = 4;            // TUNE: ticks to reach full (fast in: it has to land with the hit)
	static inline int m_clarityOutFrames = 12;          // TUNE: ticks to fade out (slow out: no pop back)
	static inline float m_slowSaturation = 0.35f;       // TUNE: colour left at full slow-mo (1 = no change)
	static inline float m_vignetteStrength = 0.75f;     // TUNE: edge darkness at full slow-mo
	static inline float m_vignetteWidth = 0.22f;        // TUNE: share of the screen each edge band covers
	static inline DirectX::XMFLOAT3 m_vignetteColor{ 0.18f, 0.05f, 0.28f }; // TUNE: the HUD's purple, darkened
	void UpdateSlowClarity();
	// F10 damage feedback: the player's HP drops -> the screen edges flash red, peak then fade (frames)
	float m_lastPlayerHp = 1.0f;
	int m_hurtFlashAge = -1;              // ticks since the hit, -1 = none
	static inline int m_hurtFlashFrames = 20;           // TUNE
	static inline float m_hurtFlashStrength = 0.65f;    // TUNE: edge alpha at the peak
	static inline DirectX::XMFLOAT3 m_hurtFlashColor{ 0.75f, 0.02f, 0.02f }; // TUNE
	void DrawEdgeBands(struct ImDrawList* dl, DirectX::XMFLOAT3 color, float alpha) const;
	void DrawSlowVignette(struct ImDrawList* dl) const;
	// Extra lighting (TUNE in F1 > Lighting; strength 0 = the old single light)
	static inline float m_hemiStrength = 0.195f;
	static inline DirectX::XMFLOAT3 m_skyColor{ 0.50f, 0.52f, 0.58f };    // cool, from above
	static inline DirectX::XMFLOAT3 m_groundColor{ 0.55f, 0.38f, 0.22f }; // warm, bounced off the sand
	static inline float m_fillStrength = 0.35f;
	static inline DirectX::XMFLOAT3 m_fillColorRGB{ 0.80f, 0.86f, 1.0f };
	static inline float m_fillYaw = 180.0f;   // degrees round from the main light (180 = from the other side)
	static inline float m_fillPitch = 20.0f;  // degrees down from level
	// R02 sun + shadow map (TUNE in F1 > Lighting). A lower sun = longer shadows, more shape on the bodies.
	// R08 default look = gladiator dusk (the director's reference): a low warm sun BEHIND the action, toward the
	// camera at the start, so the fighters are back-lit and the haze glows
	static inline float m_sunPitch = 26.0f;   // degrees down from level (90 = straight down; the old light was 70)
	static inline float m_sunYaw = -135.0f;   // degrees round the arena: from beyond the enemy's start spot
	static inline DirectX::XMFLOAT3 m_sunColor{ 1.0f, 0.82f, 0.6f }; // R08: linear light: late-afternoon gold
	static inline float m_sunIntensity = 1.6f;
	static inline ShadowMap m_shadow;
	GameObject* m_blobPtr = nullptr;
	static inline bool m_blobWithShadows = false; // the fake blob under the player, kept or hidden when real shadows are on
	void DrawShadowPass();
	// R08 ambient embers: glowing flecks drifting up through the air around the fight (always, not on hits)
	static inline bool m_embersOn = true;
	static inline float m_embersPerSecond = 30.0f;
	static inline float m_embersRadius = 14.0f;   // metres around the fighters
	static inline float m_embersRise = 0.5f;      // metres per second, upward
	static inline DirectX::XMFLOAT3 m_emberColor{ 1.0f, 0.42f, 0.12f };
	float m_emberDebt = 0.0f;
	std::mt19937 m_emberRng{ 7 };
	void UpdateEmbers(float gameDt);
	// R04 height fog (TUNE in F1 > Lighting): dusty air over the sand, sun-coloured toward the sun
	static inline bool m_fogOn = true;
	static inline float m_fogDensity = 0.016f;          // per metre at ground level
	static inline float m_fogFalloff = 0.10f;           // 1/m: how fast it thins with height
	static inline float m_fogStart = 4.0f;              // metres of clear air in front of the camera (the fighters stay crisp)
	static inline float m_fogMaxOpacity = 0.8f;
	static inline DirectX::XMFLOAT3 m_fogColor{ 0.55f, 0.42f, 0.30f };    // linear light: warm dust
	static inline DirectX::XMFLOAT3 m_fogSunColor{ 2.4f, 1.55f, 0.75f }; // toward the sun: brighter, more golden
	static inline float m_fogSunPower = 3.5f;           // sun glow sharpness
	// R05 materials (TUNE in F1 > Materials): shared by every lit mesh
	static inline float m_envStrength = 0.7f;           // sky reflections
	static inline int m_materialView = 0;               // debug: 0 lit, 1 normals, 2 roughness, 3 F0, 4-7 one term
	void DrawMaterialsUI();
	static inline bool m_flipNormalGreen = false;       // normal map convention (OpenGL vs DirectX)
	// The look settings above marked static inline are SHARED by the fight and the look-dev scene (two scene
	// objects): what you tune in one is what the other shows.

	// Look-dev mode (LookDevScene): the same arena and fighters, the enemy idle (no target = its state machine
	// stays in Idle), no intro, no flow. Effects are fired by hand through the REAL paths (the hit resolver and
	// the HUD layers), so what you see is what the fight shows. F1 > Look-dev.
	bool m_lookDev = false;
	void UpdateLookDev();
	void DrawLookDevUI();
	void FireLookHit(int type);           // 0 enemy hits player, 1 player hits enemy, 2 counter, 3 perfect dodge, 4 absorbed
	void ApplyLookPreset(int preset);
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
	void ResolveBodyPush();
	float m_playerBodyRadius = 0.7f;
	float m_enemyBodyRadius = 1.4f;
	float m_playerPushShare = 0.9f; // the enemy is heavier: the player takes 90% of the overlap
	// closest the two can get = 0.7 + 1.4 = 2.1 m. Enemy combo reaches below that are set to 2.15 (see Enemy.h)

};