#pragma once
#include <DirectXMath.h>

class ParticleSystem;

class GroundSlam;

class HitSparks
{
public:
	void SetParticles(ParticleSystem* particles) { m_particles = particles; }

	struct BurstArgs { int count; float speed; float speedMinShare; float spread; float length; };
	void Burst(DirectX::XMFLOAT3 at, DirectX::XMFLOAT3 attacker, DirectX::XMFLOAT3 victim, const BurstArgs& args) const;

	struct KneeArgs { float scale; int jetCount; int ringCount; float bodyRingBack; };
	void KneePressure(DirectX::XMFLOAT3 knee, DirectX::XMFLOAT3 chest, const KneeArgs& args) const;

	void SlamRing(const GroundSlam& slam, DirectX::XMFLOAT3 ground, float radius) const;

private:
	ParticleSystem* m_particles = nullptr;
};
