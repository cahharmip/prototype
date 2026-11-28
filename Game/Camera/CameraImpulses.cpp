#include "CameraImpulses.h"
#include <algorithm>
#include <cmath>

namespace
{
	// a kick is over when its spring's envelope is below this share of the peak (invisible: < 1 mm for a 10 cm kick)
	constexpr float kSettledShare = 0.01f;
	constexpr float kDriftSecondAxis = 1000.0f; // the pitch reads the same noise far along, so it is not the yaw's twin
	constexpr float kMinLookGap = 0.05f; // m: a punch in never reaches the look point (LookAt needs a direction)
}

float CameraImpulses::Response(const CameraTuning::Kick& k, float t)
{
	// x(t) = e^(-z w t) sin(wd t), w = 2 pi f, wd = w sqrt(1 - z^2): a spring at rest pushed once. Its first peak is
	// at wd t* = atan(sqrt(1 - z^2) / z); dividing by x(t*) makes the file's offsets the peak in metres
	const float w = 2.0f * DirectX::XM_PI * k.frequencyHz;
	const float z = k.damping;
	const float s = sqrtf(1.0f - z * z);
	const float wd = w * s;
	const float tPeak = atanf(s / z) / wd;
	const float peak = expf(-z * w * tPeak) * sinf(wd * tPeak);
	return expf(-z * w * t) * sinf(wd * t) / peak;
}

float CameraImpulses::SettleSeconds(const CameraTuning::Kick& k)
{
	return -logf(kSettledShare) / (k.damping * 2.0f * DirectX::XM_PI * k.frequencyHz);
}

void CameraImpulses::Kick(const CameraTuning::Kick& shape)
{
	m_kicks.push_back({ shape, 0.0f });
}

void CameraImpulses::Update(float dt, bool driftOn, const CameraTuning::Drift& drift)
{
	m_time += dt;
	for (Active& a : m_kicks) a.time += dt;
	m_kicks.erase(std::remove_if(m_kicks.begin(), m_kicks.end(), [](const Active& a) { return a.time >= SettleSeconds(a.shape); }), m_kicks.end());
	const float step = drift.fadeSeconds > 0.0f ? dt / drift.fadeSeconds : 1.0f;
	m_driftWeight = std::clamp(m_driftWeight + (driftOn ? step : -step), 0.0f, 1.0f);
}

CameraImpulses::Offsets CameraImpulses::Evaluate(float yawDeg, float pitchDeg, float distance, const CameraTuning::Drift& drift) const
{
	// the view's own axes (right-handed, Y-up, as ApplyOrbit): forward from yaw / pitch, right flat, up = right x forward
	const float y = DirectX::XMConvertToRadians(yawDeg), p = DirectX::XMConvertToRadians(pitchDeg);
	const DirectX::XMFLOAT3 f{ cosf(p) * sinf(y), sinf(p), cosf(p) * cosf(y) };
	const DirectX::XMFLOAT3 r{ -cosf(y), 0.0f, sinf(y) };
	const DirectX::XMFLOAT3 u{ r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x };

	float right = 0.0f, up = 0.0f, forward = 0.0f;
	for (const Active& a : m_kicks)
	{
		const float x = Response(a.shape, a.time);
		right += a.shape.right * x;
		up += a.shape.up * x;
		forward += a.shape.forward * x;
	}
	forward = (std::min)(forward, distance - kMinLookGap);
	Offsets o;
	o.view = { r.x * right + u.x * up, r.y * right + u.y * up, r.z * right + u.z * up };
	o.eye = { f.x * forward, f.y * forward, f.z * forward };

	if (m_driftWeight > 0.0f)
	{
		PerlinConfig c;
		c.scale = drift.frequencyHz;
		c.octaves = drift.octaves;
		const float w = m_driftWeight * m_driftWeight * (3.0f - 2.0f * m_driftWeight); // smoothstep: no start / stop edge
		const float turnYaw = tanf(DirectX::XMConvertToRadians(drift.yawDeg * m_noise.octaveNoise(m_time, c))) * distance * w;
		const float turnPitch = tanf(DirectX::XMConvertToRadians(drift.pitchDeg * m_noise.octaveNoise(m_time + kDriftSecondAxis, c))) * distance * w;
		o.look = { r.x * turnYaw + u.x * turnPitch, r.y * turnYaw + u.y * turnPitch, r.z * turnYaw + u.z * turnPitch };
	}
	return o;
}
