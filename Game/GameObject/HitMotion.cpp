#include "HitMotion.h"
#include "../../Engine/Core/GameObject.h"
#include "StageMover.h"
#include <algorithm>

void HitMotion::PlayPushback(DirectX::XMFLOAT3 direction, float distance, float seconds, float delaySeconds)
{
	if (distance <= 0.0f || seconds <= 0.0f) return;
	// a new hit replaces the slide still running (no stacking into a launch)
	m_pushback = Pushback{ true, direction, distance, seconds, -delaySeconds, 0.0f };
}

void HitMotion::PlayKnockback(DirectX::XMFLOAT3 direction, float distance, float seconds, float clockNow, float startAt)
{
	m_knockback = Knockback{ true, false, {}, direction, distance, (std::max)(seconds, 1e-4f), clockNow, startAt };
}

void HitMotion::Advance(float realDeltaTime, float worldDeltaTime)
{
	if (owner == nullptr) return;
	if (m_knockback.active)
	{
		// absolute from the start point: the counter's push owns the body while it runs (as before)
		if (!m_knockback.started) { m_knockback.from = owner->transform->GetPosition(); m_knockback.started = true; }
		const float t = std::clamp((m_knockback.clock - m_knockback.startAt) / m_knockback.seconds, 0.0f, 1.0f);
		const float eased = 1.0f - (1.0f - t) * (1.0f - t);
		DirectX::XMFLOAT3 pos = m_knockback.from;
		pos.x += m_knockback.dir.x * m_knockback.distance * eased;
		pos.z += m_knockback.dir.z * m_knockback.distance * eased;
		StageMover::Move(owner, pos);
		m_knockback.clock += realDeltaTime;
		if (t >= 1.0f) m_knockback.active = false;
	}
	if (m_pushback.active)
	{
		// by the change each tick, not from a start point: it adds on top of the body's own movement and the pushbox
		m_pushback.time += worldDeltaTime;
		if (m_pushback.time > 0.0f)
		{
			const float t = std::clamp(m_pushback.time / m_pushback.seconds, 0.0f, 1.0f);
			const float eased = 1.0f - (1.0f - t) * (1.0f - t); // fast off the hit, settles
			const float step = (eased - m_pushback.eased) * m_pushback.distance;
			m_pushback.eased = eased;
			DirectX::XMFLOAT3 pos = owner->transform->GetPosition();
			pos.x += m_pushback.dir.x * step;
			pos.z += m_pushback.dir.z * step;
			StageMover::Move(owner, pos);
			if (t >= 1.0f) m_pushback.active = false;
		}
	}
}
