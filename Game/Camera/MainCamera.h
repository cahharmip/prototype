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

class MainCamera : public GameObject
{
public:
	enum class State { FreeCamera, LockOn, Counter, EventFocus, Cinematic };

	using LockSource = std::function<bool()>;

	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;

	void SetTargets(GameObject* player, GameObject* enemy) { m_player = player; m_enemy = enemy; }
	void SetLockSource(LockSource source) { m_lockSource = source; }
	void SetCollisionWorld(const StaticCollisionMesh* world) { m_collisionWorld = world; }
	void SetEnemyBody(float radius, float height) { m_collision.enemyRadius = radius; m_collision.enemyHeight = height; }
	float OcclusionFade(const DirectX::XMFLOAT3& feet, float radius, float height) const;

	void PlayCounterImpact() { m_counterProperties.impactTime = 0.0f; }

	void PlayCounterEvent(GameObject* attacker, GameObject* victim, float holdSeconds);
	void PlayDodgeZoom(float holdSeconds) { m_dodgeZoomProperties.time = 0.0f; m_dodgeZoomProperties.holdSeconds = holdSeconds; }
	void FocusOn(GameObject* target);
	void DrawTuningUI();

	void BeginCinematic() { m_cinematic.active = true; }
	void SetCinematicShot(DirectX::XMFLOAT3 eye, GameObject* lookTarget, float lookHeight, float blendSeconds);
	void EndCinematic(float blendSeconds, float freeYawDeg);
	bool IsCinematic() const { return m_cinematic.active; }
	void Shake(float seconds, float amplitude, float sustain = 0.0f, float rampIn = 0.0f);
	void BlendFov(float degrees, float seconds);
	void KickSideways(float side, float peak);
	float GetBaseFov() const { return m_baseFov; }

	bool LoadTuning(const std::string& path);
	bool TuningLoaded() const { return m_tuning.loaded; }
	bool HasKick(const std::string& id) const { return m_tuning.FindKick(id) != nullptr; }
	void Kick(const std::string& id);
	bool HasFramingProfile(const std::string& id) const { return m_tuning.FindFramingProfile(id) != nullptr; }
	void Frame(const std::string& id, const GameObject* subject);
	void ReleaseFraming(const std::string& id) { m_framing.Release(id); }
	void SetAspect(float aspect) { m_aspect = aspect; }
	const LockOnRig::Readout* GetLockReadout() const { return m_lockRigRan ? &m_lockRig.GetLast() : nullptr; }

private:

	struct Orbit
	{
		DirectX::XMFLOAT3 pivot{};
		float yaw = 0.0f;
		float pitch = 0.0f;
		float distance = 3.0f;
	};

	struct LockFollow
	{
		DirectX::XMFLOAT3 anchor{}, anchorVelocity{};
		LockOnRig::Shot shot, shotVelocity;
		float pitch = 0.0f, pitchVelocity = 0.0f;
		DirectX::XMFLOAT3 lean{}, leanVelocity{};
		bool valid = false;
	};
	struct CollisionProperties
	{
		float enemyRadius = 0.8f;
		float enemyHeight = 3.0f;
		float cap = 1e9f;
		float capVelocity = 0.0f;
		float lastLength = 0.0f;
		DirectX::XMFLOAT3 lastRoot{};
		bool lastRootAtPlayer = false;
		float lastFreeLength = 0.0f;
		float probeMs = 0.0f;
	};
	struct OrbitDamper
	{
		Orbit shown;
		Orbit velocity;
		bool valid = false;
	};

	struct CounterProperties
	{
		Orbit base;
		float impactTime = -1.0f;
		Perlin1D shakeNoise;
		GameObject* shotA = nullptr;
		GameObject* shotB = nullptr;
		float shotTime = -1.0f;
		float shotHoldSeconds = 0.0f;
	};

	struct EventFocusProperties
	{
		Orbit base;
		float focusTime = 0.0f;
		GameObject* focusTarget = nullptr;
	};

	struct DodgeZoomProperties
	{
		float time = -1.0f;
		float holdSeconds = 0.6f;
		float weight = 0.5f;
	};

	struct CinematicProperties
	{
		bool active = false;
		DirectX::XMFLOAT3 eye{};
		GameObject* lookTarget = nullptr;
		float lookHeight = 1.0f;
		Orbit from;
		bool hasFrom = false;
		float time = 0.0f;
		float blendSeconds = 0.0f;
	};
	struct ShakeProperties
	{
		float time = -1.0f;
		float seconds = 0.5f;
		float amplitude = 0.3f;
		float sustain = 0.0f;
		float rampIn = 0.0f;
		Perlin1D noise{ 777 };
	};
	struct KickProperties
	{
		DirectX::XMFLOAT3 offset{};
		DirectX::XMFLOAT3 velocity{};
	};
	struct FovBlend
	{
		float from = 70.0f, to = 70.0f;
		float time = -1.0f, seconds = 0.0f;
	};

	void SetupStateMachine();
	void ApplyStartView();
	void UpdateLockComposed(const DirectX::XMFLOAT3& playerPos, const DirectX::XMFLOAT3& enemyPos, float axisYawDeg, float deltaTime);
	DirectX::XMFLOAT3 KeepInsideHardLimit(const DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3 look, const DirectX::XMFLOAT3& point) const;
	float GetTanHalfFovX() const;
	void UpdateDodgeZoom(float deltaTime);
	void UpdateShakeAndFov(float deltaTime);

	void ApplyOrbit(const Orbit& orbit, bool rootAtPlayer = false);
	void BeginEnterBlend();
	void ApplyWithEnterBlend(const Orbit& target, float deltaTime, bool rootAtPlayer = false);
	static Orbit LerpOrbit(const Orbit& from, const Orbit& to, float t);
	Orbit DampOrbit(const Orbit& target, float angleSmooth, float deltaTime);
	static float SmoothDamp(float current, float target, float& velocity, float smoothTime, float deltaTime);
	static void DampPoint(DirectX::XMFLOAT3& current, const DirectX::XMFLOAT3& target, DirectX::XMFLOAT3& velocity, float smoothTime, float deltaTime);
	DirectX::XMFLOAT3 ResolveCollision(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look, bool rootAtPlayer);
	float ProbeArm(const DirectX::XMFLOAT3& root, const DirectX::XMFLOAT3& eye) const;
	static float ShortestAngle(float fromDeg, float toDeg);
	static Orbit OrbitFromLook(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look);

	bool IsLockedOn() const { return m_lockSource != nullptr && m_lockSource(); }

	CameraComponent* m_camera = nullptr;
	StateMachine<State>* m_stateMachine = nullptr;
	GameObject* m_player = nullptr;
	GameObject* m_enemy = nullptr;
	LockSource m_lockSource = nullptr;

	Orbit m_lastOrbit;
	bool m_hasLastOrbit = false;
	Orbit m_enterFrom;
	float m_enterBlendTime = -1.0f;
	float m_nextEnterBlendSeconds = -1.0f;
	float m_activeEnterBlendSeconds = 0.2f;
	CinematicProperties m_cinematic;
	ShakeProperties m_shake;
	FovBlend m_fov;
	KickProperties m_kick;
	float m_baseFov = 70.0f;

	OrbitDamper m_damper;
	CameraTuning m_tuning;
	std::string m_tuningPath;
	LockOnRig m_lockRig;
	LockFollow m_lockFollow;
	bool m_lockRigRan = false;
	bool m_keepOnScreen = false;
	DirectX::XMFLOAT3 m_keepOnScreenPoint{};
	CameraImpulses m_impulses;
	FramingLayer m_framing;
	float m_aspect = 16.0f / 9.0f;
	CollisionProperties m_collision;
	DirectX::XMFLOAT3 m_shownEye{};
	const StaticCollisionMesh* m_collisionWorld = nullptr;
	float m_frameDt = 0.0f;
	EventFocusProperties m_eventFocusProperties;
	CounterProperties m_counterProperties;
	DodgeZoomProperties m_dodgeZoomProperties;
};
