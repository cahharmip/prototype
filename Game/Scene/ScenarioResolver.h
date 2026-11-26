#pragma once
#include <vector>
#include "../../Engine/Component/HitData.h"
#include "FightTuning.h"

class MainCamera;
class ParticleSystem;
class VfxLibrary;

class ScenarioResolver
{
public:
	void SetCamera(MainCamera* camera) { m_camera = camera; }
	void Resolve(const std::vector<HitResult>& results);
	void Update(float realDeltaTime); //run every tick
	void Reset();
	void SetParticle(ParticleSystem* particles) { m_particles = particles; }
	float GetSlowMotionScale() const { return m_slowMotionScale; }
	void SetVfx(VfxLibrary* vfx, const FightTuning* tuning) { m_vfx = vfx; m_tune = tuning; } // VFX: effects by name + which one a hit plays
	void DrawTuningUI();
private:
	void FreezeBoth(const HitResult& result, int frames);
	void StartCounterSequence(const HitResult& result);
	void CounterSequenceUpdate(float realDeltaTime);
	void StartPerfectDodgeSequence(const HitResult& result);
	void PerfectDodgeSequenceUpdate(float realDeltaTime);
	void EmitSparks(const HitResult& result, bool isCounter);
	void PlayHitEffect(int weight, const HitResult& result); // the weight's effect at the spark point, along attacker -> victim
	void EmitKneePressure(const HitResult& result);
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
	// Camera shake on a normal hit (real time, so it plays through the hit stop)
	float m_hitShakeSeconds = 0.2f;
	float m_hitShakePlayerHits = 0.0f;  // the player's punch lands: 0, the kick below does it instead
	float m_kickPlayerHits = 0.06f;     // metres: left fist kicks the camera left, right fist right
	float m_kickSideSign = 1.0f;        // -1 flips it (left fist kicks right)
	float m_hitShakePlayerHurt = 0.10f; // the enemy's hit lands on the player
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
	VfxLibrary* m_vfx = nullptr;
	const FightTuning* m_tune = nullptr;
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
	// Counter knee: wind pressure from the knee to the enemy's chest (TUNE in F1 > Knee wind pressure)
	bool m_kneePressure = true;
	float m_kneePressureScale = 1.0f;   // size of the rings and the jet's speed together
	int m_kneeJetCount = 40;
	int m_kneeRingCount = 36;
	float m_kneeBodyRingBack = 0.5f;    // how far in front of the chest the impact ring sits (toward the knee)
};