#pragma once
#include <vector>
#include "../../Engine/Component/HitData.h"

class MainCamera;
class ParticleSystem;

class ScenarioResolver
{
public:
	void SetCamera(MainCamera* camera) { m_camera = camera; }
	void Resolve(const std::vector<HitResult>& results);
	void Update(float realDeltaTime); //run every tick
	void Reset();
	void SetParticle(ParticleSystem* particles) { m_particles = particles; }
	void DrawTuningUI();
private:
	void FreezeBoth(const HitResult& result, int frames);
	void StartCounterSequence(const HitResult& result);
	void CounterSequenceUpdate(float realDeltaTime);
	void StartPerfectDodgeSequence(const HitResult& result);
	void PerfectDodgeSequenceUpdate(float realDeltaTime);
	void EmitSparks(const HitResult& result, bool isCounter);
	void ApplyKnockback(float progress);
	void StartHitPushback(const HitResult& result, int hitStopFrames);
	void HitPushbackUpdate(float realDeltaTime);

	struct HitPushback
	{
		GameObject* victim = nullptr;
		DirectX::XMFLOAT3 dir{};
		float time = 0.0f;  // < 0 while the hit stop is still running
		float eased = 0.0f; // how much of the distance is already applied
	};
	std::vector<HitPushback> m_pushbacks;
	float m_pushbackDistance = 0.2f;
	// Camera kick on a normal hit, along the way the striking fist / hand was moving (a right hook shoves the
	// camera the way the hook travels). Metres of the first push.
	float m_kickPlayerHit = 0.05f;   // the player's punch lands
	float m_kickPlayerHurt = 0.12f;  // the enemy's hit lands on the player
	float m_kickUpShare = 0.5f;      // how much of the up / down part of the move is kept (1 = all)
	void KickCamera(const HitResult& result, float peak);
	float m_pushbackSeconds = 0.15f;

	struct CounterSequence 
	{
		bool active = false;
		float time = 0.0f;
		GameObject* attacker = nullptr;
		GameObject* victim = nullptr;
		DirectX::XMFLOAT3 knockbackFrom{};
		DirectX::XMFLOAT3 knockbackDir{};
		bool knockbackStarted = false;
	};

	struct PerfectDodgeSequence
	{
		bool active = false;
		float time = 0.0f;
	};

	MainCamera* m_camera = nullptr;
	ParticleSystem* m_particles = nullptr;
	CounterSequence m_counter;
	PerfectDodgeSequence m_perfectDodge;

	int m_hitStopFrames = 5;
	int m_absorbedHitStopFrames = 4;
	int m_counterHitStopFrames = 18; //Tekken use 18 frames
	float m_slowMotionScale = 0.25f;
	float m_slowMotionSeconds = 0.6f;
	float m_releaseSeconds = 0.15f;
	float m_knockbackDistance = 2.0f;
	float m_knockbackSeconds = 0.25f;

	float m_sparkAlong = 0.4f;          // 0 = at the attacker, 1 = at the victim
	float m_sparkHeight = 1.3f;         // world units above the ground
	int m_hitSparkCount = 20;
	float m_hitSparkSpeed = 8.0f;
	int m_counterSparkCount = 40;
	float m_counterSparkSpeed = 14.0f;
};