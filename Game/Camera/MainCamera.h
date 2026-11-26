#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/CameraComponent.h"
#include "../../Engine/Component/HitData.h"
#include "../../Engine/Core/Perlin1D.h"
#include "../../Engine/Component/StateMachine.h"
#include <functional>

class MainCamera : public GameObject //!!We don't need to draw camera so don't put it in object_list!!
{
public:
	enum class State { FreeCamera, LockOn, Counter, EventFocus, Cinematic };

	using LockSource = std::function<bool()>;

	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;

	// Player/Enemy targets to orbit and, in lock mode, frame together. Raw pointers: DemoScene owns the lifetime.
	void SetTargets(GameObject* player, GameObject* enemy) { m_player = player; m_enemy = enemy; }
	void SetLockSource(LockSource source) { m_lockSource = source; }

	void PlayCounterImpact() { m_counterProperties.impactTime = 0.0f; }

	void PlayCounterEvent(GameObject* attacker, GameObject* victim, float holdSeconds);
	void PlayDodgeZoom(float holdSeconds) { m_dodgeZoomProperties.time = 0.0f; m_dodgeZoomProperties.holdSeconds = holdSeconds; }
	void FocusOn(GameObject* target);
	void DrawTuningUI();

	// Cinematic (the intro): the scene picks the shots. A shot = a fixed eye looking at a target (followed every
	// frame, + height), blended from what's on screen over blendSeconds. EndCinematic hands back to the free camera,
	// blending over blendSeconds, with the free camera's yaw set to freeYawDeg (where its orbit starts).
	void BeginCinematic() { m_cinematic.active = true; }
	void SetCinematicShot(DirectX::XMFLOAT3 eye, GameObject* lookTarget, float lookHeight, float blendSeconds);
	void EndCinematic(float blendSeconds, float freeYawDeg);
	bool IsCinematic() const { return m_cinematic.active; }
	// Layers on top of any state: shake (full for `sustain` of the time, then fades to 0) and a field-of-view blend.
	void Shake(float seconds, float amplitude, float sustain = 0.0f, float rampIn = 0.0f); // rampIn: seconds to reach full
	void BlendFov(float degrees, float seconds);
	// Kick: shoved `peak` metres sideways on screen (side -1 = left, +1 = right) and springs back: a damped spring,
	// one push and a small bounce. Same layer as the shake: the framing itself is untouched.
	void KickSideways(float side, float peak);
	float BaseFov() const { return m_baseFov; }

private:

	// One camera framing = everything the screen needs. Every state builds one Orbit and hands it to ApplyOrbit().
	// Rule: a state never moves the camera any other way, so there is only one place where the position is computed.
	struct Orbit
	{
		DirectX::XMFLOAT3 pivot{};  // the point the camera LOOKS at (not the camera position)
		float yaw = 0.0f;           // degrees, 0 = looking toward +Z
		float pitch = 0.0f;         // degrees, + = looking up
		float distance = 3.0f;      // pivot -> camera
	};

	struct FreeCameraProperties
	{
		float lookSpeed = 0.15f;
		float padLookSpeed = 150.0f; // degrees per second at full right-stick tilt
		float orbitDistance = 3.0f;  // base distance from pivot when not locked / not separated
		float pivotHeight = 1.0f;    // look slightly above ground (roughly chest height), not at the feet
		float maxPitch = 15.0f;      // "peak point" - stop just short of the pole where yaw becomes degenerate and the camera flips
		float minPitch = -70.0f;     // don't dip below this (avoids an awkward up-from-underground angle)
	};

	struct LockOnProperties
	{
		// Where the camera sits, in the player's own space while facing the enemy (world units from the player's feet)
		float side = 0.6f;            // + = right shoulder, - = left shoulder
		float up = 1.8f;              // height above the player's feet
		float back = 1.9f;            // behind the player
		float enemyLookHeight = 1.2f; // the camera looks at the enemy's chest, not its feet
	};

	// R10 follow damping (スムースダンプ / critically damped spring, like Unity's SmoothDamp, from Game Programming
	// Gems 4 "Critically Damped Ease-In/Ease-Out Smoothing"). The free + lock-on cameras chase their target with a
	// spring instead of sitting on it: it starts and stops gently, keeps its speed when the target turns, and works
	// the same at any frame time. Values = seconds to (about) catch up; 0 = rigid (the old behaviour).
	struct FollowDampingProperties
	{
		float pivotSmoothXZ = 0.12f;   // ground plane: short, so the player never drifts far off centre
		float pivotSmoothY = 0.25f;    // height: slower, so jumps and hit bounces don't jerk the view
		float angleSmooth = 0.05f;     // free camera yaw / pitch: the mouse and stick still feel direct
		float lockAngleSmooth = 0.15f; // lock-on: the axis swings smoothly when the enemy moves past
		float distanceSmooth = 0.2f;
	};
	struct OrbitDamper
	{
		Orbit shown;     // the damped framing
		Orbit velocity;  // per-field speed (units / s, degrees / s)
		bool valid = false; // false = the next DampOrbit snaps to the target (set on state enter: the enter blend does the change)
	};

	struct CounterProperties
	{
		Orbit base;                      // the framing on screen when the counter started; never changed during the counter
		// Counter beats 1
		float impactTime = -1.0f;        // real seconds since the impact; < 0 = not playing
		float shakeSeconds = 0.5f;
		float shakeAmplitude = 1.0f;    // world units
		Perlin1D shakeNoise;             // GP11 trauma-shake noise (smooth, never repeats)
		PerlinConfig shakeConfig{ 8.0f, 1.0f, 2 }; // TUNE: frequency 10, 2 octaves, same as GP11
		float zoomSeconds = 0.6f;
		float zoomAmount = 1.2f;
		float impactYawDegrees = 0.0f;   // TUNE: extra yaw at the peak of the zoom (0 -> peak -> 0, so it never snaps)
		// Counter beats 2-3
		GameObject* shotA = nullptr;
		GameObject* shotB = nullptr;
		float shotTime = -1.0f;
		float shotHoldSeconds = 0.0f;
		float shotBlendInSeconds = 0.25f;
		float shotBlendOutSeconds = 0.5f;
		float shotYawOffset = 90.0f;
		float shotPitch = 8.0f;
		float shotDistance = 3.5f;
		float shotHeight = 1.0f;
	};

	struct EventFocusProperties
	{
		Orbit base;                  // the framing on screen when the focus started
		float orbitDistance = 5.0f;  // distance at the end of the blend
		float focusTime = 0.0f;
		float focusBlendSeconds = 0.8f;
		float focusHeight = 2.0f;
		float focusPitch = 5.0f;
		float focusOrbitDegPerSec = 12.0f;
		GameObject* focusTarget = nullptr;
	};

	struct DodgeZoomProperties
	{
		float time = -1.0f;         // real seconds since the perfect dodge; < 0 = not playing
		float holdSeconds = 0.6f;   // set by PlayDodgeZoom (the slow-mo length)
		float inSeconds = 0.12f;
		float outSeconds = 0.35f;
		float zoomAmount = 0.2f;    // world units closer at full zoom
		float minDistance = 0.1f;   // never closer than this to the pivot
		float weight = 0.5f;        // 0 = normal, 1 = full zoom (written by UpdateDodgeZoom)
	};

	struct CinematicProperties
	{
		bool active = false;
		DirectX::XMFLOAT3 eye{};
		GameObject* lookTarget = nullptr;
		float lookHeight = 1.0f;
		Orbit from;               // on screen when the shot was set
		bool hasFrom = false;
		float time = 0.0f;
		float blendSeconds = 0.0f; // 0 = cut
	};
	struct ShakeProperties
	{
		float time = -1.0f;        // real seconds; < 0 = off
		float seconds = 0.5f;
		float amplitude = 0.3f;    // world units the pivot moves
		float sustain = 0.0f;      // 0..1 of the time at full strength before it fades
		float rampIn = 0.0f;       // seconds from 0 to full strength
		Perlin1D noise{ 777 };
		PerlinConfig config{ 12.0f, 1.0f, 2 };
	};
	struct KickProperties
	{
		DirectX::XMFLOAT3 offset{};
		DirectX::XMFLOAT3 velocity{};
		float frequency = 7.0f;    // Hz of the spring
		float damping = 0.35f;     // 0 = bounces forever, 1 = no bounce
	};
	struct FovBlend
	{
		float from = 70.0f, to = 70.0f;
		float time = -1.0f, seconds = 0.0f;
	};

	void SetupStateMachine();
	void UpdateDodgeZoom(float deltaTime);
	void UpdateShakeAndFov(float deltaTime);

	// The only function that moves the camera. Also remembers the result, so the next state can start from it.
	void ApplyOrbit(const Orbit& orbit);
	// Short blend when a state is entered: from what was on screen to the new state's target.
	void BeginEnterBlend();
	void ApplyWithEnterBlend(const Orbit& target, float deltaTime);
	static Orbit LerpOrbit(const Orbit& from, const Orbit& to, float t);
	// R10: the target framing, chased by the follow damper (yaw the short way round)
	Orbit DampOrbit(const Orbit& target, float angleSmooth, float deltaTime);
	static float SmoothDamp(float current, float target, float& velocity, float smoothTime, float deltaTime);
	static float ShortestAngle(float fromDeg, float toDeg);
	// Camera at `eye` looking at `look`, written as an Orbit (pivot = look), so blends and zooms keep working.
	static Orbit OrbitFromLook(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look);

	bool IsLockedOn() const { return m_lockSource != nullptr && m_lockSource(); }

	CameraComponent* m_camera = nullptr;
	StateMachine<State>* m_stateMachine = nullptr;
	GameObject* m_player = nullptr;
	GameObject* m_enemy = nullptr;
	LockSource m_lockSource = nullptr;

	Orbit m_lastOrbit;               // what is on screen now (written by ApplyOrbit)
	bool m_hasLastOrbit = false;     // false until the first ApplyOrbit: nothing to blend from yet
	Orbit m_enterFrom;
	float m_enterBlendTime = -1.0f;  // < 0 = no enter blend running
	float m_enterBlendSeconds = 0.2f;
	float m_nextEnterBlendSeconds = -1.0f; // > 0: the next enter blend uses this once (the end of a cinematic)
	float m_activeEnterBlendSeconds = 0.2f;
	CinematicProperties m_cinematic;
	ShakeProperties m_shake;
	FovBlend m_fov;
	KickProperties m_kick;
	float m_baseFov = 70.0f;

	FreeCameraProperties m_freeCameraProperties;
	LockOnProperties m_lockOnProperties;
	FollowDampingProperties m_followDamping;
	OrbitDamper m_damper;
	EventFocusProperties m_eventFocusProperties;
	CounterProperties m_counterProperties;
	DodgeZoomProperties m_dodgeZoomProperties;
};
