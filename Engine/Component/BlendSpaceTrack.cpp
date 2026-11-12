#include "BlendSpaceTrack.h"
#include <algorithm>
#include <climits>
#include <cmath>

namespace
{
	constexpr float kPi = 3.14159265358979f;

	// signed smallest difference b - a, in (-pi, pi]
	float AngleDelta(float a, float b)
	{
		float d = std::fmod(b - a + kPi, 2.0f * kPi);
		if (d < 0.0f) d += 2.0f * kPi;
		return d - kPi;
	}
}

BlendSpaceTrack::BlendSpaceTrack(Animator* animator, ParamFunc param) : m_animator(animator), m_param(std::move(param))
{
	endFrame = INT_MAX; // a loop: never "ends"
}

void BlendSpaceTrack::AddSample(const AnimationData* clip, DirectX::XMFLOAT2 direction, float speed, int cycles, float phaseOffset, bool reverse)
{
	if (clip == nullptr || clip->IsEmpty()) return;
	Sample s;
	s.clip = clip;
	s.angle = std::atan2(direction.x, direction.y);
	s.speed = speed;
	s.cycles = (std::max)(1, cycles);
	s.phaseOffset = phaseOffset;
	s.reverse = reverse;
	m_samples.push_back(s);
	m_scratch.resize(m_samples.size());
	m_weights.resize(m_samples.size());
}

DirectX::XMFLOAT2 BlendSpaceTrack::Velocity(const Sample& s) const
{
	return { std::sin(s.angle) * s.speed, std::cos(s.angle) * s.speed };
}

// The two samples on either side of `angle` share the weight; every other sample gets 0.
// The share is chosen so the BLENDED step velocity points exactly along `angle`: with clips of different
// speeds (walk back 2.2 m/s, run strafe 5.3 m/s), a 50/50 mix would step in another direction than the body
// moves and the feet would slide. (Clips of equal speed: this is the plain by-angle share.)
void BlendSpaceTrack::ComputeWeights(float angle, std::vector<float>& weights) const
{
	std::fill(weights.begin(), weights.end(), 0.0f);
	if (m_samples.size() == 1) { weights[0] = 1.0f; return; }

	int left = -1, right = -1;      // nearest sample counter-clockwise / clockwise of the angle
	float leftGap = 1e9f, rightGap = 1e9f;
	for (int i = 0; i < (int)m_samples.size(); ++i)
	{
		float d = AngleDelta(angle, m_samples[i].angle); // > 0: sample is clockwise (toward +right) of the angle
		if (std::fabs(d) < 1e-4f) { weights[i] = 1.0f; return; }
		if (d > 0.0f && d < rightGap) { rightGap = d; right = i; }
		if (d < 0.0f && -d < leftGap) { leftGap = -d; left = i; }
	}
	if (left < 0) { weights[right] = 1.0f; return; }
	if (right < 0) { weights[left] = 1.0f; return; }
	// wl * vl + wr * vr  parallel to d,  wl + wr = 1   ->   wl = cross(vr, d) / (cross(vr, d) - cross(vl, d))
	DirectX::XMFLOAT2 d{ std::sin(angle), std::cos(angle) };
	DirectX::XMFLOAT2 vl = Velocity(m_samples[left]), vr = Velocity(m_samples[right]);
	float cl = vl.x * d.y - vl.y * d.x, cr = vr.x * d.y - vr.y * d.x;
	float wl = std::fabs(cr - cl) > 1e-6f ? cr / (cr - cl) : rightGap / (leftGap + rightGap);
	wl = std::clamp(wl, 0.0f, 1.0f);
	weights[left] = wl;
	weights[right] = 1.0f - wl;
}

void BlendSpaceTrack::UpdateAt(float frame)
{
	ITimelineTrack::Update((int)frame);
	if (m_samples.empty() || m_animator == nullptr) return;

	// frames since the last update (0 in hit stop, fractions in slow motion); a restart = first frame
	bool first = m_lastFrame < 0.0f || frame < m_lastFrame;
	float delta = first ? 0.0f : frame - m_lastFrame;
	m_lastFrame = frame;

	// direction: eases toward the input (keeps the last one while the stick is centred)
	DirectX::XMFLOAT2 p = m_param ? m_param() : DirectX::XMFLOAT2{ 0.0f, 1.0f };
	if (p.x * p.x + p.y * p.y > 1e-6f)
	{
		float target = std::atan2(p.x, p.y);
		if (first || m_directionSmoothing <= 0.0f) m_angle = target;
		else
		{
			float t = 1.0f - std::exp(-m_directionSmoothing * delta / 60.0f); // delta is in 60 fps frames
			m_angle += AngleDelta(m_angle, target) * t;                       // the short way round
		}
	}
	ComputeWeights(m_angle, m_weights);

	// blended cycle length, and the speed = length of the blended step velocity
	float cycle = 0.0f;
	DirectX::XMFLOAT2 v{ 0.0f, 0.0f };
	for (size_t i = 0; i < m_samples.size(); ++i)
	{
		cycle += m_weights[i] * (float)m_samples[i].clip->duration / (float)m_samples[i].cycles; // one step cycle
		DirectX::XMFLOAT2 vi = Velocity(m_samples[i]);
		v.x += m_weights[i] * vi.x;
		v.y += m_weights[i] * vi.y;
	}
	m_speed = std::sqrt(v.x * v.x + v.y * v.y);

	// phase moves by the same frames
	m_playRate = (m_targetSpeed > 0.0f && m_speed > 0.0f) ? m_targetSpeed / m_speed : 1.0f; // steps faster = covers more ground
	if (cycle > 0.0f) m_cycleCount = std::fmod(m_cycleCount + delta * m_playRate / cycle, 840.0f);
	m_phase = std::fmod(m_cycleCount, 1.0f);

	// sample every clip with weight at the same phase and blend them one after another
	// (acc = acc * (1 - w / total) + pose * (w / total), so each ends with its own share)
	const AnimationFrame* acc = nullptr;
	float total = 0.0f;
	AnimationFrame* out = &m_blendA;
	for (size_t i = 0; i < m_samples.size(); ++i)
	{
		float w = m_weights[i];
		if (w <= 0.0f) continue;
		const AnimationData* clip = m_samples[i].clip;
		int cycles = m_samples[i].cycles;
		float phase = std::fmod(m_cycleCount + m_samples[i].phaseOffset, (float)cycles) / (float)cycles; // where in THIS clip (it may hold 2 cycles)
		if (m_samples[i].reverse) phase = 1.0f - phase;
		float clipFrame = phase * (float)(clip->duration - 1.0);
		const AnimationFrame& pose = clip->SampleFrame(clipFrame, m_scratch[i]);
		total += w;
		if (acc == nullptr) { acc = &pose; continue; }
		AnimationData::BlendPose(*acc, pose, w / total, *out);
		acc = out;
		out = (out == &m_blendA) ? &m_blendB : &m_blendA;
	}
	// a blend has a local pose only (the skeleton builds model space); a single clip keeps its baked pose
	if (acc != nullptr) m_animator->ApplyPose(*acc);
}
