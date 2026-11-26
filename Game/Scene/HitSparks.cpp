#include "HitSparks.h"
#include "../../Engine/Core/ParticleSystem.h"
#include <cmath>

void HitSparks::Burst(DirectX::XMFLOAT3 at, DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 v, const BurstArgs& args) const
{
	if (m_particles == nullptr) return;
	SparkBurst burst;
	burst.position = at;
	burst.direction = { v.x - a.x, 0.6f * sqrtf((v.x - a.x) * (v.x - a.x) + (v.z - a.z) * (v.z - a.z)), v.z - a.z };
	burst.count = args.count;
	burst.speedMin = args.speed * args.speedMinShare;
	burst.speedMax = args.speed;
	burst.spread = args.spread;
	burst.length = args.length;
	m_particles->Emit(burst);
}

// The counter knee's wind pressure. The knee may only touch the generous counter box (up to ~1.6 m from the
// chest), so the burst is drawn FROM the knee TO the chest: a jet that crosses the gap, a ring at the knee,
// a bigger ring where it lands on the body and streaks blown out the far side. The eye reads the air as the
// contact. All in game time: it plays during the hit stop and slows in the slow motion.
void HitSparks::KneePressure(DirectX::XMFLOAT3 knee, DirectX::XMFLOAT3 chest, const KneeArgs& args) const
{
	if (m_particles == nullptr) return;
	DirectX::XMFLOAT3 d{ chest.x - knee.x, chest.y - knee.y, chest.z - knee.z };
	float gap = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
	if (gap < 0.01f) return;
	d = { d.x / gap, d.y / gap, d.z / gap };
	const float s = args.scale;
	const DirectX::XMFLOAT4 air{ 0.80f, 0.90f, 1.0f, 0.9f };   // pale blue-white: air, not fire

	// 1. the jet: thin, very fast, long streaks from the knee to the chest (and a little past it)
	SparkBurst jet;
	jet.position = knee;
	jet.direction = d;
	jet.count = args.jetCount;
	jet.spread = 0.12f;
	jet.speedMin = 18.0f * s; jet.speedMax = 34.0f * s;
	jet.lifeMin = 0.10f; jet.lifeMax = 0.22f;
	jet.length = 1.0f * s; jet.width = 0.05f * s;
	jet.color = air;
	jet.drag = 5.0f; jet.gravityScale = 0.0f;
	m_particles->Emit(jet);

	// 2. pressure ring at the knee, across the strike line
	SparkBurst ring;
	ring.position = knee;
	ring.direction = d;
	ring.count = args.ringCount;
	ring.speedMin = 7.0f * s; ring.speedMax = 9.0f * s;
	ring.lifeMin = 0.15f; ring.lifeMax = 0.22f;
	ring.length = 0.35f * s; ring.width = 0.04f * s;
	ring.color = air;
	ring.drag = 10.0f; ring.gravityScale = 0.0f;
	m_particles->EmitRing(ring, 0.15f);

	// 3. the impact ring on the body: bigger, blown backward along the strike
	SparkBurst impact = ring;
	impact.position = { chest.x - d.x * args.bodyRingBack, chest.y - d.y * args.bodyRingBack, chest.z - d.z * args.bodyRingBack };
	impact.count = args.ringCount + args.ringCount / 3;
	impact.speedMin = 12.0f * s; impact.speedMax = 16.0f * s;
	impact.lifeMin = 0.22f; impact.lifeMax = 0.35f;
	impact.length = 0.6f * s; impact.width = 0.06f * s;
	impact.color = { 1.0f, 1.0f, 1.0f, 1.0f };
	impact.drag = 7.0f;
	m_particles->EmitRing(impact, 0.45f);

	// 4. blown out the far side
	SparkBurst through = jet;
	through.position = chest;
	through.count = args.jetCount / 2;
	through.spread = 0.45f;
	through.speedMin = 10.0f * s; through.speedMax = 22.0f * s;
	through.lifeMin = 0.15f; through.lifeMax = 0.3f;
	m_particles->Emit(through);
}
