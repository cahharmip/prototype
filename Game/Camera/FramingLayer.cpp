#include "FramingLayer.h"
#include "../GameObject/IAttacker.h"
#include "../../Engine/Core/GameObject.h"
#include <algorithm>
#include <cmath>

namespace
{
	float Smooth(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); } // no start / stop edge
	// the x where Smooth(x) = w: a profile held again from its fade out carries on from the weight it has
	float SmoothInverse(float w) { return 0.5f - sinf(asinf(1.0f - 2.0f * std::clamp(w, 0.0f, 1.0f)) / 3.0f); }
}

float FramingLayer::Weight(const Run& r)
{
	const CameraTuning::FramingProfile& p = r.profile;
	if (r.releasedAt >= 0.0f) return r.releasedWeight * (1.0f - Smooth((r.time - r.releasedAt) / p.outSeconds));
	if (r.time < p.inSeconds) return Smooth(r.time / p.inSeconds);
	if (r.time < p.inSeconds + p.holdSeconds) return 1.0f;
	return 1.0f - Smooth((r.time - p.inSeconds - p.holdSeconds) / p.outSeconds);
}

bool FramingLayer::Over(const Run& r)
{
	const CameraTuning::FramingProfile& p = r.profile;
	if (r.releasedAt >= 0.0f) return r.time - r.releasedAt >= p.outSeconds;
	return r.time >= p.inSeconds + p.holdSeconds + p.outSeconds;
}

void FramingLayer::Play(const CameraTuning::FramingProfile& profile, const GameObject* subject)
{
	bool held = false;
	for (Run& r : m_running)
	{
		const float w = Weight(r);
		if (r.profile.id == profile.id && r.releasedAt < 0.0f && !held)
		{
			// the same one again: back into its fade in at the weight it has now (full: the hold starts over)
			r.profile = profile;
			r.time = w >= 1.0f ? profile.inSeconds : SmoothInverse(w) * profile.inSeconds;
			held = true;
		}
		else if (r.releasedAt < 0.0f)
		{
			r.releasedAt = r.time;
			r.releasedWeight = w;
		}
	}
	if (!held) m_running.push_back({ profile, 0.0f, -1.0f, 0.0f });
	m_subject = subject;
}

void FramingLayer::Release(const std::string& id)
{
	for (Run& r : m_running)
		if (r.profile.id == id && r.releasedAt < 0.0f)
		{
			r.releasedWeight = Weight(r);
			r.releasedAt = r.time;
		}
}

void FramingLayer::Update(float dt)
{
	for (Run& r : m_running) r.time += dt;
	m_running.erase(std::remove_if(m_running.begin(), m_running.end(), [](const Run& r) { return Over(r); }), m_running.end());
	if (m_running.empty()) { m_subject = nullptr; m_hasLimb = false; } // quiet: the next lean starts from its own box
}

FramingLayer::Offsets FramingLayer::Evaluate() const
{
	Offsets o;
	for (const Run& r : m_running)
	{
		const float w = Weight(r);
		o.back += r.profile.back * w;
		o.up += r.profile.up * w;
		o.lookUp += r.profile.lookUp * w;
		o.limbShare += r.profile.limbShare * w;
	}
	o.limbShare = std::clamp(o.limbShare, 0.0f, 1.0f);
	return o;
}

bool FramingLayer::LimbPoint(DirectX::XMFLOAT3& out)
{
	const IAttacker* attacker = dynamic_cast<const IAttacker*>(m_subject);
	DirectX::XMFLOAT3 p;
	if (attacker != nullptr && attacker->StrikePoint(p)) { m_limb = p; m_hasLimb = true; }
	out = m_limb;
	return m_hasLimb;
}
