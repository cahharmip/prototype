#pragma once
#include "../../Engine/Component/Component.h"

class HitMotion : public Component
{
public:
	void PlayPushback(DirectX::XMFLOAT3 direction, float distance, float seconds, float delaySeconds);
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
		float time = 0.0f;
		float eased = 0.0f;
	};
	struct Knockback
	{
		bool active = false;
		bool started = false;
		DirectX::XMFLOAT3 from{};
		DirectX::XMFLOAT3 dir{};
		float distance = 0.0f;
		float seconds = 0.0f;
		float clock = 0.0f;
		float startAt = 0.0f;
	};
	Pushback m_pushback;
	Knockback m_knockback;
};
