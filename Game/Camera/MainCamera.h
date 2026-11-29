#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/CameraComponent.h"
#include "../../Engine/Component/HitData.h"
#include "../../Engine/Core/Perlin1D.h"
#include "../../Engine/Component/StateMachine.h"
#include "CameraImpulses.h"
#include "CameraTuning.h"
#include "FramingLayer.h"
#include "LockOnRig.h"
#include <functional>
#include <string>

class StaticCollisionMesh;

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
	// R11: what the camera arm collides with (nullptr = nothing) and the enemy's body radius (a vertical cylinder)
	void SetCollisionWorld(const StaticCollisionMesh* world) { m_collisionWorld = world; }
	void SetEnemyBody(float radius, float height) { m_collision.enemyRadius = radius; m_collision.enemyHeight = height; } // R11c: one source (the scene)
	// R11b: 1 = solid .. 0 = gone, for a vertical body (feet position, radius, height) near this frame's eye
	float OcclusionFade(const DirectX::XMFLOAT3& feet, float radius, float height) const;

	void PlayCounterImpact() { m_counterProperties.impactTime = 0.0f; }

	void PlayCounterEvent(GameObject* attacker, GameObject* victim, float holdSeconds);
	// (Shake: the offset is added after the arm collision; above ~0.1 m it can reach past a wall outside cinematics)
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

	// S9b (D-82): the lock-on framing / composer / impulse numbers (camera.json). A refused file keeps the last good one;
	// with none ever loaded, lock-on is a plain follow camera on the player -> enemy axis.
	bool LoadTuning(const std::string& path);
	bool TuningLoaded() const { return m_tuning.loaded; }
	bool HasKick(const std::string& id) const { return m_tuning.FindKick(id) != nullptr; }
	// the Director's verb camera.Kick(name): the camera plays that named shape from camera.json (D-04: it decides how)
	void Kick(const std::string& id);
	bool HasFramingProfile(const std::string& id) const { return m_tuning.FindFramingProfile(id) != nullptr; }
	// the Director's verb camera.Frame(name): that framing profile from camera.json on top of the lock-on framing.
	// subject = whose open attack box a leaning profile favours. Presentation only: the move basis never sees it.
	void Frame(const std::string& id, const GameObject* subject);
	// the Director's verb camera.Release(name): that profile fades out now (a profile not running: nothing happens)
	void ReleaseFraming(const std::string& id) { m_framing.Release(id); }
	// width / height of the view: the composer's zones are on the screen, so it needs the screen's width
	void SetAspect(float aspect) { m_aspect = aspect; }
	// what the composer did this frame (null while it isn't running): the tuning panel and the scratch logs read it
	const LockOnRig::Readout* LockReadout() const { return m_lockRigRan ? &m_lockRig.Last() : nullptr; }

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

	// R10 follow damping (スムースダンプ / critically damped spring, like Unity's SmoothDamp, from Game Programming
	// Gems 4 "Critically Damped Ease-In/Ease-Out Smoothing"). The free + lock-on cameras chase their target with a
	// spring instead of sitting on it: it starts and stops gently, keeps its speed when the target turns, and works
	// the same at any frame time. Values = seconds to (about) catch up; 0 = rigid (the old behaviour).
	struct FollowDampingProperties
	{
		float pivotSmoothXZ = 0.12f;   // ground plane: short, so the player never drifts far off centre
		float pivotSmoothY = 0.25f;    // height: slower, so jumps and hit bounces don't jerk the view
		float angleSmooth = 0.0f;      // free camera yaw / pitch: 0 = mouse 1:1 (R10b: aim must match the move direction)
		float distanceSmooth = 0.2f;
	};
	// S9b: the R10-style springs the lock-on rig rides on (their times are camera.json lockOn.springs): the player
	// point it orbits, the B framing values, the pitch. The composer reads the damped rig.
	struct LockFollow
	{
		DirectX::XMFLOAT3 anchor{}, anchorVelocity{};
		LockOnRig::Shot shot, shotVelocity;
		float pitch = 0.0f, pitchVelocity = 0.0f;
		// the framing layer's lean: look point minus the enemy's own look point, on the framing spring (a swinging
		// attack box would drag the composed point around frame by frame)
		DirectX::XMFLOAT3 lean{}, leanVelocity{};
		bool valid = false; // false = the next frame starts the rig fresh (lock-on entered, the enemy came back)
	};
	// R11 camera collision (スプリングアーム / spring arm, like Unreal's USpringArmComponent): an arm from the
	// player's chest to where the framing puts the camera. Geometry or the enemy's body in the way: the arm
	// shortens AT ONCE (fast in: never see through a wall), then grows back slowly (slow out: no popping).
	// R11b (review 6): the arm's root is the LOOK point (free, counter, focus: the camera slides along its own view
	// line, like Unreal) or the player's chest (lock-on: the look point is the enemy). The wall limit is a damped
	// CAP on the arm length, not "metres shorter": a zoom inside the cap plays 1:1, a blocked one stops at the wall.
	struct CollisionProperties
	{
		bool enabled = true;
		float probeRadius = 0.25f;   // the camera's size: keeps the near plane (corner 0.18 m at FOV 70) off the wall
		float anchorHeight = 1.0f;   // the player's chest: lock-on root, and the start of the ray that checks the look point
		float outSmooth = 0.35f;     // seconds to grow back (SmoothDamp)
		bool enemyBlocks = false;    // review 6 N4: characters don't block the arm (they pop it); they fade instead
		float enemyRadius = 0.8f;    // set by the scene every frame (its body-push radius)
		float enemyHeight = 3.0f;
		float cap = 1e9f;            // the longest arm allowed now
		float capVelocity = 0.0f;
		float lastLength = 0.0f;     // last frame's wanted arm (was the cap limiting it?)
		DirectX::XMFLOAT3 lastRoot{};  // R11c: the cap is metres FROM the root: a new root needs a fresh cap
		bool lastRootAtPlayer = false;
		float rootJumpReset = 1.0f;  // m in one tick (= 60 m/s): a state switch, not a leap punch (~0.5 m/tick), restarts the cap
		float lastFreeLength = 0.0f; // debug: how far the probe got
		float probeMs = 0.0f;        // debug: the probe's cost this frame
	};
	// R11b occlusion fade (遮蔽フェード): a body the camera is nearly inside is dithered, from solid at fadeFar to
	// gone at fadeNear (metres from the eye to the body's surface)
	struct FadeProperties
	{
		float fadeNear = 0.15f;
		float fadeFar = 0.6f;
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
	// lock-on with an enemy (S9b): B framing -> springs -> A composer on the damped rig -> ApplyOrbit (arm, then the
	// hard limit again on the eye actually shown, E on top)
	void UpdateLockComposed(const DirectX::XMFLOAT3& playerPos, const DirectX::XMFLOAT3& enemyPos, float axisYawDeg, float deltaTime);
	// S9b fix 1: the composer solved its yaw for the eye BEFORE the spring arm; an arm pulled in by a wall moves the eye
	// toward the player and widens the enemy's angle. This turns the shown look about the shown eye until the point is
	// inside the composer's hard limit again (exact projection, the FOV on screen now). Returns the look to use.
	DirectX::XMFLOAT3 KeepInsideHardLimit(const DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3 look, const DirectX::XMFLOAT3& point) const;
	float TanHalfFovX() const; // the FOV on screen now (a roar's narrower FOV included), across the screen
	void UpdateDodgeZoom(float deltaTime);
	void UpdateShakeAndFov(float deltaTime);

	// The only function that moves the camera. Also remembers the result, so the next state can start from it.
	void ApplyOrbit(const Orbit& orbit, bool rootAtPlayer = false);
	// Short blend when a state is entered: from what was on screen to the new state's target.
	void BeginEnterBlend();
	void ApplyWithEnterBlend(const Orbit& target, float deltaTime, bool rootAtPlayer = false);
	static Orbit LerpOrbit(const Orbit& from, const Orbit& to, float t);
	// R10: the target framing, chased by the follow damper (yaw the short way round)
	Orbit DampOrbit(const Orbit& target, float angleSmooth, float deltaTime);
	static float SmoothDamp(float current, float target, float& velocity, float smoothTime, float deltaTime);
	static void DampPoint(DirectX::XMFLOAT3& current, const DirectX::XMFLOAT3& target, DirectX::XMFLOAT3& velocity, float smoothTime, float deltaTime);
	// R11: the eye moved toward the anchor until the probe fits (fast in, slow out)
	DirectX::XMFLOAT3 ResolveCollision(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look, bool rootAtPlayer);
	float ProbeArm(const DirectX::XMFLOAT3& root, const DirectX::XMFLOAT3& eye) const; // free length along root -> eye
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
	FollowDampingProperties m_followDamping;
	OrbitDamper m_damper;
	CameraTuning m_tuning;
	std::string m_tuningPath;
	LockOnRig m_lockRig;
	LockFollow m_lockFollow;
	bool m_lockRigRan = false;  // the composer ran this frame (its readout is current)
	// the composer's point (the enemy's look point) for this frame's ApplyOrbit; cleared every frame
	bool m_keepOnScreen = false;
	DirectX::XMFLOAT3 m_keepOnScreenPoint{};
	CameraImpulses m_impulses;
	FramingLayer m_framing;
	float m_aspect = 16.0f / 9.0f; // until the scene says (SetAspect); the window's default shape
	CollisionProperties m_collision;
	FadeProperties m_fade;
	DirectX::XMFLOAT3 m_shownEye{}; // R11b: where the camera really is this frame (for the fade)
	const StaticCollisionMesh* m_collisionWorld = nullptr;
	float m_frameDt = 0.0f; // this frame's time, for the arm spring inside ApplyOrbit
	EventFocusProperties m_eventFocusProperties;
	CounterProperties m_counterProperties;
	DodgeZoomProperties m_dodgeZoomProperties;
};
