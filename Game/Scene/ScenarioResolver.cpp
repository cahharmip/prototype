#include "ScenarioResolver.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../../Engine/Core/TimestepConfig.h"
#include "../../Engine/Core/GameTime.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "../../Engine/Core/Sound.h"
#include "../../Engine/Core/VfxLibrary.h"
#include "../Camera/MainCamera.h"
#include "../GameObject/Player.h"
#include "../GameObject/Enemy.h"
#include <algorithm>
#include <unordered_set>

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
			PlayHitEffect(HitWeight::Medium, result); // S2a: becomes a Director cue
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
			EmitKneePressure(result);
			PlayHitEffect(HitWeight::Counter, result); // S2a: becomes a Director cue
			Sound::PlaySe(L"counter_hit.wav");
			break;
		case HitType::PerfectDodge:
			StartPerfectDodgeSequence(result);
			break;
		}
	}
}

void ScenarioResolver::PlayHitEffect(int weight, const HitResult& result)
{
	if (m_vfx == nullptr || m_tune == nullptr || result.attacker == nullptr || result.victim == nullptr) return;
	const FightTuning::HitVfx& row = m_tune->hitVfx[std::clamp(weight, 0, HitWeight::kCount - 1)];
	if (row.effect.empty()) return;
	if (!m_vfx->Has(row.effect))
	{
		static std::unordered_set<std::string> reported; // each missing name once, however many are misspelled
		if (reported.insert(row.effect).second) Debug::Log(L"VFX: no effect \"" + std::wstring(row.effect.begin(), row.effect.end()) + L"\" (fight.json hitVfx names it): nothing played\n");
		return;
	}
	// same spot as the sparks (EmitSparks): between the two, at chest height
	const DirectX::XMFLOAT3 a = result.attacker->transform->GetPosition(), v = result.victim->transform->GetPosition();
	VfxContext ctx;
	ctx.scale = row.scale;
	ctx.position = { a.x + (v.x - a.x) * m_sparkAlong, a.y + (v.y - a.y) * m_sparkAlong + m_sparkHeight, a.z + (v.z - a.z) * m_sparkAlong };
	const float dx = v.x - a.x, dz = v.z - a.z, len = sqrtf(dx * dx + dz * dz);
	ctx.direction = len > 1e-4f ? DirectX::XMFLOAT3{ dx / len, 0.0f, dz / len } : DirectX::XMFLOAT3{ 0.0f, 0.0f, 1.0f };
	m_vfx->Play(row.effect, ctx);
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
	ImGui::SeparatorText("Knee wind pressure (counter)");
	ImGui::Checkbox("Knee pressure on", &m_kneePressure);
	ImGui::SliderFloat("Pressure scale", &m_kneePressureScale, 0.2f, 3.0f);
	ImGui::SliderInt("Jet streaks", &m_kneeJetCount, 0, 120);
	ImGui::SliderInt("Ring streaks", &m_kneeRingCount, 0, 96);
	ImGui::SliderFloat("Impact ring in front of chest", &m_kneeBodyRingBack, 0.0f, 1.5f);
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

// The counter knee's wind pressure. The knee may only touch the generous counter box (up to ~1.6 m from the
// chest), so the burst is drawn FROM the knee TO the chest: a jet that crosses the gap, a ring at the knee,
// a bigger ring where it lands on the body and streaks blown out the far side. The eye reads the air as the
// contact. All in game time: it plays during the hit stop and slows in the slow motion.
void ScenarioResolver::EmitKneePressure(const HitResult& result)
{
	if (!m_kneePressure || m_particles == nullptr) return;
	Player* player = dynamic_cast<Player*>(result.attacker);
	Enemy* enemy = dynamic_cast<Enemy*>(result.victim);
	if (player == nullptr || enemy == nullptr) return;

	DirectX::XMFLOAT3 knee = player->KneePosition();
	DirectX::XMFLOAT3 chest = enemy->BodyCenter();
	DirectX::XMFLOAT3 d{ chest.x - knee.x, chest.y - knee.y, chest.z - knee.z };
	float gap = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
	if (gap < 0.01f) return;
	d = { d.x / gap, d.y / gap, d.z / gap };
	const float s = m_kneePressureScale;
	const DirectX::XMFLOAT4 air{ 0.80f, 0.90f, 1.0f, 0.9f };   // pale blue-white: air, not fire

	// 1. the jet: thin, very fast, long streaks from the knee to the chest (and a little past it)
	SparkBurst jet;
	jet.position = knee;
	jet.direction = d;
	jet.count = m_kneeJetCount;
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
	ring.count = m_kneeRingCount;
	ring.speedMin = 7.0f * s; ring.speedMax = 9.0f * s;
	ring.lifeMin = 0.15f; ring.lifeMax = 0.22f;
	ring.length = 0.35f * s; ring.width = 0.04f * s;
	ring.color = air;
	ring.drag = 10.0f; ring.gravityScale = 0.0f;
	m_particles->EmitRing(ring, 0.15f);

	// 3. the impact ring on the body: bigger, blown backward along the strike
	SparkBurst impact = ring;
	impact.position = { chest.x - d.x * m_kneeBodyRingBack, chest.y - d.y * m_kneeBodyRingBack, chest.z - d.z * m_kneeBodyRingBack };
	impact.count = m_kneeRingCount + m_kneeRingCount / 3;
	impact.speedMin = 12.0f * s; impact.speedMax = 16.0f * s;
	impact.lifeMin = 0.22f; impact.lifeMax = 0.35f;
	impact.length = 0.6f * s; impact.width = 0.06f * s;
	impact.color = { 1.0f, 1.0f, 1.0f, 1.0f };
	impact.drag = 7.0f;
	m_particles->EmitRing(impact, 0.45f);

	// 4. blown out the far side
	SparkBurst through = jet;
	through.position = chest;
	through.count = m_kneeJetCount / 2;
	through.spread = 0.45f;
	through.speedMin = 10.0f * s; through.speedMax = 22.0f * s;
	through.lifeMin = 0.15f; through.lifeMax = 0.3f;
	m_particles->Emit(through);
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
