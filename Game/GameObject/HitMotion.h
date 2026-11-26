#pragma once
#include "../../Engine/Component/Component.h"

// The receiver of the Director's body-motion verbs (D-04: the Director tells, the body decides how it moves).
// Was ScenarioResolver's pushback / knockback code, which moved the victim's transform itself.
//   PlayPushback: a normal hit slides the body a little away, after the hit stop (world clock: slow motion slows it)
//   PlayKnockback: the counter's push, from where the body stands when it starts (real clock, as the counter
//                  sequence that tells it)
// Advance runs once per tick right after the Director (DemoScene), the same moment ScenarioResolver moved the
// victim, so positions stay what they were. Component::Update stays empty on purpose: the object's own update
// runs before the hit checks, a tick too early for this.
class HitMotion : public Component
{
public:
	void PlayPushback(DirectX::XMFLOAT3 direction, float distance, float seconds, float delaySeconds);
	// clockNow / startAt: the teller's real-seconds clock now and the moment on it the push starts. The body keeps
	// that clock running by the same additions, so its progress (clock - startAt) / seconds is the teller's exactly
	// (a separate "elapsed" counter rounds differently: 1e-4 m apart from the legacy knockback)
	void PlayKnockback(DirectX::XMFLOAT3 direction, float distance, float seconds, float clockNow, float startAt);
	void Advance(float realDeltaTime, float worldDeltaTime);
	void Stop() { m_pushback = Pushback{}; m_knockback = Knockback{}; }

private:
	struct Pushback
	{
		bool active = false;
		DirectX::XMFLOAT3 dir{};
		float distance = 0.0f;
		float seconds = 0.0f;
		float time = 0.0f;  // world seconds, < 0 while the hit stop is still running
		float eased = 0.0f; // how much of the distance is already applied
	};
	struct Knockback
	{
		bool active = false;
		bool started = false;
		DirectX::XMFLOAT3 from{};
		DirectX::XMFLOAT3 dir{};
		float distance = 0.0f;
		float seconds = 0.0f;
		float clock = 0.0f;   // the teller's real-seconds clock
		float startAt = 0.0f; // when on it the push starts
	};
	Pushback m_pushback;
	Knockback m_knockback;
};
