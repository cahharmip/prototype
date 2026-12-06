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
#include "../GameObject/StageMover.h"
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
protected: // LookDevScene is a DemoScene in look-dev mode
	enum class Flow
	{
		Cutscene, // a .cutscene plays (the intro; the phase change, started by the Director's phase_line row)
		Playing,
		PlayerDown,
		Continue,
		Victory,
		FadeToTitle
	};

	void UpdateFlow(float deltaTime);
	// the cutscenes (intro, phase change): their bars act on this scene's receivers and fighters
	CutscenePlayer m_cutscenes;
	void SetUpCutscenes(ActorBody* enemy); // the stage (receivers, fighters, spots) and every .cutscene, before the Director loads
	static bool SkipPressed(); // Enter / pad OPTIONS skips a cutscene
	bool m_playIntro = true;              // F1 > Intro: off = straight into the fight
	// where the fighters start a fight (the cutscenes place them here too)
	DirectX::XMFLOAT3 m_playerSpot{ 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_enemySpot{ 5.0f, 0.0f, 5.0f };
	// the roar before each attack in the fight shakes the camera too (lighter than the intro's)
	bool m_enemyWasRoaring = false;
	float m_fightRoarShakeAmplitude = 0.07f;
	float m_roarShakeRampIn = 0.25f;      // seconds to full: the roar swells, the shake follows
	void ChangeFlow(Flow next) { m_flow = next; m_flowTime = 0.0f; }
	void DrawHud();
	void DrawDebugUI();
	float GetPlayerDownProgress() const;

	std::unique_ptr<MainCamera>				 m_main_camera = nullptr;
	std::unique_ptr<ActorBody>				 m_enemy = nullptr;
	std::unique_ptr<Arena>					 m_arena = nullptr;
	std::unique_ptr<Skybox>					 m_skybox = nullptr;

	CameraComponent* m_camera = nullptr; //cache camera
	HitboxDebugRenderer m_HitboxDebugRenderer;
	ParticleSystem m_particles;
	VfxLibrary m_vfx; // VFX: textured effects by name (Game/Assets/Vfx/*.vfx.json), drawn by m_particles
	// D-02 frame flow after the actors moved: Event resolver (hits) -> Status resolver (verdict) -> Director (cues)
	EventBus m_eventBus; // before everything that subscribes: StatChanged from the Status resolver to the HUD gauges
	StatusResolver m_status;
	ScenarioDirector m_director;
	static constexpr const char* kDirectorPath = "Game/Assets/Tuning/director.json";
	static constexpr const char* kCameraPath = "Game/Assets/Tuning/camera.json"; // S9b: the lock-on framing, composer, kicks
	static constexpr const char* kPlayerActorId = "player"; // the actor whose body the camera, HUD and flow follow
	std::vector<std::unique_ptr<ActorRuntime>> m_actors; // every actor file that runs (FightCast); each has its body in m_objects
	std::unique_ptr<ActorRuntime> m_enemyActor; // the enemy's actor: its body (in m_objects) ticks its behavior
	void UpdateActors(float realDeltaTime);
	// the player actor's body (S2b); null when its file is missing or refused: then the fight runs with the enemy
	// alone and everything below tolerates "no player".
	GameObject* m_playerBody = nullptr;
	// the intro's run-in drives the player's brain (scripted, move direction) through its body's motor
	std::function<void(bool scripted, DirectX::XMFLOAT3 move)> m_playerScript;
	float PlayerHpRatio() const;
	bool PlayerDead() const;
	bool FightCenter(DirectX::XMFLOAT3& out) const; // between the fighters, or the one that is there
	ActorBody* m_enemyPtr = nullptr;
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
	// F07 slow-mo look + F10 hurt flash: the Director's cues tell this receiver (D-31); the scene only draws it
	ScreenFx m_screenFx;
	// body auras (Rush stacks, Rage Mode): the Director's aura.Follow tells it; it moves its loops with the bodies
	BodyAura m_aura;
	static constexpr const char* kAuraPath = "Game/Assets/Tuning/aura.json";
	RageGauge m_rageGauge; // the HUD's rage bar look (data); the numbers it shows are the player's attributes
	static constexpr const char* kRageGaugePath = "Game/Assets/Tuning/rage_gauge.json";
	HudGauges m_hudGauges; // which actor's stat each bar shows, where, in what colour (data); they listen to m_eventBus
	static constexpr const char* kHudPath = "Game/Assets/Tuning/hud.json";
	GameObject* FindActorBody(const std::string& actorId) const;
	static constexpr const char* kSlowMoProfile = "slowMo"; // look-dev's slow-mo hold previews the fight's profile
	float m_emberDebt = 0.0f;
	std::mt19937 m_emberRng{ 7 };
	void UpdateEmbers(float gameDt);
	// R09 the look and the game tuning, both data (JSON) and both shared with the look-dev scene
	FightTuning& m_tune;
	LookProfile* m_look = nullptr;                    // the renderer's "arena" profile
	static constexpr const char* kLookName = "arena"; // Game/Assets/Look/arena.look.json
	std::vector<std::string> m_presetFiles;           // the presets folder listing (UI)
	std::string m_fileStatus;                         // the last save / load result, shown in the panels
	bool m_lookSlowWasHolding = false;
	void DrawLookFilesUI();                           // save / reload / presets of the look + the tuning
	std::string ReloadTuning();                       // fight.json again; the status line for the panel
	void DrawMaterialsUI();

	// Look-dev mode (LookDevScene): the same arena and fighters, the enemy idle (no target = its state machine
	// stays in Idle), no intro, no flow. Effects are fired by hand through the REAL paths (the hit resolver and
	// the HUD layers), so what you see is what the fight shows. F1 > Look-dev.
	bool m_lookDev = false;
	void UpdateLookDev();
	void DrawLookDevUI();
	void FireLookHit(int type);           // 0 enemy hits player, 1 player hits enemy, 2 counter, 3 perfect dodge, 4 absorbed
	bool m_lookSlowHold = false;          // hold the world at the slow-motion scale (and play the F07 profile)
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

	// Pushbox (body circles on the floor), see ResolveBodyPush. The circles are each fighter's body (its actor's
	// bodyRadius / bodyHeight stats): the same radius meets the arena walls and sizes the camera fade.
	StageBody m_playerStageBody;
	StageBody m_enemyStageBody;
	StageBody StageBodyOf(const ActorRuntime& actor) const;
	// who the stage stopped, turned or pushed out while being pushed (StageMover::Move's answer for each)
	struct PushTouchedStage { bool player = false, enemy = false; };
	PushTouchedStage ResolveBodyPush(float playerShare);
	void ResolveWalls();
	float m_playerPushShare = 0.9f; // the enemy is heavier: the player takes 90% of the overlap
	// closest the two can get = the player's + the enemy's stageCollision radius. Enemy combo reaches shorter than
	// that are set just past it (the closeReach tracking windows' reach in attack_pattern3.timeline)

};