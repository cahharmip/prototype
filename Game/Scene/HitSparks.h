#pragma once
#include <DirectXMath.h>

class ParticleSystem;

// The receiver of the Director's spark verbs (D-04: the Director says "sparks.Burst" with the cue's numbers, the
// recipe of how sparks fly lives here). Bodies moved from ScenarioResolver; their tunables come from the cue data.
class HitSparks
{
public:
	void SetParticles(ParticleSystem* particles) { m_particles = particles; }

	struct BurstArgs { int count; float speed; float speedMinShare; float spread; float length; };
	// at `at`, flying along attacker -> victim, tilted up
	void Burst(DirectX::XMFLOAT3 at, DirectX::XMFLOAT3 attacker, DirectX::XMFLOAT3 victim, const BurstArgs& args) const;

	struct KneeArgs { float scale; int jetCount; int ringCount; float bodyRingBack; };
	// the counter knee's wind pressure, from the knee to the chest
	void KneePressure(DirectX::XMFLOAT3 knee, DirectX::XMFLOAT3 chest, const KneeArgs& args) const;

private:
	ParticleSystem* m_particles = nullptr;
};
