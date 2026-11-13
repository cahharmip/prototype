#include "ScenarioResolver.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../../Engine/Core/TimestepConfig.h"
#include "../../Engine/Core/GameTime.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "../../Engine/Core/Sound.h"
#include "../Camera/MainCamera.h"
#include "../GameObject/Player.h"
#include "../GameObject/Enemy.h"
#include <algorithm>

void ScenarioResolver::Resolve(const std::vector<HitResult>& results)
{
	for (const HitResult& result : results)
	{
		switch (result.type)
		{
		case HitType::None:
			break;
		case HitType::Normal:
			FreezeBoth(result, m_hitStopFrames);
			StartHitPushback(result, m_hitStopFrames);
			EmitSparks(result, false);
			if (m_camera != nullptr)
			{
				Player* player = dynamic_cast<Player*>(result.attacker);
				m_camera->Shake(m_hitShakeSeconds, player != nullptr ? m_hitShakePlayerHits : m_hitShakePlayerHurt);
				if (player != nullptr) m_camera->KickSideways(player->StrikeSide() * m_kickSideSign, m_kickPlayerHits);
			}
			Sound::PlaySe(L"hit.wav");
			break;
		case HitType::Absorbed:
			FreezeBoth(result, m_absorbedHitStopFrames);
			Sound::PlaySe(L"armor.wav");
			break;
		case HitType::Counter:
			FreezeBoth(result, m_counterHitStopFrames);
			StartCounterSequence(result);
			EmitSparks(result, true);
			Sound::PlaySe(L"counter_hit.wav");
			break;
		case HitType::PerfectDodge:
			StartPerfectDodgeSequence(result);
			break;
		}
	}
}

void ScenarioResolver::Update(float realDeltaTime)
{
	CounterSequenceUpdate(realDeltaTime);
	PerfectDodgeSequenceUpdate(realDeltaTime);
	HitPushbackUpdate(realDeltaTime);
}

void ScenarioResolver::Reset()
{
	m_counter = CounterSequence{};
	m_perfectDodge = PerfectDodgeSequence{};
	m_pushbacks.clear();
	GameTime::SetTimeScale(1.0f);
}

void ScenarioResolver::DrawTuningUI()
{
	ImGui::SliderInt("Hit stop: normal", &m_hitStopFrames, 0, 30);
	ImGui::SliderInt("Hit stop: absorbed", &m_absorbedHitStopFrames, 0, 30);
	ImGui::SliderInt("Hit stop: counter", &m_counterHitStopFrames, 0, 60);
	ImGui::SeparatorText("Camera shake (normal hits)");
	ImGui::SliderFloat("Hit shake seconds", &m_hitShakeSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Hit shake: player hits", &m_hitShakePlayerHits, 0.0f, 0.4f);
	ImGui::SliderFloat("Hit shake: player is hit", &m_hitShakePlayerHurt, 0.0f, 0.6f);
	ImGui::SliderFloat("Kick: player hits (m)", &m_kickPlayerHits, 0.0f, 0.4f);
	bool flip = m_kickSideSign < 0.0f;
	if (ImGui::Checkbox("Kick: flip side", &flip)) m_kickSideSign = flip ? -1.0f : 1.0f;
	ImGui::SeparatorText("Hit pushback (normal hits)");
	ImGui::SliderFloat("Pushback distance", &m_pushbackDistance, 0.0f, 1.0f);
	ImGui::SliderFloat("Pushback seconds", &m_pushbackSeconds, 0.03f, 0.5f);
	ImGui::SeparatorText("Counter sequence");
	ImGui::SliderFloat("Slow-mo speed", &m_slowMotionScale, 0.05f, 1.0f);
	ImGui::SliderFloat("Slow-mo seconds", &m_slowMotionSeconds, 0.0f, 2.0f);
	ImGui::SliderFloat("Release seconds", &m_releaseSeconds, 0.01f, 1.0f);
	ImGui::SliderFloat("Knockback distance", &m_knockbackDistance, 0.0f, 5.0f);
	ImGui::SliderFloat("Knockback seconds", &m_knockbackSeconds, 0.05f, 1.0f);
	ImGui::SeparatorText("Sparks");
	ImGui::SliderFloat("Spark along (0 attacker, 1 victim)", &m_sparkAlong, 0.0f, 1.0f);
	ImGui::SliderFloat("Spark height", &m_sparkHeight, 0.0f, 3.0f);
	ImGui::SliderInt("Counter spark count", &m_counterSparkCount, 0, 200);
	ImGui::SliderFloat("Counter spark speed", &m_counterSparkSpeed, 1.0f, 40.0f);
	ImGui::SliderInt("Hit spark count", &m_hitSparkCount, 0, 100);
	ImGui::SliderFloat("Hit spark speed", &m_hitSparkSpeed, 1.0f, 30.0f);
}

void ScenarioResolver::FreezeBoth(const HitResult& result, int frames)
{
	GameObject* both[] = { result.attacker, result.victim };
	for (GameObject* object : both)
	{
		if (object == nullptr) continue;
		if (TimelinePlaylist* playlist = object->GetComponent<TimelinePlaylist>())
		{
			playlist->Freeze(frames);
		}
	}
}

void ScenarioResolver::StartCounterSequence(const HitResult& result)
{
	m_counter = CounterSequence{};
	m_counter.active = true;
	m_counter.attacker = result.attacker;
	m_counter.victim = result.victim;

	DirectX::XMFLOAT3 a = result.attacker->transform->GetPosition();
	DirectX::XMFLOAT3 v = result.victim->transform->GetPosition();
	float dx = v.x - a.x;
	float dz = v.z - a.z;
	float length = sqrt(dx * dx + dz * dz);
	m_counter.knockbackDir = length > FLT_EPSILON ? DirectX::XMFLOAT3{ dx / length, 0.0f, dz / length } : DirectX::XMFLOAT3{ 0.0f, 0.0f, 1.0f };

	if (m_camera != nullptr)
	{
		const float impactEnd = m_counterHitStopFrames * (float)TimestepConfig::kSecondsPerUpdate;
		m_camera->PlayCounterImpact();
		m_camera->PlayCounterEvent(result.attacker, result.victim, impactEnd + m_slowMotionSeconds);
	}
}

void ScenarioResolver::CounterSequenceUpdate(float realDeltaTime)
{
	if (!m_counter.active) return;
	m_counter.time += realDeltaTime;

	const float impactEnd = m_counterHitStopFrames * (float)TimestepConfig::kSecondsPerUpdate;
	const float slowEnd = impactEnd + m_slowMotionSeconds;
	const float releaseEnd = slowEnd + m_releaseSeconds;
	const float t = m_counter.time;

	if (t < impactEnd)       GameTime::SetTimeScale(1.0f);
	else if (t < slowEnd)    GameTime::SetTimeScale(m_slowMotionScale);
	else if (t < releaseEnd) GameTime::SetTimeScale(m_slowMotionScale + (1.0f - m_slowMotionScale) * ((t - slowEnd) / m_releaseSeconds));
	else                     GameTime::SetTimeScale(1.0f);

	if (t >= slowEnd && m_counter.victim != nullptr)
	{
		if (!m_counter.knockbackStarted)
		{
			m_counter.knockbackFrom = m_counter.victim->transform->GetPosition();
			m_counter.knockbackStarted = true;
			// it held its attacking frame until now: the push starts, so does its hurt reaction
			if (Enemy* enemy = dynamic_cast<Enemy*>(m_counter.victim)) enemy->ReleaseCounterHold();
		}
		ApplyKnockback(std::clamp((t - slowEnd) / m_knockbackSeconds, 0.0f, 1.0f));
	}

	if (t >= releaseEnd && t >= slowEnd + m_knockbackSeconds)
	{
		m_counter.active = false;
		GameTime::SetTimeScale(1.0f);
	}
}

void ScenarioResolver::StartPerfectDodgeSequence(const HitResult& result)
{
	m_perfectDodge = PerfectDodgeSequence{};
	m_perfectDodge.active = true;

	// once, at the start: the zoom stays in for as long as the slow-mo lasts
	if (m_camera != nullptr) m_camera->PlayDodgeZoom(m_slowMotionSeconds);

}

void ScenarioResolver::PerfectDodgeSequenceUpdate(float realDeltaTime)
{
	if (!m_perfectDodge.active) return;
	m_perfectDodge.time += realDeltaTime;

	const float t = m_perfectDodge.time;
	GameTime::SetTimeScale(m_slowMotionScale);

	if (t >= m_slowMotionSeconds)
	{
		m_perfectDodge.active = false;
		GameTime::SetTimeScale(1.0f);
	}
}

void ScenarioResolver::EmitSparks(const HitResult& result, bool isCounter)
{
	if (m_particles == nullptr || result.attacker == nullptr || result.victim == nullptr) return;

	//TODO: use the real contact point once HitInfo has one
	DirectX::XMFLOAT3 a = result.attacker->transform->GetPosition();
	DirectX::XMFLOAT3 v = result.victim->transform->GetPosition();

	SparkBurst burst;
	burst.position = { a.x + (v.x - a.x) * m_sparkAlong, a.y + (v.y - a.y) * m_sparkAlong + m_sparkHeight, a.z + (v.z - a.z) * m_sparkAlong };
	burst.direction = { v.x - a.x, 0.6f * sqrt((v.x - a.x) * (v.x - a.x) + (v.z - a.z) * (v.z - a.z)), v.z - a.z };
	if (isCounter)
	{
		burst.count = m_counterSparkCount;
		burst.speedMin = m_counterSparkSpeed * 0.1f;
		burst.speedMax = m_counterSparkSpeed;
		burst.spread = 1.1f;
	}
	else
	{
		burst.count = m_hitSparkCount;
		burst.speedMin = m_hitSparkSpeed * 0.4f;
		burst.speedMax = m_hitSparkSpeed;
		burst.spread = 0.8f;
		burst.length = 0.2f;
	}
	m_particles->Emit(burst);
}

// Every normal hit slides the victim a little away from the attacker, after the hit stop (the freeze reads as
// the impact, then the body gives). Moved by the change each frame, not from a start point, so it adds on
// top of the victim's own movement and the pushbox instead of overwriting them.
void ScenarioResolver::StartHitPushback(const HitResult& result, int hitStopFrames)
{
	if (result.attacker == nullptr || result.victim == nullptr || m_pushbackDistance <= 0.0f) return;

	DirectX::XMFLOAT3 a = result.attacker->transform->GetPosition();
	DirectX::XMFLOAT3 v = result.victim->transform->GetPosition();
	float dx = v.x - a.x;
	float dz = v.z - a.z;
	float length = sqrtf(dx * dx + dz * dz);
	if (length < FLT_EPSILON) return;

	HitPushback push{};
	push.victim = result.victim;
	push.dir = { dx / length, 0.0f, dz / length };
	push.time = -hitStopFrames * (float)TimestepConfig::kSecondsPerUpdate; // waits out the freeze first

	// a new hit on the same victim replaces the slide still running (no stacking into a launch)
	for (HitPushback& running : m_pushbacks)
	{
		if (running.victim == push.victim) { running = push; return; }
	}
	m_pushbacks.push_back(push);
}

void ScenarioResolver::HitPushbackUpdate(float realDeltaTime)
{
	for (size_t i = 0; i < m_pushbacks.size();)
	{
		HitPushback& push = m_pushbacks[i];
		push.time += realDeltaTime * GameTime::GetTimeScale();
		if (push.time > 0.0f)
		{
			float t = std::clamp(push.time / m_pushbackSeconds, 0.0f, 1.0f);
			float eased = 1.0f - (1.0f - t) * (1.0f - t); // fast off the hit, settles
			float step = (eased - push.eased) * m_pushbackDistance;
			push.eased = eased;

			DirectX::XMFLOAT3 pos = push.victim->transform->GetPosition();
			pos.x += push.dir.x * step;
			pos.z += push.dir.z * step;
			push.victim->transform->SetPosition(pos);

			if (t >= 1.0f)
			{
				m_pushbacks.erase(m_pushbacks.begin() + i);
				continue;
			}
		}
		++i;
	}
}

void ScenarioResolver::ApplyKnockback(float progress)
{
	float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
	DirectX::XMFLOAT3 pos = m_counter.knockbackFrom;
	pos.x += m_counter.knockbackDir.x * m_knockbackDistance * eased;
	pos.z += m_counter.knockbackDir.z * m_knockbackDistance * eased;
	m_counter.victim->transform->SetPosition(pos);
}
